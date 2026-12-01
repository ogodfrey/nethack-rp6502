#!/bin/sh
# Check on the emulator that the NetHack 1.3d string tables read back
# correctly: msgtest.c fetches every string through msgfetch.c and prints the
# count and a checksum, and the same numbers are computed here from the files.
#
#   nh13d-msgtest.sh            (after nh13d-build.sh, or after building the
#                                CMake target nh13d_objs)
#
# Environment: BUILD (default build/llvm-mos/release), MOS_BIN, and EMU, the
# emulator (default $HOME/rp6502-emu/rp6502-emu).
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
BUILD=${BUILD:-build/llvm-mos/release}
EMU=${EMU:-$HOME/rp6502-emu/rp6502-emu}
cd "$ROOT" || exit 1
CC=${MOS_BIN:+$MOS_BIN/}mos-rp6502-clang
MSG=$BUILD/gen/nh13dmsg
[ -f "$MSG/msg.dat" ] || { echo "no $MSG/msg.dat: build nh13d_objs first"; exit 1; }
O=$BUILD/nh13d-msgtest
rm -rf "$O"; mkdir -p "$O"
$CC -Os -DRP6502 '-DMSG_DIR="ROM:"' -Inh13d -o "$O/msgtest" \
    sys/rp6502/msgtest.c sys/rp6502/msgfetch.c 2> "$O/cc.log" \
    || { echo "compile failed; see $O/cc.log"; exit 1; }
for a in msg.dat msg.idx; do
    python3 tools/rp6502.py create -a $a -o "$O/$a.rp6502" "$MSG/$a" || exit 1
done
python3 tools/rp6502.py create -a file -r file -o "$O/msgtest.rp6502" "$O/msgtest" \
    "$O/msg.dat.rp6502" "$O/msg.idx.rp6502" || exit 1
"$EMU" "$O/msgtest.rp6502" --headless --phi2 0 | tr -d '\r' > "$O/target.txt"
python3 - "$MSG" > "$O/expected.txt" <<'EOF'
import struct
import sys

d = sys.argv[1]
idx = open(d + '/msg.idx', 'rb').read()
dat = open(d + '/msg.dat', 'rb').read()
offs = struct.unpack('<%dI' % (len(idx) // 4), idx)
total = 0
for a, b in zip(offs, offs[1:]):
    for c in dat[a:b - 1]:
        total = (total * 31 + c) & 0xFFFFFFFF
    total = (total * 31) & 0xFFFFFFFF
print('msgs %d sum %08x' % (len(offs) - 1, total))
EOF
echo "expected: $(cat "$O/expected.txt")"
echo "target:   $(head -n 1 "$O/target.txt")"
if [ "$(cat "$O/expected.txt")" = "$(head -n 1 "$O/target.txt")" ]; then
    echo MATCH
else
    echo MISMATCH
    exit 1
fi
