# The first run, 17 December 2026

This is a development log. To play the current Windows release, use the [illustrated one-time setup guide](windows-launcher.md#first-run).

All six PS-X executables on Andrei's US *Ehrgeiz* disc (`SLUS-00809`) recompiled to C11 and linked cleanly with `psyq-recomp` (`ead0a19`), with headless runs recorded for `SLUS_008.09` (`boot`) and `TOP00.EXE` (`top00`).

To repeat them with your own disc:

```sh
python -B tools/build_headless.py --target boot \
  --exe ../psx-work/ehrgeiz/extracted/SLUS_008.09 \
  --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
  --frames 60 --run --trace build/trace-boot.txt

python -B tools/build_headless.py --target top00 \
  --exe ../psx-work/ehrgeiz/extracted/TOP00.EXE \
  --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin" \
  --frames 300 --run --trace build/trace-top00.txt
```

## Early toolkit blockers resolved in `psyq-recomp` (`ead0a19`)

1. **Branch landing in a load-delay slot (`recomp/mips/emit.py`).** All five mode executables (`TOP00`, `EZ00`, `RPG00`, `BATFLG00`, `BATPNL00`) share a hand-written DreamFactory GPU packet routine (e.g. `TOP00.EXE 0x80012DF4..0x80012E00`) whose `default:` error path executes an intentional unaligned-load trap (`addiu t0, zero, 1; nop; lw t0, 0(t0)`) immediately above the `case 1` loop label (`addi t0, t0, -1`). `emit.py` previously raised `ValueError` whenever a branch landed on a load-delay slot; `ead0a19` emits both the delayed fallthrough unit and the standalone branch-target unit (verified against `tests/mips_ref.py`), unblocking all five mode executables.
2. **BIOS `A(9Fh) SetMem` and `A(71h) _96_init` (`runtime/bios.c`).** `SLUS_008.09` calls `SetMem(2)` at `0x80010524` and `_96_init()` at `0x80010570` before `LoadAndExecute`. Both are now answered cleanly in `psyq-recomp/runtime/bios.c`.

## Recompile and build summary (all 6 executables)

Every target compiled and linked cleanly with `gcc` (`-std=c11`, zero warnings on runtime and `src/`):

| Target | Executable | Functions | Instructions | Switch tables | BIOS stubs | Sources built |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| `boot` | `SLUS_008.09` | 101 | 4,392 | 1 | 12 | 30 |
| `top00` | `TOP00.EXE` | 1,289 | 81,427 | 25 | 44 | 40 |
| `ez00` | `EZ00.EXE` | 2,220 | 200,480 | 94 | 26 | 48 |
| `rpg00` | `RPG00.EXE` | 2,354 | 133,635 | 59 | 59 | 49 |
| `batflg00` | `BATFLG00.EXE` | 1,331 | 93,671 | 28 | 27 | 41 |
| `batpnl00` | `BATPNL00.EXE` | 1,487 | 96,692 | 34 | 27 | 42 |

## What ran: `boot` (`SLUS_008.09`)

55,018 virtual cycles: ran `InitHeap(0x80017cec, 0x001e0318)`, `SetMem(2)`, `ResetGraph(0)`, `ClearImage` (1 rectangle via DMA2), `StopCallback` (`CdRemove`, `SetDefaultExitFromException`, `I_MASK=0`), `_96_init()`, and stopped at the final line of `main()` (`0x80010588` → `0x80010674`):

```
BIOS A(51h) LoadAndExecute(80010000, 801ffff0, 00000000, 03ffffff) is not answered yet
```

`0x80010000` holds the string `"cdrom:\\TOP00.EXE;1"`. This confirms the entire `SLUS_008.09` bootstrapper works end to end; `TOP00.EXE` can be launched directly with `--target top00` until multi-EXE switching is wired natively.

## What ran: `top00` (`TOP00.EXE`)

1,781,585 virtual cycles, **3 frames**: ran `InitHeap`, `SetMem`, `ResetGraph`, `GPU_cw` (×2), `OpenEvent` (×8), `EnableEvent` (×8), `InitPad`, `StartPad`, `InitCard`, `StartCard`, `SysEnqIntRP`, `SysDeqIntRP`, `GetB0Table` (×3), `GetC0Table` (×2), 2 VRAM fills, 1,984 words written to VRAM and 1,984 words read back, and stopped at `0x80036CE4`:

```
stop: error at 80036ce4: call to 00008df0, where no function is known (from 80036ce4)
  called from: 80036CD8 < 80036AB4 < 80062370 < 800628B4 < 80018BA0 < 8002E90C < 8001245C < 80012540
```

At the stop, `a0 = 0`, `a1 = 0x22` (34 bytes), `a2 = 0x80185F1A`, `a3 = 0x22`, `t1 = 0x00008DF0` — `TOP00.EXE`'s PSY-Q `libpad` (`0x80036AB4` → `0x80036CD8`, immediately after `GetB0Table`) is jumping into a BIOS `B0` kernel table entry (`0x00008DF0`), the exact same pattern OpenMKSF resolved by wiring `libpad` natively onto `psyq-recomp/runtime/libpad.c`.

## Next steps

1. Wire `TOP00.EXE`'s `libpad` boundary (`0x80036AB4` / `PadInitDirect`, `PadStartCom`, etc.) to `psyq-recomp/runtime/libpad.c` in `src/` and `config/top00.json`, then run `TOP00.EXE` through intro movies (`OPENL.STR`/`OPENS.STR`) and the title/mode select menu.
2. Run first headless checks on `ez00`, `rpg00`, `batflg00`, and `batpnl00`, and inspect what `EZ00.EXE` loads/copies to `0x801F9DE8..0x801FF000` (pointer at `0x80013EC4`).
3. Map and replace the shared PSY-Q v1.86/v1.140 library boundaries across all five mode executables (`libpad`, `libcd_direct`, `libmcrd`, `libgpu_direct`, `libpress`, `libspu`, `libetc`) to switch off the baseline device models family by family, and add native multi-EXE dispatch for `LoadAndExecute` (`TOP00` ↔ `EZ00` / `RPG00` / `BATFLG00` / `BATPNL00`).
