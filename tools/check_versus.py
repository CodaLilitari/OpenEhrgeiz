#!/usr/bin/env python3
"""Replay the same buttons in native versus and the US reference.

Requires an external top00 and ez00 headless build and the US BIN. Data
and observations stay outside the checkout. See docs/native-versus.md.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
import subprocess
import tempfile

import check_fighter as trial

START = 1421
STATE = struct.Struct("<89i")
BUTTONS = dict(left=1, right=2, up=4, down=8, triangle=16, square=16, cross=32, r2=64, l2=128)
KICKS = "\n".join(f"{t} right 10\n{t+34} cross 6" for t in range(1500, 3286, 94))
FISTS = "\n".join(f"{t} right 9\n{t+27} triangle 6" for t in range(1610, 2350, 82))
BOTH = "1500 left 8"
BASE = "1500 right 10\n1560 triangle 6\n1650 right 10\n1690 cross 5"
CASES = {
    "knockout": (14, 4, 3286, KICKS, BOTH),
    "mirror-ko": (14, 14, 3286, KICKS, BOTH),
    "link": (14, 4, 2190, "1500 right 10\n1560 triangle 4\n1572 triangle 4\n1591 triangle 4\n"
             "1720 right 10\n1770 cross 4\n1788 cross 3\n1920 right 12\n1970 triangle 3\n1989 cross 3", BOTH),
    "counter": (14, 4, 1780, BASE.replace("triangle 6", "triangle 10"),
                BOTH + "\n1567 cross 10\n1694 triangle 8"),
    "reverse": (4, 14, 1780, BASE, BOTH + "\n1556 square 40"),
    "mirror": (14, 14, 1780, BASE, BOTH),
    "guard": (14, 4, 2360, "1500 right 10\n1560 triangle 6\n" + FISTS, BOTH),
    "run": (14, 4, 2300, "1500 up 75\n1630 down 99\n1780 left 124\n1950 right 143\n2160 down 88", ""),
}


def pads(text: str, last: int) -> list[int]:
    values = [0]*(last - START)
    for line in text.splitlines():
        frame, key, length = line.split()
        for n in range(int(frame), int(frame) + int(length)):
            if START <= n < last:
                values[n-START] |= BUTTONS[key]
    return values


def compare(name: str, folder: Path, last: int) -> None:
    actual = (folder / "native.bin").read_bytes()
    reference = (folder / "reference.bin").read_bytes()
    ticks = last - START
    if len(actual) != len(reference) or len(actual) != 2*ticks*STATE.size:
        raise SystemExit(f"{name} incomplete trace, {len(actual)} and {len(reference)} bytes")
    digest, ko = hashlib.sha256(), 0
    for n, (a, b) in enumerate(zip(STATE.iter_unpack(actual), STATE.iter_unpack(reference))):
        side, tick = n % 2, START + n//2 + 1
        if a != b:
            k = next(k for k, (x, y) in enumerate(zip(a, b)) if x != y)
            field = {86: "look_z", 87: "look_y", 88: "twist"}.get(k, str(k))
            raise SystemExit(f"{name} tick {tick} P{side+1} field {field} native {a[k]} reference {b[k]}")
        digest.update(STATE.pack(*a))
        if not a[13] and not ko:
            ko = tick
    if ko != (3247 if name in ("knockout", "mirror-ko") else 0):
        raise SystemExit(f"{name} unexpected knockout time {ko}")
    print(f"{name}  {ticks} matching ticks for both players  KO {ko or '-'}  "
          f"89 fields including head and torso  SHA-256 {digest.hexdigest()}", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--disc", type=Path, required=True)
    parser.add_argument("--exes", type=Path, required=True)
    parser.add_argument("--psx-work", type=Path, required=True)
    parser.add_argument("--cc", default=trial.base.find_cc())
    parser.add_argument("--case", choices=list(CASES), action="append", help="Repeat for a subset")
    args = parser.parse_args()
    if not args.cc:
        parser.error("A C11 compiler is required")
    build = trial.arcade_cache.external(args.psx_work)
    disc, exes = args.disc.resolve(), args.exes.resolve()
    manifest = json.loads((trial.ROOT / "data/disc-us.json").read_text(encoding="utf-8"))
    if trial.arcade_cache.digest(disc) != manifest["image"]["sha256"]:
        parser.error("Expected the US raw BIN for this reference check")
    for prog in ("top00", "ez00"):
        if trial.arcade_cache.digest(exes / f"{prog.upper()}.EXE") != manifest["executables"][prog]["sha256"]:
            parser.error(f"Expected the US executable for {prog}")
    config = json.loads((trial.ROOT / "data/runs-us.json").read_text(encoding="utf-8"))
    disabled = ",".join(config["disable_devices"])
    with tempfile.TemporaryDirectory(dir=build, prefix="versus-trial-") as temp:
        root = Path(temp)
        observe, native = trial.binaries(args.cc, build, root, versus=True)["versus"]
        title = trial.launch.title_state(build / "build" / ("ehrgeiz-headless-top00" + trial.SUFFIX),
                                         exes, str(disc), root / "title.bin", disabled)
        for name in dict.fromkeys(args.case or CASES):
            one, two, last, p1, p2 = CASES[name]
            folder = root / name
            folder.mkdir()
            with (folder / "buttons.bin").open("xb") as out:
                for x, y in zip(pads(p1, last), pads(p2, last)):
                    out.write(struct.pack("<HH", x, y))
            # Run the independent program first, before reference.bin even exists.
            run = [native, disc, str(120+one*6), str(120+two*6+3*(one == two))]
            subprocess.run(run, cwd=folder, check=True, timeout=60)
            select = []
            for j, who in enumerate((one, two)):
                costume = int(j == 1 and one == two)
                select += ["--poke", f"870:{0x800ea9c8+4*j:#x}={who}",
                           "--poke", f"870:{0x800f69fc+48*j:#x}={who+65536*costume}"]
            cmd = [observe, exes / "EZ00.EXE", "--stack", "0x801ffff0", "--disc", disc,
                   "--frames", str(last+2), "--disable-device", disabled, "--vram-in", title,
                   "--input", trial.inputs(folder, 1, p1), "--input2", trial.inputs(folder, 2, p2),
                   *select, "--report", "report.txt"]
            result = subprocess.run(cmd, cwd=folder, capture_output=True, timeout=240,
                                    env=dict(os.environ, EHR_TRIAL_LAST=str(last)))
            if result.returncode != trial.launch.PSX_STOP_BUDGET:
                raise SystemExit(f"{name} observer stopped {result.returncode}, {result.stderr[-300:]!r}")
            compare(name, folder, last)


if __name__ == "__main__":
    main()
