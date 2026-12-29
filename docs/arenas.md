# The eleven Native Versus arenas

Choose **PlayStation** or **Enhanced** in the launcher, then **Native Versus**. Highlight **Arena** below Player 2. Use left and right on the keyboard or D-pad to change the live preview. **Enter** or the south face button cycles forward. Pick **Start match**. A rematch keeps your arena. Return to setup to change it.

All eleven choices read the same [US PlayStation disc](../README.md#play-on-windows-or-linux). You can play locally against a friend or the CPU, or watch a CPU exhibition. See [controls and fighter powers](native-versus.md#play-a-match) and the [arena gallery](screenshots/README.md#the-eleven-arenas).

## Try the different heights

- **Roof** · Run toward the utility building and hold Leap as you approach. A charged running jump can put you on its roof. Run back over the edge to drop to the main floor.
- **Colosseum** and **Elevator** · Step off onto the lower walkway. Run back toward the upper floor, hold Leap and keep steering until you clear the lip. The CPU can follow in either direction.
- **Computer** · Jump onto the raised console on the left. A ground-level run stops at its face.

Leap is **Q** or **1** for P1, **Y** or **7** for P2, and the left shoulder button or left trigger on a gamepad. The [input tests](../tests/native_controls.c) put the players on different levels, hand P2 to the CPU, and require it to reach the other fighter and land a hit.

## Choose from the command line

Use the menu number or name. Quote a name with spaces, or use a hyphen or underscore. Names are case-insensitive. `Ring` and `The Ring` also select Dome, the default. The first command lists the arenas without a disc. The second opens the match setup on Hong Kong.

~~~sh
ehrgeiz-fighter --versus --stages
ehrgeiz-fighter --versus --disc US.bin --stage "Hong Kong"
~~~

The [offline MCP server](native-versus.md#offline-test-controls) lists the same choices with `stages`. For example, call `start` with `{"stage":9,"p1":204,"p2":144}` for Koji and Inoba on Elevator. The match report includes `stage`, `stage_number`, the `stage_record` from the US archive and each player's `floor` height.

## US stage data

These are the choices in the US Versus menu. The file columns below are record numbers in the US disc's `ALLBIN.BIN`. The base ID selects the collision file. The loaded variant selects the geometry and the list of collision surfaces **inside** that file. Train and Elevator keep their base ID. The other nine use a separate Versus variant.

| Menu | Arena | Base ID | Variant | Geometry | Collision | Backdrop | Triangles |
| ---: | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | Dome | 3 | 26 | 336 | 540 | 47 | 546 |
| 2 | Roof | 9 | 32 | 341 | 546 | 49 | 494 |
| 3 | Airship | 17 | 40 | 349 | 554 | — | 718 |
| 4 | Hong Kong | 14 | 37 | 346 | 551 | — | 680 |
| 5 | Train | 4 | 4 | 357 | 541 | — | 646 |
| 6 | Colosseum | 7 | 30 | 339 | 544 | 48 | 508 |
| 7 | Dig Site | 16 | 39 | 348 | 553 | — | 545 |
| 8 | Shelter | 12 | 35 | 344 | 549 | — | 480 |
| 9 | Elevator | 15 | 15 | 364 | 552 | — | 643 |
| 10 | Underground | 10 | 33 | 342 | 547 | 50 | 474 |
| 11 | Computer | 5 | 28 | 338 | 542 | — | 548 |

Triangle counts include both halves of each quad, before clipping or hiding the foreground in the selector. A dash means the scene uses no separate tiled background. The menu strings are in the US overlay set (records 531, 533 and 534). All addresses in the following notes refer to **US `EZ00.EXE`** from the [disc manifest](../data/disc-us.json).

- **Selection.** The [stage reader](../src/engine/stage.c) follows the tables at `0x800de29c` and `0x800de2b4`. See `0x80015b84`, `0x80015bc8` and `0x8001ae5c`. The [comparison driver](../tools/check_versus.py) selects the base stage at `0x800f6cac` in the observation process. The [observer](../tools/observe_versus.c) checks the loaded variant at `0x800f448c` before accepting samples.
- **Geometry.** See `0x80062950` and the table at `0x800e5a20`. The [mesh reader](../src/engine/ring.c) reads the TIMs in PACK member 3, resolves each vertex group and splits authored quads. It handles 4-bit and 8-bit materials, additive lights and subtractive shading. See `0x80097ad4` and `0x800ea368` for the separate backdrop records. Each backdrop has one or two pixel strips followed by a shared 256-color palette.
- **Moving parts.** See the dispatch at `0x80058730`. Airship rotates the propeller about its pivot (`0x80058c7c`). Elevator wraps seven moving shaft sections (`0x80058f68`). Train scrolls six tunnel sections, spins wheels and moves the coupled car (`0x80059514`). The [mesh transforms](../src/engine/ring.c) use the match clock, including the opening lead-in. The moving scenery leaves the playable floors in their local coordinate system.
- **Spawns and support.** See `0x80084838` and `0x800e8e80` for each player's initial X, Y, Z and facing. The loader at `0x80084660` uses `0x800e8884` for the file and `0x800e88b4` for the list relative to `0x800f4a30`. The reader accepts rectangular and triangular floors, finite axis-aligned and diagonal walls, and group delimiters. It excludes the out-of-play apron underneath the course.
- **Contact and landing.** The [duel](../src/engine/duel.c) checks the lower and upper ends of the body against the walls and resolves support under the hips. See `0x80053ea4`, `0x80091aa8`, `0x80095400` and `0x800dafe4`. Running off a ledge uses action slots 84–86. For running takeoff, steering, landing and the fractional displacement carried into the next fall, see `0x80026d88`, `0x80027c74`, `0x800281e8`, `0x800284c8`, `0x80028688`, `0x80031018`, `0x80031370` and `0x80036cfc`.
- **Cameras.** The [simulation camera](../src/engine/focus.c) uses the stage angle when choosing turns, head tracking and torso twist. See `0x8005af70`, `0x8005b694`, `0x8005bab0` and the pitch/yaw pair at `0x800fc71e`. The [presentation camera](../src/versus/picture.c) independently frames both fighters for widescreen. It fades foreground rails near the lens. At extreme angles the edge of the authored scenery can be visible.

## Starting the next round

| Hong Kong · knockout | Train · round two |
| --- | --- |
| [![Koji takes the first point against Inoba beside the Hong Kong railing](screenshots/combat-ko.png)](screenshots/combat-ko.png) | [![Koji lands a low kick on Inoba in round two on Train](screenshots/combat-restart.png)](screenshots/combat-restart.png) |

[Replay these two fights](screenshots/README.md#rounds-and-rematches) with Koji and Inoba. The filled diamond marks a round win.

The [v0.8.0 checks](releases/v0.8.0-checks.json) include 28 round transitions for Koji and Inoba. Use `--suite restarts` with the [comparison driver](native-versus.md#compare-against-the-us-player). The `turnover` cases let the clock run out. The `pressure` cases follow the fighters around the walls until Inoba loses the round. The `edge` cases send a Low just in time for the point.

| Replay | Where to look |
| --- | --- |
| `edge-train` | At US ticks 5384 and 5385 the countdown reads 128 both times. Play resumes at 5514. Koji faces 3471 but his opponent is at bearing 3453. |
| `edge-dig-site` | At 5388 the first stance uses the spawn height of 13. Koji’s visible hip is at 1115 while the simulated hip is at 1103. The next pose uses the floor height of 1. |
| `pressure-elevator` | At 3049 Inoba turns from 1536 to 2560 as he hits the wall. The exit turn comes from his fall animation. |
| `pressure-computer` | Inoba lands at 2978 and continues sliding. At 2991 he enters action `4f02` with his hip at (3580, 139, 102). |

Separate memory watches on the US player recorded the round phase at `0x800f6c88` and countdown at `0x800f6c9c`. In the second round on Airship, Hong Kong, Train and Elevator the first stance lasts two ticks. The other seven stages use one. The timing also depends on the fighters. With Tifa and Han on Dome (`finish-11`), vertical blanks 3098 and 3099 both show countdown 128. The first arrives inside the draw and the second at the regular wait. In the Koji and Inoba recording (`finish-14`), 2885 shows 128 and 2886 shows 127. The [knockout trials](native-versus.md#a-knockout-for-every-fighter) also show the repeat on Dome with Cloud and Sephiroth, Lee and Yoko, and Clair and Jo. In `point-15` the idle poses move the hips during Ready, changing Clair’s heading from 3072 to 3073 at 3165. The native player uses measured repeats for the tested Dome outfits and the stage rule above for other arenas. This is a timing approximation for unmeasured combinations. See the [running attacks](native-versus.md#running-attacks-at-the-wall) and the [independent disc replays](native-versus.md#cross-check-with-a-playstation-emulator). For a rematch after the final score, use the [native test controls](native-versus.md#offline-test-controls).

### Repeating a knockout after a rematch

In Native Versus, choose **first to one** and press Accept on the result screen. The fighters and arena stay the same. Both scores reset. Round one always starts with the opening countdown, even on Train where the second round can take an extra tick.

The [MCP test](../tests/test_native_fighter.py) uses the two players’ inputs from each `pressure` recording up to the knockout. On the first attempt and the rematch, Inoba drops from 4 HP to zero at the same offset from the end of Ready. The test also checks both fighters’ visible joint positions and rotations at impact, the stage record and the result 195 ticks later.

| Ticks after Ready | Arenas |
| --- | --- |
| 1,539 | Roof, Airship, Train, Colosseum, Dig Site, Shelter, Computer |
| 1,633 | Dome, Hong Kong, Elevator |
| 1,836 | Underground |

The US recordings continue to round two. The rematch check uses the native result screen and repeats the opening inputs. It does not compare the original game’s menu flow.

## Reproduce a checkpoint

The [v0.8.0 package results](releases/v0.8.0-checks.json) list every stage separately. Both Windows and Linux completed **21,296 CPU matches** each, covering all 44 × 44 outfit pairings on each of the 11 stages. The packages agreed on the totals in each arena, with 29,707,055 ticks, 397,269 hits and 57,641 power starts per system. Keep these separate from the [US comparisons](native-versus.md#combat-comparisons), which replay specific inputs on the two engines.

### Original arena baseline

The [v0.7.0 results](releases/v0.7.0-arenas.json) include two different checks.

- **Match the US game.** The 38 arena cases cover opening positions, edges, drops, jumps, throws and attacks. Both fighters matched over 20,267 ticks and 1,033,617 bound joint transforms. These are part of the [156 scripted comparisons](native-versus.md#compare-against-the-us-player).
- **Play through a match.** On both Windows and Linux, the [native test](../src/versus/main.c) completed 44 × 44 outfit pairings in each arena. Each platform ran 21,296 matches over 33,503,590 ticks. The test checks floor support every tick and samples camera framing every 96 ticks during the fight. It also checks pause, the result, scoring and rematch.

The [reference check](native-versus.md#compare-against-the-us-player) compares both fighters every tick. The examples below print calls for the native MCP client. Tick numbers in the commands are on the US title clock. The resulting native match starts at tick zero after its own warmup.

~~~sh
python3 -B tools/check_versus.py --case vault-roof --mcp-at 1610
python3 -B tools/check_versus.py --case drop-elevator --mcp-at 1598
python3 -B tools/check_versus.py --case throw-airship --mcp-at 1640
~~~

Send each example's `start`, `step` and `pose` calls in order. Use `screenshot` for a view and `stop` before starting another case.

| Case | Native tick | Check |
| --- | ---: | --- |
| `vault-roof` | 185 | P1 stands on the building at floor 2935 while P2 is at 0. |
| `drop-elevator` | 185 | P1 is on the lower walkway at −1706 while P2 is at 0. |
| `throw-airship` | 230 | Both are on floor 341. Koji has Inoba in the paired throw. |

Use `--stage 1` through `--stage 11` with the [native round check](native-versus.md#verify-the-checkpoint) to exercise all 1,936 ordered outfit pairs per arena. The [full recompiled player](../README.md#play-on-windows-or-linux) remains available for the original camera, complete stage behavior, moves, audio and game modes.
