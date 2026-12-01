#!/bin/sh
# Measure smaller candidate code bases for the RP6502 with the game's
# llvm-mos flags: Hack 1.0.3 (the original source kept in restoHack) and
# NetHack 1.3d. Nothing is linked or run on the target; each module is
# compiled to assembly and summarized by basesum.py.
#
#   basespike.sh [WORKDIR]      default: ${TMPDIR:-/tmp}/nh-basespike
#
# Needs git, a host cc, python3 and mos-rp6502-clang (MOS_CC or PATH).
# The sources are cloned into WORKDIR, outside this repository. Modules
# that a port replaces (terminal, Unix/DOS glue, build tools, and the
# dump-log and live-log additions of the NetHack 1.3d server copy) are left
# out of the totals.
TOOLS=$(cd "$(dirname "$0")" && pwd)
W=${1:-${TMPDIR:-/tmp}/nh-basespike}
CC=${MOS_CC:-mos-rp6502-clang}
export GIT_TERMINAL_PROMPT=0
mkdir -p "$W" && cd "$W" || exit 1

[ -d restoHack ] || git clone -q --depth 1 https://github.com/Critlist/restoHack restoHack
[ -d NetHack13d ] || git clone -q --depth 1 https://github.com/k21971/NetHack13d NetHack13d
H=restoHack/docs/historical/original-source
N=NetHack13d
echo "sources: restoHack $(git -C restoHack log -1 --format=%h), NetHack13d $(git -C NetHack13d log -1 --format=%h)"
echo "compiler: $($CC --version | head -n 1)"

# System headers and constants that the llvm-mos libc does not have.
S=$W/stubs
mkdir -p "$S/sys"
cat > "$S/spike_compat.h" <<'EOF'
#ifndef SPIKE_COMPAT_H
#define SPIKE_COMPAT_H
#include <stddef.h>
#include <time.h>
#include <signal.h>
#include <errno.h>
typedef void (*sig_t)(int);
#ifndef SIGHUP
#define SIGHUP 1
#endif
#ifndef SIGQUIT
#define SIGQUIT 3
#endif
#ifndef SIGTSTP
#define SIGTSTP 20
#endif
#ifndef ESRCH
#define ESRCH 3
#endif
#ifndef EPERM
#define EPERM 1
#endif
#endif
EOF
printf '#include <stddef.h>\n#include <time.h>\n#include <unistd.h>\n' > "$S/sys/types.h"
cat > "$S/sys/stat.h" <<'EOF'
#include <sys/types.h>
struct stat { unsigned st_dev, st_ino, st_mode, st_uid, st_gid; long st_size; time_t st_mtime, st_atime, st_ctime; };
int stat(const char *, struct stat *);
int fstat(int, struct stat *);
EOF
printf '#include <string.h>\n' > "$S/strings.h"
printf '#include <sys/types.h>\nstruct utimbuf { time_t actime, modtime; };\n' > "$S/utime.h"
printf '#include <signal.h>\n' > "$S/sys/signal.h"
: > "$S/sys/wait.h"
: > "$S/wait.h"

# Hack: makedefs writes hack.onames.h from def.objects.h (a host build step).
if [ ! -f $H/hack.onames.h ]; then
    cc -std=gnu89 -w -o makedefs-hack $H/makedefs.c && ./makedefs-hack $H/def.objects.h > $H/hack.onames.h
fi
# Hack: clang rejects K&R block-scope "static f();" declarations, so they
# move to file scope.
python3 - "$H/hack.shk.c" <<'EOF'
import re
import sys

path = sys.argv[1]
lines = open(path, encoding='latin-1').read().split('\n')
pat = re.compile(r'^\s+static\s+[\w\s\*]+\(\);\s*$')
decls = [l.strip() for l in lines if pat.match(l)]
if decls:
    lines = [l for l in lines if not pat.match(l)]
    last = max(i for i, l in enumerate(lines) if l.startswith('#include'))
    lines[last + 1:last + 1] = sorted(set(decls))
    open(path, 'w', encoding='latin-1').write('\n'.join(lines))
EOF
# NetHack 1.3d: date.h is generated; a stand-in is enough to measure sizes.
[ -f $N/date.h ] || printf 'char datestring[] = "Tue Dec  1 2026";\n' > $N/date.h

FLAGS="-fno-inline -fno-lto -ffunction-sections -fdata-sections -std=gnu89 -w
 -Wno-error=implicit-function-declaration -Wno-error=implicit-int
 -Wno-error=int-conversion -Wno-error=incompatible-pointer-types
 -Wno-error=return-type -include $S/spike_compat.h -I$S"

# compile SRCDIR OUTDIR: every .c to OUTDIR/asm; -Os and -O1 are fallbacks
# for modules that the backend cannot compile at -Oz.
compile() {
    src=$1; out=$2
    rm -rf "$out"; mkdir -p "$out/asm" "$out/err" "$out/excluded"
    ok=0; bad=0; lower=""
    for f in "$src"/*.c; do
        n=$(basename "$f" .c | tr '.' '_')
        good=0
        for opt in -Oz -Os -O1; do
            if $CC $opt $FLAGS -I"$src" -S "$f" -o "$out/asm/$n.s" 2> "$out/err/$n.txt"; then
                good=1
                [ "$opt" != "-Oz" ] && lower="$lower $n($opt)"
                break
            fi
        done
        if [ $good = 1 ]; then ok=$((ok + 1)); rm -f "$out/err/$n.txt"
        else bad=$((bad + 1)); rm -f "$out/asm/$n.s"; fi
    done
    echo "compiled: $ok  failed: $bad  below -Oz:${lower:- none}"
    echo "failed: $(ls "$out/err" | sed 's/\.txt$//' | tr '\n' ' ')"
}

# sizes SRCDIR: target sizes of the heap-allocated structures.
sizes() {
    cat > "$W/szprobe.c" <<'EOF'
#include "hack.h"
#define S(n, t) const unsigned sz_##n = sizeof(t);
S(obj, struct obj)
S(monst, struct monst)
S(rm, struct rm)
S(you, struct you)
EOF
    $CC -Oz $FLAGS -I"$1" -S -emit-llvm "$W/szprobe.c" -o "$W/szprobe.ll" 2> "$W/szprobe.err" \
        && grep -o '@sz_[a-z_]* = [^,]*constant i16 [0-9]*' "$W/szprobe.ll" \
           | sed 's/@sz_\([a-z_]*\) = .*i16 \([0-9]*\)/\1=\2/' | tr '\n' ' '
    echo
}

echo "===== Hack 1.0.3"
compile $H "$W/out-hack"
for m in makedefs hack_ioctl hack_tty hack_termcap hack_unix; do
    [ -f "$W/out-hack/asm/$m.s" ] && mv "$W/out-hack/asm/$m.s" "$W/out-hack/excluded/"
done
python3 "$TOOLS/basesum.py" "$W/out-hack/asm" "Hack 1.0.3"
printf '  struct sizes: '; sizes $H
echo "  levl[ uses: $(cat $H/*.c | grep -o 'levl\[' | wc -l)"

echo "===== NetHack 1.3d"
compile $N "$W/out-nh13d"
for m in makedefs ioctl unixtty unixunix unixmain pcmain pctty pcunix msdos termcap dump livelog; do
    [ -f "$W/out-nh13d/asm/$m.s" ] && mv "$W/out-nh13d/asm/$m.s" "$W/out-nh13d/excluded/"
done
python3 "$TOOLS/basesum.py" "$W/out-nh13d/asm" "NetHack 1.3d"
printf '  struct sizes: '; sizes $N
echo "  levl[ uses: $(cat $N/*.c | grep -o 'levl\[' | wc -l)"
