# Fighter detail and smoothing

**Try Zack against Cloud first.** Use the US PlayStation disc and, if you have it, the World archive `ehrgeiz.zip`. With **Restored geometry** on, Cloud can use his System 12 model. Zack keeps his PlayStation face, hair, clothes and moves. The two new options bring out the surfaces on his shoulder plates, belt and gloves and steady his outline in motion.

| Koji attacking · Both off | Fighter detail and Smooth fighters on |
| --- | --- |
| [![Koji attacking with the standard Enhanced PSX settings](screenshots/fighter-koji-before.png)](screenshots/fighter-koji-before.png) | [![Koji attacking with lighting and smoothing enabled](screenshots/fighter-koji-after.png)](screenshots/fighter-koji-after.png) |

[Compare Zack, Koji and Sephiroth at full size](screenshots/README.md#fighter-comparisons). Both sides keep the same HD textures setting and restored arcade opponent. Look at Koji’s bent knee and elbow.

## Turn it on or off

1. In the [Windows](windows-launcher.md#first-run) or [Linux](linux-launcher.md#first-run) launcher, select **Enhanced PSX** and open **Files and options**.
2. Leave **HD textures** on for the material changes. Check **Fighter detail**, **Smooth fighters** or both. Both start off on a new profile. If you used v0.5.0, the launcher keeps your saved choices.
3. Choose **Set up and play** on first use. If the edition is installed, choose **Apply and play**, or **Apply options** to save the choices for later. The first setup after an upgrade regenerates the packs from your installed files.
4. Start a local fight with a supported outfit. Compare the two looks by clearing the switches and reopening the game. The options do not change your saves.

| Switch | What to look for |
| --- | --- |
| **Fighter detail** | Light follows the planes of the moving body. With **HD textures** enabled, compatible higher-resolution details and subtle material adjustments are visible too. Try Zack's equipment, Vincent's cape or Sephiroth's hair. |
| **Smooth fighters** | Fractional screen positions make small movements less jerky. On Koji, look at the contours of his elbows and knees when bent. Only those joints get a rounding pass. |
| **HD textures** or **F6** | Toggle external textures on the GPU. F6 leaves lighting and smoothing in place. Turn off **Fighter detail** in the launcher to return to the ordinary texture pack. |
| **Restored geometry** | With the World archive, this loads the [shared arcade models and stages](arcade-assets.md#textures-and-geometry). It works independently of the two fighter switches. |

**The disc alone works.** The World archive adds another source of matching artwork. No second PlayStation pressing, US arcade clone or download is needed for either switch. Use **PlayStation** for the original console presentation. The launchers leave these effects out of online sessions. They also have no effect in the CPU renderer, Quest, the minigames or either System 12 game.

## Which fighters change?

The selection covers 14 combat outfits. The record numbers below are local PlayStation `ALLBIN.BIN` entries, useful for checking the builder. The changes do not unlock a character or costume.

| Fighter | Costume | Records | Source of any larger detail |
| --- | --- | --- | --- |
| Zack Fair | First and second | 234, 237 | Matching equipment from Cloud's World outfits |
| Koji Masuda | First and second | 204, 207 | Higher-detail PlayStation record 205 |
| Sephiroth | First and second | 198, 201 | Original costume art |
| Vincent Valentine | First and second | 222, 225 | Original costume art |
| Clair Andrews | First and second | 210, 213 | Original costume art |
| Han Daehan | Third | 252 | Selected World tiles |
| Inoba | Third | 261 | Selected World tile |
| Yoko Kishibojin | Third | 231 | Selected World tiles |
| Cloud Strife | Third | 246 | Selected World tile |

**Yuffie and the other six third outfits keep their existing appearance.** The earlier comparisons gave little reason to alter them. Matching fighters from the arcade also keep their original arcade appearance when restored. A costume can share a mesh with another outfit, so the display code checks the costume itself before adjusting a pose.

## How it works

The [builder](../tools/build_fighter_detail.py) reads the verified US combat records during Enhanced PSX setup. It writes a local `detail/fighters.bin` table containing the original mesh data, texture rectangles and an identifying hash of the first tile for each outfit. The [native reader](../src/engine/fighter.c) checks the table, parts, transform counts, indices and texture bounds. The local `detail/fighters.json` records the source of each texture. Keep these files private with the rest of the installation.

A small list of known pairs controls which higher-resolution pieces may transfer. Each must be larger, have a normalized correlation of at least 0.93 and a mean absolute error of at most 10 after resizing for comparison. The builder keeps the original tile when any check fails. It processes 140 tiles across the 14 outfits, preserving transparency and applying individual color adjustments. The US disc provides 12 larger matches. With the World archive, the total is 35. The ordinary HD pack remains separate.

The [EZ00 adapter](../src/fighter_bridge.c) observes projected points through the [toolkit callbacks](https://github.com/CodaLilitari/psyq-recomp/blob/9768e420671e3415d8ab076cc3177f7234740beb/docs/presentation.md). It checks a costume's raw palette indices, including the offset for player two, then matches the transformed mesh to screen coordinates and UVs. Palette animation during a hit can change colors without changing those indices. Each side needs at least 20 candidate triangles and at least 90% coverage for shading. Smoothing requires a complete, stable match. An uncertain pose can briefly fall back to the original shape.

The [portable pose code](../src/engine/pose.c) derives surface normals from the current 3D pose. For Koji it joins coincident vertices, computes a subdivision step around the elbows and knees, then projects the new positions. The adapter can fill a small gap at a bent joint with a neighboring face from the same mesh. Texture bounds let the GPU find images even when the game uploaded them in strips.

Only the displayed triangles change. The game still supplies the skeleton, animation, camera and draw order. Game logic, hitboxes and the original commands used for VRAM readback stay on their existing paths. For independent animation playback see [Native fighter](native-fighter.md). That separate viewer solves and draws Koji directly from the disc with its own camera.

## Reproduce it from source

Use the [enhancement pack instructions](arcade-assets.md#build-enhancement-packs). With the same shell variables, replace the ordinary `--texture-pack` argument of the local EZ00 launch with the following options.

```sh
--texture-pack "$WORK/arcade/detail" \
--option "fighter_pack=$WORK/arcade/detail/fighters.bin" \
--option fighter_style=both
```

Use `fighter_style=detail` for materials and lighting only. Use `fighter_style=smooth` with the ordinary `texpack` for smoothing only. Omit both fighter options to restore the old behavior. For a diagnostic run add `--option fighter_trace=1` and inspect the per-side matched, stable, subdivided and closed counts. Do not include the raw game files or the generated packs in a report.

For packaged command-line play use `--edition enhanced --play --fighter-detail --smooth-fighters`. The two flags are independent. The GUI retains your saved preferences.
