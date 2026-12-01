#!/bin/sh
# Build the NetHack 1.3d ROM for the RP6502 in one step.
#
#   nh13d-build.sh [SLOT_BYTES [NSLOTS]]        default: 8192 1
#
# Run it from anywhere; it works in the repository that contains it. It needs
# mos-rp6502-clang on PATH (or MOS_BIN set to its bin folder), cmake, python3
# and a host cc. Steps:
#   1. CMake target nh13d_objs: strtab.py rewrites the call-argument strings
#      to message ids and writes msg.dat/msg.idx; the modules are compiled.
#   2. The host-built makedefs writes the rumors and data files.
#   3. ovlasm.py, then ovlpack.py plan/emit/link: the resident program, the
#      overlay file and its descriptors, and the ROM with every asset.
# The result is OUT/program.rp6502, and OUT/resident.map shows what is in RAM.
#
# Environment:
#   BUILD     CMake build folder (default build/llvm-mos/release)
#   OUT       output folder (default build/nh13d)
#   RESIDENT  functions kept out of the overlays, as ovlpack.py plan
#             --resident takes them (default: the string reader and the key
#             reader, which are called from everywhere)
#   FILL      how full the planner packs each overlay, in percent of the slot
#             (default 94: its size estimates run about 3% low)
#
# If the resident part does not fit RAM, the link step fails after writing
# OUT/resident.map; the script then prints the sizes and exits 1.
ROOT=$(cd "$(dirname "$0")/../../.." && pwd)
SLOT=${1:-8192}
NSLOTS=${2:-1}
BUILD=${BUILD:-build/llvm-mos/release}
OUT=${OUT:-build/nh13d}
RESIDENT=${RESIDENT:-sys_rp6502_msgfetch/*,rptty/rp_getch}
FILL=${FILL:-94}
T=sys/rp6502/tools
cd "$ROOT" || exit 1
if [ -z "$MOS_BIN" ]; then
    MOS_BIN=$(dirname "$(command -v mos-rp6502-clang)") || { echo "mos-rp6502-clang is not on PATH"; exit 1; }
fi
export MOS_BIN

[ -f "$BUILD/CMakeCache.txt" ] || cmake --preset llvm-mos/Release > /dev/null || exit 1
cmake --build "$BUILD" --target nh13d_objs --parallel > "$BUILD/nh13d_objs.log" 2>&1 \
    || { echo "compile failed; see $BUILD/nh13d_objs.log"; grep ' error' "$BUILD/nh13d_objs.log" | head -n 10; exit 1; }
MSG=$BUILD/gen/nh13dmsg

rm -rf "$OUT"; mkdir -p "$OUT/dat"
# makedefs reads and writes fixed names in the current folder.
cp nh13d/rumors.base nh13d/rumors.kaa nh13d/rumors.mrx nh13d/data.base "$OUT/dat/"
cc -std=gnu89 -w -o "$OUT/dat/makedefs" nh13d/makedefs.c nh13d/alloc.c 2> "$OUT/dat/cc.log" \
    || { echo "host makedefs failed; see $OUT/dat/cc.log"; exit 1; }
(cd "$OUT/dat" && ./makedefs -r && ./makedefs -d) || { echo "makedefs could not write rumors or data"; exit 1; }

python3 $T/ovlasm.py "$BUILD" "$OUT/asm" nh13d_objs | tail -n 1
# The literals that strtab.py left in the code are the ones the game may
# store, so they must not live in an overlay: --strings-resident.
python3 $T/ovlpack.py plan "$OUT/asm" "$OUT" "$SLOT" "$NSLOTS" --resident "$RESIDENT" --strings-resident --fill "$FILL" || exit 1
python3 $T/ovlpack.py emit "$OUT/asm" "$OUT/plan.json" "$OUT" || exit 1
ASSETS="--asset msg.dat=$MSG/msg.dat --asset msg.idx=$MSG/msg.idx
 --asset rumors=$OUT/dat/rumors --asset data=$OUT/dat/data
 --asset help=nh13d/help --asset hh=nh13d/hh"
if python3 $T/ovlpack.py link "$OUT" $ASSETS > "$OUT/link.log" 2>&1; then
    tail -n 1 "$OUT/link.log"
    python3 $T/mapsizes.py "$OUT/resident.map"
    ls -l "$OUT/program.rp6502" | awk '{print "ROM: " $NF ", " $5 " bytes"}'
else
    grep 'will not fit' "$OUT/link.log" | sed 's/^.*ld.lld: error: //' | sort -u
    [ -f "$OUT/resident.map" ] && python3 $T/mapsizes.py "$OUT/resident.map"
    echo "link failed; see $OUT/link.log"
    exit 1
fi
