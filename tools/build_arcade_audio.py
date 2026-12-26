#!/usr/bin/env python3
"""Clean-room Ehrgeiz Arcade -> OpenEhrgeiz --audio-pack builder (Path (b)).

Standard library only (Python 3.10+) plus a host C11 compiler (cc/gcc/clang)
to invoke src/arcade/c352_quattro.c in standalone mode. Read-only on both the
user's Arcade ROM archive (ehrgeiz.zip) and US PlayStation disc image
(SLUS-00809 .cue or .bin).

Outputs into an external --out directory (never inside git):
  - xa_<lba>_f<file>_c<chan>.wav : 44.1 kHz stereo S16 WAV renders of Ehrgeiz
    Arcade's Namco C352 + Quattro BGM tracks mapped to PSX BGM001..006.XA
    channels (leaving PSX-exclusive Brand New Quest RPG001..002.XA and
    FF7/PSX-exclusive BGM channels 100% untouched).
  - vag_<16-hex>_r<psx_rate>.wav : Uncompressed 16-bit mono PCM WAV upgrades
    extracted from eg1wave0.2 (16.5 / 22.8 / 45.6 kHz) matched to PSX
    ALLBIN.BIN VAB SFX, announcer lines, and shared Arcade fighter voices
    using 64-bit FNV-1a hashes matching psyq-recomp's runtime audio_pack spec
    (leaving PSX-exclusive fighters and unmatched VAGs 100% untouched).
  - audio-pack-manifest.json : Machine-readable inventory & verification stats.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import wave

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent

if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))
import arcade_rom as ar  # noqa: E402
from arcade_cache import complete_pack  # noqa: E402

for _cand in (ROOT / "psyq-recomp" / "tools", ROOT.parent / "psyq-recomp" / "tools"):
    if (_cand / "psxdisc.py").is_file():
        sys.path.insert(0, str(_cand))
        break
try:
    import psxdisc  # noqa: E402
except ImportError:
    sys.exit("psyq-recomp/tools/psxdisc.py not found; ensure psyq-recomp checkout is present.")

# EZ00.EXE (US SLUS-00809) ALLBIN.BIN directory table offset (576 entries x 8 bytes)
EZ00_ALLBIN_TOC_OFF = 0xD6398
EZ00_ALLBIN_COUNT = 576

# FNV-1a 64-bit constants matching psyq-recomp runtime audio_pack spec
FNV1A_64_OFFSET = 0xCBF29CE484222325
FNV1A_64_PRIME  = 0x100000001B3

# Verified PSX BGM001..006.XA (xa_path, file_num, channel) -> (arcade_seq_id, kind, target_loops)
# Empirically verified by chroma cross-correlation (r = 0.75..0.98) against all 29
# Arcade Quattro BGM sequences.
#   kind == "arcade" : direct Arcade-mix XA recordings on PSX disc (27 channels, r = 0.75..0.98)
#   kind == "arrange": PSX-arranged versions of the same Arcade tracks (13 channels, r = 0.73..0.95)
# Explicitly EXCLUDED (7 PSX-exclusive tracks + 1 silent channel + RPG001..002.XA):
#   BGM001 f1_c1 (Aerith/FF7 piano), BGM001 f1_c5, BGM002 f1_c0,
#   BGM004 f1_c6, BGM004 f1_c7, BGM005 f1_c1, BGM005 f1_c2, BGM006 f1_c7 (silence).
XA_BGM_MAP: tuple[tuple[str, int, int, int, str, int], ...] = (
    # BGM001.XA (PSX Arrange set)
    ("/BGM001.XA", 1, 0,  47, "arrange", 1),
    ("/BGM001.XA", 1, 2,   8, "arrange", 1),
    ("/BGM001.XA", 1, 3,  50, "arrange", 1),
    ("/BGM001.XA", 1, 4,  57, "arrange", 1),
    ("/BGM001.XA", 1, 6, 233, "arrange", 1),
    ("/BGM001.XA", 1, 7,  60, "arrange", 1),
    # BGM002.XA (PSX Arrange + 2 long Arcade tracks)
    ("/BGM002.XA", 1, 1,  17, "arrange", 1),
    ("/BGM002.XA", 1, 2,  29, "arrange", 1),
    ("/BGM002.XA", 1, 3,  35, "arcade",  1),
    ("/BGM002.XA", 1, 4,  17, "arcade",  1),
    ("/BGM002.XA", 1, 5,  38, "arrange", 1),
    ("/BGM002.XA", 1, 6,   2, "arrange", 1),
    ("/BGM002.XA", 1, 7, 227, "arrange", 1),
    # BGM003.XA (Arcade-mix set, all 8 channels)
    ("/BGM003.XA", 1, 0,  47, "arcade",  1),
    ("/BGM003.XA", 1, 1,  57, "arcade",  1),
    ("/BGM003.XA", 1, 2, 233, "arcade",  1),
    ("/BGM003.XA", 1, 3,  29, "arcade",  1),
    ("/BGM003.XA", 1, 4,  60, "arcade",  1),
    ("/BGM003.XA", 1, 5,   8, "arcade",  1),
    ("/BGM003.XA", 1, 6,  50, "arcade",  1),
    ("/BGM003.XA", 1, 7, 227, "arcade",  1),
    # BGM004.XA (Arcade-mix + 2 Arrange)
    ("/BGM004.XA", 1, 0,   5, "arcade",  1),
    ("/BGM004.XA", 1, 1,  32, "arrange", 1),
    ("/BGM004.XA", 1, 2,  38, "arcade",  1),
    ("/BGM004.XA", 1, 3,  23, "arcade",  1),
    ("/BGM004.XA", 1, 4,   2, "arcade",  1),
    ("/BGM004.XA", 1, 5, 230, "arrange", 1),
    # BGM005.XA (Arcade-mix tracks & short themes)
    ("/BGM005.XA", 1, 0,  32, "arcade",  1),
    ("/BGM005.XA", 1, 3, 230, "arcade",  1),
    ("/BGM005.XA", 1, 4,  20, "arcade",  1),
    ("/BGM005.XA", 1, 5,  53, "arcade",  1),
    ("/BGM005.XA", 1, 6,  14, "arcade",  1),
    ("/BGM005.XA", 1, 7, 212, "arcade",  1),
    # BGM006.XA (Arcade jingles, endings & title fanfare)
    ("/BGM006.XA", 1, 0, 236, "arcade",  1),
    ("/BGM006.XA", 1, 1, 215, "arcade",  1),
    ("/BGM006.XA", 1, 2, 218, "arcade",  0),
    ("/BGM006.XA", 1, 3, 221, "arcade",  0),
    ("/BGM006.XA", 1, 4, 224, "arcade",  0),
    ("/BGM006.XA", 1, 5,  44, "arcade",  0),
    ("/BGM006.XA", 1, 6,  26, "arcade",  0),
)

# Verified high-precision (vab_index, vag_id_1based) -> arcade_c352_wave_uid mapping.
# Restricted strictly to the 10 verified shared VAB banks (VAB#00 global SFX/announcer +
# VAB#01, #03, #04, #06, #07, #08, #09, #11, #12 shared Arcade fighters).
# Re-voiced / PSX-exclusive VABs (VAB#02, #05, #10, #13, #14, #15, #16) are NEVER touched.
VAB_SFX_MAP: dict[int, tuple[tuple[int, int], ...]] = {
    # VAB#00 (VH id=466): Global combat/UI SFX + fight announcer ("READY!", "GO!", etc.)
    0: (
        (3, 257), (5, 242), (6, 244), (7, 245), (8, 247), (9, 253), (10, 243),
        (11, 284), (12, 286), (13, 260), (14, 261), (15, 285), (17, 319),
        (18, 316), (19, 263), (20, 315), (21, 317),
        (22, 277), (23, 249), (24, 250), (25, 229), (26, 265), (27, 266),
        (28, 269), (30, 294), (31, 293), (35, 233), (36, 235), (38, 229),
        (40, 336), (42, 241), (43, 298), (44, 297), (47, 280), (48, 288),
        (49, 295), (53, 271), (54, 301),
    ),
    # VAB#01 (VH id=468): Shared fighter voice bank (uid 356..364 + weapon SFX)
    1: (
        (1, 278), (2, 279), (3, 280), (4, 303), (5, 356), (7, 359), (8, 360),
        (9, 361), (10, 311), (11, 312), (12, 357), (13, 358), (14, 362),
        (15, 364), (16, 363),
    ),
    # VAB#03 (VH id=472): Shared fighter voice bank (uid 365..375 + SFX)
    3: (
        (6, 366), (8, 369), (9, 371), (10, 372), (11, 374), (12, 375),
        (13, 365), (14, 327), (15, 367), (16, 370), (17, 373),
    ),
    # VAB#04 (VH id=474): Shared fighter voice bank (uid 352..355 + 392..399, 12/12)
    4: (
        (1, 394), (2, 396), (3, 352), (4, 354), (5, 399), (6, 353),
        (7, 393), (8, 392), (9, 395), (10, 397), (11, 355), (12, 398),
    ),
    # VAB#06 (VH id=478): Shared fighter voice bank (uid 306..308, 350..351, 400..405)
    6: (
        (3, 306), (4, 307), (5, 308), (7, 404), (8, 350), (9, 400),
        (10, 402), (11, 401), (12, 403), (13, 351), (15, 405),
    ),
    # VAB#07 (VH id=480): Shared fighter voice bank (uid 255 + 407..414, 9/9)
    7: (
        (1, 255), (2, 407), (3, 408), (4, 409), (5, 410),
        (6, 411), (7, 412), (8, 413), (9, 414),
    ),
    # VAB#08 (VH id=482): Shared fighter voice bank (uid 298 + 423..431)
    8: (
        (1, 298), (3, 423), (4, 424), (5, 425), (6, 426),
        (7, 427), (8, 428), (9, 429), (10, 430), (11, 431),
    ),
    # VAB#09 (VH id=484): Shared fighter voice bank (uid 345..347 + 432..440)
    9: (
        (3, 440), (4, 345), (5, 346), (6, 433), (7, 434), (8, 432),
        (9, 435), (10, 437), (11, 436), (12, 439), (13, 347), (14, 438),
    ),
    # VAB#11 (VH id=488): Django voice/SFX bank (uid 241, 332, 333, 339)
    11: (
        (2, 332), (3, 333), (5, 339), (6, 241),
    ),
    # VAB#12 (VH id=490): Shared fighter voice bank (uid 281..282, 348..349, 415..422, 12/12)
    12: (
        (1, 281), (2, 282), (3, 415), (4, 416), (5, 417), (6, 418),
        (7, 419), (8, 420), (9, 349), (10, 421), (11, 348), (12, 422),
    ),
}


def fnv1a_64(data: bytes) -> int:
    h = FNV1A_64_OFFSET
    for b in data:
        h ^= b
        h = (h * FNV1A_64_PRIME) & 0xFFFFFFFFFFFFFFFF
    return h


def vag_hash_slice(raw: bytes) -> bytes:
    """Slice from byte 0 (incl. 16-B lead-in) through first block with (block[1] & 1) != 0."""
    for off in range(0, len(raw) - 15, 16):
        if raw[off + 1] & 1:
            return raw[: off + 16]
    return raw


def write_mono_s16_wav(path: Path, pcm_s16_le: bytes, sample_rate: int) -> tuple[int, int]:
    """Write mono 16-bit signed LE PCM WAV; returns (n_samples, peak_abs)."""
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sample_rate)
        wf.writeframes(pcm_s16_le)
    peak = 0
    for (v,) in struct.iter_unpack("<h", pcm_s16_le):
        a = -v if v < 0 else v
        if a > peak:
            peak = a
    return len(pcm_s16_le) // 2, peak


def inspect_wav(path: Path) -> dict:
    with wave.open(str(path), "rb") as wf:
        nch = wf.getnchannels()
        sw = wf.getsampwidth()
        sr = wf.getframerate()
        nf = wf.getnframes()
        raw = wf.readframes(nf)
    peak = 0
    if sw == 2:
        for (v,) in struct.iter_unpack("<h", raw):
            a = -v if v < 0 else v
            if a > peak:
                peak = a
    return {
        "channels": nch,
        "sample_rate": sr,
        "frames": nf,
        "duration_sec": round(nf / sr, 3) if sr else 0.0,
        "peak_s16": peak,
        "bytes": path.stat().st_size,
    }


def find_compiler(explicit: str | None) -> str:
    if explicit:
        return explicit
    env_cc = os.environ.get("CC")
    if env_cc:
        return env_cc
    for cand in ("cc", "gcc", "clang"):
        found = shutil.which(cand)
        if found:
            return found
    raise RuntimeError("No C11 compiler found (tried CC, cc, gcc, clang)")


def compile_c352_renderer(compiler: str, tmp_dir: Path) -> Path:
    src = ROOT / "src" / "arcade" / "c352_quattro.c"
    if not src.is_file():
        raise FileNotFoundError(f"missing {src}")
    exe = tmp_dir / ("c352_render.exe" if os.name == "nt" else "c352_render")
    cmd = [compiler, "-std=c11", "-O2", "-Wall", "-Wextra", "-DC352_STANDALONE_MAIN", str(src), "-o", str(exe)]
    res = subprocess.run(cmd, capture_output=True, text=True, check=False)
    if res.returncode != 0:
        raise RuntimeError(f"Failed to compile {src}:\n{res.stderr}")
    return exe


def parse_psx_vabs(ez00: bytes, allbin: bytes) -> list[dict]:
    """Locate all 17 paired (VH, VB) VAB sound banks in PSX ALLBIN.BIN via EZ00 TOC."""
    toc = [struct.unpack_from("<II", ez00, EZ00_ALLBIN_TOC_OFF + i * 8) for i in range(EZ00_ALLBIN_COUNT)]
    vabs: list[dict] = []
    for i, (w0, w1) in enumerate(toc):
        sec, sz = w0 >> 8, w1
        off = sec * 2048
        if sz >= 32 and allbin[off : off + 4] == b"pBAV":
            nw0, nw1 = toc[i + 1]
            boff = (nw0 >> 8) * 2048
            bsz = nw1
            ver, vid, fsize, _res, ps, ts, vs = struct.unpack_from("<IIIHHHH", allbin, off + 4)
            tbl = struct.unpack_from("<256H", allbin, off + 0x820 + ps * 512)
            # Extract per-VAG nominal playback rate from ToneAttr
            vag_rates: dict[int, float] = {}
            for p in range(ps):
                for t in range(16):
                    toff = off + 0x820 + (p * 16 + t) * 32
                    _pri, _mode, _vol, _pan, center, shift, mn, mx = struct.unpack_from("<8B", allbin, toff)
                    vag_id = struct.unpack_from("<H", allbin, toff + 22)[0]
                    if 1 <= vag_id <= vs and vag_id not in vag_rates:
                        ref_note = mn if (mx - mn) <= 1 else 60
                        vag_rates[vag_id] = 44100.0 * (2.0 ** ((ref_note - center - shift / 128.0) / 12.0))

            vags: dict[int, dict] = {}
            cur = 0
            for k in range(1, vs + 1):
                vsz = tbl[k] * 8
                if vsz >= 16:
                    raw = allbin[boff + cur : boff + cur + vsz]
                    hslice = vag_hash_slice(raw)
                    vags[k] = {
                        "vag_id": k,
                        "offset": cur,
                        "size": vsz,
                        "hash_len": len(hslice),
                        "fnv1a": fnv1a_64(hslice),
                        "psx_rate": int(round(vag_rates.get(k, 11025.0))),
                    }
                cur += vsz
            vabs.append({"index": len(vabs), "vh_id": i, "vb_id": i + 1, "vag_count": vs, "vags": vags})
    return vabs


@complete_pack
def build_audio_pack(
    arcade_zip: Path,
    psx_disc_path: Path,
    out_dir: Path,
    *,
    clone_zip: Path | None = None,
    bgm_mode: str = "all",
    include_sfx: bool = True,
    compiler: str | None = None,
    max_bgm_sec: float = 150.0,
    renderer: Path | None = None,
) -> dict:
    # Guard against accidentally writing extracted retail audio inside the git repository.
    resolved_out = out_dir.resolve()
    try:
        resolved_out.relative_to(ROOT.resolve())
        raise RuntimeError(f"Refusing to write audio pack inside repository tree: {resolved_out}")
    except ValueError:
        pass

    out_dir.mkdir(parents=True, exist_ok=True)
    print(f"[1/4] Loading & verifying Arcade ROM archive: {arcade_zip}")
    roms = ar.load_arcade_roms(arcade_zip, clone_zip=clone_zip, verify=True)
    wave_tbl = ar.parse_c352_waves(roms)
    print(f"      Verified {roms.variant}: {len(wave_tbl.records)} C352 waveforms ({wave_tbl.unique_rom_bytes:,} B)")

    print(f"[2/4] Reading US PSX disc metadata & VAB banks: {psx_disc_path}")
    xa_lbas: dict[str, int] = {}
    with psxdisc.Disc(str(psx_disc_path)) as disc:
        ez00_bytes = disc.read_file(disc.find("/EZ00.EXE"))
        allbin_bytes = disc.read_file(disc.find("/ALLBIN.BIN"))
        for xa_name in ("/BGM001.XA", "/BGM002.XA", "/BGM003.XA", "/BGM004.XA", "/BGM005.XA", "/BGM006.XA"):
            xa_lbas[xa_name] = disc.find(xa_name).lba
    vabs = parse_psx_vabs(ez00_bytes, allbin_bytes)
    print(f"      Parsed {len(vabs)} PSX VAB banks and {len(xa_lbas)} BGM XA file LBAs")

    manifest: dict = {
        "arcade_variant": roms.variant,
        "bgm_mode": bgm_mode,
        "bgm_tracks": [],
        "sfx_waves": [],
        "preserved_psx_only": {
            "xa_files": ["/RPG001.XA", "/RPG002.XA"],
            "bgm_channels": [
                "/BGM001.XA:f1_c1", "/BGM001.XA:f1_c5", "/BGM002.XA:f1_c0",
                "/BGM004.XA:f1_c6", "/BGM004.XA:f1_c7", "/BGM005.XA:f1_c1",
                "/BGM005.XA:f1_c2", "/BGM006.XA:f1_c7",
            ],
            "vab_banks": [2, 5, 10, 13, 14, 15, 16],
        },
    }

    # --- Step 3: Export SFX & Shared Fighter/Announcer Voice WAVs ---
    if include_sfx:
        print("[3/4] Extracting uncompressed C352 SFX & shared voice WAVs...")
        emitted_hashes: set[int] = set()
        for vab_idx, pairs in sorted(VAB_SFX_MAP.items()):
            vab = vabs[vab_idx]
            for vag_id, arc_uid in pairs:
                vinfo = vab["vags"].get(vag_id)
                if vinfo is None:
                    continue
                h = vinfo["fnv1a"]
                if h in emitted_hashes:
                    continue
                emitted_hashes.add(h)
                rec = wave_tbl.records[arc_uid]
                arc_sr = int(round(rec.rate_hz_note30))
                psx_sr = max(2000, min(44100, vinfo["psx_rate"]))
                pcm_s16 = ar.pcm_s8_to_s16_le(rec.pcm_s8)
                fname = f"vag_{h:016x}_r{psx_sr}.wav"
                out_path = out_dir / fname
                nsmp, peak = write_mono_s16_wav(out_path, pcm_s16, arc_sr)
                if peak == 0:
                    raise RuntimeError(f"Silent SFX WAV generated: {fname}")
                manifest["sfx_waves"].append({
                    "file": fname,
                    "fnv1a_64": f"{h:016x}",
                    "vab_index": vab_idx,
                    "vag_id": vag_id,
                    "psx_rate_hz": psx_sr,
                    "arcade_uid": arc_uid,
                    "arcade_rate_hz": arc_sr,
                    "samples": nsmp,
                    "duration_sec": round(nsmp / arc_sr, 3),
                    "peak_s16": peak,
                })
        print(f"      Wrote {len(manifest['sfx_waves'])} uncompressed C352 SFX/voice WAVs")
    else:
        print("[3/4] Skipping SFX/voice export (--no-sfx)")

    # --- Step 4: Render Arcade BGM Tracks via c352_quattro ---
    if bgm_mode != "none":
        active_map = [
            entry for entry in XA_BGM_MAP
            if bgm_mode == "all" or entry[4] == "arcade"
        ]
        unique_seqs = sorted({(seq_id, loops) for _, _, _, seq_id, _, loops in active_map})
        print(f"[4/4] Compiling c352_quattro and rendering {len(unique_seqs)} unique Arcade BGM tracks for {len(active_map)} XA slots...")
        with tempfile.TemporaryDirectory(prefix="c352_build_") as td:
            tmp = Path(td)
            exe = renderer or compile_c352_renderer(find_compiler(compiler), tmp)
            sub_bin = tmp / "sub_h83002.bin"
            wave_bin = tmp / "c352_wave0.bin"
            sub_bin.write_bytes(roms.sub_h83002)
            wave_bin.write_bytes(roms.c352_wave0)

            rendered_cache: dict[tuple[int, int], tuple[Path, dict]] = {}
            for seq_id, target_loops in unique_seqs:
                wav_tmp = tmp / f"seq_{seq_id:03d}.wav"
                cmd = [str(exe), sub_bin.name, wave_bin.name, str(seq_id), wav_tmp.name, f"{max_bgm_sec:.1f}", str(target_loops)]
                res = subprocess.run(cmd, capture_output=True, text=True, cwd=tmp, check=False,
                                     timeout=180, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
                if res.returncode != 0:
                    raise RuntimeError(f"c352_render failed for seq {seq_id}:\n{res.stderr}")
                stats = inspect_wav(wav_tmp)
                if stats["frames"] == 0 or stats["peak_s16"] == 0:
                    raise RuntimeError(f"Rendered silent BGM for seq {seq_id}")
                if stats["peak_s16"] >= 32767:
                    raise RuntimeError(f"Clipping detected in seq {seq_id}: peak={stats['peak_s16']}")
                rendered_cache[(seq_id, target_loops)] = (wav_tmp, stats)

            for xa_name, fn, cn, seq_id, kind, target_loops in active_map:
                lba = xa_lbas[xa_name]
                fname = f"xa_{lba}_f{fn}_c{cn}.wav"
                src_wav, stats = rendered_cache[(seq_id, target_loops)]
                shutil.copyfile(src_wav, out_dir / fname)
                manifest["bgm_tracks"].append({
                    "file": fname,
                    "psx_xa": xa_name,
                    "lba": lba,
                    "xa_file_num": fn,
                    "xa_channel": cn,
                    "psx_mix_kind": kind,
                    "arcade_seq_id": seq_id,
                    **stats,
                })
        print(f"      Wrote {len(manifest['bgm_tracks'])} 44.1 kHz stereo Arcade BGM WAVs")
    else:
        print("[4/4] Skipping BGM export (--bgm-mode none)")

    manifest_path = out_dir / "audio-pack-manifest.json"
    manifest_path.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Done! Manifest: {manifest_path}")
    return manifest


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Build OpenEhrgeiz --audio-pack from Ehrgeiz System 12 ROMs & US PSX disc.")
    parser.add_argument("--arcade-zip", type=Path, required=True, help="Path to MAME ehrgeiz.zip (EG2/VER.A)")
    parser.add_argument("--clone-zip", type=Path, default=None, help="Optional path to ehrgeizua.zip (EG3/VER.A)")
    parser.add_argument("--psx-disc", type=Path, required=True, help="Path to US SLUS-00809 .cue or .bin disc image")
    parser.add_argument("--out", type=Path, required=True, help="External output directory for audio pack WAVs")
    parser.add_argument("--bgm-mode", choices=("all", "arcade-only", "none"), default="all",
                        help="Replace all 40 Arcade-derived XA channels (27 Arcade-mix + 13 Arrange), 27 Arcade-mix only, or none")
    parser.add_argument("--no-sfx", action="store_true", help="Skip SPU VAG SFX/voice WAV generation")
    parser.add_argument("--compiler", default=None, help="Override C11 compiler for c352_quattro.c")
    args = parser.parse_args(argv)

    try:
        build_audio_pack(
            args.arcade_zip,
            args.psx_disc,
            args.out,
            clone_zip=args.clone_zip,
            bgm_mode=args.bgm_mode,
            include_sfx=not args.no_sfx,
            compiler=args.compiler,
        )
    except Exception as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
