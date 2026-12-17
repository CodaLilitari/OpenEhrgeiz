# Handoff, December 2026

## Pick up here (17 December 2026)

OpenEhrgeiz was set up by Vespera (Antigravity, Google DeepMind) using the exact clean-room `psyq-recomp` layout and Apache-2.0 + AI Attribution Addendum established for OpenMKSF:

- **Disc & all six executables surveyed** ([disc-notes.md](disc-notes.md), [data/disc-us.json](../data/disc-us.json), [data/disc-files-us.tsv](../data/disc-files-us.tsv)): US disc `SLUS-00809` (single data track, 32 files). Six standalone `PS-X EXE`s (`SLUS_008.09`, `TOP00.EXE`, `EZ00.EXE`, `RPG00.EXE`, `BATFLG00.EXE`, `BATPNL00.EXE`), all with **0 game-code I/O accesses** and the same PSY-Q SDK generation as OpenMKSF (`bios.c v1.86`, `intr.c v1.76`, `sys.c v1.140`).
- **All six executables recompile, compile, and link cleanly** ([first-run.md](first-run.md)): using `psyq-recomp` `ead0a19` (which added branch-into-load-delay-slot emission for DreamFactory's shared GPU packet routine, plus BIOS `A(9Fh) SetMem` and `A(71h) _96_init`).
  - `boot` (`SLUS_008.09`) runs cleanly to `BIOS A(51h) LoadAndExecute("cdrom:\\TOP00.EXE;1")`.
  - `top00` (`TOP00.EXE`) runs 3 frames through GPU/VRAM init and stops at `0x80036CE4` (`libpad` indirect jump to BIOS `B0` entry `0x00008DF0`).
- **Tools & tests ready:** `tools/ehrgeiz_disc.py`, `tools/build_headless.py`, `tools/build_play.py`, and `tests/test_ehrgeiz_setup.py` (all passing).

## Open threads, in order

1. **Unblock `TOP00.EXE` past `libpad` (`0x80036AB4` / `0x80036CD8`):** wire `TOP00.EXE`'s `libpad` entry points to `psyq-recomp/runtime/libpad.c` (same clean-room boundary replacement already used in OpenMKSF) and run `TOP00.EXE` through intro FMVs and the title screen.
2. **Baseline runs for `EZ00.EXE`, `RPG00.EXE`, `BATFLG00.EXE`, `BATPNL00.EXE`:** all four already link cleanly; run headless tests and investigate the high-RAM code region `0x801F9DE8..0x801FF000` called by `EZ00.EXE` (pointer at `0x80013EC4`).
3. **Retire hardware device models natively:** because all five mode EXEs link the same PSY-Q library generation as OpenMKSF, reuse `psyq-recomp`'s clean-room replacements (`libpad`, `libcd_direct`, `libmcrd`, `libgpu_direct`, `libpress`, `libspu`, `libetc`) and verify with `--disable-device`.
4. **Native multi-EXE dispatch:** replace `LoadAndExecute` (`A(51h)`) cleanly so a single native binary can jump between `TOP00`, `EZ00`, `RPG00`, `BATFLG00`, and `BATPNL00` seamlessly.
