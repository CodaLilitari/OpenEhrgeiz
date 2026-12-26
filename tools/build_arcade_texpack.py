#!/usr/bin/env python3
"""Clean-room Ehrgeiz Arcade -> psyq-recomp HD Texture Pack builder (Path a).

Read-only on user-supplied PSX US (SLUS-00809) disc image and optional Namco
System 12 arcade ROM archive (ehrgeiz.zip / ehrgeizua.zip). Writes output PNGs
strictly to an external `--out` directory (never inside git).

Zero third-party dependencies required (Python 3.10+ stdlib only; uses Pillow
automatically for faster resampling if installed, with pure-Python fallback).

Computes exact 64-bit FNV-1a sub-rect hashes matching
`psyq-recomp/runtime/gpu_hw.c:615-648, 840-878`:
  - 5-byte header: [tw_lo, tw_hi, th_lo, th_hi, depth_bits]
    (depth_bits: 0 = 4bpp, 1 = 8bpp, 2 = 15bpp)
  - Body: tw * th * 2 bytes of CLUT-decoded little-endian uint16 BGR555+STP
    texels (`cpu_fetch_psx_texel`).
  - PNG RGBA8 encoding: hw == 0 -> (0, 0, 0, 0); else 5->8 bit expansion
    `(c << 3) | (c >> 2)` with alpha = 255.

Usage:
    python3 -B tools/build_arcade_texpack.py \\
        --psx-disc "/path/to/Ehrgeiz - God Bless the Ring.bin" \\
        --arcade-zip "/path/to/ehrgeiz.zip" \\
        --out "/path/to/external/texpack"
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import hashlib
import json
import math
from pathlib import Path
import struct
import sys
import zlib

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))
for _cand in (ROOT / "psyq-recomp" / "tools", ROOT.parent / "psyq-recomp" / "tools"):
    if (_cand / "psxdisc.py").is_file():
        sys.path.insert(0, str(_cand))
        break

import arcade_rom as ar  # noqa: E402
from arcade_cache import complete_pack, external  # noqa: E402
try:
    import psxdisc  # noqa: E402
except ImportError:
    psxdisc = None  # type: ignore[assignment]

try:
    from PIL import Image as _PILImage  # type: ignore[import-not-found]
except ImportError:
    _PILImage = None

FNV1A_OFFSET = 0xCBF29CE484222325
FNV1A_PRIME = 0x100000001B3
MASK64 = 0xFFFFFFFFFFFFFFFF

EZ00_TOC_FILE_OFF = 0xD6398
EZ00_TOC_COUNT = 576


@dataclass(frozen=True)
class DecodedTile:
    label: str
    tile_idx: int
    w: int
    h: int
    depth_bits: int
    hw_bytes: bytes
    rgba: bytes
    fnv1a: int
    unique_colors: int


def fnv1a_bytes(h: int, data: bytes) -> int:
    """Exact 64-bit FNV-1a matching psyq-recomp/runtime/gpu_hw.c:615-622."""
    for b in data:
        h ^= b
        h = (h * FNV1A_PRIME) & MASK64
    return h


def gpu_hw_tex_hash(tw: int, th: int, depth_bits: int, decoded_hw_le: bytes) -> int:
    """Exact sub-rect FNV-1a hash matching gpu_hw.c:840-856."""
    hdr = struct.pack("<HHB", tw, th, depth_bits & 3)
    h = fnv1a_bytes(FNV1A_OFFSET, hdr)
    return fnv1a_bytes(h, decoded_hw_le)


def hw_bytes_to_rgba(decoded_hw_le: bytes) -> tuple[bytes, int]:
    """Convert LE uint16 BGR555+STP stream to RGBA8 matching gpu_hw.c:860-870."""
    n = len(decoded_hw_le) // 2
    out = bytearray(n * 4)
    uniq: set[int] = set()
    unpack = struct.unpack_from
    for i in range(n):
        hw = unpack("<H", decoded_hw_le, i * 2)[0]
        if hw == 0:
            continue
        uniq.add(hw)
        r5 = hw & 31
        g5 = (hw >> 5) & 31
        b5 = (hw >> 10) & 31
        o = i * 4
        out[o] = (r5 << 3) | (r5 >> 2)
        out[o + 1] = (g5 << 3) | (g5 >> 2)
        out[o + 2] = (b5 << 3) | (b5 >> 2)
        out[o + 3] = 255
    return bytes(out), len(uniq)


def write_png_rgba(path: Path, width: int, height: int, rgba: bytes) -> None:
    """Write an 8-bit RGBA PNG using pure Python stdlib (zero external deps)."""
    if len(rgba) != width * height * 4:
        raise ValueError(f"RGBA size mismatch: {len(rgba)} != {width * height * 4}")

    def chunk(ctype: bytes, body: bytes) -> bytes:
        crc = zlib.crc32(ctype)
        crc = zlib.crc32(body, crc) & 0xFFFFFFFF
        return struct.pack(">I", len(body)) + ctype + body + struct.pack(">I", crc)

    stride = width * 4
    raw = bytearray((stride + 1) * height)
    for y in range(height):
        dst = y * (stride + 1)
        raw[dst] = 0  # filter type 0 (None)
        raw[dst + 1 : dst + 1 + stride] = rgba[y * stride : (y + 1) * stride]

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    idat = zlib.compress(bytes(raw), level=6)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", idat) + chunk(b"IEND", b"")
    path.write_bytes(png)


def decode_robtex_tiles(label: str, tiles: list[ar.RobTexTile]) -> list[DecodedTile]:
    """Decode every non-CLUT ROBTEX tile to BGR555+STP halfwords, RGBA8, and gpu_hw FNV-1a."""
    cluts = [t for t in tiles if t.type == 256]
    fallback = cluts[0] if cluts else None
    out: list[DecodedTile] = []
    t_idx = 0
    for i, t in enumerate(tiles):
        if t.type == 256:
            continue
        c = tiles[i + 1] if (i + 1 < len(tiles) and tiles[i + 1].type == 256) else fallback
        pal = [0] * 256
        if c is not None:
            cnt = min(256, len(c.data) // 2)
            pal[:cnt] = struct.unpack_from(f"<{cnt}H", c.data, 0)

        if t.type == 1:  # 8bpp
            depth_bits = 1
            tw, th = t.w16 * 2, t.h
            hw_arr = [pal[b] for b in t.data]
        elif t.type == 0:  # 4bpp
            depth_bits = 0
            tw, th = t.w16 * 4, t.h
            hw_arr = []
            for b in t.data:
                hw_arr.append(pal[b & 0xF])
                hw_arr.append(pal[(b >> 4) & 0xF])
        else:  # 15bpp direct
            depth_bits = 2
            tw, th = t.w16, t.h
            hw_arr = list(struct.unpack_from(f"<{tw * th}H", t.data, 0))

        hw_bytes = struct.pack(f"<{len(hw_arr)}H", *hw_arr)
        rgba, uniq = hw_bytes_to_rgba(hw_bytes)
        h = gpu_hw_tex_hash(tw, th, depth_bits, hw_bytes)
        out.append(DecodedTile(label, t_idx, tw, th, depth_bits, hw_bytes, rgba, h, uniq))
        t_idx += 1
    return out


def decode_tim_tile(label: str, tim: ar.TimImage, clut_row: int = 0) -> DecodedTile | None:
    """Decode a PSX TIM image (4/8/15bpp) to exact BGR555+STP halfwords, RGBA8, and FNV-1a."""
    if tim.bpp not in (4, 8, 15) or tim.w_px > 256 or tim.h > 256:
        return None
    stride = tim.w16 * 2
    pdata = tim.pdata
    if tim.bpp == 4:
        depth_bits = 0
        pal = [0] * 16
        if tim.clut is not None:
            base = clut_row * tim.clut.w * 2
            n = min(16, (len(tim.clut.data) - base) // 2)
            if n > 0:
                pal[:n] = struct.unpack_from(f"<{n}H", tim.clut.data, base)
        hw_arr = []
        for y in range(tim.h):
            row = y * stride
            for x in range(tim.w_px):
                b = pdata[row + (x >> 1)]
                hw_arr.append(pal[(b >> 4) if (x & 1) else (b & 0xF)])
    elif tim.bpp == 8:
        depth_bits = 1
        pal = [0] * 256
        if tim.clut is not None:
            base = clut_row * tim.clut.w * 2
            n = min(256, (len(tim.clut.data) - base) // 2)
            if n > 0:
                pal[:n] = struct.unpack_from(f"<{n}H", tim.clut.data, base)
        hw_arr = []
        for y in range(tim.h):
            row = y * stride
            for x in range(tim.w_px):
                hw_arr.append(pal[pdata[row + x]])
    else:
        depth_bits = 2
        hw_arr = list(struct.unpack_from(f"<{tim.w_px * tim.h}H", pdata, 0))

    hw_bytes = struct.pack(f"<{len(hw_arr)}H", *hw_arr)
    rgba, uniq = hw_bytes_to_rgba(hw_bytes)
    h = gpu_hw_tex_hash(tim.w_px, tim.h, depth_bits, hw_bytes)
    return DecodedTile(label, 0, tim.w_px, tim.h, depth_bits, hw_bytes, rgba, h, uniq)


def _resize_rgba(rgba: bytes, sw: int, sh: int, dw: int, dh: int) -> bytes:
    """Resize RGBA8 bytes (uses Pillow bilinear when installed, else stdlib bilinear)."""
    if sw == dw and sh == dh:
        return rgba
    if _PILImage is not None:
        im = _PILImage.frombytes("RGBA", (sw, sh), rgba)
        return im.resize((dw, dh), _PILImage.Resampling.BILINEAR).tobytes()
    out = bytearray(dw * dh * 4)
    sx_step = sw / dw
    sy_step = sh / dh
    for y in range(dh):
        fy = (y + 0.5) * sy_step - 0.5
        y0 = max(0, min(sh - 1, int(math.floor(fy))))
        y1 = min(sh - 1, y0 + 1)
        wy = max(0.0, fy - y0)
        wy0 = 1.0 - wy
        row0 = y0 * sw * 4
        row1 = y1 * sw * 4
        for x in range(dw):
            fx = (x + 0.5) * sx_step - 0.5
            x0 = max(0, min(sw - 1, int(math.floor(fx))))
            x1 = min(sw - 1, x0 + 1)
            wx = max(0.0, fx - x0)
            wx0 = 1.0 - wx
            o = (y * dw + x) * 4
            i00 = row0 + x0 * 4
            i10 = row0 + x1 * 4
            i01 = row1 + x0 * 4
            i11 = row1 + x1 * 4
            w00 = wx0 * wy0
            w10 = wx * wy0
            w01 = wx0 * wy
            w11 = wx * wy
            for c in range(4):
                v = (
                    rgba[i00 + c] * w00
                    + rgba[i10 + c] * w10
                    + rgba[i01 + c] * w01
                    + rgba[i11 + c] * w11
                )
                out[o + c] = int(v + 0.5)
    return bytes(out)


def tile_similarity(psx_tile: DecodedTile, cand_tile: DecodedTile) -> tuple[float, float]:
    """Compute RGB Normalized Cross-Correlation (NCC) and MAE (0..255) after resizing."""
    w, h = psx_tile.w, psx_tile.h
    pb = psx_tile.rgba
    ab = _resize_rgba(cand_tile.rgba, cand_tile.w, cand_tile.h, w, h)
    n = w * h
    cnt = n * 3
    sum_p = 0.0
    sum_a = 0.0
    mae_sum = 0.0
    vp_list = [0] * cnt
    va_list = [0] * cnt
    k = 0
    for i in range(0, n * 4, 4):
        pa = pb[i + 3]
        aa = ab[i + 3]
        pr, pg, pb_ = (pb[i], pb[i + 1], pb[i + 2]) if pa else (0, 0, 0)
        ar_, ag, ab_ = (ab[i], ab[i + 1], ab[i + 2]) if aa else (0, 0, 0)
        vp_list[k] = pr
        va_list[k] = ar_
        vp_list[k + 1] = pg
        va_list[k + 1] = ag
        vp_list[k + 2] = pb_
        va_list[k + 2] = ab_
        sum_p += pr + pg + pb_
        sum_a += ar_ + ag + ab_
        mae_sum += abs(pr - ar_) + abs(pg - ag) + abs(pb_ - ab_)
        k += 3
    mp = sum_p / cnt
    ma = sum_a / cnt
    num = 0.0
    dp = 0.0
    da = 0.0
    for j in range(cnt):
        xp = vp_list[j] - mp
        xa = va_list[j] - ma
        num += xp * xa
        dp += xp * xp
        da += xa * xa
    mae = mae_sum / cnt
    if dp > 1e-6 and da > 1e-6:
        ncc = num / math.sqrt(dp * da)
    else:
        ncc = 1.0 if mae < 8.0 else 0.0
    return ncc, mae


def read_psx_ez00_and_allbin(disc_path: Path) -> tuple[bytes, bytes]:
    """Read EZ00.EXE and ALLBIN.BIN read-only from a US SLUS-00809 .bin or .cue image."""
    if psxdisc is not None:
        with psxdisc.Disc(str(disc_path)) as disc:
            ez00 = disc.read_file(disc.find("/EZ00.EXE"))
            allbin = disc.read_file(disc.find("/ALLBIN.BIN"))
            return ez00, allbin
    # Fallback raw MODE2/2352 Form 1 extractor using verified SLUS-00809 LBAs
    bin_path = disc_path
    if disc_path.suffix.lower() == ".cue":
        bin_path = disc_path.with_suffix(".bin")

    def _read_f1(lba: int, sectors: int) -> bytes:
        out = bytearray(sectors * 2048)
        with open(bin_path, "rb") as f:
            f.seek(lba * 2352)
            for s in range(sectors):
                raw = f.read(2352)
                out[s * 2048 : (s + 1) * 2048] = raw[24 : 24 + 2048]
        return bytes(out)

    return _read_f1(753, 459), _read_f1(1212, 9848)


def parse_psx_toc(ez00: bytes) -> list[tuple[int, int, int, int]]:
    out = []
    for i in range(EZ00_TOC_COUNT):
        w0, w1 = struct.unpack_from("<II", ez00, EZ00_TOC_FILE_OFF + i * 8)
        out.append((i, w0 >> 8, w0 & 0xFF, w1))
    return out


def read_psx_entry(allbin: bytes, toc: list[tuple[int, int, int, int]], entry_id: int) -> bytes:
    _, sec, _, sz = toc[entry_id]
    return allbin[sec * 2048 : sec * 2048 + sz]


def collect_tims(label: str, data: bytes, out: list[tuple[str, ar.TimImage]], depth: int = 0) -> None:
    if len(data) < 20 or depth > 3:
        return
    t = ar.parse_tim(data, 0)
    if t is not None:
        out.append((label, t))
        pos = t.end_offset
        idx = 1
        while pos + 20 <= len(data):
            t2 = ar.parse_tim(data, pos)
            if t2 is None:
                break
            out.append((f"{label}[{idx}]", t2))
            pos = t2.end_offset
            idx += 1
        return
    if len(data) >= 24:
        cnt = struct.unpack_from("<I", data, 0)[0]
        if 1 <= cnt <= 500 and struct.unpack_from("<I", data, 4)[0] == 0x10:
            pos = 4
            found = 0
            for i in range(cnt):
                t = ar.parse_tim(data, pos)
                if t is None:
                    break
                out.append((f"{label}#t{i}", t))
                pos = t.end_offset
                found += 1
            if found:
                return
    if data[0] == 0x0B:
        try:
            collect_tims(f"{label}:df0b", ar.decompress_df0b(data), out, depth + 1)
            return
        except ValueError:
            pass
    subs = ar.unpack_pack(data)
    if subs is not None:
        for i, sd in enumerate(subs):
            if sd:
                collect_tims(f"{label}/s{i}", sd, out, depth + 1)
        return
    u0 = struct.unpack_from("<I", data, 0)[0]
    if u0 == 0x3C898 or (len(data) >= 64 and len(data) < u0 <= min(len(data) * 8, 0x100000) and (u0 % 4 == 0)):
        try:
            dec = ar.decompress_lzss(data)
            dw0 = struct.unpack_from("<I", dec, 0)[0]
            if dw0 == 0x10 or (1 <= dw0 <= 64 and len(dec) >= 8 and struct.unpack_from("<I", dec, 4)[0] == 4 + 4 * (dw0 + 1)):
                collect_tims(f"{label}:lzss", dec, out, depth + 1)
                return
        except (ValueError, EOFError):
            pass


@complete_pack
def build_texpack(
    psx_disc: Path,
    out_dir: Path,
    arcade_zip: Path | None = None,
    clone_zip: Path | None = None,
    min_ncc: float = 0.70,
    include_tims: bool = True,
    detail_dir: Path | None = None,
) -> dict:
    """Build a clean-room psyq-recomp `--texture-pack` directory from user assets."""
    if detail_dir is not None:
        detail = external(detail_dir)
        if out_dir.resolve().is_relative_to(detail) or any(
                p is not None and p.resolve().is_relative_to(detail) for p in (psx_disc, arcade_zip, clone_zip)):
            raise ValueError("Choose a separate folder for fighter detail, outside both the input and output folders.")
    manifest_ref = json.loads((ROOT / "data" / "arcade-eg2.json").read_text(encoding="utf-8"))
    ez00, allbin = read_psx_ez00_and_allbin(psx_disc)

    allbin_sha = hashlib.sha256(allbin).hexdigest()
    exp_allbin_sha = manifest_ref["psx_us_reference"]["allbin_sha256"]
    if allbin_sha != exp_allbin_sha:
        raise RuntimeError(f"ALLBIN.BIN SHA-256 mismatch: {allbin_sha} != {exp_allbin_sha}")

    toc = parse_psx_toc(ez00)
    roms = ar.load_arcade_roms(arcade_zip, clone_zip=clone_zip, verify=True) if arcade_zip is not None else None

    out_dir.mkdir(parents=True, exist_ok=True)
    emitted: dict[str, dict] = {}
    stats = {
        "source_mode": f"arcade_{roms.variant}+psx_v2_fallback" if roms is not None else "psx_v2_only",
        "fighter_v1_tiles_total": 0,
        "fighter_v1_tiles_matched_arcade": 0,
        "fighter_v1_tiles_matched_psx_v2": 0,
        "fighter_v1_tiles_skipped_already_fullres": 0,
        "fighter_v1_tiles_unmatched": 0,
        "tim_4bpp_upgraded_to_8bpp": 0,
        "unique_pngs_written": 0,
    }

    def match_and_emit(
        psx_tile: DecodedTile,
        candidates: list[tuple[str, DecodedTile]],
        fighter_tag: str,
        strict_ncc: float,
        strict_mae: float,
    ) -> tuple[str | None, float, float]:
        best_score = -1e9
        best_pair: tuple[str, DecodedTile, float, float] | None = None
        for src_kind, cand in candidates:
            # Require actual upgrade in resolution or palette richness
            is_bigger = (cand.w * cand.h) > (psx_tile.w * psx_tile.h)
            is_richer = (cand.w * cand.h == psx_tile.w * psx_tile.h) and (
                cand.depth_bits > psx_tile.depth_bits or cand.unique_colors > psx_tile.unique_colors
            )
            if not (is_bigger or is_richer):
                continue
            ncc, mae = tile_similarity(psx_tile, cand)
            score = ncc - (mae / 255.0) * 0.25
            if score > best_score:
                best_score = score
                best_pair = (src_kind, cand, ncc, mae)

        if best_pair is None:
            return None, 0.0, 999.0
        src_kind, cand, ncc, mae = best_pair
        # Reject brightness-shifted false positives (high NCC but large absolute RGB error)
        if mae > 36.0:
            return None, ncc, mae
        if not (ncc >= strict_ncc or (ncc >= max(0.65, strict_ncc - 0.05) and mae <= strict_mae)):
            return None, ncc, mae

        hhex = f"{psx_tile.fnv1a:016x}"
        fname = f"{hhex}_{cand.w}x{cand.h}.png"
        if hhex not in emitted:
            write_png_rgba(out_dir / fname, cand.w, cand.h, cand.rgba)
            emitted[hhex] = {
                "hash": hhex,
                "file": fname,
                "tag": fighter_tag,
                "source": src_kind,
                "source_label": cand.label,
                "source_tile_idx": cand.tile_idx,
                "psx_dim": [psx_tile.w, psx_tile.h],
                "psx_depth_bits": psx_tile.depth_bits,
                "psx_colors": psx_tile.unique_colors,
                "hd_dim": [cand.w, cand.h],
                "hd_depth_bits": cand.depth_bits,
                "hd_colors": cand.unique_colors,
                "ncc": round(ncc, 4),
                "mae": round(mae, 2),
            }
            stats["unique_pngs_written"] += 1
        return src_kind, ncc, mae

    # 1. Shared Fighters Ch01..Ch12 (Costumes C0 & C1 = 24 V1 combat packs)
    for fighter in manifest_ref["shared_fighters"]:
        ch = fighter["char_id"]
        name = fighter["name"]
        for cname, cmap in fighter["costumes"].items():
            psx_v1_id = cmap["psx"]["v1"]
            psx_v2_id = cmap["psx"]["v2"]
            arc_v1_id = cmap["arcade"]["v1"]

            p1_subs = ar.unpack_pack(read_psx_entry(allbin, toc, psx_v1_id))
            p2_subs = ar.unpack_pack(read_psx_entry(allbin, toc, psx_v2_id))
            p1_rt = ar.parse_robtex(p1_subs[2]) if p1_subs else None
            p2_rt = ar.parse_robtex(p2_subs[2]) if p2_subs else None
            if not p1_rt:
                continue

            # Skip leftover 2nd-MB full-res PSX_153 (Ch05 C1 V1 already uses Arcade atlas)
            if all(t.y >= 512 for t in p1_rt if t.type != 256):
                p1_dec = decode_robtex_tiles(f"PSX_{psx_v1_id}", p1_rt)
                stats["fighter_v1_tiles_total"] += len(p1_dec)
                stats["fighter_v1_tiles_skipped_already_fullres"] += len(p1_dec)
                continue

            p1_dec = decode_robtex_tiles(f"PSX_{psx_v1_id}", p1_rt)
            arc_cands: list[tuple[str, DecodedTile]] = []
            if roms is not None:
                a1_subs = ar.unpack_pack(ar.read_archive_entry(roms, arc_v1_id))
                a1_rt = ar.parse_robtex(a1_subs[2]) if a1_subs else None
                if a1_rt:
                    for dt in decode_robtex_tiles(f"ARC_{arc_v1_id}", a1_rt):
                        arc_cands.append(("arcade_robtex", dt))
            v2_cands: list[tuple[str, DecodedTile]] = []
            if p2_rt:
                for dt in decode_robtex_tiles(f"PSX_{psx_v2_id}", p2_rt):
                    v2_cands.append(("psx_v2_robtex", dt))

            tag = f"Ch{ch:02d}_{cname}_{name}"
            for pt in p1_dec:
                stats["fighter_v1_tiles_total"] += 1
                matched_kind = None
                if arc_cands:
                    matched_kind, _, _ = match_and_emit(pt, arc_cands, tag, min_ncc, 20.0)
                if matched_kind is None and v2_cands:
                    matched_kind, _, _ = match_and_emit(pt, v2_cands, tag, min_ncc, 20.0)
                if matched_kind == "arcade_robtex":
                    stats["fighter_v1_tiles_matched_arcade"] += 1
                elif matched_kind == "psx_v2_robtex":
                    stats["fighter_v1_tiles_matched_psx_v2"] += 1
                else:
                    stats["fighter_v1_tiles_unmatched"] += 1

    # 2. Bonus PSX-native V2 upgrade for Koji Masuda C0 (PSX_204 V1 -> PSX_205 V2, 248x255)
    koji_p1 = ar.unpack_pack(read_psx_entry(allbin, toc, 204))
    koji_p2 = ar.unpack_pack(read_psx_entry(allbin, toc, 205))
    if koji_p1 and koji_p2:
        k1_rt = ar.parse_robtex(koji_p1[2])
        k2_rt = ar.parse_robtex(koji_p2[2])
        if k1_rt and k2_rt:
            k2_cands = [("psx_v2_robtex", dt) for dt in decode_robtex_tiles("PSX_205", k2_rt)]
            for pt in decode_robtex_tiles("PSX_204", k1_rt):
                stats["fighter_v1_tiles_total"] += 1
                mk, _, _ = match_and_emit(pt, k2_cands, "Ch14_c0_Koji_Masuda", min_ncc, 20.0)
                if mk == "psx_v2_robtex":
                    stats["fighter_v1_tiles_matched_psx_v2"] += 1
                else:
                    stats["fighter_v1_tiles_unmatched"] += 1

    # 3. 2D HUD / Portrait / Stage 4bpp -> Arcade 8bpp TIM Upgrades (strict NCC >= 0.88)
    if roms is not None and include_tims:
        arc_tims_raw: list[tuple[str, ar.TimImage]] = []
        for entry in ar.iter_archive_entries(roms):
            if entry.size > 0:
                collect_tims(f"{entry.archive}_{entry.entry_id}", ar.read_archive_entry(roms, entry.entry_id), arc_tims_raw)
        psx_tims_raw: list[tuple[str, ar.TimImage]] = []
        for eid, _, _, sz in toc:
            if sz > 0:
                collect_tims(f"PSX_{eid}", read_psx_entry(allbin, toc, eid), psx_tims_raw)

        arc_8bpp_by_dim: dict[tuple[int, int], list[tuple[str, DecodedTile]]] = {}
        seen_arc_h: set[int] = set()
        for lbl, t in arc_tims_raw:
            if t.bpp != 8:
                continue
            dt = decode_tim_tile(lbl, t)
            if dt is None or dt.fnv1a in seen_arc_h:
                continue
            seen_arc_h.add(dt.fnv1a)
            arc_8bpp_by_dim.setdefault((dt.w, dt.h), []).append(("arcade_tim_8bpp", dt))

        seen_psx_tim_h: set[int] = set()
        for lbl, t in psx_tims_raw:
            if t.bpp != 4:
                continue
            cands = arc_8bpp_by_dim.get((t.w_px, t.h))
            if not cands:
                continue
            dt = decode_tim_tile(lbl, t)
            if dt is None or dt.fnv1a in seen_psx_tim_h or dt.unique_colors <= 2:
                continue
            seen_psx_tim_h.add(dt.fnv1a)
            mk, _, _ = match_and_emit(dt, cands, f"TIM_{lbl}", 0.88, 16.0)
            if mk == "arcade_tim_8bpp":
                stats["tim_4bpp_upgraded_to_8bpp"] += 1

    manifest_out = {
        "schema": "openehrgeiz-texpack-v1",
        "hash_spec": "psyq-recomp gpu_hw.c FNV-1a-64 (5B [tw_le16, th_le16, depth_bits] + CLUT-decoded BGR555+STP u16le)",
        "stats": stats,
        "entries": sorted(emitted.values(), key=lambda e: (e["tag"], e["hash"])),
    }
    (out_dir / "texpack-manifest.json").write_text(json.dumps(manifest_out, indent=2) + "\n", encoding="utf-8")
    if detail_dir is not None:
        import build_fighter_detail
        build_fighter_detail.build(allbin, toc, roms, out_dir, detail_dir)
    return manifest_out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Build a local psyq-recomp HD texture pack from Ehrgeiz PSX + Arcade assets.")
    parser.add_argument("--psx-disc", type=Path, required=True, help="Path to US SLUS-00809 .bin or .cue (read-only)")
    parser.add_argument("--arcade-zip", type=Path, default=None, help="Optional path to ehrgeiz.zip (EG2/VER.A, read-only)")
    parser.add_argument("--clone-zip", type=Path, default=None, help="Optional path to ehrgeizua.zip (EG3/VER.A, read-only)")
    parser.add_argument("--out", type=Path, required=True, help="External output directory for PNGs and texpack-manifest.json")
    parser.add_argument("--min-ncc", type=float, default=0.70, help="Minimum NCC match threshold for ROBTEX tiles (default: 0.70)")
    parser.add_argument("--no-tims", action="store_true", help="Skip 4bpp -> 8bpp 2D TIM matching")
    parser.add_argument("--fighter-detail-dir", type=Path, help="Build the optional fighter set in a separate sibling folder")
    args = parser.parse_args(argv)

    result = build_texpack(
        psx_disc=args.psx_disc,
        out_dir=args.out,
        arcade_zip=args.arcade_zip,
        clone_zip=args.clone_zip,
        min_ncc=args.min_ncc,
        include_tims=not args.no_tims,
        detail_dir=args.fighter_detail_dir,
    )
    st = result["stats"]
    matched = st["fighter_v1_tiles_matched_arcade"] + st["fighter_v1_tiles_matched_psx_v2"]
    upgradable = st["fighter_v1_tiles_total"] - st["fighter_v1_tiles_skipped_already_fullres"]
    pct = (100.0 * matched / upgradable) if upgradable else 100.0
    print(f"Built texture pack ({st['source_mode']}) -> {args.out}")
    print(
        f"  Fighter V1 tiles: {matched}/{upgradable} upgraded ({pct:.1f}%: "
        f"{st['fighter_v1_tiles_matched_arcade']} Arcade, {st['fighter_v1_tiles_matched_psx_v2']} PSX V2, "
        f"{st['fighter_v1_tiles_skipped_already_fullres']} already full-res, {st['fighter_v1_tiles_unmatched']} unmatched)"
    )
    print(f"  2D TIMs upgraded (4bpp->8bpp): {st['tim_4bpp_upgraded_to_8bpp']}")
    print(f"  Total unique HD PNGs written:  {st['unique_pngs_written']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
