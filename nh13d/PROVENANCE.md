# NetHack 1.3d source: provenance

This folder holds NetHack 1.3d (1987), the base chosen for the RP6502 port on
2026-12-01 (see [NEXT_STEPS.md](../NEXT_STEPS.md)).

- **Imported from:** <https://github.com/k21971/NetHack13d>, commit
  `3558fb3db474828a7dd97acc84a84a850f6a36be` (2022-07-04), tracked files only.
- **Left out:** `make.exe.uu` and `nansi.sys.uu` (uuencoded DOS binaries),
  and `Makefile`, which upstream keeps as a symlink to `Makefile.unix`.
- **Upstream `.gitignore`:** it lists `onames.h`, although upstream tracks
  that file. It is tracked here too (added with `git add -f`).
- **What that copy is:** the "revived" 2007 build of 1.3d for modern Linux
  (see `README.revived`), plus additions for a public game server: dump logs,
  a live log, an extended score log and simple mail. The RP6502 build turns
  those additions off.
- **Import commits:** `47c7cc54e` and `b539471cd` contain the upstream files
  unchanged, so `git diff b539471cd -- nh13d` shows every port change.

## Terms

The source carries no license file. Its files are marked "Copyright (c)
Stichting Mathematisch Centrum, Amsterdam, 1985", from the Hack 1.0.3 base.
NetHack 1.3d was posted to Usenet (comp.sources.games) in 1987 for free
distribution. Hack 1.0.3 itself was later released under a BSD license, and
NetHack adopted the NetHack General Public License with version 3.0.

This repository is private. Check the terms again before publishing this
folder or a ROM built from it.
