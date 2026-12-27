# Native fighter

This is the standalone Koji viewer. To play or inspect a match with any of the 17 US fighters on any of the 11 arenas, use [Native Versus](native-versus.md).

Watch Koji Masuda move, inspect his skeleton or step through a strike. Both of his PlayStation costumes load straight from your US game disc. The viewer has its own animation decoder, pose solver, camera and software renderer. You can use it before setting up any of the four games.

[![Koji in motion in the standalone renderer](screenshots/native-koji.png)](screenshots/native-koji.png)

## Try it

1. Extract the [Windows or Linux package](../README.md#play-on-windows-or-linux). Open **OpenEhrgeiz**, select **PlayStation** or **Enhanced**, then choose **Native fighter**. You can also open `app/engine/ehrgeiz-fighter.exe` on Windows or `app/engine/ehrgeiz-fighter` on Linux.
2. If you selected an image in **Files and options**, choose **Back** then **Native fighter** to use it. Otherwise, if you have installed the US game, the viewer uses its local `game/disc.bin`. If the viewer asks for a disc, drop your **SLUS-00809 BIN or CUE** onto the window or choose the file. A single-track CUE must refer to a BIN in the same folder with track 01 at 00:00:00. You can also open the BIN directly. A 2,048-byte data ISO with the original sector layout also works for animation. Keep your raw MODE2/2352 image for music, movies and full game setup.
3. The first loop shows an idle stance, a punch and a kick. Press **Space**, then drag the bottom timeline. **V** opens a neutral reference pose. Press **J** to see the joints and **C** to change outfits. Press **V** again to return to the same time and camera.

The viewer reads the image in place. It never builds a game, writes a card or starts a network session. Choosing an image here only opens it for this session. Use **Set up and play** in the launcher to install a game.

| Bind view | Alternate costume in motion |
| --- | --- |
| [![Koji's neutral pose and joints](screenshots/native-bind.png)](screenshots/native-bind.png) | [![Koji's second outfit with joint guides during a kick](screenshots/native-kick.png)](screenshots/native-kick.png) |

## Controls

| Action | Keyboard or mouse | SDL3 gamepad |
| --- | --- | --- |
| Open or close controls | F1 | Start |
| Pause or play | Space | South |
| Step one tick back or forward | Comma or period | Left or right bumper |
| Seek | Drag the timeline, Home for the start | |
| Change clip | Left or right arrow, Page Up or Page Down for ten | D-pad left or right |
| Switch Koji and shared banks | B | Back / View |
| Select idle, punch or kick | 0, 1 or 4 | |
| Toggle the three-move loop | T | D-pad up |
| Toggle bind view | V | D-pad down |
| Change costume | C | North |
| Show joints | J | West |
| Hide or show labels and timeline | H | East |
| Rotate or tilt | Drag the scene or use A/D and W/S | Left stick |
| Zoom | Wheel or up/down arrows | Triggers |
| Change speed, ⅛× to 2× | Minus or plus | Flick right stick down or up |
| Reset camera / automatic orbit | R / O | Press left / right stick |
| Fullscreen / close | F11 / Esc | |

## From disc to a complete fighter

All addresses here are for **US PlayStation EZ00.EXE**. File offsets and disc sectors are marked separately. The portable engine works on bounded byte ranges and typed structures. The [disc reader](../src/viewer/disc.c) checks the boot ID at LBA 23, reads a `0x9800`-byte **data** slice starting at file offset `0xd2000` inside EZ00.EXE at LBA 753, and reads ALLBIN at LBA 1212. The numeric tables in that slice include the directory, common proportions and codebooks. No instructions from the disc are executed.

1. **Costume.** The [catalog](../src/engine/catalog.c) locates records 204 and 207 for fighter 14. [The costume reader](../src/engine/combat.c) opens PACK members 0, 2 and 4 for body, texture and properties. It expands the DF0B streams, walks the mesh commands, assigns vertices to the bone indices and reconstructs the 128 × 256 texture page from palette and tile uploads. Each body has 347 vertices and 634 triangles.
2. **Bind dimensions.** In the body command `-4`, tag 1 contains 38 signed XYZ vectors at an eight-byte stride. The [rig reader](../src/engine/rig.c) combines these with the body's scale, the costume properties and common dimensions at `0x800e1d38`. It accounts for the 25 transform indices used by this rig. Bind view chooses straight limbs and a level stance to show those lengths. The T-pose is an inspection pose constructed by the viewer. No neutral animation is inferred from a screenshot.
3. **Clips.** [The motion reader](../src/engine/motion.c) gets the ID range and clip offsets from PACK members 1 and 2. It expands the low-bit-first codebooks from the tables near `0x800ea640` and uses selectors, override runs and per-tick queues to reconstruct signed keys and tangents. Some shared clips fetch their deltas through records 331 and 332. Integer interpolation includes constant, linear and cubic segments. US EZ00.EXE uses `0x80049d14` for the first tick and `0x8004a1c8` for subsequent ticks.
4. **Pose.** On this layout the first 18 channels place six targets, the pelvis, ankles, neck and wrists. The remaining 54 give rotations in units of 1/4096 turn. The [solver](../src/engine/rig.c) places targets in world space, solves the two-segment limbs, builds the spine and shoulders, handles head tracking and torso twist, and computes the pieces that cover bent joints. Relevant observations include the limb solve at `0x80045628`, rotation order at `0x80048f7c` and head tracking at `0x8004c438`.
5. **Playback.** [Transitions](../src/engine/blend.c) include recovery towards idle over the last seven ticks and a three-tick blend in world space on entry. The [viewer](../src/viewer/player.c) loops 30 ticks of clip 0, 40 of clip 1 and 50 of clip 4 at 60 ticks per second. It follows each move's horizontal travel to keep Koji in frame. Selecting a single clip shows its authored motion without the loop transitions.
6. **Drawing.** The [scene](../src/viewer/scene.c) builds a camera and floor around the moving body. The [rasterizer](../src/engine/raster.c) draws textured triangles with perspective correction and a depth buffer. The viewer supplies its own lighting, background and camera. SDL3 handles the window and controls. The command-line build also works without SDL3.

The **Play (recompiled)** button still runs the translated game. Its [optional fighter effects](fighter-detail.md) use the full player's current poses. The standalone viewer covers one fighter with two outfits. It does not simulate the opponent, collisions, damage, stages, sound or match rules. See the [port roadmap](roadmap.md).

## Build and capture

From the source root use Python 3.10 or later and Clang or GCC. The [viewer build](../tools/build_viewer.py) requires no submodule, game installation, generated C or translated objects. Python is only a build helper. Keep output outside the checkout.

~~~sh
# Linux, with SDL3 development files on the pkg-config path
python3 -B tools/build_viewer.py --out ../fighter
../fighter/ehrgeiz-fighter "/path/to/disc.bin" --sequence --orbit
~~~

~~~powershell
# Windows x64, with Clang and an extracted SDL3 VC development package
python -B tools/build_viewer.py --out ..\fighter --sdl C:\SDL3
..\fighter\ehrgeiz-fighter.exe "D:\My games\disc.bin" --bind --bones
~~~

The same arguments work with the packaged viewer. Omit the image path to use an installed disc. Use `--headless` at **build time** to produce `ehrgeiz-fighter-cli` with only the C and math libraries. On Windows add `.exe`. Set `DISC` to your image in the following examples.

~~~sh
python3 -B tools/build_viewer.py --out ../fighter --headless
VIEWER=../fighter/ehrgeiz-fighter-cli
"$VIEWER" "$DISC" --check
"$VIEWER" "$DISC" --clip 1 --tick 8 --yaw 24 --shot ../punch.ppm
"$VIEWER" "$DISC" --costume 2 --bank shared --clip 6 --bones --shot ../shared.ppm
"$VIEWER" "$DISC" --sequence --width 1280 --speed .5 --frames 240 --stream |
  ffmpeg -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 60 -i - -an -pix_fmt yuv420p ../combo.mp4
~~~

Clips and ticks count from zero. `--shot` creates a new PPM and refuses to overwrite an existing file. `--stream` writes packed RGB24 frames to standard output. Use a binary-safe pipeline. `--scale 2` renders twice the width and height before downsampling and is the default for exports. `--no-hud` hides the labels.

## Checking the result

**Build in isolation.** To repeat the independence test, start with an empty folder outside the repository. Copy these files from the source package, preserving their relative paths.

- The C and header files in `src/viewer/` and `src/versus/`. Both modes now share one player.
- In `src/engine/`, copy `numeric.h` and the `.c` and `.h` files for each name in [the build's ENGINE list](../tools/build_viewer.py).
- `tools/build_viewer.py` and, for the framing test, `tools/check_framing.py` and `probes/check_framing.c`. Include `tests/native_controls.c` to run `--test-controls`.
- `LICENSE`, `LICENSE-ADDENDUM.md` and `NOTICE`.

Run the [build commands](#build-and-capture) from that folder. Both the interactive SDL3 build and the headless build ran from this subset on Windows and Linux. The four builds reproduced the three [recorded framebuffers](releases/v0.6.0-checks.json) byte for byte. See the [v0.6.0 check results](releases/v0.6.0-checks.json) for the earlier Koji-only build. The separate channel and geometry comparisons below require the full repository and a local reference player.

**Coverage.** The standalone `--check` samples 3,797 clips across 33 motion banks, covering 914,580 keys, 287,031 ticks and 757 external delta streams. It then solves both Koji outfits at every tick of 245 character clips (record 308) and 918 compatible shared clips (record 293). That is 77,742 poses per outfit. The browser skips the 30 shared entries with other target layouts and preserves the original indices. It draws a strike, the bind pose and all 120 loop frames per outfit. Sampling a bank alone does not establish that another fighter's skeleton is correct.

**Camera coverage.** To draw every compatible pose, run the [framing check](../tools/check_framing.py) from the source root. It uses the [same scene code](../src/viewer/scene.c) as the interactive viewer. This test needs the US image and a C compiler. It builds in a temporary directory without SDL3, the submodule or any translated code.

~~~sh
python3 -B tools/check_framing.py "$DISC"
~~~

The [probe](../probes/check_framing.c) draws 87,175 frames per outfit at 480 × 270. It checks every one of the 77,742 clip ticks at the default camera. At the midpoint of each clip it also samples six camera angles and both tilt limits. The final 129 checks cover the neutral pose from nine views and the 120-frame demonstration. Each frame must contain visible fighter pixels and every projected vertex must be inside the image. This catches empty or clipped frames at normal zoom. It does not judge how natural a movement looks.

**Channel agreement.** [check_fighter.py](../tools/check_fighter.py) verifies the [US disc hash](../data/disc-us.json) and builds separate temporary reference and native programs for two comparisons. For the first, the [motion probe](../probes/observe_motion.c) pauses the local US EZ00.EXE match at frame 1569, keeps the shared bank in place and feeds each original compressed bank through the first actor's motion slot. It calls the game's clip loader, reset, first-tick and later-tick routines. The [independent reader](../probes/compare_motion.c) decodes the banks straight from disc and compares every defined signed channel in order. This includes the 30 entries with alternate target layouts. It tests those streams without fitting them to Koji.

The two paths agree on **20,498,471 channel values**. The original sampler's output has SHA-256 `5ce39cadb5d0864b06019bb860daecd9e324dee2a83639c3f939dcd0104fb029`. Each clip starts with a byte for its tick count and one for the active channel count, followed by signed 16-bit little-endian values in tick order. The temporary files stay local.

**Geometry agreement.** For the second comparison the [observer](../tools/observe_fighter.c) runs a local reference match, selects Koji's costume, applies scripted inputs and records placement, facing, look, twist, camera and pre-projection positions. The [comparator](../tools/compare_fighter.c) links the independent C readers and solver. It uses the match's actor and camera inputs and decodes its own clips and bone transforms from the disc. Only the final comparison reads the expected positions. The viewer requires none of these test programs.

For each costume the test checks frame 1559 (idle tick 29), frames 1560–1599 (punch) and 1600–1649 (kick), including move entry and recovery. All three float coordinates of all 347 vertices must match byte for byte on every frame. That is **63,154 vertex comparisons** over the two runs. The test also checks the following SHA-256 values for the matched positions in signed little-endian units of 1/4096. It measures geometry before projection. Pixel colors, actor movement decisions and camera control are separate questions.

| Outfit | Frames | SHA-256 |
| --- | ---: | --- |
| 1 | 91 | `bc6f4f860855f37f52f2069b3219d57e489bdb135c4cd4c2492f24072fb0f924` |
| 2 | 91 | `344f93d3bc0f56fe449176b5cc8af64dfeaa348b763936779e8e6950844a41fe` |

For a media-free test use `python -B -m unittest discover tests`. Set `EHR_FIGHTER_DISC` to add the local playback sweep. To repeat the separate reference comparison, use a recursive checkout and the headless PlayStation build from [the reference runs](native-port.md#three-checks-of-the-same-run). Keep the generated programs and temporary observations outside the repository.

~~~sh
python3 -B tools/check_fighter.py --psx-work "$WORK/psx" \
  --exes "$HOME_DIR/game" --disc "$HOME_DIR/game/disc.bin"
~~~
