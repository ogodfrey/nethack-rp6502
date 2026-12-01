#!/usr/bin/env python3
"""Rewrite the string literals of NetHack's C sources to MSG(id, "text") calls.

    strtab.py SRCROOT OUTDIR --sources SOURCES.txt
    strtab.py SRCROOT OUTDIR LISTFILE

Options (anywhere on the command line):
    --ids A,B,C        the static declarations whose literals become MSGID(n);
                       the default is sys/rp6502/msgids.txt; "" means none
    --call-args        rewrite a function-body literal only when it is a whole
                       argument of a call; keep the rest in RAM (see below)
    --keep-callee A,B  with --call-args: keep the literals passed to these
                       functions, because they store the pointer
    --max-len N        with --call-args: keep literals longer than N bytes
                       (with the NUL), because they do not fit a ring slot

--sources takes the src/ files of sources.txt, except the monster and object
tables. LISTFILE names the sources explicitly. Each one is written to
OUTDIR/<same path> with a leading #include "msg.h". Literals in function bodies
become MSG(id, "text"). The static declarations named in msgids.txt have their
literals become MSGID(id) constants, for tables of msgid_t. Identical strings
share an id. The strings are written to OUTDIR/msg.dat (each with its NUL) and
their offsets to OUTDIR/msg.idx (little-endian uint32, one more entry than
strings). The run-time reader is sys/rp6502/msgfetch.c.

Literals that must stay constants are left alone: file-scope and static
initializers (tables), char-array initializers, #define bodies, and #if 0
code. Those are reported in the summary.

A fetched string lives in a small ring, so its pointer is only good for a few
more fetches. Code that stores a literal's address for later (an assignment, a
return value, a local pointer initializer, a function that saves its argument)
would read stale text. --call-args is for sources that do that: it only
rewrites a literal that is passed straight to a function, which is the common
case for messages, and leaves every other literal where it was.
"""

import os
import re
import struct
import sys

IDENT = re.compile(r'[A-Za-z_][A-Za-z_0-9]*')
NUMBER = re.compile(r'[0-9][0-9A-Za-z_.]*')
SIMPLE_ESCAPE = {'n': 10, 't': 9, 'r': 13, 'a': 7, 'b': 8, 'f': 12, 'v': 11,
                 '\\': 92, '"': 34, "'": 39, '?': 63}
# A '(' after one of these words does not open a call's argument list.
KEYWORDS = frozenset(('if', 'while', 'for', 'switch', 'return', 'sizeof',
                      'do', 'else', 'case'))


class Options:
    """What --call-args and its companions ask for; the default is off."""

    def __init__(self, call_args=False, keep_callees=frozenset(), max_len=0):
        self.call_args = call_args
        self.keep_callees = keep_callees
        self.max_len = max_len

    def keep_reason(self, parens, last, nxt, nbytes):
        """Why a function-body literal stays in RAM, or None to rewrite it.

        parens: the open parentheses as (is_call, callee); last: the token
        before the literal; nxt: the character after it; nbytes: its size
        with the NUL. A literal is used at once, and so may come from the
        ring, when it is a whole argument of a call or one branch of a
        conditional expression that is itself such an argument:
        f("a"), f(x, "a"), f(c ? "a" : "b")."""
        in_call = bool(parens) and parens[-1][0]
        whole = last in ('(', ',') and nxt in (',', ')')
        branch = last in ('?', ':') and nxt in (':', ',', ')')
        if not in_call or not (whole or branch):
            return 'not-call-argument'
        if parens[-1][1] in self.keep_callees:
            return 'callee-stores-it'
        if self.max_len and nbytes > self.max_len:
            return 'too-long-for-ring'
        return None


def decode(body):
    """Bytes of a C string literal body (the text between the quotes)."""
    out = bytearray()
    i = 0
    while i < len(body):
        c = body[i]
        if c != '\\':
            out.append(ord(c))
            i += 1
            continue
        i += 1
        e = body[i]
        if e in '01234567':
            v, k = 0, 0
            while i < len(body) and k < 3 and body[i] in '01234567':
                v = v * 8 + int(body[i])
                i += 1
                k += 1
            out.append(v & 0xFF)
        elif e == 'x':
            i += 1
            v = 0
            while i < len(body) and body[i] in '0123456789abcdefABCDEF':
                v = v * 16 + int(body[i], 16)
                i += 1
            out.append(v & 0xFF)
        elif e in SIMPLE_ESCAPE:
            out.append(SIMPLE_ESCAPE[e])
            i += 1
        else:
            raise ValueError('unknown escape \\%s in literal %r' % (e, body))
    return bytes(out)


def scan_quoted(text, i, quote):
    """Index just past the quoted run that starts at text[i]."""
    j = i + 1
    while True:
        c = text[j]
        if c == '\\':
            # A line continuation in a CRLF checkout escapes the CR+LF pair.
            j += 3 if text[j + 1:j + 3] == '\r\n' else 2
        elif c == quote:
            return j + 1
        elif c == '\n':
            raise ValueError('unterminated literal at offset %d' % i)
        else:
            j += 1


def skip_space(text, i):
    """Index past whitespace and comments starting at text[i]."""
    n = len(text)
    while i < n:
        if text[i] in ' \t\r\n\f\v':
            i += 1
        elif text.startswith('//', i):
            j = text.find('\n', i)
            i = n if j < 0 else j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2)
            i = n if j < 0 else j + 2
        else:
            break
    return i


def directive_end(text, i):
    """Index of the newline that ends the preprocessor line at text[i].

    Comments may run across lines inside a directive, and a backslash at the
    end of a line continues the directive.
    """
    n = len(text)
    pos = i
    while True:
        k = pos
        while k < n and text[k] != '\n':
            if text.startswith('/*', k):
                e = text.find('*/', k + 2)
                k = n if e < 0 else e + 2
            else:
                k += 1
        if k >= n:
            return n
        back = text[k - 1] if k > 0 else ''
        if back == '\\' or (back == '\r' and k > 1 and text[k - 2] == '\\'):
            pos = k + 1
            continue
        return k


def directive_code(line):
    """The directive text with comments removed."""
    code = re.sub(r'/\*.*?\*/', ' ', line, flags=re.S)
    code = re.sub(r'//.*', '', code)
    return code.strip()


class Table:
    def __init__(self):
        self.ids = {}
        self.strings = []

    def id_for(self, data):
        if data not in self.ids:
            self.ids[data] = len(self.strings)
            self.strings.append(data)
        return self.ids[data]


class Stats:
    def __init__(self):
        self.rewritten = 0
        self.kept = {}
        self.kept_bytes = 0
        self.by_decl = {}

    def keep(self, why, nbytes, decl):
        self.kept[why] = self.kept.get(why, 0) + 1
        self.kept_bytes += nbytes
        self.by_decl[decl] = self.by_decl.get(decl, 0) + nbytes


def read_marker(text, k):
    """Parse '( "text" "more" )' after an MSG_ST marker at text[k:].

    Returns (body, end) with the joined raw literal body and the index past
    ')', or None if the marker is not followed by a parenthesized literal.
    """
    n = len(text)
    k = skip_space(text, k)
    if k >= n or text[k] != '(':
        return None
    k = skip_space(text, k + 1)
    if k >= n or text[k] != '"':
        return None
    j = scan_quoted(text, k, '"')
    parts = [text[k + 1:j - 1]]
    k = skip_space(text, j)
    while k < n and text[k] == '"':
        e = scan_quoted(text, k, '"')
        parts.append(text[k + 1:e - 1])
        j = e
        k = skip_space(text, j)
    if k >= n or text[k] != ')':
        return None
    body = ''.join(parts).replace('\\\r\n', '').replace('\\\n', '')
    return body, k + 1


def rewrite(text, table, stats, ids=frozenset(), opts=None):
    """Rewrite one source. ids: names of static declarations whose literals
    become MSGID(n) constants (the declaration's type must be msgid_t).
    opts: an Options, for --call-args."""
    out = []
    n = len(text)
    i = 0
    at_bol = True
    skipping = 0          # depth of #if 0 nesting while skipping dead code
    skip_on = False
    stack = []            # brace kinds: 'func', 'init', 'localinit', 'block'
    stmt_static = False   # inside a statement that began with 'static'
    stmt_bracket = False  # the statement so far has a '[' (array declarator)
    stmt_eq = False       # file scope: this statement has an '='
    stmt_struct = False   # file scope: this statement has struct/union/enum
    cond = []             # braces open at each #if, restored at #else/#elif
    last = ''             # last significant token
    stmt_ident = ''       # last identifier seen
    stmt_decl = ''        # identifier before the '=' of this statement (the declared name)
    parens = []           # open parentheses: (opens a call's arguments, callee)
    last_word = ''        # the identifier that is the previous token, or ''

    while i < n:
        c = text[i]
        if c == '\n':
            out.append(c)
            i += 1
            at_bol = True
            continue
        if c in ' \t\r\f\v':
            out.append(c)
            i += 1
            continue
        if text.startswith('//', i) or text.startswith('/*', i):
            # Only the comment itself: the newline after it must still set at_bol.
            if text.startswith('//', i):
                j = text.find('\n', i)
                j = n if j < 0 else j
            else:
                j = text.find('*/', i + 2)
                j = n if j < 0 else j + 2
            out.append(text[i:j])
            i = j
            continue
        if c == '#' and at_bol:
            end = directive_end(text, i)
            line = text[i:end]
            code = directive_code(line)
            name = re.match(r'#\s*(\w+)', code)
            word = name.group(1) if name else ''
            if skip_on:
                if word in ('if', 'ifdef', 'ifndef'):
                    skipping += 1
                elif word == 'endif':
                    if skipping == 0:
                        skip_on = False
                        cond.pop()
                    else:
                        skipping -= 1
                elif word in ('else', 'elif') and skipping == 0:
                    skip_on = False
            else:
                # Each branch of a conditional starts from the braces open at its
                # #if, since #ifdef blocks often open a brace in one branch only.
                if word in ('if', 'ifdef', 'ifndef'):
                    cond.append(list(stack))
                    if re.match(r'#\s*if\s+0$', code):
                        skip_on = True
                        skipping = 0
                elif word in ('else', 'elif'):
                    if cond:
                        stack[:] = cond[-1]
                elif word == 'endif':
                    if cond:
                        cond.pop()
            out.append(line)
            i = end
            continue
        at_bol = False
        if skip_on:
            out.append(c)
            i += 1
            continue
        if c == '"':
            start = i
            j = scan_quoted(text, i, '"')
            parts = [text[i + 1:j - 1]]
            k = skip_space(text, j)
            while k < n and text[k] == '"':
                e = scan_quoted(text, k, '"')
                parts.append(text[k + 1:e - 1])
                j = e
                k = skip_space(text, j)
            body = ''.join(parts)
            # A backslash at the end of a line splices the line into the literal.
            body = body.replace('\\\r\n', '').replace('\\\n', '')
            if not stack:
                why = 'file-scope'
            elif 'init' in stack:
                why = 'static-initializer'
            elif stmt_static:
                why = 'static-local'
            elif 'func' not in stack:
                why = 'outside-function'
            elif last == '=' and stmt_bracket:
                why = 'char-array-initializer'
            else:
                why = None
            if why is None and opts is not None and opts.call_args:
                why = opts.keep_reason(parens, last, text[k] if k < n else '',
                                       len(decode(body)) + 1)
            if why is None:
                out.append('MSG(%d, "%s")' % (table.id_for(decode(body)), body))
                stats.rewritten += 1
            elif stmt_decl in ids and why in ('static-initializer', 'static-local', 'file-scope'):
                out.append('MSGID(%d)' % table.id_for(decode(body)))
                stats.rewritten += 1
            else:
                out.append(text[start:j])
                stats.keep(why, len(body) + 1, stmt_decl)
            i = j
            last = 'STR'
            last_word = ''
            continue
        if c == "'":
            j = scan_quoted(text, i, "'")
            out.append(text[i:j])
            i = j
            last = 'CHR'
            last_word = ''
            continue
        m = IDENT.match(text, i)
        if m:
            word = m.group(0)
            if word == 'MSG_ST':
                marked = read_marker(text, m.end())
                if marked is not None:
                    body, end = marked
                    out.append('MSGID(%d)' % table.id_for(decode(body)))
                    stats.rewritten += 1
                    i = end
                    last = 'STR'
                    last_word = ''
                    continue
            out.append(word)
            i = m.end()
            if word == 'static':
                stmt_static = True
            if not stack and word in ('struct', 'union', 'enum'):
                stmt_struct = True
            stmt_ident = word
            last = word
            last_word = word
            continue
        m = NUMBER.match(text, i)
        if m:
            out.append(m.group(0))
            i = m.end()
            last = 'NUM'
            last_word = ''
            continue
        # Operators: '==' and the assignment forms are one token each.
        if c == '=' and text.startswith('==', i):
            out.append('==')
            i += 2
            last = '=='
            last_word = ''
            continue
        if c in '+-*/%&|^!<>' and (text.startswith('<<=', i) or text.startswith('>>=', i)):
            out.append(text[i:i + 3])
            i += 3
            last = 'op='
            last_word = ''
            continue
        if c in '+-*/%&|^!<>' and i + 1 < n and text[i + 1] == '=':
            out.append(text[i:i + 2])
            i += 2
            last = 'op='
            last_word = ''
            continue
        if c == '(':
            # A call's argument list follows a name, or a ')' or ']' (a call
            # through a pointer); anything else is a grouping parenthesis.
            parens.append(((last_word != '' and last_word not in KEYWORDS)
                           or last in (')', ']'), last_word))
        elif c == ')':
            if parens:
                parens.pop()
        elif c in '{}':
            # No call spans a brace; this also drops what a conditional
            # (#if ... #else) left unbalanced.
            del parens[:]
        if c == '{':
            if not stack:
                # A file-scope '{' opens a type or initializer when its statement
                # has '=' or struct/union/enum; otherwise it opens a function body
                # (K&R parameter declarations end in ';' before the body).
                kind = 'init' if (stmt_eq or stmt_struct) else 'func'
            elif stmt_static or 'init' in stack:
                kind = 'init'
            elif last == '=':
                kind = 'localinit'
            else:
                kind = 'block'
            stack.append(kind)
        elif c == '}':
            if stack:
                stack.pop()
            if not stack:
                stmt_static = False
                stmt_bracket = False
                stmt_eq = False
                stmt_struct = False
        elif c == ';':
            # A ';' inside a static or initializer body (a struct definition)
            # ends a member, not the statement.
            if not stack or stack[-1] in ('func', 'block', 'localinit'):
                stmt_static = False
                stmt_bracket = False
                if not stack:
                    stmt_eq = False
                    stmt_struct = False
        elif c == '[':
            stmt_bracket = True
        elif c == '=' and not stack:
            stmt_eq = True
            stmt_decl = stmt_ident
        elif c == '=' and stmt_static:
            stmt_decl = stmt_ident
        out.append(c)
        i += 1
        last = c
        last_word = ''
    return ''.join(out)


def write_tables(outdir, table):
    dat = bytearray()
    idx = []
    for s in table.strings:
        idx.append(len(dat))
        dat += s + b'\0'
    idx.append(len(dat))
    with open(os.path.join(outdir, 'msg.dat'), 'wb') as f:
        f.write(dat)
    with open(os.path.join(outdir, 'msg.idx'), 'wb') as f:
        f.write(b''.join(struct.pack('<I', v) for v in idx))


NOT_REWRITTEN = ('src/monst.c', 'src/monnames.c', 'src/objects.c')


def sources_list(sources_file):
    """The src/ files of sources.txt, minus the monster and object tables."""
    with open(sources_file) as f:
        lines = [l.strip() for l in f if l.strip() and not l.startswith('#')]
    return [l for l in lines if l.startswith('src/') and l not in NOT_REWRITTEN]


def take_option(args, name, has_value=True):
    """Remove NAME [VALUE] from args. Returns the value, True for a flag
    that is present, or None when the option is absent."""
    if name not in args:
        return None
    k = args.index(name)
    if not has_value:
        del args[k]
        return True
    if k + 1 >= len(args):
        raise SystemExit('strtab: %s needs a value' % name)
    value = args[k + 1]
    del args[k:k + 2]
    return value


def main(argv):
    args = argv[1:]
    ids = frozenset()
    default_ids = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'msgids.txt')
    if os.path.exists(default_ids):
        with open(default_ids) as f:
            ids = frozenset(l.strip() for l in f
                            if l.strip() and not l.startswith('#'))
    given = take_option(args, '--ids')
    if given is not None:
        ids = frozenset(x for x in given.split(',') if x)
    keep = take_option(args, '--keep-callee')
    max_len = take_option(args, '--max-len')
    opts = Options(call_args=bool(take_option(args, '--call-args', False)),
                   keep_callees=frozenset(x for x in (keep or '').split(',') if x),
                   max_len=int(max_len) if max_len else 0)
    if len(args) == 4 and args[2] == '--sources':
        srcroot, outdir = args[0], args[1]
        names = sources_list(args[3])
    elif len(args) == 3:
        srcroot, outdir, listfile = args
        with open(listfile) as f:
            names = [l.strip() for l in f if l.strip() and not l.startswith('#')]
    else:
        print(__doc__, file=sys.stderr)
        return 2
    table = Table()
    stats = Stats()
    for name in names:
        with open(os.path.join(srcroot, name), 'rb') as f:
            text = f.read().decode('latin-1')
        try:
            new = rewrite(text, table, stats, ids, opts)
        except (ValueError, IndexError) as e:
            raise SystemExit('strtab: %s: %s' % (name, e))
        dest = os.path.join(outdir, name)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with open(dest, 'wb') as f:
            f.write(('#include "msg.h"\n' + new).encode('latin-1'))
    write_tables(outdir, table)
    print('files: %d  rewritten literals: %d  distinct strings: %d  table bytes: %d'
          % (len(names), stats.rewritten, len(table.strings),
             sum(len(s) + 1 for s in table.strings)))
    for why in sorted(stats.kept):
        print('  kept %-24s %d' % (why, stats.kept[why]))
    print('  kept literal bytes (stay in RAM): %d' % stats.kept_bytes)
    for decl, nbytes in sorted(stats.by_decl.items(), key=lambda kv: -kv[1])[:40]:
        print('    %7d  %s' % (nbytes, decl or '(no name)'))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
