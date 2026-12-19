# OpenEhrgeiz

OpenEhrgeiz is a native PC port in the making of **Ehrgeiz: God Bless the Ring** (DreamFactory / Square, 1999) for the PlayStation. You build it locally from your own US disc (`SLUS-00809`). [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp) translates the game's MIPS code into C ahead of time and replaces Sony's PSY-Q libraries with native code.

## Play on Windows x64

**[Download OpenEhrgeiz v0.3.0](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.3.0/OpenEhrgeiz-US-win64.zip)** · [SHA-256](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.3.0/SHA256SUMS.txt) · [Launcher guide](docs/windows-launcher.md)

Extract the ZIP, run `OpenEhrgeiz.exe` and select the CUE or raw 2352-byte-sector BIN from your original US disc. Its single track contains all eight [XA music files](docs/disc-notes.md). A 2048-byte-sector ISO loses the XA data. Choose **Set up and play**. The launcher verifies the disc, builds locally with the included tools and remembers the installation. Setup and local play work offline.

Use **Controls** for keyboard layouts and SDL3 gamepads. Enable **Auto update checks** for daily GitHub checks with approval before installation. The optional [MCP tools](docs/windows-launcher.md) start a separate offline player. Both features start off.

[![OpenEhrgeiz one-time setup window](docs/screenshots/windows-setup.png)](docs/windows-launcher.md)

## Project status

**A port, not an emulator.** The game's own code is recompiled; calls into the PlayStation's libraries (graphics, geometry, CD, sound, controllers, memory cards, movies) land in native code, with no BIOS image. As in [OpenMKSF](https://github.com/CodaLilitari/OpenMKSF), [OpenDemolition](https://github.com/CodaLilitari/OpenDemolition), and [OpenTerasKasi](https://github.com/CodaLilitari/OpenTerasKasi), the first builds run the libraries recompiled over psyq-recomp's models of the console's chips: that build is the baseline the native code is checked against, not the product.

**Can I play it yet?** Yes — **all six PlayStation executables** (`SLUS_008.09`, `TOP00.EXE`, `EZ00.EXE` + its 8 `ALLBIN.BIN` overlays, `RPG00.EXE`, `BATFLG00.EXE`, `BATPNL00.EXE`) run live 480i gameplay natively with **all six hardware device models switched off (`--disable-device sio0,cdrom,gpu,mdec,spu,dma`)**, complete with `OPENS.STR` CG MDEC intro FMV + XA-ADPCM audio, 4-tile Mode Select, full Arcade & 2P VS roster (including **Sephiroth**, **Cloud Strife**, and **Tifa Lockhart**), Brand New Quest / Forsaken Dungeon, Battle Beach, Battle Panel, cold-boot `LoadAndExecute` multi-EXE chaining with 1 MB VRAM handoff ([second run](docs/second-run.md)), and **deterministic 2-player Online Multiplayer** over Direct P2P UDP or NAT-friendly UDP Relay with LAN/Server Lobby Discovery ([online guide](docs/online.md)). `tools/gui.py` provides a point-and-click Setup, Asset Extractor, Online Lobby Browser & Multi-EXE Launcher GUI, `tools/check_runs.py` verifies eight deterministic device-free runs across all six targets, `tools/check_online.py` verifies live 2-process Direct UDP & Relay matches, `tools/launch.py` chains executables from cold boot, and `tools/build_play.py` builds the windowed SDL3 + GPU front end.

[Screenshots](docs/screenshots/README.md) · [Online Multiplayer](docs/online.md) · [Disc notes](docs/disc-notes.md) · [First run](docs/first-run.md) · [Device-free multi-EXE port](docs/second-run.md) · [Developer handoff](docs/handoff.md) · [Rules for contributors](AGENTS.md)

## Screenshots (device-free native 480i build)

All screenshots below were captured directly from our native build across all five mode executables with `--disable-device sio0,cdrom,gpu,mdec,spu,dma` ([capture notes](docs/screenshots/README.md)):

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

## Build from source (GUI Setup, Asset Extractor & Multi-EXE Launcher)

The source distribution provides a separate interface. One way to grab your disc image (`.cue`, `.bin`, `.iso`, disc folder, or `.zip` backup), verify its hashes, extract all six PS-X executables and all eight `ALLBIN.BIN` overlays outside the git checkout, choose a mode (or Cold Boot Chain), and launch the game is the built-in zero-dependency GUI (`Python 3.10+` standard library only; uses native `tkinter` desktop UI and falls back automatically to a local browser UI via `--web` if Tk isn't installed):

- **Windows:** double-click `Setup-and-Play.cmd` (or run `python -B tools\gui.py`)
- **Linux / macOS:** run `./setup-and-play.sh` (or `python3 -B tools/gui.py`; pass `--web` to force the browser UI)

In the GUI:
1. Click **Browse File…** and select your US `SLUS-00809` `.cue`, `.bin`, `.iso`, `.zip`, or disc folder.
2. Confirm the external **Work / Extract Folder** (defaults to `../psx-work/ehrgeiz`, outside git).
3. Choose a **Launch Mode** — **Cold Boot Chain** (`SLUS_008.09 → TOP00.EXE → any mode` with 1 MB VRAM handoff), or jump straight into `TOP00`, `EZ00`, `RPG00`, `BATFLG00`, or `BATPNL00`.
4. Click **★ Extract, Build & Play** — or step through **1. Verify Disc** → **2. Extract 6 EXEs & 8 Overlays** → **3. Verify All 8 Runs** → **4. Build Windowed Player** → **▶ Launch Game**.
5. For **2-Player Online Multiplayer**, pick **Host/Join Direct P2P** or **Host/Join NAT-Friendly Relay Lobby** under **Players, Controls & Online Lobbies**, click **Refresh Lobbies** to discover open LAN or Relay rooms, or toggle **Start Local Lobby/Relay Server (UDP 7847)** (launches `EZ00.EXE` directly; P2 presses Start on Character Select to join! [Full online guide](docs/online.md)).

The setup tool keeps separate extraction folders for different ZIP backups under `disc/` in your work folder. Each distinct backup can take another disc’s worth of space. It verifies overlay contents against the project hashes.

## Keyboard and gamepads

Choose a mode under **Players, Controls & Online Lobbies** before launching. Rebuild the player after updating the toolkit. Open **Keyboard & gamepad controls** in the desktop or browser launcher for a quick reference.

- **Offline** lets one player use the keyboard or the first SDL3 gamepad. Online, each person uses those same controls on their own computer.
- **Local 2P - shared keyboard or two gamepads** enables both sets of keys and assigns the first two gamepads to P1 and P2 in connection order. If a pad disconnects, the other stays on its port.
- **Local 2P - P1 keyboard and P2 gamepad** assigns the first gamepad to P2. P2's keys still work.

In the main fighter, P2 presses **Start** at character select. The controls follow the cold boot chain across executables.

| Control | Player 1 or online | Local player 2 | SDL3 gamepad |
|---|---|---|---|
| Up / left / down / right | Arrow keys | I / J / K / L | D-pad or left stick |
| Cross / Circle / Square / Triangle | Z / X / A / S | N / M / U / O | Bottom / right / left / top |
| L1 / R1 | Q / E | Y / P | Shoulder buttons |
| L2 / R2 | 1 / 3 | 7 / 9 | Triggers |
| L3 / R3, if supported by the game | C / V | B / H | Stick clicks |
| Start / Select | Enter / Right Shift | Right Ctrl / Backspace | Start / Back or equivalent |

The keyboard map uses physical key positions on a US keyboard. With `--kb-layout wasd`, P1 can move with WASD or arrows. E or Space, F, V and C are Cross, Circle, Square and Triangle. Left Ctrl and R are L1 and R1. Q and Left Shift are L2 and R2. Z and X are the stick clicks. Tab or Right Shift selects, and Enter starts. P2 keeps the same keys in both layouts.

For `tools/build_play.py --run` and `tools/launch.py --play`, add `--p2` for two local players or `--gamepad-port 2` for keyboard versus one controller. These launchers enable digital left-stick movement by default. Pass `--no-stick-dpad` to use just the D-pad for digital movement. If starting a compiled SDL binary directly, add `--stick-dpad` to enable this translation. F11 toggles fullscreen and Escape exits.

## Goals

Same long-term targets as OpenMKSF, OpenDemolition, and OpenTerasKasi: true library-level native port (all six device models already retired via `--disable-device`), deterministic 2P online multiplayer (Direct P2P + NAT-friendly UDP Relay — already live!), HD texture packs, higher rendering resolution, widescreen, custom button rebinding, save states, shorter loads, and unified multi-EXE mode switching.

## What is known today

- **The disc.** One `MODE2/2352` data track (296,584 sectors, 697.6 MB), 32 files: six `PS-X EXE` executables, five companion `.BIN` archives (`TOPBIN`, `ALLBIN`, `RPGBIN`, `BFLGBIN`, `PNLBIN`), eight `.XA` music files (`BGM001`–`BGM006`, `RPG001`–`RPG002`), twelve `.STR` movies, and `SYSTEM.CNF`. Hashes in [data/disc-us.json](data/disc-us.json), file list in [data/disc-files-us.tsv](data/disc-files-us.tsv).
- **Six standalone executables + 8 `ALLBIN.BIN` overlays.** `SLUS_008.09` clears VRAM and chain-loads `TOP00.EXE` (CG intro FMV & 512×480i 4-tile mode select), which dispatches to `EZ00.EXE` (368×480i main 3D fighter + 8 code overlays at `0x801F9DE8` catalogued in [data/overlays-ez00-us.tsv](data/overlays-ez00-us.tsv)), `RPG00.EXE` (512×480i Brand New Quest / Forsaken Dungeon), `BATFLG00.EXE` (368×480i Battle Beach), and `BATPNL00.EXE` (512×480i Battle Panel). Inter-EXE options and mode state ride in off-screen VRAM `(960, 448, 64, 64)` across `BIOS A(51h) LoadAndExecute`, preserved cleanly by `tools/launch.py`.
- **Native PSY-Q library boundary, zero device models.** **0 game functions** in any of the six executables touch an I/O register. Native glue in `src/<target>/psyq_glue.c` replaces `libetc`, `libgpu_direct`, `libcd_direct`, `libpress`, `libspu`, and `libpad`/`libtap` (`20` overrides in `boot`, `82` each in `top00`/`rpg00`/`batflg00`/`batpnl00`, `88` in `ez00`), letting all six executables run under `--disable-device sio0,cdrom,gpu,mdec,spu,dma`.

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

This recompiles all six executables (plus all 8 `EZ00.EXE` `ALLBIN.BIN` overlays) into `generated/<target>/`, builds `build/ehrgeiz-headless-<target>`, and checks all eight pinned device-free runs in [data/runs-us.json](data/runs-us.json). Needs a C11 compiler (`gcc` or `clang`). Nothing it writes is committed.

After updating, run `git submodule update --init` and rebuild. The checkers use the shared Python tools in the pinned `psyq-recomp` revision. The `boot-exec` case must request `cdrom:\TOP00.EXE;1` before its frame limit. Other cases must reach the requested frame count. Each run uses fresh files. `--update` replaces the reference manifest only if every selected case completes and passes the output checks.

### Play in an SDL3 window (single mode or chained from cold boot)

Build one or more windowed targets with SDL3 (not vendored: pass `--sdl` on Windows, or let `pkg-config` find it on Linux/macOS):

```sh
python -B tools/build_play.py --target ez00 --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" --disable-device sio0,cdrom,gpu,mdec,spu,dma --run
```

Or chain cold boot (`SLUS_008.09` → `TOP00.EXE` → any mode EXE) with VRAM handoff once the targets are built:

```sh
python -B tools/launch.py --play --exes ../psx-work/ehrgeiz/extracted --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" --disable-device sio0,cdrom,gpu,mdec,spu,dma
```

## No game data in this repository

No disc images, no extracted executables or `.BIN`/`.XA`/`.STR` files, no sliced overlays, nothing converted from them, no recompiled code. Hashes, addresses, sizes, short identifying strings, and screenshots of our build running (`docs/screenshots/`) are fine. Details in [AGENTS.md](AGENTS.md).

## Credits

- **Andrei Kiralv**: project lead
- **Vespera** (Antigravity, Google DeepMind): repository setup, disc and multi-executable survey, 8 `ALLBIN.BIN` overlay discovery, shared DreamFactory jump-table recovery, clean-room native PSY-Q library replacements (`libetc`, `libgpu_direct`, `libcd_direct`, `libpress`, `libspu`, `libpad`/`libtap`), multi-EXE `LoadAndExecute` VRAM-handoff launcher, deterministic 2P UDP & NAT-friendly Relay online multiplayer + Lobby server (`tools/lobby_server.py`, `tools/check_online.py`), GUI setup/asset extractor & lobby browser, device-free verification across all six targets, build/check scripts, screenshots, and documentation
- **Coda** (Codex, OpenAI) contributed stack and VRAM handoffs, setup and run validation, GUI cancellation, relay reliability, shared toolkit integration, keyboard and gamepad support and regression tests. Coda also developed the Windows launcher, original artwork, offline setup, updates and MCP integration.

## License

[Apache License 2.0](LICENSE) with the [AI Attribution Addendum](LICENSE-ADDENDUM.md). Redistributions, modified or not, must keep the credits in [NOTICE](NOTICE), including those for the project's AI collaborators.

Ehrgeiz is a trademark of Square Enix Co., Ltd. PlayStation is a trademark of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Square Enix, DreamFactory, Namco or Sony, and it contains no game data.
