# From the working game to a standalone port

**The finish line is a native engine that plays the complete game using the player's original data.** It must build, boot, load saves, run a match and return to the menu without the recompiler, translated functions, a guest CPU, console device models or a BIOS. That goal covers the US PlayStation content and both supported arcade revisions. Each edition continues to require the appropriate original media.

**Keep the recompilation available to players.** The PlayStation and Enhanced launchers offer **Play (recompiled)** for the full game and **Native Versus** for the independent match. Keep both choices as the port grows. Even when a complete native game is available, players should be able to return to the recompiled version without losing their setup or saves. Preserve separate compatibility checks for each route.

OpenEhrgeiz uses the staged approach of [OpenOutwars](https://github.com/CodaLilitari/OpenOutwars/blob/e498b9baf2444e191917f211885a1e94cb1f098d/docs/roadmap.md) and [OpenHellbender](https://github.com/CodaLilitari/OpenHellbender/blob/05782621e072119e5e2e2b6997e374b58e171ec5/docs/roadmap.md). A working game provides a reference while individual systems move into portable source. The v0.6.0 player still translates gameplay locally. Its [portable game code](native-port.md) decodes archives and textures and can light and refine posed fighters during play. An independent program reads the game's asset catalogs without the guest runtime.

## 0. Preserve a playable reference

Keep [the US disc manifest](../data/disc-us.json), [System 12 sets](../data/arcade-eg2.json), [input scripts](../runs), [stock checks](../data/runs-us.json) and [online checks](online.md) reproducible. Keep separate baselines for PlayStation, World EG2 and US EG3. Compare enhancements independently of stock behavior. A high-resolution screenshot alone cannot establish that a match ran correctly.

The PlayStation reference covers the boot handoff, menu movie, saving, fighter selection, Practice, Arcade, Versus, Brand New Quest and two minigames. Extend it through a complete tournament, endings, dungeon transitions, inventory changes, both save slots and repeated returns to the menu. Record original-hardware comparisons when available. A match against the translated program can share its mistakes.

## 1. Map the systems a player encounters

The [library boundary](../data/library-boundary-ez00-us.tsv) and [overlay map](../data/overlays-ez00-us.tsv) establish the current fighter build. The [engine ledger](../data/engine-boundary.tsv) identifies each game routine enabled in portable C, its program, caller adapter and measured test. Count an entry only after it runs in a named check. Keep unentered candidates, aliases and artwork out of coverage estimates.

Next, map how a confirmed character choice becomes fighter, costume and stage record IDs. Trace one stock match from the menu through selection, stage loading, first input, hit, KO and rematch. Record the state and decision at each step, using local inputs and numeric observations. Keep regional rules and PlayStation-only paths explicit.

## 2. Replace one system at a time

| System | Available in v0.7.0 | Next acceptance check |
| --- | --- | --- |
| Game data | [Portable directory and PACK views](../src/engine/catalog.h), [DF0B](../src/engine/texture.h), [LZSS](../src/engine/archive.h) and [local geometry index](../src/engine/allbin.h) | Resolve a complete scene from IDs on disc and board media. Match member boundaries, palette and texture data before drawing. |
| Menu, settings and saves | [Launcher handoffs](../launcher/setup_game.py) preserve the title settings and local cards | Replace the menu state transfer with a typed settings model. Round-trip each card in a copy and compare after reopening in the reference. |
| Fighter rendering | [Native Versus](native-versus.md) draws all 44 outfits, weapon changes and Jo’s wolf form on all eleven US stages. The [viewer](native-fighter.md) still supports pose inspection. | Keep the 92-field and active joint checks. The [projectile path comparison](native-versus.md#projectile-paths) includes airborne casts, Yoko’s cord and planted mines. Compare effect sprites and camera motion. |
| Arenas | [Disc geometry, moving scenery and collision](arenas.md) run in C. The [tests](../tools/check_versus.py) cover every spawn, perimeter runs, ledge drops, vaults and attacks on different floors. | Check grabs near ledges, camera changes at drops and the original stage effects. Compare the arcade variants separately. |
| Fighter | [Recorded inputs](../tools/check_versus.py) cover all 17 fighters through charged [powers](native-versus.md#fighter-powers), attack strings, counters, directional throws, airborne attacks, breakfalls and wake-ups. The release cases include two KOs. The [native game](../src/versus/play.c) handles [round timing, ties](native-versus.md#round-timing-in-the-development-build) and rematches. | [Dodge attacks](native-versus.md#attacking-from-a-dodge) and [grounded follow-ups](native-versus.md#attacks-on-the-floor) have roster checks. [Check round two](arenas.md#starting-the-next-round) on all eleven stages and replay the same knockout after a rematch. On Dome, all 17 fighters win [2–0](native-versus.md#winning-the-second-point) and [2–1](native-versus.md#deciding-round-three) in separate recordings. [Throws near the ropes](native-versus.md#grabs-from-the-side-and-behind) cover both sides and the rear for each human attacker, including Koji’s linked holds. [Front throws](native-versus.md#choosing-a-front-throw) cover button priority and the switch to a rear hold. [Guard timing](native-versus.md#ducking-a-grab) covers crouching and standing up during a grab. [Strike interruptions](native-versus.md#interrupting-a-grab) include the last tick for a punch and a one-tick escape with Low. The [native rematch test](arenas.md#repeating-a-knockout-after-a-rematch) repeats a knockout on all eleven stages. Compare the original result screen and return to play. |
| Quest and minigames | Native textures already run in each of these programs | Compare dungeon movement, rooms, drops, inventory, persistence and each minigame's score and return path separately. |
| Arcade | [Board services](../src/arcade/s12_glue.c) and [sound](../src/arcade/c352_quattro.c) bridge two revisions | Move credit, service, selection and game rules out of the board address space. Check both regions and two-player joins. |

Portable code lives under [src/engine](../src/engine). Its input is a typed state or a bounded buffer. Guest addresses, calling conventions and scheduling belong in adapters. For each new default, compare with the original on the same inputs, test the independent implementation with synthetic cases, then repeat the real run using only the replacement for that function. Investigate differences before changing expected results.

## 3. Modernize without losing a way back

Keep keyboard, SDL gamepads, two-player controls, saves, display scaling, sound selection and multiplayer independent of translation. Present original and optional artwork through the same asset interface. Preserve console-exclusive fighters, costumes, movies, arrangements and the separate Quest soundtrack. Test different local display and audio choices between peers. Changes to simulation or geometry need their own compatibility decision.

The [native agent interface](native-versus.md#offline-test-controls) drives the same match and renderer as offline replays. The [full-game agent](windows-launcher.md#local-mcp-control) retains its presets. Keep both interfaces local, opt-in and isolated from real saves.

## 4. Run without translated code

The [standalone catalog check](native-port.md#standalone-catalog) reads local media. The [native fighter viewer](native-fighter.md) added the first independent 3D scene in v0.6.0. In v0.7.0, [Native Versus](native-versus.md) now plays a local match without the toolkit, including both fighters, stage, input, collision, timer and rematch. The four complete editions still require translation.

1. **Working in all eleven US arenas with 17 fighters and 44 outfits.** Load the stage and both selected fighters directly from disc and render the scene with the engine's own camera.
2. **In progress.** The [comparison](native-versus.md#compare-against-the-us-player) follows a knockout into the next round on each stage. On Dome the [full rematch checks](native-versus.md#comparing-full-rematches) cover 2–0 and 2–1 wins for the roster. Test late-round specials, throws, ties and different win targets in other arenas.
3. Run the full menus and progression, Quest, saves, movies, both minigames and both arcade revisions. Retest local and online play across Windows and Linux.
4. Build and test a clean distribution without the translator, generated game code, guest state or per-user compiler. Setup must still validate original media, preserve saves and make a repeat launch work offline. Continue shipping and testing the full recompiled game as an option alongside the native build. Keep developer instrumentation separate from both.

A native subsystem can ship before the standalone game is ready. Describe exactly which parts still depend on translation in each release.
