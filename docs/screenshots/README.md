# OpenEhrgeiz screenshots

## Native combat

These 14 frames come from the [v0.8.0 Windows package](../releases/v0.8.0.sha256) running **Native Versus** on the US disc. Select any frame to see it at 1280 × 720. [Launch a match](../native-versus.md#play-a-match) · [Replay the exact inputs](#replay-a-capture) · [Launcher screens](#launcher) · [Classic vs Enhanced](#classic-vs-enhanced)

### One tick changes a throw

| Han hits first | Tifa gets the throw |
| --- | --- |
| [![Han interrupts Tifa’s grab with a punch](combat-counter.png)](combat-counter.png) | [![Tifa lifts Han overhead after catching his later attack](combat-throw.png)](combat-throw.png) |

Tifa taps Grab at US tick 1560 in both fights. Han presses High at **1564** on the left and **1565** on the right. In the first fight, watch Tifa’s life bar lose 10 HP. In the second, Han is already upside down and will lose 40 HP when he lands. The pictures show different moments in the two fights. [Why a single tick matters](../native-versus.md#interrupting-a-grab)

| Tifa chooses Low | Doza attacks out of a roll |
| --- | --- |
| [![Tifa connects with the second hit of her Low throw against Han](combat-combo.png)](combat-combo.png) | [![Doza kicks toward Godhand after rolling to the side](combat-roll.png)](combat-roll.png) |

Press Low during Tifa’s front catch and watch the [hit count](../native-versus.md#choosing-a-front-throw) climb to four. With Doza, hold Guard, tap Up twice and queue High as he rolls. The [timing of the press](../native-versus.md#attacking-from-a-dodge) determines when Doza attacks.

### Air and ground attacks

| Han turns in the air | Django hits his mirror |
| --- | --- |
| [![Han turns after crossing over Tifa and lands a kick from behind](combat-jump.png)](combat-jump.png) | [![The second Django knocks the first off his feet with Power](combat-rebound.png)](combat-rebound.png) |

Han jumps past Tifa, turns and kicks her from behind. In the mirror match the second Django uses Power. Follow the first Django toward the ropes. Both outfits play the same way. [Jump controls](../native-versus.md#more-inputs) · [Projectile paths](../native-versus.md#projectile-paths)

| Koji catches a jump | Koji follows up on the ground |
| --- | --- |
| [![Koji catches Inoba in the air and launches him again](combat-launch.png)](combat-launch.png) | [![Koji follows Inoba to the mat after knocking him down](combat-hold.png)](combat-hold.png) |

In the first fight, Koji’s attack catches Inoba on the way up. In the second, Koji grabs him again on the ground. Tap Power as Koji recovers from the throw, then try High for extra hits or Guard for a [different hold](../native-versus.md#attacks-on-the-floor).

### Charged powers and mines

| Yoko releases Low | Godhand sets off a mine |
| --- | --- |
| [![Yoko sends Lee flying with a low yo-yo cast](combat-yoyo.png)](combat-yoyo.png) | [![Doza and Godhand fly apart after a mine explodes between them](combat-mine.png)](combat-mine.png) |

As Yoko, hold Power and tap Low to knock Lee away. Godhand can plant three mines with direction plus Power. Press Guard and the oldest mine goes off. Both fighters lose 10 HP here. [Power controls for each fighter](../native-versus.md#fighter-powers)

### Rounds and rematches

| Hong Kong · knockout | Train · round two |
| --- | --- |
| [![Koji takes the first point against Inoba beside the Hong Kong railing](combat-ko.png)](combat-ko.png) | [![Koji lands a low kick on Inoba in round two on Train](combat-restart.png)](combat-restart.png) |

Two separate fights show the first point. In Hong Kong, watch the diamond light up on Koji’s side. On Train, both fighters have started round two and Koji still has the point. [Starting the next round](../arenas.md#starting-the-next-round)

| Round three · 1–1 | Cloud wins · 2–1 |
| --- | --- |
| [![Cloud and Sephiroth face off in round three with one point apiece](combat-decider.png)](combat-decider.png) | [![Cloud wins 2–1 with the rematch option on screen](combat-rematch.png)](combat-rematch.png) |

Cloud takes the first round, Sephiroth the second. Each has one diamond when the clock resets for round three. Cloud wins 2–1. Press Enter to [play the same matchup again](../native-versus.md#comparing-full-rematches).

### Replay a capture

Each command plays the inputs off screen, saves the last frame as a PPM image and exits. Open the JSON report in a text editor to check `hp` for each fighter. The first player is Tifa and the second is Han in the two examples.

1. Open [counter.txt](inputs/counter.txt) or [throw.txt](inputs/throw.txt). Use **Raw** to save it as plain text beside the launcher in the extracted package.
2. Open a terminal in that folder. Substitute your own disc path for `US.bin`. On Windows, use `.\app\engine\ehrgeiz-fighter.exe` in place of `./app/engine/ehrgeiz-fighter`.
3. Run the command with fresh output filenames. The program keeps existing files intact.

~~~sh
./app/engine/ehrgeiz-fighter --versus --disc "US.bin" --p1 186 --p2 126 --stage 1 --input counter.txt --frames 175 --width 1280 --window --hidden --mute --no-textures --report counter.json --shot counter.ppm
~~~

For the lift use `throw.txt`, `--frames 244`, `throw.json` and `throw.ppm`. For the landing run the same throw to `--frames 286` with new output names. The last input stays released.

| Input | Frames | Tifa HP | Han HP |
| --- | ---: | ---: | ---: |
| `counter.txt` · punch | 175 | 174 | 184 |
| `throw.txt` · lift | 244 | 184 | 184 |
| `throw.txt` · before impact | 285 | 184 | 184 |
| `throw.txt` · landing | 286 | 184 | 144 |

For other captures, change both player records, the stage, input file, frame count and output names.

| Both players’ inputs | P1 / P2 | Stage | `--frames` | Comparison case · US tick |
| --- | --- | ---: | ---: | --- |
| [counter.txt](inputs/counter.txt) | 186 / 126 | 1 | 175 | `cuthigh-11` · 1575 |
| [throw.txt](inputs/throw.txt) | 186 / 126 | 1 | 244 | `laterhigh-11` · 1644 |
| [combo.txt](inputs/combo.txt) | 186 / 126 | 1 | 267 | `clasplow-11` · 1667 |
| [roll.txt](inputs/roll.txt) | 162 / 132 | 1 | 148 | `rollhigh-7` · 1558 |
| [jump.txt](inputs/jump.txt) | 186 / 126 | 1 | 195 | `runjumpkick-1` · 1595 |
| [rebound.txt](inputs/rebound.txt) | 192 / 195 | 1 | 182 | `django-rebound` · 1595 |
| [launch.txt](inputs/launch.txt) | 204 / 144 | 1 | 159 | `intercept-14` · 1580 |
| [hold.txt](inputs/hold.txt) | 204 / 144 | 1 | 671 | `lowcast-14` · 2092 |
| [yoyo.txt](inputs/yoyo.txt) | 138 / 168 | 1 | 205 | `drivelow-8` · 1619 |
| [mine.txt](inputs/mine.txt) | 162 / 132 | 1 | 389 | `stackguard-2` · 1799 |
| [ko.txt](inputs/ko.txt) | 204 / 144 | 4 | 1635 | `pressure-hong-kong` · 3052 |
| [restart.txt](inputs/restart.txt) | 204 / 144 | 5 | 1821 | `pressure-train` · 3232 |
| [decider.txt](inputs/decider.txt) | 180 / 198 | 1 | 2474 | `decider-10` · 3888 |
| [rematch.txt](inputs/rematch.txt) | 180 / 198 | 1 | 3526 | `decider-10` · 4940 |

The input files contain only [held button masks](../native-versus.md#verify-the-checkpoint). The native replay begins at the first playable pose. US ticks include loading time, which varies with the fighters and arena. To inspect the same pose in [MCP](../native-versus.md#offline-test-controls), run `python3 -B tools/check_versus.py --case cuthigh-11 --mcp-at 1575` in the source folder and send the printed calls in order.

The gallery uses SDL3 OpenGL with Enhanced presentation. For the same tiles, replace `--no-textures` with `--textures "DIR"`, where `DIR` is the installed `packs/detail` folder from [Enhanced setup](../../README.md#enhanced) with the US disc and World archive. The renderer, driver and pack can change pixels. The PNGs preserve the game’s full RGB output. [Package checks](../releases/v0.8.0-checks.json) include separate Windows and Linux replays using the software renderer at 640 × 360.

## Native Versus

Open [Native Versus](../native-versus.md) under **PlayStation** or **Enhanced**. Select any of 17 US fighters, 44 outfits and [11 arenas](#the-eleven-arenas). Both launchers keep **Play (recompiled)** for the full game.

| Windows launcher | Linux launcher |
| --- | --- |
| [![Windows native launch buttons](windows-ready.png)](windows-ready.png) | [![Linux native launch buttons](linux-ready.png)](linux-ready.png) |
| Tifa and Django on Colosseum | Jo completes a four-hit sequence against Yoko |
| [![Tifa in outfit 3 and Django in outfit 2](native-versus-setup.png)](native-versus-setup.png) | [![Jo and Yoko in The Ring](native-versus.png)](native-versus.png) |

Both launchers use `--preview FILE --preview-state ready`. The bottom row comes from the v0.8.0 Windows SDL3 OpenGL player using the US disc. Set `DIR` to the locally prepared `packs/detail` directory. Outfits without matching replacements use the original disc tiles. Both PPMs were saved as PNGs at their original 1280 × 720 resolution.

~~~text
ehrgeiz-fighter --versus --disc US.bin --window --hidden --textures DIR --p1 240 --p2 195 --stage 6 --local --mute --frames 65 --shot setup.ppm
ehrgeiz-fighter --versus --disc US.bin --window --hidden --textures DIR --p1 174 --p2 168 --demo --quick --mute --frames 106 --shot fight.ppm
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

## The eleven arenas

Choose **Native Versus** in PlayStation or Enhanced. Move down to **Arena** and use the arrows or D-pad. Open any image at full size. The [arena guide](../arenas.md) explains how to get to the higher platforms.

| 1 · Dome | 2 · Roof |
| --- | --- |
| [![Jo lands his fourth hit on Yoko.](native-arena-dome.png)](native-arena-dome.png) | [![Koji runs across the roof above Inoba.](native-arena-roof.png)](native-arena-roof.png) |

| 3 · Airship | 4 · Hong Kong |
| --- | --- |
| [![Vincent fires at Sephiroth.](native-arena-airship.png)](native-arena-airship.png) | [![Han strikes at Lee beside the gate.](native-arena-hong-kong.png)](native-arena-hong-kong.png) |

| 5 · Train | 6 · Colosseum |
| --- | --- |
| [![Yuffie leaps across the rail car toward Sasuke.](native-arena-train.png)](native-arena-train.png) | [![Tifa reaches the lower walkway while Cloud holds the upper floor.](native-arena-colosseum.png)](native-arena-colosseum.png) |

| 7 · Dig Site | 8 · Shelter |
| --- | --- |
| [![Godhand grabs Prince Doza beside the water.](native-arena-dig-site.png)](native-arena-dig-site.png) | [![Jo takes wolf form to face Django.](native-arena-shelter.png)](native-arena-shelter.png) |

| 9 · Elevator | 10 · Underground |
| --- | --- |
| [![Zack and Cloud draw their swords as the shaft moves behind them.](native-arena-elevator.png)](native-arena-elevator.png) | [![Clair lunges at Koji over the illuminated floor.](native-arena-underground.png)](native-arena-underground.png) |

| 11 · Computer | Arena selection |
| --- | --- |
| [![Koji lands on a raised console above Inoba.](native-arena-computer.png)](native-arena-computer.png) | [![Arena highlighted on Elevator in the Linux player](native-arena-select.png)](native-arena-select.png) |

<details>
<summary>Reproduce the selector and the eleven gameplay captures</summary>

The selector is a 1280 × 720 window capture from the v0.8.0 Linux package under Xvfb. Start **Enhanced** with the US CUE selected, choose **Native Versus**, and leave both default fighters in place. From **Start match**, press **Down** four times and **Left** three times. The row shows **Elevator** and the heading reads **Arena 09 of 11**.

All eleven gameplay images were captured or reproduced with v0.8.0. Use the Windows SDL3 player with the US disc and the same Enhanced texture directory as above. Each row gives the stage number, two costume records, length in ticks and input. Dome uses the CPU exhibition above at the smaller width. For the other stages save the three-number groups in a text file, one group per line. Each group is a tick, the buttons held by P1 and those held by P2. See the [button values](../native-versus.md#verify-the-checkpoint).

For example, to reproduce Elevator, save its input as `lift.txt` and run this in a scratch folder. The player draws the final frame of a scripted replay. Each PNG preserves the original 960 × 540 pixels.

~~~text
ehrgeiz-fighter --versus --disc US.bin --window --hidden --mute --width 960 --textures DIR --stage 9 --p1 234 --p2 183 --input lift.txt --frames 160 --shot lift.ppm --report lift.json
~~~

| Arena | P1 | P2 | Ticks | Input |
| --- | ---: | ---: | ---: | --- |
| 1 · Dome | 174 | 168 | 106 | `--demo --quick` |
| 2 · Roof | 204 | 144 | 259 | `0 0 0`<br>`75 4 0`<br>`102 132 0`<br>`120 4 0`<br>`210 0 0`<br>`245 8 0` |
| 3 · Airship | 222 | 198 | 141 | `0 0 0`<br>`40 1 0`<br>`44 1 2`<br>`52 0 2`<br>`59 0 0`<br>`90 256 0`<br>`95 0 0`<br>`104 0 1`<br>`108 0 0` |
| 4 · Hong Kong | 126 | 138 | 119 | `0 0 0`<br>`45 2 1`<br>`53 2 0`<br>`55 0 0`<br>`96 16 0`<br>`103 0 0` |
| 5 · Train | 216 | 156 | 101 | `0 0 0`<br>`32 1 0`<br>`33 1 2`<br>`40 0 2`<br>`41 0 0`<br>`81 130 0`<br>`86 2 0`<br>`90 2 256`<br>`95 2 0`<br>`98 0 0` |
| 6 · Colosseum | 186 | 180 | 186 | `0 0 0`<br>`68 9 6`<br>`153 0 0`<br>`178 6 9` |
| 7 · Dig Site | 132 | 162 | 150 | `0 0 0`<br>`45 2 1`<br>`53 2 0`<br>`55 0 0`<br>`96 112 0`<br>`101 0 0` |
| 8 · Shelter | 174 | 192 | 110 | `0 0 0`<br>`33 0 2`<br>`41 0 0`<br>`46 256 0`<br>`51 0 0` |
| 9 · Elevator | 234 | 183 | 160 | `0 0 0`<br>`30 1 2`<br>`41 0 0`<br>`78 256 256`<br>`83 0 0` |
| 10 · Underground | 210 | 207 | 154 | `0 0 0`<br>`40 1 0`<br>`44 1 2`<br>`52 0 2`<br>`59 0 0`<br>`90 256 0`<br>`95 0 0`<br>`104 0 1`<br>`108 0 0` |
| 11 · Computer | 204 | 144 | 181 | `0 0 0`<br>`83 5 10`<br>`95 5 138`<br>`98 5 10`<br>`101 133 10`<br>`113 5 10`<br>`131 5 0`<br>`135 0 0` |

</details>

## Launcher

[Download v0.8.0](../../README.md#play-on-windows-or-linux) · [Windows setup](../windows-launcher.md) · [Linux setup](../linux-launcher.md) · [Release notes](../releases/v0.8.0.md)

Extract the whole package. Open `OpenEhrgeiz.exe` on Windows or `OpenEhrgeiz` on Linux. Pick an edition, select your own files and choose **Set up and play**. Next time, choose **Play (recompiled)** on PlayStation or Enhanced and **Play** on either arcade edition. To preview Koji straight from the disc, choose **Native fighter** under PlayStation or Enhanced. See [how the viewer works](../native-fighter.md).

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

The [Windows](../../launcher/Launcher.cs) and [Linux](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/tools/linux/launcher.c) launchers in the [v0.8.0 packages](../releases/v0.8.0.sha256) reproduced all 18 of these 848 × 594 previews byte for byte with the offscreen preview command. The preview command supplies example settings, installation status and connection details.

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

**Try the [interactive comparison](compare.html).** Open `docs/screenshots/compare.html` in a browser from the source folder. It reads the PNGs beside it and works offline. If you download just the HTML file with GitHub’s **Download raw file** button, choose **Load screenshots from GitHub** to fetch the same [version of the captures](https://github.com/CodaLilitari/OpenEhrgeiz/tree/v0.8.0/docs/screenshots).

Drag the divider, or focus it and use the arrow keys. The side buttons show an entire frame and **Split** resets the divider. At **1:1**, pan the image and use the slider below. For Koji and Zack, **Isolate lighting and smoothing** switches the left side to Enhanced with only **Fighter detail** and **Smooth fighters** off. This uses the [fighter comparisons](#fighter-comparisons) below.

All six frames in the [README comparisons](../../README.md#classic-vs-enhanced) match offline captures from the [v0.6.0 Windows player](../releases/v0.6.0.sha256). The [v0.7.0](../releases/v0.7.0.sha256) and [v0.8.0](../releases/v0.8.0.sha256) Windows players reproduced them byte for byte. The [release checks](../releases/v0.8.0-checks.json) include the original framebuffer and PNG hashes under `presentation.gallery`. Both sides use the same US disc, Direct3D 12, 2× internal resolution and 4:3 display. The player captured the full 736 × 960 framebuffer. FFmpeg converted each capture to 1280 × 960 with the same bilinear scaling.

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

The [v0.6.0](../releases/v0.6.0.sha256), [v0.7.0](../releases/v0.7.0.sha256) and [v0.8.0](../releases/v0.8.0.sha256) Windows players reproduced all six v0.5.0 framebuffers byte for byte. Each pair shares the camera, input, frame and stage. All runs used Direct3D 12 offline at 2×. FFmpeg scaled the original 736 × 960 framebuffers to 1280 × 960 with bilinear filtering for 4:3 display. Compare the hashes in the [v0.7.0 checks](../releases/v0.7.0-checks.json), [v0.6.0 checks](../releases/v0.6.0-checks.json) and [v0.5.0 baseline](../releases/v0.5.0-checks.json).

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
