# Handoff, December 2026

## Windows release v0.3.0

See [the launcher guide](windows-launcher.md) for packaging, updates, troubleshooting and the offline MCP interface. The release bundles the toolkit at [v0.1.0-preview.2](https://github.com/CodaLilitari/psyq-recomp/releases/tag/v0.1.0-preview.2). Keep the [agent presets](../launcher/agent.json), [run manifest](../data/runs-us.json) and [packaged input scripts](../tools/package_windows.py) in sync.

The December 19 verification reproduced all eight [headless cases](../data/runs-us.json) from a verified US disc, including the reference audio hashes. Repeat the disc tests after any change to the runtime or game glue. The [setup tests](../tests/test_launcher_setup.py) and [disc tests](../tests/test_launcher_disc.py) use synthetic fixtures.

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

## Next high-leverage threads

1. **Higher internal resolution & widescreen in `gpu_hw.c`:** All five mode EXEs already run cleanly through `libgpu_direct` and `play.c` + `gpu_hw.c`; tune 480i interlaced deinterlacing / internal upscaling and optional 16:9 aspect projection for `EZ00` and `RPG00`.
2. **Memory card save/load coverage:** Exercise the Memory Card tile in `TOP00.EXE` and dungeon save stations in `RPG00.EXE` (`BASLUS-00809`) with `--card` over native `libmcrd`.
3. **Additional mode & character testing:** Exercise `ovl531` (Practice), `ovl532` (VS / Tournament), `ovl534` (Stage Select), `ovl535` (Ending / Credits), and Final Fantasy VII guest fighters (Cloud, Tifa, Sephiroth, Yuffie, Vincent, Zack) + deeper floors of the Forsaken Dungeon (`RPG00.EXE`), adding any newly encountered `libspu`/`libgpu` helpers if reached.
4. **Unified single-binary dispatch (optional quality-of-life):** Bundle the six targets into one process if desired so mode switches skip spawning a child process while keeping the same 1 MB VRAM handoff semantics as `tools/launch.py`.
