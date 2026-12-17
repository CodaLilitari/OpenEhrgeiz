# Disc notes: US, SLUS-00809

Everything here was read from Andrei's copy of the US disc on 17 December 2026 with `psyq-recomp/tools/psxdisc.py` and `psyq-recomp/tools/psxscan.py`. Figures from `psxscan` are heuristic counts; they will move as analysis improves.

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

Every executable loads at `0x80010000` with `gp0 = 0` and header stack `0x801FFFF0` (`SYSTEM.CNF` sets `0x801FFF00`). Unlike single-EXE titles, `SLUS_008.09` is only a 28 KB bootstrapper that chain-loads `cdrom:\TOP00.EXE;1`, which in turn dispatches to `EZ00.EXE`, `RPG00.EXE`, `BATFLG00.EXE` or `BATPNL00.EXE` (each mode EXE also references `cdrom:\TOP00.EXE;1` and `cdrom:\RPG00.EXE;1`).

| Target | File | Bytes | Text end | `pc0` | Lib start | Game funcs | Lib funcs | Boundary | Game I/O | Inline GTE |
| --- | --- | ---: | --- | --- | --- | ---: | ---: | ---: | ---: | --- |
| `boot` | `SLUS_008.09` | 28,672 | `0x80016800` | `0x800105A8` | `0x80010664` | 3 | 98 | 8 | 0 | 0 |
| `top00` | `TOP00.EXE` | 411,648 | `0x80074000` | `0x80012540` | `0x80035688` | 586 | 703 | 183 | 0 | 480 in 17 |
| `ez00` | `EZ00.EXE` | 940,032 | `0x800F5000` | `0x8001CCD8` | `0x800A621C` | 1,457 | 763 | 215 | 0 | 1,180 in 48 |
| `rpg00` | `RPG00.EXE` | 651,264 | `0x800AE800` | `0x80012874` | `0x8006B9E8` | 1,667 | 687 | 191 | 0 | 699 in 36 |
| `batflg00` | `BATFLG00.EXE` | 454,656 | `0x8007E800` | `0x8001202C` | `0x8003FF10` | 647 | 684 | 161 | 0 | 658 in 24 |
| `batpnl00` | `BATPNL00.EXE` | 471,040 | `0x80082800` | `0x80012148` | `0x80044A80` | 811 | 676 | 161 | 0 | 910 in 30 |

Per-executable library range and boundary tables sit in `data/libraries-<target>-us.tsv` and `data/library-boundary-<target>-us.tsv`.

- **Clean library boundary across all six executables.** `psxscan` finds **zero game functions touching an I/O register** in any of the six binaries. Every hardware access (DMA, CD-ROM, SPU, GPU, IRQ, SIO0, memctrl, timers, MDEC) is inside the linked PSY-Q library region.
- **Same PSY-Q generation as OpenMKSF.** All five mode executables carry identical RCS strings:
  - `$Id: bios.c,v 1.86 1997/03/28 07:42:42 makoto Exp $` (same revision as OpenMKSF)
  - `$Id: intr.c,v 1.76 1997/02/12 12:45:05 makoto Exp $`
  - `$Id: sys.c,v 1.140 1998/01/12 07:52:27 noda Exp $` (same revision as OpenMKSF)
  - `Library Programs (c) 1993-1997 Sony Computer Entertainment Inc., All Rights Reserved.`
- **Shared DreamFactory packet loop (branch landing in a load-delay slot).** All five mode executables include a shared hand-written assembly routine (e.g. `TOP00.EXE 0x80012DF4..0x80012E00`) whose `default:` case executes an intentional unaligned-load trap (`addiu t0, zero, 1; nop; lw t0, 0(t0)`) immediately before the `case 1` loop label (`addi t0, t0, -1`). That places a branch target directly in a load-delay slot, which motivated adding branch-into-load-delay-slot emission to `psyq-recomp/recomp/mips/emit.py`.
- **High-RAM calls in `EZ00.EXE`.** Five of the six executables have zero calls leaving the binary. `EZ00.EXE` has 46 calls to 41 targets in `0x801F9E28..0x801FED48`, just below the stack (`0x801FFF00`), with a pointer `0x801F9DE8` stored at `0x80013EC4`. Identifying what `EZ00.EXE` copies or loads into `0x801F9DE8..0x801FF000` is an early investigation item for the fighting-mode target.
- **Save ID string.** `TOP00.EXE` and `RPG00.EXE` carry `BASLUS-00809`.
