# Library calls, compared with the originals

The scripts here list calls to PSY-Q library functions. The toolkit's [`compare_calls.py`](https://github.com/CodaLilitari/psyq-recomp#check-a-replacement-against-the-original) makes them twice, once to the library code in your copy of the game and once to the native functions that replace it, and prints every difference in what they answer, write, draw or play. Give it a program's names first, then the calls:

```sh
python -B psyq-recomp/tools/compare_calls.py --exe ../psx-work/ehrgeiz/extracted/EZ00.EXE --config config/ez00.json --src src --src src/ez00 --partial --script probes/ez00.txt --script probes/more.txt
```

It builds both sides from your disc's files, so keep `build/compare-calls` private.

| Script | What it calls |
| --- | --- |
| `boot.txt`, `top00.txt`, `ez00.txt`, `rpg00.txt`, `batflg00.txt`, `batpnl00.txt` | Nothing. These name each program's library functions. |
| `more.txt` | Root counters, forward ordering tables, `DrawOTagEnv`, the second image functions, `GetODE`, noise, reverb by voice, envelopes |
| `stop.txt` | `StopCallback`, and the other callback functions while it holds |
| `disc.txt` | `CdRead`, `CdReset` and `CdFlush`. Needs `--disc` with your BIN. |
| `stream.txt` | The movie functions, on the first frames of `OPENS.STR`. Needs `--disc` too. |
| `pads.txt` | `InitTAP` and `StartTAP` with one controller |
| `sequencer.txt` | `SsInit`, whose last step is [src/sequencer.c](../src/sequencer.c) |

These are the calls that *Special Forces* does not make. For the rest, use [OpenMKSF's scripts](https://github.com/CodaLilitari/OpenMKSF/tree/main/probes): `libetc.txt`, `libgpu.txt`, `libpress.txt`, `libspu.txt` and `libcd.txt`. `--partial` leaves out what this game has no name for.

The toolkit's [`compare_streams.py`](https://github.com/CodaLilitari/psyq-recomp#check-a-replacement-against-the-original) makes up movies and plays them to both sides. It needs no disc:

```sh
python -B psyq-recomp/tools/compare_streams.py --exe ../psx-work/ehrgeiz/extracted/TOP00.EXE --config config/top00.json --src src --src src/top00 --script probes/top00.txt
```

## Known differences

`compare_streams.py` found no difference in 1,000 movies with each of the five larger programs (22 December 2026). Every script matched too, in every program that has the library, apart from these:

- **`libetc.txt`**: after `ResetCallback`, root counter 1's mode is 107h in the original and 100h in ours. This version of the library has the counter wait for the first vertical blank. Our timers do not model that wait, so the counts agree.
- **`libspu.txt`**: `SpuSetVoiceAttr` turns a note into a slightly lower pitch than ours (0EF4h against 0F1Ah for a semitone down). In all the fights, menus, quest and minigame play we logged, the game passes a pitch and never a note.
- **`libcd.txt`**: `CdReadSync` answers below 0 when no read was started. The script starts one with `CdReadFile`, which this game does not have. In `TOP00.EXE` one `peek` also shows the program's own variables, which reach into the script's scratch memory.
