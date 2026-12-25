# Namco System 12 Arcade Enhancements & Native Arcade Mode

OpenEhrgeiz supports four **opt-in, clean-room** integrations using the user's own read-only **Namco System 12 *Ehrgeiz*** arcade ROM archives alongside (or independently of) the US PlayStation disc (`SLUS-00809`).

By default — when no arcade flags or GUI checkboxes are enabled — OpenEhrgeiz runs **100% stock PlayStation hardware behavior** (2 MB RAM, 1 MB VRAM, bit-identical across all 11 pinned US runs in [data/runs-us.json](../data/runs-us.json)).

## Hardware comparison

| Subsystem | Retail PlayStation (`SLUS-00809`) | Namco System 12 (*Ehrgeiz* Arcade) |
| --- | --- | --- |
| Main CPU | R3000A + GTE + MDEC (`33.87 MHz`) | Sony CXD8661R (`50 MHz`) |
| Main RAM | `2 MB` (`0x80000000..0x801FFFFF`) | `4 MB` (`0x80000000..0x803FFFFF`) |
| GPU & VRAM | `1 MB` (`1024×512`) | Sony CXD8654Q `2 MB` (`1024×1024`, `tpage` bit 11 + 10-bit CLUT Y) |
| Fighter resolution | `368×480i` (`EZ00.EXE`) | `512×480i` (native full-screen 3D combat) |
| Audio | PS1 SPU (24-ch ADPCM) + CD-XA | Hitachi H8/3002 + Namco C352 (32-ch `88.2 kHz` PCM, Quattro Ver 2.05) |

## Supported ROM sets

All ROM verification hashes live in the clean-room manifest [data/arcade-eg2.json](../data/arcade-eg2.json). Zero copyrighted ROM bytes, audio samples, textures, or meshes are stored in this repository.

- **`ehrgeiz.zip` (`EG2/VER.A`, World — required parent set):** 12 ROMs (`42,467,328` bytes total), verified by CRC32/SHA-1/SHA-256 via [tools/arcade_rom.py](../tools/arcade_rom.py).
- **`ehrgeizua.zip` (`EG3/VER.A`, US — optional clone set):** 2 main-program ROM overrides (`eg3vera.2e`, `eg3vera.2j`) layered cleanly over `ehrgeiz.zip` via `--clone-zip`.

All builders (`tools/setup_arcade.py`, `tools/build_arcade_*.py`, `tools/build_arcade_target.py`) enforce that `--out` / `--work-dir` reside **outside** the OpenEhrgeiz git checkout and treat user ROM archives and disc images as strictly read-only.

---

## The four integration paths

### Path (a) — HD Texture Pack (`--texture-pack`)

- **Builder:** [tools/build_arcade_texpack.py](../tools/build_arcade_texpack.py) (Python stdlib only).
- **What it does:** Extracts higher-resolution Arcade (and higher-detail PSX V2) textures, computes exact `psyq-recomp/runtime/gpu_hw.c` 64-bit FNV-1a VRAM sub-rect hashes, and writes `<16-hex-hash>_<w>x<h>.png` replacements plus `texpack-manifest.json`.
- **Coverage (measured on `EG2/VER.A` + `SLUS-00809`):**
  - **Arcade + PSX:** `224 / 230` (`97.4%`) fighter V1 tiles upgraded (`214` Arcade, `10` PSX V2, `5` already full-res) plus `4` 4bpp → 8bpp 2D TIM upgrades (`227` unique PNGs, `MAE <= 36.0` and `unique_colors > 2` guards).
  - **PSX-only fallback** (omit `--arcade-zip`): `222 / 230` (`96.5%`) fighter tiles (`221` unique PNGs) using higher-detail PSX V2 assets.
- **Runtime hotkey:** Press **`F6`** in the SDL3 GPU hardware renderer (`--renderer gpu`) to toggle HD textures on/off live.

### Path (b) — C352 / Quattro Audio Pack (`--audio-pack`)

- **Builder:** [tools/build_arcade_audio.py](../tools/build_arcade_audio.py), compiling our Apache-2.0 clean-room C11 synthesizer [src/arcade/c352_quattro.h](../src/arcade/c352_quattro.h) / [src/arcade/c352_quattro.c](../src/arcade/c352_quattro.c) (32-voice C352 PCM mixer at `88,200 Hz` decimated 2:1 to `44,100 Hz` stereo S16, driven by a `120.0 Hz` Namco Quattro Ver 2.05 sequencer).
- **What it generates (`171` WAVs + `audio-pack-manifest.json`):**
  - **40 Arcade BGM tracks** (`xa_<lba>_f1_c<chan>.wav`, 44.1 kHz stereo S16): 27 unique C352 renders covering all 27 Arcade-mix and 13 Arrange channels across `BGM001.XA`–`BGM006.XA` (use `--bgm-mode arcade-only` to replace only the 27 Arcade-mix channels, or `--bgm-mode none` for SFX only).
  - **131 uncompressed C352 SFX & voice WAVs** (`vag_<16-hex-fnv1a>_r<psx_rate>.wav`): upgrades `3.5–17.5 kHz` PSX ADPCM samples to uncompressed `16.5 / 22.8 kHz` 16-bit PCM across `VAB#00` (global SFX and fight announcer `"READY!"` / `"GO!"`) and the 9 shared Arcade fighter VABs (`#01, #03, #04, #06, #07, #08, #09, #11, #12`), with pitch/volume/pan/ADSR and `_r<psx_rate>` rate compensation handled in `psyq-recomp/runtime/{audio_pack,spu}.c`. Pass `--no-sfx` to skip VAG replacements.
- **Runtime hotkey:** Press **`F7`** in `play` (both GPU and CPU renderers) to toggle **Arcade C352 BGM ↔ original PSX XA BGM** live mid-match.

### Path (c) — Restored Arcade Geometry & 2 MB VRAM (`--option arcade_assets=DIR`)

- **Builder:** [tools/build_arcade_allbin.py](../tools/build_arcade_allbin.py) (Python stdlib only).
- **What it generates:**
  - `arcade-allbin.bin` (`22,450,176` bytes / `10,962` sectors): non-destructive overlay archive whose original sectors `0..9847` are **100% bit-identical** to retail `ALLBIN.BIN`, appending `35` restored entries at the tail.
  - `arcade-allbin.toc` (`"EZAT"` v1 binary TOC, `584` bytes, `35` overrides) + `arcade-allbin-manifest.json`.
- **Geometry & VRAM upgrades:**
  - **11 restored Arcade stages** (`PSX_334..368`): `+42` restored stage submeshes (`+2,027` polygons), with `src/arcade_assets.c` expanding `EZ00.EXE`'s per-stage mesh buffer table (`0x80012ca8`, 26 entries ≥ 40 KB) so larger Arcade stages load without `OBJ0SIZE0BG_OVER`.
  - **24 upgraded shared fighter combat packs** (`Ch01..Ch12`, P1/P2 costumes): `+27.9%` fighter body polygons (`22,035 → 28,176`, upgrading body/head/weapon submeshes while keeping PSX-specific effects/overlays intact) and full 256-color 2nd-MB VRAM ROBTEX fighter atlases (`P1 X=768..895 / CLUT Y=992..996`, `P2 X=896..1023 / CLUT Y=1008..1012`).
- **Runtime bridge:** [src/arcade_assets.h](../src/arcade_assets.h) / [src/arcade_assets.c](../src/arcade_assets.c) + 4 zero-drift hooks in [config/ez00.json](../config/ez00.json) / [src/ez00/psyq_glue.c](../src/ez00/psyq_glue.c) (`0x8001b7bc`, `0x8001b7f0`, `0x8001e328`, `0x8005efcc`). Intercepts `ALLBIN.BIN` disc sectors (`LBA 1212..12173`) via `psx_disc_set_sector_hook`, patches `EZ00.EXE`'s TOC (`0x800e5b98`) only after matching the US `EZ00.EXE` signature, and automatically upgrades both the CPU renderer and SDL3 GPU hardware renderer from 1 MB to 2 MB VRAM (`512 → 1024`).
- **Online safety:** `tools/gui.py` automatically suppresses `--vram-2mb`, `--ram-4mb`, and `--option arcade_assets=...` during PSX online netplay (`--host` / `--join` / `--relay`) so PSX online matches stay 100% lockstep-compatible with stock clients.

### Path (d) — Native Namco System 12 `arcade` Target (`512×480i` + Live C352 + 2P Online)

- **Builder & sources:** [tools/build_arcade_target.py](../tools/build_arcade_target.py), [config/arcade.json](../config/arcade.json), [src/arcade/s12_glue.c](../src/arcade/s12_glue.c), [src/arcade/c352_quattro.c](../src/arcade/c352_quattro.c).
- **What it is:** A clean-room static recompilation of the System 12 *Ehrgeiz* MIPS binary itself (`mainrom[0x028000..0x16D000] → 0x80010000`, `2,634` functions, `36` direct PSY-Q overrides, `12` explicit switch tables, zero overlays) — **no PSX disc is required** for pure Native Arcade mode.
- **Features:**
  - Native **`512×480i`** 60 fps combat resolution, 4 MB DRAM, and 2 MB CXD8654Q VRAM (`GetGraphType() == 4`), scaling cleanly to 2x/4x+ HD on SDL3 GPU (Vulkan / D3D12) with zero extra CLI flags.
  - Real-time **`44.1 kHz` stereo Namco C352 + Quattro Ver 2.05** synthesis (`c352_quattro.c`) pumped deterministically each vblank from H8/3002 dual-port shared SRAM (`0x1F080000..0x1F083FFF`).
  - Supports both World **`EG2/VER.A`** (`ehrgeiz.zip`) and US **`EG3/VER.A`** (`--clone-zip ehrgeizua.zip`).
  - Deterministic **2-player Online Netplay** (`--host` / `--join` / `--relay`) verified across 2,750 frames (`91/91` full-state fingerprint checks, 0 desyncs, byte-identical `512×480` frames).
- **JAMMA controls (mapped from `psx_pad_buttons[0..1]` in `src/arcade/s12_glue.c`):**

| Arcade JAMMA input | PS1 / Keyboard / Gamepad mapping |
| --- | --- |
| Insert Coin (P1 / P2 chute) | **Select** (Right Shift / Backspace / Back) |
| Start (P1 / P2) | **Start** (Enter / Right Ctrl / Start) |
| 8-way Stick | D-pad / Arrow keys / Left stick |
| Button 1 (Low / Confirm) | **Cross** (`Z` / South) |
| Button 2 (High) | **Triangle** (`S` / North) |
| Button 3 (Special) | **Square** (`A` / West) |
| Button 4 (Guard) | **Circle** (`X` / East) or **R1** (`E` / RB) |
| Extra / Button 5–6 | **L1** / **L2** / **R2** |

---

## Quick-start commands

### 1. Build all three PSX Arcade enhancement packs (`Paths a + b + c`)

```sh
python3 -B tools/setup_arcade.py \
    --arcade-zip /path/to/ehrgeiz.zip \
    --bin "/path/to/Ehrgeiz - God Bless the Ring.bin" \
    --out ../psx-work/ehrgeiz/arcade
```

Add `--clone-zip /path/to/ehrgeizua.zip` to layer the US `EG3/VER.A` clone, or `--skip-texpack` / `--skip-audio` / `--skip-allbin` to build a subset. To build the PSX-only HD texture pack without an arcade ROM, pass `--skip-audio --skip-allbin` and omit `--arcade-zip`.

### 2. Launch PSX OpenEhrgeiz with Arcade enhancements

```sh
python3 -B tools/launch.py --play --start ez00 \
    --exes ../psx-work/ehrgeiz/extracted \
    --disc "/path/to/Ehrgeiz - God Bless the Ring.bin" \
    --disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers \
    --vram-2mb --ram-4mb \
    --option arcade_assets=../psx-work/ehrgeiz/arcade/allbin \
    --texture-pack ../psx-work/ehrgeiz/arcade/texpack \
    --audio-pack ../psx-work/ehrgeiz/arcade/audio-pack \
    --res-scale 4
```

Use **`F1`** (internal resolution), **`F2`** (nearest/linear), **`F3`** (aspect ratio), **`F4`** (dither/24-bit), **`F6`** (HD textures), **`F7`** (Arcade/PSX BGM), and **`F11`** (fullscreen).

### 3. Build and play Native System 12 Arcade mode (`Path d`)

```sh
# Build both headless and windowed SDL3 binaries (outside git)
python3 -B tools/build_arcade_target.py \
    --arcade-zip /path/to/ehrgeiz.zip \
    --work-dir ../psx-work/ehrgeiz/arcade-target \
    --target both

# Play offline in a windowed 4x HD SDL3 GPU window (Select = Coin, Enter = Start)
../psx-work/ehrgeiz/arcade-target/build/ehrgeiz-arcade-play \
    ../psx-work/ehrgeiz/arcade-target/arcade_main.exe \
    --res-scale 4

# 2-player online netplay (direct UDP; --relay also supported)
../psx-work/ehrgeiz/arcade-target/build/ehrgeiz-arcade-play \
    ../psx-work/ehrgeiz/arcade-target/arcade_main.exe --host 0.0.0.0:7891
../psx-work/ehrgeiz/arcade-target/build/ehrgeiz-arcade-play \
    ../psx-work/ehrgeiz/arcade-target/arcade_main.exe --join <HOST_IP>:7891
```

Reproducible headless verification scripts are included in `runs/arcade-title.txt`, `runs/arcade-fight-1p.txt`, `runs/arcade-netplay-p1.txt`, and `runs/arcade-netplay-p2.txt`.

### 4. Source GUI (Desktop Tk & Browser `--web`)

Run `python3 -B tools/gui.py` (or `python3 -B tools/gui.py --web`):

- Under **Arcade Enhancements (`ehrgeiz.zip`)**, pick your `ehrgeiz.zip` (and optional `ehrgeizua.zip`), click **Build Arcade Asset Packs** (`tools/setup_arcade.py`), and toggle any combination of **HD Textures**, **C352 Audio (`F7` toggles BGM)**, and **Arcade Geometry + 2 MB VRAM**.
- Select **Native Arcade (System 12 512×480i)** as the launch mode (and click **Build Native Arcade (512×480i)** or let launch auto-build it) to play Path (d) offline or over 2P Online (`--host` / `--join` / `--relay`).

---

## PSX-exclusive content preservation

Paths (a), (b), and (c) strictly upgrade shared Arcade content while keeping **all PlayStation-exclusive content untouched**:

| PSX-exclusive content | Behavior with all Arcade packs enabled |
| --- | --- |
| **PSX-exclusive fighters** (`Ch13` Sephiroth, `Ch14` Yuffie, `Ch15` Vincent, `Ch16` Zack, `Ch17` Koji Masuda, `Ch19` Clair Andrews) | Models, 1st-MB textures, and voice VABs (`#13..#16`, etc.) completely untouched; fight seamlessly alongside upgraded 2nd-MB Arcade fighters and restored stages (verified live: Sephiroth vs. Arcade Cloud). |
| **3rd costumes & PSX re-voiced VABs** (`#02, #05, #10`) | Preserved verbatim from retail PSX `ALLBIN.BIN`. |
| **Brand New Quest (`RPG00.EXE`) & `RPG001..002.XA`** | Verified **100% bit-identical** frame & audio SHA-256 against `data/runs-us.json` even with `--option arcade_assets=... --audio-pack ...` active (`0` VAG hits, `0` XA hits). |
| **PSX-exclusive BGM tracks** (7 tracks incl. `BGM001.XA f1_c1` Aerith piano) | Unreplaced; streamed natively from the PSX disc. |
| **Minigames & boot/menu EXEs** (`SLUS_008.09`, `TOP00.EXE`, `BATFLG00.EXE`, `BATPNL00.EXE`) | Guarded by `EZ00.EXE` TOC signature check; stock behavior preserved. |
| **Stock PSX defaults (no flags)** | **11 / 11** pinned `tools/check_runs.py` runs verified **100% bit-identical**. |

## Clean-room notice

All source files (`src/arcade/c352_quattro.{h,c}`, `src/arcade/s12_glue.c`, `src/arcade_assets.{h,c}`, `tools/arcade_rom.py`, `tools/build_arcade_*.py`, `tools/setup_arcade.py`, `config/arcade.json`, `data/arcade-eg2.json`, and the `psyq-recomp` System 12 runtime extensions) are original clean-room implementations under Apache-2.0 with zero Sony SDK, Namco source, or MAME/GPL code, and zero copyrighted game data in the repository.
