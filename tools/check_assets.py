#!/usr/bin/env python3
"""Compare the standalone C catalog with the Python pack builders on local media.

Run in the source tree with --home pointing to the installed OpenEhrgeiz/us
directory. Each edition is optional. No compiler output or decoded data is kept.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
from types import SimpleNamespace

import arcade_cache
import arcade_rom
import build_arcade_texpack as textures
import build_headless

ROOT = Path(__file__).resolve().parents[1]
FNV_OFFSET = 14695981039346656037
PROGRAMS = {
    "arcade-eg2": "1e2b51a7fd955d0d9979880d4500fc576ca30bb07d30f32686b6657af6411a12",
    "arcade-eg3": "d528cf391b2b21df81b157a2b289da75ab18ebb761b4389531c1bbbc819af2d1",
}
BANK = "13149c3f25fa4f71ad1cd71b0d3e2d0f551ad5c315febb7b4f7999f9a2783134"


def verify(file: Path, expected: str):
    if arcade_cache.digest(file) != expected:
        raise ValueError(f"{file.name} failed its media check. Rerun setup for that edition.")


def records(folder: Path):
    if folder.name == "game":
        disc = folder / "disc.bin"
        metadata = json.loads((ROOT / "data/disc-us.json").read_text(encoding="utf-8"))
        verify(disc, metadata["image"]["sha256"])
        ez00, allbin = textures.read_psx_ez00_and_allbin(disc)
        toc = textures.parse_psx_toc(ez00)
        for i, sector, flags, size in toc:
            yield i, sector, flags, size, textures.read_psx_entry(allbin, toc, i)
    else:
        main, bank = folder / "roms/mainrom.bin", folder / "roms/bankedroms_raw.bin"
        verify(main, PROGRAMS[folder.name])
        verify(bank, BANK)
        roms = SimpleNamespace(mainrom=main.read_bytes(), bankedroms_logical=arcade_rom.swap16(bank.read_bytes()))
        for e in arcade_rom.iter_archive_entries(roms):
            yield e.entry_id, e.sector, e.flag, e.size, arcade_rom.read_archive_entry(roms, e.entry_id)


def expected(folder: Path):
    for index, sector, flags, size, raw in records(folder):
        if size != len(raw):
            raise ValueError(f"Truncated record {index}")
        children = arcade_rom.unpack_pack(raw)
        # Strict PACK headers include a count, the start offsets and a final end offset.
        if children and int.from_bytes(raw[4:8], "little") != 8 + 4 * len(children):
            children = None
        count = total = 0
        digest = FNV_OFFSET
        for data in children or [raw]:
            if len(data) < 8 or data[0] != 11 or len(data) % 4:
                continue
            length = int.from_bytes(data[1:4], "little")
            if not 0 < length <= 4194304 or length % 4:
                continue
            out = arcade_rom.decompress_df0b(data)
            digest = textures.fnv1a_bytes(digest, out)
            count += 1
            total += len(out)
        yield [index, sector, flags, size, textures.fnv1a_bytes(FNV_OFFSET, raw),
               len(children or []), count, total, digest, 0]


def compare(binary: Path, folder: Path) -> dict:
    mode = "psx" if folder.name == "game" else "arcade"
    result = subprocess.run([binary, mode], cwd=folder, check=True, capture_output=True, timeout=60)
    rows = [list(map(int, line.split())) for line in result.stdout.splitlines()]
    if len(rows) != (576 if mode == "psx" else 700):
        raise ValueError(f"{folder.name}: unexpected record count")
    for actual, reference in zip(rows, expected(folder), strict=True):
        if actual != reference:
            raise ValueError(f"{folder.name} record {reference[0]}: C {actual} != Python {reference}")
    report = json.dumps(rows, separators=(",", ":")).encode("ascii")
    return dict(entries=len(rows), packs=sum(bool(row[5]) for row in rows), members=sum(row[5] for row in rows),
                streams=sum(row[6] for row in rows), decoded_bytes=sum(row[7] for row in rows),
                index_sha256=hashlib.sha256(report).hexdigest())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--home", type=Path, required=True)
    parser.add_argument("--cc", default=build_headless.find_cc())
    args = parser.parse_args()
    if not args.cc:
        parser.error("Select a C11 compiler with --cc.")
    selected = [args.home.resolve() / name for name in ("game", *PROGRAMS) if (args.home / name).is_dir()]
    if not selected:
        parser.error("Select the OpenEhrgeiz/us folder containing game, arcade-eg2 or arcade-eg3.")
    with tempfile.TemporaryDirectory(prefix="ehrgeiz-catalog-") as temp:
        binary = Path(temp) / ("catalog.exe" if os.name == "nt" else "catalog")
        subprocess.run([args.cc, "-std=c11", "-O2", "-I", ROOT / "src", ROOT / "src/engine/texture.c",
                        ROOT / "src/engine/catalog.c", ROOT / "tools/native_catalog.c", "-o", binary],
                       cwd=temp, check=True, timeout=90)
        data = {folder.name: compare(binary, folder) for folder in selected}
        print(json.dumps(data, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()
