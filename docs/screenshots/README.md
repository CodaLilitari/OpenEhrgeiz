# OpenEhrgeiz Screenshots

## Launcher

The launcher has the same screens on Windows and Linux. [Download](../../README.md#play-on-windows-or-linux) · [Windows guide](../windows-launcher.md) · [Linux guide](../linux-launcher.md) · [Release notes](https://github.com/CodaLilitari/OpenEhrgeiz/releases/tag/v0.3.1)

Extract the package and open `OpenEhrgeiz.exe` on Windows, or `OpenEhrgeiz` on Linux. Select the original US CUE or raw BIN. Choose **Set up and play** once. The next time you open the launcher, choose **Play**. Select any image to view it at full size.

### Windows launcher

| First launch · Set up and play | Later launches · Play |
| --- | --- |
| [![OpenEhrgeiz one-time disc setup](windows-setup.png)](windows-setup.png) | [![OpenEhrgeiz ready to play after setup](windows-ready.png)](windows-ready.png) |

#### During setup

The launcher verifies your disc and builds the player locally. **View log** shows the current stage. The progress count below is illustrative.

[![OpenEhrgeiz building the player with the bundled compiler](windows-working.png)](windows-working.png)

#### Controls and online play

| [Controls](../windows-launcher.md#controls-and-local-play) · Choose Classic or WASD | [Online play](../windows-launcher.md#online-play) · Choose a direct or relay connection |
| --- | --- |
| [![Classic keys and gamepad layout](windows-controls.png)](windows-controls.png) | [![Direct and relay connection options](windows-online.png)](windows-online.png) |

### Linux launcher

| First launch · Set up and play | Later launches · Play |
| --- | --- |
| [![OpenEhrgeiz one-time disc setup on Linux](linux-setup.png)](linux-setup.png) | [![OpenEhrgeiz ready to play on Linux](linux-ready.png)](linux-ready.png) |

### How these previews were made

The v0.3.1 launchers rendered the 848 × 594 previews offscreen: the [Windows one](../../launcher/Launcher.cs) on the Windows machine where [GitHub built it](../../.github/workflows/packages.yml), the [Linux one](https://github.com/CodaLilitari/psyq-recomp/blob/90fa3841c9a35a9e31217f1f7034e8a5f2b3d90b/tools/linux/launcher.c) from its package. Preview mode supplies example installation, progress and connection states. It loads no disc or personal settings and makes no network connection.

To reproduce them, open the extracted release folder and run the following loop, on Windows in PowerShell:

```powershell
foreach ($state in 'setup', 'working', 'ready', 'controls', 'online') {
    .\OpenEhrgeiz.exe --preview "windows-$state.png" --preview-state $state | Out-Host
}
```

On Linux:

```sh
for state in setup ready; do ./OpenEhrgeiz --preview "linux-$state.png" --preview-state $state; done
```

## Gameplay and movie captures

The older images below retain their original build information. The [v0.3.1 checks](../handoff.md#release-v031-for-windows-and-linux) cover the current release.

Every gameplay and movie screenshot in this directory was captured directly from our native, device-free `OpenEhrgeiz` build running over Andrei's US `SLUS-00809` disc, via `tools/check_runs.py` against [data/runs-us.json](../../data/runs-us.json), `tools/check_online.py` for 2-player online Versus, and `ehrgeiz-headless-ez00` for the *Final Fantasy VII* roster captures, then scaled to PlayStation 4:3 CRT display aspect (`640×480`). Those marked **21 December** come from the current toolkit with all eight device models off. The others are from 17 December (`psyq-recomp` `6e0c9f5`, six models off).

The fight captures of 17 December were made by starting `EZ00.EXE` directly, without the title program's settings, so their round clocks count down from 20 ([why](../disc-notes.md#the-six-executables)).

| Screenshot | Target / Case | Native VRAM | Display | How it was captured |
| --- | --- | --- | --- | --- |
| [ez00-online-sephiroth-vs-cloud.png](ez00-online-sephiroth-vs-cloud.png) | `ez00` / `online` (1560f) | 368×480i | 640×480 | `python -B tools/check_online.py` (frame 1560, 2-process online UDP/Relay Versus: **Sephiroth** P1 vs. **Cloud Strife** P2, 52/52 bit-identical fingerprints, 0 desyncs), 21 December |
| [ez00-sephiroth-select.png](ez00-sephiroth-select.png) | `ez00` (Sephiroth select) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma` (9× right on Arcade Character Select `ovl533`) |
| [ez00-sephiroth-fight.png](ez00-sephiroth-fight.png) | `ez00` (Sephiroth fight) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma` (Sephiroth wielding Masamune vs. Inoba in the ring) |
| [ez00-cloud-fight.png](ez00-cloud-fight.png) | `ez00` (Cloud fight) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma` (Cloud Strife with Buster Sword vs. Inoba) |
| [ez00-tifa-fight.png](ez00-tifa-fight.png) | `ez00` (Tifa fight) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma` (Tifa Lockhart landing twin combo hits on Inoba) |
| [top00-intro-fmv.png](top00-intro-fmv.png) | `top00` / `top00-fmv-900` | 320×240 (MDEC) | 640×480 | `python -B tools/check_runs.py --case top00-fmv-900` (frame 900, `OPENS.STR` CG FMV + XA audio via `libcd_direct` + `libpress`) |
| [top00-mode-select.png](top00-mode-select.png) | `top00` / `top00-menu-1100` | 512×480i | 640×480 | `python -B tools/check_runs.py --case top00-menu-1100` (frame 1100, 4-tile Mode Select via `runs/top00-menu.txt`) |
| [ez00-title-screen.png](ez00-title-screen.png) | `ez00` (500 frames) | 368×480i | 640×480 | `build/ehrgeiz-headless-ez00 EZ00.EXE --disable-device sio0,cdrom,gpu,mdec,spu,dma --frames 500` |
| [ez00-character-select.png](ez00-character-select.png) | `ez00` / `ez00-charsel-700` | 368×480i | 640×480 | `python -B tools/check_runs.py --case ez00-charsel-700` (frame 700, Arcade Character Select `ovl533`, Godhand, native `InitTAP`/`StartTAP`), 21 December |
| [ez00-arcade-fight.png](ez00-arcade-fight.png) | `ez00` / `ez00-fight-1600` | 368×480i | 640×480 | `python -B tools/check_runs.py --case ez00-fight-1600` (frame 1600, Godhand vs. Inoba, `ALLBIN.BIN` overlays + XA music + SPU SFX), 21 December |
| [ez00-practice-shot.png](ez00-practice-shot.png) | `ez00` / `ez00-practice-2460` | 368×480i | 640×480 | `python -B tools/check_runs.py --case ez00-practice-2460` (frame 2460, Practice in Hong Kong, Godhand's shot in flight), 21 December |
| [ez00-versus-airship.png](ez00-versus-airship.png) | `ez00` / `ez00-versus-1900` | 368×480i | 640×480 | `python -B tools/check_runs.py --case ez00-versus-1900` (frame 1900, VS mode with two pads, Lee Shuwen vs. DASHER Inoba on the Airship), 21 December |
| [top00-save-completed.png](top00-save-completed.png) | `top00` / `top00-save-1500` | 512×480i | 640×480 | `python -B tools/check_runs.py --case top00-save-1500` (frame 1500, the options saved to a new memory card), 21 December |
| [rpg00-forsaken-dungeon.png](rpg00-forsaken-dungeon.png) | `rpg00` / `rpg00-dungeon-2500` | 512×480i | 640×480 | `python -B tools/check_runs.py --case rpg00-dungeon-2500` (frame 2500, Brand New Quest / Forsaken Dungeon, Koji & Clair + XA music) |
| [batflg00-battle-beach.png](batflg00-battle-beach.png) | `batflg00` / `batflg00-beach-1100` | 368×480i | 640×480 | `python -B tools/check_runs.py --case batflg00-beach-1100` (frame 1100, Battle Beach 3D sprint minigame + XA music + SPU SFX), 21 December |
| [batpnl00-battle-panel.png](batpnl00-battle-panel.png) | `batpnl00` / `batpnl00-panel-1100` | 512×480i | 640×480 | `python -B tools/check_runs.py --case batpnl00-panel-1100` (frame 1100, Battle Panel 8×8 3D Othello minigame + XA music + SPU SFX), 21 December |
