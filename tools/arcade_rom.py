#!/usr/bin/env python3
"""Clean-room Namco System 12 Ehrgeiz arcade ROM reader and asset parser.

Standard library only (Python 3.10+); optional Pillow helpers when PIL is available.
Read-only on user-supplied MAME ROM archives (ehrgeiz.zip / ehrgeizua.zip).
Zero retail game data is embedded; only verification checksums and format offsets.

Public API:
    load_arcade_roms(zip_path, clone_zip=None, verify=True) -> ArcadeROMSet
    decompress_df0b(data) -> bytes
    decompress_lzss(data) -> bytes
    read_archive_entry(roms, entry_id) -> bytes
    archive_entry_meta(roms, entry_id) -> ArchiveEntry
    unpack_pack(data) -> list[bytes] | None
    parse_robtex(data) -> list[RobTexTile] | None
    parse_tim(data, offset=0) -> TimImage | None
    parse_c352_waves(roms) -> C352WaveTable
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import hashlib
from pathlib import Path
import struct
import sys
import zipfile
import zlib

# Expected ROM members, sizes, CRC32s, and SHA-1s for Namco System 12 Ehrgeiz
# (World parent EG2/VER.A = ehrgeiz.zip; US clone EG3/VER.A = ehrgeizua.zip).
EG2_ROMS: dict[str, tuple[int, int, str]] = {
    "eg2vera.2e":  (0x200000, 0x9174EC90, "273bb9c9f0a7eb48470601a0eadf450908ac4d92"),
    "eg2vera.2j":  (0x200000, 0xA8388248, "89eeb6095cc8c7ad6cdc8480cff6f688f07f64d7"),
    "eg1rom0l.12": (0x800000, 0xFE11A48E, "bdb2af5949bb4a324dab01489e9488aa5b9bd129"),
    "eg1rom0u.11": (0x800000, 0x7CB90C25, "0ff6f7bf8b7eb2e0706bd235fcb9a95ea639fae6"),
    "eg1fl1l.9":   (0x200000, 0xDD4CAC2B, "f49d0055303b3d8639e94f93bce6bf160cc99913"),
    "eg1fl1u.10":  (0x200000, 0xE3348407, "829bf1be0f74fd385e325d774f1449e28aba1e4d"),
    "eg1fl2l.7":   (0x200000, 0x34493262, "9dd5b1b25e7232460bf5ee5b339d9f536ec26979"),
    "eg1fl2u.8":   (0x200000, 0x4FB84F1D, "714e0ef56871d7b4568bc6dda08bbb1c01dbba37"),
    "eg1fl3l.5":   (0x200000, 0xF9441F87, "70944160620ba2fc80b4fc3a7b61c33622298a8b"),
    "eg1fl3u.6":   (0x200000, 0xCEA397DE, "3791dbadb5699c805c27930e59c61af4d62f77f7"),
    "eg1vera.11s": (0x080000, 0x9E44645E, "374eb4a4c09d6b5b7af5ff0efec16b4d2aacbe2b"),
    "eg1wave0.2":  (0x800000, 0x961FE69F, "0189a061959a8d94b9d2db627911264faf9f28fd"),
}

EG3_ROMS: dict[str, tuple[int, int, str]] = {
    "eg3vera.2l":  (0x200000, 0x64C00FF0, "fc7980bc8d98c810aed2eb6b3265d150784dfc15"),
    "eg3vera.2p":  (0x200000, 0xE722C030, "4669a7861c14d97048728989708a0fa3733f83a8"),
}

# Archive directory tables in mainrom (ROM_off = (RAM_addr - 0x80000000) + 0x18000):
#   (name, mainrom_table_off, count, base_id, region, region_base_off)
ARCHIVE_TABLES: tuple[tuple[str, int, int, int, str, int], ...] = (
    ("ALLBIN",  0x14078C, 403, 0,     "banked", 0x0000000),
    ("ALLBIN2", 0x141424, 279, 10001, "banked", 0x1000000),
    ("ALLBINP", 0x141CDC, 18,  20001, "main",   0x01A0000),
)

# Namco Quattro (H8/3002 sub ROM) table locations in sub_h83002.bin
QUATTRO_PITCH_TABLE_OFF = 0x7250
QUATTRO_PITCH_TABLE_LEN = 108
QUATTRO_SEQ_TABLE_OFF   = 0x800E
QUATTRO_SEQ_TABLE_END   = 0x842E
QUATTRO_WAVE_TABLE_OFF  = 0x842E
QUATTRO_WAVE_DATA_END   = 0x9A8C
C352_CLOCK_HZ           = 25_401_600.0
C352_DIVIDER            = 288.0
C352_BASE_RATE_HZ       = C352_CLOCK_HZ / C352_DIVIDER  # 88,200 Hz


class ArcadeROMError(RuntimeError):
    """Raised when an arcade ROM archive is missing expected files or fails verification."""


@dataclass(frozen=True)
class ROMHashRecord:
    name: str
    size: int
    crc32: int
    sha1: str
    sha256: str


@dataclass(frozen=True)
class ArcadeROMSet:
    variant: str
    mainrom: bytes
    mainrom_eg2: bytes
    mainrom_eg3: bytes | None
    bankedroms_raw: bytes
    bankedroms_logical: bytes
    sub_h83002: bytes
    c352_wave0: bytes
    rom_hashes: dict[str, ROMHashRecord]


@dataclass(frozen=True)
class ArchiveEntry:
    entry_id: int
    archive: str
    sector: int
    offset: int
    size: int
    flag: int
    region: str


@dataclass(frozen=True)
class RobTexTile:
    x: int
    y: int
    type: int
    w16: int
    h: int
    data: bytes

    def __getitem__(self, key: str):
        return getattr(self, key)


@dataclass(frozen=True)
class TimClut:
    x: int
    y: int
    w: int
    h: int
    data: bytes

    def __getitem__(self, key: str):
        return getattr(self, key)


@dataclass(frozen=True)
class TimImage:
    bpp: int
    has_clut: bool
    clut: TimClut | None
    x: int
    y: int
    w16: int
    h: int
    w_px: int
    pdata: bytes
    offset: int
    end_offset: int

    def __getitem__(self, key: str):
        return getattr(self, key)


@dataclass(frozen=True)
class C352WaveSegment:
    bank: int
    unk: int
    flags: int
    start: int
    end: int
    lo_addr: int
    hi_addr: int
    loop: int | None
    length: int


@dataclass(frozen=True)
class C352WaveRecord:
    uid: int
    addr: int
    b0: int
    b1: int
    segments: tuple[C352WaveSegment, ...]
    pcm_s8: bytes
    is_mulaw: bool
    is_looped: bool
    is_reverse: bool
    is_linked: bool
    rate_hz_note30: float


@dataclass(frozen=True)
class C352WaveTable:
    slot_to_uid: tuple[int, ...]
    records: tuple[C352WaveRecord, ...]
    pitch_table: tuple[int, ...]
    sequence_addrs: tuple[tuple[int, int], ...]  # (bank, full_addr)
    unique_rom_bytes: int
    total_segment_bytes: int


def interleave_16_byte(even_bytes: bytes, odd_bytes: bytes) -> bytes:
    """Interleave two byte streams at even (+0) and odd (+1) positions (ROM_LOAD16_BYTE)."""
    if len(even_bytes) != len(odd_bytes):
        raise ArcadeROMError(f"interleave size mismatch: {len(even_bytes)} != {len(odd_bytes)}")
    out = bytearray(len(even_bytes) * 2)
    out[0::2] = even_bytes
    out[1::2] = odd_bytes
    return bytes(out)


def swap16(data: bytes) -> bytes:
    """Swap bytes within every 16-bit halfword (ROM_LOAD16_WORD_SWAP / banked-ROM logical view)."""
    if len(data) & 1:
        raise ArcadeROMError(f"swap16 requires even length, got {len(data)}")
    out = bytearray(len(data))
    out[0::2] = data[1::2]
    out[1::2] = data[0::2]
    return bytes(out)


def _read_zip_members(
    zip_path: Path,
    expected: dict[str, tuple[int, int, str]],
    verify: bool,
) -> tuple[dict[str, bytes], dict[str, ROMHashRecord]]:
    if not zip_path.is_file():
        raise ArcadeROMError(f"ROM archive not found: {zip_path}")
    blobs: dict[str, bytes] = {}
    records: dict[str, ROMHashRecord] = {}
    with zipfile.ZipFile(zip_path, "r") as zf:
        by_lower = {Path(info.filename).name.lower(): info for info in zf.infolist() if not info.is_dir()}
        for name, (exp_size, exp_crc, exp_sha1) in expected.items():
            info = by_lower.get(name.lower())
            if info is None:
                raise ArcadeROMError(f"missing {name} in {zip_path}")
            if info.file_size != exp_size:
                raise ArcadeROMError(f"{name}: expected exactly {exp_size} bytes")
            data = zf.read(info)
            crc = zlib.crc32(data) & 0xFFFFFFFF
            sha1 = hashlib.sha1(data).hexdigest()
            sha256 = hashlib.sha256(data).hexdigest()
            if verify:
                if len(data) != exp_size:
                    raise ArcadeROMError(f"{name}: size 0x{len(data):x} != expected 0x{exp_size:x}")
                if crc != exp_crc:
                    raise ArcadeROMError(f"{name}: CRC32 {crc:08x} != expected {exp_crc:08x}")
                if sha1 != exp_sha1:
                    raise ArcadeROMError(f"{name}: SHA1 {sha1} != expected {exp_sha1}")
            blobs[name] = data
            records[name] = ROMHashRecord(name=name, size=len(data), crc32=crc, sha1=sha1, sha256=sha256)
    return blobs, records


def load_arcade_roms(
    zip_path: Path | str,
    clone_zip: Path | str | None = None,
    verify: bool = True,
) -> ArcadeROMSet:
    """Load, verify, and reconstruct all Ehrgeiz System 12 ROM regions (read-only)."""
    parent_path = Path(zip_path)
    eg2, hashes = _read_zip_members(parent_path, EG2_ROMS, verify=verify)

    mainrom_eg2 = interleave_16_byte(eg2["eg2vera.2e"], eg2["eg2vera.2j"])
    mainrom_eg3: bytes | None = None
    variant = "EG2"

    if clone_zip is not None:
        eg3, eg3_hashes = _read_zip_members(Path(clone_zip), EG3_ROMS, verify=verify)
        hashes.update(eg3_hashes)
        mainrom_eg3 = interleave_16_byte(eg3["eg3vera.2l"], eg3["eg3vera.2p"])
        variant = "EG3"

    banked = bytearray(0x1C00000)
    banked[0x0000000:0x1000000] = interleave_16_byte(eg2["eg1rom0l.12"], eg2["eg1rom0u.11"])
    banked[0x1000000:0x1400000] = interleave_16_byte(eg2["eg1fl1l.9"], eg2["eg1fl1u.10"])
    banked[0x1400000:0x1800000] = interleave_16_byte(eg2["eg1fl2l.7"], eg2["eg1fl2u.8"])
    banked[0x1800000:0x1C00000] = interleave_16_byte(eg2["eg1fl3l.5"], eg2["eg1fl3u.6"])
    banked_raw = bytes(banked)
    # Ehrgeiz's MIPS banked-ROM reader at ROM 0x096358 (RAM 0x8007e358) byte-swaps
    # every 16-bit halfword read from the 0x1fa00000 bank window.
    banked_logical = swap16(banked_raw)

    sub_h83002 = swap16(eg2["eg1vera.11s"])
    c352_wave0 = eg2["eg1wave0.2"]

    return ArcadeROMSet(
        variant=variant,
        mainrom=mainrom_eg3 if mainrom_eg3 is not None else mainrom_eg2,
        mainrom_eg2=mainrom_eg2,
        mainrom_eg3=mainrom_eg3,
        bankedroms_raw=banked_raw,
        bankedroms_logical=banked_logical,
        sub_h83002=sub_h83002,
        c352_wave0=c352_wave0,
        rom_hashes=hashes,
    )


def decompress_df0b(data: bytes) -> bytes:
    """Decode DreamFactory 0x0b block bit-RLE/cache. Arcade 0x8007c0a4 only initializes a stream."""
    if len(data) < 4 or data[0] != 0x0B:
        raise ValueError("not a DF0B stream (expected leading byte 0x0b)")
    padded = data + b"\x00" * 16
    bit_pos = 0

    def get_bits(n: int) -> int:
        nonlocal bit_pos
        byte_idx = bit_pos >> 3
        bit_off = bit_pos & 7
        val = int.from_bytes(padded[byte_idx : byte_idx + 5], "little")
        bit_pos += n
        return (val >> bit_off) & ((1 << n) - 1)

    _ = get_bits(8)
    total_size = get_bits(16) | (get_bits(8) << 16)
    if total_size == 0 or total_size > 0x400000:
        raise ValueError(f"invalid DF0B uncompressed size: {total_size}")

    out = bytearray()
    cache = [0] * 16
    rem = total_size
    while rem > 0:
        blk = min(256, rem)
        rem -= blk
        mode = get_bits(4)
        if mode == 0:
            for _ in range((blk + 3) // 4):
                out.extend(struct.pack("<I", get_bits(32)))
            if len(out) > total_size:
                del out[total_size:]
            continue
        if mode not in (1, 2, 3, 4, 5, 6):
            raise ValueError(f"invalid DF0B block mode: {mode}")

        count_left = (blk << 3) >> (2 if mode in (1, 2) else (3 if mode in (3, 4) else 4))
        cache_idx = 0
        nib_hi = False
        nib_lo = 0
        while count_left > 0:
            if get_bits(1) == 0:
                run = 1
            elif get_bits(1) == 0:
                run = 2
            else:
                run = get_bits(4)
                if run == 0:
                    run = get_bits(8)

            if mode == 1:
                val = get_bits(4)
            elif mode == 2:
                if get_bits(1) == 0:
                    val = get_bits(4)
                    cache_idx ^= 1
                    cache[cache_idx] = val
                else:
                    cache_idx ^= 1
                    val = cache[cache_idx]
            elif mode == 3:
                val = get_bits(8)
            elif mode == 4:
                val = get_bits(8) if get_bits(1) == 0 else cache[get_bits(2)]
                cache_idx = (cache_idx + 1) & 3
                cache[cache_idx] = val
            elif mode == 5:
                val = get_bits(16)
            else:  # mode == 6
                val = get_bits(16) if get_bits(1) == 0 else cache[get_bits(4)]
                cache_idx = (cache_idx + 1) & 15
                cache[cache_idx] = val

            count_left -= run
            if mode in (1, 2):
                for _ in range(run):
                    if not nib_hi:
                        nib_lo = val & 0xF
                        nib_hi = True
                    else:
                        out.append(nib_lo | ((val & 0xF) << 4))
                        nib_hi = False
            elif mode in (3, 4):
                out.extend(bytes([val & 0xFF]) * run)
            else:
                out.extend(struct.pack("<H", val & 0xFFFF) * run)
    return bytes(out[:total_size])


def decompress_lzss(data: bytes) -> bytes:
    """Decompress DreamFactory MSB-first LZSS stream (Arcade 0x800c0680, 1 KB ring r=1)."""
    if len(data) < 5:
        raise ValueError("LZSS input too short")
    uncomp_size = struct.unpack_from("<I", data, 0)[0]
    if uncomp_size == 0 or uncomp_size > 0x400000:
        raise ValueError(f"invalid LZSS uncompressed size: {uncomp_size}")
    src = data[4:]
    bit_pos = 0
    total_bits = len(src) * 8

    def get_bits(n: int) -> int:
        nonlocal bit_pos
        if bit_pos + n > total_bits:
            raise EOFError("truncated LZSS bitstream")
        res = 0
        for _ in range(n):
            b = (src[bit_pos >> 3] >> (7 - (bit_pos & 7))) & 1
            res = (res << 1) | b
            bit_pos += 1
        return res

    ring = bytearray(1024)
    r = 1
    out = bytearray()
    while len(out) < uncomp_size:
        if get_bits(1):
            b = get_bits(8)
            out.append(b)
            ring[r] = b
            r = (r + 1) & 0x3FF
        else:
            pos = get_bits(10)
            ln = get_bits(4) + 2
            for k in range(ln):
                b = ring[(pos + k) & 0x3FF]
                out.append(b)
                ring[r] = b
                r = (r + 1) & 0x3FF
                if len(out) >= uncomp_size:
                    break
    return bytes(out[:uncomp_size])


def archive_entry_meta(roms: ArcadeROMSet, entry_id: int) -> ArchiveEntry:
    """Resolve an archive ID (ALLBIN 0..402, ALLBIN2 10001..10279, ALLBINP 20001..20018)."""
    for name, table_off, count, base_id, region, base_off in ARCHIVE_TABLES:
        if base_id <= entry_id < base_id + count:
            idx = entry_id - base_id
            sector, w1 = struct.unpack_from("<II", roms.mainrom, table_off + idx * 8)
            size = w1 >> 8
            flag = w1 & 0xFF
            offset = base_off + sector * 2048
            return ArchiveEntry(
                entry_id=entry_id,
                archive=name,
                sector=sector,
                offset=offset,
                size=size,
                flag=flag,
                region=region,
            )
    raise KeyError(f"unknown arcade archive entry_id: {entry_id}")


def read_archive_entry(roms: ArcadeROMSet, entry_id: int) -> bytes:
    """Return raw bytes for an archive ID from ALLBIN, ALLBIN2, or ALLBINP."""
    meta = archive_entry_meta(roms, entry_id)
    buf = roms.bankedroms_logical if meta.region == "banked" else roms.mainrom
    return buf[meta.offset : meta.offset + meta.size]


def iter_archive_entries(roms: ArcadeROMSet, archive: str | None = None) -> list[ArchiveEntry]:
    """List metadata for all entries across ALLBIN, ALLBIN2, and ALLBINP (or one archive)."""
    out: list[ArchiveEntry] = []
    for name, _, count, base_id, _, _ in ARCHIVE_TABLES:
        if archive is not None and name != archive:
            continue
        for i in range(count):
            out.append(archive_entry_meta(roms, base_id + i))
    return out


def unpack_pack(data: bytes) -> list[bytes] | None:
    """Unpack a DreamFactory offset-table PACK container: [u32 count, u32 off[0..count]]."""
    if len(data) < 12:
        return None
    cnt = struct.unpack_from("<I", data, 0)[0]
    if not (1 <= cnt <= 256) or len(data) < 4 + 4 * (cnt + 1):
        return None
    offs = struct.unpack_from(f"<{cnt + 1}I", data, 4)
    if offs[0] not in (4 + 4 * cnt, 4 + 4 * (cnt + 1)):
        return None
    if offs[-1] > len(data) or any(offs[i] > offs[i + 1] for i in range(cnt)):
        return None
    return [data[offs[i] : offs[i + 1]] for i in range(cnt)]


def parse_robtex(data: bytes) -> list[RobTexTile] | None:
    """Parse a DreamFactory ROBTEX VRAM tile list (decompressed if DF0B-prefixed)."""
    buf = data
    if len(buf) >= 4 and buf[0] == 0x0B:
        try:
            buf = decompress_df0b(buf)
        except ValueError:
            return None
    if len(buf) < 16:
        return None
    cnt = struct.unpack_from("<I", buf, 0)[0]
    if not (1 <= cnt <= 300):
        return None
    pos = 4
    tiles: list[RobTexTile] = []
    for _ in range(cnt):
        if pos + 12 > len(buf):
            return None
        x, y, ttype, w16, h = struct.unpack_from("<HHIHH", buf, pos)
        pos += 12
        nbytes = w16 * h * 2
        if ttype not in (0, 1, 2, 256) or w16 == 0 or h == 0 or pos + nbytes > len(buf):
            return None
        tiles.append(RobTexTile(x=x, y=y, type=ttype, w16=w16, h=h, data=buf[pos : pos + nbytes]))
        pos += nbytes
    if not (0 <= len(buf) - pos <= 4):
        return None
    return tiles


def parse_tim(data: bytes, offset: int = 0) -> TimImage | None:
    """Parse a single PSX TIM image starting at `offset` (validating VRAM bounds)."""
    if offset + 20 > len(data):
        return None
    magic, flags = struct.unpack_from("<II", data, offset)
    if magic != 0x10 or (flags & ~0x0F) != 0:
        return None
    bpp_mode = flags & 3
    has_clut = bool(flags & 8)
    pos = offset + 8
    clut: TimClut | None = None
    if has_clut:
        if pos + 12 > len(data):
            return None
        cbnum, cx, cy, cw, ch = struct.unpack_from("<IHHHH", data, pos)
        if cw == 0 or ch == 0 or cx >= 1024 or cy >= 1024 or cbnum != 12 + cw * ch * 2 or pos + cbnum > len(data):
            return None
        clut = TimClut(x=cx, y=cy, w=cw, h=ch, data=data[pos + 12 : pos + cbnum])
        pos += cbnum
    if pos + 12 > len(data):
        return None
    pbnum, px, py, pw, ph = struct.unpack_from("<IHHHH", data, pos)
    if pw == 0 or ph == 0 or px >= 1024 or py >= 1024 or pbnum != 12 + pw * ph * 2 or pos + pbnum > len(data):
        return None
    pdata = data[pos + 12 : pos + pbnum]
    pos += pbnum
    bpp_bits = {0: 4, 1: 8, 2: 15, 3: 24}[bpp_mode]
    px_w = {0: pw * 4, 1: pw * 2, 2: pw, 3: (pw * 2) // 3}[bpp_mode]
    return TimImage(
        bpp=bpp_bits,
        has_clut=has_clut,
        clut=clut,
        x=px,
        y=py,
        w16=pw,
        h=ph,
        w_px=px_w,
        pdata=pdata,
        offset=offset,
        end_offset=pos,
    )


def bgr555_to_rgba(c16: int) -> tuple[int, int, int, int]:
    """Decode PSX 16-bit BGR555+STP word to RGBA8 (0x0000 -> transparent, else opaque)."""
    if c16 == 0:
        return (0, 0, 0, 0)
    r = ((c16 & 0x1F) * 255) // 31
    g = (((c16 >> 5) & 0x1F) * 255) // 31
    b = (((c16 >> 10) & 0x1F) * 255) // 31
    return (r, g, b, 255)


def tim_to_rgba(tim: TimImage, clut_row: int = 0) -> bytes:
    """Decode a TimImage to packed RGBA8 bytes (stdlib only, no Pillow required)."""
    w, h = tim.w_px, tim.h
    out = bytearray(w * h * 4)
    pdata = tim.pdata
    stride = tim.w16 * 2
    if tim.bpp == 4:
        pal = [(i * 17, i * 17, i * 17, 255) for i in range(16)]
        if tim.clut is not None:
            cd = tim.clut.data
            base = clut_row * tim.clut.w * 2
            pal = [bgr555_to_rgba(struct.unpack_from("<H", cd, base + i * 2)[0]) for i in range(min(16, len(cd) // 2))]
        o = 0
        for y in range(h):
            row = y * stride
            for x in range(w):
                b = pdata[row + (x >> 1)]
                idx = (b >> 4) if (x & 1) else (b & 0xF)
                out[o : o + 4] = bytes(pal[idx])
                o += 4
    elif tim.bpp == 8:
        pal = [(i, i, i, 255) for i in range(256)]
        if tim.clut is not None:
            cd = tim.clut.data
            base = clut_row * tim.clut.w * 2
            pal = [bgr555_to_rgba(struct.unpack_from("<H", cd, base + i * 2)[0]) for i in range(min(256, len(cd) // 2))]
        o = 0
        for y in range(h):
            row = y * stride
            for x in range(w):
                out[o : o + 4] = bytes(pal[pdata[row + x]])
                o += 4
    elif tim.bpp == 15:
        o = 0
        for y in range(h):
            row = y * stride
            for x in range(w):
                c16 = struct.unpack_from("<H", pdata, row + x * 2)[0]
                out[o : o + 4] = bytes(bgr555_to_rgba(c16))
                o += 4
    else:
        raise ValueError(f"unsupported TIM bpp: {tim.bpp}")
    return bytes(out)


def calc_c352_rate_hz(
    pitch_table: tuple[int, ...],
    b0: int,
    b1: int,
    note: int = 0x30,
    base_rate_hz: float = C352_BASE_RATE_HZ,
) -> float:
    """Compute effective C352 playback sample rate in Hz from Quattro (b0, b1) pitch offset."""
    idx = note + b1
    if idx < 0:
        f = float(pitch_table[0])
    elif idx >= len(pitch_table) - 1:
        f = float(pitch_table[-1])
    else:
        f = pitch_table[idx] + ((pitch_table[idx + 1] - pitch_table[idx]) * b0) / 256.0
    return base_rate_hz * (f / 65536.0)


def parse_c352_waves(roms: ArcadeROMSet) -> C352WaveTable:
    """Parse Namco Quattro wave, pitch, and sequence tables from sub_h83002 + c352_wave0."""
    sub = roms.sub_h83002
    wrom = roms.c352_wave0

    pitch_table = struct.unpack_from(f">{QUATTRO_PITCH_TABLE_LEN}H", sub, QUATTRO_PITCH_TABLE_OFF)

    first_entry = struct.unpack_from("<H", sub, QUATTRO_WAVE_TABLE_OFF)[0]
    n_slots = (first_entry - QUATTRO_WAVE_TABLE_OFF) // 2
    slot_ptrs = [struct.unpack_from("<H", sub, QUATTRO_WAVE_TABLE_OFF + 2 * i)[0] for i in range(n_slots)]
    unique_ptrs = sorted(set(slot_ptrs))
    ptr_to_uid = {p: i for i, p in enumerate(unique_ptrs)}
    slot_to_uid = tuple(ptr_to_uid[p] for p in slot_ptrs)

    records: list[C352WaveRecord] = []
    spans: list[tuple[int, int]] = []
    tot_seg_bytes = 0

    for uid, p in enumerate(unique_ptrs):
        nxt = unique_ptrs[uid + 1] if uid + 1 < len(unique_ptrs) else QUATTRO_WAVE_DATA_END
        rec = sub[p:nxt]
        b0, b1 = rec[0], rec[1]
        pos = 2
        segs: list[C352WaveSegment] = []
        pcm = bytearray()
        any_mulaw = False
        any_loop = False
        any_rev = False
        any_link = False

        while pos + 8 <= len(rec):
            bank, unk, flg, start, end = struct.unpack_from("<BBHHH", rec, pos)
            pos += 8
            loop = None
            if flg & 0x0002:
                any_loop = True
                if pos + 2 <= len(rec):
                    loop = struct.unpack_from("<H", rec, pos)[0]
                    pos += 2
            if flg & 0x0001:
                any_rev = True
            if flg & 0x0008:
                any_mulaw = True
            if flg & 0x0020:
                any_link = True

            if flg & 0x0001:
                abs_s = (bank << 16) | start
                abs_e = (bank << 16) | end
                if abs_s >= abs_e:
                    lo_addr, hi_addr = abs_e, abs_s
                    chunk = wrom[abs_e : abs_s + 1][::-1]
                else:
                    abs_e2 = ((bank - 1) << 16) | end if bank > 0 else end
                    if abs_s >= abs_e2:
                        lo_addr, hi_addr = abs_e2, abs_s
                        chunk = wrom[abs_e2 : abs_s + 1][::-1]
                    else:
                        lo_addr, hi_addr = abs_s, abs_e
                        chunk = wrom[abs_s : abs_e + 1]
            else:
                abs_s = (bank << 16) | start
                abs_e = ((bank + (1 if end < start else 0)) << 16) | end
                lo_addr, hi_addr = abs_s, abs_e
                chunk = wrom[abs_s : abs_e + 1]

            pcm.extend(chunk)
            tot_seg_bytes += len(chunk)
            spans.append((lo_addr, hi_addr))
            segs.append(
                C352WaveSegment(
                    bank=bank,
                    unk=unk,
                    flags=flg,
                    start=start,
                    end=end,
                    lo_addr=lo_addr,
                    hi_addr=hi_addr,
                    loop=loop,
                    length=len(chunk),
                )
            )

        records.append(
            C352WaveRecord(
                uid=uid,
                addr=p,
                b0=b0,
                b1=b1,
                segments=tuple(segs),
                pcm_s8=bytes(pcm),
                is_mulaw=any_mulaw,
                is_looped=any_loop,
                is_reverse=any_rev,
                is_linked=any_link,
                rate_hz_note30=calc_c352_rate_hz(pitch_table, b0, b1, note=0x30),
            )
        )

    spans.sort()
    merged: list[tuple[int, int]] = []
    for lo, hi in spans:
        if merged and lo <= merged[-1][1] + 1:
            merged[-1] = (merged[-1][0], max(merged[-1][1], hi))
        else:
            merged.append((lo, hi))
    unique_rom_bytes = sum(hi - lo + 1 for lo, hi in merged)

    seq_cnt = (QUATTRO_SEQ_TABLE_END - QUATTRO_SEQ_TABLE_OFF) // 3
    seq_addrs: list[tuple[int, int]] = []
    for i in range(seq_cnt):
        lo, hi, bnk = struct.unpack_from("<BBB", sub, QUATTRO_SEQ_TABLE_OFF + 3 * i)
        seq_addrs.append((bnk, (bnk << 16) | (hi << 8) | lo))

    return C352WaveTable(
        slot_to_uid=slot_to_uid,
        records=tuple(records),
        pitch_table=pitch_table,
        sequence_addrs=tuple(seq_addrs),
        unique_rom_bytes=unique_rom_bytes,
        total_segment_bytes=tot_seg_bytes,
    )


def pcm_s8_to_s16_le(pcm_s8: bytes) -> bytes:
    """Convert signed 8-bit linear PCM bytes to signed 16-bit little-endian PCM."""
    out = bytearray(len(pcm_s8) * 2)
    for i, b in enumerate(pcm_s8):
        v = (b - 256 if b >= 128 else b) << 8
        struct.pack_into("<h", out, i * 2, v)
    return bytes(out)


def _cli(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description="Verify and inspect Ehrgeiz System 12 arcade ROM archives.")
    parser.add_argument("arcade_zip", type=Path, help="Path to ehrgeiz.zip (EG2/VER.A)")
    parser.add_argument("--clone-zip", type=Path, default=None, help="Optional path to ehrgeizua.zip (EG3/VER.A)")
    args = parser.parse_args(argv)

    roms = load_arcade_roms(args.arcade_zip, clone_zip=args.clone_zip)
    entries = iter_archive_entries(roms)
    waves = parse_c352_waves(roms)
    rob0 = unpack_pack(read_archive_entry(roms, 10007))
    rt = parse_robtex(rob0[2]) if rob0 else None
    scr = decompress_lzss(read_archive_entry(roms, 20001))
    scr_sub = unpack_pack(scr)
    t0 = parse_tim(scr_sub[0]) if scr_sub else None

    print(f"Verified Ehrgeiz System 12 ({roms.variant}): {len(roms.rom_hashes)} ROMs OK")
    print(f"  mainrom={len(roms.mainrom):,} B  bankedroms_logical={len(roms.bankedroms_logical):,} B")
    print(f"  sub_h83002={len(roms.sub_h83002):,} B  c352_wave0={len(roms.c352_wave0):,} B")
    print(f"  Archive entries: {len(entries)} (ALLBIN 0..402, ALLBIN2 10001..10279, ALLBINP 20001..20018)")
    print(f"  Sanity ROBTEX (10007/sub2): {len(rt) if rt else 0} tiles")
    print(f"  Sanity LZSS+TIM (20001/sub0): {t0.w_px}x{t0.h}@{t0.bpp}bpp" if t0 else "  Sanity LZSS+TIM failed")
    print(f"  C352 waves: {len(waves.slot_to_uid)} slots / {len(waves.records)} unique ({waves.unique_rom_bytes:,} B / {len(roms.c352_wave0):,} B)")
    return 0


if __name__ == "__main__":
    sys.exit(_cli())
