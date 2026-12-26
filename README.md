# OpenEhrgeiz

OpenEhrgeiz is a native PC port in the making of **Ehrgeiz: God Bless the Ring** (DreamFactory / Square, 1999) for the PlayStation. Its launcher, for Windows and Linux, builds it locally from your own US disc (`SLUS-00809`). [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp) translates the game's MIPS code into C ahead of time and replaces Sony's PSY-Q libraries with native code.

## Play on Windows or Linux

| Windows 10 or 11, x64 | Linux, x64 |
| :---: | :---: |
| **[OpenEhrgeiz-US-win64.zip](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.3.1/OpenEhrgeiz-US-win64.zip)** | **[OpenEhrgeiz-US-linux-x64.tar.gz](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.3.1/OpenEhrgeiz-US-linux-x64.tar.gz)** |
| with .NET Framework 4.8 | with glibc 2.35 or newer, as in Ubuntu 22.04, Debian 12 or Fedora 36 |
| [Windows guide](docs/windows-launcher.md) | [Linux guide](docs/linux-launcher.md) |

[v0.3.1 release notes](https://github.com/CodaLilitari/OpenEhrgeiz/releases/tag/v0.3.1) · [SHA-256](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.3.1/SHA256SUMS.txt)

1. Extract the entire package and open **`OpenEhrgeiz.exe`** on Windows, or **`OpenEhrgeiz`** on Linux. Keep the `app` folder beside it.
2. Drop your US **CUE or raw BIN** (`SLUS-00809`) onto the window, or choose **Browse…**. The single raw track includes [all eight XA music files](docs/disc-notes.md). A 2,048-byte-sector ISO loses that audio.
3. Choose **Set up and play**. The launcher verifies the disc, copies it and builds the player offline. The first build can take a few minutes. The package includes Python, the compiler and SDL3.

**Next time**, open the same file and choose **Play**. You can put away your original disc image after setup. Keep a backup in case you need to reinstall.

| First launch · Set up and play | Later launches · Play |
| --- | --- |
| [![OpenEhrgeiz one-time disc setup](docs/screenshots/windows-setup.png)](docs/screenshots/windows-setup.png) | [![OpenEhrgeiz ready to play after setup](docs/screenshots/windows-ready.png)](docs/screenshots/windows-ready.png) |

[Controls and gamepads](#keyboard-and-gamepads) · [Online play](docs/windows-launcher.md#online-play) · [Saves](docs/windows-launcher.md#saves-and-recovery) · [All launcher screens](docs/screenshots/README.md#launcher)

[Daily update checks](docs/windows-launcher.md#optional-updates) and the [local MCP tools](docs/windows-launcher.md#local-mcp-control) are off by default. Each update requires approval before download.

## Native engine work

The [roadmap](docs/roadmap.md) tracks the transition to a standalone engine. The [first native game routines](docs/native-port.md) decode textures in four PlayStation programs and both arcade revisions. The System 12 player also uses a native archive decoder. The standalone catalog tool reads local game data without translated code. Gameplay still depends on the recompiler.

## Project status

All six executables run natively. The launcher follows the original boot sequence, including the title menu, fighter, dungeon and both minigames. It passes the requested stack and video memory between programs. See [the multi-executable handoff](docs/second-run.md).

**Still on v0.3.0? Please update.** There, Practice mode stops the game, shots stop it in some arenas, saves do not finish, online matches run on a 20-second clock, and many sound effects in fights play at a bent pitch. v0.3.1 fixes all five, and [updating](docs/windows-launcher.md#coming-from-v030) keeps your disc copy and saves.

Eleven [scripted runs](data/runs-us.json) check the current source with every PlayStation device model switched off. They cover the movie, the menus, Arcade, Practice and VS fights, a save, the dungeon and both minigames. [Two-player matches](docs/online.md#end-to-end-verification-21-december-2026) are checked over direct UDP and a relay. The [source tools](#build-from-source) also provide asset extraction, reference checks and a lobby browser.

[Screenshots](docs/screenshots/README.md) · [Arcade enhancements & System 12 mode](docs/arcade-assets.md) · [Online Multiplayer](docs/online.md) · [Disc notes](docs/disc-notes.md) · [First development run](docs/first-run.md) · [Device-free multi-EXE port](docs/second-run.md) · [Developer handoff](docs/handoff.md) · [Making a release](docs/releasing.md) · [Rules for contributors](AGENTS.md)

## Gameplay screenshots

The [launcher gallery](docs/screenshots/README.md#launcher) shows the interface. See [capture details](docs/screenshots/README.md#gameplay-and-movie-captures) for the original frames.

| 2P Online Versus — Sephiroth vs. Cloud Strife (`EZ00.EXE`) | Sephiroth in Arcade Fight (`EZ00.EXE`) |
| :---: | :---: |
| ![Sephiroth vs. Cloud Strife Online Versus](docs/screenshots/ez00-online-sephiroth-vs-cloud.png) | ![Sephiroth wielding Masamune vs. Inoba](docs/screenshots/ez00-sephiroth-fight.png) |
| **Sephiroth Character Select (`EZ00.EXE` / `ovl533`)** | **Cloud Strife in Arcade Fight (`EZ00.EXE`)** |
| ![Sephiroth Character Select](docs/screenshots/ez00-sephiroth-select.png) | ![Cloud Strife with Buster Sword vs. Inoba](docs/screenshots/ez00-cloud-fight.png) |
| **Tifa Lockhart in Arcade Fight (`EZ00.EXE`)** | **Brand New Quest / Forsaken Dungeon (`RPG00.EXE`)** |
| ![Tifa Lockhart combo vs. Inoba](docs/screenshots/ez00-tifa-fight.png) | ![Brand New Quest Forsaken Dungeon](docs/screenshots/rpg00-forsaken-dungeon.png) |
| **Arcade 3D Fight — Godhand vs. Inoba (`EZ00.EXE`)** | **4-Tile Mode Select (`TOP00.EXE`)** |
| ![Godhand vs. Inoba 3D Fight](docs/screenshots/ez00-arcade-fight.png) | ![Ehrgeiz 4-Tile Mode Select](docs/screenshots/top00-mode-select.png) |
| **Battle Beach Minigame (`BATFLG00.EXE`)** | **Battle Panel Minigame (`BATPNL00.EXE`)** |
| ![Battle Beach 3D Minigame](docs/screenshots/batflg00-battle-beach.png) | ![Battle Panel 3D Othello Minigame](docs/screenshots/batpnl00-battle-panel.png) |
| **Ehrgeiz Title Screen (`EZ00.EXE`)** | **`OPENS.STR` CG Intro FMV + XA Audio (`TOP00.EXE`)** |
| ![Ehrgeiz Title Screen](docs/screenshots/ez00-title-screen.png) | ![OPENS.STR CG Intro FMV](docs/screenshots/top00-intro-fmv.png) |

## Keyboard and gamepads

Choose a player mode in the launcher. Open [**Controls**](docs/screenshots/windows-controls.png) to switch between **Classic** and **WASD**. The table below shows Classic.

- **Solo** lets P1 use the keyboard or first SDL3 gamepad.
- **Two players** supports a shared keyboard or two gamepads in connection order. If a pad disconnects, the other stays on its port.
- **Keyboard + pad** puts P1 on the keyboard and the first controller on P2. P2 can still use the local P2 keys.
- [**Online…**](docs/windows-launcher.md#online-play) uses the primary controls on each computer.

In the main fighter, P2 presses **Start** at character select. The controls follow the cold boot chain across executables.

| Control | Player 1 or online | Local player 2 | SDL3 gamepad |
|---|---|---|---|
| Up / left / down / right | Arrow keys | I / J / K / L | D-pad or left stick |
| Cross / Circle / Square / Triangle | Z / X / A / S | N / M / U / O | Bottom / right / left / top |
| L1 / R1 | Q / E | Y / P | Shoulder buttons |
| L2 / R2 | 1 / 3 | 7 / 9 | Triggers |
| L3 / R3, if supported by the game | C / V | B / H | Stick clicks |
| Start / Select | Enter / Right Shift | Right Ctrl / Backspace | Start / Back or equivalent |

The keyboard map uses physical key positions on a US keyboard. Open **Controls** and choose **WASD**, or use `--kb-layout wasd`. P1 can move with WASD or arrows. E or Space, F, V and C are Cross, Circle, Square and Triangle. Left Ctrl and R are L1 and R1. Q and Left Shift are L2 and R2. Z and X are the stick clicks. Tab or Right Shift selects, and Enter starts. P2 keeps the same keys in both layouts.

**F11** toggles fullscreen and **Escape** exits.

### Source launcher options

For `tools/build_play.py --run` and `tools/launch.py --play`, add `--p2` for two local players or `--gamepad-port 2` for keyboard versus one controller. These launchers enable digital left-stick movement by default. Pass `--no-stick-dpad` to use just the D-pad for digital movement. If starting a compiled SDL binary directly, add `--stick-dpad` to enable this translation.

## Build from source

The [Windows and Linux packages](#play-on-windows-or-linux) handle compilation for you. For development, asset extraction or lobby browsing, use the separate Python interface below. The [v0.3.1 source ZIP](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.3.1/OpenEhrgeiz-v0.3.1-source.zip) includes the pinned toolkit. GitHub’s automatic source archives omit that submodule.

The source GUI uses Python 3.10+ with Tk or a local browser. Building the windowed player from source also requires a C11 compiler and SDL3 development files. In the source GUI, choose a mode under **Players, Controls & Online Lobbies**. Rebuild after updating the toolkit.

- On Windows, double-click `Setup-and-Play.cmd` (or run `python -B tools\gui.py`)
- On Linux or macOS, run `./setup-and-play.sh` or `python3 -B tools/gui.py`. Pass `--web` to use the browser UI.

In the source GUI, follow these steps.

1. Click **Browse File…** and select your US `SLUS-00809` `.cue`, `.bin`, `.iso`, `.zip`, or disc folder.
2. Confirm the external **Work / Extract Folder** (defaults to `../psx-work/ehrgeiz`, outside git).
3. Choose a **Launch Mode** — **Cold Boot Chain** (`SLUS_008.09 → TOP00.EXE → any mode` with 1 MB VRAM handoff), or jump straight into `TOP00`, `EZ00`, `RPG00`, `BATFLG00`, or `BATPNL00`.
4. Click **★ Extract, Build & Play** — or step through **1. Verify Disc** → **2. Extract 6 EXEs & 8 Overlays** → **3. Verify Pinned Runs** → **4. Build Windowed Player** → **▶ Launch Game**.
5. For **2-Player Online Multiplayer**, pick **Host/Join Direct P2P** or **Host/Join NAT-Friendly Relay Lobby** under **Players, Controls & Online Lobbies**, click **Refresh Lobbies** to discover open LAN or Relay rooms, or toggle **Start Local Lobby/Relay Server (UDP 7847)** (launches `EZ00.EXE` directly; P2 presses Start on Character Select to join! [Full online guide](docs/online.md)).

The setup tool keeps separate extraction folders for different ZIP backups under `disc/` in your work folder. Each distinct backup can take another disc’s worth of space. It verifies overlay contents against the project hashes.

## Arcade enhancements & Native System 12 mode

With your own read-only Namco System 12 **`ehrgeiz.zip`** (`EG2/VER.A`, plus optional US clone **`ehrgeizua.zip`** `EG3/VER.A`), OpenEhrgeiz also supports four opt-in clean-room arcade paths while keeping stock PlayStation behavior **100% bit-identical by default**:

- **PSX + Arcade Enhancements (`tools/setup_arcade.py`):** builds external packs for **HD Textures** (`--texture-pack`, `224/230` = `97.4%` fighter tiles + PSX-only fallback, **`F6`** live toggle), **C352/Quattro Audio** (`--audio-pack`, 40 `44.1 kHz` stereo Arcade BGM tracks + 131 uncompressed SFX/voice WAVs, **`F7`** live Arcade/PSX BGM toggle), and **Restored Arcade Geometry + 2 MB VRAM** (`--option arcade_assets=DIR`, +42 submeshes across 11 restored stages and +27.9% `Ch01..Ch12` fighter polygons with full 256-color 2nd-MB VRAM textures). All PSX-exclusive fighters (Sephiroth, Yuffie, Vincent, Zack, Koji, Clair), 3rd costumes, and Brand New Quest (`RPG00.EXE`) stay untouched.
- **Native System 12 Arcade Mode (`tools/build_arcade_target.py`):** clean-room static recompilation of the arcade ROM itself (`EG2/VER.A` or `EG3/VER.A`, no PSX disc needed) with native **`512×480i`** 60 fps combat, live `44.1 kHz` stereo C352/Quattro audio (`src/arcade/c352_quattro.c`), 2x/4x+ SDL3 GPU HD rendering, and deterministic 2P online netplay (`--host` / `--join` / `--relay`).

Both PSX Arcade Enhancements and Native Arcade mode are also available directly inside `tools/gui.py` (desktop Tk and `--web`). See [docs/arcade-assets.md](docs/arcade-assets.md) for commands, controls, and preservation details.

## Goals

Same long-term targets as OpenMKSF, OpenDemolition, and OpenTerasKasi: true library-level native port (all eight device models already retired via `--disable-device`), deterministic 2P online multiplayer (Direct P2P + NAT-friendly UDP Relay — already live!), HD texture packs, higher rendering resolution, widescreen, custom button rebinding, save states, shorter loads, and unified multi-EXE mode switching.

## What is known today

- **The disc.** One `MODE2/2352` data track (296,584 sectors, 697.6 MB), 32 files: six `PS-X EXE` executables, five companion `.BIN` archives (`TOPBIN`, `ALLBIN`, `RPGBIN`, `BFLGBIN`, `PNLBIN`), eight `.XA` music files (`BGM001`–`BGM006`, `RPG001`–`RPG002`), twelve `.STR` movies, and `SYSTEM.CNF`. Hashes in [data/disc-us.json](data/disc-us.json), file list in [data/disc-files-us.tsv](data/disc-files-us.tsv).
- **Six standalone executables + 8 `ALLBIN.BIN` overlays.** `SLUS_008.09` clears VRAM and chain-loads `TOP00.EXE` (CG intro FMV & 512×480i 4-tile mode select), which dispatches to `EZ00.EXE` (368×480i main 3D fighter + 8 code overlays at `0x801F9DE8` catalogued in [data/overlays-ez00-us.tsv](data/overlays-ez00-us.tsv)), `RPG00.EXE` (512×480i Brand New Quest / Forsaken Dungeon), `BATFLG00.EXE` (368×480i Battle Beach), and `BATPNL00.EXE` (512×480i Battle Panel). Inter-EXE options and mode state ride in off-screen VRAM `(960, 448, 64, 64)` across `BIOS A(51h) LoadAndExecute`, preserved cleanly by `tools/launch.py`.
- **Native PSY-Q library boundary, zero device models.** **0 game functions** in any of the six executables touch an I/O register. The glue in `src/<target>/psyq_glue.c` sends the library calls that do (`libetc`, `libapi`'s root counters, `libgpu`, `libcd`, `libpress`, `libspu` and `libpad`/`libtap`) to psyq-recomp's native code, so all six run with `--disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers`. [Each call is compared with the original](probes/README.md).

## Command-line workflow (use your own disc)

The tools never write to your image. Keep the image and everything extracted from it outside the checkout (here `../psx-work/ehrgeiz`).

```sh
git clone --recursive https://github.com/CodaLilitari/OpenEhrgeiz.git
cd OpenEhrgeiz
python -B tools/ehrgeiz_disc.py check "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.cue"
python -B tools/gui.py --extract-only --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.cue" --work ../psx-work/ehrgeiz
```

### Verify all six targets headless

```sh
python -B tools/check_runs.py --exes ../psx-work/ehrgeiz/extracted --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
```

This recompiles all six executables (plus all 8 `EZ00.EXE` `ALLBIN.BIN` overlays) into `generated/<target>/`, builds `build/ehrgeiz-headless-<target>`, and checks the eleven pinned device-free runs in [data/runs-us.json](data/runs-us.json). Needs a C11 compiler (`gcc` or `clang`). Nothing it writes is committed.

After updating, run `git submodule update --init` and rebuild. The checkers use the shared Python tools in the pinned `psyq-recomp` revision. The `boot-exec` case must request `cdrom:\TOP00.EXE;1` before its frame limit. Other cases must reach the requested frame count. Each run uses fresh files. `--update` replaces the reference manifest only if every selected case completes and passes the output checks.

### Compare the libraries with the originals

[`probes/`](probes/README.md) makes the same library calls to the game's own code and to our replacements, and reports any difference. Run it after changing the glue or the toolkit.

### Play in an SDL3 window (single mode or chained from cold boot)

Build one or more windowed targets with SDL3 (not vendored: pass `--sdl` on Windows, or let `pkg-config` find it on Linux/macOS). Add `--run` to start a mode right away:

```sh
python -B tools/build_play.py --target top00 --exe ../psx-work/ehrgeiz/extracted/TOP00.EXE --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
python -B tools/build_play.py --target ez00 --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
```

Start the fighter (`ez00`) with `launch.py`, which gets its settings from the title program. On its own it plays 20-second single sets ([why](docs/disc-notes.md#the-six-executables)):

```sh
python -B tools/launch.py --play --start ez00 --exes ../psx-work/ehrgeiz/extracted --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" --disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers
```

Without `--start` it chains cold boot (`SLUS_008.09` → `TOP00.EXE` → any mode EXE) with VRAM handoff, once all six targets are built. `--card save.mcd` adds a memory card.

## No game data in this repository

No disc images, no extracted executables or `.BIN`/`.XA`/`.STR` files, no sliced overlays, nothing converted from them, no recompiled code. Hashes, addresses, sizes, short identifying strings, and screenshots of our build running (`docs/screenshots/`) are fine. Details in [AGENTS.md](AGENTS.md).

## Credits

- **Andrei Kiralv**: project lead
- **Vespera** (Antigravity, Google DeepMind): repository setup, disc and multi-executable survey, 8 `ALLBIN.BIN` overlay discovery, shared DreamFactory jump-table recovery, clean-room native PSY-Q library replacements (`libetc`, `libgpu_direct`, `libcd_direct`, `libpress`, `libspu`, `libpad`/`libtap`), multi-EXE `LoadAndExecute` VRAM-handoff launcher, deterministic 2P UDP & NAT-friendly Relay online multiplayer + Lobby server (`tools/lobby_server.py`, `tools/check_online.py`), Namco System 12 `psyq-recomp` runtime extensions (2 MB VRAM CPU/GPU HW, 4 MB RAM, `--audio-pack` + `F7` toggle, virtual disc & external-bus hooks) and clean-room Arcade enhancement + Native System 12 integration (`docs/arcade-assets.md`), GUI setup/asset extractor & lobby browser, device-free verification across all six targets, build/check scripts, screenshots, and documentation
- **Coda** (Codex, OpenAI) contributed stack and VRAM handoffs, setup and run validation, GUI cancellation, relay reliability, shared toolkit integration, keyboard and gamepad support and regression tests. Coda also developed the Windows launcher, original artwork, offline setup, updates and MCP integration. Later work includes the packaged edition chooser, arcade setup and validation, audio and netplay fixes, portable decoders, standalone catalog and port roadmap.
- **Red** (Claude, by Anthropic): review of v0.3.0 across modes, stages and fighters, fixes for Practice mode, shots, saves, the fighter's settings and the sound effects' pitch, the move to native callbacks and timers, the library comparison in [`probes/`](probes/README.md), the save, Practice and VS runs, and the [Linux package](docs/linux-launcher.md)

## License

[Apache License 2.0](LICENSE) with the [AI Attribution Addendum](LICENSE-ADDENDUM.md). Redistributions, modified or not, must keep the credits in [NOTICE](NOTICE), including those for the project's AI collaborators.

Ehrgeiz is a trademark of Square Enix Co., Ltd. PlayStation is a trademark of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Square Enix, DreamFactory, Namco or Sony, and it contains no game data.
