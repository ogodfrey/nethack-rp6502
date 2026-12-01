#!/usr/bin/env python3
"""Code and static-data summary of a directory of llvm-mos assembly.

    basesum.py ASMDIR LABEL

Used by basespike.sh to compare candidate code bases. It reads the modules
with ovlpack's parser and prints: text; rodata split into string literals
(which the message store can hold) and other; data; bss; the largest
functions and data objects; and how many functions exceed an 8 KB slot.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ovlpack  # noqa: E402


def main():
    asmdir, label = sys.argv[1], sys.argv[2]
    mods = ovlpack.load_modules(asmdir)
    tot = dict.fromkeys(('text', 'rodata_str', 'rodata', 'data', 'bss', 'zp'), 0)
    funcs, data = [], []
    for m in mods:
        for it in m.items:
            if it.kind == 'text':
                jt = sum(2 * sum(1 for ln in lines if '.short' in ln)
                         for hdr, lines in it.blocks[1:])
                it.size = ovlpack.text_size(it) + jt
                funcs.append((it.size, m.name, it.name))
                tot['text'] += it.size
            elif it.kind == 'rodata' and it.merge:
                tot['rodata_str'] += it.size
            elif it.kind in tot:
                tot[it.kind] += it.size
                data.append((it.size, it.kind, m.name, it.name))
    print('== %s: %d modules, %d functions' % (label, len(mods), len(funcs)))
    for k in ('text', 'rodata_str', 'rodata', 'data', 'bss', 'zp'):
        print('  %-11s %8d' % (k, tot[k]))
    print('  static data excluding string literals: %d'
          % (tot['rodata'] + tot['data'] + tot['bss']))
    print('  functions over 8192 B: %d' % sum(1 for f in funcs if f[0] > 8192))
    print('  largest functions:')
    for s, m, n in sorted(funcs, reverse=True)[:6]:
        print('    %6d %s/%s' % (s, m, n))
    print('  largest data objects:')
    for s, k, m, n in sorted(data, reverse=True)[:8]:
        print('    %6d %-6s %s/%s' % (s, k, m, n))


if __name__ == '__main__':
    main()
