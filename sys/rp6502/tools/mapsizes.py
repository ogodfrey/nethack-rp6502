#!/usr/bin/env python3
"""Sum the kept input sections of a link map by kind.

The map is the one lld writes for the nethack target (CMake adds -Wl,-Map in
the XRAM-tables configuration). Input-section lines end in "file:(section)",
so output-section lines, which have no such name, are skipped. The sizes are
the sections the linker kept, after --gc-sections.

Usage: mapsizes.py NETHACK.MAP [--top N]

With --top N it also lists the N largest kept sections of each kind.
"""
import re
import sys

KINDS = [
    ('text', re.compile(r'\.text')),
    ('rodata', re.compile(r'\.rodata')),
    ('data', re.compile(r'\.data')),
    ('bss', re.compile(r'\.bss|\.noinit')),
]
LINE = re.compile(r'^\s*([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+(\d+)\s+(\S.*)$')


def main():
    args = sys.argv[1:]
    top = 0
    if len(args) == 3 and args[1] == '--top':
        top = int(args[2])
        args = args[:1]
    if len(args) != 1:
        sys.exit(__doc__)
    totals = {k: 0 for k, _ in KINDS}
    items = {k: [] for k, _ in KINDS}
    with open(args[0], encoding='latin-1') as f:
        for line in f:
            m = LINE.match(line.rstrip('\n'))
            if not m:
                continue
            name = m.group(5)
            if ':(' not in name:
                continue
            size = int(m.group(3), 16)
            for kind, pat in KINDS:
                if pat.search(name):
                    totals[kind] += size
                    items[kind].append((size, name))
                    break
    for kind, _ in KINDS:
        print('%-7s %8d' % (kind, totals[kind]))
    for kind, _ in KINDS:
        for size, name in sorted(items[kind], reverse=True)[:top]:
            # the file name without its directories, then the section
            file, sect = name.rsplit(':(', 1)
            print('  %-6s %6d  %s (%s' % (kind, size, file.rsplit('/', 1)[-1], sect))


if __name__ == '__main__':
    main()
