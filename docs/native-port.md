# Native game code in v0.8.0

**Native Versus** runs the [match](native-versus.md), poses and collision for 17 fighters in [all eleven US arenas](arenas.md) directly from disc data. It needs neither generated game code nor the compiler toolkit. The [scripted comparisons](native-versus.md#compare-against-the-us-player) use the recompiled player to check the native engine. The [v0.8.0 results](releases/v0.8.0-checks.json) distinguish recorded US fights from CPU matches across the 44 outfits.

The [duel](../src/engine/duel.c) and [match](../src/versus/play.c) now handle [movement and attack choices](native-versus.md#more-inputs), projectile exchanges, linked throws, breakfalls and wake-ups through a [deciding round](native-versus.md#deciding-round-three) and [rematch](native-versus.md#comparing-full-rematches). The [comparison set](native-versus.md#combat-comparisons) covers 4,245 recordings, including the [156 original cases](releases/v0.7.0-arenas.json). The [gallery](screenshots/README.md#native-combat) includes inputs for the packaged native player.

**Play (recompiled)** uses native PSY-Q services and runs translated PlayStation game logic. The System 12 editions use the [shared ROM reader and compiler target](https://github.com/CodaLilitari/psyq-recomp/blob/v0.1.0-preview.6/docs/system12.md) with a [game-specific board adapter](../src/arcade/s12_glue.c). The [portable C11 engine](../src/engine) decodes game data. It also reads selected PlayStation fighter meshes and prepares [lighting and smoother joints](fighter-detail.md) from a pose. These additions operate at display time. The existing comparisons below still measure the decompression calls. The same texture decoder runs in the standalone catalog check below. See the [roadmap](roadmap.md) for the remaining work.

## Standalone fighter

The [native viewer](native-fighter.md) is built from the C11 engine and a small host application. It reads the US disc, reconstructs the skeleton from bind vectors, samples and blends motion and renders both outfits of Koji. Its [pose check](native-fighter.md#checking-the-result) measures camera-space vertices separately from the compression tests below. The viewer can run without a reference build. In the full players, [Fighter detail](fighter-detail.md) still operates on poses from the game.

## Which calls moved?

The [engine ledger](../data/engine-boundary.tsv) links the config addresses, C functions and measured cases. These addresses belong to the named program in memory. They are not disc offsets.

| Program | Native texture block | Native LZSS archive | Calls observed in the comparison |
| --- | --- | --- | --- |
| US EZ00.EXE | `0x8006df00` | — | 370 texture |
| US RPG00.EXE | `0x8002599c` | — | 688 texture |
| US BATFLG00.EXE | `0x80025154` | — | 260 texture |
| US BATPNL00.EXE | `0x80025270` | — | 240 texture |
| System 12 EG2/VER.A | `0x8007c2b0` | `0x800c0680` | 827 texture, 11 archive |
| System 12 EG3/VER.A | `0x8007c2b0` | `0x800c0680` | 827 texture, 11 archive |

The totals include end-of-stream calls. The System 12 function at `0x8007c0a4` initializes a stream. The block decoder does the work. The checks did not establish a live PlayStation LZSS path or a texture replacement in SLUS_008.09 or TOP00.EXE. No replacement is enabled there.

- [texture.c](../src/engine/texture.c) consumes a bounded byte stream and a cache. It handles raw words, 4-, 8- and 16-bit symbols, runs, cache references and partial final blocks. Invalid data leaves the cursor unchanged.
- [archive.c](../src/engine/archive.c) handles literals and overlapping matches with a caller-supplied 1,024-byte history. It reports consumed bits and token counts. The caller supplies the output capacity.
- [catalog.c](../src/engine/catalog.c) reads the two record layouts and checks PACK offsets. [allbin.c](../src/engine/allbin.c) checks the locally generated geometry index, including duplicate IDs, overlaps and extents. The [fighter adapter](../src/arcade_assets.c) checks the members before modifying its table. Appended sectors map beyond the US disc at LBA 296584. This keeps the actual RPG00.EXE at LBA 11060 and RPGBIN.BIN at LBA 11378 accessible.

The implementation uses the [existing format readers](../tools/arcade_rom.py), [disc survey](../data/disc-files-us.tsv), [board survey](../data/arcade-eg2.json) and observations from local programs and invented inputs. The portable sources need only the C library. The [compatibility adapter](../src/archive_bridge.c) is responsible for mapping memory and scheduling device events during a decode. Service time uses observed work per token, run, cache hit, block and word crossing. These are deterministic estimates for the current runtime. They are not hardware cycle measurements.

## Three checks of the same run

[check_native.py](../tools/check_native.py) starts a new process for each pass. Use the raw headless players' `--option archive=...` argument to reproduce an individual mode.

1. **reference** runs the locally translated original.
2. **compare** decodes into separate buffers and calls the original once. The texture check compares the block, its return values, read cursor, bit queue and cache. The LZSS check compares the returned length, decoded bytes and complete history.
3. **trace** runs the portable decoders and records each invocation. Both this pass and compare fail on an unsupported caller. Normal **native** mode is quieter and allows fallback for unrecognized callers.

The [six v0.8.0 results](releases/v0.8.0-native.json) reproduce the [v0.7.0 results](releases/v0.7.0-native.json). They match on call sequences between the two instrumented passes and on final frame, full audio, RAM, VRAM and virtual time across all three. That covers 3,212 texture calls and 22 LZSS calls. It does not establish parity for every game mode, every frame, or every internal register. The [stock suite](../data/runs-us.json) checks a further set of gameplay outcomes. No reference value was changed to accept the replacements.

To repeat the comparisons, clone recursively, use Python 3.10 or later and a C11 compiler, and keep the work directories outside Git. Here `HOME_DIR` is the installed OpenEhrgeiz/us folder, `WORK` a private development directory, and the two ZIP variables point to your own arcade archives. Omit either family of inputs to check just the other one.

~~~sh
python3 -B tools/check_runs.py --exes "$HOME_DIR/game" --disc "$HOME_DIR/game/disc.bin" \
  --work-dir "$WORK/psx" --output "$WORK/runs"
python3 -B tools/build_arcade_target.py --arcade-zip "$WORLD" --target headless --work-dir "$WORK/eg2"
python3 -B tools/build_arcade_target.py --arcade-zip "$WORLD" --clone-zip "$USA" \
  --target headless --work-dir "$WORK/eg3"
python3 -B tools/check_native.py --psx-work "$WORK/psx" --exes "$HOME_DIR/game" \
  --disc "$HOME_DIR/game/disc.bin" --arcade-work "$WORK/eg2" --arcade-work "$WORK/eg3"
~~~

The last command prints numeric summaries and hashes. Its captures exist only in a temporary folder. Keep the stock run captures and all generated players private.

## Standalone catalog

[The C reader](../tools/native_catalog.c) opens the installed disc or board data in read-only mode. It can be built without the submodule, emulator, recompiler, translated sources or the game players. The following commands run from the source root with `WORK` set to an existing absolute directory outside the checkout.

~~~sh
cc -std=c11 -O2 -I src src/engine/catalog.c src/engine/texture.c tools/native_catalog.c -o "$WORK/catalog"
(cd "$HOME_DIR/game" && "$WORK/catalog" psx)
(cd "$HOME_DIR/arcade-eg2" && "$WORK/catalog" arcade)
(cd "$HOME_DIR/arcade-eg3" && "$WORK/catalog" arcade)
~~~

Each numeric row gives the ID, sector, flags, size, raw fingerprint, member count, decoded stream count, decoded byte count, decoded fingerprint and rejected candidate count. These FNV fingerprints are for comparison only. The tool exports no pictures, sound, game instructions or extracted files.

[check_assets.py](../tools/check_assets.py) builds that reader temporarily, checks the media SHA-256 values and compares the rows against independent Python parsing. Run `python3 -B tools/check_assets.py --home "$HOME_DIR"` to check the installed editions. The [v0.8.0 Windows and Linux catalogs](releases/v0.8.0-catalog.json) match on 576 console entries and 700 entries in each arcade edition, including the index hashes and decoded byte counts.

| Data | Entries | PACK containers | Members | DF0B streams | Decoded bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| US PlayStation | 576 | 327 | 5,372 | 3,486 | 10,112,876 |
| Arcade World | 700 | 164 | 3,264 | 1,686 | 8,533,084 |
| Arcade US | 700 | 164 | 3,264 | 1,686 | 8,533,084 |

The US directory starts at file offset `0xd6398` in EZ00.EXE. It ends after 576 nonempty entries. The next seven records have zero length. The arcade reader covers ALLBIN, ALLBIN2 and ALLBINP. It accepts the PACK layout with an explicit final offset, checks one level of members and counts word-aligned DF0B streams with a nonzero length. Other layouts remain opaque. Matching arcade asset results do not imply compatible executable revisions.

For tests without media, use `python -B -m unittest discover tests`. [Archive and mixer tests](../tests/test_engine.py) use synthetic inputs. [Texture and catalog tests](../tests/test_texture.py) cover 224 multi-mode stream fixtures, partial reads, invalid indices and member offsets.
