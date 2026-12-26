# From the working game to a standalone port

**The finish line is a native engine that plays the complete game using the player's original data.** It must build, boot, load saves, run a match and return to the menu without the recompiler, translated functions, a guest CPU, console device models or a BIOS. Removing those dependencies must leave the US PlayStation content and the two supported arcade revisions playable. Continue to require the appropriate original media.

OpenEhrgeiz uses the staged approach of [OpenOutwars](https://github.com/CodaLilitari/OpenOutwars/blob/e498b9baf2444e191917f211885a1e94cb1f098d/docs/roadmap.md) and [OpenHellbender](https://github.com/CodaLilitari/OpenHellbender/blob/05782621e072119e5e2e2b6997e374b58e171ec5/docs/roadmap.md). A working game provides a reference while individual systems move into portable source. The v0.6.0 player still translates gameplay locally. Its [portable game code](native-port.md) decodes archives and textures and can light and refine posed fighters during play. An independent program reads the game's asset catalogs without the guest runtime.

## 0. Preserve a playable reference

Keep [the US disc manifest](../data/disc-us.json), [System 12 sets](../data/arcade-eg2.json), [input scripts](../runs), [stock checks](../data/runs-us.json) and [online checks](online.md) reproducible. Keep separate baselines for PlayStation, World EG2 and US EG3. Compare enhancements independently of stock behavior. A high-resolution screenshot alone cannot establish that a match ran correctly.

The PlayStation reference covers the boot handoff, menu movie, saving, fighter selection, Practice, Arcade, Versus, Brand New Quest and two minigames. Extend it through a complete tournament, endings, dungeon transitions, inventory changes, both save slots and repeated returns to the menu. Record original-hardware comparisons when available. A match against the translated program can share its mistakes.

## 1. Map the systems a player encounters

The [library boundary](../data/library-boundary-ez00-us.tsv) and [overlay map](../data/overlays-ez00-us.tsv) establish the current fighter build. The [engine ledger](../data/engine-boundary.tsv) identifies each game routine enabled in portable C, its program, caller adapter and measured test. Count an entry only after it runs in a named check. Keep unentered candidates, aliases and artwork out of coverage estimates.

Next, map how a confirmed character choice becomes fighter, costume and stage record IDs. Trace one stock match from the menu through selection, stage loading, first input, hit, KO and rematch. Record the state and decision at each step, using local inputs and numeric observations. Keep regional rules and PlayStation-only paths explicit.

## 2. Replace one system at a time

| System | Evidence in v0.6.0 | Next acceptance check |
| --- | --- | --- |
| Game data | [Portable directory and PACK views](../src/engine/catalog.h), [DF0B](../src/engine/texture.h), [LZSS](../src/engine/archive.h) and [local geometry index](../src/engine/allbin.h) | Resolve a complete scene from IDs on disc and board media. Match member boundaries, palette and texture data before drawing. |
| Menu, settings and saves | [Launcher handoffs](../launcher/setup_game.py) preserve the title settings and local cards | Replace the menu state transfer with a typed settings model. Round-trip each card in a copy and compare after reopening in the reference. |
| Fighter rendering | [Mesh reader](../src/engine/fighter.h) and [pose processing](../src/engine/pose.h) drive [optional GPU enhancements](fighter-detail.md) during local console fights. The [native viewer](native-fighter.md) solves and draws both Koji costumes from the disc | Extend the [standalone Koji viewer](native-fighter.md) to a second fighter with a different rig. Match both fighters in one camera, including their positions through contact. |
| Fighter | [Scripted matches](../runs/online-p1.txt) and the [offline controller](../launcher/agent.json) provide repeatable inputs | Compare spawn, facing, input buffers, move transitions, collision and hit response frame by frame. Extend through round and score rules. |
| Quest and minigames | Native textures already run in each of these programs | Compare dungeon movement, rooms, drops, inventory, persistence and each minigame's score and return path separately. |
| Arcade | [Board services](../src/arcade/s12_glue.c) and [sound](../src/arcade/c352_quattro.c) bridge two revisions | Move credit, service, selection and game rules out of the board address space. Check both regions and two-player joins. |

Portable code lives under [src/engine](../src/engine). Its input is a typed state or a bounded buffer. Guest addresses, calling conventions and scheduling belong in adapters. For each new default, compare with the original on the same inputs, test the independent implementation with synthetic cases, then repeat the real run using only the replacement for that function. Investigate differences before changing expected results.

## 3. Modernize without losing a way back

Keep keyboard, SDL gamepads, two-player controls, saves, display scaling, sound selection and multiplayer independent of translation. Present original and optional artwork through the same asset interface. Preserve console-exclusive fighters, costumes, movies, arrangements and the separate Quest soundtrack. Test different local display and audio choices between peers. Changes to simulation or geometry need their own compatibility decision.

The [agent interface](windows-launcher.md) should eventually drive the native game through its input and state APIs. Keep the existing offline controls, limited session lifetime and isolation from real saves.

## 4. Run without translated code

The [standalone catalog check](native-port.md#standalone-catalog) is the first executable in this stage. It reads real local media and decodes data. The [native fighter viewer](native-fighter.md) adds the first independent 3D scene. It reads one fighter from disc, solves motion and draws the textured result with its own camera. It has no opponent, stage data or match rules yet.

1. Load a stage and the two selected fighters directly from those catalogs. Draw the scene using the engine's own geometry, animation and camera data.
2. Play one deterministic round from character select through KO and rematch. Verify the same input trace with the reference. Then expand to all matchups, stages and rules.
3. Run the full menus and progression, Quest, saves, movies, both minigames and both arcade revisions. Retest local and online play across Windows and Linux.
4. Build and test a clean distribution without the translator, generated game code, guest state or per-user compiler. Setup must still validate original media, preserve saves and make a repeat launch work offline. Keep the comparison builds available separately for developers.

A native subsystem can ship before the standalone game is ready. Describe exactly which parts still depend on translation in each release.
