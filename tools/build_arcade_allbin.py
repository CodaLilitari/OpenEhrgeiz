#!/usr/bin/env python3
"""Clean-room non-destructive Ehrgeiz ALLBIN.BIN Arcade Asset Patcher (Path c).

Read-only on user-supplied PSX US (SLUS-00809) disc image and Namco System 12
arcade ROM archive (ehrgeiz.zip / optional ehrgeizua.zip). Writes patched
`arcade-allbin.bin` and `arcade-allbin-manifest.json` strictly to an external
`--out-dir` (never inside git).

Standard library only (Python 3.10+).

Design:
  1. Preserves all 9,848 original ALLBIN.BIN sectors (0..9847) bit-for-bit so
     PSX-exclusive fighters (Sephiroth, Koji, Clair, Yuffie, Vincent, Zack,
     3rd costumes), all 8 MIPS overlays (ovl529..ovl560), all 17 VAB sound
     banks, animations, and menus remain 100% untouched.
  2. Appends patched entries cleanly at 2048-byte sector boundaries starting at
     sector 9848 and emits exact `EZ00.EXE 0x800e5b98` TOC overrides
     (`w0 = (sector << 8) | type_flag`, `w1 = byte_size`) in
     `arcade-allbin-manifest.json`.
  3. Stage Geometry Restoration: splices 42 verified stripped Arcade stage
     sub-models (+2,027 polygons) across 11 PSX stage packs while preserving
     PSX stage metadata (`sub[0]`), stage TIMPACK textures (`sub[3]`), and all
     existing PSX sub-models.
  4. Shared Fighter Combat Upgrade (`Ch01..Ch12`, C0 & C1 = 24 V1 packs):
     replaces `sub[0]` (body `0x90000000` mesh, natively parsed by
     `EZ00.EXE 0x8001eca0`), `sub[2]` (full-res 256-color 2nd-MB VRAM
     `Y=768..992` ROBTEX atlas), and `sub[5]` (cloth/hair vertex index table
     paired with `sub[0]`), while preserving PSX `sub[1]`, `sub[3]`, `sub[4]`
     (108B skeleton), and `sub[6..21]` (weapons/effects).
  5. Built-in read-back verification parses every patched pack from disk,
     verifying 100% clean `op == 0` DreamFactory mesh termination, valid ROBTEX
     tiles, and bit-identical preservation of sectors `0..9847`.

Usage:
    python3 -B tools/build_arcade_allbin.py \\
        --psx-disc "/path/to/Ehrgeiz - God Bless the Ring.bin" \\
        --arcade-zip "/path/to/ehrgeiz.zip" \\
        --out-dir "/path/to/external/allbin"
"""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))
for _cand in (ROOT / "psyq-recomp" / "tools", ROOT.parent / "psyq-recomp" / "tools"):
    if (_cand / "psxdisc.py").is_file():
        sys.path.insert(0, str(_cand))
        break

import arcade_rom as ar  # noqa: E402
from arcade_cache import complete_pack  # noqa: E402
try:
    import psxdisc  # noqa: E402
except ImportError:
    psxdisc = None  # type: ignore[assignment]

EZ00_TOC_FILE_OFF = 0xD6398
EZ00_TOC_COUNT = 576
SECTOR_SIZE = 2048

TEX_OPS = frozenset({12, 13, 14, 15, 18, 19, 28, 29, 30, 31, 34, 35})
TRI_OPS = frozenset({8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, 32, 34, 36})
QUAD_OPS = frozenset({9, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31, 33, 35})


def pack_df_container(subfiles: list[bytes]) -> bytes:
    """Repack a DreamFactory offset-table PACK container with 4-byte aligned entries."""
    cnt = len(subfiles)
    hdr_size = 4 + 4 * (cnt + 1)
    offs: list[int] = []
    body = bytearray()
    cur = hdr_size
    for sub in subfiles:
        offs.append(cur)
        body.extend(sub)
        pad = (-len(sub)) & 3
        if pad:
            body.extend(b"\x00" * pad)
        cur += len(sub) + pad
    offs.append(cur)
    header = struct.pack(f"<I{cnt + 1}I", cnt, *offs)
    return header + bytes(body)


def validate_dunt_mesh(buf: bytes, mesh_off: int) -> tuple[bool, int, int]:
    """Walk a DreamFactory mesh command stream; returns (clean_op0, polys, bad_op)."""
    if mesh_off + 16 > len(buf):
        return False, 0, -999
    first_w = struct.unpack_from("<I", buf, mesh_off)[0]
    pos = mesh_off + (20 if first_w == 0x90010000 else 16)
    polys = 0
    steps = 0
    while pos + 4 <= len(buf) and steps < 30000:
        steps += 1
        op = struct.unpack_from("<i", buf, pos)[0]
        pos += 4
        if op == 0:
            return True, polys, 0
        if op == -4:
            disp = struct.unpack_from("<i", buf, pos)[0]
            pos = (pos - 4) + disp
        elif op in (-6, 1, 7):
            pos += 8
        elif op in (-16, 2, 4):
            pos += 12
        elif op in (-7, -3, -2, -1, 3, 6):
            pos += 4
        elif op == -12:
            a0 = struct.unpack_from("<i", buf, pos)[0]
            pos = (pos - 4) + ((a0 + (3 if a0 < 0 else 0)) // 4) * 4
        elif op == -13:
            a0 = struct.unpack_from("<i", buf, pos + 4)[0]
            pos = (pos - 4) + ((a0 + (3 if a0 < 0 else 0)) // 4) * 4
        elif op == 5:
            pass
        elif 8 <= op <= 36:
            cnt = struct.unpack_from("<I", buf, pos)[0]
            pos += 4
            if cnt > 20000:
                return False, polys, op
            if op in TRI_OPS or op in QUAD_OPS:
                polys += cnt
        else:
            return False, polys, op
    return False, polys, -998


def validate_model_blob(buf: bytes) -> tuple[bool, int, int]:
    """Validate a DreamFactory 0x90000000 / 0x80000002 / 0x80000003 model object."""
    if len(buf) >= 4 and buf[0] == 0x0B:
        buf = ar.decompress_df0b(buf)
    if len(buf) < 8:
        return False, 0, -997
    magic = struct.unpack_from("<I", buf, 0)[0]
    offs: list[int] = []
    if magic == 0x90000000:
        off = struct.unpack_from("<I", buf, 4)[0]
        if off < len(buf):
            offs.append(off)
    elif magic == 0x80000002:
        cnt = struct.unpack_from("<I", buf, 4)[0]
        pos = 8 + cnt * 8
        while pos + 4 <= len(buf):
            off = struct.unpack_from("<I", buf, pos)[0]
            if off == 0 or off >= len(buf):
                break
            offs.append(off)
            pos += 12
    elif magic == 0x80000003:
        pos = 4
        while pos + 4 <= len(buf):
            off = struct.unpack_from("<I", buf, pos)[0]
            if off == 0 or off >= len(buf):
                break
            offs.append(off)
            pos += 12
    else:
        return False, 0, -996

    if not offs:
        # Empty 8B/12B stub container
        return True, 0, 0
    tot_polys = 0
    for off in offs:
        ok, polys, bad = validate_dunt_mesh(buf, off)
        if not ok:
            return False, tot_polys, bad
        tot_polys += polys
    return True, tot_polys, 0


def read_psx_ez00_and_allbin(disc_path: Path) -> tuple[bytes, bytes]:
    if psxdisc is not None:
        with psxdisc.Disc(str(disc_path)) as disc:
            return disc.read_file(disc.find("/EZ00.EXE")), disc.read_file(disc.find("/ALLBIN.BIN"))
    bin_path = disc_path.with_suffix(".bin") if disc_path.suffix.lower() == ".cue" else disc_path

    def _read_f1(lba: int, sectors: int) -> bytes:
        out = bytearray(sectors * SECTOR_SIZE)
        with open(bin_path, "rb") as f:
            f.seek(lba * 2352)
            for s in range(sectors):
                raw = f.read(2352)
                out[s * SECTOR_SIZE : (s + 1) * SECTOR_SIZE] = raw[24 : 24 + SECTOR_SIZE]
        return bytes(out)

    return _read_f1(753, 459), _read_f1(1212, 9848)


@complete_pack
def build_patched_allbin(
    psx_disc: Path,
    arcade_zip: Path,
    out_dir: Path,
    clone_zip: Path | None = None,
    fighter_variant: str = "v1",
    patch_stages: bool = True,
    patch_fighters: bool = True,
) -> dict:
    """Build non-destructive `arcade-allbin.bin` + `arcade-allbin-manifest.json` and verify."""
    if fighter_variant not in ("v1", "v2", "best"):
        raise ValueError(f"unsupported fighter_variant: {fighter_variant}")

    ref = json.loads((ROOT / "data" / "arcade-eg2.json").read_text(encoding="utf-8"))
    ez00, orig_allbin = read_psx_ez00_and_allbin(psx_disc)

    orig_sha = hashlib.sha256(orig_allbin).hexdigest()
    exp_sha = ref["psx_us_reference"]["allbin_sha256"]
    if orig_sha != exp_sha:
        raise RuntimeError(f"ALLBIN.BIN SHA-256 mismatch: {orig_sha} != {exp_sha}")
    if len(orig_allbin) % SECTOR_SIZE != 0:
        raise RuntimeError(f"ALLBIN.BIN size not sector-aligned: {len(orig_allbin)}")

    roms = ar.load_arcade_roms(arcade_zip, clone_zip=clone_zip, verify=True)

    toc: list[tuple[int, int, int, int]] = []
    for i in range(EZ00_TOC_COUNT):
        w0, w1 = struct.unpack_from("<II", ez00, EZ00_TOC_FILE_OFF + i * 8)
        toc.append((i, w0 >> 8, w0 & 0xFF, w1))

    out_dir.mkdir(parents=True, exist_ok=True)
    patched = bytearray(orig_allbin)
    orig_sectors = len(orig_allbin) // SECTOR_SIZE
    next_sector = orig_sectors
    overrides: list[dict] = []

    def append_entry(entry_id: int, blob: bytes, kind: str, meta: dict) -> None:
        nonlocal next_sector
        _, old_sec, flag, old_sz = toc[entry_id]
        new_sec = next_sector
        patched.extend(blob)
        pad = (-len(blob)) % SECTOR_SIZE
        if pad:
            patched.extend(b"\x00" * pad)
        n_secs = (len(blob) + pad) // SECTOR_SIZE
        next_sector += n_secs
        new_w0 = (new_sec << 8) | flag
        new_w1 = len(blob)
        overrides.append(
            {
                "entry_id": entry_id,
                "kind": kind,
                "type_flag": flag,
                "old_sector": old_sec,
                "new_sector": new_sec,
                "old_size": old_sz,
                "new_size": new_w1,
                "sectors_allocated": n_secs,
                "new_w0": f"0x{new_w0:08x}",
                "new_w1": f"0x{new_w1:08x}",
                "sha256": hashlib.sha256(blob).hexdigest(),
                **meta,
            }
        )

    # 1. Stage Geometry Restoration (11 verified stripped stages)
    stage_summary = {"stages_patched": 0, "submeshes_spliced": 0, "polys_added": 0}
    if patch_stages:
        for sp in ref["shared_stages"]["splicable_stages"]:
            pid = sp["psx_id"]
            aid = sp["arcade_id"]
            splice_idxs = sp["splice_subfiles"]

            _, psec, _, psz = toc[pid]
            psx_subs = ar.unpack_pack(orig_allbin[psec * SECTOR_SIZE : psec * SECTOR_SIZE + psz])
            arc_subs = ar.unpack_pack(ar.read_archive_entry(roms, aid))
            if psx_subs is None or arc_subs is None or len(psx_subs) != 29 or len(arc_subs) != 29:
                raise RuntimeError(f"unexpected stage pack layout for PSX_{pid} / ARC_{aid}")

            new_subs = list(psx_subs)
            added_polys = 0
            for si in splice_idxs:
                if si in (0, 3):
                    raise RuntimeError(f"refusing to overwrite stage metadata/TIMPACK sub[{si}]")
                if len(psx_subs[si]) > 16:
                    raise RuntimeError(f"PSX_{pid} sub[{si}] is not an empty stub ({len(psx_subs[si])}B)")
                ok, polys, bad = validate_model_blob(arc_subs[si])
                if not ok or polys == 0:
                    raise RuntimeError(f"ARC_{aid} sub[{si}] failed mesh validation (ok={ok}, bad={bad})")
                new_subs[si] = arc_subs[si]
                added_polys += polys

            repacked = pack_df_container(new_subs)
            append_entry(
                pid,
                repacked,
                "stage_splice",
                {
                    "arcade_id": aid,
                    "stage_index": sp["index"],
                    "spliced_subfiles": splice_idxs,
                    "psx_polys": sp["psx_polys"],
                    "added_polys": added_polys,
                    "patched_polys": sp["psx_polys"] + added_polys,
                },
            )
            stage_summary["stages_patched"] += 1
            stage_summary["submeshes_spliced"] += len(splice_idxs)
            stage_summary["polys_added"] += added_polys

    # 2. Shared Fighter V1 Combat Upgrades (Ch01..Ch12 C0 & C1 = 24 packs)
    fighter_summary = {"fighters_patched": 0, "total_psx_v1_polys": 0, "total_patched_polys": 0}
    if patch_fighters:
        for fighter in ref["shared_fighters"]:
            ch = fighter["char_id"]
            name = fighter["name"]
            for cname, cmap in fighter["costumes"].items():
                pid = cmap["psx"]["v1"]
                if fighter_variant == "v2":
                    use_var = "v2"
                elif fighter_variant == "best" and ch == 9:
                    # Jo's PSX V1 (1516p/1558p) beats Arcade V1 (1263p/1292p); Arcade V2 is 1641p/1658p
                    use_var = "v2"
                else:
                    use_var = "v1"
                aid = cmap["arcade"][use_var]

                _, psec, _, psz = toc[pid]
                psx_subs = ar.unpack_pack(orig_allbin[psec * SECTOR_SIZE : psec * SECTOR_SIZE + psz])
                arc_subs = ar.unpack_pack(ar.read_archive_entry(roms, aid))
                if psx_subs is None or arc_subs is None or len(psx_subs) != 22 or len(arc_subs) != 22:
                    raise RuntimeError(f"unexpected ROB pack layout for PSX_{pid} / ARC_{aid}")

                ok_p, psx_polys, bad_p = validate_model_blob(psx_subs[0])
                ok_a, arc_polys, bad_a = validate_model_blob(arc_subs[0])
                if not ok_p or not ok_a:
                    raise RuntimeError(f"mesh validation failed: PSX_{pid}(bad={bad_p}) ARC_{aid}(bad={bad_a})")
                rt_a = ar.parse_robtex(arc_subs[2])
                if not rt_a:
                    raise RuntimeError(f"ARC_{aid} sub[2] failed ROBTEX validation")

                # Replace body mesh (sub[0]), full-res 2nd-MB ROBTEX (sub[2]), and matched
                # cloth/hair vertex-index table (sub[5]); preserve PSX sub[1], sub[3], sub[4], sub[6..21].
                new_subs = list(psx_subs)
                new_subs[0] = arc_subs[0]
                new_subs[2] = arc_subs[2]
                new_subs[5] = arc_subs[5]
                repacked = pack_df_container(new_subs)

                tex_tiles = [t for t in rt_a if t.type != 256]
                min_y = min(t.y for t in tex_tiles)
                max_y = max(t.y + t.h for t in tex_tiles)
                tex_bytes = sum(len(t.data) for t in tex_tiles)

                append_entry(
                    pid,
                    repacked,
                    "fighter_v1_upgrade",
                    {
                        "char_id": ch,
                        "costume": cname,
                        "name": name,
                        "arcade_id": aid,
                        "arcade_variant": use_var,
                        "replaced_subfiles": [0, 2, 5],
                        "psx_body_polys": psx_polys,
                        "patched_body_polys": arc_polys,
                        "robtex_tiles": len(tex_tiles),
                        "robtex_bytes": tex_bytes,
                        "robtex_vram_y": [min_y, max_y],
                    },
                )
                fighter_summary["fighters_patched"] += 1
                fighter_summary["total_psx_v1_polys"] += psx_polys
                fighter_summary["total_patched_polys"] += arc_polys

    out_bin = out_dir / "arcade-allbin.bin"
    out_bin.write_bytes(bytes(patched))
    patched_sha = hashlib.sha256(patched).hexdigest()

    # Write compact little-endian binary TOC (`arcade-allbin.toc`) for C runtime loading:
    # Header (24 B): magic "EZAT", version (1), allbin_lba (1212), original_sectors (9848),
    #                total_sectors, override_count.
    # Entries (16 B each): id, sector, byte_size, type_flag.
    toc_buf = bytearray()
    toc_buf += struct.pack(
        "<4sIIIII",
        b"EZAT",
        1,
        ref["psx_us_reference"]["allbin_lba"],
        orig_sectors,
        next_sector,
        len(overrides),
    )
    for ov in overrides:
        toc_buf += struct.pack(
            "<IIII",
            ov["entry_id"],
            ov["new_sector"],
            ov["new_size"],
            ov["type_flag"],
        )
    out_toc = out_dir / "arcade-allbin.toc"
    out_toc.write_bytes(toc_buf)
    toc_sha = hashlib.sha256(toc_buf).hexdigest()

    manifest = {
        "schema": "openehrgeiz-arcade-allbin-v1",
        "arcade_variant": roms.variant,
        "fighter_variant": fighter_variant,
        "allbin_lba": ref["psx_us_reference"]["allbin_lba"],
        "original_sectors": orig_sectors,
        "original_bytes": len(orig_allbin),
        "original_sha256": orig_sha,
        "patched_sectors": next_sector,
        "patched_bytes": len(patched),
        "patched_sha256": patched_sha,
        "toc_binary": out_toc.name,
        "toc_binary_bytes": len(toc_buf),
        "toc_binary_sha256": toc_sha,
        "ez00_toc_ram_addr": ref["psx_us_reference"]["ez00_toc_ram_addr"],
        "ez00_vram_2mb_guards": ref["psx_us_reference"]["ez00_vram_2mb_guards"],
        "requires_runtime_flags": ["--vram-2mb", "--ram-4mb"],
        "summary": {
            **stage_summary,
            **fighter_summary,
            "total_overrides": len(overrides),
        },
        "toc_overrides": overrides,
    }
    out_manifest = out_dir / "arcade-allbin-manifest.json"
    out_manifest.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")

    # Built-in strict read-back verification
    verify_patched_allbin(out_bin, out_toc, out_manifest, orig_allbin, toc, ref)
    return manifest


def verify_patched_allbin(
    patched_bin_path: Path,
    toc_bin_path: Path,
    manifest_path: Path,
    orig_allbin: bytes,
    orig_toc: list[tuple[int, int, int, int]],
    ref: dict,
) -> None:
    """Independently read back `arcade-allbin.bin` + `arcade-allbin.toc` and verify every byte and mesh."""
    data = patched_bin_path.read_bytes()
    toc_bytes = toc_bin_path.read_bytes()
    manifest = json.loads(manifest_path.read_text(encoding="utf-8"))

    if len(data) != manifest["patched_bytes"]:
        raise AssertionError("patched_bytes mismatch")
    if hashlib.sha256(data).hexdigest() != manifest["patched_sha256"]:
        raise AssertionError("patched_sha256 mismatch")

    # 0. Verify binary TOC header and every fixed 16-byte override record
    if len(toc_bytes) != manifest["toc_binary_bytes"]:
        raise AssertionError("toc_binary_bytes mismatch")
    if hashlib.sha256(toc_bytes).hexdigest() != manifest["toc_binary_sha256"]:
        raise AssertionError("toc_binary_sha256 mismatch")
    magic, ver, allbin_lba, orig_sec, tot_sec, ov_cnt = struct.unpack_from("<4sIIIII", toc_bytes, 0)
    if (magic, ver, allbin_lba, orig_sec, tot_sec, ov_cnt) != (
        b"EZAT",
        1,
        manifest["allbin_lba"],
        manifest["original_sectors"],
        manifest["patched_sectors"],
        len(manifest["toc_overrides"]),
    ):
        raise AssertionError("arcade-allbin.toc header mismatch")
    if len(toc_bytes) != 24 + 16 * ov_cnt:
        raise AssertionError("arcade-allbin.toc length mismatch")
    for idx, ov in enumerate(manifest["toc_overrides"]):
        eid, sec, bsz, flag = struct.unpack_from("<IIII", toc_bytes, 24 + 16 * idx)
        if (eid, sec, bsz, flag) != (ov["entry_id"], ov["new_sector"], ov["new_size"], ov["type_flag"]):
            raise AssertionError(f"arcade-allbin.toc entry {idx} mismatch")

    # 1. Original 9,848 sectors (0..9847) MUST be bit-identical
    if data[: len(orig_allbin)] != orig_allbin:
        raise AssertionError("original ALLBIN.BIN sectors 0..9847 were modified!")

    # 2. Verify untouched PSX-exclusive fighters (Ch13..Ch24), overlays (529..535, 560), and VABs (466..499)
    override_ids = {ov["entry_id"] for ov in manifest["toc_overrides"]}
    protected_ids = set(range(197, 293)) | {529, 530, 531, 532, 533, 534, 535, 560} | set(range(466, 500))
    clobbered = override_ids & protected_ids
    if clobbered:
        raise AssertionError(f"protected PSX-exclusive/overlay/VAB entries were overridden: {sorted(clobbered)}")

    # 3. Parse back every patched entry from disk
    for ov in manifest["toc_overrides"]:
        sec = ov["new_sector"]
        sz = ov["new_size"]
        blob = data[sec * SECTOR_SIZE : sec * SECTOR_SIZE + sz]
        if hashlib.sha256(blob).hexdigest() != ov["sha256"]:
            raise AssertionError(f"entry {ov['entry_id']} SHA-256 mismatch on read-back")
        subs = ar.unpack_pack(blob)
        if subs is None:
            raise AssertionError(f"entry {ov['entry_id']} failed PACK unpack")

        if ov["kind"] == "stage_splice":
            if len(subs) != 29:
                raise AssertionError(f"stage {ov['entry_id']} expected 29 subfiles, got {len(subs)}")
            # Verify PSX sub[0] & sub[3] preserved byte-identically
            _, osec, _, osz = orig_toc[ov["entry_id"]]
            orig_subs = ar.unpack_pack(orig_allbin[osec * SECTOR_SIZE : osec * SECTOR_SIZE + osz])
            assert orig_subs is not None
            if subs[0] != orig_subs[0] or subs[3] != orig_subs[3]:
                raise AssertionError(f"stage {ov['entry_id']} sub[0]/sub[3] not preserved!")
            tot_p = 0
            for i in range(1, 29):
                if i == 3:
                    continue
                ok, p, bad = validate_model_blob(subs[i])
                if not ok:
                    raise AssertionError(f"stage {ov['entry_id']} sub[{i}] failed mesh walk (bad={bad})")
                tot_p += p
            if tot_p != ov["patched_polys"]:
                raise AssertionError(f"stage {ov['entry_id']} poly count {tot_p} != {ov['patched_polys']}")

        elif ov["kind"] == "fighter_v1_upgrade":
            if len(subs) != 22:
                raise AssertionError(f"fighter {ov['entry_id']} expected 22 subfiles, got {len(subs)}")
            ok, p, bad = validate_model_blob(subs[0])
            if not ok or p != ov["patched_body_polys"]:
                raise AssertionError(f"fighter {ov['entry_id']} sub[0] validation failed (ok={ok}, p={p}, bad={bad})")
            rt = ar.parse_robtex(subs[2])
            if not rt:
                raise AssertionError(f"fighter {ov['entry_id']} sub[2] ROBTEX parse failed")
            tex_tiles = [t for t in rt if t.type != 256]
            if not all(t.y >= 768 for t in tex_tiles):
                raise AssertionError(f"fighter {ov['entry_id']} sub[2] not in 2nd-MB VRAM")
            # Verify PSX skeleton sub[4] and weapon/aux sub[6..21] preserved
            _, osec, _, osz = orig_toc[ov["entry_id"]]
            orig_subs = ar.unpack_pack(orig_allbin[osec * SECTOR_SIZE : osec * SECTOR_SIZE + osz])
            assert orig_subs is not None
            for keep_i in [1, 3, 4] + list(range(6, 22)):
                if subs[keep_i] != orig_subs[keep_i]:
                    raise AssertionError(f"fighter {ov['entry_id']} sub[{keep_i}] unexpectedly modified")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Build non-destructive arcade-allbin.bin with restored Arcade stages & fighters.")
    parser.add_argument("--psx-disc", type=Path, required=True, help="Path to US SLUS-00809 .bin or .cue (read-only)")
    parser.add_argument("--arcade-zip", type=Path, required=True, help="Path to ehrgeiz.zip (EG2/VER.A, read-only)")
    parser.add_argument("--clone-zip", type=Path, default=None, help="Optional path to ehrgeizua.zip (EG3/VER.A, read-only)")
    parser.add_argument("--out-dir", type=Path, required=True, help="External output directory (never inside git)")
    parser.add_argument(
        "--fighter-variant",
        choices=("v1", "v2", "best"),
        default="v1",
        help="Arcade mesh variant for Ch01..Ch12 combat slots (default: v1; 'best' uses V2 for Jo)",
    )
    parser.add_argument("--no-stages", action="store_true", help="Skip stage submesh restoration")
    parser.add_argument("--no-fighters", action="store_true", help="Skip Ch01..Ch12 fighter upgrades")
    args = parser.parse_args(argv)

    m = build_patched_allbin(
        psx_disc=args.psx_disc,
        arcade_zip=args.arcade_zip,
        out_dir=args.out_dir,
        clone_zip=args.clone_zip,
        fighter_variant=args.fighter_variant,
        patch_stages=not args.no_stages,
        patch_fighters=not args.no_fighters,
    )
    s = m["summary"]
    print(f"Built & verified {args.out_dir / 'arcade-allbin.bin'} ({m['patched_bytes']:,} B, {m['patched_sectors']} sectors)")
    print(f"  Original sectors 0..{m['original_sectors'] - 1} preserved 100% bit-identical (SHA-256 {m['original_sha256'][:16]}...)")
    print(f"  Stages restored:  {s['stages_patched']} packs, +{s['submeshes_spliced']} submeshes, +{s['polys_added']} polygons")
    print(
        f"  Fighters upgraded ({m['fighter_variant']}): {s['fighters_patched']} Ch01..Ch12 V1 packs "
        f"({s['total_psx_v1_polys']:,} -> {s['total_patched_polys']:,} total body polys, "
        f"+{100.0 * (s['total_patched_polys'] - s['total_psx_v1_polys']) / max(1, s['total_psx_v1_polys']):.1f}%)"
    )
    print(f"  Manifest written: {args.out_dir / 'arcade-allbin-manifest.json'} ({s['total_overrides']} TOC overrides)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
