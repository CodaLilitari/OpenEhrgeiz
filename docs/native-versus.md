# Native Versus

**Available from source on main.** The [v0.6.0 packages](../README.md#play-on-windows-or-linux) have the Koji viewer. The new match mode shares the viewer's disc reader and starts independently of the four full games. It needs your US PlayStation disc. It reads game data directly, with no guest CPU, translated functions, PSY-Q runtime, BIOS or arcade archive.

[![Choose the players, outfits, win count, video, sound and pad assignment](screenshots/native-versus-setup.png)](screenshots/native-versus-setup.png)

## Play a match

Build from the repository root with Python 3.10+, Clang or GCC and the SDL3 development files. Keep the output outside the checkout. No submodule is needed for this build. On Linux, make SDL3 available through pkg-config.

~~~sh
python3 -B tools/build_viewer.py --out ../ehr-build
../ehr-build/ehrgeiz-fighter --versus
~~~

On Windows, point `--sdl` at the unpacked SDL3 VC development directory.

~~~powershell
python -B tools/build_viewer.py --sdl D:\SDK\SDL3 --out ..\ehr-build
..\ehr-build\ehrgeiz-fighter.exe --versus
~~~

The window can reuse an installed US image. Otherwise choose or drop your US BIN, single-track CUE or data ISO. Keep the image in place. The [standalone profile](../src/versus/profile.c) remembers the selected path in `OpenEhrgeiz/native/disc.txt` under LocalAppData or the XDG data directory (normally `~/.local/share`). Use `--pick` to change it or `--disc PATH` for an explicit image. Your memory cards are untouched.

In launchers built from this revision, select **PlayStation** or **Enhanced** and choose **Native Versus**. Choose **Solo**, **Two players** or **Keyboard + pad** first. **Play** still opens the full game. [Launcher previews](screenshots/README.md#native-versus-on-main)

Use the arrows or D-pad to change the highlighted option. Pick **VS CPU**, local play or a CPU exhibition. Select either outfit for each fighter and first to one, two or three wins. Press Enter on **Start match**. Each round lasts up to 60 seconds. The results screen offers a rematch or a return to setup.

| Action | P1 | P1 with F4 | P2 | SDL3 gamepad |
| --- | --- | --- | --- | --- |
| Move | Arrows | WASD | IJKL | Left stick or D-pad |
| High attack | A or S | C or V | U or O | West or north |
| Low attack | Z or Space | E or Space | N | South |
| Low guard | E or 3 | R or 3 | P or 9 | Right shoulder or trigger |
| Leap | Q or 1 | Q or 1 | Y or 7 | Left shoulder or trigger |

Standing guard is automatic. Use **F1** for help, **F2** for original or Enhanced presentation, **F3** for effects, **F4** for layout and **F11** for fullscreen. **Esc** or **Start** pauses a fight. While paused press **R** to restart or **M** for setup. For one keyboard and one controller, assign **One pad** to player 2 or pass `--local --pad2`.

[![A two-hit sequence in The Ring](screenshots/native-versus.png)](screenshots/native-versus.png)

Enhanced can use matching [HD tiles](../src/versus/hd.c) from your one-time setup with SDL 3.4 or newer. The setup screen counts the tiles loaded. Use `--textures DIR` for a separate pack or `--no-textures` to ignore packs. Unmatched tiles use disc art. Use `--original` for original geometry and point sampling, or `--software` for CPU drawing.

## What the engine runs

- The [roster](../src/versus/play.c) uses US `ALLBIN.BIN` records 204/207 for Koji and 144/147 for Inoba. [The Ring](../src/engine/ring.c) comes from record 336. The [duel](../src/engine/duel.c) loads the shared actions from 293 and fighter actions from 308 and 298.
- [Action commands](../src/engine/actions.c), [pose and motion](native-fighter.md), [contact](../src/engine/contact.c), hit response, health and scoring run in C at 60 ticks per second. The [disc adapter](../src/viewer/disc.h) supplies US `EZ00.EXE` data, including contact tables at file offsets `0xd838c` and `0xdde54`. See the [media hashes](../data/disc-us.json).
- The presentation camera, sparring CPU, match interface and [synthesized effects](../src/versus/sound.c) are native implementations. The full move list, throws, special powers, original audio, other fighters and stages, progression, Quest and online play remain outside this mode. The [roadmap](roadmap.md) tracks the rest of the port.

## Verify the checkpoint

Run `ehrgeiz-fighter --versus --disc US.bin --check` for all 16 ordered outfit pairs, including mirrors. The Windows and Linux runs exercised 25,584 ticks and 372 hits, including pause, score and rematch checks. Rebuild with `--test-controls` to run [keyboard, virtual controller and sound tests](../tests/native_controls.c). They exercise disconnect and reconnect without a physical controller.

For an offline run, add `--headless` to the build command. The resulting `ehrgeiz-fighter-cli` needs no SDL. For example, put these held inputs into `input.txt` outside the checkout.

~~~text
0 2 1
10 0 0
60 16 0
66 0 0
~~~

~~~sh
ehrgeiz-fighter-cli --versus --disc US.bin --input input.txt --frames 100 --report bout.json --shot bout.ppm
~~~

Each line sets both held masks at an increasing zero-based tick. Add the decimal values for left (1), right (2), up (4), down (8), high (16), low (32), guard (64) and leap (128). Input implies local play with no countdown. Give the report and screenshot fresh filenames.

### Compare against the US player

Only this developer comparison needs psyq-recomp and an external [headless reference build](native-fighter.md) of TOP00 and EZ00. Provide the raw BIN and the directory containing both US executables. Keep observations and builds outside the checkout.

~~~sh
python3 -B tools/check_versus.py --disc US.bin --exes /path/to/game --psx-work /path/to/reference
~~~

The [observer](../tools/observe_versus.c) and [independent driver](../tools/compare_versus.c) receive the same inputs. Across [eight cases](../tools/check_versus.py) all 89 [values per fighter](../tools/versus_trial.h) matched for 7,394 ticks, including both knockouts at reference tick 3247. The comparison covers motion, facing, positions, health, separation, six target points and 51 rotation components. The two head angles and torso twist are now required to match as well.

For an opponent behind the fighter, the [solver](../src/engine/rig.c) uses the previous camera position to choose the turn direction. In US `EZ00.EXE`, see the rear turn at `0x80044eb4` and camera update at `0x8005bab0`. The [native tracking camera](../src/engine/focus.c) frames both players using two height samples and one motion estimate per player, then applies the original fixed-point pitch and movement thresholds. The visible widescreen camera can change independently of gameplay. The comparison ends before rematch and does not establish complete game or hardware equivalence.
