# OpenEhrgeiz for Windows

**[Download OpenEhrgeiz-US-win64.zip](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.8.0/OpenEhrgeiz-US-win64.zip)** · [Release v0.8.0](https://github.com/CodaLilitari/OpenEhrgeiz/releases/tag/v0.8.0) · [SHA-256](https://github.com/CodaLilitari/OpenEhrgeiz/releases/download/v0.8.0/SHA256SUMS.txt) · [All launcher screens](screenshots/README.md#windows-launcher)

On Linux? See [the Linux guide](linux-launcher.md).

Use Windows 10 or 11 x64 with .NET Framework 4.8. The launcher is unsigned. The ZIP includes Python, SDL3 and a compiler. Setup and local play work offline without a separate BIOS.

## Upgrading

Close the old game and back up your [two memory cards](#saves-and-recovery). Choose **Check now** in the old launcher or extract the new ZIP into its own folder. Keep the existing local data directory. The new package can rebuild from your installed disc and reads the older keyboard, player and update preferences. If you used v0.5.0, v0.6.0 or v0.7.0, the launcher also keeps your **Fighter detail** and **Smooth fighters** settings. You can then add a World ZIP in **Enhanced** without selecting your disc again.

### Coming from v0.3.0

For profiles from v0.3.0, **Fighter detail** and **Smooth fighters** start off. The first Enhanced setup rebuilds the local packs. v0.8.0 includes the [v0.3.1 fixes for Practice, shots, incomplete saves, online rules and sound pitch](handoff.md#faults-in-v030-fixed-in-v031). Both players should update before a match.

## Native Versus

Select **PlayStation** or **Enhanced** and choose **Solo**, **Two players** or **Keyboard + pad**. Open **Native Versus** and select or drop your US image if prompted. You can play before setup. An installed disc works too.

Use up and down to select Player 1 or Player 2. Left and right change fighters. Enter or the south face button cycles outfits. Move down to **Arena** and use left and right to preview [all eleven stages](arenas.md). Choose **Start match**. Press **F1** for controls. For online play, Quest and the full move list, choose **Play (recompiled)** in the launcher.

**Try the new combat.** Pick Tifa and Han. Get close and tap **F** as P1 or the **east face button** to grab. As P2, try **U** or the **west face button** just as Tifa reaches. An early punch [interrupts the grab](screenshots/README.md#one-tick-changes-a-throw). If she catches Han, try Low to change Tifa’s throw. Choose first to two wins, then press **Enter** on the result screen for a rematch.

[Match guide](native-versus.md) · [Moves in v0.8.0](native-versus.md#more-inputs) · [Replayable combat screenshots](screenshots/README.md#native-combat) · [Arena gallery](screenshots/README.md#the-eleven-arenas)

## Native fighter

Select **PlayStation** or **Enhanced** and choose **Native fighter** on the main screen, even before first setup. The viewer opens a selected image or installed US disc automatically. You can also choose or drop a US BIN, single-track CUE or 2,048-byte data ISO on the viewer. This viewer only reads the data it needs. For normal play, keep the full raw image with XA audio and movies.

Press **V** for bind view, **C** to change outfits, **J** for joints, **Space** to pause and **F1** or gamepad **Start** for controls. You can also run `app/engine/ehrgeiz-fighter.exe` directly. [Controls, frame export and how the native viewer works](native-fighter.md)

## First run

1. Download the Windows ZIP and `SHA256SUMS.txt` from the same release. Compare the matching entry with the result of this command in your download folder.

   ```powershell
   Get-FileHash -Algorithm SHA256 -LiteralPath .\OpenEhrgeiz-US-win64.zip
   ```

2. Extract the whole ZIP to a writable folder. Keep `app` beside `OpenEhrgeiz.exe`. Setup of the PlayStation game needs about 750 MB of free space on the drive that holds `%LOCALAPPDATA%`, and a rebuild as much again until it is done. With all editions installed, allow several GB of free space.
3. Open **OpenEhrgeiz.exe**. Choose an edition, a player mode and **Files and options**. **Choose files…** opens the same page on a new installation. Use **Browse…**, drop files onto the launcher or paste paths.
4. Choose **Set up and play** and leave the launcher open. [View log](screenshots/windows-working.png) shows the current stage. The first build can take several minutes.
5. Next time, select the edition and choose **Play (recompiled)** for console editions or **Play** for arcade editions. The launcher remembers your choices. Use **Files and options** to change them. Keep your original media for recovery.

| One-time setup | Later launches |
| --- | --- |
| [![Choose an edition](screenshots/windows-setup.png)](screenshots/windows-setup.png) | [![Ready to play](screenshots/windows-ready.png)](screenshots/windows-ready.png) |

### Which files do I choose?

| Edition | Local files |
| --- | --- |
| [PlayStation](screenshots/windows-psx.png) | The US disc below. Unpack a compressed disc backup first. |
| [Enhanced](screenshots/windows-enhanced.png) | Same disc. Add `ehrgeiz.zip` for arcade geometry, sound and texture sources. With only the disc, the texture builder uses higher-detail PlayStation data. |
| [Arcade · World](screenshots/windows-arcade.png) | `ehrgeiz.zip`, the EG2 parent set |
| [Arcade · US](screenshots/windows-arcade-us.png) | `ehrgeiz.zip` plus `ehrgeizua.zip`, the two EG3 program files |

Keep both arcade ZIPs zipped. A World archive imported for any edition is available to the others. The two arcade programs keep separate installations. Neither requires the disc. [Archive requirements and enhanced options](arcade-assets.md)

| Enhanced console game | US arcade game |
| --- | --- |
| [![Choose the disc, optional World ZIP and enhancements](screenshots/windows-enhanced.png)](screenshots/windows-enhanced.png) | [![Choose both arcade ZIPs](screenshots/windows-arcade-us.png)](screenshots/windows-arcade-us.png) |

In **Enhanced**, choose textures, geometry and voices/effects independently. **Keep PSX arrangements** retains the console arrangements alongside arcade replacements. **PSX soundtrack** plays disc music throughout. **Arcade mixes** replaces the mapped arrangements as well. **Apply options** returns to the main screen. Use **Apply and play** to start an installed edition with your changes.

### Optional fighter improvements

On **Files and options**, check **Fighter detail** for softer lighting and, with **HD textures**, extra surface detail. **Smooth fighters** keeps fractional positions and rounds Koji’s elbows and knees. Choose either or both. Click **Apply options** to save your choices or **Apply and play** if setup is complete. Both start unchecked and work with the US disc alone. Use a local GPU fight with [one of the supported outfits](fighter-detail.md). Both options stay off online.

### Disc requirements

The [US BIN image](../data/disc-us.json) is one `MODE2/2352` track of **697,565,568 bytes**. A raw image named `.iso` works if its bytes match. A converted ISO with 2,048-byte sectors lacks the XA data. For a CUE, use one relative `BINARY` file under the sheet’s folder, `TRACK 01 MODE2/2352` and `INDEX 01 00:00:00`. If the sheet uses a different layout, select the raw `.bin` or `.iso` directly.

[Disc setup](../launcher/disc_setup.py) verifies the image size and SHA-256 and checks the six extracted executables. The [installer](../launcher/setup_game.py) builds six players, including the fighter with its [eight overlays](../data/overlays-ez00-us.tsv). Offline play follows the boot program to the title menu, preserving video memory and the requested stack when switching executables.

Setup reads your original files without modifying or uploading them. It runs a short startup check before promoting a new installation. On later runs, it checks the installed files against `game\ready.json`. A changed package or failed file check can trigger a rebuild from the local disc copy.

## Controls and local play

[![Classic keyboard and gamepad controls in OpenEhrgeiz](screenshots/windows-controls.png)](screenshots/windows-controls.png)

The [launcher](../launcher/Launcher.cs) remembers the offline mode and keyboard layout when you start play. **Controls** switches P1 between **Classic** (default) and **WASD**. The keys refer to physical positions on a US keyboard.

| Mode | What to connect |
| --- | --- |
| **Solo** | P1 uses the keyboard or the first SDL3 gamepad. |
| **Two players** | Share one keyboard or connect two gamepads. The first controls P1, the second P2. |
| **Keyboard + pad** | P1 uses the keyboard. The first gamepad controls P2. Local P2 keys still work. |

In the PlayStation fighter, **P2 presses Start at character selection** to join. In System 12, **Select inserts a coin**. Use Right Shift, Tab on WASD, Backspace for local P2 or the corresponding gamepad button. Then press Start.

| Action | P1 Classic | P1 WASD | Local P2 | Gamepad |
| --- | --- | --- | --- | --- |
| Up / left / down / right | Arrows | W / A / S / D or arrows | I / J / K / L | D-pad or left stick |
| Cross / Circle / Square / Triangle | Z / X / A / S | E or Space / F / V / C | N / M / U / O | Bottom / right / left / top |
| L1 / R1 | Q / E | Left Ctrl / R | Y / P | Shoulders |
| L2 / R2 | 1 / 3 | Q / Left Shift | 7 / 9 | Triggers |
| L3 / R3 | C / V | Z / X | B / H | Stick clicks |
| Start | Enter | Enter | Right Ctrl | Start or Menu |
| Select | Right Shift | Tab or Right Shift | Backspace | Back or equivalent |

**F11** toggles fullscreen. **Escape** exits. On the GPU renderer, **F1** cycles resolution, **F2** toggles filtering, **F3** changes aspect offline and **F4** toggles dithering. **F6** toggles GPU texture replacements. **F7** switches replacement music and disc music during an enhanced fight. See the [player source](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/runtime/play.c) for the mappings.

### Online play

Use the same release, a matching projection and a trusted network or relay. PlayStation and Enhanced can pair. Both use original geometry online. Arcade World pairs with World, US with US. On each PC choose [**Online…**](screenshots/windows-online.png), enter the connection details, choose **Use connection**, then **Play (recompiled)** for console editions or **Play** for arcade editions. Each person uses P1 keys or the first gamepad on their own PC. Online play leaves local memory cards disconnected.

- For a direct game, one player selects **Direct host** and a UDP port (default `7845`). The other selects **Direct join** and enters the host address and port, for example `192.168.1.8:7845`.
- Through an existing relay, choose **Relay host** and **Relay join**. Use the same server address and port (usually `7847`) and the same room number from 1 to 999999.
- The host chooses an input delay of 1–30 frames (default 2). A PlayStation session starts in the fighter. The guest presses Enter or gamepad Start at character selection. Changing programs ends the session. In either arcade edition both players insert credit and press Start.

The Windows release lets you enter a host or relay address. The [online guide](online.md) also describes the source launcher’s lobby browser and how to run a relay.

## Saves and recovery

Open `%LOCALAPPDATA%\OpenEhrgeiz\us` in Windows. Close the game and any MCP session before copying files or changing installations.

| Item | Purpose |
| --- | --- |
| `save.mcd` and `save2.mcd` | Offline memory cards shared by both PlayStation editions, 128 KiB each. Use the game’s save function and back up both files. Changing the disc keeps them. |
| `launcher.ini` | Player mode, keyboard, update preference, selected edition and enhanced options. |
| `setup.log` | Most recent setup or play log. Save a copy before another attempt. |
| `game` | Private player files, `ready.json` and `disc.bin`. Keep the entire folder private. |
| `media` | Checked copies of the arcade archives. |
| `packs` | Enhanced textures and, with the World archive, geometry and sound. |
| `arcade-eg2` and `arcade-eg3` | Separate World and US players and board files. |

- **Missing files or wrong edition** — Extract the full ZIP into a fresh folder. Keep each game’s launcher with its own `app` directory.
- **Size, track or SHA-256 error** — Recheck the [disc requirements](#disc-requirements). If the local copy is damaged, use **Files and options** to rebuild from the original.
- **Missing or wrong arcade set** — Check [the archive list](arcade-assets.md#supported-rom-sets). US needs the World ZIP as well. Leave both archives zipped. Select the correct files in **Files and options**.
- **Interrupted installation** — Run `--smoke-test` once. If `game` is absent and `previous\ready.json` exists, setup restores the previous installation. If both folders exist or a receipt is missing, inspect and back up the folders before retrying. Folders named `preserved-*` can contain modified or additional files from the old installation.
- **“Arcade Mode data is corrupted”** (or Quest Mode) — A save was cut short, for example by closing the window. Close the game and choose **Play (recompiled)** again. The launcher deletes the unfinished file, which never holds any progress, and you can save again.
- **Player fails to start** — Check **View log** or `setup.log` for the last failure. Check free space, write access and the two card sizes. Close other copies of the launcher before retrying.

## Optional updates

The **Auto update checks** option starts off. The launcher saves your choice immediately. When enabled, it checks [GitHub releases](https://github.com/CodaLilitari/OpenEhrgeiz/releases) at startup. After a successful check it skips automatic checks for 24 hours. **Check now** works with the option off and bypasses that interval. A failed check leaves local play available. Automatic checks skip unattended runs, previews and explicit setup.

A newer stable `vMAJOR.MINOR.PATCH` release prompts you before downloading. Choose **Play current** or **Back** to keep the current version. **Install and play** rechecks the offered version, downloads the ZIP, verifies the published size and SHA-256, checks the archive structure and package digest, and opens the new launcher. During first setup the buttons read **Use current** and **Install and open**.

The [updater](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/tools/psxupdate.py) creates a sibling folder such as `OpenEhrgeiz-v0.8.0`. It refuses to overwrite an existing folder. Use the new EXE for future launches. Versions share the same local files and cards, so switching back can trigger another build. The updater contacts GitHub for release information and approved downloads. It sends no game files or local settings.

## Command line and verification

Run these examples individually from the extracted folder in PowerShell. Piping to `Out-Host` waits for the Windows GUI executable and displays its output. Check `$LASTEXITCODE` immediately afterwards.

```powershell
.\OpenEhrgeiz.exe --setup-only --disc "D:\Discs\Ehrgeiz.bin" | Out-Host
.\OpenEhrgeiz.exe --edition enhanced --setup-only --arcade-zip "D:\Arcade\ehrgeiz.zip" | Out-Host
.\OpenEhrgeiz.exe --edition arcade --setup-only --arcade-zip "D:\Arcade\ehrgeiz.zip" | Out-Host
.\OpenEhrgeiz.exe --edition arcade-us --setup-only --arcade-zip "D:\Arcade\ehrgeiz.zip" --clone-zip "D:\Arcade\ehrgeizua.zip" | Out-Host
.\OpenEhrgeiz.exe --edition enhanced --play --music mixed --fighter-detail --smooth-fighters | Out-Host
.\OpenEhrgeiz.exe --edition arcade-us --smoke-test | Out-Host
.\OpenEhrgeiz.exe --verify-reference | Out-Host
.\OpenEhrgeiz.exe --play --mode mixed --kb-layout classic | Out-Host
```

- `--setup` opens the selected edition’s files page. `--setup-only` prepares it without playing. Supply the relevant files the first time. Specify `--edition` on direct launches. The default with no media flags is `psx`.
- `--music psx|mixed|arcade` selects disc music, retained arrangements or all mapped arcade mixes. `--no-textures`, `--no-geometry` and `--no-sfx` independently disable enhanced features.
- `--fighter-detail` and `--smooth-fighters` are independent local options for `--edition enhanced`. Omit them for the earlier look. `--no-textures` removes material replacements and leaves pose lighting available.
- `--smoke-test` runs five frames for either arcade edition. For PlayStation it checks that the boot program requests TOP00 within 120 frames, transfers the stack and 1 MiB VRAM snapshot, then runs TOP00 for three frames. A fresh installation already runs this check.
- `--verify-reference` runs the [top00-fmv-900 movie case](../data/runs-us.json) for 900 frames using the CPU renderer and dummy SDL drivers. It checks the final frame hash and counters. The audio waveform, controller hardware and network play are outside this check.
- `--play` starts directly. Select `--mode solo`, `two` or `mixed` and `--kb-layout classic` or `wasd`. Direct launches default to `solo` and `classic`. For one local player online, use `--host PORT`, `--join HOST:PORT` or `--relay HOST:PORT --room NUMBER`. The relay host adds `--relay-host`. Only hosts set `--input-delay FRAMES`.
- `--check-updates` alone performs a manual check and prints `CURRENT` or an offer such as `UPDATE v0.8.0`. It never installs an update.

A successful command returns 0. Exit 10 means setup needs media for this edition. Exit 64 indicates invalid launcher arguments. Exit 70 can indicate an incomplete ZIP, a second running launcher or a process startup failure.

## Local MCP control

The commands below control the recompiled game. Use `app\python\python.exe -I -B -X utf8 app\tools\native_mcp.py --print-config` for the separate [Native Versus test session](native-versus.md#offline-test-controls). It can start any two costumes and inspect head, torso and other joints on a paused tick. Use `stages` to list the arenas and `start` with `{"stage":9}` to play on Elevator. Add `"until":"damage"` to `step` to stop on a hit. Call `combat` to inspect the move or `rematch` on the result screen.

MCP is optional. The launcher leaves your client settings untouched. After setup, a Model Context Protocol client can start a separate offline player and advance it one video frame at a time. From the extracted folder, print the configuration for this installation. The server starts only when invoked by you or a configured client.

```powershell
.\app\python\python.exe -I -B -X utf8 .\app\psxmcp.py --print-config
```

Merge the `openehrgeiz` entry into your client’s `mcpServers` section, or copy its `command` and `args` into a local stdio server definition. The server supports MCP versions `2025-11-25`, `2025-06-18`, `2025-03-26` and `2024-11-05`. The command prints absolute paths and exits. Regenerate the configuration when moving or updating the launcher. Use the matching release’s play button or `--smoke-test` first if the installed files need rebuilding.

| Tool | Example arguments | Result |
| --- | --- | --- |
| `start` | `{"preset":"fight"}` | Starts one player and pauses at a checkpoint. `{}` chooses `first`. |
| `state` | `{}` | Reports whether a session is running and, when active, its target, preset, frame, cycle count and last P1/P2 button masks. |
| `step` | `{"frames":6,"p1":["right","cross"],"p2":["left"]}` | Holds both pads for six frames, then pauses again. Omitted pads or buttons are released. |
| `screenshot` | `{}` | Sends the current game frame as a PNG to the client without advancing. `frame_sha256` hashes the source PPM bytes. |
| `stop` | `{}` | Ends the server’s own player and removes its temporary files. Stop before starting a new session. |

Use a single hold or a sequence such as `{"sequence":[{"frames":4,"p1":["start"]},{"frames":12}]}`. Each hold takes at least one frame. A call can contain up to 128 holds totaling at most 7,200 frames. The [adapter](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/tools/psxmcp.py) allows 120 seconds for player responses per call. Each pad takes up to 16 names from `up`, `left`, `down`, `right`, `cross`, `circle`, `square`, `triangle`, `l1`, `r1`, `l2`, `r2`, `l3`, `r3`, `start` and `select`.

[Presets](../launcher/agent.json) replay the project’s [recorded inputs](../data/runs-us.json) where applicable. Frame numbers count vertical blanks.

| Preset | Target or scene | Paused frame |
| --- | --- | --- |
| `first` | `ez00` fighter | 1 |
| `intro` | `top00` movie | 900 |
| `menu` | `top00` mode selection | 1,100 |
| `select` | `ez00` character selection | 700 |
| `fight` | `ez00` fight | 1,600 |
| `dungeon` | `rpg00` dungeon | 2,500 |
| `beach` | `batflg00` Battle Beach | 1,100 |
| `panel` | `batpnl00` Battle Panel | 1,100 |
| `enhanced` | Enhanced fight | 1,600 |
| `arcade`, `arcade-us` | World or US board startup | 1 |
| `arcade-fight`, `arcade-us-fight` | [World or US scripted fight](../runs/arcade-fight-1p.txt) | 2,580 |

Set up the corresponding edition first. The enhanced preset uses the CPU renderer and loads restored geometry if available. It cannot show GPU texture replacements or play the selected audio. The two arcade editions can run independently of a PlayStation setup.

MCP runs one executable at a time. A transition that requests another executable ends the session. Start the next mode by preset. It starts fresh, without the previous mode’s video memory. The PlayStation fighter starts with the game’s default settings, as if the title program had just run.

MCP has no game window, audio output, physical controller input, online play or access to the player’s memory cards. It cannot drive an existing game window or select arbitrary disc paths. The server uses local stdio. Its client receives any requested screenshots and may forward them to a model, so choose a client you trust.

## Building the package

GitHub builds the released package, on Windows x64 ([workflow](../.github/workflows/packages.yml), [how releases are made](releasing.md)). To build one yourself, use Windows x64 with Python 3.13 and the .NET Framework 4.8 C# compiler, and run this in PowerShell:

```powershell
git clone --branch v0.8.0 --recursive https://github.com/CodaLilitari/OpenEhrgeiz.git
Set-Location .\OpenEhrgeiz
python -B psyq-recomp/tools/get_build_tools.py windows ..\downloads
python -B tools/package_windows.py --downloads ..\downloads --out ..\OpenEhrgeiz-release
```

The first tool [downloads](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/tools/get_build_tools.py) Python, SDL3 and the compiler from their projects and checks their SHA-256. The second builds the runtime objects, launcher and icons, checks the finished ZIP and writes `SHA256SUMS.txt`. It needs a new output folder outside Git and takes no disc. [What is in a package and why](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/docs/packaging.md).

If you pass a package on, pass on the clean ZIP with its checksum file. Keep all installed data, disc files, arcade ZIPs, generated code, linked players and saves private. Preserve the licenses and attribution in `app\notices`, `app\python` and `app\cc`. The [compiler file list](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/tools/windows/llvm-mingw-files.txt) specifies what ships alongside the [LLVM-MinGW wrapper notice](https://github.com/mstorsjo/llvm-mingw/blob/20261215/wrappers/clang-target-wrapper.c). The installer and packaging workflow draw on [OpenMKSF](https://github.com/CodaLilitari/OpenMKSF/blob/main/docs/windows-launcher.md).
