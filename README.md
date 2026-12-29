# OpenEhrgeiz

Play **Ehrgeiz: God Bless the Ring** on Windows or Linux using your own US PlayStation disc, Namco System 12 archives, or both. Choose the original console game, keep its extra fighters and Quest with selected arcade upgrades, or put a coin into the World or US arcade game.

[Download v0.8.0](#play-on-windows-or-linux) · [One-time setup](#one-time-setup-in-the-launcher) · [New in combat](#native-combat-in-v080) · [Classic vs Enhanced](#classic-vs-enhanced) · [Native Versus](docs/native-versus.md) · [Arenas](docs/screenshots/README.md#the-eleven-arenas) · [Controls](#keyboard-and-gamepads)

## Native combat in v0.8.0

Pick **PlayStation** or **Enhanced**, then **Native Versus**. Go straight into a local fight with your US disc, even before setup. All **17 fighters**, **44 outfits** and **11 arenas** run in C with SDL3. Choose **Play (recompiled)** for the full game, including Quest, original audio and online play.

**One tick changes the fight.** Tifa reaches for Han. In the first replay he presses High and takes 10 HP off her. In the second he presses it 1/60 of a second later. Tifa gets the throw and takes 40 HP off him. The pictures show the punch and the lift, before Han lands.

| Han hits first | Tifa gets the throw |
| --- | --- |
| [![Han interrupts Tifa’s grab with a punch](docs/screenshots/combat-counter.png)](docs/screenshots/combat-counter.png) | [![Tifa lifts Han overhead after catching his later attack](docs/screenshots/combat-throw.png)](docs/screenshots/combat-throw.png) |

[Replay both inputs](docs/screenshots/README.md#replay-a-capture) · [See all 14 new screenshots](docs/screenshots/README.md#native-combat) · [Move guide](docs/native-versus.md#more-inputs) · [Keyboard and gamepad layout](docs/native-versus.md#play-a-match)

### Try these moves

- **Jump or roll.** Tap a direction twice and hold the second press. Add Guard for a roll. Tap High or Low to [attack out of the roll](docs/native-versus.md#attacking-from-a-dodge). Use Leap with High or Low for a jumping attack.
- **Change a throw.** With Tifa, tap Grab up close, then try Low during the catch for a [four-hit throw](docs/native-versus.md#choosing-a-front-throw). On defense, tap Guard as the grab starts to [duck under it](docs/native-versus.md#ducking-a-grab).
- **Fight on the floor.** As Koji, try High, High, Low, High against Inoba. After throwing him, press Power as Koji recovers to [catch his leg](docs/native-versus.md#attacks-on-the-floor).
- **Charge a power.** Hold Power with Yoko, then tap High to pull Lee in or Low to send him flying. As Godhand, hold a direction and tap Power to place a mine. Guard detonates it. [More fighter powers](docs/native-versus.md#fighter-powers)

| Yoko releases Low | Godhand sets off a mine |
| --- | --- |
| [![Yoko sends Lee flying with a low yo-yo cast](docs/screenshots/combat-yoyo.png)](docs/screenshots/combat-yoyo.png) | [![Doza and Godhand fly apart after a mine explodes between them](docs/screenshots/combat-mine.png)](docs/screenshots/combat-mine.png) |

A tied round gives both fighters a point. You can still land a hit while the clock shows **00**. Try a first-to-two match and press **Enter** on the result screen for a rematch. [Round timing](docs/native-versus.md#round-timing) · [See Cloud win the deciding round](docs/screenshots/README.md#rounds-and-rematches)

## Classic vs Enhanced

Choose **PlayStation** in the launcher for the classic look. On the right, **Enhanced** uses the same US disc plus the World arcade archive and all four visual upgrades. Select a screenshot to open it at full size.

| Classic · PlayStation | Enhanced |
| --- | --- |
| [![Lee Shuwen guards against Inoba on the Airship with the PlayStation models](docs/screenshots/classic-airship.png)](docs/screenshots/classic-airship.png) | [![The same rush on the Airship with the arcade models for Lee and Inoba](docs/screenshots/enhanced-airship.png)](docs/screenshots/enhanced-airship.png) |
| [![Koji Masuda punches into Cloud’s guard in The Ring on PlayStation](docs/screenshots/classic-koji.png)](docs/screenshots/classic-koji.png) | [![Koji’s punch with smoother joints, the arcade Cloud model and the restored ring](docs/screenshots/fighter-koji-after.png)](docs/screenshots/fighter-koji-after.png) |

On the **Airship**, compare the pattern on Lee’s coat and the shape of Inoba’s shoulders. In **The Ring**, look at Koji’s bent knee and Cloud’s hair. Koji is a console exclusive, so Enhanced refines his original model. [Compare Zack and Cloud](#enhanced) · [Capture settings and timing](docs/screenshots/README.md#classic-vs-enhanced)

**Drag to compare.** Open [compare.html](docs/screenshots/compare.html) from the source folder, or use GitHub’s **Download raw file** button, open the saved file and choose **Load screenshots from GitHub**. Slide across all three matchups, zoom to 1:1 or isolate the two fighter upgrades on Koji and Zack.

## Recomp tracker

[Project manifest](.recomp.json) for [recomp.board](https://recomp.fyi/) · [Native port roadmap](docs/roadmap.md) · [Functions replaced in the full game](data/engine-boundary.tsv)

| Choose in the launcher | What runs |
| --- | --- |
| **[Native Versus](docs/native-versus.md)** | Fight a friend or the CPU with all 17 fighters, 44 outfits and [11 US arenas](docs/arenas.md). The match runs in C with SDL3, straight from your disc. |
| **[Native fighter](docs/native-fighter.md)** | Watch Koji move, inspect the skeleton and step through animations without building the full game. |
| **Play (recompiled)** | Play the full PlayStation or Enhanced game with the complete move list, original audio, Quest and online play. For either System 12 arcade edition, choose **Play**. |

### Pick an arena

Select **PlayStation** or **Enhanced** and choose **Native Versus**. On **Arena**, below Player 2, press **left/right** to preview the stage. Choose **Start match**. Try a running leap onto the building on **Roof**, or drop to the lower walkway on **Elevator** and see if your opponent follows.

| Choose fighters, outfits and arena | Elevator |
| --- | --- |
| [![Arena highlighted on Elevator in Native Versus](docs/screenshots/native-arena-select.png)](docs/screenshots/native-arena-select.png) | [![Native Versus on Elevator](docs/screenshots/native-arena-elevator.png)](docs/screenshots/native-arena-elevator.png) |

[See all eleven arenas](docs/screenshots/README.md#the-eleven-arenas) · [Keyboard and gamepad controls](docs/native-versus.md#play-a-match) · [Offline testing over MCP](docs/native-versus.md#offline-test-controls)

**Native Versus controls.** To grab, get close and press **F** for P1, **H** for P2 or the **east face button**. Django strikes instead. Use **X**, **M** or click the **right stick** for Power. Cloud draws his sword and Jo changes into a wolf.

### How closely does it match?

[4,245 recorded fights and shorter exchanges](docs/native-versus.md#combat-comparisons) matched the US recompiled player across 2,789,800 paired ticks. A [separate disc check in PCSX-Redux](docs/native-versus.md#cross-check-with-a-playstation-emulator) covers 61 of those recordings. The [Dome rematches](docs/native-versus.md#comparing-full-rematches) include a 2–0 and a 2–1 win for every fighter.

The [release checks](docs/releases/v0.8.0-checks.json) also ran 44 × 44 outfit pairings in each of 11 arenas. All 21,296 CPU matches finished on each platform. The comparisons with the US game cover specific inputs and timings. The sparring CPU, camera, effects and sound still differ.

[What runs natively](docs/native-versus.md#what-the-engine-runs) · [What comes next](docs/roadmap.md)

## Play on Windows or Linux

| Windows 10 or 11 x64 | Linux x64 |
| --- | --- |
| **[Download the Windows ZIP](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.8.0/OpenEhrgeiz-US-win64.zip)** | **[Download the Linux tar.gz](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.8.0/OpenEhrgeiz-US-linux-x64.tar.gz)** |
| .NET Framework 4.8 · [Windows guide](docs/windows-launcher.md) | glibc 2.35 or newer · [Linux guide](docs/linux-launcher.md) |

[v0.8.0 release notes](https://github.com/CodaLilitari/OpenEhrgeiz/releases/tag/v0.8.0) · [SHA-256 checksums](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.8.0/SHA256SUMS.txt) · [Upgrading with saves](docs/windows-launcher.md#upgrading)

**Upgrading from v0.7.0?** Back up both memory cards and choose **Check now**, or extract v0.8.0 to a new folder. Keep the installed data. The launcher can rebuild from it. Older **Enhanced PSX** settings carry over to **Enhanced**. [Linux upgrades](docs/linux-launcher.md#updates)

### One-time setup in the launcher

Extract the whole package to a writable folder. Open **`OpenEhrgeiz.exe`** on Windows or **`OpenEhrgeiz`** on Linux. Keep the `app` folder beside it.

**Just want a fight?** Choose **PlayStation → Native Versus** and drop your US disc image into the game window. You can start a match immediately. For the full game or the Enhanced packs, follow these steps once.
1. Pick an edition. Choose **Files and options** or **Choose files…**. Browse, paste a path or drop your own files. Leave the arcade ZIPs intact.
2. Choose **Set up and play**. The launcher checks the media and builds the player locally. Allow a few minutes. The compiler, Python and SDL3 are included and setup works offline.
3. **Next time**, choose **Play (recompiled)** on PlayStation or Enhanced, or **Play** on either arcade edition. Setup reuses files you already supplied. Keep your originals for backup.

| Edition | What you supply once | What you play |
| --- | --- | --- |
| **PlayStation** | US `SLUS-00809` CUE and raw BIN, or the raw BIN by itself | The original console game with Practice, extra fighters, Brand New Quest and minigames |
| **Enhanced** | Same disc, plus optional `ehrgeiz.zip` | The console game and the same saves. The disc alone enables texture upgrades and optional fighter lighting and smoothing. Add the World ZIP for arcade models, stages, voices, effects and music. |
| **Arcade · World** | `ehrgeiz.zip` | System 12 World EG2/VER.A |
| **Arcade · US** | `ehrgeiz.zip` and `ehrgeizua.zip` | System 12 US EG3/VER.A |

Both arcade editions work without a PlayStation disc. **Insert a coin** with Right Shift, Tab on WASD, or Select / View on a gamepad. Then press Enter or Start.

| Choose an edition · Windows | Choose your upgrades · Linux |
| --- | --- |
| [![One-time setup with the four edition buttons](docs/screenshots/windows-setup.png)](docs/screenshots/windows-setup.png) | [![Enhanced files, five switches and the soundtrack choices](docs/screenshots/linux-enhanced.png)](docs/screenshots/linux-enhanced.png) |
| **Arcade US files · Windows** | **After setup · Linux** |
| [![Arcade US asks for the parent and US archives](docs/screenshots/windows-arcade-us.png)](docs/screenshots/windows-arcade-us.png) | [![Ready to play with the installed copy](docs/screenshots/linux-ready.png)](docs/screenshots/linux-ready.png) |

### Watch Koji move before setup

Choose **PlayStation** or **Enhanced** and click **Native fighter**. Drop your US BIN, single-track CUE or data ISO onto the viewer. With a selected or installed image, it opens straight into a punch and kick. Press **Space** to pause, **,** or **.** to step, **V** to inspect the bind pose, **J** for joints and **C** for the other outfit. Drag to turn the camera. **F1** or **Start** shows the controls.

| Standalone motion playback | Bind view with joints |
| --- | --- |
| [![Koji extends a punch in the native viewer](docs/screenshots/native-koji.png)](docs/screenshots/native-koji.png) | [![Koji reconstructed from bind dimensions with the joints visible](docs/screenshots/native-bind.png)](docs/screenshots/native-bind.png) |

[The viewer](docs/native-fighter.md) reads the original models, textures and animation data directly and draws the entire fighter on the CPU. It works offline without a game build, board files or memory cards. Choose **Play (recompiled)** for the full recompiled game. [Both routes will remain available](docs/roadmap.md) as the native port grows.

### Enhanced

**Try Zack against Cloud.** In **Enhanced → Files and options**, add `ehrgeiz.zip` for the arcade models and stages. Turn on **HD textures**, **Restored geometry**, **Fighter detail** and **Smooth fighters**. Choose **Apply and play** on an installed game. Look at Zack’s shoulder plate and the studs on Cloud’s gloves.

| Classic · PlayStation | Enhanced |
| --- | --- |
| [![Zack and Cloud in guard with their PlayStation models](docs/screenshots/classic-zack.png)](docs/screenshots/classic-zack.png) | [![Zack with fighter lighting and smoothing facing the arcade Cloud model](docs/screenshots/fighter-zack-after.png)](docs/screenshots/fighter-zack-after.png) |

**Fighter detail** and **Smooth fighters** start off. Both work with just the disc on [selected outfits in local GPU fights](docs/fighter-detail.md). [See what those two switches change on their own](docs/screenshots/README.md#fighter-comparisons).

**Music is on the disc.** The US release has [eight XA files on one MODE2/2352 track](docs/disc-notes.md). A data-only 2,048-byte-sector ISO loses the XA audio. In Enhanced, **Keep PSX arrangements** is the default. Choose **PSX soundtrack** for disc music throughout or **Arcade mixes** to replace the mapped arrangements too. Use **F7** during a fight to compare replacements with the disc. [How the choices work](docs/arcade-assets.md)

[Controls and gamepads](#keyboard-and-gamepads) · [Local and online matches](docs/online.md) · [All launcher screens](docs/screenshots/README.md#launcher) · [Saves](docs/windows-launcher.md#saves-and-recovery)

[Daily update checks](docs/windows-launcher.md#optional-updates) and [local MCP control](docs/windows-launcher.md#local-mcp-control) start off. You approve each update. MCP runs a separate offline game session.

## Native engine work

For Koji's two costumes, the [native pose comparison](docs/native-fighter.md#checking-the-result) checks all 347 vertices across 91 consecutive frames per outfit, including the transitions into a punch and kick. A separate comparison tool uses a reference match. The viewer runs on its own.

OpenEhrgeiz is a **port in progress**. [psyq-recomp](https://github.com/CodaLilitari/psyq-recomp/tree/9768e420671e3415d8ab076cc3177f7234740beb) still translates the original gameplay code into C during setup. The PlayStation players use native library replacements with all eight device models disabled. Both System 12 players use the [System 12 target in Preview 6](https://github.com/CodaLilitari/psyq-recomp/blob/v0.1.0-preview.6/docs/system12.md) to translate the board program from your archives.

The [port roadmap](docs/roadmap.md) sets the goal of a complete game built and played without translated code. [Portable game routines](docs/native-port.md) already decode textures in the fighter, Quest, both minigames and both arcade revisions. The arcade player also uses a native archive decoder. A standalone C tool reads game catalogs without a guest runtime. Native code now reads fighter meshes, computes lighting from each pose and refines selected joints before display.

[Release checks and limitations](docs/releases/v0.8.0.md) · [Arcade integration](docs/arcade-assets.md) · [Disc notes](docs/disc-notes.md) · [First run](docs/first-run.md) · [Mode switching](docs/second-run.md) · [Developer handoff](docs/handoff.md) · [Making a release](docs/releasing.md) · [Contributing](AGENTS.md)

## Gameplay screenshots

| Enhanced · extra console fighter on a restored stage | System 12 · World |
| --- | --- |
| [![Sephiroth versus Cloud in Enhanced](docs/screenshots/enhanced-versus.png)](docs/screenshots/enhanced-versus.png) | [![World EG2 running from the arcade archive](docs/screenshots/arcade-world.png)](docs/screenshots/arcade-world.png) |
| **Brand New Quest · PlayStation** | **System 12 · US** |
| [![Inside the dungeon](docs/screenshots/psx-quest.png)](docs/screenshots/psx-quest.png) | [![US EG3 running from the paired archives](docs/screenshots/arcade-us.png)](docs/screenshots/arcade-us.png) |

[Full gallery and capture details](docs/screenshots/README.md#gameplay-and-movie-captures)

## Keyboard and gamepads

### Native Versus

Use the arrows for P1, **I J K L** for P2 or the D-pad or left stick. In a fight press **F1** for help, **F4** for the alternate keyboard layout, and **Escape** or **Start** to pause.

| Move | P1 · Classic | P2 | Gamepad |
| --- | --- | --- | --- |
| High / Low | A or S / Z or Space | U or O / N | West or north / south |
| Guard / Leap | E or 3 / Q or 1 | P or 9 / Y or 7 | Right / left shoulder or trigger |
| Grab / Power | F / X | H / M | East / right stick click |

[Full layout and combinations](docs/native-versus.md#play-a-match) · [Dodge and jump timing](docs/native-versus.md#more-inputs) · [Throws and counters](docs/native-versus.md#interrupting-a-grab)

### Play (recompiled) and arcade

Choose a player mode in the launcher. Open [**Controls**](docs/screenshots/windows-controls.png) to switch between **Classic** and **WASD**. The table below shows Classic.

- **Solo** lets P1 use the keyboard or first SDL3 gamepad.
- **Two players** supports a shared keyboard or two gamepads in connection order. If a pad disconnects, the other stays on its port.
- **Keyboard + pad** puts P1 on the keyboard and the first controller on P2. P2 can still use the local P2 keys.
- [**Online…**](docs/windows-launcher.md#online-play) uses the primary controls on each computer.

In the PlayStation fighter, P2 presses **Start** at character select. In System 12, insert credit first. The controls follow the cold boot chain across executables.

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

The [Windows and Linux packages](#play-on-windows-or-linux) handle compilation for you. For development, asset extraction or lobby browsing, use the separate Python interface below. The [v0.8.0 source ZIP](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.8.0/OpenEhrgeiz-v0.8.0-source.zip) includes the pinned toolkit. GitHub’s automatic source archives omit that submodule.

The source GUI uses Python 3.10+ with Tk or a local browser. Building the windowed player from source also requires a C11 compiler and SDL3 development files. In the source GUI, choose a mode under **Players, Controls & Online Lobbies**. Rebuild after updating the toolkit.

- On Windows, double-click `Setup-and-Play.cmd` (or run `python -B tools\gui.py`)
- On Linux or macOS, run `./setup-and-play.sh` or `python3 -B tools/gui.py`. Pass `--web` to use the browser UI.

Select the **Work / Extract Folder** outside the repository. For PlayStation, choose the US image and **Cold Boot Chain**, then **Extract, Build & Play**. Each distinct ZIP backup gets its own extraction folder. The tools verify the disc and overlay hashes. For System 12, choose **Native Arcade**, supply the World archive and optionally the US program, then build the selected edition. See the [arcade setup guide](docs/arcade-assets.md) and [lobby instructions](docs/online.md).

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
python -B tools/check_runs.py --work-dir ../psx-work/ehrgeiz --output ../psx-work/ehrgeiz/checks --exes ../psx-work/ehrgeiz/extracted --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
```

This recompiles all six executables (plus all 8 `EZ00.EXE` `ALLBIN.BIN` overlays) under the external work folder, builds `build/ehrgeiz-headless-<target>`, and checks the eleven pinned device-free runs in [data/runs-us.json](data/runs-us.json). Needs a C11 compiler (`gcc` or `clang`). Nothing it writes is committed.

After updating, run `git submodule update --init` and rebuild. The checkers use the shared Python tools in the pinned `psyq-recomp` revision. The `boot-exec` case must request `cdrom:\TOP00.EXE;1` before its frame limit. Other cases must reach the requested frame count. Each run uses fresh files. `--update` replaces the reference manifest only if every selected case completes and passes the output checks.

### Compare the libraries with the originals

[`probes/`](probes/README.md) makes the same library calls to the game's own code and to our replacements, and reports any difference. Run it after changing the glue or the toolkit.

### Play in an SDL3 window (single mode or chained from cold boot)

Build one or more windowed targets with SDL3 (not vendored: pass `--sdl` on Windows, or let `pkg-config` find it on Linux/macOS). Add `--run` to start a mode right away:

```sh
python -B tools/build_play.py --work-dir ../psx-work/ehrgeiz --target top00 --exe ../psx-work/ehrgeiz/extracted/TOP00.EXE --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
python -B tools/build_play.py --work-dir ../psx-work/ehrgeiz --target ez00 --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
```

Start the fighter (`ez00`) with `launch.py`, which gets its settings from the title program. On its own it plays 20-second single sets ([why](docs/disc-notes.md#the-six-executables)):

```sh
python -B tools/launch.py --work-dir ../psx-work/ehrgeiz --play --start ez00 --exes ../psx-work/ehrgeiz/extracted --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" --disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers
```

Without `--start` it chains cold boot (`SLUS_008.09` → `TOP00.EXE` → any mode EXE) with VRAM handoff, once all six targets are built. `--card save.mcd` adds a memory card.

## No game data in this repository

No disc images, arcade archives, extracted executables or `.BIN`/`.XA`/`.STR` files, no sliced overlays, nothing converted from them, no recompiled code. Hashes, addresses, sizes, short identifying strings, and screenshots of our build running (`docs/screenshots/`) are fine. Details in [AGENTS.md](AGENTS.md).

## Credits

- **Andrei Kiralv**: project lead
- **Vespera** (Antigravity, Google DeepMind): repository setup, disc and multi-executable survey, 8 `ALLBIN.BIN` overlay discovery, shared DreamFactory jump-table recovery, clean-room native PSY-Q library replacements (`libetc`, `libgpu_direct`, `libcd_direct`, `libpress`, `libspu`, `libpad`/`libtap`), multi-EXE `LoadAndExecute` VRAM-handoff launcher, deterministic 2P UDP & NAT-friendly Relay online multiplayer + Lobby server (`tools/lobby_server.py`, `tools/check_online.py`), Namco System 12 `psyq-recomp` runtime extensions (2 MB VRAM CPU/GPU HW, 4 MB RAM, `--audio-pack` + `F7` toggle, virtual disc & external-bus hooks) and clean-room Arcade enhancement + Native System 12 integration (`docs/arcade-assets.md`), GUI setup/asset extractor & lobby browser, device-free verification across all six targets, build/check scripts, screenshots, and documentation
- **Coda** (Codex, OpenAI) contributed stack and VRAM handoffs, setup and run validation, GUI cancellation, relay reliability, shared toolkit integration, keyboard and gamepad support and regression tests. Coda also developed the Windows launcher, original artwork, offline setup, updates and MCP integration. Later work includes the packaged edition chooser, arcade setup and validation, audio and netplay fixes, portable decoders, the standalone catalog, native fighter mesh and lighting code, joint smoothing and the port roadmap. Coda developed the motion reader, pose solver, transitions, standalone fighter viewer, software renderer and reference comparisons. Coda also worked with Andrei on Native Versus, including the match logic, SDL3 controls, the eleven arenas, cameras, collision and two-fighter comparisons.
- **Red** (Claude, by Anthropic): review of v0.3.0 across modes, stages and fighters, fixes for Practice mode, shots, saves, the fighter's settings and the sound effects' pitch, the move to native callbacks and timers, the library comparison in [`probes/`](probes/README.md), the save, Practice and VS runs, and the [Linux package](docs/linux-launcher.md)

## License

[Apache License 2.0](LICENSE) with the [AI Attribution Addendum](LICENSE-ADDENDUM.md). Redistributions, modified or not, must keep the credits in [NOTICE](NOTICE), including those for the project's AI collaborators.

Ehrgeiz is a trademark of Square Enix Co., Ltd. PlayStation is a trademark of Sony Interactive Entertainment. This project is not affiliated with or endorsed by Square Enix, DreamFactory, Namco or Sony, and it contains no game data.
