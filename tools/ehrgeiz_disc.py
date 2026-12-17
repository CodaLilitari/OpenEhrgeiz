#!/usr/bin/env python3
"""Check a disc image of Ehrgeiz: God Bless the Ring against the US disc this project is built for.

Read-only; standard library only; Python 3.10 or newer. Uses psyq-recomp's
psxdisc.py from the submodule (or from a psyq-recomp checkout beside this one).

    python -B tools/ehrgeiz_disc.py check "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.cue"

It hashes the data track and all six PS-X executables (SLUS_008.09, TOP00.EXE,
EZ00.EXE, RPG00.EXE, BATFLG00.EXE, BATPNL00.EXE) and compares them with
data/disc-us.json. Exit status 0 when everything matches.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
for candidate in (os.path.join(ROOT, "psyq-recomp", "tools"), os.path.join(ROOT, "..", "psyq-recomp", "tools")):
    if os.path.exists(os.path.join(candidate, "psxdisc.py")):
        sys.path.insert(0, candidate)
        break
try:
    import psxdisc  # noqa: E402
except ImportError:
    sys.exit("psyq-recomp not found: run `git submodule update --init` (or keep a psyq-recomp checkout beside this one)")


def load_reference() -> dict:
    with open(os.path.join(ROOT, "data", "disc-us.json"), encoding="utf-8") as handle:
        return json.load(handle)


def check(image: str) -> int:
    reference = load_reference()
    failures = 0

    def report(label: str, got: str, want: str) -> None:
        nonlocal failures
        ok = got == want
        failures += 0 if ok else 1
        print(f"{'ok  ' if ok else 'FAIL'} {label:<22} {got}" + ("" if ok else f"  (expected {want})"))

    with psxdisc.Disc(image) as disc:
        track = disc.track
        hashes = psxdisc.file_hashes(track.path, track.start * track.sector_size, track.sectors * track.sector_size)
        report("track mode", track.mode, reference["image"]["mode"])
        report("track sectors", str(track.sectors), str(reference["image"]["sectors"]))
        report("track SHA-256", hashes["sha256"], reference["image"]["sha256"])
        for tag, info in reference["executables"].items():
            blob = disc.read_file(disc.find(info["path"]))
            name = os.path.basename(info["path"])
            report(f"{name} SHA-256", hashlib.sha256(blob).hexdigest(), info["sha256"])
    print("matches the US disc" if not failures else f"{failures} difference(s): not the disc this project is built for")
    return 0 if not failures else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("check", help="compare an image with data/disc-us.json")
    p.add_argument("image", help="a .cue sheet, or a bare .bin")
    args = parser.parse_args(argv)
    try:
        return check(args.image)
    except (psxdisc.DiscError, OSError) as error:
        print(f"error: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
