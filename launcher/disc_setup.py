"""Offline staging for the US Ehrgeiz disc (SLUS-00809).

The single-track verification approach follows OpenMKSF's launcher/disc_setup.py
(Copyright 2026 Andrei Kiralv, Coda contribution, Apache-2.0 + attribution addendum).
The installer uses only Python's standard library, the toolkit's psxhost.py and data/disc-us.json.
"""
from __future__ import annotations

import hashlib
import re
import tempfile
from pathlib import Path, PureWindowsPath

from psxhost import existing

SECTOR = 2352
EXES = ("SLUS_008.09", "TOP00.EXE", "EZ00.EXE", "RPG00.EXE", "BATFLG00.EXE", "BATPNL00.EXE")


def _image(source: Path) -> Path:
    if source.suffix.lower() in (".bin", ".iso"):
        return source
    if source.suffix.lower() != ".cue":
        raise ValueError("Select the US Ehrgeiz raw BIN, raw ISO or single-track CUE.")
    with source.open("rb") as handle:
        data = handle.read(65537)
    if len(data) > 65536:
        raise ValueError("The CUE is too large. Select its original BIN directly.")
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError:
        text = data.decode("cp1252")
    lines = [line.strip() for line in text.splitlines() if line.strip() and
             not re.match(r"\s*(REM|CATALOG|TITLE|PERFORMER|SONGWRITER|FLAGS|ISRC)\b", line, re.I)]
    if len(lines) == 3:
        file = re.fullmatch(r'FILE\s+(?:"([^"]+)"|(\S+))\s+BINARY', lines[0], re.I)
        if (file and re.fullmatch(r"TRACK\s+0?1\s+MODE2/2352", lines[1], re.I)
                and re.fullmatch(r"INDEX\s+0?1\s+00:00:00", lines[2], re.I)):
            name = file[1] or file[2]
            relative = PureWindowsPath(name)
            if not relative.anchor and ".." not in relative.parts and ":" not in name and "\0" not in name:
                path = existing(source.parent.joinpath(*relative.parts)).resolve()
                if path.is_relative_to(source.parent) and path.suffix.lower() in (".bin", ".iso"):
                    return path
            raise ValueError("The CUE must refer to a relative image within its own folder.")
    raise ValueError("Select a single-track MODE2/2352 CUE starting at sector zero, or its raw BIN.")


def _copy_verified(image: Path, target: Path, expected: dict) -> None:
    remaining = expected["bytes"]
    if not image.is_file() or image.stat().st_size != remaining:
        raise ValueError(f"Expected the {remaining:,}-byte US Ehrgeiz image. "
                         "A cooked 2048-byte-sector ISO lacks the original XA sectors.")
    sha = hashlib.sha256()
    with image.open("rb") as src, target.open("xb") as dst:
        while remaining:
            data = src.read(min(1024 * 1024, remaining))
            if not data:
                raise ValueError("The Ehrgeiz image ended early.")
            sha.update(data)
            dst.write(data)
            remaining -= len(data)
        if src.read(1) or sha.hexdigest() != expected["sha256"]:
            raise ValueError("Disc SHA-256 mismatch. Select an unmodified US Ehrgeiz image (SLUS-00809).")


def _extract(image: Path, output: Path, entry: dict) -> None:
    # data/disc-files-us.tsv lists these as contiguous Mode 2 Form 1 files.
    # The full data track was verified before trusting the manifest's LBAs.
    remaining = entry["bytes"]
    sha = hashlib.sha256()
    with image.open("rb") as src, output.open("xb") as dst:
        src.seek(entry["lba"] * SECTOR)
        while remaining:
            sector = src.read(SECTOR)
            if len(sector) != SECTOR or sector[15] != 2 or sector[18] & 0x20:
                raise ValueError(f"Expected a Mode 2 Form 1 sector for {output.name}.")
            block = sector[24:24 + min(2048, remaining)]
            sha.update(block)
            dst.write(block)
            remaining -= len(block)
    if sha.hexdigest() != entry["sha256"]:
        raise ValueError(f"{output.name} SHA-256 mismatch. Check your disc image.")


def stage_disc(source: Path, dest: Path, manifest: dict, say=print) -> Path:
    """Verify and copy exactly one disc and its six executables into an empty staging folder."""
    try:
        dest = dest.resolve(strict=True)
        if not dest.is_dir() or any(dest.iterdir()):
            raise ValueError("The disc staging folder must be empty.")
        image = _image(source.resolve(strict=True))
        with tempfile.TemporaryDirectory(dir=dest) as scratch:
            root = Path(scratch)
            say("Checking and copying the US Ehrgeiz disc…")
            _copy_verified(image, root / "disc.bin", manifest["image"])
            entries = {entry["path"]: entry for entry in manifest["executables"].values()}
            for name in EXES:
                say(f"Verifying {name}…")
                _extract(root / "disc.bin", root / name, entries["/" + name])
            for name in (*EXES, "disc.bin"):
                (root / name).rename(dest / name)
        return dest / "disc.bin"
    except (OSError, RuntimeError) as error:
        raise ValueError(f"Cannot read the disc or write the staging folder. {error}") from error
