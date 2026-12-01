#!/usr/bin/env python3
"""Compile every module of a CMake object library to llvm-mos assembly (-S).

    ovlasm.py BUILDDIR OUTDIR [TARGET]

BUILDDIR is a CMake build directory configured with CMAKE_EXPORT_COMPILE_COMMANDS
(the llvm-mos presets do). TARGET is the object library (default nethack_objs;
nh13d_objs for NetHack 1.3d). Each of its entries is rerun with the same flags,
-c replaced by -S, and written to OUTDIR/<module>.s, where <module> is the source
path with '/' replaced by '_' (e.g. src_allmain.s). The packer (ovlpack.py)
reads these files; the object files are not used.
"""
import concurrent.futures
import json
import os
import re
import subprocess
import sys

TARGET = 'nethack_objs.dir/'


def module_name(output):
    rel = output.split(TARGET, 1)[1]
    # sources that strtab.py rewrote are named after their originals
    for gen in ('gen/msgsrc/', 'gen/nh13dmsg/'):
        if rel.startswith(gen):
            rel = rel[len(gen):]
    if rel.endswith('.c.obj'):
        rel = rel[:-len('.c.obj')]
    return rel.replace('/', '_')


def asm_command(entry, outdir):
    # The command is kept as the shell string CMake wrote (Windows paths and
    # the .bat driver do not survive shlex); only the output and -c are swapped.
    name = module_name(entry['output'])
    path = os.path.join(outdir, name + '.s')
    cmd = re.sub(r' -o \S+', '', entry['command'], count=1)
    cmd = re.sub(r' -c \S+', lambda _: ' -S -o "%s" "%s"' % (path, entry['file']),
                 cmd, count=1)
    return cmd, path


def main():
    global TARGET
    builddir, outdir = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    if len(sys.argv) > 3:
        TARGET = sys.argv[3] + '.dir/'
    with open(os.path.join(builddir, 'compile_commands.json')) as f:
        entries = json.load(f)
    mods = [e for e in entries if TARGET in e.get('output', '')]
    if not mods:
        raise SystemExit('no %s entries in compile_commands.json' % TARGET[:-5])
    os.makedirs(outdir, exist_ok=True)
    jobs = [asm_command(e, outdir) + (e['directory'],) for e in mods]

    def run(job):
        argv, path, cwd = job
        r = subprocess.run(argv, cwd=cwd, shell=True, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT)
        return path, r.returncode, r.stdout.decode('utf-8', 'replace')

    failed = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 2) as ex:
        for path, rc, log in ex.map(run, jobs):
            if rc != 0:
                failed += 1
                print('FAILED', path)
                print(log[-2000:])
    print('modules: %d  failed: %d  asm in %s' % (len(jobs), failed, outdir))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
