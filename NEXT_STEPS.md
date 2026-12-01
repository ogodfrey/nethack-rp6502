# NetHack RP6502 port: continuation handoff

Snapshot: 2026-10-30. This is the handoff for continuing the NetHack 3.6.7
port on another machine. The private repository is
`ogodfrey/nethack-rp6502`, and `rp6502` is its default branch.

The goal is a playable game on the [Picocomputer RP6502](https://picocomputer.github.io/),
including its emulator and hardware. The 65C02 has a 64 KiB address space
that includes I/O; the additional 64 KiB XRAM is accessed through portals and
cannot execute code.

## Reassessment (2026-12-01): change the starting point

This section supersedes the plan below where they conflict.

**Assessment of the 3.6.7 retrofit.** The best link (one 8 KB overlay slot)
uses 87,192 B of 64,768 B, so it is 22.4 KB over. That figure leaves out the
heap and the call stack. On the target `struct obj` is 44 B and `struct monst`
is 74 B, so a normal level needs an estimated 12 to 16 KB of heap, plus a few
KB of stack. The real gap is about 36 to 42 KB. The savings still named total
about 32 KB at best (12 KB measured: `rooms`, the object grid, `obufs`; 20 KB
unverified), and XRAM is full. The game has never run on the emulator or on
hardware. Continuing the same way is not expected to close the gap.

**Decision (user, 2026-12-01).** Measure smaller, earlier versions of the game
through the same pipeline, then choose a base. The platform layer carries
over: the overlay packer and runtime, the string store, the XRAM accessors,
the file layer, and the host harness with autoplay.

**Measurement.** [basespike.sh](sys/rp6502/tools/basespike.sh) clones the
sources outside this repository, compiles every module to llvm-mos assembly
with the game's flags, and summarizes them with
[basesum.py](sys/rp6502/tools/basesum.py). Nothing was linked or run. Sources:
`Critlist/restoHack` at `3c1c481` (its `docs/historical/original-source`,
the original Hack 1.0.3) and `k21971/NetHack13d` at `3558fb3`. Compiler:
llvm-mos `a5c31b24a`.

| | NetHack 3.6.7 (today) | NetHack 1.3d | Hack 1.0.3 |
|---|---|---|---|
| Code, held on disk as overlays | 2.77 MB | 296 KB | 232 KB |
| Largest function | 8 KB after splits | 5.9 KB | 6.0 KB |
| String literals | 10.3 KB still in RAM | 50.1 KB | 34.0 KB |
| Static data without strings | about 44 KB in RAM, 58 KB in XRAM | 30.3 KB | 14.0 KB |
| `struct obj` / `struct monst` | 44 / 74 B | 38 / 89 B | 30 / 45 B |
| Uses of `levl[` | converted | 236 | 171 |

RAM estimate against 64,768 B, with 25.4 KB of resident code (carried over
from the 3.6.7 link, not measured for these bases), a 2.2 KB static stack and
one 8 KB slot:

- **Hack 1.0.3:** 15.0 KB is left for heap and stack with nothing moved to
  XRAM. The estimated need is 10 to 11 KB (heap 7 to 8 KB, stack about 3 KB).
  Moving `levl` (3.5 KB) and `objects` (3.3 KB) to XRAM would add 6.8 KB.
- **NetHack 1.3d:** as measured it is 1.3 KB over. Three changes leave
  20.4 KB against an estimated need of about 13 KB: drop the 7.7 KB `msgs`
  buffer (a dump-log addition of this server copy), and move `levl` (8.8 KB)
  and `objects` (5.2 KB) to XRAM with the accessor tools already written.
  This copy also stores each bitfield as a whole byte (`Bitfield` in
  `config.h`); real bitfields would shrink `struct monst` and `levl`, by an
  unmeasured amount.

The gate set beforehand was "static data plus resident code of at most about
30 KB, leaving 20 KB or more". Those two numbers did not agree with each
other. By the literal 30 KB figure neither base passes (39.4 KB and 55.7 KB).
The test that matters is whether the RAM left covers heap, stack and a slot,
and by that test Hack passes as it is and NetHack 1.3d passes after the three
changes.

Caveats:

- Sizes are estimates from assembly. The heap and stack figures are estimates
  from structure sizes, not measured peaks.
- All strings (34 KB and 50 KB) must go to the message store. `strtab.py` was
  written for the 3.6.7 sources and is untested on this K&R code.
- Left out of the totals because a port replaces them: the terminal and
  Unix/DOS files, the build tools, and the dump-log and live-log files of the
  NetHack 1.3d server copy.
- `hack.engrave.c` hits an llvm-mos backend error at `-Oz` and `-Os`
  ("unable to legalize instruction" in `doengrave`); it compiles at `-O1`.
- The cost of loading an overlay is still unmeasured.

**RP6502 releases 0.43 and 0.44.** The release notes from 0.35 to 0.44 list no
change to the size of RAM or XRAM, so the memory conclusions stand. Relevant
changes:

- 0.43: USB flash reads exceed 1.1 MB/s when `read_xram()` is called with
  16 KB or more. The overlay loader uses `lseek` and `read` into RAM today.
  An estimate for one 8 KB overlay through `read_xram()` is about 7 ms of
  storage time plus about 15 ms for the 6502 to copy it out of XRAM (about 15
  cycles a byte at 8 MHz). This is arithmetic, not a measurement.
- 0.44: the terminal is now VT420 with xterm-256color, which helps the tty
  layer.
- 0.41: emulator scripts can use every program symbol, file errors follow
  POSIX more closely, and the tools and compilers should be updated.
- Tools (updated 2026-12-01): llvm-mos is now `ae72e4984`; the previous
  `a5c31b24a` is kept beside it as `~/.rp6502/llvm-mos.a5c31b2`. The storage
  test, the XRAM plane test and `basespike.sh` give the same results with
  the new compiler. Emulator 0.44 was downloaded (checksum verified) but does
  not start in this WSL install: it needs `libpulse.so.0`. Emulator 0.42 is
  still the active one; 0.44 is kept as `rp6502-emu-0.44`. Installing the
  `libpulse0` package would enable it.

## NetHack 1.3d port: session status (2026-12-01, latest)

This section is the most recent state. Where it conflicts with the "linked
status" below, it wins. Work stopped here because the credits ran out.

**Commits.** Pushed to `origin/rp6502`: everything up to `2d790545d`. Local
only, not pushed, on `rp6502`:

- `29927ec65`: merge of the build pipeline (`nh13d/pipe`).
- `6fe8a22c2`: merge of the level map in XRAM and real bit-fields (`nh13d/lev`).
- `570fca5d2`: `ovlpack.py plan --fill PCT` and `nh13d-build.sh` pack to 94%
  of the slot by default (`FILL`), because the size estimates run about 3%
  low; and `dump_inventory` in [invent.c](nh13d/invent.c) is guarded by
  `DUMP_LOG`, since it calls `dump.c`, which is not built.

**What is verified (merged tree).**

- [levtest13.sh](sys/rp6502/tools/levtest13.sh): 0 bad of 63,382 cells.
- [bftest13.sh](sys/rp6502/tools/bftest13.sh): 0 bad of 145 bit-field checks.
- [nh13d-msgtest.sh](sys/rp6502/tools/nh13d-msgtest.sh) on the emulator:
  1,617 strings MATCH the host-side checksum.
- [nh13d-build.sh](sys/rp6502/tools/nh13d-build.sh) produces a ROM at both
  slot sizes (`OUT=build/nh13d-SLOT`):

| Slot | Overlays | Resident text / rodata / data / bss | Heap start | Stack top | Heap + stack room |
|---|---|---|---|---|---|
| 8,192 B, 1 slot | 39 (largest 7,952) | 29,533 / 12,093 / 7,653 / 13,059 | `$FC4C` | `$FF00` | 692 B |
| 6,144 B, 1 slot | 52 (largest 6,085) | 29,533 / 12,093 / 7,653 / 13,059 | `$F54C` | `$FF00` | 2,740 B |

The 8 KB row was measured before the last change to `invent.c`; the 6 KB row
is from the rebuild at the end of the session. Both are link results, not
runtime measurements. The heap and stack need is still an estimate of about
13 KB, so neither slot size is known to be enough.

**What is not verified.**

- **The game has not run.** The first emulator boot failed with "overlay
  manager: cannot read nethack.dsc". The cause was that nothing called
  `__ovl_init()`. [ovlload.c](sys/rp6502/ovl/ovlload.c) now initialises the
  overlay files from a constructor. The rebuilt ROM at 6 KB exits with
  status 0 and no output. That is unexplained, and the boot script's
  `wait "Who are you"` should have failed if the prompt never appeared. Treat
  this as unknown until the boot is rerun with stderr and the emulator log
  kept.
- **Uncommitted change.** The `ovlload.c` constructor change is not committed.
- **Calling convention** (prototypes and `stdarg`): committed on the local
  branch `nh13d/abi` as `381f2ef0b`. It is not merged and nothing has been
  built with it. Expect the merge to need work in `config.h`, `rpmain.c`,
  `rptty.c` and `proto.h`.
- **Host harness** (`nh13d/host`): not committed. Its worktree (the session
  folder's `files\wt\host`) has 14 modified files under `nh13d/` and three new
  tools: `nh13d-hostbuild.sh`, `nh13d-hostmon.c` and `autoplay13.py`. Commit it
  to `nh13d/host` before anything else touches that worktree.
- **Save and restore** (`levl_bwrite`, `levl_mread`) compile but are untested.
- **Overlay load cost** is still unmeasured.

**Blockers and risks.**

- RAM is still short. The only headroom is 692 B at an 8 KB slot. The
  remaining levers from the table in the linked status (`objects` to XRAM,
  `scanf` engine, `qsort`, `main`, twelve 256-byte buffers) are not done.
- Merge risks flagged by the level-map thread: the generated `proto.h` must
  not declare `__rm_*` before `rm.h` defines `rmref`, and the host build now
  gets bit-fields too.

**Next steps, in order.**

1. Commit the `nh13d/host` worktree to its branch (uncommitted now).
2. Commit or revert the `ovlload.c` constructor change. Rerun the boot with
   the emulator's stderr and output kept, and find out why the program exits
   with no output.
3. Review `nh13d/abi` (`381f2ef0b`), merge it into `rp6502`, and rebuild.
   Rerun `levtest13.sh`, `bftest13.sh`, `nh13d-msgtest.sh` and the build.
4. Merge `nh13d/host`, rebuild, and run the host autoplay.
5. Push the local merges once the tree is verified.
6. Free more RAM: move `objects` to XRAM, then shrink the buffers. Measure
   the real heap and stack peaks on the host.
7. Get a first level playable on the emulator. Measure overlay loads per turn.
8. Decide whether the emulator's 0.44 should be enabled (it needs
   `libpulse0`), and check the license of `nh13d/` before publishing it.

## NetHack 1.3d port: linked status (2026-12-01)

Superseded in part by the session status above: the levl move, real
bit-fields, the string store and the calling-convention work are now done or
under way, so the sizes and "next stages" below are historical.

The source is in [nh13d/](nh13d/) (see [PROVENANCE.md](nh13d/PROVENANCE.md)).
`config.h` has an RP6502 platform that is neither UNIX nor MSDOS; the
platform files are `rpmain.c`, `rptty.c` and `rpunix.c`. CMake targets:
`nh13d_objs` (all 66 modules compile) and `nh13d` (a plain link for
measurement; it fails on region overflow by design and writes `nh13d.map`).

**Nothing has run yet.** These are link results.

Plain link (`mapsizes.py build/llvm-mos/release/nh13d.map`): text 316,533,
rodata 50,011, data 7,934, bss 14,355. Every symbol resolves; the llvm-mos
library supplies the file, time and signal functions the game uses.

Overlay link with one 8 KB slot, strings left in the overlays, nothing moved
to XRAM (`ovlasm.py build/llvm-mos/release ASM nh13d_objs`, then `ovlpack.py`
`plan ASM OUT 8192 1`, `emit`, `link`): 37 overlays, 522 descriptors, 74
thunks. The resident part is **3,410 B over RAM**. For comparison, the 3.6.7
link was 22,424 B over after all its moves. Resident sizes: text 27,813,
rodata 9,381, data 7,938, bss 14,740 plus the 8,192 B slot.

Largest resident items (`mapsizes.py OUT/resident.map --top 16`), which are
the levers:

| Item | Bytes | What to do |
|---|---|---|
| `levl` (bss) | 8,800 | Move to XRAM behind accessors (236 uses) |
| `objects` (data) | 5,238 | Move to XRAM or a ROM-backed cache |
| `scanf` engine, `fscanf`, `sscanf` (text) | 4,347 | Parse the score file by hand |
| `main` (text) | 3,205 | The turn loop is inside `main`; split it out |
| `qsort` (text) | 1,809 | A small sort, as `rp6502sort.h` did for 3.6.7 |
| Twelve 256-byte static buffers (bss) | about 3,000 | Shrink `BUFSZ` where safe |
| Resident strings (rodata) | 9,147 | Names in `objects`/`mons` and shared literals; the string store takes the literals |

The first five total about 23 KB. Taking them leaves about 20 KB for heap and
stack against an estimated need of about 13 KB. Real bitfields (`Bitfield` in
`config.h` is a whole byte in this copy) would add more.

**Must be fixed before the game can run: calling convention.** The source has
no prototypes, and `pline`, `panic`, `impossible` and `error` take variable
arguments the pre-ANSI way (nine fixed pointer parameters). llvm-mos passes
pointers and integers in different registers, so an integer passed where the
callee declared a pointer arrives in the wrong place. The same applies to any
call whose argument type differs from the parameter type, such as a bare `0`
for a pointer. The fix is prototypes for every function (generated from the
definitions, for example with libclang) and real `stdarg` versions of those
four functions; the compiler then reports every mismatched call.

**Next stages.**

1. Base chosen (user, 2026-12-01): **NetHack 1.3d** is the target. Hack
   1.0.3 is the fallback if 1.3d cannot be made to fit. Done: imported,
   configured, compiled and link-measured (above).
2. Fix the calling convention (prototypes and `stdarg`), above.
3. Route strings through the string store (`strtab.py`): with one slot a
   caller's overlay is evicted during a call, so a string inside it must not
   be passed down. Literals that are stored for later (`killer`, `nomovemsg`,
   `occtxt`) must stay in RAM or be copied; the store's ring holds a string
   for eight fetches only.
4. Free RAM with the table above, starting with `levl` and `objects` in XRAM.
5. Package the ROM (overlay file, descriptors, the data files as assets) and
   get a first level playable on the emulator. Measure overlay loads per turn.
6. Run on hardware and measure turn latency.
7. Verify the whole game by comparing host and emulator autoplay runs.

## Current state

- The console/DECgraphics test ROM works. The RP6502-configured game has run
  as a native host build, including character selection, special levels, and
  save/restore.
- All target modules build with llvm-mos as the `nethack_objs` CMake target.
  **The full game is not yet linked or runnable on the RP6502.**
- [ovlpack.py](sys/rp6502/tools/ovlpack.py) and the
  [overlay runtime](sys/rp6502/ovl/) are a prototype, not yet integrated with
  the game. The small test program matched the host with two slots and with
  one slot, including forced eviction/reload. The `plan` command mentioned in
  the packer's docstring is not implemented.
- Target settings are `-Oz -fno-inline -fno-lto`. The last unlinked module
  measurements were about 2.61 MB of text, 41 KB of data, and 69 KB of BSS;
  final linked sizes can differ. The largest estimated function was about
  21 KB, and seven were over 12 KB. RAM must also hold resident code, overlay
  slots, the heap, and the stack.
- [FEASIBILITY.md](sys/rp6502/FEASIBILITY.md) has more measurements and
  history, including older NetHack 5.0 and cc65 experiments. Its XRAM table
  design is still a proposal; the `mons[]` storage and fetch mechanism is
  validated only by the `xramtest` prototype (see priority 2).

## Open items at pause (2026-11-10)

- The 25 patches from `patch.zip` are applied (commits `901889063` through
  `e3370990c`, on top of `85d3a70a2`, the mhitu.c line-ending fix).
- Full checks pass: flag-off objects, XRAM test, host build, XRAM host
  harness, and the storage test. The XRAM-tables target still fails at
  link, as documented below.
- Autoplay: patch 24 set the idle wait to 2.0 s (`--idle`). With it, a
  300-turn run exceeds the 600 s verification limit. At `--idle 0.3` the same
  run passes (exit 0, 150 s). Decide whether the 2.0 s default stays.
- Not yet checked: the XRAM-tables link with the 16-bit overlay IDs.

## Decisions in force

- **Scope: the RP6502 build is the only target.** The other ports (win32,
  Qt, Mac, Amiga, and the rest under `sys/` and `win/`) are out of scope, so
  portability constraints for them do not apply. The build uses `src/`,
  `sys/rp6502`, `sys/share/random.c`, and `win/tty`. The host builds are kept
  only as test harnesses (autoplay, the checked XRAM stand-ins).
- **Turn-based play.** Latency matters per player move, not per memory access.
  An XRAM or storage access that costs tens of cycles is acceptable if the
  whole move (vision, monsters, display) stays responsive. Measure a move on
  the target before accepting a new access path in a hot loop.
- **Consequence: XRAM is nearly full.** The fixed tables use about 54 KB of
  the 64 KB XRAM: `mons[]` 19.9 KB, `objects[]` 11.8 KB, the level map 10.1 KB,
  `lastseentyp` and `SpLev_Map` 1.7 KB each, the glyph buffer 5.0 KB, and the
  vision planes 5.0 KB. The overlay directory and descriptor use the rest.
  The static RAM that remains (about 138 KB: `.rodata` 85 KB, `.bss` 44 KB,
  `.data` 9 KB, measured from the link map) cannot go to XRAM, so it lives in
  storage (read on demand, as `msg.dat` is) or is shrunk.
- **Consequence: overlays and storage streaming both fit a turn budget.** Code
  overlays (priority 4) and streamed read-only tables are the main path.
- **Cleanup done:** the non-RP6502 port directories were removed (commit
  3ee0142f3). `sys/share` and `win/tty` stay.

## Set up the new machine

Authenticate to GitHub for the private repository, then clone it:

```sh
git clone --branch rp6502 https://github.com/ogodfrey/nethack-rp6502.git
cd nethack-rp6502
```

The commands below assume a Linux/POSIX development environment with a host C
compiler, Python 3, CMake 3.28 or newer, and a working RP6502-capable
llvm-mos SDK, including its platform files. Put its `bin` directory on
`PATH`; `MOS_BIN` can point the overlay packer at that directory explicitly.
Install `rp6502-emu` for target tests. See the
[RP6502 SDK](https://picocomputer.github.io/sdk.html) for installation.
The previously tested compiler was llvm-mos commit
`a5c31b24a97cc16c582d124167e29e3da8946581`, with matching RP6502 SDK
platform files.

```sh
cmake --preset llvm-mos/Release
cmake --build build/llvm-mos/release --target nethack_objs --parallel

sys/rp6502/tools/hostbuild.sh
(
  cd build/host
  NETHACKDIR=play ./nethack
)
```

`hostbuild.sh` recreates `OUTDIR/play`, so back up saves or choose a fresh
output directory before rebuilding. Use a relative `NETHACKDIR` as above:
the current host port truncates paths to `PATHLEN` (64), and a long absolute
path can cause startup to reject the game directories.

## Reproduce the overlay test

The following builds the test from tracked sources, compares emulator output
with a host build, and requires forced eviction in the one-slot case. It
assumes `mos-rp6502-clang` and `rp6502-emu` are on `PATH`.

```sh
(
  set -eu
  MOS_CC="$(command -v mos-rp6502-clang)"
  MOS_BIN="$(dirname "$MOS_CC")"
  export MOS_BIN
  OUT="$(mktemp -d "${TMPDIR:-/tmp}/nh-overlay.XXXXXX")"
  mkdir -p "$OUT/asm"
  for src in sys/rp6502/ovl/test/ot_*.c; do
    "$MOS_CC" -Os -fno-lto -ffunction-sections -fdata-sections \
      -S "$src" -o "$OUT/asm/$(basename "$src" .c).s"
  done
  cc -o "$OUT/host" sys/rp6502/ovl/test/ot_*.c
  "$OUT/host" > "$OUT/expected.txt"
  for slots in 2 1; do
    python3 -c 'import json,sys; p=json.load(sys.stdin); p["nslots"]=int(sys.argv[1]); json.dump(p,sys.stdout)' \
      "$slots" < sys/rp6502/ovl/test/plan.json > "$OUT/plan.json"
    python3 sys/rp6502/tools/ovlpack.py emit "$OUT/asm" "$OUT/plan.json" "$OUT/out-$slots"
    python3 sys/rp6502/tools/ovlpack.py link "$OUT/out-$slots"
    rp6502-emu "$OUT/out-$slots/program.rp6502" --headless --phi2 0 > "$OUT/target.txt"
    tr -d '\r' < "$OUT/target.txt" > "$OUT/normalized.txt"
    sed '$d' "$OUT/normalized.txt" > "$OUT/comparable.txt"
    diff -u "$OUT/expected.txt" "$OUT/comparable.txt"
    if [ "$slots" -eq 1 ]; then
      tail -n 1 "$OUT/normalized.txt" | grep -E '^loads [0-9]+ forced [1-9][0-9]*$'
    else
      tail -n 1 "$OUT/normalized.txt" | grep -E '^loads [0-9]+ forced [0-9]+$'
    fi
  done
  echo "Test output: $OUT"
)
```

The earlier two-slot run reported 29 loads/11 forced evictions; the one-slot
run reported 2,511 loads/1,250 forced evictions. Counts may vary with the
compiler. Turn this into a maintained automated test and extend it for ABI
preservation, callbacks, tail calls, and pointers to overlay-owned data.

## Overlay integration status (2026-11-01)

Measured on the whole game (`sys/rp6502/tools/ovlasm.py build/xramobj
build/ovl/asm-xram`, then `ovlpack.py stats`):

- Text is 2.77 MB. The largest functions are `readobjnam` (23.7 KB),
  `hmon_hitmon` (17.9 KB) and `parseoptions` (16.9 KB), so a slot must hold
  at least 24 KB unless those functions are split.
- Static data is about 116 KB (rodata 64 KB, bss 43 KB, data 9 KB, the
  linker's kept sections). It cannot coexist with 24 KB of slots in 64 KB of
  RAM, so the overlay plan alone cannot make the game run.
- `ovlpack.py plan ASMDIR OUTDIR SLOT_BYTES NSLOTS` (new) packs functions in
  source order into overlays. With 24 KB slots it makes 123 overlays and
  keeps only `main` and the `__` runtime resident. `emit` runs on it.
- Descriptors (2,810 at 3 bytes, about 8.4 KB) no longer need XRAM. They sit
  in a ROM file (`nethack.dsc`) in blocks of 21 (134 blocks), and a 4 KB XRAM
  cache at $F000 holds 64 lines of 64 bytes, direct-mapped by block number.
  A miss reads one block through `lseek`/`read_xram`. Each call site encodes
  `.byte BLK, OFF`. Verified in the emulator on the test plan (2 and 1 slots,
  with 21 and 2 descriptors per block). The conflict path (blocks b and b+64
  share a line) is not exercised by the test, and miss latency is unmeasured.
- Real-game link with 2 slots of 12288 bytes (`plan ... 12288 2`): emit and the
  descriptor build succeed; `link` now fails only on RAM overflow (`.data`
  +18.7 KB, `.bss` +84 KB, `.noinit` +111 KB), which is the known budget
  problem. `emit` rejects slot tables whose page offsets exceed a byte.
- The planner still ignores the call graph. A PROFILE=1 cgprof input could
  reduce descriptor count further, but it is no longer required to fit XRAM.
- Still open: the call-graph input, a smaller descriptor encoding or a
  smaller count, splitting the largest functions to shrink the slot, and the
  static-data moves listed under priority 3.

## Memory budget (2026-11-01): what must move

Two 64 KB memories: CPU RAM and XRAM. Measured needs (XRAM-tables build):

- XRAM fixed tables: about 55 KB (mons 19.9, objects 11.8, level map 10.1,
  glyph buffer 5.0, vision planes 5.0, lastseentyp and SpLev 3.4). Free: about
  5 KB at $EC30-$FFFF. Overlay descriptors need about 7.9 KB more. The level
  list heads (`level.objects`/`level.monsters`, 6.7 KB) also need XRAM. XRAM
  cannot take them.
- CPU RAM: `.bss` 43 KB and `.data` 9 KB are mutable; `.rodata` 64 KB is
  read-only. Overlay slots need at least 24 KB (readobjnam). The resident
  code, stack and system area need more on top.

So read-only data (rodata, about 64 KB) must move to storage (ROM assets,
streamed on demand like `msg.dat`). Mutable state has no storage home, so
`.bss` (43 KB) must shrink, and XRAM cannot absorb more. The largest `.bss`
items: `level` list heads 6.7 KB, `rooms` 5.2 KB, `could_see` 3.4 KB, `obufs`
3.1 KB, `fqn_filename_buffer` 2.0 KB, sp_lev stack 1.7 KB, `u` 1.4 KB,
`nextmbuf` 1.3 KB, `mvitals` 1.1 KB, `blstats` 1.1 KB.

Decisions (2026-11-01, user): do (1) split the functions over 12 KB, and (2)
page the per-level data through a RAM cache, backed by per-level files on the
card. Feature removal (3) is not in scope. Status: the splits done so far are special_handling and parseoptions
(options.c), sp_level_coder (sp_lev.c, the opcode switch from SPO_COPY on
moved to sp_coder_rest) and seffects (read.c, the cases from SCR_CREATE_MONSTER
on moved to seffects_rest). Measured with ovlpack.py plan at 12288 bytes, five
functions were over the slot: readobjnam (23.7 KB), hmon_hitmon (17.9),
m_move (16.5), hitmu (13.8) and dokick (13.1). Part 2 (0053131fe) split all
five; ovlpack.py plan now reports none over 12 KB. Verified by the full check
set. Autoplay (wizard, seeds 2 and 3, 2000 turns) was clean after the
getmattk fix (9ec4fe090); the earlier "Program in disorder" and "Breath
weapon 126" lines came from getmattk returning a stack pointer.
(2) is not yet changed: the
per-level state is rooms (5.2 KB, 199 uses), the object and monster list heads
(6.7 KB, 128 uses), and could_see (3.4 KB). Paging each in 512-byte pages with
a small cache saves about 13 KB minus the cache; the cost is one card read per
miss, which must be measured on the host (count misses per move) first.

miss, which must be measured on the host (count misses per move) first.

## Host autoplay determinism (2026-11-06)

- `NETHACK_RNG_SEED` fixes the game RNG on the host, and `ubirthday` is pinned under it (`6c9892bd8`).
- Autoplay used a 0.3 s idle threshold, so keys landed mid-computation and identical seeds drifted (Samurai, Priestess, Monk). Default is now 2.0 s (`--idle`). Two 100-action runs with seed 2 were byte-identical with 0 impossible-message matches.
- Still open: seed 2 overload loop (see below). Use fresh play dirs per run.
- Overflow with one 8 KB slot: 22,424 B. The port does not fit yet.

## could_see differential (2026-11-06)

- Pre-change `4647c6b82` and HEAD `cd2d5ff72` were both built with the seed override (the earlier pre-change run was time-seeded and invalid).
- Seed 2, `NETHACK_RNG_SEED=12345`: the first 500 RNG draws are identical. The 2000-action autoplay logs are byte-identical through the 7200 s cap, with Monk on both sides.
- Both builds show the same "collapse under your load" lines (43 each). The overload loop is therefore not a could_see regression. It predates the move and is an autoplay or game behavior to investigate separately.
- Result: the could_see XRAM move is behavior-preserving for this run.

## Memory status (2026-11-02): measured shortfall

Measured at cd31f3707 (2-slot link, `build/ovl/real-xram/resident.map`):

- Resident data is about 88.7 KB against a 40.2 KB budget (64,768 B RAM minus
  24,576 B of overlay slots). Overflow: 48,543 B.
- Section totals: `.text` 25.4 KB (mostly libc stdio/malloc/string, soft-float
  and compiler runtime), `.rodata` 10.3 KB (strings 10.2 KB), `.data` 9.1 KB,
  `.bss` 41.8 KB, `.noinit` 26.8 KB (slots 24.6 KB, static stack 2.2 KB).
- XRAM: about 58 KB used, about 6 KB free in fragments. Nothing more fits.
- Largest mutable items: `level` pointer grids 6.7 KB, `rooms` 5.2 KB,
  `could_see` 3.4 KB, `obufs` 3.1 KB, `fqn_filename_buffer` 2.0 KB.
- Static `.data` tables: `boolopt` (609 B), `compopt` (640 B), `extcmdlist`
  (1.2 KB), `loadsyms` (1.1 KB), `obj_descr` (1.8 KB), `artilist` (1.4 KB).
  `boolopt`, `compopt`, `extcmdlist` and `loadsyms` hold pointers to RAM
  variables, strings and functions, so they cannot be streamed as plain data.
  Streaming them needs ID-based rewrites with many call-site changes.
- Best case from the levers above (grids, rooms, could_see, a 1-slot overlay,
  obufs, fqn buffer) is about 40 KB against the 48.5 KB overflow. The rest
  needs `.rodata` strings or feature removal.

Update after the native file layer (`c7f5f4ac6`) and the in-game help removal:

- stdio is replaced by `rp6502file.c` on RP6502. Console stdio stays linked.
 Saving about 2.6 KB against the earlier estimate of 5 KB.
- Help removal: `dohelp`, `dokeylist`, `option_help`, `show_menu_controls`
 and the `?` key binding are gone. Saves about 0.5 KB of RAM. Literal strings
 are in ROM, so most of the saving lands in `.text`.
- Link at the help-removal commit: 110,239 B used against a 64,768 B budget.
 Overflow is 45,471 B, down from 45,983 B.
- Host autoplay (seeds 2 and 3, wizard, 2000 turns, 900 s): no abort, 0
 impossible messages.

- 8 KB overlay slots (`d7b3efc2e` splits, `afe920434` 16-bit IDs). The
  overlay ID is now 16 bits, the descriptors are 4 bytes, and the packer makes
  341 overlays with 16 descriptors per XRAM block. Link overflow falls to about
  37.5 KB (`.noinit` 37,535 B), down from 45,471 B at 12 KB. The 16-bit runtime
  is link-checked only and has not run on RP6502 hardware.
- Split functions were checked with host autoplay (seeds 2 and 3, 2000 actions,
  0 impossible messages). Splitting does not reduce resident RAM.

- One 8 KB slot (`plan ... 8192 1`, 341 overlays, same runtime): `.noinit`
  overflow falls to 29,087 B (from 37,535 B with 2 slots). Link-checked only.
  The runtime evicts a pinned caller on a nested call and reloads it on return.
  That is correct, but every cross-overlay call and return now reads from ROM.
  Hardware cost is unmeasured.

- The monsters pointer grid moved to XRAM in five column pieces (`MON_P1..P5`,
  `rpl_mon_get/put/clear`). One-slot `.noinit` RAM falls to 90,523 B of 64,768 B
  (139.77%), a saving of 3,332 B. Overflow is 25,755 B. Host XRAM harness
  (checked accessors), autoplay seed 2, 2000 actions: 0 impossible messages,
  0 out-of-range accessor aborts.

- Packed XRAM tables (`rp6502pack.h`): `lastseentyp` uses 6-bit packing
  (MAX_TYPE is 36, so 4 bits is not enough), SpLev_Map uses bits, and the
  glyph buffer uses 2 B per entry. Frees about 3.6 KB of XRAM. Host
  round-trip test: 5,040 checks, 0 bad.
- could_see moved to XRAM ($CA7E–$D79D, `rpv_cs_get/put`). One-slot RAM falls
  to 87,192 B of 64,768 B (134.62%). Overflow is 22,424 B, down from 25,755 B.
  The vision and light code now uses accessors (`cs_get`/`cs_put`).

Still open: about 22.4 KB of overflow with one slot. Structural work on `level`
(3.4 KB of pointer grid left in `objects[][]`), `rooms` (5.2 KB) and `obufs`
(3.1 KB) is needed, plus feature removal.

Status: paused by the user. Open decision: remove features, or change the
memory target.

## Priority next steps


1. **Re-establish the baseline** using the builds and overlay test above.
   Keep the host behavior working as target-specific changes are made. Fix the
   host path truncation or retain a tested relative-path workaround.
2. **Reduce RAM usage.** The `mons[]` and `objects[]` tables measured about
   20.6 KB and 11.8 KB respectively. Prototype moving their data to XRAM,
   using [farscan.py](sys/rp6502/tools/farscan.py) as an audit aid; it
   needs Python `libclang` and the generated host headers, and finds the host
   compiler's include directory itself. Treat its counts and findings as
   incomplete until validated. The proposed fake-address/accessor design
   needs proof for pointer identity and arithmetic, array and bitfield
   accesses, mutations, attack/name pointers, and save/restore. Do not rely
   on inaccessible RAM pointers without testing the compiler and ABI.
   Reserve a non-overlapping XRAM layout: the overlay manager uses RIA
   portal 1; its descriptor and directory addresses are set in
   [xram.h](include/xram.h) and checked by the packer.

   Prototype status: `xramtest` ([xramtest.c](sys/rp6502/xramtest.c),
   [rp6502xram.c](sys/rp6502/rp6502xram.c), [rp6502xram.h](include/rp6502xram.h))
   copies `mons[]` to XRAM at `$1000`, reads every record back through
   `pm_get()` (a 4-slot RAM fetch cache), and checksums all fields. The
   rp6502-emu output matches the host (`mons 381 sum 91d5b81f`, span 380).
   This validates the storage, portal reads, and `mons_at()` pointer
   arithmetic.

   Conversion status. With `RP6502_MONS_XRAM` defined, `mons` names the XRAM
   image in [permonst.h](include/permonst.h) via
   [rp6502xram.h](include/rp6502xram.h). Then `&mons[PM_X]` and `mons_at()`
   work unchanged, and `pm_get()` fetches the record. The mondata macros in
   [mondata.h](include/mondata.h) already call `pm_get()`. Without the flag
   (host, and the game target today), `pm_get()` is the identity, so nothing
   changes. `xramtest` also checks 29 of those macros over every monster, and
   the host and emulator outputs match (`flags b187e3ec`). The host build and
   the target `nethack_objs` build pass with the flag off.

   Still to do before the flag can be turned on for the game:
   - Direct permonst and objclass accesses are converted across `src/`
     (`pm_get()`, `pm_name()`, and `oc_get()`/`oc_set()`). Remaining direct
     reads are intentional local copies, `#if 0` blocks, or comments. With
     `-DRP6502_XRAM_TABLES=ON`, all 117 modules compile for llvm-mos.
   - Local copies of a permonst (for example `pm_copy` in passive() and
     passive_obj(), and `ymon` in attack()) must never be passed to pm_get().
     The XRAM image base overlaps program RAM, so a range check cannot tell
     a local copy from a table pointer. Only table pointers may reach pm_get().
     The host harness aborts on any such pointer, and autoplay runs it.
   - The 9 permonst writes use `pm_put`; `role.c` is the only caller.
   - The XRAM image rule exists and is proven by `xramtest`. The map is
     [xram.h](include/xram.h), CMake reads `MONS_XRAM_ADDR` from it, and the
     link writes `mons.bin` (a byproduct, `rp6502_byproduct`) with
     [elfsym.py](sys/rp6502/tools/elfsym.py), which copies the table's initial
     data from the ELF. The image is an XRAM asset, so no startup copy is
     needed. `xramtest` reads only XRAM and matches the host output.
   - For the game this still has an open cost: elfsym.py needs the table in
     the link. A RAM copy linked into the game would use RAM, so the game
     needs either a separate dump link with the same string addresses or the
     names-in-XRAM design. Decide before the game's table moves.
   - Name strings (done): `struct permonst` no longer has a name pointer.
     `mons_names[]` (RAM, src/monnames.c) holds the names, indexed like
     `mons[]`, and `pm_name(p)` reads it at `pm_index(p)`, which needs no
     fetch. `monst.c` builds both arrays from one set of `MON()` entries
     (`MONST_NAMES` selects the names). The image is now pure data:
     `mons.bin` is 382 records of 52 bytes. The target `xramtest` output
     (monster sums with names, flags, and objects) matches the host run.
     `pm_index()` aborts in the host harness on a non-table pointer.
   - Harness status: the XRAM host harness (`xramhost.sh`) builds the whole game
     with the tables at fake addresses, and autoplay runs it without aborts
     (normal, wizard-mode, and seed 5 runs). Its aborts name any direct access
     that was missed.
   - objclass (`objects[]`): converted to `oc_get()`/`oc_put()`/`oc_set()`
     across `src/` and `include/obj.h`, `objclass.h`, and `hack.h`. The table
     is a plain extern; with `RP6502_MONS_XRAM` the link gives the symbol
     `OBJS_XRAM_ADDR` (`--defsym`), and the host harness does the same with
     `-no-pie`. `xramtest` also writes `objects.bin` and checks it on target.
   - Measured by linking the whole game (`--target nethack`, excluded from
     `all` because it cannot link yet). Both configurations fail only on
     region overflow, with no undefined symbols. Sum of the modules' sections,
     before placement:
       flag off: .text 2605019, .rodata 292845, .data 40690, .bss 67137
       XRAM tables: .text 2665371 (+60 KB accessor code), .rodata 292729,
         .data 40690 in the objects (the table copies are dropped by the
         link, which the placement overflow confirms: 31668 bytes less data),
         .bss 67451.
     So the game needs about 2.6 MB of code (overlays) and about 293 KB of
     rodata, most of it strings. The rodata is the next RAM problem to plan
     for: it would need XRAM placement or a smaller string set.
3. **Budget the rest of memory.** Moving both tables alone will not make the
   measured unlinked data fit. Investigate `level`, room and display buffers,
   vision data, heap, stack, resident code, and overlay slots; measure the
   actual linked footprint as sections are eliminated or moved.
   Strings (in progress): string literals total 265 KB, almost all short
   messages (10.5k under 20 characters, 4.9k at 20–59, 71 longer), so they go
   to storage, not XRAM. Done: [strtab.py](sys/rp6502/tools/strtab.py) rewrites
   every function-body literal in `src/` (except the monster and object
   tables) to `MSG(id, "text")`, and the static tables named in
   [msgids.txt](sys/rp6502/msgids.txt) to `MSGID(id)`. The text is in
   `msg.dat`/`msg.idx`, read by [msgfetch.c](sys/rp6502/msgfetch.c) with
   open/lseek/read. Every build uses the rewrite: CMake `nethack_objs`
   (generated sources in the build directory), `hostbuild.sh`, and
   `xramhost.sh`, all compiled with `MSG_CHECK`, which compares each fetch with
   its literal. Verified: the full verification passes; autoplay runs; the
   storage test [msgtest.c](sys/rp6502/msgtest.c) reads all 9502 strings in the
   emulator from the ROM's named assets and matches the host checksum. The
   tables are packaged with `rp6502_asset` as `ROM:msg.dat` and `ROM:msg.idx`
   (the SDK's named-asset path, which the game opens like any file); the
   `nethack` and `msgtest` targets both carry them. The `compopt` option
   descriptions now use `MSG_ST("text")` markers (rewritten to `MSGID(n)`),
   read with `MSGTXT`; names stay in RAM because they are matched
   at runtime. The `extcmdlist` descriptions use the same marker and are read
   with `MSGTXT`; the one caller that returns a description (`key2extcmddesc`)
   copies it into a static buffer first. Still in RAM: about 44 KB of literals
   in static tables, mostly names that are matched at runtime, and the largest
   others are `loadsyms`, `roles`, `boolopt`, `propertynames`; `mons_names` and
   the object names are outside the rewrite. Next: convert the remaining
   description-type tables the same way (the compiler lists each use once the
   type changes).
   XRAM map (defined in [xram.h](include/xram.h)): `mons[]` at $1000
   (19864 bytes), `objects[]` at $6100 (11804 bytes, ending at $8F1B), the
   level map at $9000 (10080 bytes), `lastseentyp` at $B7A0 and `SpLev_Map`
   at $BE30 (1680 bytes each), the glyph buffer at $C4C0 (5040 bytes), the
   vision planes at $D880, $DF10 and $E5A0 (1680 bytes each), the overlay
   directory at $0000 and the overlay descriptor at $F000. The earlier
   overlay defaults ($8000 for the descriptor, $A000/$C000 for the directory
   and descriptor) overlapped the tables, so they moved. Compile-time checks
   in [rp6502xram.c](sys/rp6502/rp6502xram.c) and
   [rp6502lev.c](sys/rp6502/rp6502lev.c) keep the regions apart. The SDK
   reserves no XRAM; device areas (keyboard, sound, video) must be added to
   the map before the program maps them.
   Level map (done): the map `levl[][]` (`level.locations`, 1680 cells of 6
   bytes, 10080 bytes) lives in XRAM at $9000 with `RP6502_XRAM_TABLES`. All
   uses go through `lev_get()`/`lev_put()` (rm.h), which are plain RAM in the
   host build and XRAM accessors in [rp6502lev.c](sys/rp6502/rp6502lev.c)
   (target) and [rp6502xram_host.c](sys/rp6502/rp6502xram_host.c) (host
   harness, bounds-checked). Converted by
   [levrw.py](sys/rp6502/tools/levrw.py) (accesses to `levl[x][y]` become
   read calls or read-modify-write blocks), [levalias.py](sys/rp6502/tools/levalias.py)
   (local `struct rm *` aliases of one cell), and by hand (pointer walks,
   helpers that took a cell pointer: `does_block`, `cvt_sdoor_to_door`,
   `set_seenv`, `unset_seenv`, `t_warn`, `wall_angle`, and the lock and kick
   state). Verified: the host RAM build, the XRAM host harness (autoplay seeds
   1, 2, 4, 5, 6 without aborts), and the target objects with the XRAM tables
   (`nethack_objs`, `nethack` compile; link fails only on region overflow).
   `.bss` for the XRAM tables is about 55 KB (was 67 KB). `lastseentyp[][]`
   ($B7A0) and `SpLev_Map[][]` ($BE30) also moved, one byte per cell, through
   `lst_get`/`lst_put` and `splm_get`/`splm_put`. Save and restore write and
   read the maps one column at a time, the same bytes as before; a save and a
   restore round trip on the XRAM host build works. The glyph buffer `gbuf`
   (5 KB, row-major, `gb_get(row, col)`/`gb_put`) moved too. The vision
   planes moved as well: `viz_clear`, `left_ptrs` and `right_ptrs` (1680
   bytes each) are read and written through `vcl_`, `lpt_` and `rpt_`
   accessors in [vision.c](src/vision.c), converted by
   [visrw.py](sys/rp6502/tools/visrw.py). `cs_rows0/1` and `could_see` (3360
   bytes, the double-buffered visibility rows that `viz_array` points into)
   stay in RAM: `cansee()` and `couldsee()` read them through row pointers
   from about 30 places outside vision.c, so they need their own pass.
   On the target, [planetest.c](sys/rp6502/planetest.c) writes a pattern to
   every cell of every XRAM plane and reads it back: `planes: 0 bad of 16800`.
   The accessors use the portal registers directly (`RIA.addr0`, `RIA.rw0`)
   instead of `xram0_read`/`xram0_write`. The cost of those accessors is
   estimated, not measured: each vision access is a portal access with address
   setup, and vision runs on every move. Measure it on the target before
   deciding whether the cs rows should follow. Still in RAM: `rooms` (5 KB),
   `obufs` (3 KB, `char *` text buffers), `cs_rows0/1` and `could_see` (3.4 KB),
   and the per-cell object and monster list heads (3360 bytes each, pointers
   to RAM structures). `STATUS_HILITES` is off for the RP6502 build
   (`rp6502conf.h`): its entries are linked by pointers, and the feature is
   not worth its RAM here; `botl.c` skips the highlight-rule checks without
   it. That also shrank `.text` by about 48 KB. `.bss` is now about 41 KB.
   Open: one SIGSEGV in the XRAM host harness (seed 1, during a prayer,
   after the glyph-buffer move). It has not reproduced in 14 further runs or
   under gdb, and no core file was written. If it recurs, take a core dump
   and check the glyph buffer and the prayer path first.
   Budget plan (measured from the linker's kept sections with
   [mapsizes.py](sys/rp6502/tools/mapsizes.py) on the map that CMake writes to
   `build/.../nethack.map` in the XRAM-tables configuration):
   `.text` 2,771,808 bytes (overlays), `.rodata` 71,220 bytes, `.data` 9,040
   bytes, `.bss` 44,092 bytes (measured after the boolopt, compopt and
   extcmdlist conversions; kept literal bytes 36,622). The earlier figure of 41 KB of `.data` counted
   the RAM copies of `mons[]` and `objects[]` that the linker drops, so the
   static RAM is about 138 KB, and `.rodata` is most of it. The 64 KB CPU
   address space must also hold the stack, the zero page and system area,
   resident code, and overlay slots, so the static data has to drop to a few
   tens of KB. The largest parts, in order:
   - `.rodata` (73 KB): about 40 KB of literal names and text still in RAM
     (the `compopt`, `extcmdlist`, `boolopt`, role names and similar tables keep
     their names; `mons_names` and the object names are outside the rewrite),
     plus the const structure tables (`roles`, `races`, `defsyms`,
     `def_monsyms`, `shtypes`, and others). Storage streaming is the plan
     (decided 2026-11-01): packaged as ROM assets and read on demand. Names
     are matched at run time, so they need a fetch slot and a copy-out, not a
     plain `MSGID`. Progress on the names sweep: `developers[]` (mplayer.c,
     116 bytes) is converted through `msgids.txt` and `MSGTXT` at each use;
     `propertynames[]` (timeout.c, 67 names) is converted with an `MSG_ST`
     marker per name, a `msgid_t` field and a `MSGNULL` sentinel, and each
     loop copies the name into a `PROPNAME_LEN` buffer with
     `prop_name_text()`. Its `#timeout` and `#wizintrinsic` paths compile and
     pass the autoplay, but were not run interactively (the test driver could
     not reach the extended-command prompt); check them by hand in wizard
     mode. `spellings[]` (objnam.c, 34 alternate names) is converted the same
     way, and a wizard-mode wish for "silver sabre" returns the silver saber
     on the host (wishtest.py). `spkeys_binds[]` (cmd.c, 39 names; the
     no-name entries are `MSGNULL`) is converted, and its one name comparison
     copies the text with `MSGTXT`. `colornames[]` (options.c, 26 names) is
     converted too; `clr2colorname()` copies its result into a static buffer,
     since its callers keep the pointer past other messages. `wc_options[]`
     and `wc2_options[]` (options.c, 46 names; `struct wc_Opt` in winprocs.h
     now has a `msgid_t` name) are converted: each `set_option_mod_status`
     call copies the name first (`opt_name_copy`), and the `strcmp` checks read
     it with `MSGTXT`. They compile and pass the verification, but no test sets
     a window option at run time. Menus are safe
     with `MSGTXT` pointers: the tty port copies the text in `add_menu`.
     `loadsyms[]` (drawing.c, 185 names) is converted with a single
     `msgid_t name` field: `struct symparse` has no dynamic entries. The
     `dupstr()` in `files.c` (about line 3377) fills a `struct symsetentry`,
     not a `symparse`, and all `symparse` entries are static. `match_sym`
     (options.c) reads the name with `MSGTXT`. The build and storage test pass;
     no run-time symbol-option test has been done yet. `boolopt[]` (options.c,
     about 40 names) is converted through `msgids.txt`: `name` is a `msgid_t`,
     the sentinel is `MSGNULL`, and `BOOLNAME(i)` gives the text (0 past the
     end) only for immediate uses. A name held across other fetches must be
     copied with `msg_copy()` (`opt_name_at()` and the parse and do-set
     sites do this). The first version held `MSGTXT` pointers across the
     `is_wc_option()`/`wc_supported()` loops, which fetch up to 46 names, so
     the checks compared against overwritten text. The full `O` menu was then
     checked by driving the host game (all six pages render). A valid name in
     `NETHACKOPTIONS` is accepted, and an unknown one reaches the config-error
     prompt (`config_error_done`). `compopt[]` (options.c, 87 names) follows the
     same pattern: `msgid_t name`, `MSGNULL` sentinel, `COMPNAME(i)` for
     immediate uses, and copies (`opt_name_at`, the do-set branch, and a
     buffer in `doset_add_menu`) where a name is held. Checked on the host:
     the full `O` menu, and selecting `fruit` raises "Set fruit to what?".
     The copy rule is the same as for boolopt (see the ring note above).
     `extcmdlist[]` (cmd.c, about 60 names; `win/tty/getline.c` also reads
     it) uses `msgid_t ef_txt`, with `EXT_TXT(p)` fetching the name at each
     use, so no text pointer is stored. The `f_text` occupation strings
     ("searching", "waiting") stay plain: `set_occupation()` keeps the pointer
     for the whole occupation, and they are file-scope arrays so strtab does
     not rewrite them. Checked on the host: `#?` lists the commands, and
     `#version` runs. `roles[]` rank names
     (117 pairs, 17 characters at most) are converted to `struct RankName`
     (`msgid_t`, `MSGNULL` for no female title). `rank_of()` copies the title
     into a static 20-byte buffer, the same way `clr2colorname()` does, so the
     result stays valid until the next `rank_of()` call; the callers use one
     result at a time. The role names (`name`, `individual`, about 160 uses)
     stay in RAM for now. `strtab.py` had a bug: `skip_space` consumed the
     newline after a comment, so a `#` line that followed a comment was not
     seen as a directive (the `#if 0` in `roles[]` then hid its markers). The
     comment branch now consumes only the comment. The rest
     are next. Plain `const char *` arrays take the msgids route;
     struct tables need a per-field `MSG_ST` marker (as `compopt` and
     `extcmdlist` do); char-array tables (`blind_writing[][21]`) need their
     own accessor. Check each use: a `MSGTXT` pointer is valid for eight more
     fetches, so copy it out before the next message.
   - `.bss` (44 KB): `rooms` (5 KB, 199 uses), `obufs` (3 KB, `char *` text
     buffers), `cs_rows0/1` with `could_see` (3.4 KB, see the vision note),
     and the per-cell object and monster list heads (6.7 KB, RAM pointers).
     `status_hilites` is off for this port.
   - `.data` (9 KB): small; the `mons`/`objects` RAM mirrors are dropped at
     link, and CMake still compiles them into `nethack_objs`. Removing those
     copies from `nethack_objs` would make the object sums match the linked
     sizes; it does not change the linked size.
   Each moved structure needs the same kind of accessor as the level map, and
   each access costs a storage or XRAM transfer. The per-access cost on the
   target is estimated, not measured; measure a whole move, not one access.
   Priority 4 (overlays) is still required for the code itself.
4. **Complete overlay packing and integration.** Implement a profile-guided
   partitioner for `ovlpack.py`, choose a RAM/slot budget, and split functions
   that exceed the chosen slot size. Test relocation, pointer lifetimes,
   callbacks, nested/forced reloads, and target ABI behavior. Generate the
   game's assembly and assets reproducibly, initialize the overlay runtime
   from the target startup, and wire packing/linking into the build. The
   packer needs `-S` assembly, not the CMake object files; the target's
   sources are `sys/rp6502/sources.txt` plus `sys/share/random.c`. An earlier
   attempt to reassemble raw `extralev.s` failed on a static named `r`;
   compiling the C file directly to an object succeeded.
5. **Generate target-compatible game data.** The host utilities in
   [hostgen.sh](sys/rp6502/tools/hostgen.sh) produce binary level and quest
   files with host-sized structures; they are suitable for the host build,
   not yet the RP6502. Generate or serialize target-sized data, package the
   ROM assets, and verify startup, level creation, gameplay, save/restore,
   and recovery in the emulator before hardware testing.

## Profiling and local-only artifacts

`PROFILE=1 sys/rp6502/tools/hostbuild.sh build/hostprof` builds the
instrumented host game. The profiler currently uses Linux/glibc facilities;
`autoplay.py` also needs Python `pexpect`, and `cgreport.py` needs
`addr2line`. For example, from `build/hostprof`, run
`CGPROF=game.cgprof python3 ../../sys/rp6502/tools/autoplay.py --turns 1500 --seed 1 ./nethack play`,
then run
`python3 ../../sys/rp6502/tools/cgreport.py ./nethack game.cgprof > callgraph.tsv`.
Repeat with varied seeds and play styles. The profiler appends and writes at
normal exit; use fresh output for each rebuilt executable. Autoplay used to
stall when the game sat at a prompt whose text had output after it; it now
answers a prompt once output has been idle, so check its exit status and the
resulting profile rather than assuming a timed-out run succeeded. Raw keyboard
polling dominated the earlier call counts, so account for that when using the
graph to choose overlays.

The prior machine's `build/hostprof/callgraph.tsv`, raw `cgprof.out`,
`build/mos/` assembly, statistics and helper scripts, and `/tmp/ot/` test
outputs are **not in Git**. Copy the call graph separately before leaving
that machine if the exact prior runs are needed, or regenerate it. Raw profile
addresses require the matching host executable. The installed llvm-mos SDK,
emulator, and Python environments are also machine-local and must be
installed or copied separately.
