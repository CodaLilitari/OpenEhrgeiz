# OpenEhrgeiz Screenshots

[Windows setup](windows-setup.png) is an offscreen rendering of the WinForms interface. Reproduce it from the Windows release with `OpenEhrgeiz.exe --preview windows-setup.png --preview-state setup`. The art is drawn by [the launcher](../../launcher/Launcher.cs) with no game files loaded.

Every gameplay and movie screenshot in this directory was captured directly from our native, device-free `OpenEhrgeiz` build running over Andrei's US `SLUS-00809` disc with **all six PlayStation hardware device models switched off (`--disable-device sio0,cdrom,gpu,mdec,spu,dma`)** on `psyq-recomp` (`6e0c9f5`), via `tools/check_runs.py` against [data/runs-us.json](../../data/runs-us.json), `tools/check_online.py` for 2-player online Versus, and `ehrgeiz-headless-ez00` for the *Final Fantasy VII* roster captures, then scaled to PlayStation 4:3 CRT display aspect (`640×480`).

| Screenshot | Target / Case | Native VRAM | Display | How it was captured |
| --- | --- | --- | --- | --- |
| [ez00-online-sephiroth-vs-cloud.png](ez00-online-sephiroth-vs-cloud.png) | `ez00` / `online` (1560f) | 368×480i | 640×480 | `python -B tools/check_online.py` (frame 1560, 2-process online UDP/Relay Versus: **Sephiroth** P1 vs. **Cloud Strife** P2, 52/52 bit-identical fingerprints, 0 desyncs) |
| [ez00-sephiroth-select.png](ez00-sephiroth-select.png) | `ez00` (Sephiroth select) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma` (9× right on Arcade Character Select `ovl533`) |
| [ez00-sephiroth-fight.png](ez00-sephiroth-fight.png) | `ez00` (Sephiroth fight) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma` (Sephiroth wielding Masamune vs. Inoba in the ring) |
| [ez00-cloud-fight.png](ez00-cloud-fight.png) | `ez00` (Cloud fight) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma` (Cloud Strife with Buster Sword vs. Inoba) |
| [ez00-tifa-fight.png](ez00-tifa-fight.png) | `ez00` (Tifa fight) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma` (Tifa Lockhart landing twin combo hits on Inoba) |
| [top00-intro-fmv.png](top00-intro-fmv.png) | `top00` / `top00-fmv-900` | 320×240 (MDEC) | 640×480 | `python -B tools/check_runs.py --case top00-fmv-900` (frame 900, `OPENS.STR` CG FMV + XA audio via `libcd_direct` + `libpress`) |
| [top00-mode-select.png](top00-mode-select.png) | `top00` / `top00-menu-1100` | 512×480i | 640×480 | `python -B tools/check_runs.py --case top00-menu-1100` (frame 1100, 4-tile Mode Select via `runs/top00-menu.txt`) |
| [ez00-title-screen.png](ez00-title-screen.png) | `ez00` (500 frames) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma --frames 500` |
| [ez00-character-select.png](ez00-character-select.png) | `ez00` / `ez00-charsel-700` | 368×480i | 640×480 | `python -B tools/check_runs.py --case ez00-charsel-700` (frame 700, Arcade Character Select `ovl533`, Godhand, native `InitTAP`/`StartTAP`) |
| [ez00-arcade-fight.png](ez00-arcade-fight.png) | `ez00` / `ez00-fight-1600` | 368×480i | 640×480 | `python -B tools/check_runs.py --case ez00-fight-1600` (frame 1600, Godhand vs. Inoba, `ALLBIN.BIN` overlays + XA music + SPU SFX) |
| [rpg00-forsaken-dungeon.png](rpg00-forsaken-dungeon.png) | `rpg00` / `rpg00-dungeon-2500` | 512×480i | 640×480 | `python -B tools/check_runs.py --case rpg00-dungeon-2500` (frame 2500, Brand New Quest / Forsaken Dungeon, Koji & Clair + XA music) |
| [batflg00-battle-beach.png](batflg00-battle-beach.png) | `batflg00` / `batflg00-beach-1100` | 368×480i | 640×480 | `python -B tools/check_runs.py --case batflg00-beach-1100` (frame 1100, Battle Beach 3D sprint minigame + XA music + SPU SFX) |
| [batpnl00-battle-panel.png](batpnl00-battle-panel.png) | `batpnl00` / `batpnl00-panel-1100` | 512×480i | 640×480 | `python -B tools/check_runs.py --case batpnl00-panel-1100` (frame 1100, Battle Panel 8×8 3D Othello minigame + XA music + SPU SFX) |
