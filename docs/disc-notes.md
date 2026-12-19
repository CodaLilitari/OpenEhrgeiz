# Disc notes: US, SLUS-00809

For [one-time Windows setup](windows-launcher.md#first-run), extract any compressed disc archive first. Select the CUE or raw 2,352-byte-sector BIN. The single data track holds all eight XA music files. A converted 2,048-byte-sector ISO loses XA data.

The following data was read from Andrei's copy of the US disc on 17 December 2026 with `psyq-recomp/tools/psxdisc.py`, `psyq-recomp/tools/psxscan.py`, and clean-room disassembly of the six executables.

## The image

- One data track, `MODE2/2352`, 296,584 sectors (697,565,568 bytes). CRC32 `25031f7d`, MD5 `fbf606dc28ee07459c3271010f1e9022`, SHA-1 `37c5746e0969d159f6b1111a2904e72857c252d0`, SHA-256 `5a03262090111575e1d4a46066a6f402a6f343eab361a34e99f4c853a2f183f3` ([data/disc-us.json](../data/disc-us.json)). No CD-DA audio tracks; background music uses `.XA` files.
- Primary volume descriptor: system `PLAYSTATION`, volume ID `SLUS-00809`, publisher `SQUARE`, 296,584 blocks, created `1999031123000000` (11 March 1999).
- Sector 4 carries the licence text `Licensed by Sony Computer Entertainment Amer ica`.
- `SYSTEM.CNF`: `BOOT = cdrom:\SLUS_008.09;1`, `TCB = 4`, `EVENT = 20`, `STACK = 801fff00`.

## Files

32 files, all in the root directory ([data/disc-files-us.tsv](../data/disc-files-us.tsv) has sectors, XA attributes and hashes):

- **6 `PS-X EXE` executables:** `SLUS_008.09` (28 KB boot stub), `TOP00.EXE` (411 KB title & mode select), `EZ00.EXE` (940 KB main fighting game), `RPG00.EXE` (651 KB Brand New Quest / Forsaken Dungeon), `BATFLG00.EXE` (454 KB Battle Beach / Battle Flag), `BATPNL00.EXE` (471 KB Battle Panel).
- **5 companion `.BIN` data archives:** `TOPBIN.BIN` (1.05 MB), `ALLBIN.BIN` (20.17 MB), `RPGBIN.BIN` (10.28 MB), `BFLGBIN.BIN` (2.37 MB), `PNLBIN.BIN` (2.43 MB).
- **8 `.XA` audio files:** `BGM001.XA`–`BGM006.XA` (fighting/menu music) and `RPG001.XA`–`RPG002.XA` (dungeon RPG music).
- **12 `.STR` movies:** `OPENL.STR`, `OPENS.STR`, `FF15.STR`, `GOD20.STR`, `HAN30.STR`, `HANBD30.STR`, `INB15.STR`, `JO_M.STR`, `LEE30.STR`, `NAZ20.STR`, `SAS15.STR`, `YOK20.STR`.
- **`SYSTEM.CNF`** (68 bytes).

## The six executables

Every executable loads at `0x80010000` with `gp0 = 0` and header stack `0x801FFFF0` (`SYSTEM.CNF` sets `0x801FFF00`). `SLUS_008.09` clears VRAM and chain-loads `cdrom:\TOP00.EXE;1` via `BIOS A(51h) LoadAndExecute`, which dispatches to `EZ00.EXE`, `RPG00.EXE`, `BATFLG00.EXE`, or `BATPNL00.EXE`.

| Target | File | Bytes | Text end | `pc0` | Lib start | Display | Native overrides |
| --- | --- | ---: | --- | --- | --- | --- | ---: |
| `boot` | `SLUS_008.09` | 28,672 | `0x80016800` | `0x800105A8` | `0x80010664` | 256×240 (stub) | 20 |
| `top00` | `TOP00.EXE` | 411,648 | `0x80074000` | `0x80012540` | `0x80035688` | 512×480i / 320×240 FMV | 82 |
| `ez00` | `EZ00.EXE` | 940,032 | `0x800F5000` | `0x8001CCD8` | `0x800A621C` | 368×480i | 88 |
| `rpg00` | `RPG00.EXE` | 651,264 | `0x800AE800` | `0x80012874` | `0x8006B9E8` | 512×480i | 82 |
| `batflg00` | `BATFLG00.EXE` | 454,656 | `0x8007E800` | `0x8001202C` | `0x8003FF10` | 368×480i | 82 |
| `batpnl00` | `BATPNL00.EXE` | 471,040 | `0x80082800` | `0x80012148` | `0x80044A80` | 512×480i | 82 |

Per-executable library range and boundary tables sit in `data/libraries-<target>-us.tsv` and `data/library-boundary-<target>-us.tsv`.

- **Clean library boundary across all six executables.** `psxscan` finds **zero game functions touching an I/O register** in any of the six binaries. Every hardware access (DMA, CD-ROM, SPU, GPU, IRQ, SIO0, memctrl, timers, MDEC) sits inside the linked PSY-Q library region.
- **Same PSY-Q generation as OpenMKSF.** All five mode executables carry identical RCS strings:
  - `$Id: bios.c,v 1.86 1997/03/28 07:42:42 makoto Exp $`
  - `$Id: intr.c,v 1.76 1997/02/12 12:45:05 makoto Exp $`
  - `$Id: sys.c,v 1.140 1998/01/12 07:52:27 noda Exp $`
  - `Library Programs (c) 1993-1997 Sony Computer Entertainment Inc., All Rights Reserved.`
- **480i interlaced single-buffer rendering.** All five mode executables render gameplay in PlayStation 480i interlaced mode (`368×480i` in `EZ00`/`BATFLG00`; `512×480i` in `TOP00`/`RPG00`/`BATPNL00`), drawing into the active 480-line framebuffer with `dfe=0`.
- **Inter-EXE VRAM state handoff.** DreamFactory persists mode-selection and option state across `LoadAndExecute` in off-screen VRAM at `(x=960, y=448, w=64, h=64)` (`TOP00.EXE 0x80035200`, via `LoadImage`/`StoreImage`). `SLUS_008.09` clears `(0,0,1024,512)` on cold boot to zero that region. `tools/launch.py` preserves the full 1 MB VRAM buffer across transitions via `--vram-in` / `--vram-out`.
- **Controller driver difference (`libtap` in `EZ00.EXE`).** While `TOP00`, `RPG00`, `BATFLG00`, and `BATPNL00` take the BIOS `InitPAD`/`StartPAD` branch, `EZ00.EXE` sets `*(gp+2664)=1` and uses `InitTAP`/`StartTAP`/`SendTAP` (34-byte pad buffers), which maps cleanly onto `psx_libpad_init_direct` / `psx_libpad_start_com`.
- **Shared DreamFactory engine jump tables.** All five mode executables share:
  1. A hand-written MIPS texture decompressor using register-held computed gotos (`jr s5` × 4, `jr s6` × 2: `TOP00 0x80025668`, `EZ00 0x8006DF00`, `RPG00 0x8002599C`, `BATFLG00 0x80025154`, `BATPNL00 0x80025270`).
  2. A 17-target signed-offset 3D scene-graph walker (`TOP00 0x80016D60`, `EZ00 0x800231A4`, `RPG00 0x80017094`, `BATFLG00 0x8001684C`, `BATPNL00 0x80016968`).
  3. A 5-mode sparse 3D GTE primitive renderer jump table with 57 and 82 targets (`TOP00 0x8004FF40/74`, `EZ00 0x800C1654/88`, `RPG00 0x80085E64/98`, `BATFLG00 0x8005ABE8/C1C`, `BATPNL00 0x8005EC38/6C`).
  4. A hand-written GPU packet loop whose `default:` trap puts a branch target directly in a load-delay slot (`TOP00 0x80012DF4..0x80012E00`).
- **Save ID string.** `TOP00.EXE` and `RPG00.EXE` carry `BASLUS-00809`.

## `EZ00.EXE` overlays in `ALLBIN.BIN`

`EZ00.EXE` dynamically loads **8 mutually exclusive MIPS-I mode/HUD overlays** from `/ALLBIN.BIN` straight into high RAM at **`0x801F9DE8`** (41 external call sites in `0x801F9E28..0x801FED48`), catalogued with sector offsets, byte lengths, and SHA-256 hashes in [data/overlays-ez00-us.tsv](../data/overlays-ez00-us.tsv) and sliced at build time from the user's disc image:

| Overlay | `ALLBIN` ID | Sector | Bytes | Purpose |
| --- | ---: | ---: | ---: | --- |
| `ovl529` | 529 | 6272 | 22,368 | Arcade / Story progression (`0x8001702C`) |
| `ovl530` | 530 | 6283 | 5,476 | Battle / Stage HUD (`BATTLE %d`, `READY`, `GO`) |
| `ovl531` | 531 | 6286 | 7,816 | Practice mode (`PRACTICE`) |
| `ovl532` | 532 | 6290 | 23,548 | VS / Tournament mode (`1P %d, 2P %d`) |
| `ovl533` | 533 | 6302 | 5,008 | Arcade character select (`RANDOM`, `COMPUTER`) |
| `ovl534` | 534 | 6305 | 3,312 | VS character / stage select (`STAGE SELECT`) |
| `ovl535` | 535 | 6307 | 7,948 | Ending / Credits / Replay |
| `ovl560` | 560 | 5439 | 10,850 | Core 3D battle state / HUD (`COUNTER HIT`) |
