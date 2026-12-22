# Device-free multi-EXE port, 17 December 2026

> The [table of pinned runs](#pinned-deterministic-device-free-runs-dataruns-usjson) is kept current. The rest describes the work of 17 December. Since then the interrupt controller and the timers are off as well, which makes eight device models, and the glue has changed ([handoff](handoff.md#pick-up-here-22-december-2026)).

All six PS-X executables on the US *Ehrgeiz: God Bless the Ring* disc (`SLUS-00809`) — plus all eight dynamically loaded `ALLBIN.BIN` overlays for `EZ00.EXE` — now run live 480i gameplay natively with **all six PlayStation hardware device models switched off (`--disable-device sio0,cdrom,gpu,mdec,spu,dma`)**, verified deterministically by `tools/check_runs.py` against [data/runs-us.json](../data/runs-us.json) on `psyq-recomp` (`ccb6841`).

To reproduce the entire verification suite from your own disc:

```sh
python -B tools/check_runs.py \
  --exes ../psx-work/ehrgeiz/extracted \
  --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
```

## Key engineering milestones

1. **480i interlaced framebuffer support (`psyq-recomp` `0c8c1f7`).** All five mode executables render gameplay in 480i interlaced mode (`368×480i` in `EZ00`/`BATFLG00`; `512×480i` in `TOP00`/`RPG00`/`BATPNL00`), drawing into the active 480-line framebuffer with `dfe=0`. `runtime/gpu.c` now doubles `display_rect` height (`240 → 480`) in 480i mode and permits single-buffer 480i writes when `dfe=0`.
2. **All 8 `EZ00.EXE` `ALLBIN.BIN` overlays cleanly recompiled (`data/overlays-ez00-us.tsv`, `psyq-recomp` `66c5416`).** `EZ00.EXE` loads eight mutually exclusive mode/HUD overlays (`ovl529..ovl535`, `ovl560`) to `0x801F9DE8`. Keeping explicit `overlay_roots` exact in `psxrecomp.py` prevents sibling overlays sharing `0x801F9DE8` from bleeding `.data` into one another; `tools/build_headless.py` and `tools/build_play.py` slice and SHA-256-verify all eight overlays directly from `/ALLBIN.BIN` at build time.
3. **Shared DreamFactory engine jump tables (`psyq-recomp` `7a5023c`, `config/*.json`).** Explicit `"switches"` entries cover the three hand-written jump tables shared across all five mode executables: the register-held texture decompressor (`jr s5` × 4, `jr s6` × 2), the 17-target signed-offset 3D scene-graph walker, and the 5-mode sparse 3D GTE renderer table (57 & 78 targets; four functions beside it were listed as targets until 21 December, [disc notes](disc-notes.md#the-six-executables)).
4. **Native PSY-Q library boundary across all six executables (`src/*/psyq_glue.c`).**
   - `boot`: 20 overrides (`libetc` + `libgpu_direct`).
   - `top00`, `rpg00`, `batflg00`, `batpnl00`: 82 overrides each (`libetc`, `libgpu_direct`, `libcd_direct`, `libpress`, `libspu`, `libpad`/`libtap`).
   - `ez00`: 88 overrides (adds `BreakDraw`, `IsIdleGPU`, `ContinueDraw`, `LoadImage2`, `StoreImage2`, `MoveImage2`, plus native `InitTAP`/`StartTAP` controller input).
   - Upstream fixes landed in `psyq-recomp`: `CdSyncCallback(CdlComplete)` and split `CdGetSector` cursor in `libcd_direct.c` (`a21f71e`), `StCdInterrupt` STR sector ingestion (`ccb6841`), warm `ResetGraph(3)` and `GPU_ENV` `1024×512` bounds init in `libgpu_direct.c` (`404ad0d`), and guest `_spu_inTransfer` idle completion sync in `src/*/psyq_glue.c` so `libsnd`'s `SsVabOpenHead` loads sequential VAB banks cleanly.
5. **Cold-boot `LoadAndExecute` multi-EXE launcher (`tools/launch.py`, `psyq-recomp` `7eafc78`).** `BIOS A(51h) LoadAndExecute` exits cleanly with `PSX_STOP_EXEC` (code 7), and `--vram-in` / `--vram-out` hands off the 1 MB VRAM snapshot preserving DreamFactory's `(960, 448, 64, 64)` inter-EXE state block from `SLUS_008.09` → `TOP00.EXE` → `EZ00.EXE` / `RPG00.EXE` / `BATFLG00.EXE` / `BATPNL00.EXE`.

## Pinned deterministic device-free runs (`data/runs-us.json`)

Every case below runs with `--disable-device sio0,cdrom,gpu,mdec,spu,dma,irq,timers` and zero hardware errors, matching identical frame and audio SHA-256 hashes on consecutive runs. The table was updated on 21 December: the last three cases are new, the `ez00` cases now start from the settings `TOP00.EXE` writes (before that the fight ran on a 20-second clock), and all were recorded again on a newer toolkit, whose native calls take different time.

| Case | Target | Frames | Display | Cycles | CD sectors / XA | MDEC / SPU | Verified visual result |
| --- | --- | ---: | --- | ---: | --- | --- | --- |
| `boot-exec` | `boot` | 120 | 256×240 | 9,880 | 0 / 0 | 0 / 0 | Clears VRAM, exits `PSX_STOP_EXEC` → `cdrom:\TOP00.EXE;1` |
| `top00-fmv-900` | `top00` | 900 | 320×240 | 509,565,586 | 852 / 67 | 21,300 MB / WAV | `OPENS.STR` CG intro FMV + XA audio |
| `top00-menu-1100` | `top00` | 1,100 | 512×480i | 622,813,381 | 1,501 / 129 | 41,100 MB / 0 | 4-tile Mode Select (Ehrgeiz / Quest / Mini Games / Card) |
| `ez00-charsel-700` | `ez00` | 700 | 368×480i | 396,317,781 | 1,692 / 92 | 0 / 1 voice | Arcade Character Select (`ovl533`, Godhand, native `InitTAP`) |
| `ez00-fight-1600` | `ez00` | 1,600 | 368×480i | 905,932,881 | 3,712 / 273 | 0 / 16 voices + WAV | Live 3D Arcade battle (Godhand vs. Inoba, `ALLBIN` overlays) |
| `rpg00-dungeon-2500` | `rpg00` | 2,500 | 512×480i | 1,415,547,981 | 3,997 / 359 | 0 / WAV | Live 3D Brand New Quest / Forsaken Dungeon (Koji & Clair) |
| `batflg00-beach-1100` | `batflg00` | 1,100 | 368×480i | 622,813,381 | 2,664 / 262 | 0 / 4 voices | Live 3D Battle Beach sprint off START line |
| `batpnl00-panel-1100` | `batpnl00` | 1,100 | 512×480i | 622,813,381 | 2,091 / 200 | 0 / 5 voices | Live 3D 8×8 Battle Panel Othello arena |
| `top00-save-1500` | `top00` | 1,500 | 512×480i | 849,308,981 | 1,502 / 129 | 41,100 MB / 3 voices | "Save completed." and the memory card image |
| `ez00-practice-2460` | `ez00` | 2,460 | 368×480i | 1,392,898,421 | 2,901 / 151 | 0 / 34 voices + WAV | Practice (`ovl531`), stage changed to Hong Kong, a shot in flight |
| `ez00-versus-1900` | `ez00` | 1,900 | 368×480i | 1,075,804,581 | 3,762 / 264 | 0 / 26 voices + WAV | VS mode (`ovl534`, `ovl532`), Lee Shuwen vs. DASHER Inoba on the Airship, two pads |

## End-to-end cold-boot chain & windowed SDL3 player

- **Cold-boot chain:** `tools/launch.py --exes ... --disc ... --disable-device sio0,cdrom,gpu,mdec,spu,dma` chains `boot` (`SLUS_008.09`) → `top00` (`TOP00.EXE`) → `ez00` (`EZ00.EXE`, 368×480i title screen, 91.4% non-black pixels) with 1 MB VRAM handoff preserved.
- **SDL3 windowed front end:** `tools/build_play.py --target <target>` builds and links `build/ehrgeiz-play-<target>` cleanly against SDL3 (`3.4.2`) + `gpu_hw.c`.
