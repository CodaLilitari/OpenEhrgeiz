# OpenEhrgeiz screenshots

## Native Versus on main

These captures show the [source build](../native-versus.md). Both launchers keep **Play (recompiled)** for the full game. **Native Versus** plays one ring with all 17 US fighters and 44 outfits. The v0.6.0 downloads below have the earlier **Native fighter** viewer and **Enhanced PSX** label.

| Windows launcher | Linux launcher |
| --- | --- |
| [![Windows native launch buttons](windows-native.png)](windows-native.png) | [![Linux native launch buttons](linux-native.png)](linux-native.png) |
| Tifa and Django in match setup | Yoko lands a two-hit sequence against Jo |
| [![Tifa in outfit 3 and Django in outfit 2](native-versus-setup.png)](native-versus-setup.png) | [![Yoko and Jo in The Ring](native-versus.png)](native-versus.png) |

Both launchers use `--preview FILE --preview-state ready`. The bottom row comes from the Windows SDL3 OpenGL build using the US disc. Set `DIR` to the locally prepared `packs/detail` directory. Outfits without matching replacements use the original disc tiles. Both PPMs were saved as PNGs at their original 1280 × 720 resolution.

~~~text
ehrgeiz-fighter --versus --disc US.bin --window --hidden --textures DIR --p1 240 --p2 195 --local --frames 65 --shot setup.ppm
ehrgeiz-fighter --versus --disc US.bin --window --hidden --textures DIR --p1 174 --p2 168 --demo --quick --frames 106 --shot fight.ppm
~~~

### Native power captures

The [Native Versus guide](../native-versus.md#fighter-powers) shows two scripted moments in The Ring. Both use the same Windows OpenGL build and detail pack as the match above. Each script moves the two fighters closer and holds Power for five ticks. The columns give the tick and both [held button masks](../native-versus.md#verify-the-checkpoint). Save the text files in a scratch folder.

**[Cloud vs Sephiroth](native-cloud.png)** · `cloud.txt`

~~~text
0 0 0
86 2 1
94 2 0
96 0 0
146 256 0
151 0 0
~~~

**[Clair vs Jo](native-jo.png)** · `jo.txt`

~~~text
0 0 0
84 2 1
92 2 0
94 0 0
144 0 256
149 0 0
~~~

~~~text
ehrgeiz-fighter --versus --disc US.bin --window --hidden --textures DIR --p1 180 --p2 198 --mute --input cloud.txt --frames 216 --shot cloud.ppm --report cloud.json
ehrgeiz-fighter --versus --disc US.bin --window --hidden --textures DIR --p1 210 --p2 174 --mute --input jo.txt --frames 204 --shot jo.ppm --report jo.json
~~~

Check the JSON reports for `"renderer":"opengl"`. At tick 216 Cloud has his sword equipped and 198 power left. At tick 204 Jo has transformed and has 159 power left. The PNGs preserve the original 1280 × 720 pixels.

## Launcher

[Download v0.6.0](../../README.md#play-on-windows-or-linux) · [Windows setup](../windows-launcher.md) · [Linux setup](../linux-launcher.md) · [Release notes](../releases/v0.6.0.md)

Extract the whole package. Open `OpenEhrgeiz.exe` on Windows or `OpenEhrgeiz` on Linux. Pick an edition, select your own files and choose **Set up and play**. Later, choose the installed edition and **Play**. To preview Koji straight from the disc, choose **Native fighter** under PlayStation or Enhanced. See [how the viewer works](../native-fighter.md).

| Edition | Files to select the first time |
| --- | --- |
| PlayStation | US `SLUS-00809` CUE and raw BIN or the raw BIN alone |
| Enhanced | The same disc. For arcade upgrades, add `ehrgeiz.zip`. |
| Arcade · World | `ehrgeiz.zip` |
| Arcade · US | `ehrgeiz.zip` and `ehrgeizua.zip` |

Both console editions use the same cards. Both arcade programs start from the arcade files alone. Setup reuses any verified media already supplied for another edition.

### Windows launcher

| Pick an edition | Play an installed edition |
| --- | --- |
| [![Windows · Pick an edition](windows-setup.png)](windows-setup.png) | [![Windows · Play an installed edition](windows-ready.png)](windows-ready.png) |

| PlayStation disc | Enhanced files and options |
| --- | --- |
| [![Windows · PlayStation disc](windows-psx.png)](windows-psx.png) | [![Windows · Enhanced files and options](windows-enhanced.png)](windows-enhanced.png) |

| World archive | World and US archives |
| --- | --- |
| [![Windows · World archive](windows-arcade.png)](windows-arcade.png) | [![Windows · World and US archives](windows-arcade-us.png)](windows-arcade-us.png) |

| Keyboard and gamepads | Direct and relay connections |
| --- | --- |
| [![Windows · Keyboard and gamepads](windows-controls.png)](windows-controls.png) | [![Windows · Direct and relay connections](windows-online.png)](windows-online.png) |

### Linux launcher

| Pick an edition | Play an installed edition |
| --- | --- |
| [![Linux · Pick an edition](linux-setup.png)](linux-setup.png) | [![Linux · Play an installed edition](linux-ready.png)](linux-ready.png) |

| PlayStation disc | Enhanced files and options |
| --- | --- |
| [![Linux · PlayStation disc](linux-psx.png)](linux-psx.png) | [![Linux · Enhanced files and options](linux-enhanced.png)](linux-enhanced.png) |

| World archive | World and US archives |
| --- | --- |
| [![Linux · World archive](linux-arcade.png)](linux-arcade.png) | [![Linux · World and US archives](linux-arcade-us.png)](linux-arcade-us.png) |

| Keyboard and gamepads | Direct and relay connections |
| --- | --- |
| [![Linux · Keyboard and gamepads](linux-controls.png)](linux-controls.png) | [![Linux · Direct and relay connections](linux-online.png)](linux-online.png) |

### During setup

Choose **View log** to see the current stage of a build. Progress below uses sample data.

| Windows | Linux |
| --- | --- |
| [![Building on Windows](windows-working.png)](windows-working.png) | [![Building on Linux](linux-working.png)](linux-working.png) |

### How these previews were made

The [Windows](../../launcher/Launcher.cs) and [Linux](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/tools/linux/launcher.c) launchers in the [tested packages](../releases/v0.6.0.sha256) rendered these 848 × 594 previews offscreen. The preview command supplies example settings, installation status and connection details.

From the extracted package on Windows, use PowerShell.

```powershell
foreach ($state in 'setup', 'psx', 'enhanced', 'arcade', 'arcade-us', 'working', 'ready', 'controls', 'online') {
    .\OpenEhrgeiz.exe --preview "windows-$state.png" --preview-state $state | Out-Host
}
```

From the extracted package on Linux, run this loop.

```sh
for state in setup psx enhanced arcade arcade-us working ready controls online
do
    ./OpenEhrgeiz --preview "linux-$state.png" --preview-state "$state"
done
```

## Native fighter

The [standalone viewer](../native-fighter.md) drew these frames from a locally supplied US disc. Each command line starts with `ehrgeiz-fighter <disc> --width 1280` and ends with `--shot <file.ppm>`. The PPMs were converted to PNG at the original 1280 × 720 resolution. The Windows and Linux [release candidate](https://github.com/CodaLilitari/OpenEhrgeiz/actions/runs/51930118921) produced identical bytes in each comparison.

| Pose | Additional arguments |
| --- | --- |
| [Punch, first costume](native-koji.png) | `--clip 1 --tick 13 --yaw 158 --pitch 5 --zoom 1.18` |
| [Reference pose with joints](native-bind.png) | `--bind --bones` |
| [Kick, second costume](native-kick.png) | `--costume 2 --clip 4 --tick 15 --yaw -14 --bones --zoom 1.1` |

![Koji Masuda extending a punch in the native viewer](native-koji.png)

| Reference pose | Second costume |
| --- | --- |
| ![Reference T-pose reconstructed from the bind vectors](native-bind.png) | ![Kick with a joint overlay](native-kick.png) |

## Classic vs Enhanced

**Try the [interactive comparison](compare.html).** Open `docs/screenshots/compare.html` in a browser from the source folder. It reads the PNGs beside it and works offline. If you download just the HTML file with GitHub’s **Download raw file** button, choose **Load screenshots from GitHub** to fetch the same [version of the captures](https://github.com/CodaLilitari/OpenEhrgeiz/tree/7a96364d5e866d47ef89ad49236023bda00f5693/docs/screenshots).

Drag the divider, or focus it and use the arrow keys. The side buttons show an entire frame and **Split** resets the divider. At **1:1**, pan the image and use the slider below. For Koji and Zack, **Isolate lighting and smoothing** switches the left side to Enhanced with only **Fighter detail** and **Smooth fighters** off. This uses the [fighter comparisons](#fighter-comparisons) below.

The [README comparisons](../../README.md#classic-vs-enhanced) use the [v0.6.0 Windows player](../releases/v0.6.0.sha256) offline. Both sides use the same US disc, Direct3D 12, 2× internal resolution and 4:3 display. The player captured the full 736 × 960 framebuffer. FFmpeg converted each capture to 1280 × 960 with the same bilinear scaling.

| Match | Classic · PlayStation | Enhanced | What changes |
| --- | --- | --- | --- |
| Lee vs Inoba on the Airship | [Frame 1,770](classic-airship.png) | [Frame 1,791](enhanced-airship.png) | Both arcade fighters load. The deck keeps its PlayStation geometry. |
| Koji vs Cloud in The Ring | [Frame 1,569](classic-koji.png) | [Frame 1,569](fighter-koji-after.png) | Koji gains lighting and smoother joints. Cloud and The Ring use arcade geometry. |
| Zack vs Cloud in The Ring | [Frame 1,489](classic-zack.png) | [Frame 1,500](fighter-zack-after.png) | Zack keeps his console model with extra shading. Cloud and The Ring use arcade geometry. |

**Classic** uses the launcher's **PlayStation** edition with no replacement packs. **Enhanced** uses the World archive with **HD textures**, **Restored geometry**, **Fighter detail** and **Smooth fighters** enabled. The Airship run loaded fighter entries 138 and 144 with zero external texture matches. The Ring runs loaded entries 336 and 180 and matched external textures. [How the packs work](../arcade-assets.md#textures-and-geometry)

The extra loading time changes when the fight starts. The pairs line up by move, animation tick and round clock. For the Airship, replay [P1](../../runs/ez00-versus-p1.txt) and [P2](../../runs/ez00-versus-p2.txt) as written for Classic. For Enhanced, add 21 frames to each input starting at frame 1,560 on both pads. The different fighter models leave small differences in position. For Koji and Zack, use the [inputs below](#reproducing-the-pairs) on both sides and stop at the frames in the table. Both fighters' joint transforms matched across editions in those two comparisons.

## Fighter comparisons

Both pictures in each pair use **Enhanced** with **HD textures** and **Restored geometry** on. Cloud uses his World arcade model. On the right, the two [fighter options](../fighter-detail.md) are on as well. Select a picture to see it at full size.

### Zack Fair

Look at the highlights along the shoulder plates and the belt. The new lighting gives the straps and gloves more shape.

| Zack in guard · Both off | Fighter detail and Smooth fighters on |
| --- | --- |
| [![Zack in guard with the standard Enhanced settings](fighter-zack-before.png)](fighter-zack-before.png) | [![Zack in guard with lighting and smoothing enabled](fighter-zack-after.png)](fighter-zack-after.png) |

### Koji Masuda

Look along the bent knee and the inside of the elbow. Koji is the only fighter with extra geometry around these joints.

| Koji attacking · Both off | Fighter detail and Smooth fighters on |
| --- | --- |
| [![Koji attacking with the standard Enhanced settings](fighter-koji-before.png)](fighter-koji-before.png) | [![Koji attacking with lighting and smoothing enabled](fighter-koji-after.png)](fighter-koji-after.png) |

### Sephiroth

The lighting follows the changing angle of the hair and coat. The original costume textures and silhouette are still recognizable.

| Sephiroth in motion · Both off | Fighter detail and Smooth fighters on |
| --- | --- |
| [![Sephiroth in motion with the standard Enhanced settings](fighter-sephiroth-before.png)](fighter-sephiroth-before.png) | [![Sephiroth in motion with lighting and smoothing enabled](fighter-sephiroth-after.png)](fighter-sephiroth-after.png) |

### Reproducing the pairs

The installed [v0.6.0 Windows player](../releases/v0.6.0.sha256) reproduced all six original v0.5.0 images byte for byte. Both runs used Direct3D 12 offline at 2×. Each pair shares the camera, input, frame and stage. FFmpeg scaled the 736 × 960 framebuffers to 1280 × 960 with bilinear filtering for 4:3 display. The [v0.6.0 checks](../releases/v0.6.0-checks.json) record both the original framebuffer hashes and the six PNG hashes. The [v0.5.0 checks](../releases/v0.5.0-checks.json) give the earlier baseline.

- **Sephiroth** uses the [P1](../../runs/online-p1.txt) and [P2](../../runs/online-p2.txt) inputs unchanged through frame 1,480, including character selection.
- **Zack** uses the events before frame 1,280 from both files. In this offline test the player selects the combat slot with `--poke 870:0x800ea9c8=19 --poke 870:0x800f69fc=19`. Capture frame 1,500.
- **Koji** starts with the same shortened inputs and uses slot `14` at both addresses. Append `1500 right 10` and `1560 triangle 15` to P1, and `1500 left 8` to P2. Capture frame 1,569.

The slot selections are only for repeatable tests. The launcher leaves the game's unlock rules in place.

## Gameplay and movie captures

| [Enhanced](enhanced-versus.png) | [Arcade · World](arcade-world.png) |
| --- | --- |
| [![Sephiroth against Cloud on a restored stage](enhanced-versus.png)](enhanced-versus.png) | [![A World EG2 match](arcade-world.png)](arcade-world.png) |
| **[Brand New Quest](psx-quest.png)** | **[Arcade · US](arcade-us.png)** |
| [![Dungeon exploration on the PlayStation game](psx-quest.png)](psx-quest.png) | [![Two players on the US EG3 board](arcade-us.png)](arcade-us.png) |

These four v0.5.0 captures come from the installed players and verified local media. Each image uses the game's 4:3 display aspect. SDL3 scaled the frames with linear filtering.

| Capture | Source and inputs | Display |
| --- | --- | --- |
| Enhanced | Linux Vulkan at 2× internal resolution, [P1](../../runs/online-p1.txt) and [P2](../../runs/online-p2.txt) replayed offline through frame 1,480 with restored geometry and textures | 1280 × 960 |
| World | [Offline preset](../../launcher/agent.json) `arcade-fight`, frame 2,580 | 640 × 480 |
| Brand New Quest | [Offline preset](../../launcher/agent.json) `dungeon`, frame 2,500 | 640 × 480 |
| US | Windows host and Linux guest, [P1](../../runs/arcade-netplay-p1.txt) and [P2](../../runs/arcade-netplay-p2.txt) at frame 2,750 | 640 × 480 |

### Earlier PlayStation captures

The rest of the gallery documents the US console game in December 2026. [Recorded runs](../../data/runs-us.json), [two-player checks](../../tools/check_online.py) and the headless fighter provided the original frames. Images marked **21 December** used all eight PlayStation device models switched off. The 17 December captures used six models switched off with `psyq-recomp` at `6e0c9f5`. Those images also use the PlayStation display aspect at 640 × 480.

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
