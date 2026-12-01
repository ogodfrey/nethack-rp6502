#!/usr/bin/env python3
"""Rewrite the uses of the NetHack 1.3d level map into the accessors of rm.h.

    lev13.py [--write] FILE...

Without --write nothing is changed; the rewrites and the places left for a
hand edit are listed. The forms rewritten (F is scrsym, typ, new, seen or
lit; P is a variable the file declares as `struct rm *'):

    levl[A][B].F               ->  lev_F(A,B)
    levl[A][B].F = E           ->  lev_set_F(A,B, E)
    &levl[A][B], &(levl[A][B]) ->  rm_at(A,B)
    P->F                       ->  rm_F(P)
    P->F = E                   ->  rm_set_F(P, E)
    (P = rm_at(A,B))->F        ->  rm_F(P = rm_at(A,B))
    struct rm *P, *Q           ->  rmref P,Q

Comments and string literals are not touched. Left alone and reported:
a use of levl as a whole (sizeof, a cell copied as a struct), a chained
assignment such as `a->seen = a->new = 1' (a set is not a value), a compound
assignment, and `->F' on anything that is not such a variable.

Line ends are kept as they are. Check the result by compiling both paths:
on the XRAM path a missed use does not compile.
"""
import re
import sys

FIELDS = ('scrsym', 'typ', 'new', 'seen', 'lit')
IDENT = re.compile(r'[A-Za-z_]\w*')
OPEN, CLOSE = '([{', ')]}'


def code_mask(s):
    """mask[i] is True where s[i] is code, False in comments and literals."""
    mask = [True] * len(s)
    i, n = 0, len(s)
    while i < n:
        c = s[i]
        if s.startswith('/*', i):
            j = s.find('*/', i + 2)
            j = n if j < 0 else j + 2
        elif s.startswith('//', i):
            j = s.find('\n', i)
            j = n if j < 0 else j
        elif c in '"\'':
            j = i + 1
            while j < n and s[j] != c and s[j] != '\n':
                j += 2 if s[j] == '\\' else 1
            j = min(j + 1, n)
        else:
            i += 1
            continue
        for k in range(i, j):
            mask[k] = False
        i = j
    return mask


class Skip(Exception):
    pass


class Rewriter:
    def __init__(self, path, text):
        self.path, self.s = path, text
        self.notes, self.counts = [], {}

    def line(self, pos):
        return self.s.count('\n', 0, pos) + 1

    def note(self, pos, what):
        ln = self.line(pos)
        src = self.s.split('\n')[ln - 1].strip()
        self.notes.append('%s:%d: %s: %s' % (self.path, ln, what, src))

    def count(self, kind):
        self.counts[kind] = self.counts.get(kind, 0) + 1

    def skip_ws(self, i):
        while i < len(self.s) and (self.s[i].isspace() or not self.mask[i]):
            i += 1
        return i

    def back_ws(self, i):
        """Index of the last code character before i that is not space."""
        i -= 1
        while i >= 0 and (self.s[i].isspace() or not self.mask[i]):
            i -= 1
        return i

    def match_close(self, i):
        """s[i] opens a bracket; return the index of the one that closes it."""
        depth = 0
        for j in range(i, len(self.s)):
            if not self.mask[j]:
                continue
            if self.s[j] in OPEN:
                depth += 1
            elif self.s[j] in CLOSE:
                depth -= 1
                if depth == 0:
                    return j
        raise Skip('unbalanced bracket')

    def match_open(self, i):
        """s[i] closes a bracket; return the index of the one that opens it."""
        depth = 0
        for j in range(i, -1, -1):
            if not self.mask[j]:
                continue
            if self.s[j] in CLOSE:
                depth += 1
            elif self.s[j] in OPEN:
                depth -= 1
                if depth == 0:
                    return j
        raise Skip('unbalanced bracket')

    def is_assign(self, i):
        """True if an assignment operator starts at i (after an lvalue)."""
        s = self.s
        two = s[i:i + 2]
        if two in ('++', '--') or (two[1:] == '=' and two[0] in '+-*/%|&^') \
                or s[i:i + 3] in ('<<=', '>>='):
            raise Skip('compound assignment')
        return s[i:i + 1] == '=' and two != '=='

    def chained(self, start):
        """True if the lvalue starting at `start' is the right side of an
        assignment."""
        j = self.back_ws(start)
        return j >= 1 and self.s[j] == '=' and self.s[j - 1] not in '=!<>'

    def rhs_end(self, i):
        """End of the value assigned, which starts at i: the `;' of the
        statement or the bracket that closes the enclosing expression."""
        s, depth = self.s, 0
        j = i
        while j < len(s):
            if self.mask[j]:
                c = s[j]
                if c in OPEN:
                    depth += 1
                elif c in CLOSE:
                    if depth == 0:
                        return j
                    depth -= 1
                elif depth == 0 and c == ';':
                    return j
                elif depth == 0 and c == ',':
                    raise Skip('comma after the assigned value')
                elif depth == 0 and c == '=' and s[j + 1] != '=' \
                        and s[j - 1] not in '=!<>':
                    raise Skip('chained assignment')
            j += 1
        raise Skip('no end of statement')

    def value(self, eq, end):
        """The text of an assigned value as a last macro argument."""
        raw = self.s[eq + 1:end].rstrip()
        if raw.lstrip(' \t')[:1] in ('\n', '\r'):
            return raw          # the value starts on the next line: keep it
        return ' ' + raw.strip()

    def field_use(self, start, after, getter, setter, arg):
        """Rewrite a field read or write. `start' is where the lvalue text
        begins and `after' is just past the field name."""
        i = self.skip_ws(after)
        if self.is_assign(i):
            if self.chained(start):
                raise Skip('chained assignment')
            end = self.rhs_end(i + 1)
            self.s = (self.s[:start] + '%s(%s,%s)'
                      % (setter, arg, self.value(i, end)) + self.s[end:])
            self.count('write')
        else:
            self.s = self.s[:start] + '%s(%s)' % (getter, arg) + self.s[after:]
            self.count('read')

    # -- levl[A][B] ------------------------------------------------------
    def levl_at(self, pos):
        s = self.s
        i = self.skip_ws(pos + 4)
        if s[i:i + 1] != '[':
            raise Skip('levl used as a whole')
        a_end = self.match_close(i)
        j = self.skip_ws(a_end + 1)
        if s[j:j + 1] != '[':
            raise Skip('levl with one index')
        b_end = self.match_close(j)
        arg = '%s,%s' % (s[i + 1:a_end].strip(), s[j + 1:b_end].strip())
        after = self.skip_ws(b_end + 1)
        m = re.match(r'\.\s*(%s)\b' % '|'.join(FIELDS), s[after:])
        if m:
            f = m.group(1)
            self.field_use(pos, after + m.end(), 'lev_' + f, 'lev_set_' + f,
                           arg)
            return
        # Not a field: the address of the cell, or the cell as a struct.
        p = self.back_ws(pos)
        start, end = pos, b_end + 1
        if p >= 0 and s[p] == '(' and s[after:after + 1] == ')':
            q = self.back_ws(p)
            if q >= 0 and s[q] == '&':
                start, end, p = q, after + 1, q
        if p < 0 or s[p] != '&' or s[self.back_ws(p)] == '&':
            raise Skip('a whole cell is used')
        self.s = s[:p] + 'rm_at(%s)' % arg + s[end:]
        self.count('address')

    # -- P->F --------------------------------------------------------------
    def arrow_at(self, pos, m, aliases):
        s = self.s
        f = m.group(1)
        after = m.end()
        p = self.back_ws(pos)
        if p >= 0 and s[p] == ')':
            o = self.match_open(p)
            inner = s[o + 1:p]
            mm = re.match(r'\s*([A-Za-z_]\w*)\s*=\s*rm_at\(', inner)
            if not mm or mm.group(1) not in aliases:
                raise Skip('-> on an expression that is not a map cell')
            start, arg = o, inner.strip()
        else:
            e = p + 1
            while p >= 0 and (s[p].isalnum() or s[p] == '_'):
                p -= 1
            name = s[p + 1:e]
            q = self.back_ws(p + 1)
            if name not in aliases or (q >= 0 and s[q] in '.>'):
                raise Skip('-> on something that is not a map cell')
            start, arg = p + 1, name
        self.field_use(start, after, 'rm_' + f, 'rm_set_' + f, arg)

    # -- driver ------------------------------------------------------------
    def each(self, pattern, handler, what):
        """Apply handler to every match in code, last to first, so that an
        assigned value is rewritten before the assignment around it."""
        self.mask = code_mask(self.s)
        todo = [m for m in pattern.finditer(self.s) if self.mask[m.start()]]
        incomment = sum(1 for m in pattern.finditer(self.s)
                        if not self.mask[m.start()])
        if incomment:
            self.notes.append('%s: %d %s in comments or strings, not touched'
                              % (self.path, incomment, what))
        for m in reversed(todo):
            self.mask = code_mask(self.s)
            try:
                handler(m)
            except Skip as e:
                self.note(m.start(), 'LEFT (%s)' % e)

    def run(self):
        # Variables that alias a cell, and their declarations.
        decl = re.compile(r'\bstruct\s+rm\s*\*\s*([A-Za-z_]\w*)'
                          r'((?:\s*,\s*\*\s*[A-Za-z_]\w*)*)')
        aliases = set()

        def do_decl(m):
            names = [m.group(1)] + IDENT.findall(m.group(2))
            aliases.update(names)
            self.s = (self.s[:m.start()] + 'rmref ' + ','.join(names)
                      + self.s[m.end():])
            self.count('declaration')

        self.each(decl, do_decl, 'struct rm * declarations')
        self.each(re.compile(r'\blevl\b'), lambda m: self.levl_at(m.start()),
                  'uses of levl')
        arrow = re.compile(r'->\s*(%s)\b' % '|'.join(FIELDS))
        self.each(arrow, lambda m: self.arrow_at(m.start(), m, aliases),
                  'uses of ->field')
        return self.s


def main():
    args = sys.argv[1:]
    write = '--write' in args
    total = {}
    for path in [a for a in args if a != '--write']:
        with open(path, newline='', encoding='latin-1') as f:
            old = f.read()
        r = Rewriter(path, old)
        new = r.run()
        for n in r.notes:
            print(n)
        if r.counts:
            print('%s: %s' % (path, ', '.join(
                '%d %s' % (v, k) for k, v in sorted(r.counts.items()))))
        for k, v in r.counts.items():
            total[k] = total.get(k, 0) + v
        if write and new != old:
            with open(path, 'w', newline='', encoding='latin-1') as f:
                f.write(new)
    print('total: %s' % ', '.join('%d %s' % (v, k)
                                  for k, v in sorted(total.items())))


if __name__ == '__main__':
    main()
