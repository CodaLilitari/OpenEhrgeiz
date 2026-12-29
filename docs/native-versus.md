# Native Versus

**[Download for Windows or Linux](../README.md#play-on-windows-or-linux)** and select **PlayStation** or **Enhanced**. Choose **Solo**, **Two players** or **Keyboard + pad**, then **Native Versus**. Use your own US PlayStation disc. You can play before the one-time build or reuse the installed image. For the complete game, choose **Play (recompiled)**. [Launcher previews](screenshots/README.md#native-versus) · [Combat gallery](screenshots/README.md#native-combat)

[![Choose the players, outfits, arena, win count, video, sound and pad assignment](screenshots/native-versus-setup.png)](screenshots/native-versus-setup.png)

## Play a match

The window can reuse an installed US image. Otherwise choose or drop your US BIN, single-track CUE or data ISO. Keep the image in place. The [standalone profile](../src/versus/profile.c) remembers the selected path in `OpenEhrgeiz/native/disc.txt` under LocalAppData or the XDG data directory (normally `~/.local/share`). Use `--pick` to change it or `--disc PATH` for an explicit image. Your memory cards are untouched.

Use up and down to highlight a row. Pick **VS CPU**, local play or a CPU exhibition. On each player row, use **left/right** to change fighter and **Enter** or the **south face button** to cycle costumes. Both players can choose the same fighter.

Move to **Arena** just below Player 2 and press **left/right** to preview [all eleven stages](arenas.md). Choose first to one, two or three wins and confirm **Start match**. The round clock starts at 60. A rematch keeps the same stage. To switch stages, return to setup.

| Action | P1 | P1 with F4 | P2 | SDL3 gamepad |
| --- | --- | --- | --- | --- |
| Move | Arrows | WASD | IJKL | Left stick or D-pad |
| High attack | A or S | C or V | U or O | West or north |
| Low attack | Z or Space | E or Space | N | South |
| Low guard | E or 3 | R or 3 | P or 9 | Right shoulder or trigger |
| Leap | Q or 1 | Q or 1 | Y or 7 | Left shoulder or trigger |
| Standing grab | F | F | H or keypad 4 | East face button |
| Power | X | X | M or keypad 6 | Click the right stick |

Step close, face the other fighter and tap grab. The shortcut presses **guard + high + low** together. The 16 human fighters use their own throws. Django strikes on that input and cannot be caught in a human clinch. A missed grab leaves you open during recovery.

Once you have the other fighter in a standing hold, keep a direction pressed to shove them. Try High or Low early in the catch to strike instead. A side throw can send the other fighter into the ropes before you let go. When you’re thrown, try a fresh Guard press during the fall to break your landing. If you end up on the floor, try a direction, Leap, Guard, High, Low, High + Low or Power. The options depend on the fighter and which way they fell.

Standing guard is automatic. Use **F1** for help, **F2** for original or Enhanced presentation, **F3** for effects, **F4** for layout and **F11** for fullscreen. **Esc** or **Start** pauses a fight. While paused press **R** to restart or **M** for setup. For one keyboard and one controller, assign **One pad** to player 2 or pass `--local --pad2`.

[![A native fight in The Ring](screenshots/native-versus.png)](screenshots/native-versus.png)

Enhanced can use matching [HD tiles](../src/versus/hd.c) from your one-time setup with SDL 3.4 or newer. The setup screen counts the loaded tiles. The window reads the launcher's HD and Fighter detail settings. Use `--fighter-detail` to prefer the installed detail pack, `--textures DIR` for a separate pack or `--no-textures` to ignore packs. Unmatched tiles use disc art. Use `--original` for original geometry and point sampling, or `--software` for CPU drawing.

### What changed in v0.8.0

| Try it in a fight | What to watch |
| --- | --- |
| [Interrupt Tifa’s grab](#interrupting-a-grab) with Han’s High | One tick can separate a clean punch from a 40 HP throw. [Replay both outcomes](screenshots/README.md#one-tick-changes-a-throw). |
| [Approach from the side or behind](#grabs-from-the-side-and-behind) | A different catch can start a linked hold. At the ropes, a wall hit can change the release. |
| [Roll and press High](#attacking-from-a-dodge), jump past a fighter or reverse a run | Direction history, the timing of the second tap and the buttons held on landing affect the next move. |
| [Hit an opponent on the floor](#attacks-on-the-floor) | Koji can hold a leg and change grips. Defenders can try a breakfall or choose a wake-up attack. |
| [Charge Power](#fighter-powers) | High, Low, Guard and direction inputs can change the release. Watch [Yoko’s yo-yo and Godhand’s mines](screenshots/README.md#charged-powers-and-mines). |
| [Play a deciding round](#deciding-round-three) | The timer, verdict, points, return to stance and [rematch](#comparing-full-rematches) have checks beyond the first knockout. |

| Tifa chooses Low | Doza attacks out of a roll |
| --- | --- |
| [![Tifa connects with the second hit of her Low throw against Han](screenshots/combat-combo.png)](screenshots/combat-combo.png) | [![Doza kicks toward Godhand after rolling to the side](screenshots/combat-roll.png)](screenshots/combat-roll.png) |

[Fourteen playable examples](screenshots/README.md#native-combat) · [How the US comparisons work](#combat-comparisons) · [What still differs](#what-the-engine-runs)

### Round timing

The US game runs the fight at 60 ticks per second and counts 64 ticks per number on the clock. You can still land a hit while **00** is showing. The verdict uses the fighters’ remaining life at the next check. A knockout on the last tick counts as a knockout.

At the start of the next round, hold a direction to move immediately. For a punch or kick, press the button as play resumes. Keeping an attack held through the countdown won't create a fresh press. You can still move briefly after the verdict. A throw can finish and change the health bars after the point has been decided.

A tied round gives **both** players a point. If the score is 1–0 in a first-to-two match, a tie brings it to 2–1 for the leader. Two tied rounds finish 2–2 and show **Draw**. During the next round’s countdown both fighters settle back into stance. In the [US recordings](arenas.md#starting-the-next-round), Airship, Hong Kong, Train and Elevator show the first pose for one extra tick.

### More inputs

These combinations use the same keyboard, controller and [offline replay](#offline-test-controls) inputs.

| Try this | What changes |
| --- | --- |
| High + Low together | A heavy attack. Some fighters leave the ground. |
| High + Power or Low + Power | Two more attack slots. The fighter can reuse a move across multiple slots. |
| Hold High or Low, or press one with Low guard | The fighter's action data can select a held follow-up or a low attack. |
| Start running, then press High, Low, Grab or Power | Running attacks and catches use their own timing. Try changing the direction of a grab. |
| Tap High three times, or High, Low, High | An early press can reserve a follow-up through block recoil. Whether it links depends on the fighter, the hit and the timing. |
| Tap Guard as the other player reaches for you | [Duck a standing grab](#ducking-a-grab). If you’re already crouched, try releasing Guard during a low grab. |
| Tap Grab, then try holding it through the catch | [Choose a front throw](#choosing-a-front-throw) with High or Low. Hold forward to shove. Lee goes straight into his throw. Django strikes on the grab input. |
| Come up beside or behind a fighter and tap Grab | The [angle of the catch](#grabs-from-the-side-and-behind) can change the throw. Press High or Low early to interrupt a shared hold. |
| Hold Low guard and a direction | Walk facing your opponent. Doza opens with a dash. Django can dodge to the side. |
| Hold Low guard and tap Up, then tap Up again | Most fighters sidestep and roll. Try a short first tap, two ticks of neutral and a second press. Django has a separate dodge. |
| Tap High or Low during a sidestep or roll | Queue an [attack out of the dodge](#attacking-from-a-dodge). Try releasing Guard while holding the direction to run instead. |
| After a throw with Koji, press Power near the downed opponent | Start a [hold on the floor](#attacks-on-the-floor). Tap High for more hits or Guard to change the throw. |
| Run forward and reverse quickly | The length of the run and the pause before reversing can both change the turn. Try Koji, then Doza. |
| Tap Low guard briefly | The rise starts partway through, based on how far you ducked. |
| Press High, Low, Leap or Low guard after a knockdown | Choose a recovery from the floor. Try a fresh press after landing. |
| Hold a direction on the floor | Roll that way. Holding through the roll can extend it. Django stands up instead. |
| Low guard + Power | Jump without a dedicated Leap button. |
| Tap a direction, release it briefly, then hold it again | Jump in that direction. Try a gap of 1–12 ticks and hold the second press for at least six ticks. Release when the jump starts for a shorter arc. |
| Leap + High or Leap + Low | Start a jumping punch or kick. You can also tap the attack during takeoff. For Django, try waiting eight ticks after pressing Leap. |
| Press High, Low or Power once airborne | An airborne strike, a landing attack or a cast depending on the fighter and time left in the jump. |

For Koji's four-part string, press High, High, Low, High. In [the recorded example](../tools/check_versus.py) each tap lasts three ticks and the presses start 12, 21 and 16 ticks apart. A block can change which follow-up comes out. If you're defending, try a return punch just as you recover from a block. Press too early and the input expires. Press a tick later and you can be hit while the punch starts.

Low guard can speed up a duck under a high attack. A hit during startup can deal counter damage. These interactions also work between local players.

## Fighter powers

Tap **Power** while standing. Try holding it and releasing at different times. While charging, tap **High** or **Low** for an alternate release, **Guard** to cancel or **Up** to step. Each fighter has their own options. For example, Yoko can throw the yo-yo high to pull an opponent in or drop it low to knock them away. Pressing Guard and Power together from rest still jumps. A full charge can start automatically. Try it both up close and across the ring. Each fighter starts the round with 208 units in the thin gauge under the life bar. The gauge turns red when it falls below the cost of starting another power. The cost and follow-ups depend on the fighter.

| Cloud draws his sword | Jo changes into a wolf |
| --- | --- |
| [![Cloud holding his sword in front of Sephiroth](screenshots/native-cloud.png)](screenshots/native-cloud.png) | [![Clair guarding against Jo in wolf form](screenshots/native-jo.png)](screenshots/native-jo.png) |

[Replay these two frames](screenshots/README.md#native-power-captures) with your disc and the SDL3 build.

| Try this | What to look for |
| --- | --- |
| Cloud, Sephiroth or Zack | Draw the sword, step toward the opponent, then try High or Low. The gauge drains while the weapon is out. |
| Jo | Transform, then move and press High to pounce. Press Power again to change back or let the gauge run out. Try a running jump as the wolf. High or Low queues a landing attack. Power with enough time in the air turns Jo human before landing. |
| Yoko | Cast the yo-yo from a few steps away. A catch can pull the other fighter toward her. |
| Lee | Watch the staff turn in his hand as he strikes. |
| Koji or Inoba | Face a human opponent and try the power throw. |
| Godhand | Hold a direction and tap Power to plant up to three mines. Tap Guard to set off the one closest to exploding. Stand clear of the chain reaction. With three mines down, another directional Power charges a shot. |
| Tifa, Han, Doza, Godhand, Sasuke, Yuffie, Vincent or Django | Try Power at the opening distance. Watch the projectile travel, the impact and the landing. Some fighters use a different attack up close. |
| Clair | Close in and watch the impact carry the opponent into the ropes. |

The sparring CPU can use Power and try standing grabs. Its decisions, projectile art and hit flashes are approximations. The [reference checks](#compare-against-the-us-player) compare the resulting fighter state, including health, weapon status and remaining meter. They do not compare each effect sprite or establish that every possible counter and combo works.

## Fighter and costume records

Run `ehrgeiz-fighter --versus --roster` to print the list without opening a disc. For example, `--versus --p1 240 --p2 195 --local` selects Tifa's third outfit and Django's second. All 44 choices are available directly in this mode. Selecting a fighter here does not change unlocks on the recompiled game's memory cards.

| Fighter | Costume 1 | Costume 2 | Costume 3 |
| --- | ---: | ---: | ---: |
| Koji Masuda | 204 | 207 | |
| Inoba | 144 | 147 | 261 |
| Han Daehan | 126 | 129 | 252 |
| Godhand | 132 | 135 | 258 |
| Lee Shuwen | 138 | 141 | 243 |
| Sasuke | 156 | 159 | 249 |
| Prince Doza | 162 | 165 | 255 |
| Yoko Kishibojin | 168 | 171 | 231 |
| Jo | 174 | 177 | 264 |
| Clair Andrews | 210 | 213 | |
| Cloud Strife | 180 | 183 | 246 |
| Tifa Lockhart | 186 | 189 | 240 |
| Sephiroth | 198 | 201 | |
| Yuffie Kisaragi | 216 | 219 | |
| Vincent Valentine | 222 | 225 | |
| Zack Fair | 234 | 237 | |
| Django | 192 | 195 | |

## What the engine runs

- The [roster](../src/engine/combat.c) maps US `ALLBIN.BIN` costume records to character IDs. The [arena reader](../src/engine/ring.c) loads the stage mesh, backdrop and moving parts. The [collision reader](../src/engine/stage.c) selects the corresponding surfaces. See the [record map and addresses](arenas.md#us-stage-data). The [duel](../src/engine/duel.c) loads shared actions from 293 and each fighter's bank from 294 plus their ID. Zack uses Cloud's bank and weight.
- [Action commands](../src/engine/actions.c), [pose and motion](native-fighter.md), [contact](../src/engine/contact.c), hit response, health and scoring run in C at 60 ticks per second. The [solver](../src/engine/rig.c) positions human limbs from targets and computes four legs, jaw and tail directly from Django's rotations.
- A successful standing grab starts paired clips from the attacker's bank. Both fighters keep their own skeletons. The [arm solver](../src/engine/rig.c) keeps hands in contact through the clinch. The [duel](../src/engine/duel.c) applies timed damage and handles the release, knockdown, [recovery choices](#more-inputs) and automatic return to standing.
- The presentation camera, sparring CPU, match interface and [synthesized effects](../src/versus/sound.c) run independently. Use **Play (recompiled)** for the complete move list, original audio, progression, Quest and online play. The [roadmap](roadmap.md) tracks the rest of the port.

## Build from source

The standalone player reads game data directly. It needs no guest CPU, translated functions, PSY-Q runtime, BIOS or arcade archive. Use Python 3.10+, Clang or GCC and the SDL3 development files. Keep the output outside the checkout. No submodule is needed for this build. On Linux, make SDL3 available through pkg-config.

~~~sh
python3 -B tools/build_viewer.py --out ../ehr-build
../ehr-build/ehrgeiz-fighter --versus --stage "Hong Kong"
~~~

On Windows, point `--sdl` at the unpacked SDL3 VC development directory.

~~~powershell
python -B tools/build_viewer.py --sdl D:\SDK\SDL3 --out ..\ehr-build
..\ehr-build\ehrgeiz-fighter.exe --versus --stage 4
~~~

Use `--versus --stages` to list the choices without loading any media. Both examples open on Hong Kong. Omit `--stage` to start on Dome (The Ring).

## Verify the checkpoint

Run `ehrgeiz-fighter --versus --disc US.bin --stage 1 --check` for all 1,936 ordered outfit pairs, including mirrors. Repeat for numbers 2 through 11 to cover 21,296 matches. The [test](../src/versus/main.c) cycles through the real selector and runs seeded CPU matches with pause, score and rematch. For each outfit it also checks both previews through tick 360, runs to opposite sides of the arena and charges a jump on each side. It checks the projected fighter vertices against the screen edges and HUD during those exercises and every 96 ticks in the CPU matches. Rebuild with `--test-controls` to run [keyboard, virtual controller and sound tests](../tests/native_controls.c). They exercise disconnect and reconnect without a physical controller.

For the full selector test, set `EHR_FIGHTER_DISC` to the absolute path of your US disc image before running `--test-controls`. The test cycles through all eleven arenas and all 44 outfits on each side, starts a match, checks a keyboard high attack and a controller low attack on the same tick, then restarts for a guarded sidestep and roll on both devices. It queues a High and a Low during the rolls, releases all buttons and checks that each attack comes out once before pausing and returning to setup. It also puts the CPU above and below its opponent and checks that it can close the gap and hit.

For throws, the test checks the impact tick for Tifa on the keyboard and Yoko on a virtual gamepad. It shifts Tifa’s [Guard](#ducking-a-grab) on the keyboard and Han’s [High and Low](#interrupting-a-grab) on the pad by a tick at a time. With the same variable set, `python -B -m unittest discover tests` also runs the [native MCP checks](../tests/test_native_fighter.py) against your disc.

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

Each line sets both held masks at an increasing zero-based tick. Add the decimal values for left (1), right (2), up (4), down (8), high (16), low (32), guard (64), leap (128) and power (256). Input implies local play with no countdown. Give the report and screenshot fresh filenames.

To capture the same scripted moment with the window renderer, use the SDL3 executable and add `--window --hidden`. The match consumes only the scripted inputs, then renders the final frame. Check `renderer` in the report for `opengl` or `software`. For a repeatable comparison with the CPU renderer, add `--software --no-textures`. With both `EHR_FIGHTER_DISC` and `SDL3_DIR` set, the [test suite](../tests/test_native_fighter.py) checks that the hidden software capture matches the offline state and pixels.

## Offline test controls

The [native MCP adapter](../tools/native_mcp.py) is a separate, optional stdio server. It starts a private local match at tick zero with both pads released. It never opens a game window, reads a physical pad or connects to a running game. It uses the CPU renderer with disc textures. It does not load or save memory cards. The [existing server](windows-launcher.md#local-mcp-control) still drives the full recompiled games.

For a source build, check out the psyq-recomp submodule for its Python MCP helpers. The native executable itself does not need the submodule. Print the local client entry with the appropriate paths, adding `.exe` on Windows.

~~~sh
python3 -I -B -X utf8 tools/native_mcp.py --player ../ehr-build/ehrgeiz-fighter-cli --disc /path/to/US.bin --print-config
~~~

For the v0.8.0 packages, use `app/tools/native_mcp.py --print-config` with the package's Python and omit both overrides. The server uses the bundled fighter and installed US image. Only the person launching it chooses these paths. Copy the printed `openehrgeiz-native` entry to a trusted client if desired. The launcher does not register it. A client receives any screenshots or pose information it requests.

The [v0.8.0 package checks](releases/v0.8.0-checks.json) stop at each of the [14 gallery frames](screenshots/README.md#native-combat) and the end of 69 arena cases. At those 83 stops, both packages matched the US recordings for outfit, action, action tick, HP, meter, weapon and transformation state, plus 4,251 joint transforms. Windows and Linux also returned identical `state`, `combat`, `pose` and `screenshot` results. These are individual checkpoints. The [full comparisons](#combat-comparisons) check every tick.

| Tool | Example arguments | What to check |
| --- | --- | --- |
| `roster` | `{}` | Lists outfit records without starting a game. |
| `stages` | `{}` | Lists arena numbers and names without starting a game. |
| `start` | `{"p1":240,"p2":195,"stage":6}` | Starts Tifa vs Django in Colosseum. Defaults to Koji vs Inoba on Dome. Set `wins` from 1 to 3 (default 2). |
| `step` | `{"sequence":[{"frames":100},{"frames":10,"p1":["right"],"p2":["left"]},{"frames":60},{"frames":3,"p1":["triangle"]}]}` | Advances to tick 173. Omitted buttons release. Single holds such as `{"frames":1}` work too. |
| `state` | `{}` | Returns the arena, screen, clock and both players' inputs, actions, floor heights, HP, hits, angles, power, equipment and the first occupied projectile slot. One revolution is 4,096 units. |
| `combat` | `{}` | Reads both players’ direction histories, reversal timers, queues, charge counters, timing, throw options, hit protection, hit pause, tracking camera, head and torso angles and all occupied projectile slots. |
| `pose` | `{}` | Reads pelvis, torso and head on that tick. Pass `{"bones":[47,51]}` to inspect the skull and Django's jaw. Only bound joints are returned. Axes are row-major with 4,096 representing 1. Positions are in world space before the separate `post` displacement. |
| `screenshot` | `{}` | Returns a PNG and the SHA-256 of its source PPM without advancing. |
| `rematch` | `{}` | On the result screen, press Accept to reset the scores and return to Ready with the same fighters, arena and win target. The session tick stays the same. |
| `stop` | `{}` | Closes the test process and removes the temporary session directory. |

Move with `left`, `right`, `up` and `down`. Use `triangle` or `square` for high attack, `cross` for low, `r2` for guard, `l2` for jump and `circle` for Power. A step can include up to 128 holds with at most 7,200 ticks total. Stepping stops at the result screen. Stop before changing the pair or arena.

To [repeat a knockout on any stage](arenas.md#repeating-a-knockout-after-a-rematch) in v0.8.0, call `rematch`, then `step` with `{"frames":128}` to line up the last Ready pose with a fresh session's tick zero. Send the same input sequence. To skip directly to the first playable tick, use `{"frames":150,"until":"live"}` instead. The first input will already have been sampled on that tick. [Reproduce a vault, a drop and an Airship throw](arenas.md#reproduce-a-checkpoint).

Each player in `combat` has a `directions` list of the last 22 direction samples, newest first. Add Left (1), Right (2), Up (4) and Down (8) for diagonals. Zero means neutral. `run_window` counts how many polls remain to try a run reversal. The move still depends on the fighter, direction and action. Try `--case tapdodge-14 --mcp-at 1507` and `--case latereverse-14 --mcp-at 1508`. The first has three neutral samples and one poll left. In the second the fourth neutral sample has closed the window.

In `combat`, read `run_key` for a reserved running input, `run_wait` for ticks until it can start, and `wall_move` for the alternative action. Zero means there is no pending choice. The wall option can disappear while the fighter is turning. Follow Koji in `finish-14` from US tick 1991 to 1994. The wait falls from 3 to 0 and the action switches to `0x520e`. In `finish-17`, Vincent loses the same option at 1912. The `wall_pressure` count saturates at 5. `hit_joint` is the last selected reaction joint and can persist through the next pose. Use `hit_interval` and `rear_damage` to inspect [hits from behind](#a-knockout-for-every-fighter).

Add `until` to a `step` request to pause at the first matching tick. For example, run `python3 -B tools/check_versus.py --case grab-4 --mcp-at 1740`, send the printed `start`, then add `"until":"damage"` alongside `sequence` in the printed `step` arguments. Inoba's throw stops the replay at native tick 260 (US tick 1681), with Koji at 149 HP. You can now call `pose`, `combat` or `screenshot` on the impact frame.

| `until` | Pause when |
| --- | --- |
| `damage` | Either player's HP drops, including on landing. |
| `block` | An attack is deflected. |
| `action` | Either player's action ID changes, including changes of stance. |
| `verdict` | The round winner or draw is declared. |
| `live` | The next countdown ends and play begins. |
| `throw` | A shared hold reaches its one-tick [throw choice](#choosing-a-front-throw). Direct throws and automatic slams skip this choice. |

For Tifa, run `python3 -B tools/check_versus.py --case grab-11 --mcp-at 1700`. Add `"until":"throw"` alongside `sequence`. At frame 201 call `combat`. Its `throw_options` gives the controller number in `lead` and the next action ID for neutral, High, Low and each direction. Tifa’s Low is 26066 (0x65d2). Send `step` with `{"frames":1,"p1":["cross"]}` to select it. Outside the choice, `throw_options` is `null`. Different inputs can select the same action.

The reply's `stop_reason` is the matching event, `limit` if the supplied frames ran out or `result` if the match ended first. The rest of the inputs are discarded. Use `frame` to resume from the actual stop. The event applies to the whole request, including the last tick of each hold.

`state`, `step` and a CLI `--report` include the raw `clock` (3,840 at the start), displayed `seconds`, `lead_ticks`, `finish_ticks` and `timed_out`. Read `winner` for the round and `match_winner` for the result screen. Both fields use 0 for pending, 1 or 2 for the player and 3 for a draw. The point appears in `players[].wins` one tick after the verdict.

To reproduce a tied match, call `start` with `{"wins":1}`, then `step` with `{"frames":3841}` and both pads released. The clock is zero. Advance one tick for the draw, one more for the 1–1 score and 193 more for the result. The [round tests](../tests/test_native_fighter.py) also cover a knockout and two different two-round results.

Run `python3 -B tools/check_versus.py --case power-9 --mcp-at 1620` for Jo's transformation. P2 should have `meter` 159, `form` 1 and `transformed` true. With `--case power-10 --mcp-at 1620`, P1 should have `meter` 200 and `equipped` true. The `power_cost` field gives the starting cost. An active `projectile` reports age, world position and whether a yo-yo is returning or has caught its target. Otherwise it is `null`.

Use the adapter and player from the same release. Like `pose`, `combat` reads the paused tick. No extra setup, port or write access is needed.

- Compare `--case earlyreply-2 --mcp-at 1588` and `--case reply-2 --mcp-at 1588`. Watch P1’s `action`, `tick` and `hp`. The two [disc replays](#cross-check-with-a-playstation-emulator) differ by one tick of input.
- In `--case string-15 --mcp-at 1694`, call `combat` after the replay. Clair’s `combo_hits` is 2, `air_hits` is 0 and Jo has 139 HP. These are the attacking player’s melee damage counters. They can reset while the same button sequence continues. In `ultimate-15`, Clair hits again on the last tick of stun. Jo loses 12 HP at 1698 and the count returns to 1.
- Run `python3 -B tools/check_versus.py --case max-1 --mcp-at 1661` and send the printed calls. Call `combat` with `{}`. P2 Han has three reserved projectile slots with `launched` false. Send `step` with `{"frames":1,"p2":["circle"]}` and call `combat` again. All three launched missiles have position `[695,1114,-41]`. Count slots, even when positions coincide. The list omits expired effects. `velocity` and `step` are raw motion fields. Guidance, collisions and tethers can change the next position.
- Try `--case drivestep-8 --mcp-at 1628`. The P2 yo-yo tip is at `[675,204,-3931]`. Step once. The tip reaches the wall at `[654,229,-4028]` and `returning` becomes true. The next tick puts it at `[715,458,-4028]`.
- Run `--case slipm1-3 --mcp-at 1513` and call `combat`. Lee has two ticks left to change his running Heavy (`opening_time` is 2 and `opening_run` is true). `opening_key` is 48, the High and Low button mask. Step one tick holding just those two buttons. Lee switches to standing Heavy and `damage` drops from 30 to 20. This is the move's damage before guarding, counters or combo scaling.
- In `--case forwardpower-2 --mcp-at 1650`, inspect Godhand’s mine with `combat`. Step one frame with P2 holding `r2`. The mine stops counting as launched. On the next step both fighters fall from 184 to 174 HP.
- In `--case shortair-8 --mcp-at 1588`, P2 Yoko has three reserved charges. Step once and call `combat` to see them separate. Two are still bouncing at tick 1907 and disappear at 1908. `launched` means the projectile is active on this tick. Godhand’s grenade can occupy a slot for one more tick while waiting to detonate.
- Use `--case drivelow-16 --mcp-at 1598` and call `combat`. Yuffie has three launched stars at `[306,1185,-143]` with `aim` set to `low`. Step 12 ticks holding P1 Power. The three heights are now 204, 352 and 453. `aim` describes the release (`level`, `high` or `low`). The actual trajectory can change in flight.
- In `--case driveguard-3 --mcp-at 1586`, Lee still has `weapon` set with `weapon_mode` zero. His `cast_pending` is 0x5745. Step six ticks holding P1 Guard and Power. His staff is still visible and its contact mode is now 1.
- Use `--case holdpower-12 --mcp-at 1581` to see P1 Django's `chain` of 26568 (0x67c8) and `chain_time` of 1. Step one tick. The queued ID becomes the current action and the queue clears. `buffered` is the pending button mask, `cast_pending` a deferred cast and `next` the pending reaction. Zero means empty.
- In `--case moveagain-8 --mcp-at 1677`, P2 Yoko has 146 units of Power. Step twice, one tick at a time. The `drain_phase` goes from 2 to 3 to 0, and the gauge drops to 145 on the second step. A repeated cast keeps the partial drain (US `EZ00.EXE`, `0x8002e3b4`).
- Use `--case stackguard-4 --mcp-at 1937` to see Inoba let go of Koji on the next tick. Koji lands at 1967 and loses 20 HP. At 1983, `combat` reports `floor_lock` of 48. This counts ticks before the normal prone action can restart. At 2030 the counter is 1 and the pose is 47. At 2031 both are zero. Koji starts to get up at 2226.
- With `--case pacediag-15 --mcp-at 1758`, call `combat`. The `focus` object reports the eye, pitch and yaw for the next tracking pass. It is independent of the view you see on screen. In the Dome the eye is `[3600,3952,2780]` and pitch is −439. P1 Clair's torso holds at −512 for one more tick before turning to −484. `heading` points to the opponent, `yaw` is body orientation, `twist` is torso rotation, and `look_y` and `look_z` track her head. A full turn is 4096 units.
- `hit_protected` reads the action's protection against strikes and grabs. At `--case power-9 --mcp-at 1570`, Jo is protected before he changes form. The flag clears on wolf idle at tick 1604. See US `EZ00.EXE` at `0x8002f6b8` and `0x80030718` for setting bit 29, `0x8004ec10` for grabs and `0x80050070` for hit resolution.
- `charging` tells whether the charge clock is running. `power_ticks` can retain the previous charge during the released move. Compare it to `power_limit` (75). `drain_phase` tracks equipment or transformation costs separately. `start`, `finish` and `fire` are action timing fields. `tick` counts from zero within the clip, while `ticks` is the match time.

For a grab, send `["r2", "triangle", "cross"]` together after releasing the attack buttons. Run `python3 -B tools/check_versus.py --case grab-4 --mcp-at 1594` to inspect Inoba holding Koji. Advance 87 more ticks to see the 35 damage register at reference tick 1681.

To inspect a turn, print the exact MCP inputs for one of the [comparison cases](../tools/check_versus.py). This command only prints JSON. It needs no media or reference build.

~~~sh
python3 -B tools/check_versus.py --case django-guard --mcp-at 2516
~~~

Send the three printed `tools/call` parameter objects in order to `openehrgeiz-native`. Koji faces away from Django and begins a half-turn. The US player spends 1,403 ticks loading and preparing this pair, so the native session pauses at 1,113. Request a screenshot, then step another 17 ticks and inspect the kick. The [test](../tests/test_native_fighter.py) checks both poses.

| US reference tick | Native tick | Action | Yaw | Look Z | Look Y | Torso twist |
| ---: | ---: | --- | ---: | ---: | ---: | ---: |
| 2516 | 1113 | `0x51d6` | 3072 | −224 | 301 | −448 |
| 2533 | 1130 | `0x6b85` | 809 | −20 | 34 | 0 |

Two more cases isolate the turns at the ropes. Use the same command above with the following arguments. Compare the first player's `look_z`, `look_y` and `twist` in the `step` response, in units of 1/4096 of a turn.

| Replay arguments | Native tick | Look Z | Look Y | Torso twist |
| --- | ---: | ---: | ---: | ---: |
| `--case run --mcp-at 1617` | 196 | 704 | 198 | 512 |
| `--case guard --mcp-at 2289` | 868 | 768 | 131 | 133 |

For direct testing without Python, run `--versus --disc US.bin --agent` in a scratch directory. Read one JSON state on startup. Each subsequent line can be `STATE`, `STEP ticks mask1 mask2`, `POSE`, `COMBAT`, `SHOT` or `STOP`. Use the decimal masks above. You can also send `UNTIL event ticks mask1 mask2`. A matching event prefixes the state line with `BREAK `, including the space. `SHOT` requires a fresh `agent.ppm`. The [test](../tests/test_native_fighter.py) compares the scripted match, [stdio controls](../src/versus/agent.c) and MCP session on the same input.

## Compare against the US player

For a fast regression check, use the original US BIN, Python and a C11 compiler. Run one group or omit `--suite` for all groups.

~~~sh
python3 -B tools/check_versus.py --disc US.bin --native-only --suite defense
~~~

This builds just the native driver and checks [saved SHA-256 values](../data/versus-us.json). The test passes button inputs and poses through a binary pipe one match at a time. Only the small projectile and score records use temporary files during `--native-only` checks. Each checksum includes the exact inputs, fighters, stage, frame range and full native trace hashes. The baseline uses the [published v0.7.0 traces](releases/v0.7.0-arenas.json). The other groups have one checksum per input sequence across the roster. No poses, original executable or game files are stored in that list.

For a fresh comparison with the US player, omit `--native-only`. A difference identifies the first tick, player and field or joint. A successful run over a complete suite prints its checksums so you can compare them with the saved list. This comparison needs psyq-recomp and an external [headless reference build](native-fighter.md) of TOP00 and EZ00. Provide the raw BIN and the directory containing both US executables. Keep observations and builds outside the checkout.

~~~sh
python3 -B tools/check_versus.py --disc US.bin --exes /path/to/game --psx-work /path/to/reference
~~~

The [observer](../tools/observe_versus.c) and [independent driver](../tools/compare_versus.c) receive the same inputs. The native simulation runs first and never reads the reference trace. Starting frames account for the different load times before the same 129-tick stance warmup. Third costumes use unlock flags in the observation process only.

### Cross-check with a PlayStation emulator

For a second reference, the [disc replay](../tools/check_redux.py) uses an existing PCSX-Redux with Lua and its regular `openbios.bin`. Supply the same verified US raw BIN used for Native Versus. The test boots from the disc with fresh temporary cards, presses Start and the character-select buttons, then replays the trial on both digital pads. It needs Python and a C11 compiler. It runs independently of the recomp, without extracted executables, a saved game or an emulator save state.

~~~sh
python3 -B tools/check_redux.py --disc US.bin --redux /path/to/pcsx-redux --bios /path/to/openbios.bin
~~~

To check one fight, add `--case` with a name from the table, for example `--case liftlow-3`. The [Lua observer](../tools/observe_redux.lua) reads the two fighters at vertical blank and aligns the start of live gameplay. It does not write to game RAM. The tests use the default Dome and arcade controls. The six pairings include all eleven fighters available on a fresh card. The locked fighters are covered separately by the recompiled observer. The menu timing was verified on Windows x64 with the software GPU, the dynamic recompiler and standard OpenBIOS. A fast-boot BIOS or different menu timing can prevent the script from reaching the fight.

| Test | Controller input and result | Paired ticks | Visible joints checked |
| --- | --- | ---: | ---: |
| `taprun-7` | Doza presses Right for five ticks, releases for four, then holds Right. He jumps at US tick 1515 and switches to the long jump at 1522. | 460 | 23,920 |
| `volleymax-3` | Lee holds Power as Yoko throws her yo-yo. At tick 1592 the catch resets Lee's next action origin while his visible hip stays in place. | 636 | 32,436 |
| `jumplow-2` | P2 Godhand presses Leap and Low together. The planted foot anchors the first four poses of his jumping kick. | 400 | 20,800 |
| `liftlow-3` | Lee taps Low eight ticks after Leap. His meter drops from 208 to 168 at tick 1509 and stays there when the attack fires. | 396 | 20,196 |
| `earlyreply-2` | Doza taps High at US tick 1575. The input expires and he blocks Godhand’s next attack at 1588 with 184 HP. | 640 | 33,280 |
| `reply-2` | Shift that tap to 1576. Doza starts his punch at 1588. Godhand catches him on the first tick and leaves him at 172 HP. | 640 | 33,280 |
| `turnguard-7` | Doza taps Up twice and presses Guard during the turn. At 1514 he is still turning at yaw 4032, with torso twist −512. | 460 | 23,920 |
| `guardroll-8` | P2 Yoko holds Guard before tapping Up twice. She begins the roll at 1507 with yaw 1086. | 456 | 23,256 |
| `lowcast-8` | After a throw, Yoko uses Power on the grounded Lee. All 16 visible yo-yo positions match, including the floor contact at 1773. | 562 | 28,662 |
| `spring-7` | Doza knocks Godhand down with a running Low and follows with Leap + Low. The second attack takes Godhand from 165 to 135 HP at 1643. | 430 | 22,360 |
| `quickhigh-7` | Doza presses High on the first tick of a guarded roll. His queued punch starts at 1535 and changes facing at 1536. | 460 | 23,920 |
| `rollrun-8` | Yoko holds Up and releases Guard. Check her run and Lee's head turn at 1534. | 456 | 23,256 |
| `grab-11` | Tifa grabs Han on tick 1571 and deals 40 damage at 1686. | 760 | 38,760 |
| `spring-11` | Tifa's jumping Low lands at 1640. Han takes 23 more damage on the ground and starts a new reaction at 1641. | 440 | 22,440 |
| `finish-11` | Han survives the wall hit with 1 HP. Tifa knocks him out at 2966. Her next attack turns back toward him as the controls cut out. | 1,980 | 100,980 |
| `finish-2` | Godhand chases Doza from Player 2. Doza hits 1 HP at 2852 and loses the point at the next impact, at 2886. | 1,970 | 102,440 |
| `finish-10` | Cloud takes the wall branch against Sephiroth. The strike at 2040 costs 15 HP and the landing at 2062 takes another 5. | 1,966 | 102,232 |
| `point-13` | Sephiroth’s rear hits launch Cloud at 2242. The ropes leave Cloud on 1 HP and the next hit knocks him out at 2507. | 2,066 | 107,432 |
| `point-3` | Lee knocks Yoko out at 2488. At 2518 her fall starts blending toward the floor pose while she is still in the air. | 2,066 | 105,366 |
| `ropethrow-11` | Tifa catches Han from behind at 1611 and takes him from 184 to 144 HP at 1691. | 700 | 35,700 |
| `ropethrow-1` | P2 Han catches Tifa by the elbow. He starts his own throw at 1642 and the hit lands at 1692. | 700 | 35,700 |
| `ropethrow-2` | Godhand catches Doza around the neck. His throw takes 40 HP at 1696. | 690 | 35,880 |
| `ropethrow-3` | Lee goes straight into his own throw at 1611. Yoko takes 40 damage at 1644. | 686 | 34,986 |
| `gripsidelow-11` | Tifa taps Low at 1624. Han breaks away from the hold at 1670 with 156 HP. | 700 | 35,700 |
| `directhigh-3` | Lee holds High after releasing the grab buttons. He switches to `570c` at 1571 and both return to standing with full health. | 746 | 38,046 |
| `rear-3` | Lee grabs Yoko from behind. She loses 10 HP at 1648 and a further 30 at 1688. | 686 | 34,986 |
| `neck-3` | Lee grabs Yoko from the opposite side to `ropethrow-3`. She keeps her facing at contact and takes 40 damage at 1695. | 686 | 34,986 |
| `jo-inoba` | Inoba catches Jo by the elbow at 1611 and deals 40 damage at 1742. | 672 | 34,272 |
| `godhand-sasuke` | Sasuke throws Godhand from behind. Sasuke returns to stance before Godhand lands at 1736. | 687 | 35,724 |
| `clasphigh-11` | Tifa selects High at 1601. Han goes from 184 to 144 HP at 1671. | 760 | 38,760 |
| `clasplow-11` | A Low press on the same tick lands four hits. | 760 | 38,760 |
| `claspearly-11` | Press Low one tick sooner. Han takes 12 damage and escapes the throw. | 760 | 38,760 |
| `clasplate-11` | Press Low one tick later. Han takes the normal throw at 1686. | 760 | 38,760 |
| `claspgrip-11` | Holding Grab through the choice selects High. | 760 | 38,760 |
| `claspright-11` | Right takes priority over Low. Tifa shoves Han away. | 760 | 38,760 |
| `clasphigh-2` | P2 Godhand throws Doza for 40 damage at 1770. | 750 | 39,000 |
| `clasplow-8` | P2 Yoko chooses Low. Lee loses 40 HP at 1657. | 746 | 38,046 |
| `victory-10` | Cloud wins 2–0. Check Sephiroth’s HP at 2273 and 3392, then the [result at 3587](#winning-the-second-point). | 2,173 | 112,996 |
| `victory-2` | P2 Godhand wins both rounds. The second point appears at 4624. | 3,407 | 177,164 |
| `victory-11` | Tifa beats Han twice. After the first point the clock resets at 3098. | 3,587 | 182,937 |
| `victory-8` | Yoko wins as P2. Lee reaches zero HP again at 5146. | 3,927 | 200,277 |
| `sameduck-1` | Tifa guards on the same tick that P2 Han presses Grab. Both keep full HP. | 720 | 36,720 |
| `lowered-11` | Tifa reaches low and Han takes 40 damage at 1688. | 720 | 36,720 |
| `lowering-11` | Han starts Guard one tick later and ducks under the standing grab. | 720 | 36,720 |
| `risen-2` | P2 Godhand catches Doza standing and deals 40 damage at 1665. | 710 | 36,920 |
| `rising-2` | Doza releases Guard one tick later and stands up during the low grab. | 710 | 36,920 |
| `slip-11` | Han guards at 1569 and Tifa misses. | 720 | 36,720 |
| `sliplate-11` | Han tries Guard at 1570. Tifa catches him and lands the throw at 1686. | 720 | 36,720 |
| `riseescape-1` | Tifa releases Guard at 1565. Han reaches low and misses. | 720 | 36,720 |
| `riselast-1` | Tifa releases Guard at 1566. Han catches her at 1573. | 720 | 36,720 |
| `decider-10` | Sephiroth ties the score at 3628. Cloud [wins round three](#deciding-round-three). | 3,526 | 183,352 |
| `decider-2` | P2 Godhand loses the second round and wins the third at 6977. | 5,567 | 289,484 |
| `decider-11` | Tifa wins 2–1 after Han knocks her out at 4486. | 5,107 | 260,457 |
| `cuthigh-11` | Han interrupts Tifa’s grab. Her HP drops to 174 at 1575. | 720 | 36,720 |
| `laterhigh-11` | Han presses High one tick later and gets thrown at 1686. | 720 | 36,720 |
| `kickearly-11` | Tifa catches Han’s Low and lands a throw. | 720 | 36,720 |
| `kickgap-11` | Han [avoids Tifa’s reach](#interrupting-a-grab) and kicks her at 1578. | 720 | 36,720 |
| `kicklate-11` | Han presses Low one tick later and takes the same throw as in `kickearly-11`. | 720 | 36,720 |
| `lowescape-8` | Lee’s Low interrupts Yoko’s low grab. She loses 15 HP at 1575. | 706 | 36,006 |
| `cutlow-2` | Doza interrupts P2 Godhand with Low and hits at 1575. | 710 | 36,920 |
| `laterlow-2` | Press Low one tick later. Godhand throws Doza at 1665. | 710 | 36,920 |

All 61 runs also matched the complete recompiled observer records byte for byte. The independent native comparison checks the 92 numeric fields for each player and the transforms of the joints used by the active meshes. These 69,733 paired ticks and 3,585,515 visible transforms are part of the larger set below. The test does not compare rendered pixels, audio, loading duration or a physical console.

### Recording coverage

The [v0.7.0 baseline of 156 input recordings](../tools/check_versus.py) covers all 44 outfits and all eleven US arenas. Both fighters matched the US player in these cases, including both knockouts at reference tick 3247. The [results by case](releases/v0.7.0-arenas.json) include the stage, outfit records, first US tick and SHA-256 of each native trace.

| Inputs | Cases | Matched ticks | Matched joint transforms |
| --- | ---: | ---: | ---: |
| Movement, strikes, guarding, jumps, costumes and knockouts | 42 | 29,375 | 1,550,094 |
| Standing grabs | 19 | 13,961 | 724,855 |
| Power, follow-ups, depletion and Django's rebounds | 54 | 34,392 | 1,782,956 |
| Interrupted weapons and a punch against Cloud’s blade | 3 | 1,128 | 58,280 |
| Starting positions, fights and perimeter runs on all eleven stages | 22 | 9,998 | 509,898 |
| Drops and running vaults on Roof, Colosseum, Elevator and Computer | 6 | 2,553 | 130,203 |
| Throws, projectiles, guard and follow-ups on Roof, Airship, Train and Shelter | 10 | 7,716 | 393,516 |
| **Total** | **156** | **99,123** | **5,149,802** |

### Combat comparisons

The [v0.8.0 comparison set](releases/v0.8.0-checks.json) includes 4,245 recordings against the recompiled US player. The two players match across 2,789,800 paired ticks and 143,557,193 visible joint transforms. Each comparison starts from the same US disc inputs. Coverage is limited to the recorded pairs, stages, buttons and times.

For v0.8.0, a Linux GCC build replayed all 4,245 native cases across 46 suites and matched all 277 saved fingerprints in [versus-us.json](../data/versus-us.json). To replay one suite, use the [native-only check](#compare-against-the-us-player) with your US BIN, Python and a C11 compiler.

We also rebuilt both players on Linux and reran 24 of these cases side by side. The [14 new screenshots](screenshots/README.md#native-combat) use 13 fights because Cloud’s deciding round and win come from the same match. We checked those fights plus one opening per arena. Both fighters matched for 19,929 ticks and 1,031,404 joint transforms. Each run reproduced its previous SHA-256. Look under `native_versus.fresh_us_player_sample` in the [release results](releases/v0.8.0-checks.json) for the individual hashes.

Use `--suite baseline` to repeat the 156 original v0.7.0 inputs or `--suite charge` to test Power. Omitting the switch runs all groups. The roster sweeps repeat each input pattern for all 17 combatants, including Django and Zack. The `matches` suite checks longer recordings for specific pairs. The `rounds` suite follows a knockout or timeout into the next round on Dome. Use `--suite restarts` to check the transition [on all eleven stages](arenas.md#starting-the-next-round). These are input counts. An attempted catch can miss and a fighter can reuse an animation. The [test driver](../tools/check_versus.py) specifies both pads and the frame range for each case.

| Suite | Extra cases | Inputs |
| --- | ---: | --- |
| `charge` | 68 | Shorter and full Power holds at two distances |
| `standing` | 238 | Forward, back, side, guarded and held attacks, directional Power and two attack + Power chords |
| `run` | 102 | High, Low, guarded High, Grab, tapped and held Power after a run-in |
| `air` | 272 | Short, long, running and ranged jumps, guard + Power together or from a crouch, attacks, landing Low, a grab chord mid-jump, High against guard and airborne casts from standing or running |
| `throws` | 85 | Forward, back and side grabs, a late duck and grabbing an already crouched opponent |
| `links` | 136 | Eight strings of three presses, including High, High, Power |
| `pressure` | 221 | Heavy attack, early and late low guard, Power against guard, a return punch, takeoff and airborne interceptions, a run into Low, turns, interruptions, simultaneous strikes and a second grab |
| `exchanges` | 153 | Opposing Power, running guard + Low and High + Low, four inputs from guard, heavy strikes against guard and a delayed Low after a heavy strike |
| `timing` | 153 | Two Power taps at different intervals and distances, High, Low or a step after Power, a backward jump with High, a running jump with Low, a late guard against Power and a long Power hold against a short one |
| `defense` | 85 | Late grab and guard attempts, guarded Low against guard, Heavy against High and a return punch into two High inputs |
| `recovery` | 102 | High after defending Heavy, late low guard, Low against Low, High then a delayed grab, Low twice with time to recover and High on the way up from guard |
| `clinch` | 170 | All four directions, High, Low, Power or another grab after a catch, plus the defender trying High or grab |
| `footwork` | 170 | Walking forward, back and sideways, steering from a crouch, three guarded run exits, guard taps with and without a Low and evading a low attack |
| `release` | 119 | Let go of the direction just after running High, Low, Heavy, Grab, guarded High, guarded Low or Power |
| `chords` | 272 | Press a second button one to three ticks after the first, with or without overlap. Change the run direction input on the same tick or keep running. |
| `taps` | 34 | Double-tap Forward for a held jump and Up for the shortest qualifying second press |
| `turns` | 136 | Reverse after seven or eight ticks, reverse after three or four neutral ticks, tap Up for seven or eight ticks in guard, or repeat Up with early or late guard |
| `takeoff` | 68 | Press Leap with High or Low, High four ticks later or Low eight ticks later, for all 17 fighters |
| `combos` | 85 | Three to six timed presses per fighter against a neutral opponent, low guard, a fixed reply and two replies a tick apart |
| `dodges` | 136 | Press High or Low during a sidestep or early or late in a guarded roll, roll the other way or release Guard to run |
| `ground` | 85 | Try High, Low, Power, Guard + Low or Leap + Low after knocking down the opponent, for all 17 fighters |
| `holds` | 14 | Change the timing of High and Guard during Koji’s hold on Inoba, including the last accepted tick and the first missed tick |
| `rounds` | 16 | Koji and Inoba through the end of a round, including the last scoring kick, a late throw, a landing catch and the same buttons a tick apart |
| `restarts` | 28 | Play into round two after a knockout or a draw on every stage and after a kick at the bell on six stages |
| `victories` | 17 | [Two knockouts and the match result](#winning-the-second-point) with each fighter. Compare both scores and the clock on every tick. |
| `deciders` | 17 | [Win 2–1](#deciding-round-three) after the other fighter ties the score in round two. Repeat with each winner. |
| `chase` | 18 | Run and press Low with each fighter, then put Django on the receiving end. Seven bouts reach the next round. |
| `points` | 11 | [Win a point](#a-knockout-for-every-fighter) with the remaining eleven fighters, including a linked Low and two launches into the ropes. |
| `ropes` | 17 | Approach the ropes together and try a grab with [each fighter](#grabs-from-the-side-and-behind). |
| `grips` | 34 | Interrupt twelve catches with High and Low, move Koji’s press by a tick and vary the held buttons for Lee and Inoba. |
| `angles` | 31 | Approach from the other sides. Together with `ropes` and `gripbackhold-4`, each of the 16 human fighters initiates a grab from both sides and from behind. |
| `rearchain` | 5 | Follow Koji’s rear throw through the automatic leg hold, an early High or Guard, and a Guard tap on either side of the last accepted tick. |
| `grabcounters` | 74 | [Try High or Low against a grab](#interrupting-a-grab) one tick apart on both pads. Check six more interruptions and misses. |
| `grabdefense` | 153 | [Duck or rise during a grab](#ducking-a-grab) and vary Guard by one tick, including a simultaneous press on both pads. |
| `clasp` | 34 | Hold High or Low at the front throw choice across the roster, including the direct throw and strike exceptions. |
| `variants` | 15 | Check button priority, holding Grab, early and late taps and alternative inputs from the side and behind. |
| `pivot` | 12 | Interrupt Koji’s [front Low](#choosing-a-front-throw) one tick at a time and follow the rear hold through release. |
| `routes` | 2 | Repeat Inoba’s elbow catch against Jo and Sasuke’s rear throw against Godhand with fighters available on a fresh memory card. |
| `matches` | 4 | Two mirror matches, Zack and Cloud drawing their swords on Elevator and Yuffie's juggle against Sasuke in the Dome |
| `pace` | 68 | Forward, back, up or diagonally forward for 70 ticks after tapping Power |
| `repeat` | 68 | Forward + Power once or three times, followed by Guard or another forward + Power |
| `interrupt` | 119 | Opposing grab at five offsets, or a simultaneous High or Low against Power |
| `drive` | 119 | High, Low, High + Low, Guard, Up, Guard + High or Guard + Low while holding Power |
| `wake` | 272 | Direction, High, Low, High + Low, Power, Leap, Guard, Grab and directional strikes on the floor, plus early High and two inputs during the fall |
| `rolls` | 51 | Hold Back, Forward or Up through a knockdown, repeated rolls, a run and a stop |

In `crossing-computer`, both players choose Koji on Computer. P1 uses the first costume and P2 uses the second. Both hold Guard on the first live tick and roll in the same direction. One tap of High and one tap of Low are enough. The [SDL control test](../tests/native_controls.c) checks that the kick comes out first at 1401 and the punch at 1402. As the fighters pass one another, the punch changes direction at 1403 and 1404. The swing counter stays at one.

In `swords-elevator`, Zack and Cloud run apart and tap Power at 1437. Both turn before drawing at 1453. The draw tracks by up to 32 angle units per tick. The software frame test uses the same inputs and checks the camera and final image at 1519.

In `elevator-vincent`, [P1](../tests/elevator-vincent-p1.txt) and [P2](../tests/elevator-vincent-p2.txt) replay fixed digital inputs from a native demo. Use `--case elevator-vincent --mcp-at 2340` and send the four calls in order. Both `step` calls are necessary because the replay has 149 input intervals including the initial neutral hold. The first step ends at native frame 839. The second reaches frame 984 with P1 at 103 HP and P2 at 184 HP. The [MCP test](../tests/test_native_fighter.py) checks all 48 visible joints at this point.

P2 starts the jump at US tick 1902 and switches to the jumping kick at 1910. At 2123 P1 interrupts a turn with Low. The attack starts at yaw 81. US `EZ00.EXE` reads the heading curve before blending at `0x800483e0` and uses it for facing at `0x80032c70`. See `0x80037634` for simultaneous jump attacks, `0x8003b4a8` for strikes before takeoff and `0x800311cc` for surface friction. `0x800277c8` reads option `0x0c` of the requested move. Django can switch on the eighth startup pose. His High press in `lifthigh-12` is too early and his Low in `liftlow-12` succeeds.

In `lifthigh-19`, Vincent guards Zack's jumping punch at US tick 1522. The [contact solver](../src/engine/contact.c) projects the sweep from the current sphere back to the previous one. Rounding each projection separately decides whether the punch connects. See US `EZ00.EXE` at `0x80054554` and `0x8005499c` and the adjacent hit and miss in [the contact test](../tests/native_fighter.c).

The [match tests](../tests/test_native_fighter.py) also check scores and control timing. In `knockout`, Inoba reaches zero HP at US tick 3247. The verdict arrives at 3248 and the point at 3249. The next countdown starts at 3379. Koji's first look still uses Inoba's previous hip and neck positions. The first playable pose at 3508 has a full clock. With both pads released throughout the match, the first timeout is at 5263, the second at 9364 and the 2–2 result at 9558. See US `EZ00.EXE` at `0x80019688` and `0x8001b048` for time and health, `0x800199d8` and `0x80019d54` for points and the two countdowns, and `0x800980ac` for the clock display.

### Ducking a grab

Face Han as Tifa and let him reach for you. **Tap Guard as he starts to grab** to duck under his hands. Duck too early and Han reaches low instead. If you’re already crouching, standing up while he reaches low can also make him miss.

Try `python3 -B tools/check_versus.py --case lowering-1 --mcp-at 1561` and send the printed calls to [MCP](#offline-test-controls). Call `combat` for the two crouch flags. `was_crouched` tells you whether Tifa was low when Han chose his grab. `crouched` tells you whether she’s low after the tick. In these recordings Han presses Grab at 1560. The action IDs below are hexadecimal.

| Tifa’s Guard input | Han’s action at 1561 | Tifa’s HP at 1690 |
| --- | --- | ---: |
| Press at 1554 in `lowered-1` | Low grab `5077` | 144 |
| Press at 1555 in `lowering-1` | Standing grab `50ad` | 184 |
| Press at 1560 in `sameduck-1` | Standing grab `50ad` | 184 |
| Release at 1554 in `risen-1` | Standing grab `50ad` | 144 |
| Release at 1555 in `rising-1` | Low grab `5077` | 184 |
| Release at 1565 in `riseescape-1` | Low grab `5077` | 184 |
| Release at 1566 in `riselast-1` | Low grab `5077` | 144 |

US `EZ00.EXE` sets the crouch bit halfway through the duck and clears it halfway through the rise at `0x80032d44`. Both sides read the previous sample at `0x80037be4` and `0x80038310`. Contact checks the defender again at `0x8004e998`. Guard entry already stops a standing grab. At 1572 in `riselast-1`, Tifa has just stood up. The grab still sees her crouch at 1571, so she gets caught at 1573. In `riseescape-1` she is already upright at 1571.

At tick 1526 of `rising-1`, Tifa interrupts her stop with Guard. She uses the far guard animation even at close range. See `0x80033a24` and `0x8002d018`.

### Interrupting a grab

| Han hits first | Tifa gets the throw |
| --- | --- |
| [![Han interrupts Tifa’s grab with a punch](screenshots/combat-counter.png)](screenshots/combat-counter.png) | [![Tifa lifts Han overhead after catching his later attack](screenshots/combat-throw.png)](screenshots/combat-throw.png) |

[Reproduce the punch and the lift](screenshots/README.md#replay-a-capture) with the packaged game and your disc.

Face Tifa as Han at close range. **Try High as Tifa reaches for you.** In `cuthigh-11`, Han’s punch is five ticks away from landing when Tifa reaches him. The punch interrupts her grab. Start the punch one tick later and she catches him. Low is slower, but the movement itself can carry Han out of reach for one tick.

| Han’s input against Tifa’s Grab at 1560 | First damage |
| --- | --- |
| High at 1564 in `cuthigh-11` | Tifa loses 10 HP at 1575. |
| High at 1565 in `laterhigh-11` | Han loses 40 HP at 1686. |
| Low at 1561 in `kickearly-11` | Han loses 40 HP at 1686. |
| Low at 1562 in `kickgap-11` | Tifa loses 11 HP at 1578. |
| Low at 1563 in `kicklate-11` | Han loses 40 HP at 1686. |

To inspect the punch, run `python3 -B tools/check_versus.py --case cuthigh-11 --mcp-at 1570` and send the printed calls to [MCP](#offline-test-controls). Call `combat`. Han’s `tick` starts at zero, so subtract `tick + 1` from `start` to count the ticks left. Repeat with `laterhigh-11` to see the difference between five and six. To check the Low, compare Han’s `hit_joint` at 1570. It reads 7, 0 and 17 for the early, middle and late press. Only the middle press avoids the grab.

The [grab check](../src/engine/duel.c) uses the direction of the defender at US `EZ00.EXE` `0x80033c34`. A frontal grab gives way to an incoming strike at `0x8004e940`. The extra rule for an attack at `0x8004e9f8` lets a grab catch a slower strike at either height. In `slowkick-14`, Inoba’s slow Low starts on the same tick as Koji’s standing grab. Koji catches him and takes 73 HP over two holds.

Django strikes on the Grab input. In `cutlow-12`, Koji interrupts that attack with Low and hits joint 1. At 1575 Django enters `67b7`. His hips move immediately while the joints finish turning. US `EZ00.EXE` `0x8004ab14` through `0x8004ab84` shortens the transition for the struck region. Compare `django-koji` at 1697 for a hit on joint 11.

### Choosing a front throw

With Tifa facing Han, tap Grab and release it. Tifa gets one tick to choose a throw once the catch finishes. In practice, **hold Grab from the start** to pick High. For Low, hold **Space** or the **south face button** before releasing Grab. Keep Low held as the catch finishes. If you tap Low again before the catch finishes, Tifa strikes and lets go. A held direction takes priority over either strike. With both strikes held and no direction, High wins.

To see the difference, replay these US inputs from the same start. Action IDs here are hexadecimal.

| P1 input | What happens to Han |
| --- | --- |
| Low at 1600 in `claspearly-11` | Tifa interrupts the catch with `5166`. Han loses 12 HP at 1615. |
| Low at 1601 in `clasplow-11` | Tifa starts `65d2`. Han takes 8, 8, 8 and 16 damage at 1652, 1667, 1682 and 1701. |
| Low at 1602 in `clasplate-11` | The choice has passed. Tifa uses her normal `65c0` throw and Han takes 40 damage at 1686. |
| Hold Grab in `claspgrip-11` | Tifa uses the same `65cd` throw as High alone, with a single 40 HP hit at 1671. |
| Low and Right at 1601 in `claspright-11` | Tifa shoves Han with `51fb`. Neither loses HP. |

The choices vary by fighter. For example, Koji can turn a front Low into a rear hold. In `clasplow-14` watch Inoba’s wrist (bone 44) at ticks 1647–1651. Inoba switches from `6c62` to `5018` at 1648 while Koji stays in `6c61`. With no follow-up they enter the rear throw at 1658. Inoba ends up with 117 HP. Tapping Guard at 1710 in `pivot-rear` leaves him with 111. Tapping High instead in `pivot-finish` leaves him with 107.

Try one tick of High in `pivot-last` (1655), `pivot-limit` (1656) or `pivot-late` (1657). The first and third select `6b87` at 1656 and 1658 respectively. Only the middle tap keeps the automatic rear throw. See US `EZ00.EXE` at `0x8003afc8` for throw priority, `0x80039e2c` for the input window and `0x80047df0` for the hip correction on Koji’s High throw.

### Grabs from the side and behind

Get alongside an opponent near the ropes, tap Grab, then try Low as soon as you catch them. With Tifa behind Han, an early Low changes a 40 HP throw into a quicker 28 HP release. Han starts falling on the tick that he takes damage. Try the same approach from the other side or with Lee. The angle and the buttons still held at contact affect which throw starts.

Use `--suite ropes` to repeat the approach with all 17 fighters. The attacker moves for 41 ticks and the partner for 46, with a short sidestep at the start. Twelve fighters start a shared elbow, neck or rear hold. Lee, Yoko, Yuffie and Sasuke start their own throws directly in these matchups. Django strikes.

Use `--suite grips` to replay both strikes during each of the twelve catches and check the input boundaries. Try these [MCP replays](#offline-test-controls) with `--case` and `--mcp-at`.

| Case | US tick | What to inspect |
| --- | ---: | --- |
| `ropethrow-1` | 1614 | Check Han’s wrists on P2, bones 38 and 44. His elbow catch uses different contact points from Godhand’s neck catch in `ropethrow-2`. |
| `edgehigh-14` | 1641 | Koji pressed High at 1640. He interrupts the catch with action `502d`. |
| `latehigh-14` | 1641 | Moving the press to 1641 leaves Koji in `5016`. His throw `6b99` starts on the next tick. |
| `gripsidelow-14` | 1657 | Inoba stays on pose 21 for a second tick as Koji moves ahead. At 1658 Inoba enters `4f63` with 156 HP. |
| `gripsidelow-11` | 1670 | Han enters the same fall from Tifa’s rear hold. The unmodified grab in `ropethrow-11` deals its damage at 1691. |

To reach all three angles, add `--suite angles` as a separate run. Each fighter’s stride affects which side they reach. The case names `elbow` and `neck` describe the approach. Lee, for example, bypasses the shared catch on both sides. In `neck-3` and `rear-3`, Yoko faces the same way at contact but Lee starts two different throws.

Koji can chain a rear throw into a second hold. Try `--suite rearchain` to compare the following inputs.

| Koji’s input | Result |
| --- | --- |
| No follow-up in `koji-rear-auto` | Koji changes to the leg hold at 1747. Inoba has 144 HP. By the time the fighters separate at 2181 he has 117. |
| Guard at 1705 in `koji-rear-limit` | The pair switches to `6c56` and `6c55` at 1706. Inoba has 111 HP after the hit at 1805. |
| Guard at 1706 in `koji-rear-late` | The window has closed. The rest of the recording matches the automatic hold. |
| High at 1700 in `koji-rear-high` | Koji keeps the original throw past 1747. His queued punch starts at 1751 and the leg hold starts at 1807. |

US `EZ00.EXE` checks the approach angle and available throws at `0x800522b4`. See `0x8003ab50` for the input during the catch and `0x8002ac2c` for the launch. The [native grip solver](../src/engine/rig.c) follows both hands during the catch. On release, a planted target can keep blending after the rotations finish.

### A knockout for every fighter

The `chase` and `points` suites together record a win for each of the 17 fighters on Dome. After each knockout the tests continue into the next round. The [expected knockout list](../tools/check_versus.py) checks the first tick at zero HP and which player lost. A matching score alone would miss a change in timing.

To follow one exchange, run `python3 -B tools/check_versus.py --case point-13 --mcp-at 2242`. Send the printed requests, call `combat`, then advance one tick at a time. Sephiroth is Player 2.

| US tick | What happens to Cloud |
| --- | --- |
| 2117 | A kick from behind counts 12 damage toward a launch. He has 38 HP left. |
| 2195 | After two more hits the running total is 34. He has 16 HP left and still takes a standing reaction. |
| 2242 | The total reaches 44. His next action is `0x4f15` with 6 HP left. |
| 2243–2244 | The ropes take another 5 HP. He enters `0x4fa3` with 1 HP. |
| 2507 | The next hit knocks him out. |

The defender’s `hit_interval` counts up to 60. A hit after that gap clears `rear_damage`. On shorter intervals, hits from behind add their base damage. At 40 the attack can select the stronger reaction even when the defender survives. Compare `point-19`, where Zack launches Vincent. See US `0x80033c7c`, `0x800508c0` and `0x80050de8`.

In `point-9` watch Player 2 instead. Jo holds Back during her kick and enters `0x6236` at 1894. Her next Low turns her through half a circle at 1915. At 1996 she pivots back toward Clair. The input check reads a held direction even without a fresh button press. See US `0x80038fd4` and the raw facing curve at `0x80032c70`.

### Winning the second point

Run `--suite victories` for 17 first-to-two matches on Dome. Each fighter wins one match. The [input scripts](../tools/check_versus.py) repeat the [opening attack sequence](#a-knockout-for-every-fighter) after the first knockout. During the second countdown, Koji and Inoba resume play 261 ticks after the hit. The other pairings take 262 ticks.

To follow Cloud against Sephiroth, run `python3 -B tools/check_versus.py --case victory-10 --mcp-at 3392`. Send the printed calls to the [native MCP server](../tools/native_mcp.py), then use `step` with `{"frames":1}` twice. The KO, verdict and score arrive on three different ticks.

| US tick | Native match |
| --- | --- |
| 2273 | Sephiroth reaches zero HP for the first time. |
| 2275 | Cloud leads 1–0. |
| 2405 | Ready begins. Both fighters have full health again. |
| 2535 | The second round goes live with 3840 ticks on the clock. |
| 3392 | Sephiroth reaches zero HP again. Cloud still has one point. |
| 3393 | Player 1 wins the round. The clock stops at 2982. |
| 3394 | The score changes to 2–0. |
| 3587 | The result screen names Player 1 as the match winner. |

In `victory-2`, Godhand wins as Player 2. Check Doza’s HP at 2886 and 4622, then the 0–2 result at 4817. The [rematch test](../tests/test_native_fighter.py) returns to Ready, waits 128 ticks and plays the same inputs again. It checks the score reset, winner, duration and both final poses for every pairing.

US `EZ00.EXE` stores the match phase at `0x800f6c88`, the clock at `0x800f6c94`, the decision at `0x800f6ca0` and the two point counters at `0x800f6c20` and `0x800f6c6c`. The [recompiled observer](../tools/observe_versus.c) and the [emulator observer](../tools/observe_redux.lua) read them independently. The decision byte persists into the countdown, so the checks use it on the verdict tick. They compare the clock, both scores, the verdict and the Ready and Result flags every tick.

### Deciding round three

Win one round each in a first-to-two match. Both scores should survive the next countdown. Health and the clock reset. In `--suite deciders` each of the 17 fighters wins 2–1 on Dome. The [native rematch test](../tests/test_native_fighter.py) replays the same inputs after Accept and checks that both scores start at zero.

To pause just before round three, run `python3 -B tools/check_versus.py --case decider-10 --mcp-at 3887`. Send all the printed calls in order. Then send `step` with `{"frames":1}`. The screen should change from `ready` to `playing`, with 3840 ticks on the clock and one win each.

| US tick | Cloud vs. Sephiroth |
| --- | --- |
| 2275 | Cloud leads 1–0. |
| 3626 | Sephiroth knocks Cloud out. |
| 3628 | The score reaches 1–1. The clock holds at 2748. |
| 3758 | Ready begins. Both fighters have 184 HP. |
| 3888 | Round three goes live. |
| 4745 | Cloud knocks Sephiroth out with the opening attack sequence. |
| 4747 | Cloud leads 2–1. |
| 4940 | Result names Player 1 as the winner. |

In `decider-2`, Player 2 wins. Godhand takes the first round, Doza ties the match and Godhand wins at 6977. In `decider-12`, Koji chases Django from the right in the second round. Check Django’s HP at 4469, then Koji’s at 6212. The [same US score fields](#winning-the-second-point) apply in all three rounds.

### Comparing full rematches

Use `--suite victories` or `--suite deciders` with [the comparison tool](#compare-against-the-us-player). The [driver](../tools/compare_versus.c) plays the two pads to Result in [Native Versus](../src/versus/play.c), presses Accept and waits 128 ticks. It then sends the inputs to the rematch and a fresh simulation at the same time. On each tick it checks both players’ 92 fields and every joint bound to their visible outfits. It also checks the clock, both scores, the verdict pulse, Ready and Result. A missing or extra input tick at the end of the first match fails the check. For a mismatch, **rematch tick** counts from the first repeated input, starting at one. **Game tick** is the continuous frame number reported by MCP.

On Dome, 34 rematches cover a 2–0 win and a 2–1 win for every fighter. The 137,799 ticks and 7,100,536 joint transforms repeat the original recordings and count only once in the totals. For [independent disc runs](#cross-check-with-a-playstation-emulator), try `victory-10` or `decider-2`. The emulator boots a fresh match. The native player takes the rematch from the result screen. The comparison starts after Ready and ends at Result. All four `victory` and three `decider` cases in the emulator table matched on a second disc boot, covering 27,294 ticks and 1,406,667 visible joint transforms.

For a shorter check on [each arena](arenas.md#repeating-a-knockout-after-a-rematch), repeat Koji’s first knockout against Inoba.

### Running attacks at the wall

Try `--suite chase` or replay `finish-11` with `--mcp-at 2966`. The attacking player holds a direction for 18 ticks and presses Low ten ticks into the run. The attacker repeats the input every 80 ticks. The first knockout varies with the attacker and the other fighter's recovery. Tifa, Godhand, Sasuke, Vincent, Koji and Django each score a knockout in this set. The other recordings test the same input even when it misses.

- A turn can reserve a running punch or kick until option `3a` releases it. At the ropes, sustained contact, facing and a probe ahead of the fighter decide whether the wall move is available. See US `0x800335ac`, `0x8003757c` and `0x800380c4`. Watch Godhand at 2953 in `finish-2` and compare Tifa's pivot at 3033 in `finish-11`.
- A landing or bounce can leave 1 HP. The next direct blow can end the round. Physical attacks already in progress can still connect after the verdict. The point remains with the original winner.
- Django's tail has three additional contact spheres. A strike uses his equipped joints. For a reaction, all three tail points map to the pelvis at US `0x80054648`. In `chase-django` his second-round hip falls to 158 at 2997. He lands on the next tick and drops from 147 to 146 HP. The landing test at `0x80029314` reads the previous hip height.
- In that same recording, watch the first pose of round two at 2720. Koji aims at Django's neck before Django takes his starting stance. The neck retains the last spine rotation at the origin. The unscaled offsets and the short-lived model height affect different poses. Compare Django in Player 1 at 3019 in `finish-12`.

The [round replays](../tools/check_versus.py) use the same local controls as a match. Send the printed calls to the [offline adapter](#offline-test-controls) to reproduce any of these comparisons.

| Replay and US tick | What to check |
| --- | --- |
| `ko-last` and `ko-stop` at 3314 | High on 3312 starts an attack. Against the downed opponent Koji switches to `0x6c15`. A press at 3313 is too late. |
| `ko-early` and `ko-fresh` at 3508 | Move both attacks from 3506 to 3507. On the first playable pose Koji punches and Inoba kicks. Earlier presses leave both in stance. |
| `ko-held` and `ko-jump` | Held directions work at 3508. In the jump trial Inoba catches Koji on landing and the paired poses start at 3561. |
| `bell-last` and `bell-late` at 5264 | Inoba has 172 HP in both. Koji gets the only point for the kick that lands at 5262. Landing at 5263 leaves the score at 1–1. |
| `bell-throw` at 5318 | The players already have one point each. Koji's throw drops Inoba to 144 HP. |

In US `EZ00.EXE`, `0x8001a09c` disables input when the result countdown drops below 64. See `0x80039150` for the downed follow-up and `0x8004eb80` for the air check on the catch. Compare the verdict at `0x800f6ca0` and the points at `0x800f6c20` and `0x800f6c6c` with the health bars.

In `backroll-14`, Koji restarts the same roll at US tick 1849. His pelvis continues to X = −3255. The wake timer keeps running, so he starts a run at tick 1934. In `sideroll-11`, Tifa resumes her side roll at frame 16 at tick 1783. The re-entry frame comes from command `0x33`. See `0x8002eac8` and `0x8003a4f4` in US `EZ00.EXE`. For the Colosseum regression, use `--versus --disc US.bin --quick --demo --stage 6 --p1 222 --p2 204 --seed 71 --frames 3345 --report roll.json`. Vincent and Koji should have finished the first round by then.

The standalone software renderer test also runs Zack (234) against Cloud (183) on Elevator. Replay US ticks 1360–1519, with P1 Left and P2 Right for 11 ticks from 1389, then Power on both pads for five ticks from 1437. They turn at 1438 and draw at 1453. Each has 199 units left by 1519. Neutral Power follows the turn path at `0x800383cc`. Directional Power can skip it at `0x80037f74`, even when the two actions use the same sword draw.

Compare `pacediag-13` with `pacetop-13`. A diagonal can qualify for two directions at once. Sephiroth steps forward because the first matching link in his stance wins. Up alone switches him to the second stance. When he steps sideways he turns at most 32 angle units per tick. See US `EZ00.EXE` at `0x80036dd4`, `0x80038a58` and `0x80038fd4`. The camera pitch change near the ropes in `pacediag-15` comes from `0x8005b138`.

In `stackguard-2`, Godhand has three live mines at US tick 1785. Guard sets off the oldest at 1786. Both fighters have 174 HP at 1787. Check again at 1795 to see the other two disappear in the chain reaction. Compare with `stackpower-2` to see what a fourth Power does instead.

The second throw in `stackguard-4` exercises a separate launch and landing. The victim’s `0x1b` command releases them into free flight. The thrower can finish first. The earlier `0x9a` stun delays the normal get-up clock. See US `EZ00.EXE` at `0x8002a874`–`0x8002a9f8`, `0x80030590` and `0x800321ac`.

Compare `castfirst-9` with `castcatch-9`. Moving the grab five ticks earlier catches Jo before his protection takes effect. For his jump, replay `power-9` to 1620, run left for 28 ticks, then add Leap for 5 or 18 ticks. Keep holding left and press Power 20 ticks after starting the jump. With either launch, Jo returns to human form at tick 1672 with 142 units left. The longer hold launches him higher and delays his landing. The wolf gains less height for each held tick than human Jo (US `EZ00.EXE`, `0x80026dc8`–`0x80026e18`). The command `0xc7` in `0x6196` reverses the form change three ticks into the move.

Compare `foldhl2-3` with `foldhl3-3` at US tick 1564. Lee holds High and Low in both. With a two-tick gap, the punch changes to Heavy (`0x572a`). At three ticks the punch continues and Low queues `0x575b` for tick 1575. This follow-up takes 15 HP at tick 1599. The `combat` hook shows the difference in `pressed`, `chain` and `chain_time`. Check `bindhl1-3` for separate taps, `veerhl1-3` for a direction released on Low and `dashhl1-3` for a held run.

Try a running High and release the direction as the punch starts. The fighter can switch to a standing attack in the first two ticks. Guarded strikes keep the running branch. In `slipm1-3`, Lee starts his standing Heavy far enough from Yoko to get 20 base damage. In `heavy-3` the same move starts closer for 25. Guard recovery differs by two ticks. See US `EZ00.EXE` at `0x80036c30`, `0x80037268` and `0x80038098` for button timing, `0x8002f5d8` for option 0f at entry and `0x80050540` for guard stun.

The `drive` suite holds Power from US tick 1560 and adds a second input at 1585. Compare `drivehigh-8` with `drivelow-8`. Lee loses four points on the high catch at tick 1599 or 27 points on the low hit at tick 1604. In `drivestep-8`, the wall stops the yo-yo and starts its return at tick 1629. In `driveguard-3`, Lee's staff pushes Yoko away during a cancelled charge. See US `EZ00.EXE` at `0x8002b378`–`0x8002b5c4` for the input choices, `0x8002e8f8` and `0x80030b64` for the contact mode, `0x800326e4` and `0x80033c0c` for turning and `0x80078734`–`0x80078b98` for the return.

Try `sidestep2-7` and `sidestep2-12` with the same direction and guard input. Doza dashes and keeps moving in a walk. Django dodges and turns back to face Koji. Most `wake` cases apply input 67 ticks after the first prone pose in the US replay. The driver also tries High four ticks after that pose and Guard or Leap before it. In `fallguard-11`, Tifa presses Guard after hitting the wall. She recovers directly into a roll and avoids two points of landing damage. In `wakepower-1`, Han’s missile skims a wall before turning back into Tifa. The paired tests check when the hit lands, how far Tifa moves and her reaction through recovery. In `wakehigh-12`, Django can make contact three times during one recovery. The US player re-enables the attack from the action data (`EZ00.EXE` at `0x80030648`).

Compare `heavytrade-15` and `trade-10`. Clair’s Heavy and Jo’s High touch on the same tick. Clair wins because her base damage exceeds Jo’s by more than five points. Within five, the move with the earlier first active frame wins. Cloud and Sephiroth tie on both tests, so both punches land (US `EZ00.EXE` at `0x8004db7c`). In `highpressure-4`, Inoba reserves his second punch just as the first bounces off Koji’s guard.

In `holdpower-12`, Django strikes on the grab chord. Power at US tick 1580 queues a follow-up. His first move (`0x679b`) is still playing at tick 1581, then `0x67c8` starts at tick 1582. A command with a fixed start tick has its own input window (US `EZ00.EXE` at `0x80039bb0`).

Compare `grabup-14` and `grabdown-14`. Koji and Inoba turn together. Only the first input puts Inoba into the ropes during the release. The wall check at `0x80091568` in US `EZ00.EXE` uses a window set by the victim’s commands. A wall hit costs five points, then the floor can deal its own damage.

Try `delayedgrab-7` and `delayedgrab-2`. Doza and Godhand touch each other at the end of a reach without establishing a clinch. The throw check uses the full set of joints touched by the sweep. Landing still uses the highest numbered joint. In `repeatlow-3`, Lee can start his second Low during the rise and gets a different kick.

The second grab in `grabescape` is too late to break any of the 16 human standing throws tested. Django strikes instead. In `throwguard-12`, Koji can start ducking on the first tick after block stun, before his standing block animation finishes.

Two longer sequences in the [offline tests](../tests/test_native_fighter.py) exercise exits from motion. After `power-9` at tick 1620, run left with Jo for 27 ticks and let go. At 1673 he starts a 40-tick stop, then returns to wolf idle at 1713. When Yuffie catches Sasuke in the air with a second High, the new attack can specify zero lift. US `EZ00.EXE` skips the vertical correction at `0x80028ff0`. In the test Sasuke falls from a height of 2235 at tick 1659 and turns on landing at 1679.

Try `shortair-2` for Godhand's bomb rebounding into its owner, `shortair-8` for Yoko's three airborne charges, `turnhit-4` for a hit during a running turn and `runjump-10` for Cloud crossing behind his opponent.

Compare `intercept-15` with `intercept-14`. Clair catches Jo as he leaves the floor. He recoils and drops back down. Koji catches Inoba later in the jump, so Inoba takes reduced damage and a second launch. In `powerguard-8`, Yoko pulls a crouching opponent.

Run `--suite exchanges` to compare simultaneous Power and three-tick offsets. In `volley-16`, Yuffie and Sasuke cancel each other’s projectiles. In `volley-6`, Sasuke fires first and interrupts Yuffie. `volley-12` covers Koji’s special catch against Django. `volley-15` follows Jo through transformation, impact and recovery. `guardheavy-16` checks the inward pull of Yuffie’s heavy strike.

In `runjumpkick-1`, Han crosses behind Tifa. He turns before kicking and she adjusts her gaze for one tick while his new pose loads. Compare `guardcast-7` with `guardcast-11`. Both defenders press Guard at the same time, but Doza hits before the crouch takes effect and Tifa hits after it. In `volleymax-3`, Yoko's extra reach is worth one more point of damage than in `volley-3`.

Use `python3 -B tools/check_versus.py --case hhh-4 --mcp-at 1617` to print replay calls for Inoba's three High inputs. See the parameters for `--mcp-at` above. No disc data is stored with the test cases.

The [92 values per fighter](../tools/versus_trial.h) include motion, facing, positions, health, separation, head angles, torso twist, power remaining, weapon visibility and transformation state. Humans use six target points and 51 rotation components. Django uses the spare target entries for additional rotations. On each tick the test compares nine matrix components and three position coordinates for every joint bound to the active mesh, including any weapon or alternate body. This checks specific combat sequences. The separate CPU round test checks playability, and the screenshots show the renderer.

### Attacking from a dodge

Hold Guard and tap Up for four ticks. Release Up for two ticks and press it again. With Doza, try High as soon as the roll starts (`quickhigh-7`) or near the end of the turn (`rollhigh-7`). At US tick 1534, the `combat` tool shows one tick left in both queues. The early press reserved `0x514b`, the late press `0x514c`. At 1536 the early attack changes to `0x514c`. The late one is already a pose ahead. US `EZ00.EXE` reads the relative facing for these attacks at `0x80038edc` and checks the running exit at `0x80039014`.

In `rollrun-8`, Yoko releases Guard while still holding Up. At 1534 her running exit starts with yaw 884. Lee’s head turns briefly as her position changes. Django has a different dodge. Compare the standing strike at 1508 in `quickhigh-12` with the crouching strike at 1531 in `stephigh-12`.

### Attacks on the floor

| Koji catches a jump | Koji follows up on the ground |
| --- | --- |
| [![Koji catches Inoba in the air and launches him again](screenshots/combat-launch.png)](screenshots/combat-launch.png) | [![Koji follows Inoba to the mat after knocking him down](screenshots/combat-hold.png)](screenshots/combat-hold.png) |

These are [two separate fights](screenshots/README.md#air-and-ground-attacks). Watch the height of the first hit in `intercept-14` and the grip after the throw in `lowcast-14`.

To try Koji's hold, select Koji against Inoba in the Dome. Run toward each other, use Grab with Koji and tap Power as Koji recovers. For exact timing, use `--case lowcast-14 --mcp-at 2252`. Both players start moving at US tick 1500. P1 holds Right for ten ticks and P2 holds Left for eight. P1 presses Guard + High + Low for five ticks at 1560 and Power for six at 1969.

Koji catches Inoba at 1994. The grip tracks the leg while the arms ease into place. At 2252 Koji's move rewinds to tick 89 while Inoba still displays tick 168. Both show 90 on the next pose. The second rewind comes at 2331. With no extra buttons Inoba has 84 HP on separation at 2525. US `EZ00.EXE` selects the prone pair at `0x80033c34` and `0x80052504`. See `0x8002a3b4` and `0x8002f738` for the repeat timer.

Try a single tap of Guard at 2022 (`koji-limit`) or 2023 (`koji-expired`). Only the first changes the throw. A tap of High at 2083 (`koji-2083`) still starts the follow-up. At 2084 (`koji-2084`) the repeating hold has taken over. For the extra hits in `koji-triple`, press High for five ticks at 2027 and two ticks at 2110. Inoba finishes the recording with 69 HP. In `koji-throw`, change the second press to a tap of Guard.

Some attacks pass over a grounded opponent. The action data at US `0x8004e68c` distinguishes them. Compare Koji's guarded Low at 1988 in `sweep-14` with Tifa's jumping Low at 1641 in `spring-11`. Inoba stays down with 111 HP while Han goes into a new reaction at 142 HP.

### Projectile paths

The test also compares every active projectile position in [129 single-caster recordings](../data/versus-shots-us.json) across 12 fighters. The [US observer](../tools/observe_versus.c) reads the contact point at offset `0xb60` from the six emitter records used by these inputs (US `EZ00.EXE`, starting at `0x80163fa8`, stride `0xd74`). Thrown explosives use `0xad8` while airborne. Yoko's charges keep moving there after arming, with contact one tick behind. Yoko’s cord uses its moving tip at `0xad8` through extension, catch and return. The renderer, match report and MCP read the same point. Planted mines have a separate list at `0x801ea240`. Each live entry indexes a world object at `0x801e631c` with a stride of 100 bytes. The [native driver](../tools/compare_versus.c) writes its own points independently. The comparison checks each tick, including ticks with no shots. It sorts positions within a tick so the order of the slots can differ and two shots in the same place still count twice.

In `lowcast-8`, Yoko catches Lee on the floor. At tick 1773 his simulation hip follows the cord to (−2641, 193, 989). The visible tip stops at (−2641, 204, 989). Compare the first player's `position` from `step` with the second player's `projectiles[0].position` from `combat`.

These 84,190 ticks contain 14,732 active positions. The checks cover launch, flight, wall or floor contact and disappearance. They exclude attached emitters and impact art. The fighter and joint checks still run on all of these attacks.

| Replay | What to check |
| --- | --- |
| `ptap-16` | Yuffie’s second star falls along its arc and embeds at the ropes at US tick 1635. It stays there through tick 1731. |
| `max-6` | Sasuke’s second charged blade clears the ropes. The remaining timer drops to 20 and the blade can come back toward the ring. |
| `driveheavy-2` | Godhand launches the low shot. Holding both buttons steers it upward. Compare the flight with `drivelow-2` from tick 1592 (US `EZ00.EXE` at `0x800727a4`). |
| `forwardpower-2` | Godhand plants a mine at tick 1579. It rises 30 units on the next tick, disappears at 1898 and hits both fighters at 1899. See US `EZ00.EXE` at `0x8008c3b8` for manual detonation, `0x8008c6d8` for the chain timer and `0x8008c9b8` for the position used to launch each fighter. |
| `ptap-2` | Godhand’s shot skims a wall and disappears on its third hard contact. |
| `doublepower-11` | Tifa’s second shot stops steering and continues along the wall. |
| `airpower-11` | Tifa’s fireball hits the floor at tick 1625, rises and reflects from the wall at tick 1646 (US `EZ00.EXE` at `0x80071b50`). |
| `rushpower-2` | Godhand uses the current fighter positions for the first step. At tick 1583 the wall reflects his grenade. Ground contact on the next tick uses the reduced speed (`0x80072004`, `0x80072f88` and `0x800730ac`). |
| `rushpower-16` | Yuffie’s smoke lasts through tick 1591, counting the break tick in the 30-tick lifetime (`0x80076ab4`). |
| `drivestep-8` | A wall clips Yoko's tip. The return uses the cord length before clipping (US `EZ00.EXE` at `0x80078b08`). |
| `max-13` | Sephiroth’s second bolt keeps moving along the floor before its fourth contact. |

See US `EZ00.EXE` at `0x80070ef0` (steering), `0x80072df8` and `0x800730f0` (launcher impacts), `0x8007610c`, `0x80076844` and `0x80076db8` (blade arc and contact), and `0x8007ac00` and `0x8007ad28` (falling bolts).

### US data and code references

The [disc adapter](../src/viewer/disc.h) reads the US `EZ00.EXE` identified by the [disc manifest](../data/disc-us.json). All file offsets and runtime addresses below refer to that executable.

- Compare `tapdodge-14` and `latereverse-14`. Koji runs for four ticks before reversing. With three ticks in neutral he selects action `0x50b7` at 1508. Four neutral ticks give `0x50b2` at 1509. Doza uses `0x50b2` in both. See `0x800297dc` for the previous stride, the direction history and the Doza exception. `0x80029a50` sets movement from the preceding heading.
- In `stepguard-14`, seven ticks of Up with Guard held give Koji a sidestep. In `walkguard-14`, eight ticks bring him back to guard. See `0x8003d2e4` and `0x80026e1c`. Repeating a tap during guard can select a roll (`0x8003cab4`, `0x80038588`). `0x80038748` checks when the player can interrupt the step. Compare `guardroll-12` with `guardroll-8` for Django's and Yoko's responses.
- A second Power press can reserve an action through the ordinary command links. Compare `ptap-16` with `max-16` to see Yuffie's second projectile and the automatic sequence at full charge. In `ptap-3`, Lee catches Yoko on the ground. The floor response, height and distance come from option 20 (`0x80050ce8`). The last contact joint stays relevant until the next active strike window.
- Jo's transformed run can take a short stop scheduled by option C0 (`0x80030ac0`, `0x800275fc`). Compare `power-9-advance` with the longer movement in `stepblade-9`.
- `0x8003b800` selects the aerial High by time to landing. Compare `backleap-14` with `airguard-14`. A hit on guard adds to the attacker's downward velocity (`0x8005078c`). An unguarded hit replaces it (`0x800514ec`). Both add horizontal recoil. A running air cast in `rushpower-11` uses the pre-turn heading for recoil.
- In `airguard-16` the lowest contact sphere stays just above the floor during a descending launch. `0x80091d94` preserves the floor contact and `0x80031130` applies resistance. In `rushpower-19`, the command stream starts with an exit turn before the flight data. Both cases exercise motion after impact.
- The early turn at `0x80037218` clears the old horizontal root at `0x8002e95c` before the opponent tracks it. The guard transition at `0x80032d44` compares the one-based pose counter with half the animation length. The grounded weight flag at `0x8004e22c` clears on the eighth get-up tick.
- Yoko's cord at `0x8007f778` clamps the horizontal distance to 2,048–6,144 units. The catch deals four points plus one per 256 units beyond 2,048. This is separate from the damage on the guided attack.
- A glancing Power catch waits for an opposing active strike to resolve (`0x8004ebb4`). Both fighters start the paired motion from the victim’s orientation (`0x8002ea18`, `0x8002a2c0`). Koji’s running guard + Low follows a hit into a paired throw. A Power catch against Django uses slot 414 (`0x80052598`).
- Opposing shots check their previous positions before moving. The owner’s charge determines whether each disappears (`0x8007ec3c`, `0x8007ece4`, `0x8007eda4`). Reaction rows change when Jo transforms (`0x80052d3c`). Launch distance is signed (`0x800513f8`).
- The running attack slots include 284 and 289. Lee’s running High + Low uses range checks (`0x8002f85c`, `0x80038e28`). The crouching attacks use 247 and 248. Collision options 89 and A0 set the same mask and time window (`0x80030368`, `0x80030624`), so the later one replaces the earlier one.
- Standing throws use action slots 352, 365 and 454. The paired records name a partner clip, damage, impact time and optional follow-up. Lee enters the throw directly. See `0x8002a27c` for placement, `0x80046cf8`, `0x80047174` and `0x80047384` for hand contact, `0x80047d14` for height adjustment and `0x8004ab00` and `0x8004adf0` for landing transitions. The replay cases cover standing grabs from the front, a miss and both sides of Django's matchup. The `throws` and `pressure` groups also exercise directional grabs and responses. This does not establish all escape timings.

- A duck before the grab can switch a standing reach to the low reach and clinch (slots 357 and 373, `0x80037bf8`). The victim has a longer entrance blend. The lead fighter’s hands follow the turned chest during it. Compare `grabguard-14` with `defendgrab-14`.
- [Action options](../src/engine/actions.c) use separate command width tables at file offsets `0xcee6b` and `0xceeb4` (`0x8002fd40`, `0x80030e70`). See `0x8003095c`, `0x80039b70` and `0x8003dd4c` for timed substitutions and early follow-ups. The charge loop is at `0x8002b1f8`–`0x8002b734`. Meter debits occur at `0x80030d74`.
- Link priority follows the order in which conditions are registered at `0x80030164` and visited at `0x80038a58`. Compare Yuffie's `hhl-16` with Doza's `hhh-7`. A new press can qualify for both an ordinary and a fresh-press follow-up.
- The guarded stance uses the previous facing mask (`0x800339fc`, `0x80033be0`). For a runner, the response calculation at `0x80052ce8` includes the rotation of the root joint. The recovery pose keeps the marked foot planted.
- For low throws and rebounds see `0x80072e8c` and `0x800796ac`. Yoko's charges start testing the lower target on the ground. Stationary stances have their own exclusions at `0x8007f310`. Godhand's timed blast can hurt either fighter.
- See `0x8002ce48` for ducking under a strike, `0x80050ac4` and `0x80050ae8` for separate impact and damage scales on a counter, and `0x80051a44` for stun after contact. Launch and landing use `0x80029184`, `0x80029314` and `0x80031348`. Airborne attack steering and the remaining flight check use `0x80027d38` and `0x8003b7b8`.
- US `EZ00.EXE` scales successive strikes at `0x8004ff48`. It checks for a new string at `0x8004f9d8` using the recovery window from `0x80051284`, then updates the ground and air counters at `0x80032f70`–`0x800331e8`. Compare `string-6` at 1672 with `string-15` at 1694. For the short lift during Godhand's string see `0x8002d214` and `fightstring-2` at 1643. The last part of the flight can trigger a rope rebound at `0x80091918` as in `duckstring-13` at 1687.
- At US tick 1658 in `yuffie-juggle` Yuffie hits Sasuke in midair. His exit turn from `0x4f71` and his entry turn into `0x507d` cancel. [The next flight](../src/engine/duel.c) starts at yaw 1024. Compare `earlyreply-1`, where Tifa's interrupted fall has only an exit turn.
- Both ankles can clear the floor (`0x80032044`) even during a standing reaction. The air flag is saved after contact at `0x80033308`. Airborne hits use a separate damage scale (`0x8004ffb8`), command 20's air launch parameters and a reaction selected by the struck region (`0x800525f8`). See `0x80044814` for the standing reaction above ground. Yoko's tether length uses the horizontal plane at `0x80078ce0`.
- In `runningduck-4`, Inoba uses slot 288, goes to the floor and rolls back to his feet. Compare `antiair-1` with `antiair-11` for different air reactions. Command `1d` changes motion during the tumble, while `91` supplies the landing clip. Both preserve the original launch and the accumulated fall.
- [Power and equipment](../src/engine/duel.c) use the cost table at file offset `0xcedcc`, Jo's alternate actions at `0xd3488` and timing commands from the fighter's bank. See `0x80034acc` for the cost check and `0x80030b64` and `0x8004da18` for weapon changes. [Costume groups](../src/engine/combat.c) correspond to the flags at player offset `0xebc`. The native renderer keeps the detailed mesh even when the original switches to its coarse version. Lee's [staff curves](../src/engine/motion.c) come from US `ALLBIN.BIN` record 454.
- The [equipment contact tables](../src/engine/contact.c) start at file offsets `0xd84a0`, `0xd84ec` and `0xd3d10`. See `0x800546a0` for hit selection, `0x8005138c` for launch speed, `0x800720dc` for missile flight, `0x8007fe58` for projectile contact and `0x80078b08` and `0x80077dac` for Yoko's cord.
- Follow two-shot steering at `0x80070a10`, Godhand and Vincent's volleys at `0x8007255c`, Doza at `0x80073908`, smoke capsule deflection at `0x800768ac` and the charged yo-yo at `0x800776d8`. See `0x8004ec78` for the second contact on a catch and `0x800524ec` for the full-charge catch table.
- The `interrupt-cloud` and `interrupt-lee` cases lose the weapon on the first reaction tick (1578 and 1575 respectively). In `blade-contact`, the punch reaches the sword and both fighters keep full health. See `0x800542a0` for the check that excludes joint 17 from damage while retaining physical separation.

- [Fighter contacts](../src/engine/contact.c) use 20 human or 23 animal volumes at file offsets `0xd838c` and `0xd7f3c`. Strike groups at `0xd3d90` select joints through `0xd3a84` and `0xd3c64`. See `0x800543a4` and `0x800549ec` for contact between ticks. The angle table begins at `0xdde54`.
- [Responses](../src/engine/duel.c) use the directional table at `0xd2874` and weights at `0xd856c`. See `0x80050540`, `0x80051114` and `0x80052ce4` for reactions, `0x8002ec48` and `0x8002f0a8` for recoil and `0x80031040` and `0x80033fd4` for jumps.
- The [movement checks](../tools/check_versus.py) with the `ropes-` prefix circle the ring and turn back into an attack. See `0x80031be8` and `0x80032784` for reduced steering after hitting a rope, and `0x80033a74` for the earlier distance sample used to enter a ready stance. The corner planes at `0x800d9504` and `0x800d9624` give the two ends of The Ring different clearances.
- [Django's solver](../src/engine/rig.c) uses the bind scale and leg, jaw and tail transforms at `0x8004c300`, `0x8004c8e0`, `0x8004cbb8`, `0x8004cdd4` and `0x8006cec0`. The human crouch floor adjustment is at `0x80048b4c`. To exercise a half-turn and recovery into a kick, run `--case django-guard` and inspect Koji at reference ticks 2516–2533.

For an opponent behind the fighter, the [solver](../src/engine/rig.c) uses the previous camera position to choose the turn direction. In US `EZ00.EXE`, see the rear turn at `0x80044eb4` and camera update at `0x8005bab0`. The [native tracking camera](../src/engine/focus.c) starts with nine framing passes on the opening poses (`0x8005cb70`). It frames both players using two height samples and one motion estimate per player, then applies the original fixed-point pitch and movement thresholds. The [widescreen camera](../src/versus/picture.c) is independent. It follows the center of the fight and uses both projected silhouettes to frame the action below the health bars. Replay `--case jumps --mcp-at 2145` for a high Django leap, or `--case mobility --mcp-at 2154` with the two players at opposite ends of The Ring. The comparison ends before rematch and does not establish complete game or hardware equivalence.
