# OpenEhrgeiz

OpenEhrgeiz is a native PC port in the making of **Ehrgeiz: God Bless the Ring** (DreamFactory / Square, 1999) for the PlayStation. You will build it locally from your own US disc (SLUS-00809). [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp) translates the game's MIPS code into C ahead of time and replaces Sony's PSY-Q libraries with native code.

**A port, not an emulator.** The game's own code is recompiled; calls into the PlayStation's libraries (graphics, geometry, CD, sound, controllers, memory cards, movies) land in native code, with no BIOS image. As in [OpenMKSF](https://github.com/CodaLilitari/OpenMKSF), [OpenDemolition](https://github.com/CodaLilitari/OpenDemolition), and [OpenTerasKasi](https://github.com/CodaLilitari/OpenTerasKasi), the first builds run the libraries recompiled over psyq-recomp's models of the console's chips: that build is the baseline the native code is checked against, not the product.

**Can I play it yet?** Yes — **all six PlayStation executables** (`SLUS_008.09`, `TOP00.EXE`, `EZ00.EXE` + its 8 `ALLBIN.BIN` overlays, `RPG00.EXE`, `BATFLG00.EXE`, `BATPNL00.EXE`) run live 480i gameplay natively with **all six hardware device models switched off (`--disable-device sio0,cdrom,gpu,mdec,spu,dma`)**, complete with `OPENS.STR` CG MDEC intro FMV + XA-ADPCM audio, 4-tile Mode Select, Arcade Character Select & 3D fighting, Brand New Quest / Forsaken Dungeon, Battle Beach, Battle Panel, and cold-boot `LoadAndExecute` multi-EXE chaining with 1 MB VRAM handoff ([second run](docs/second-run.md)). `tools/check_runs.py` verifies eight deterministic device-free runs across all six targets, `tools/launch.py` chains executables seamlessly from cold boot, and `tools/build_play.py` builds the windowed SDL3 + GPU front end (`build/ehrgeiz-play-<target>`).

[Disc notes](docs/disc-notes.md) · [First run](docs/first-run.md) · [Device-free multi-EXE port](docs/second-run.md) · [Developer handoff](docs/handoff.md) · [Rules for contributors](AGENTS.md)

## Goals

Same long-term targets as OpenMKSF, OpenDemolition, and OpenTerasKasi: true library-level native port (all six device models already retired via `--disable-device`), HD texture packs, higher rendering resolution, widescreen, modern controller/keyboard rebinding, save states, shorter loads, unified multi-EXE mode switching, and eventually online play.

## What is known today

- **The disc.** One `MODE2/2352` data track (296,584 sectors, 697.6 MB), 32 files: six `PS-X EXE` executables, five companion `.BIN` archives (`TOPBIN`, `ALLBIN`, `RPGBIN`, `BFLGBIN`, `PNLBIN`), eight `.XA` music files (`BGM001`–`BGM006`, `RPG001`–`RPG002`), twelve `.STR` movies, and `SYSTEM.CNF`. Hashes in [data/disc-us.json](data/disc-us.json), file list in [data/disc-files-us.tsv](data/disc-files-us.tsv).
- **Six standalone executables + 8 `ALLBIN.BIN` overlays.** `SLUS_008.09` clears VRAM and chain-loads `TOP00.EXE` (CG intro FMV & 512×480i 4-tile mode select), which dispatches to `EZ00.EXE` (368×480i main 3D fighter + 8 code overlays at `0x801F9DE8` catalogued in [data/overlays-ez00-us.tsv](data/overlays-ez00-us.tsv)), `RPG00.EXE` (512×480i Brand New Quest / Forsaken Dungeon), `BATFLG00.EXE` (368×480i Battle Beach), and `BATPNL00.EXE` (512×480i Battle Panel). Inter-EXE options and mode state ride in off-screen VRAM `(960, 448, 64, 64)` across `BIOS A(51h) LoadAndExecute`, preserved cleanly by `tools/launch.py`.
- **Native PSY-Q library boundary, zero device models.** **0 game functions** in any of the six executables touch an I/O register. Native glue in `src/<target>/psyq_glue.c` replaces `libetc`, `libgpu_direct`, `libcd_direct`, `libpress`, `libspu`, and `libpad`/`libtap` (`20` overrides in `boot`, `82` each in `top00`/`rpg00`/`batflg00`/`batpnl00`, `88` in `ez00`), letting all six executables run under `--disable-device sio0,cdrom,gpu,mdec,spu,dma`.

## Use your own disc

The tools never write to your image. Keep the image and everything extracted from it outside the checkout (here `../psx-work/ehrgeiz`).

```sh
git clone --recursive https://github.com/CodaLilitari/OpenEhrgeiz.git
cd OpenEhrgeiz
python -B tools/ehrgeiz_disc.py check "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.cue"
python -B psyq-recomp/tools/psxdisc.py extract "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.cue" ../psx-work/ehrgeiz/extracted /SYSTEM.CNF /SLUS_008.09 /TOP00.EXE /EZ00.EXE /RPG00.EXE /BATFLG00.EXE /BATPNL00.EXE
```

`check` compares your image and all six executables with the hashes in `data/disc-us.json`. Python 3.10 or newer; standard library only.

## Recompile and check all six targets headless

```sh
python -B tools/check_runs.py --exes ../psx-work/ehrgeiz/extracted --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
```

This recompiles all six executables (plus all 8 `EZ00.EXE` `ALLBIN.BIN` overlays) into `generated/<target>/`, builds `build/ehrgeiz-headless-<target>`, and checks all eight pinned device-free runs in [data/runs-us.json](data/runs-us.json). To run a single executable interactively or scripted, use `tools/build_headless.py --target {boot,top00,ez00,rpg00,batflg00,batpnl00}`. Needs a C11 compiler (`gcc` or `clang`). Nothing it writes is committed.

## Play in a window (single mode or chained from cold boot)

Build one or more windowed targets with SDL3 (not vendored: pass `--sdl` on Windows, or let `pkg-config` find it on Linux/macOS):

```sh
python -B tools/build_play.py --target top00 --exe ../psx-work/ehrgeiz/extracted/TOP00.EXE --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" --disable-device sio0,cdrom,gpu,mdec,spu,dma --run
```

Or chain cold boot (`SLUS_008.09` → `TOP00.EXE` → any mode EXE) with VRAM handoff once the targets are built:

```sh
python -B tools/launch.py --play --exes ../psx-work/ehrgeiz/extracted --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" --disable-device sio0,cdrom,gpu,mdec,spu,dma
```

## No game data in this repository

No disc images, no extracted executables or `.BIN`/`.XA`/`.STR` files, no sliced overlays, nothing converted from them, no recompiled code. Hashes, addresses, sizes and short identifying strings are fine. Details in [AGENTS.md](AGENTS.md).

## Credits

- **Andrei Kiralv**: project lead
- **Vespera** (Antigravity, Google DeepMind): repository setup, disc and multi-executable survey, 8 `ALLBIN.BIN` overlay discovery, shared DreamFactory jump-table recovery, clean-room native PSY-Q library replacements (`libetc`, `libgpu_direct`, `libcd_direct`, `libpress`, `libspu`, `libpad`/`libtap`), multi-EXE `LoadAndExecute` VRAM-handoff launcher, device-free verification across all six targets, build/check scripts, and documentation

## License

[Apache License 2.0](LICENSE) with the [AI Attribution Addendum](LICENSE-ADDENDUM.md). Redistributions, modified or not, must keep the credits in [NOTICE](NOTICE), including those for the project's AI collaborators.

Ehrgeiz is a trademark of Square Enix Co., Ltd. PlayStation is a trademark of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Square Enix, DreamFactory, Namco or Sony, and it contains no game data.
