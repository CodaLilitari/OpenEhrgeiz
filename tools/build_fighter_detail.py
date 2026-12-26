"""Build the optional Enhanced PSX fighter pack from the player's verified US data.

The ordinary HD pack remains independently selectable. The packaged launcher
calls build() inside its staging directory. No third-party image library.
"""
from __future__ import annotations

from dataclasses import replace
import json
from pathlib import Path
import shutil
import struct

import arcade_rom as ar
import build_arcade_texpack as tx
from arcade_cache import complete_pack

# US EZ00 combat records. Only the four reviewed third costumes are included.
RECORDS = (198, 201, 204, 207, 210, 213, 222, 225, 234, 237, 252, 261, 231, 246)
# Index in the decoded ROBTEX stream, counting images only. Keep faces, hair,
# skin and outfit colors when the source differs, even for high visual correlation.
ZACK_EQUIPMENT = (10, 8, 4, 7, 6, 1, 3, 0)
DONORS = {
    204: {k: (205, k) for k in range(9)},
    207: {k: (205, k) for k in (0, 3, 4)},
    234: {k: (10062, i) for k, i in enumerate(ZACK_EQUIPMENT)},
    237: {k: (10065, i) for k, i in enumerate(ZACK_EQUIPMENT)},
    252: {3: (10009, 10), 4: (10012, 5)},
    261: {0: (10027, 1)},
    231: {3: (10054, 9), 5: (10054, 7), 8: (10054, 1)},
    246: {2: (10063, 9)},
}


def display_flags(root: Path, textures, detail, smooth, online=False, ordinary="textures"):
    """Share one selection policy across the packaged and source launchers."""
    if online:
        detail = smooth = False
    flags = ["--texture-pack", (root / ("detail" if detail else ordinary)).as_posix()] if textures else []
    if detail or smooth:
        style = "both" if detail and smooth else "detail" if detail else "smooth"
        flags += ["--option", "fighter_pack=" + (root / "detail/fighters.bin").as_posix(),
                  "--option", "fighter_style=" + style]
    return flags


def tone(record, index, c, value):
    """Conservative curves in 8-bit color space. Only the specified materials."""
    def highlight(pivot, slope):
        return min(value, pivot + slope * (value - pivot))

    if record == 198:
        if index in (0, 1, 9):
            return highlight(122, .79) * (.974, 1., 1.04)[c]
        if index == 5:
            return (value - 148) * 1.10 + 150
        if index not in (3, 4, 8):
            return value * 1.035
    elif record == 210:
        if index in (0, 3, 5, 7, 9):
            return highlight(120, .82) * (1., .975, 1.)[c]
        if index in (1, 2):
            return value * 1.03
    elif record == 222:
        if index == 14:
            return value * (1.07, 1.07, 1.15)[c] + (6, 7, 10)[c]
        if index in (2, 5, 9, 11, 13):
            return value * (1.27, 1.06, 1.06)[c] + (1, 2.5, 2.5)[c]
        if index in (4, 7, 8, 10):
            return value * 1.10 + 2.5
    elif record == 204:
        if index in (2, 7):
            return value * 1.10 + 1
        if index == 6:
            return value * 1.055 - 9
        if index in (3, 8):
            return (value - 118) * 1.025 + 118
    elif record == 234 and index in (0, 1, 3, 5, 6):
        return (value - 39) * 1.09 + 39
    elif record in (213, 231, 261):
        return highlight(152, .885)
    elif record in (237, 246):
        return (value - 40) * 1.035 + 40
    elif record == 201:
        return highlight(156, .91)
    return value


def material(record, index, tile):
    """Keep the center of a texel sharp under bilinear filtering. Ignore invisible neighbors."""
    w, h, data = tile.w, tile.h, tile.rgba
    factor = 2 if record in (204, 207, 234, 237) else 3
    if not (0 < w <= 512 and 0 < h <= 512 and len(data) == w * h * 4):
        raise ValueError("Invalid fighter texture dimensions")
    lut = [[tone(record, index, c, x) for x in range(256)] for c in range(3)]
    result = bytearray()
    for y in range(h):
        line = bytearray()
        for x in range(w):
            p = 4 * (y * w + x)
            color = bytearray(data[p:p+4])
            if color[3]:
                r = g = b = weight = 0
                for j in range(max(0, y-1), min(h, y+2)):
                    for i in range(max(0, x-1), min(w, x+2)):
                        k = 4 * (j*w+i)
                        if data[k+3]:
                            s = (1 + (i == x)) * (1 + (j == y))
                            weight += s
                            r += data[k] * s
                            g += data[k+1] * s
                            b += data[k+2] * s
                for c, total in enumerate((r, g, b)):
                    v = color[c]
                    change = max(-5., min(5., .22 * (v - total / weight)))
                    color[c] = min(255, max(0, int(lut[c][v] + change + .5)))
            line.extend(color * factor)
        result.extend(line * factor)
    return w * factor, h * factor, bytes(result)


def _weights(n, size):
    """Triangle kernel at pixel centers, widened for minification. Use integer weights."""
    radius = 2 * max(size, n)
    for j in range(size):
        center = (2*j+1)*n - size
        low = max(0, (center-radius)//(2*size) + 1)
        high = min(n, (center+radius-1)//(2*size) + 1)
        yield [(i, radius-abs(2*i*size-center)) for i in range(low, high)]


def compare(source, other):
    """Use identical samples on development machines and in both offline packages.

    Only the comparison is resampled. The chosen image keeps its actual source pixels.
    """
    columns = list(_weights(other.w, source.w))
    rgba = bytearray()
    for row in _weights(other.h, source.h):
        for col in columns:
            total = r = g = b = 0
            for y, wy in row:
                for x, wx in col:
                    p = 4 * (y*other.w+x)
                    w = wy * wx * other.rgba[p+3]
                    total += w
                    r += w * other.rgba[p]
                    g += w * other.rgba[p+1]
                    b += w * other.rgba[p+2]
            if total:
                rgba.extend((v + total//2)//total for v in (r,g,b))
                rgba.append(255)
            else:
                rgba.extend(bytes(4))
    return tx.tile_similarity(source, replace(other, w=source.w, h=source.h, rgba=bytes(rgba)))


def choose(record, index, source, images, has_board):
    pair = DONORS.get(record, {}).get(index)
    if pair and (pair[0] < 10000 or has_board):
        other = images(pair[0])[pair[1]]
        if other.w * other.h > source.w * source.h:
            ncc, mae = compare(source, other)
            if ncc >= .93 and mae <= 10.0:
                return other, {"record": pair[0], "image": pair[1], "ncc": round(ncc, 4), "mae": round(mae, 2)}
    return source, None


@complete_pack
def build(allbin, toc, roms, ordinary: Path, out_dir: Path):
    """Create one collision-free lookup directory and a separate model file for the native reader."""
    dest = out_dir
    cache = {}

    def members(record):
        raw = (tx.read_psx_entry(allbin, toc, record) if record < 10000 else ar.read_archive_entry(roms, record))
        pack = ar.unpack_pack(raw)
        if not pack or len(pack) < 3:
            raise ValueError(f"Invalid fighter record {record}")
        return pack

    def images(record):
        if record not in cache:
            cache[record] = tx.decode_robtex_tiles(str(record), ar.parse_robtex(members(record)[2]))
        return cache[record]

    body = bytearray(struct.pack("<4sI", b"EFP1", len(RECORDS)))
    result = {}
    for record in RECORDS:
        pack = members(record)
        model = ar.decompress_df0b(pack[0])
        tiles = ar.parse_robtex(pack[2])
        pixels = [t for t in tiles if t.type != 256]
        if not pixels or len(pixels) > 32 or any(t.type != 1 or t.x+t.w16 > 64 or t.y+t.h > 256 for t in pixels):
            raise ValueError(f"Unexpected combat atlas for {record}")
        # The first tile's complete palette-index stream distinguishes similar
        # outfits and stays constant while the game animates the colors.
        key = tx.fnv1a_bytes(tx.FNV1A_OFFSET, pixels[0].data)
        body += struct.pack("<IIIQ", record, len(pixels), len(model), key)
        for t in pixels:
            body += struct.pack("<4H", 2*t.x, t.y, 2*t.w16, t.h)
        body += model
        for index, original in enumerate(tx.decode_robtex_tiles(str(record), tiles)):
            tile, donor = choose(record, index, original, images, roms is not None)
            key = f"{original.fnv1a:016x}"
            if key in result:
                raise ValueError(f"Ambiguous fighter texture {key}")
            w, h, rgba = material(record, index, tile)
            name = f"{key}_{w}x{h}.png"
            tx.write_png_rgba(dest / name, w, h, rgba)
            result[key] = dict(record=record, image=index, file=name, source=donor)
    if len(body) > 1024 * 1024:
        raise ValueError("Fighter table exceeds the native reader limit")
    # The renderer scans recursively. Use a sibling directory and copy only
    # the baseline entries whose hashes have no opt-in variant.
    for path in ordinary.glob("*.png"):
        if path.name.split("_", 1)[0] not in result:
            shutil.copyfile(path, dest / path.name)
    (dest / "fighters.bin").write_bytes(body)
    report = dict(schema=1, records=RECORDS, entries=result)
    (dest / "fighters.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf8")
    return report
