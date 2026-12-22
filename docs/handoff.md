# Handoff, December 2026

## Pick up here (22 December 2026)

Red reviewed v0.3.0 by playing it, fixed what stopped or went wrong, moved all six programs to the current toolkit and made a Linux package. **v0.3.1 is the release with all of it,** and the first that [GitHub builds](releasing.md).

### Faults in v0.3.0, fixed in v0.3.1

1. **Practice mode stopped the game** as the fight loaded (`call to 8001b218`). Only the Practice overlay (`ovl531`) uses that function, and the recompiler did not look there. It now [analyses overlays and main program together](https://github.com/CodaLilitari/psyq-recomp/blob/main/docs/architecture.md#4-what-exists). Pinned as `ez00-practice-2460`.
2. **Shots stopped the game** in Hong Kong, the Colosseum, the Elevator and the Underground. The game's own code overflows an `add` there ([disc notes](disc-notes.md#the-six-executables)). [ehrgeiz_game.c](../src/ehrgeiz_game.c) lets it wrap.
3. **Saves did not finish, and none were found to load.** The game looks for its file through the kernel's device table, which the toolkit did not have. Pinned as `top00-save-1500`, card image included. Every try left a temporary file on the card, and with one there the game calls its data corrupted and will not save, as it would on a console. The launchers now delete it before play (`drop_unfinished_save` in [launch.py](../tools/launch.py), [tests](../tests/test_unfinished_save.py)).
4. **The fighter had no settings when started on its own**, as online play, the source GUI and the MCP adapter do. Matches were single sets of 20 seconds. [launch.py](../tools/launch.py) and the launcher now run the title program unseen for five frames to get them (`title_state`).
5. **Many sound effects in fights played at a bent pitch.** Our glue sent `SpuSetReverbVoice` to the pitch modulation register, so one voice changed the pitch of the next.
6. **The renderer could stop** in the five larger programs. The code that blends poses keeps its return address in a register, and the recompiler had no answer for a return through that. Four functions it calls were listed as jump table targets instead ([disc notes](disc-notes.md#the-six-executables)). Found by reading the code. We never saw it happen in play.
7. **One datagram could stop the relay server.** A packet from source port 0 raised an error in [lobby_server.py](../tools/lobby_server.py). It is now ignored ([test](../tests/test_check_online.py)).

### On the current toolkit

- **The pin is [`90fa384`](https://github.com/CodaLilitari/psyq-recomp/tree/90fa3841c9a35a9e31217f1f7034e8a5f2b3d90b).** Its recompiler also translates functions that nothing in a program refers to, in case a data file names one ([why](https://github.com/CodaLilitari/psyq-recomp/blob/90fa3841c9a35a9e31217f1f7034e8a5f2b3d90b/docs/handoff.md#functions-the-recompiler-missed)). That adds 1,373 functions across the six programs, 10,377 in all. Searching the disc's data files for their addresses found only chance matches in packed data, so this guards against a stop and fixes none we know of. The recorded runs came out the same, cycle for cycle. It also stops finding deleted memory card files, which the BIOS leaves out.
- **All eight device models are off.** The interrupt controller and the timers followed the other six. The glue in `src/<target>/psyq_glue.c` now names libetc's eleven functions, the five root counter functions and `CdRead`, `CdReadSync` and `SpuSetReverbVoice` at their right addresses. 94 library functions are native in each larger program, 100 in `EZ00.EXE` and 26 in the boot program.
- **Two functions needed code of their own.** [sequencer.c](../src/sequencer.c) does what `SsInit` does last, which writes sound registers directly. `pad_vblank_pending` answers for a test inside the pad driver that reads the interrupt mask.
- **The pin had to leave v0.3.0's toolkit for another reason.** The toolkit of v0.3.0 contained [library code translated from a game](https://github.com/CodaLilitari/psyq-recomp/blob/main/docs/handoff.md#library-code-taken-out). It is out of the toolkit's `main`, but still in the source bundled with the v0.3.0 download.
- **Every library call was compared with the original**, in every program that has it. [probes/](../probes/README.md) has the scripts and the differences that remain.
- **The references were recorded again**, after looking at each frame. The movie, the menu, the VS fight and the dungeon are the same picture as before. The others differ by a moment or by what the game draws at random, because native calls take different time.
- **A release packages every file in `src/`.** The list used to be typed by hand and would have missed `sequencer.c` ([test](../tests/test_packages.py)).

### Checked

- **Recorded runs:** `python -B tools/check_runs.py`, all eleven, on Linux with gcc.
- **Both packages,** as GitHub built them: [Release v0.3.1](#release-v031-for-windows-and-linux).
- **Online:** [direct and through the relay](online.md#end-to-end-verification-21-december-2026), 52 of 52 state comparisons each, no desyncs. A Windows and a Linux player [agree just as well](online.md#windows-against-linux).
- **Library calls:** compared with the originals, program by program, the movie functions also with 1,000 made-up movies each ([probes/](../probes/README.md)).
- **Played by script, no stops:** random fights with all 17 fighters, in all eleven arenas; Arcade with Godhand to the end, after which Koji Masuda is open, as [the game's rules](disc-notes.md#the-six-executables) say; both minigames to their end; two random quests of about 19,000 frames; saving, saving over it, loading, and a cold start that carries changed settings into the fighter. The other five locked fighters were opened by setting the word that records Arcade wins, in a private build.
- **With no button pressed:** the opening movie plays to its end and leads to the menu, and the title program and the fighter hand over to each other for one demo fight after another. We watched six changes of program.
- **Rendering:** at 1x the player window's renderer draws all ten recorded scenes like the software renderer, within 0.7 of 255 levels on average. At 4x they are the same scenes with finer edges. This was a Vulkan driver without a graphics card.
- **Not checked:** the game on a real Windows PC; graphics cards, sound output and controllers on either system; two PCs over the internet; the quest beyond its first floors.

### Next, in order

1. **One window for all six programs.** Every change of program, such as leaving the title for a fight, closes the window and opens another, and fullscreen is lost. Linking the programs into one player, or handing the window over, would fix that. `LoadAndExecute` and the VRAM handoff can stay as they are.
2. **Higher resolution and widescreen.** All five larger programs draw 480 lines interlaced, which the toolkit's GPU renderer has not been tuned for.
3. **The quest.** Random play only wanders the first floors. Deeper floors, the town and the quest's own save (`RPG00.EXE` has the same `BASLUS-00809`) are untested.
4. **Real hardware.** Physical controllers, and a match between two PCs over the internet.
5. **The next toolkit version** opens the player's window as large as suits the screen, instead of 960 × 720. When moving the pin, give the player `--title OpenEhrgeiz` in `player_command` of [setup_game.py](../launcher/setup_game.py), or its window is still called "psyq-recomp play".

## Release v0.3.1, for Windows and Linux

The guides for [Windows](windows-launcher.md) and [Linux](linux-launcher.md) cover setup, updates, troubleshooting and the offline MCP interface, and [Making a release](releasing.md) the steps. Keep the [agent presets](../launcher/agent.json), [run manifest](../data/runs-us.json) and [packaged input scripts](../tools/package_windows.py) in sync. Repeat the disc tests after any change to the runtime or game glue. The [setup tests](../tests/test_launcher_setup.py) and [disc tests](../tests/test_launcher_disc.py) use synthetic fixtures.

**How it was built.** GitHub built both packages in [one run](https://github.com/CodaLilitari/OpenEhrgeiz/actions/runs/51025362579) of the [Packages workflow](../.github/workflows/packages.yml): the ZIP on Windows, with its launcher, and the tar.gz on Ubuntu 22.04. [v0.3.1.sha256](releases/v0.3.1.sha256) has their hashes. The run also tried both without a disc, with a small PlayStation program of our own: on Windows, Ubuntu 22.04 and 26.04, Debian 12, Fedora, Arch Linux and openSUSE Tumbleweed. That program was drawn through Direct3D 12 on Windows and through Vulkan on Ubuntu 26.04, by drivers that need no graphics card.

**How it was checked,** with those two files and the real disc:

- **Linux:** one-time setup on Ubuntu 22.04 and 24.04, which gave the same players on both; `--verify-reference`; the [recorded runs](../tools/check_runs.py) on the installed players, cycle counts and saved card included; every MCP preset; an update to the published release. An earlier build of the same launcher was also operated in X11 and Wayland sessions, and started the game up to the mode select screen, drawn by Mesa's software Vulkan.
- **Windows, under Wine:** one-time setup; an update of a v0.3.0 installation, without the disc and with its saves kept; `--verify-reference`; the same recorded runs; every MCP preset. The updater in v0.3.0 finds and installs the published ZIP.
- **Online:** [a Windows against a Linux player](online.md#windows-against-linux), each as host once, direct and through a relay.

The window of the Windows launcher is that of v0.3.0, without the faint line that was beside its logo.

## Windows release v0.3.0 (19 December 2026)

The release bundled the toolkit at [v0.1.0-preview.2](https://github.com/CodaLilitari/psyq-recomp/releases/tag/v0.1.0-preview.2).

The December 19 verification reproduced all eight [headless cases](../data/runs-us.json) from a verified US disc, including the reference audio hashes.

The Windows release passed setup, a cached restart, rejection of a bad replacement CUE and the movie check. Both direct and relay loopback matches using the installed players reproduced all 52 state comparisons per match over 1,560 frames with 25 ms simulated one-way latency and 5 ms jitter. The final PPM hash for both was `e7ad8f79e02fef8907dbeb865ac2630a57654441bf4cd304ad9ad277b55dc41d`. The MCP adapter reproduced the PPM hashes of all named reference checkpoints in the preset list. See the [online test](../tools/check_online.py) and [agent guide](windows-launcher.md#local-mcp-control).

## Verification changes (19 December 2026)

The [controls guide](../README.md#keyboard-and-gamepads) covers local play on one keyboard, two gamepads, or a keyboard and one controller. The SDL launcher enables left-stick movement on digital pads. The toolkit tests inject keyboard events and use virtual gamepads. Physical controllers and retail matches still need a hardware check.

Update the toolkit submodule and rebuild both runners. [Scripted runs](../tools/check_runs.py) now reject stale files, incomplete frame or audio output and unexpected stops, including during `--update`. The [launcher](../tools/launch.py) uses the stack requested by each handoff and checks the next VRAM snapshot. The [boot test](../tests/test_check_runs.py) allows an early transfer to `TOP00.EXE`.

[Online verification](online.md#checking-a-match) now checks the full match and relay shutdown. [Setup tests](../tests/test_ehrgeiz_setup.py) cover separate ZIP backups, overlay hashes, failure reporting and cancellation. Run `python -B -m unittest discover tests -v` with the toolkit present. The historical notes below describe earlier revisions.

## Earlier results (17 December 2026)

OpenEhrgeiz is running as a full **device-free native PlayStation recompilation** across **all six US (`SLUS-00809`) executables and all eight `EZ00.EXE` `ALLBIN.BIN` overlays**, with all six hardware device models switched off (`--disable-device sio0,cdrom,gpu,mdec,spu,dma`), verified deterministically by `tools/check_runs.py` against [data/runs-us.json](../data/runs-us.json):

- **Six native targets + 8 overlays:** `boot` (`SLUS_008.09`), `top00` (`TOP00.EXE`), `ez00` (`EZ00.EXE` + `ovl529..ovl535`, `ovl560`), `rpg00` (`RPG00.EXE`), `batflg00` (`BATFLG00.EXE`), and `batpnl00` (`BATPNL00.EXE`), each with clean-room PSY-Q library glue in `src/<target>/psyq_glue.c` (`libetc`, `libgpu_direct`, `libcd_direct`, `libpress`, `libspu`, `libpad`/`libtap`).
- **Visually verified 480i gameplay with zero hardware device models:**
  - `boot`: cold-boot VRAM clear → `PSX_STOP_EXEC` (`cdrom:\TOP00.EXE;1`).
  - `top00`: `OPENS.STR` 320×240 CG intro FMV (native `libcd_direct` + `libpress` + XA audio) → 512×480i 4-tile Mode Select.
  - `ez00`: 368×480i title screen → Arcade Character Select (`ovl533`, native `InitTAP`/`StartTAP` input) → live 3D fighting (Godhand vs. Inoba, `ALLBIN.BIN` overlays, XA music + SPU SFX).
  - `rpg00`: 512×480i Brand New Quest / Forsaken Dungeon live 3D gameplay (Koji & Clair, XA music).
  - `batflg00`: 368×480i Battle Beach live 3D sprint minigame (XA music + SPU SFX).
  - `batpnl00`: 512×480i Battle Panel live 3D 8×8 Othello minigame (XA music + SPU SFX).
- **Multi-EXE `LoadAndExecute` chaining:** `tools/launch.py` chains cold boot (`SLUS_008.09` → `TOP00.EXE` → `EZ00.EXE` / `RPG00.EXE` / `BATFLG00.EXE` / `BATPNL00.EXE`) with 1 MB VRAM handoff preserving DreamFactory's `(960, 448, 64, 64)` state block.
- **Deterministic 2-player Online Multiplayer (`docs/online.md`) & FF7 roster verified:** Direct P2P UDP (`--host` / `--join`), NAT-friendly UDP Relay & Lobby Directory (`tools/lobby_server.py`, UDP `7847`), LAN discovery (`UDP 7846`), and integrated GUI Lobby Browser (`tools/gui.py`), verified live by `tools/check_online.py` across 1,560 frames of **Sephiroth vs. Cloud Strife** (52/52 bit-identical 30-frame fingerprints, 0 desyncs, byte-identical final frames over both Direct UDP and Relay with `PSX_NET_LAG=25:5`), alongside standalone Sephiroth, Cloud, and Tifa captures in `docs/screenshots/`.
- **Windowed SDL3 front end:** `tools/build_play.py` builds `build/ehrgeiz-play-<target>` against SDL3 + `gpu_hw.c`, `png_io.c`, and `net.c`.
- **Upstream `psyq-recomp` improvements landed along the way (`6e0c9f5`):** 480i interlaced framebuffer height & `dfe=0` rendering, exact per-overlay `overlay_roots` isolation + EOF delay-slot guards, explicit `"switches"` config support for register-held computed gotos, `BIOS A(51h) LoadAndExecute` (`PSX_STOP_EXEC` + `--vram-in`/`--vram-out`), `libcd_direct` `CdSyncCallback` + split `CdGetSector` cursor + `StCdInterrupt` STR ingestion, `libgpu_direct` warm `ResetGraph(3)` + guest `GPU_ENV` bounds init, Port 2 controller support across `libpad`/`bios`/`sio0`, and the clean-room `runtime/net.c` UDP/Relay netplay engine.
