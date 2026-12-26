# Enhanced PlayStation and System 12

Choose **Enhanced PSX** to play a console-only fighter against a shared fighter with the arcade model, then return to Quest with the same memory cards. Choose **Arcade · World** or **Arcade · US** to play the corresponding coin-operated program. The console game's Arcade menu is still a PlayStation mode.

[Windows setup](windows-launcher.md#first-run) · [Linux setup](linux-launcher.md#first-run) · [Media checklist](../README.md#play-on-windows-or-linux) · [Online play](online.md)

| Enhanced PSX | System 12 World |
| --- | --- |
| [![Disc, World archive and enhancement choices](screenshots/windows-enhanced.png)](screenshots/windows-enhanced.png) | [![The single World ZIP field and coin controls](screenshots/linux-arcade.png)](screenshots/linux-arcade.png) |
| [![Enhanced console versus match](screenshots/enhanced-versus.png)](screenshots/enhanced-versus.png) | [![World arcade fight](screenshots/arcade-world.png)](screenshots/arcade-world.png) |

## Supported ROM sets

The [board survey](../data/arcade-eg2.json) lists the original members. [The reader](../tools/arcade_rom.py) verifies the size, CRC32 and SHA-1 of the expected files and records SHA-256. The packaged launcher accepts ZIP files up to 128 MiB each.

| File | Role | Required for |
| --- | --- | --- |
| `ehrgeiz.zip` | EG2/VER.A World parent, 12 members totaling 42,467,328 bytes | World and US arcade play, and arcade upgrades to Enhanced PSX |
| `ehrgeizua.zip` | EG3/VER.A US program pair, `eg3vera.2l` and `eg3vera.2p` | US arcade play, together with the World archive |

Keep the ZIPs intact. Setup checks private copies and caches the archives for the other editions. US reads the common board data from World. If you install US first, you can set up World later with the cached parent alone. [Edition setup](../tools/edition_setup.py) and [cache checks](../tools/arcade_cache.py) keep separate World and US directories and validate installed files before reuse.

For either PlayStation choice, also supply the [US disc](disc-notes.md). If you only have that disc, all console modes and the disc-based texture upgrades remain available.

## Choosing enhancements

In **Files and options**, switch **HD textures**, **Restored geometry** and **Voices and effects** independently. The two [fighter options](fighter-detail.md) and the music buttons are separate. The launcher applies these options to the PlayStation fighter (`EZ00.EXE`). Boot, the title, Brand New Quest, Battle Beach and Battle Panel use their original programs. PlayStation and Enhanced PSX share `save.mcd` and `save2.mcd`. Choose **PlayStation** to return to the original presentation without removing the packs.

### Music and effects

The disc carries six `BGM` and two `RPG` XA files. The [audio builder](../tools/build_arcade_audio.py) maps **27 distinct board sequences to 40 disc music slots**. Some arrangements share the same arcade source. These numbers count mappings in the checked media, not a collection of songs distributed with OpenEhrgeiz.

| Selection | Direct launch flag | Source in a fight |
| --- | --- | --- |
| **PSX soundtrack** | `--music psx` | Original disc music |
| **Keep PSX arrangements** (default) | `--music mixed` | Arcade replacements for 27 arcade-mix slots, disc playback for the 13 arrangements |
| **Arcade mixes** | `--music arcade` | Arcade replacements for all 40 mapped slots |

Eight other `BGM` channel positions and both `RPG` files stay out of the replacement table. **F7** changes between replacement and disc playback during a mapped fight track. The [runtime](https://github.com/CodaLilitari/psyq-recomp/blob/fcb83a3f6cc93c8d03835e9299795683ac83485f/runtime/audio_pack.c) tracks playback position and shares the switch between threads. An unmapped channel or a launch without replacement music gives F7 nothing to change.

**Voices and effects** supplies 131 mapped samples from the board. The builder leaves voice banks 2, 5, 10 and 13–16 outside its replacement list. The [C352 mixer and Quattro sequencer](../src/arcade/c352_quattro.c) handle 32 voices, interpolate with a widened product and output 44.1 kHz stereo. Enhanced PSX prepares sounds locally. The System 12 program drives sound live through the [board interface](../src/arcade/s12_glue.c).

### Textures and geometry

**F6** toggles the external textures in the GPU renderer. The [texture builder](../tools/build_arcade_texpack.py) looks up tiles by their original VRAM contents. A missing match leaves the original visible. Texture substitution and restored geometry are different mechanisms. F6 does not swap models or undo the textures built into a model.

**Fighter detail** adds pose lighting and switches HD textures to a second pack. F6 leaves lighting and **Smooth fighters** alone. Both options start off and stay off online.

These values for the ordinary HD pack come from `texpack-manifest.json` on the US disc, with and without the verified parent. Five of the 235 fighter tiles were already full size. Multiple matches can share a single output image.

| Sources | Arcade tile matches | Higher-detail PSX matches | Unmatched | 2D TIM upgrades | Unique PNGs |
| --- | ---: | ---: | ---: | ---: | ---: |
| US disc | 0 | 221 | 9 | 0 | 220 |
| US disc and World ZIP | 213 | 10 | 7 | 4 | 226 |

The [geometry builder](../tools/build_arcade_allbin.py) adds 42 submeshes and 2,027 polygons over 11 stages. It updates 24 combat records for the first two costumes of 12 shared fighters. Those records contain 28,920 body polygons in the packaged selection, compared with 22,035 in the original V1 records. The `best` choice uses arcade V2 for Jo. His V1 arcade meshes have fewer polygons than their console counterparts. [The survey](../data/arcade-eg2.json) records counts for each variant. Counts alone cannot establish how every pose looks.

[The fighter bridge](../src/arcade_assets.c) uses 4 MiB of main memory and 2 MiB of video memory for the local enhanced fighter. It checks the [35 directory overrides](../src/engine/allbin.c) before use. The checked `arcade-allbin.bin` is 22,462,464 bytes (10,968 sectors), including the unmodified 9,848-sector original. The extra data is mapped to **virtual sectors beyond the end of the disc**. Extending the old range in place would overlap `RPG00.EXE` and `RPGBIN.BIN`. [Implementation and comparison tests](native-port.md)

### What stays on PlayStation

Sephiroth, Koji, Clair, Yuffie, Vincent, Zack and the additional console outfits retain their PlayStation geometry. The texture builder can still select a higher-detail **PlayStation** tile, including Koji's V2 texture. Two [optional local GPU effects](fighter-detail.md) refine the displayed surfaces of 14 outfits, including the outline of Koji's elbows and knees. A console-only fighter can meet an arcade-enhanced opponent on a restored stage. This is the [Sephiroth versus Cloud check](screenshots/README.md#gameplay-and-movie-captures).

For online PlayStation matches, both launchers omit restored geometry, expanded memory and both fighter effects. Local textures and sound can differ. System 12 players must match the same board revision. [Pairing rules and checks](online.md#with-the-launcher)

## System 12 controls and program

The [reader](../tools/arcade_rom.py) verifies the chips and joins the even and odd program lanes. Both one-time setup and the [source builder](../tools/build_arcade_target.py) call [psyq-recomp Preview 5](https://github.com/CodaLilitari/psyq-recomp/blob/v0.1.0-preview.6/docs/system12.md) with `--target system12`. The game supplies [the load addresses and entry point](../config/arcade.json). The recompiler writes a PS-X EXE load record and MIPS text to `system12.exe`. Setup keeps this file as `arcade_main.exe` next to the compiled player. It is input to the player, even on Windows.

The original [build script by Vespera](https://github.com/CodaLilitari/OpenEhrgeiz/blob/551436949f15e1e6da421e941a08aa0b47020922/tools/build_arcade_target.py#L116-L135) built that load record locally. For each arcade revision, using the new target on the combined ROM and again on the separate chips reproduced the previous load image and all 25 generated C and header files byte for byte. The complete ROM hashes distinguish EG2 from EG3 even though the executable slice is the same.

The player runs the 512 × 480 fighter with 4 MiB RAM and 2 MiB VRAM. The [board adapter](../src/arcade/s12_glue.c) handles banked reads, input, credits, the shared sound interface and synchronization. The [native port roadmap](roadmap.md) tracks the remaining translated code.

| Arcade action | Classic P1 | WASD P1 | SDL3 gamepad |
| --- | --- | --- | --- |
| Insert coin | Right Shift | Tab or Right Shift | Select / Back / View |
| Start | Enter | Enter | Start / Menu |
| Move | Arrows | WASD or arrows | D-pad or left stick |
| Low / confirm | Z | E or Space | Bottom |
| High | S | C | Top |
| Special | A | V | Left |
| Guard | X or E | F or R | Right face button or right shoulder |

For local player two, Backspace inserts credit and Right Ctrl starts. [All bindings](windows-launcher.md#controls-and-local-play)

## Building from source

The [packaged launchers](../README.md#play-on-windows-or-linux) perform all the steps above. For a source checkout with its submodule, use `python3 -B tools/gui.py` or add `--web`. Select the parent and optional US archive under the arcade options. Use **Build Arcade Asset Packs** for PSX enhancements or **Native Arcade** for the standalone board program. The source GUI uses its own work directory. The packaged launcher provides the independent music and effects selectors.

The following shell examples use `WORLD`, `USA` and `DISC` for the local archive and raw BIN paths. Set `WORK` to an absolute path outside the checkout. Supply `--sdl` with the SDL3 development directory when needed.

### Build enhancement packs

```sh
python3 -B tools/setup_arcade.py --arcade-zip "$WORLD" --bin "$DISC" \
    --out "$WORK/arcade" --fighter-variant best --bgm-mode arcade-only
```

Use `--bgm-mode all` to include the arranged channels or `--bgm-mode none` for effects only. `--no-sfx` omits sample replacements. For disc-only textures omit `--arcade-zip` and add `--skip-allbin --skip-audio`. Use the [source instructions](../README.md#play-in-an-sdl3-window-single-mode-or-chained-from-cold-boot) to build `top00` and `ez00` in `$WORK`, then run the fighter.

```sh
python3 -B tools/launch.py --play --start ez00 --work-dir "$WORK" \
    --exes "$WORK/extracted" --disc "$DISC" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers \
    --vram-2mb --ram-4mb --option "arcade_assets=$WORK/arcade/allbin" \
    --texture-pack "$WORK/arcade/texpack" --audio-pack "$WORK/arcade/audio-pack" \
    --res-scale 4
```

### Build the System 12 players

```sh
python3 -B tools/build_arcade_target.py --arcade-zip "$WORLD" \
    --work-dir "$WORK/eg2" --target both
python3 -B tools/build_arcade_target.py --arcade-zip "$WORLD" --clone-zip "$USA" \
    --work-dir "$WORK/eg3" --target both
"$WORK/eg2/build/ehrgeiz-arcade-play" "$WORK/eg2/arcade_main.exe" \
    --target system12 --stick-dpad --res-scale 4
```

The build script’s `--target both` requests headless and graphical players. The player’s `--target system12` selects the board memory profile. For the US program, use `eg3` for both paths on the last command. Add `--p2` for two local players. Keep the work folders, original media, all derived files and generated programs private. [Contributor and clean-room rules](../AGENTS.md)
