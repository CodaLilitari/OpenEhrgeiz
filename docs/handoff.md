# Handoff, December 2026

## Pick up here (29 December 2026)

**v0.8.0** · [Native Versus](native-versus.md) plays all 17 US fighters in 44 costumes through selection, a match in any of the [eleven US arenas](arenas.md) and rematch without translation. Keep **Play (recompiled)** available for the full game. The shorter **Enhanced** label preserves the existing settings. [Recomp tracker](../.recomp.json) · [Launcher and match captures](screenshots/README.md#native-versus)

The [combat gallery](screenshots/README.md#native-combat) pairs 14 game frames with their button inputs. Start with `cuthigh-11` and `laterhigh-11`. One tick changes Han’s punch into a throw for Tifa. Use the [package checks](releases/v0.8.0-checks.json) to distinguish the US recordings, independent disc boots, complete rematches and native CPU runs. Keep the original v0.7.0 baseline intact.

Reproduce the [reference cases](../tools/check_versus.py) before extending combat. Check all 92 fields and the joints bound to the active mesh on each tick. Use the [native MCP adapter](native-versus.md#offline-test-controls) to inspect individual poses. Try `--case power-9 --mcp-at 1620` for Jo’s wolf form, `--case power-10 --mcp-at 1620` for Cloud’s sword, `--case django-rebound --mcp-at 1625` for the rebound at the ropes and `--case grab-4 --mcp-at 1594` for a clinch.

For a [disc-only emulator comparison](native-versus.md#cross-check-with-a-playstation-emulator), use `tools/check_redux.py`. Test `jo-inoba` for the elbow catch or `godhand-sasuke` for a throw where the victim stays airborne after the lead lets go. The fresh-card routes cover eleven fighters. Keep the locked selections in the separate recomp comparison. Four cases cover Doza’s directional jump at tick 1515, Yoko catching Lee at 1592, Godhand’s Leap + Low and Lee’s jumping kick. `earlyreply-2` and `reply-2` shift a single High by one tick. Check Doza's health at 1588. Try `turnguard-7` for Guard during a locked turn and `guardroll-8` for Yoko's double tap with Guard already held. Use `lowcast-8` to check the visible yo-yo and Lee’s hip independently at 1773. Use `spring-7` for Doza’s jumping Low on the ground. For a midair interruption, inspect `--case yuffie-juggle --mcp-at 1659`. Sasuke's next motion starts at yaw 1024. For the longer Elevator replay, use `--case elevator-vincent --mcp-at 2340` with `tools/check_versus.py` and send both `step` calls. The native `post` vector places the visible pose. The US observer records the difference between the simulation anchor and the animation origin. On the catch tick the two offsets differ.

Run `--suite victories` for [first-to-two matches](native-versus.md#winning-the-second-point) on Dome. At `victory-10` tick 3392 Sephiroth has zero HP. Check the verdict one tick later and the point on the next tick. Use `victory-2` for a P2 win. The separate score records leave the v0.7.0 pose hashes intact.

Use `--suite deciders` for a [1–1 start to round three](native-versus.md#deciding-round-three). In `decider-10` check both scores and the full clock at 3887 and 3888. The match changes from Ready to live play on the second tick. Try `decider-2` to check the P2 result.

Use `--suite grabdefense` to [check Guard timing](native-versus.md#ducking-a-grab) on both controllers. Compare `lowering-1` and `rising-1` at 1561 with `combat`. Tifa crosses the crouch threshold in opposite directions. Han must miss both grabs.

Compare `cuthigh-11` and `laterhigh-11` at 1570 for the [five-tick interruption](native-versus.md#interrupting-a-grab). Use `--suite grabcounters` for the roster. In `kickgap-11`, Han’s Low avoids contact at 1570. Pressing Low one tick earlier or later gets him thrown.

For [front throws](native-versus.md#choosing-a-front-throw), run `clasp`, `variants` and `pivot` with `--suite`. Stop a replay of `grab-11` with `"until":"throw"` and check `combat.throw_options` at frame 201. In `clasplow-14`, compare the follower’s right wrist at 1647 and 1648. The lead stays in `6c61` across that change. For the three different outcomes of a Low press one tick apart, try `claspearly-11`, `clasplow-11` and `clasplate-11`.

For [catches at the ropes](native-versus.md#grabs-from-the-side-and-behind), run `ropes`, `grips`, `angles` and `rearchain` with `--suite`, one at a time. At US tick 1614 in `ropethrow-2`, inspect bones 38 and 44 on P2. Compare `edgehigh-14` and `latehigh-14` at 1641 before changing input timing. In `gripsidelow-14` the receiver repeats the last pose of the catch before the thrower triggers the fall. Check `elbow-4` at 1614 before changing the joint calculation. When the arm folds, the outer rows of bone 35 vanish for a tick. Use `koji-rear-limit` and `koji-rear-late` for the last accepted Guard press and the first missed one.

To reproduce a height change, follow the [arena checkpoints](arenas.md#reproduce-a-checkpoint). Check the loaded variant and opening tick before comparing poses. Train and Elevator keep their base IDs. The moving parts use a clock that includes the 129-tick lead-in. Keep the stage surfaces separate from visual transforms. The full roster test needs a separate `--check` for each arena.

Start with the [combat comparisons](native-versus.md#combat-comparisons). Omit `--suite` for all 4,245 v0.8.0 recordings. Use `--suite baseline` for the first 156. Run `--native-only` with your US disc to check saved fighter and [projectile](native-versus.md#projectile-paths) results. Repeat a failing case against the separate US player before updating a checksum. The roster sweeps cover all 17 fighters, including moves that differ by stance and timing. The separate `matches` suite uses fixed inputs for specific pairs. Try `--case grabup-14` for a shove into the ropes, `--case wakepower-1` for a returning missile and `--case doublepower-11` for a shot along the wall.

To inspect the first change without guessing its frame, set `until` on the [step request](native-versus.md#offline-test-controls). In `grab-4`, `damage` stops on tick 260. Call `combat` after a replay to inspect the input window, pending attacks and every occupied projectile slot. Start with `slipm1-3` at tick 1513 for a running attack or `drivestep-8` at tick 1628 for the cord hitting a wall. Airborne casts, smoke, Yoko’s cord and planted mines are part of the projectile checks. In `forwardpower-2`, press P2 Guard at tick 1650 to detonate a mine early.

The `interrupt`, `repeat` and `pace` suites test changing form under pressure, repeated casts and movement while armed. Check `stackguard-4` for the throw, landing damage and `floor_lock` countdown and `pacediag-15` for Clair's head and torso turn. Use the `focus` field of `combat` to reproduce the tracking eye at the side of the Dome.

The [round checks](native-versus.md#round-timing) use Koji and Inoba (204 and 144). Repeat the [arena checks](arenas.md#starting-the-next-round) with `--suite restarts`. The clock counts down from 3,840. Check the hit, verdict and point on separate ticks. For a single-round draw use `start` with `{"wins":1}` and step 4,036 ticks with both pads released. A 2–1 win after a tied round has different `winner` and `match_winner` values. Use `rematch` at the result, step 128 ticks with no buttons held, then repeat the input to compare the first fight with the second.

Use `--suite chase` to test [running attacks at the ropes](native-versus.md#running-attacks-at-the-wall). For a disc check with fresh cards, run `check_redux.py` with `--case finish-11 --case finish-2 --case point-13 --case point-3`. All four continue into round two. The fresh US roster [does not include Koji or Django](disc-notes.md). For those cases use the recompiled observer.

Use `--suite points` for the [other eleven knockout wins](native-versus.md#a-knockout-for-every-fighter). In `point-13`, compare Cloud’s `rear_damage` of 34 at tick 2195 with 44 at 2242. Watch Jo in `point-9` take the held Back branch at 1894 and turn into her next Low at 1915.

Use `--suite combos` for the roster’s longer strings and counter timing. Use `--suite rounds` for late hits, controls during the verdict and both pads held through Ready. Compare `bell-last` with `bell-late` at 5264 for identical health and different points. Use `--suite turns` for guarded sidesteps, rolls, reversals and braking. Use `--suite ground` for hits on downed opponents and `--suite holds` for [Koji’s follow-ups](native-versus.md#attacks-on-the-floor). Check `lowcast-14` at 2252 and 2253 for the one-tick difference between the two clips. Use `--suite dodges` for [attacks during a sidestep or roll](native-versus.md#attacking-from-a-dodge). Replay `quickhigh-7` and `rollrun-8` [from the disc](native-versus.md#cross-check-with-a-playstation-emulator) as well. `grab-11` and `spring-11` exercise the Tifa vs Han menu route and compare the throw and grounded hit. Keep the US reference build separate from the native executable.

### On the main branch since v0.8.0: the launcher's window

Red found these on 29 December, on the way from [OpenTerasKasi v0.4.1](https://github.com/CodaLilitari/OpenTerasKasi/releases/tag/v0.4.1), whose [launcher](../launcher/Launcher.cs) has the same code. **v0.8.0 does not have the repairs.** Neither the games nor the native player are touched.

1. **The Windows launcher opens off the middle.** Asking for the display's scale creates its window at 300 × 300, and Windows centers that. At its real size it lies 274 pixels too far right and 147 too low, at larger scales more. On a 1920 × 1080 screen at 150 %, **Play** is below the edge. Dragging the window up by its banner helps. Buttons also take a click now when another window comes on top while they are pressed, which is how programs that control the screen in the background send it.
2. **Setup asks for too little space:** 698 MB, the size of the disc copy. Building the six players beside it takes up to 40.8 MB more, measured with v0.8.0's setup on Linux. In between, it ends with a failed build. It now asks for 752 MB and says how much is free.
3. **Native fighter** and **Files and options** had no top edge. The line of text above them was a pixel or two too tall.
4. **The Windows previews had 38 holes** beside the logo, white dots on a light page. The pictures in [screenshots/](screenshots) still have them.

**How it was checked:**

- **On a Windows desktop of GitHub's,** v0.8.0's launcher and this one, at 1024 × 768 and 100 % and at 1920 × 1080 and 150 % ([run](https://github.com/CodaLilitari/OpenTerasKasi/actions/runs/52508184032)). The old window is 274 × 147 and 486 × 296 pixels off the middle, the new one is not. All four editions, their files and options, the controls, online play and the log were opened by mouse, with stand-ins for the installed files. The page that offers an update was not.
- **Under Wine,** both at nine sizes from 1024 × 768 at 100 % to 4096 × 2160 at 300 %. On those pages, no control covers the edge of another any more, at six scales from 100 to 300 %.
- **By the [Packages workflow](../.github/workflows/packages.yml)** ([run](https://github.com/CodaLilitari/OpenEhrgeiz/actions/runs/52508172504)), which built both packages from these changes and tried them on Windows and six Linux systems. The [setup tests](../tests/test_launcher_setup.py) cover the space.
- **Not done:** the [release checks](releasing.md#local-release-checks) with the disc and the archives. The next release needs them.

The toolkit's package check [measures the window](https://github.com/CodaLilitari/psyq-recomp/blob/25f22e03cb1f76b9b4390351000e684125797c10/tests/check_package.py) by itself since that OpenTerasKasi release. It comes with the next pin. Between today's pin and that one, the toolkit also changed [how it draws](https://github.com/CodaLilitari/psyq-recomp/blob/25f22e03cb1f76b9b4390351000e684125797c10/docs/handoff.md#the-picture), so moving on means looking at every reference frame and recording it again. **F1** also goes up to 8× with it, where it stops at 6× now.

### Latest release

[v0.8.0 release notes](releases/v0.8.0.md) · [Downloads and setup](../README.md#play-on-windows-or-linux) · [Tested packages](releases/v0.8.0.sha256) · [Previous arena release](releases/v0.7.0.md)

### Earlier releases

**v0.6.0** adds [Native fighter](native-fighter.md) to both [Windows](windows-launcher.md) and [Linux](linux-launcher.md). The four full games remain available. See the [release notes](releases/v0.6.0.md), [package hashes](releases/v0.6.0.sha256), [checks](releases/v0.6.0-checks.json) and [screenshots](screenshots/README.md).

- The [viewer build](../tools/build_viewer.py) runs independently. See the [motion reader](../src/engine/motion.c), [solver](../src/engine/rig.c) and [playback](../src/viewer/player.c). The [reference test](../tools/check_fighter.py) compares two Koji outfits. Keep reference observations separate from the viewer.
- The [toolkit pin](https://github.com/CodaLilitari/psyq-recomp/tree/9768e420671e3415d8ab076cc3177f7234740beb) adds standalone SDL3 programs to the package builders. Follow the [release checks](releasing.md) with private media and test saves outside the checkout.
- The [ledger](../data/engine-boundary.tsv) covers live replacements in the translated players. Track independent programs separately in the [roadmap](roadmap.md).

### v0.5.0 checkpoint

**v0.5.0** ships the US PlayStation game, Enhanced PSX, Arcade World EG2 and Arcade US EG3 in each download. The [Windows](windows-launcher.md) and [Linux](linux-launcher.md) guides cover one-time setup. See [release notes](releases/v0.5.0.md), [package hashes](releases/v0.5.0.sha256), [verification results](releases/v0.5.0-checks.json) and [fighter comparisons](screenshots/README.md#fighter-comparisons).

- **Program loader.** [psyq-recomp Preview 6](https://github.com/CodaLilitari/psyq-recomp/tree/fcb83a3f6cc93c8d03835e9299795683ac83485f) adds optional [GPU presentation callbacks](https://github.com/CodaLilitari/psyq-recomp/blob/v0.1.0-preview.6/docs/presentation.md) to the same toolkit that supports `--target system12`. The [board adapter](../src/arcade/s12_glue.c) handles game I/O. Rebuild older source players with this pin before testing the new options.
- **Setup.** Keep verified media, generated programs and packs in the user data directory. [Pack revision 5](../tools/edition_setup.py) rebuilds from cached media on upgrade. [Staging](../tools/arcade_cache.py) protects a working setup on import failure. The source GUI uses its own cache. Test the disc alone, then add World. Both slots on the v0.4.0 save cards and all eight existing preferences survived that upgrade on both hosts.
- **Local fights.** [Fighter detail and Smooth fighters](fighter-detail.md) start off and are independent. The [builder](../tools/build_fighter_detail.py) covers 14 outfits. The [bridge](../src/fighter_bridge.c) matches each side independently before passing the pose to [portable C](../src/engine/pose.c). Preserve the original rendering on uncertain matches. Include Yuffie, regular versus third costumes, both sides and a moving Koji in regression checks. Compare identical poses on the same GPU and driver.
- **Audio and online.** Keep console arrangements by default. The [audio pack](arcade-assets.md) is separate from live board playback. [Online](online.md) keeps the original console geometry, omits fighter adjustments and distinguishes World from US. The packaged tests covered direct and relay play locally. Physical controllers, listening quality and public Internet conditions still need testing.
- **Agent integration.** Keep interactive options out of the [offline presets](../launcher/agent.json). All 13 were checked on both hosts. CPU captures cannot verify GPU lighting, smoothing or audio quality.
- **Port direction.** The [roadmap](roadmap.md) and [native port notes](native-port.md) separate the live replacements from the translated game. Follow a verified selection through [catalog lookup](../src/engine/catalog.c), then read bind poses and animation data independently. Compare transformed positions against observed poses before taking over an entire fighter. Keep the [engine ledger](../data/engine-boundary.tsv) current.

Earlier entries below describe their own commits. Their pins, counts, target names and to-do lists are historical. Use the release checks above for current behavior.

## Vespera’s arcade integration (25 December 2026)

Vespera (Antigravity, Google DeepMind) landed opt-in clean-room Namco System 12 *Ehrgeiz* arcade integration across both `psyq-recomp` and `OpenEhrgeiz`, covering all four paths documented in [arcade-assets.md](arcade-assets.md) with matching stock PlayStation reference runs.

### Toolkit pin & System 12 runtime extensions (`psyq-recomp` at `ef93d35`)

- **`--vram-2mb` (CXD8654Q `1024×1024` 2 MB VRAM):** `psx_gpu_set_vram_2mb`, `psx_gpu_vram_2mb`, `psx_gpu_vram_bytes` across `gpu.c`, `libgpu_direct.c`, `gpu_hw.c`, and rebuilt SPIR-V + DXIL shaders (`prim.vert`, `prim.frag`, `present.frag`, `gpu_hw_shaders.h`). Honors `tpage` bit 11 (`+512`) and 10-bit CLUT Y (`(clut>>6)&1023`, keeping bit 15 in `gpu_hw.c` HD texpack hashing). `gpu_hw.c` supports thread-safe late `512 → 1024` upgrades when `psx_game_init()` enables 2 MB VRAM after `psx_gpu_hw_create()` (preserving both Frame-0 `--vram-in` uploads and mid-run 1st-MB VRAM).
- **`--ram-4mb` (4 MB EDO DRAM):** `psx_ram[PSX_RAM_MAX_SIZE]` + `psx_ram_mask` (`0x1FFFFF` default / `0x3FFFFF` enabled) + `psx_memory_set_ram_4mb` across `psx.h`, `memory.c`, `cpu.c`, `dma.c`, `gpu.c`, `net.c`, `runner.h`, `agent.h`, `headless.c`, `play.c`.
- **`--audio-pack DIR`, `--dump-audio DIR`, `F7` BGM toggle:** zero-dependency clean-room RIFF PCM 16-bit WAV loader & streaming hooks in `runtime/audio_pack.{h,c}` wired into `spu.c`/`libspu.c` (`vag_<16-hex>[_r<psx_rate>].wav` canonical 64-bit FNV-1a + `SpuWrite` fallback) and `libcd_direct.c` (`xa_<start_lba>_f<file>_c<chan>.wav` → `xa_<file_lba>_...` → `xa_f<file>_c<chan>.wav` with seamless live `F7` toggle). Build scripts (`build_headless.py`, `build_play.py`, `build_arcade_target.py`, `tests/test_emit.py`) now include `audio_pack.c`.
- **Generic hooks:** `psx_disc_set_sector_hook` (`devices.h`/`cdrom.c`) for virtual Mode 2 disc sectors, and `psx_ext_bus_read` / `psx_ext_bus_write` (`devices.h`/`memory.c`) for non-retail board MMIO and ROM windows (`0x1F000000..0x1FFFFFFF`) without shadowing `0xFFFE0130` cache control.
- **Toolkit tests:** `268 / 268` passing (including `test_clean_room.py`, `test_gpu_hw.py`, and `tests/test_system12_extensions.py`).

### OpenEhrgeiz Stage 1–3 additions

- **Clean-room ROM manifest & unpacker:** [data/arcade-eg2.json](../data/arcade-eg2.json) + [tools/arcade_rom.py](../tools/arcade_rom.py) (stdlib-only verification/unpack of user-supplied `ehrgeiz.zip` World `EG2/VER.A` and optional `ehrgeizua.zip` US `EG3/VER.A`).
- **Paths (a)+(b)+(c) PSX Enhancement Builders & Runtime Bridge:**
  - [tools/build_arcade_texpack.py](../tools/build_arcade_texpack.py): `224/230` (`97.4%`) fighter V1 tiles + 4 4bpp→8bpp TIMs (`227` PNGs; `222/230` PSX-only fallback).
  - [src/arcade/c352_quattro.h](../src/arcade/c352_quattro.h) / [src/arcade/c352_quattro.c](../src/arcade/c352_quattro.c) + [tools/build_arcade_audio.py](../tools/build_arcade_audio.py): clean-room 32-voice C352 + `120 Hz` Quattro Ver 2.05 synth (`-Wall -Wextra -Wpedantic -Werror` clean under both `gcc` and `clang`), producing 40 `44.1 kHz` stereo Arcade BGM WAVs and 131 uncompressed `16.5/22.8 kHz` SFX/voice WAVs.
  - [tools/build_arcade_allbin.py](../tools/build_arcade_allbin.py), [src/arcade_assets.h](../src/arcade_assets.h) / [src/arcade_assets.c](../src/arcade_assets.c), and 4 zero-drift `EZ00` hooks (`0x8001b7bc`, `0x8001b7f0`, `0x8001e328`, `0x8005efcc` in [config/ez00.json](../config/ez00.json) / [src/ez00/psyq_glue.c](../src/ez00/psyq_glue.c)): non-destructive `arcade-allbin.bin` + `"EZAT"` `arcade-allbin.toc` (`35` overrides: 11 restored stages `+42` submeshes / `+2,027` polys, 24 `Ch01..Ch12` fighter packs `+27.9%` body polys + 2nd-MB 256-color atlases), with `0x80012ca8` stage mesh buffer expansion and strict US `EZ00.EXE` TOC signature guard.
  - [tools/setup_arcade.py](../tools/setup_arcade.py), [tools/launch.py](../tools/launch.py) (accepting 1 MB or 2 MB `vram_out` under `--vram-2mb` or `--option arcade_assets=...`), and [tools/gui.py](../tools/gui.py) (desktop Tk + `--web` UI for both PSX Arcade Enhancements and Native Arcade mode, with online-safe flag suppression for PSX netplay).
- **Path (d) Native System 12 `arcade` Target:** [config/arcade.json](../config/arcade.json), [src/arcade/s12_glue.c](../src/arcade/s12_glue.c), [tools/build_arcade_target.py](../tools/build_arcade_target.py), and `runs/arcade-*.txt`. Recompiles `mainrom` (`2,634` funcs, `36` PSY-Q overrides, `12` switches) to native `512×480i` 60 fps with live per-vblank `44.1 kHz` C352/Quattro audio, deterministic H8/3002 SRAM/RTC/JAMMA/coin model, Vulkan/D3D12 HD scaling, and 2P online netplay (`EG2/VER.A` and `EG3/VER.A`). Packaged cleanly in `tools/package_windows.py` (`"arcade"` source list).

### Stage 1–3 Verification State

- **Stock PSX regressions:** `tools/check_runs.py` passes **11 / 11** US `SLUS-00809` runs **100% bit-identically**.
- **PSX + Full Arcade packs:** verified live on CPU & SDL3 Vulkan (`2x` / `4x`, even without `--vram-2mb`): Godhand vs. Inoba (`+21.5%`–`+24.3%` polys, `13,026`–`83,288` HD triangle hits, C352 BGM + announcer/SFX), simultaneous P1+P2 2nd-MB ROBTEX (Lee Shuwen vs. Inoba), **Sephiroth (untouched 1st-MB) vs. upgraded 2nd-MB Arcade Cloud** on restored Stage 3 (`+10.2%` polys), and **Brand New Quest (`RPG00.EXE`)** bit-identical against `data/runs-us.json` (`0` pack hits).
- **Native System 12 `arcade` target:** verified `EG2/VER.A` and `EG3/VER.A` (`476,699` / `476,693` polys in 2,580-frame 1P fight), SDL3 Vulkan `2x` (`1024×960`, zero extra CLI flags), live `43.13s` C352/Quattro gameplay WAV, and 2-process UDP lockstep online netplay (`2,750` frames, `91 / 91` state checks, `desync none`, byte-identical `512×480` frames).
- **Clean-room status:** zero retail bytes, ROMs, generated C, or binaries tracked in either repository.

## PlayStation and Linux work (22 December 2026)

Red reviewed v0.3.0 by playing it, fixed what stopped or went wrong, moved all six programs to the current toolkit and made a Linux package. **v0.3.1 is the release with all of it,** and the first that [GitHub builds](releasing.md).

### Faults in v0.3.0, fixed in v0.3.1

1. **Practice mode stopped the game** as the fight loaded (`call to 8001b218`). Only the Practice overlay (`ovl531`) uses that function, and the recompiler did not look there. It now [analyses overlays and main program together](https://github.com/CodaLilitari/psyq-recomp/blob/main/docs/architecture.md#4-what-exists). Pinned as `ez00-practice-2460`.
2. **Shots stopped the game** in Hong Kong, the Colosseum, the Elevator and the Underground. The game's own code overflows an `add` there ([disc notes](disc-notes.md#the-six-executables)). [ehrgeiz_game.c](../src/ehrgeiz_game.c) lets it wrap.
3. **Saves did not finish, and none were found to load.** The game looks for its file through the kernel's device table, which the toolkit did not have. Pinned as `top00-save-1500`, card image included. Every try left a temporary file on the card, and with one there the game calls its data corrupted and will not save, as it would on a console. The launchers now delete it before play (`drop_unfinished_save` in [launch.py](../tools/launch.py), [tests](../tests/test_unfinished_save.py)).
4. **The fighter had no settings when started on its own**, as online play, the source GUI and the MCP adapter do. Matches were single sets of 20 seconds. [launch.py](../tools/launch.py) and the launcher now run the title program unseen for five frames to get them (`title_state`).
5. **Many sound effects in fights played at a bent pitch.** Our glue sent `SpuSetReverbVoice` to the pitch modulation register, so one voice changed the pitch of the next.
6. **The renderer could stop** in the five larger programs. The code that blends poses keeps its return address in a register, and the recompiler had no answer for a return through that. Four functions it calls were listed as jump table targets instead ([disc notes](disc-notes.md#the-six-executables)). Found by reading the code. We never saw it happen in play.
7. **One datagram could stop the relay server.** A packet from source port 0 raised an error in [lobby_server.py](../tools/lobby_server.py). It is now ignored ([test](../tests/test_check_online.py)).

### On the v0.3.1 toolkit

- **The pin is [`90fa384`](https://github.com/CodaLilitari/psyq-recomp/tree/90fa3841c9a35a9e31217f1f7034e8a5f2b3d90b).** Its recompiler also translates functions that nothing in a program refers to, in case a data file names one ([why](https://github.com/CodaLilitari/psyq-recomp/blob/90fa3841c9a35a9e31217f1f7034e8a5f2b3d90b/docs/handoff.md#functions-the-recompiler-missed)). That adds 1,373 functions across the six programs, 10,377 in all. Searching the disc's data files for their addresses found only chance matches in packed data, so this guards against a stop and fixes none we know of. The recorded runs came out the same, cycle for cycle. It also stops finding deleted memory card files, which the BIOS leaves out.
- **All eight device models are off.** The interrupt controller and the timers followed the other six. The glue in `src/<target>/psyq_glue.c` now names libetc's eleven functions, the five root counter functions and `CdRead`, `CdReadSync` and `SpuSetReverbVoice` at their right addresses. 94 library functions are native in each larger program, 100 in `EZ00.EXE` and 26 in the boot program.
- **Two functions needed code of their own.** [sequencer.c](../src/sequencer.c) does what `SsInit` does last, which writes sound registers directly. `pad_vblank_pending` answers for a test inside the pad driver that reads the interrupt mask.
- **The pin had to leave v0.3.0's toolkit for another reason.** The toolkit of v0.3.0 contained [library code translated from a game](https://github.com/CodaLilitari/psyq-recomp/blob/main/docs/handoff.md#library-code-taken-out). It is out of the toolkit's `main`, but still in the source bundled with the v0.3.0 download.
- **Every library call was compared with the original**, in every program that has it. [probes/](../probes/README.md) has the scripts and the differences that remain.
- **The references were recorded again**, after looking at each frame. The movie, the menu, the VS fight and the dungeon are the same picture as before. The others differ by a moment or by what the game draws at random, because native calls take different time.
- **A release packages every file in `src/`.** The list used to be typed by hand and would have missed `sequencer.c` ([test](../tests/test_packages.py)).

### Checked

- **Recorded runs:** `python -B tools/check_runs.py`, all eleven, on Linux with gcc.
- **Both packages,** as GitHub built them: [Release v0.3.1](#release-v031-for-windows-and-linux).
- **Online:** [direct and through the relay](online.md#end-to-end-verification-21-december-2026), 52 of 52 state comparisons each, no desyncs. A Windows and a Linux player [agree just as well](online.md#windows-against-linux).
- **Library calls:** compared with the originals, program by program, the movie functions also with 1,000 made-up movies each ([probes/](../probes/README.md)).
- **Played by script, no stops:** random fights with all 17 fighters, in all eleven arenas; Arcade with Godhand to the end, after which Koji Masuda is open, as [the game's rules](disc-notes.md#the-six-executables) say; both minigames to their end; two random quests of about 19,000 frames; saving, saving over it, loading, and a cold start that carries changed settings into the fighter. The other five locked fighters were opened by setting the word that records Arcade wins, in a private build.
- **With no button pressed:** the opening movie plays to its end and leads to the menu, and the title program and the fighter hand over to each other for one demo fight after another. We watched six changes of program.
- **Rendering:** at 1x the player window's renderer draws all ten recorded scenes like the software renderer, within 0.7 of 255 levels on average. At 4x they are the same scenes with finer edges. This was a Vulkan driver without a graphics card.
- **Not checked:** the game on a real Windows PC; graphics cards, sound output and controllers on either system; two PCs over the internet; the quest beyond its first floors.

### Next steps recorded on 22 December

1. **One window for all six programs.** Every change of program, such as leaving the title for a fight, closes the window and opens another, and fullscreen is lost. Linking the programs into one player, or handing the window over, would fix that. `LoadAndExecute` and the VRAM handoff can stay as they are.
2. **Higher resolution and widescreen.** All five larger programs draw 480 lines interlaced, which the toolkit's GPU renderer has not been tuned for.
3. **The quest.** Random play only wanders the first floors. Deeper floors, the town and the quest's own save (`RPG00.EXE` has the same `BASLUS-00809`) are untested.
4. **Real hardware.** Physical controllers, and a match between two PCs over the internet.
5. **The next toolkit version** opens the player's window as large as suits the screen, instead of 960 × 720. When moving the pin, give the player `--title OpenEhrgeiz` in `player_command` of [setup_game.py](../launcher/setup_game.py), or its window is still called "psyq-recomp play".

## Release v0.3.1, for Windows and Linux

The guides for [Windows](windows-launcher.md) and [Linux](linux-launcher.md) cover setup, updates, troubleshooting and the offline MCP interface, and [Making a release](releasing.md) the steps. Keep the [agent presets](../launcher/agent.json), [run manifest](../data/runs-us.json) and [packaged input scripts](../tools/package_windows.py) in sync. Repeat the disc tests after any change to the runtime or game glue. The [setup tests](../tests/test_launcher_setup.py) and [disc tests](../tests/test_launcher_disc.py) use synthetic fixtures.

**How it was built.** GitHub built both packages in [one run](https://github.com/CodaLilitari/OpenEhrgeiz/actions/runs/51025362579) of the [Packages workflow](../.github/workflows/packages.yml): the ZIP on Windows, with its launcher, and the tar.gz on Ubuntu 22.04. [v0.3.1.sha256](releases/v0.3.1.sha256) has their hashes. The run also tried both without a disc, with a small PlayStation program of our own: on Windows, Ubuntu 22.04 and 26.04, Debian 12, Fedora, Arch Linux and openSUSE Tumbleweed. That program was drawn through Direct3D 12 on Windows and through Vulkan on Ubuntu 26.04, by drivers that need no graphics card.

**How it was checked,** with those two files and the real disc:

- **Linux:** one-time setup on Ubuntu 22.04 and 24.04, which gave the same players on both; `--verify-reference`; the [recorded runs](../tools/check_runs.py) on the installed players, cycle counts and saved card included; every MCP preset; an update to the published release. An earlier build of the same launcher was also operated in X11 and Wayland sessions, and started the game up to the mode select screen, drawn by Mesa's software Vulkan.
- **Windows, under Wine:** one-time setup; an update of a v0.3.0 installation, without the disc and with its saves kept; `--verify-reference`; the same recorded runs; every MCP preset. The updater in v0.3.0 finds and installs the published ZIP.
- **Online:** [a Windows against a Linux player](online.md#windows-against-linux), each as host once, direct and through a relay.

The window of the Windows launcher is that of v0.3.0, without the faint line that was beside its logo.

## Windows release v0.3.0 (19 December 2026)

The release bundled the toolkit at [v0.1.0-preview.2](https://github.com/CodaLilitari/psyq-recomp/releases/tag/v0.1.0-preview.2).

The December 19 verification reproduced all eight [headless cases](../data/runs-us.json) from a verified US disc, including the reference audio hashes.

The Windows release passed setup, a cached restart, rejection of a bad replacement CUE and the movie check. Both direct and relay loopback matches using the installed players reproduced all 52 state comparisons per match over 1,560 frames with 25 ms simulated one-way latency and 5 ms jitter. The final PPM hash for both was `e7ad8f79e02fef8907dbeb865ac2630a57654441bf4cd304ad9ad277b55dc41d`. The MCP adapter reproduced the PPM hashes of all named reference checkpoints in the preset list. See the [online test](../tools/check_online.py) and [agent guide](windows-launcher.md#local-mcp-control).

## Verification changes (19 December 2026)

The [controls guide](../README.md#keyboard-and-gamepads) covers local play on one keyboard, two gamepads, or a keyboard and one controller. The SDL launcher enables left-stick movement on digital pads. The toolkit tests inject keyboard events and use virtual gamepads. Physical controllers and retail matches still need a hardware check.

Update the toolkit submodule and rebuild both runners. [Scripted runs](../tools/check_runs.py) now reject stale files, incomplete frame or audio output and unexpected stops, including during `--update`. The [launcher](../tools/launch.py) uses the stack requested by each handoff and checks the next VRAM snapshot. The [boot test](../tests/test_check_runs.py) allows an early transfer to `TOP00.EXE`.

[Online verification](online.md#checking-a-match) now checks the full match and relay shutdown. [Setup tests](../tests/test_ehrgeiz_setup.py) cover separate ZIP backups, overlay hashes, failure reporting and cancellation. Run `python -B -m unittest discover tests -v` with the toolkit present. The historical notes below describe earlier revisions.

## Earlier results (17 December 2026)

OpenEhrgeiz is running as a full **device-free native PlayStation recompilation** across **all six US (`SLUS-00809`) executables and all eight `EZ00.EXE` `ALLBIN.BIN` overlays**, with all six hardware device models switched off (`--disable-device sio0,cdrom,gpu,mdec,spu,dma`), verified deterministically by `tools/check_runs.py` against [data/runs-us.json](../data/runs-us.json):

- **Six native targets + 8 overlays:** `boot` (`SLUS_008.09`), `top00` (`TOP00.EXE`), `ez00` (`EZ00.EXE` + `ovl529..ovl535`, `ovl560`), `rpg00` (`RPG00.EXE`), `batflg00` (`BATFLG00.EXE`), and `batpnl00` (`BATPNL00.EXE`), each with clean-room PSY-Q library glue in `src/<target>/psyq_glue.c` (`libetc`, `libgpu_direct`, `libcd_direct`, `libpress`, `libspu`, `libpad`/`libtap`).
- **Visually verified 480i gameplay with zero hardware device models:**
  - `boot`: cold-boot VRAM clear → `PSX_STOP_EXEC` (`cdrom:\TOP00.EXE;1`).
  - `top00`: `OPENS.STR` 320×240 CG intro FMV (native `libcd_direct` + `libpress` + XA audio) → 512×480i 4-tile Mode Select.
  - `ez00`: 368×480i title screen → Arcade Character Select (`ovl533`, native `InitTAP`/`StartTAP` input) → live 3D fighting (Godhand vs. Inoba, `ALLBIN.BIN` overlays, XA music + SPU SFX).
  - `rpg00`: 512×480i Brand New Quest / Forsaken Dungeon live 3D gameplay (Koji & Clair, XA music).
  - `batflg00`: 368×480i Battle Beach live 3D sprint minigame (XA music + SPU SFX).
  - `batpnl00`: 512×480i Battle Panel live 3D 8×8 Othello minigame (XA music + SPU SFX).
- **Multi-EXE `LoadAndExecute` chaining:** `tools/launch.py` chains cold boot (`SLUS_008.09` → `TOP00.EXE` → `EZ00.EXE` / `RPG00.EXE` / `BATFLG00.EXE` / `BATPNL00.EXE`) with 1 MB VRAM handoff preserving DreamFactory's `(960, 448, 64, 64)` state block.
- **Deterministic 2-player Online Multiplayer (`docs/online.md`) & FF7 roster verified:** Direct P2P UDP (`--host` / `--join`), NAT-friendly UDP Relay & Lobby Directory (`tools/lobby_server.py`, UDP `7847`), LAN discovery (`UDP 7846`), and integrated GUI Lobby Browser (`tools/gui.py`), verified live by `tools/check_online.py` across 1,560 frames of **Sephiroth vs. Cloud Strife** (52/52 bit-identical 30-frame fingerprints, 0 desyncs, byte-identical final frames over both Direct UDP and Relay with `PSX_NET_LAG=25:5`), alongside standalone Sephiroth, Cloud, and Tifa captures in `docs/screenshots/`.
- **Windowed SDL3 front end:** `tools/build_play.py` builds `build/ehrgeiz-play-<target>` against SDL3 + `gpu_hw.c`, `png_io.c`, and `net.c`.
- **Upstream `psyq-recomp` improvements landed along the way (`6e0c9f5`):** 480i interlaced framebuffer height & `dfe=0` rendering, exact per-overlay `overlay_roots` isolation + EOF delay-slot guards, explicit `"switches"` config support for register-held computed gotos, `BIOS A(51h) LoadAndExecute` (`PSX_STOP_EXEC` + `--vram-in`/`--vram-out`), `libcd_direct` `CdSyncCallback` + split `CdGetSector` cursor + `StCdInterrupt` STR ingestion, `libgpu_direct` warm `ResetGraph(3)` + guest `GPU_ENV` bounds init, Port 2 controller support across `libpad`/`bios`/`sio0`, and the clean-room `runtime/net.c` UDP/Relay netplay engine.
