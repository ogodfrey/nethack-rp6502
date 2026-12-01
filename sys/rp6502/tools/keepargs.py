#!/usr/bin/env python3
"""List K&R functions that store or return one of their char-pointer parameters.

    keepargs.py SRCDIR LISTFILE

A string literal passed to such a function must not come from the string
store's ring (see strtab.py --keep-callee): the pointer outlives the call.
This is a text heuristic for K&R definitions, meant to be reviewed by hand:
it reports every "X = param;" and "return param;" with the left-hand side, so
that copies into locals can be told from stores into globals and structures.
"""
import re
import sys

HEAD = re.compile(r'^(?:[A-Za-z_][\w \t\*]*?[ \t\*])?([A-Za-z_]\w*)\(([\w \t,]*)\)(.*)$')
CHARP = re.compile(r'\bchar\b([^;]*);')
NOT_FUNCS = ('if', 'while', 'for', 'switch', 'return')


def definitions(text):
    """Yield (name, params, declarations, index of the body's '{') for each
    K&R function definition: a header line at column 0, then the parameter
    declarations (each ending in ';'), then the '{'."""
    lines = text.split('\n')
    offs = [0]
    for l in lines:
        offs.append(offs[-1] + len(l) + 1)
    for n, line in enumerate(lines):
        if not line or line[0] in ' \t#/*}':
            continue
        m = HEAD.match(line)
        if not m or m.group(1) in NOT_FUNCS:
            continue
        rest = m.group(3)
        if ';' in rest and '{' not in rest:
            continue        # a declaration, not a definition
        decls = []
        k = n
        brace = -1
        while True:
            if '{' in rest:
                decls.append(rest[:rest.index('{')])
                brace = offs[k] + len(lines[k]) - len(rest) + rest.index('{')
                break
            decls.append(rest)
            k += 1
            if k >= len(lines) or k > n + 12:
                break
            rest = lines[k]
            if rest.strip() and ';' not in rest and '{' not in rest \
                    and not rest.strip().startswith('/*'):
                break       # not a parameter declaration: a prototype or data
        if brace >= 0:
            yield m.group(1), m.group(2), ' '.join(decls), brace


def body_end(text, start):
    depth = 0
    i = start
    while i < len(text):
        c = text[i]
        if c == '"' or c == "'":
            q = c
            i += 1
            while i < len(text) and text[i] != q:
                i += 2 if text[i] == '\\' else 1
        elif c == '/' and text.startswith('/*', i):
            i = text.find('*/', i) + 1
        elif c == '{':
            depth += 1
        elif c == '}':
            depth -= 1
            if depth == 0:
                return i
        i += 1
    return len(text)


def main():
    srcdir, listfile = sys.argv[1], sys.argv[2]
    names = [l.strip() for l in open(listfile) if l.strip()]
    found = 0
    for name in names:
        text = open('%s/%s' % (srcdir, name), encoding='latin-1').read()
        for func, params, decls, start in definitions(text):
            if not params.strip():
                continue
            plist = [p.strip() for p in params.split(',') if p.strip()]
            cps = set()
            for d in CHARP.finditer(decls):
                for v in d.group(1).split(','):
                    v = v.strip()
                    if v.startswith('*'):
                        cps.add(v.lstrip('*').strip())
            cps &= set(plist)
            if not cps:
                continue
            end = body_end(text, start)
            body = text[start:end]
            for p in sorted(cps):
                for a in re.finditer(r'([A-Za-z_][\w\.\[\]>\-]*)\s*=\s*%s\s*;' % re.escape(p), body):
                    line = text.count('\n', 0, start + a.start()) + 1
                    print('%-12s %-18s %5d  %s = %s' % (name, func, line, a.group(1), p))
                    found += 1
                for a in re.finditer(r'return\s*\(?\s*%s\s*\)?\s*;' % re.escape(p), body):
                    line = text.count('\n', 0, start + a.start()) + 1
                    print('%-12s %-18s %5d  return %s' % (name, func, line, p))
                    found += 1
    print('hits: %d' % found)


if __name__ == '__main__':
    main()
