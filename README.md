# OpenEhrgeiz

OpenEhrgeiz is a native PC port in the making of **Ehrgeiz: God Bless the Ring** (DreamFactory / Square, 1999) for the PlayStation. You will build it locally from your own US disc (SLUS-00809). [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp) translates the game's MIPS code into C ahead of time and replaces Sony's PSY-Q libraries with native code.

**A port, not an emulator.** The game's own code is recompiled; calls into the PlayStation's libraries (graphics, geometry, CD, sound, controllers, memory cards, movies) land in native code, with no BIOS image. As in [OpenMKSF](https://github.com/CodaLilitari/OpenMKSF) and [OpenDemolition](https://github.com/CodaLilitari/OpenDemolition), the first builds run the libraries recompiled over psyq-recomp's models of the console's chips: that build is the baseline the native code is checked against, not the product.

**Can I play it yet?** Bring-up has started. All six PS-X executables on the US disc (`SLUS_008.09`, `TOP00.EXE`, `EZ00.EXE`, `RPG00.EXE`, `BATFLG00.EXE`, `BATPNL00.EXE`) recompile and link cleanly to native C11 executables via `tools/build_headless.py` (and `tools/build_play.py` for SDL3). In the [first headless run](docs/first-run.md), `SLUS_008.09` runs all the way to `LoadAndExecute("cdrom:\\TOP00.EXE;1")`, and `TOP00.EXE` boots 3 frames through GPU/VRAM init, event setup, and card setup before stopping at `0x80036CE4` (a `libpad` indirect call into the BIOS `B0` pad table, ready to be wired directly to `psyq-recomp`'s native `libpad.c`).

[Disc notes](docs/disc-notes.md) · [First run](docs/first-run.md) · [Developer handoff](docs/handoff.md) · [Rules for contributors](AGENTS.md)

## Goals

Same long-term targets as OpenMKSF and OpenDemolition: true library-level native port (retiring the hardware device models family by family via `--disable-device`), HD texture packs, higher rendering resolution, widescreen, modern controller/keyboard rebinding, save states, shorter loads, unified multi-EXE mode switching without a BIOS `LoadExec`, and eventually online play.

## What is known today

- **The disc.** One `MODE2/2352` data track (296,584 sectors, 697.6 MB), 32 files: six `PS-X EXE` executables, five companion `.BIN` archives (`TOPBIN`, `ALLBIN`, `RPGBIN`, `BFLGBIN`, `PNLBIN`), eight `.XA` music files (`BGM001`–`BGM006`, `RPG001`–`RPG002`), twelve `.STR` movies, and `SYSTEM.CNF`. Hashes in [data/disc-us.json](data/disc-us.json), file list in [data/disc-files-us.tsv](data/disc-files-us.tsv).
- **Six standalone executables.** `SLUS_008.09` is a 28 KB boot stub that clears VRAM and chain-loads `TOP00.EXE` (title screen and mode select), which dispatches to `EZ00.EXE` (main 3D fighter), `RPG00.EXE` (Brand New Quest / Forsaken Dungeon), `BATFLG00.EXE` (Battle Beach / Battle Flag) and `BATPNL00.EXE` (Battle Panel). Five of the six have 0 calls leaving the binary; `EZ00.EXE` calls 41 targets in high RAM (`0x801F9E28..0x801FED48`, base pointer `0x801F9DE8` at `0x80013EC4`).
- **A clean library boundary on the same PSY-Q build as OpenMKSF.** By `psxscan`'s count, **0 game functions** in any of the six executables touch an I/O register. All five mode executables link the same PSY-Q SDK generation (`bios.c v1.86`, `intr.c v1.76`, `sys.c v1.140`). Per-executable library tables live in `data/libraries-*-us.tsv` and `data/library-boundary-*-us.tsv`.

## Use your own disc

The tools never write to your image. Keep the image and everything extracted from it outside the checkout (here `../psx-work/ehrgeiz`).

```sh
git clone --recursive https://github.com/CodaLilitari/OpenEhrgeiz.git
cd OpenEhrgeiz
python -B tools/ehrgeiz_disc.py check "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.cue"
python -B psyq-recomp/tools/psxdisc.py extract "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.cue" ../psx-work/ehrgeiz/extracted /SYSTEM.CNF /SLUS_008.09 /TOP00.EXE /EZ00.EXE /RPG00.EXE /BATFLG00.EXE /BATPNL00.EXE
```

`check` compares your image and all six executables with the hashes in `data/disc-us.json`. Python 3.10 or newer; standard library only.

## Recompile and run headless

Pick any of the six executables with `--target {boot,top00,ez00,rpg00,batflg00,batpnl00}` (default `top00`):

```sh
python -B tools/build_headless.py --target top00 --exe ../psx-work/ehrgeiz/extracted/TOP00.EXE --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" --frames 300 --run --trace build/trace-top00.txt
```

This recompiles the chosen executable into `generated/<target>/`, builds `build/ehrgeiz-headless-<target>` with psyq-recomp's runtime, and runs it over your disc image. Needs a C11 compiler (`gcc` or `clang`). Nothing it writes is committed.

## Or play it in a window

```sh
python -B tools/build_play.py --target top00 --exe ../psx-work/ehrgeiz/extracted/TOP00.EXE --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" --sdl ../SDL3 --run
```

Uses psyq-recomp's SDL3 front end (SDL3 is not vendored: pass `--sdl` on Windows, or let `pkg-config` find it on Linux/macOS).

## No game data in this repository

No disc images, no extracted executables or `.BIN`/`.XA`/`.STR` files, nothing converted from them, no recompiled code. Hashes, addresses, sizes and short identifying strings are fine. Details in [AGENTS.md](AGENTS.md).

## Credits

- **Andrei Kiralv**: project lead
- **Vespera** (Antigravity, Google DeepMind): repository setup, disc and multi-executable survey, library boundary tables, disc check and build scripts, initial headless bring-up, and documentation

## License

[Apache License 2.0](LICENSE) with the [AI Attribution Addendum](LICENSE-ADDENDUM.md). Redistributions, modified or not, must keep the credits in [NOTICE](NOTICE), including those for the project's AI collaborators.

Ehrgeiz is a trademark of Square Enix Co., Ltd. PlayStation is a trademark of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Square Enix, DreamFactory, Namco or Sony, and it contains no game data.
