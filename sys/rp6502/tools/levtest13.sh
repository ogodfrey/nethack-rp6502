#!/bin/sh
# Build the level-map self-check of NetHack 1.3d (sys/rp6502/levtest13.c with
# nh13d/rplev.c) and run it on the RP6502 emulator.
#
#   levtest13.sh [OUTDIR]
#
# OUTDIR defaults to build/levtest13 under the top of the tree. The test
# passes when the last line is "levl: 0 bad of N"; the exit code is the
# program's (0 when nothing is bad).
#
# The compiler is mos-rp6502-clang from $MOS_BIN, or from PATH if MOS_BIN is
# not set; the emulator is $RP6502_EMU (default /root/rp6502-emu/rp6502-emu).
# The options are those of the nh13d_objs target in CMakeLists.txt, so that
# the accessor functions tested are compiled as they are for the game.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
TOP=$(cd "$HERE/../../.." && pwd)
OUT=${1:-$TOP/build/levtest13}
CC=mos-rp6502-clang
[ -n "$MOS_BIN" ] && CC=$MOS_BIN/mos-rp6502-clang
EMU=${RP6502_EMU:-/root/rp6502-emu/rp6502-emu}

mkdir -p "$OUT/save"
"$CC" -Oz -fno-inline -fno-lto -std=gnu89 -w \
    -Wno-error=implicit-function-declaration -Wno-error=implicit-int \
    -Wno-error=int-conversion -Wno-error=incompatible-pointer-types \
    -Wno-error=return-type \
    -DRP6502 -I"$TOP/nh13d" -o "$OUT/t" \
    "$TOP/sys/rp6502/levtest13.c" "$TOP/nh13d/rplev.c"
python3 "$TOP/tools/rp6502.py" create -a file -r file -o "$OUT/t.rp6502" "$OUT/t"
# The test file goes to the emulator's save folder; XRAM starts with a
# random fill, so nothing reads back as 0 by accident.
cd "$OUT/save"
exec "$EMU" "$OUT/t.rp6502" --headless --phi2 0 --save-dir "$OUT/save"
