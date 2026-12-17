#!/usr/bin/env python3
"""Run the pinned scripted runs (data/runs-us.json) and compare them with the recorded references.

    python -B tools/check_runs.py --exes ../psx-work/ehrgeiz/extracted \\
        --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"

Builds every headless target needed by the selected cases (tools/build_headless.py, without --run),
then runs each case straight from the built binary into build/check-runs/<case>/. A case passes when
the frame (and sound, where the case asks for it) hashes and report counters all match
data/runs-us.json. The runs are deterministic across Linux and Windows; frames and sound stay under
build/, only their hashes are committed.

--update records the values just produced as the new references (after an intended behaviour
change; say why in the commit). --case NAME runs one case. Exit status 0 when every case run
matches (or was recorded).
"""
from __future__ import annotations

import argparse
import hashlib
import json
import platform
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = ROOT / "data" / "runs-us.json"
FIELDS = ["stop", "cycles", "sectors_read", "xa_played",
          "macroblocks", "samples_mixed", "voices_keyed"]


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def parse_report(text: str) -> dict:
    out: dict = {}
    m = re.search(r"^stop: (.*?) at [0-9a-f]+", text, re.M)
    out["stop"] = m.group(1) if m else "?"
    m = re.search(r"virtual time: (\d+) cycles, (\d+) frames", text)
    out["cycles"] = int(m.group(1)) if m else -1
    m = re.search(r"CD-ROM: (\d+) sectors read, (\d+) XA audio sectors played", text)
    out["sectors_read"] = int(m.group(1)) if m else -1
    out["xa_played"] = int(m.group(2)) if m else -1
    m = re.search(r"MDEC: (\d+) macroblocks decoded", text)
    out["macroblocks"] = int(m.group(1)) if m else -1
    m = re.search(r"SPU: (\d+) samples mixed, (\d+) voices keyed on", text)
    out["samples_mixed"] = int(m.group(1)) if m else -1
    out["voices_keyed"] = int(m.group(2)) if m else -1
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--exes", required=True, help="folder with the six extracted PS-X executables")
    parser.add_argument("--disc", required=True, help="your disc's .bin (raw 2352-byte sectors)")
    parser.add_argument("--case", help="run only this case")
    parser.add_argument("--disable-device", help="comma-separated device models to switch off (overrides manifest)")
    parser.add_argument("--update", action="store_true", help="record the produced values as the references")
    args = parser.parse_args(argv)

    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    cases = manifest["cases"]
    if args.case:
        cases = [c for c in cases if c["name"] == args.case]
        if not cases:
            print(f"no case named {args.case} in {MANIFEST}")
            return 2

    disc = json.loads((ROOT / "data" / "disc-us.json").read_text(encoding="utf-8"))
    exes_dir = Path(args.exes)
    suffix = ".exe" if platform.system() == "Windows" else ""

    needed_targets: list[str] = []
    for case in cases:
        if case["target"] not in needed_targets:
            needed_targets.append(case["target"])

    for target in needed_targets:
        exe_path = exes_dir / disc["executables"][target]["path"].lstrip("/")
        if not exe_path.exists():
            print(f"missing extracted executable for target {target}: {exe_path}")
            return 2
        build = subprocess.run([sys.executable, "-B", str(ROOT / "tools" / "build_headless.py"),
                                "--target", target, "--exe", str(exe_path), "--disc", args.disc])
        if build.returncode != 0:
            return build.returncode

    stack = "0x" + ((disc.get("system_cnf") or {}).get("STACK") or "801ffff0")
    failures = 0
    for case in cases:
        target = case["target"]
        exe_path = exes_dir / disc["executables"][target]["path"].lstrip("/")
        binary = ROOT / "build" / f"ehrgeiz-headless-{target}{suffix}"
        out = ROOT / "build" / "check-runs" / case["name"]
        out.mkdir(parents=True, exist_ok=True)
        command = [str(binary), str(exe_path), "--stack", stack, "--disc", args.disc,
                   "--frames", str(case["frames"]), "--frame", str(out / "frame.ppm"),
                   "--report", str(out / "report.txt")]
        if case.get("input"):
            command += ["--input", str(ROOT / case["input"])]
        if case.get("sound"):
            command += ["--sound", str(out / "sound.wav")]
        disabled = args.disable_device if args.disable_device is not None else manifest.get("disable_devices")
        if disabled:
            command += ["--disable-device", ",".join(disabled) if isinstance(disabled, list) else disabled]
        result = subprocess.run(command, capture_output=True, text=True)

        got = parse_report((out / "report.txt").read_text(encoding="utf-8", errors="replace"))
        got["frame_sha256"] = sha256(out / "frame.ppm") if (out / "frame.ppm").exists() else "missing"
        if case.get("sound"):
            got["sound_sha256"] = sha256(out / "sound.wav") if (out / "sound.wav").exists() else "missing"
        if result.returncode == 7:
            m = re.search(r"^exec:\s*(\S+)", result.stdout + "\n" + result.stderr, re.M)
            got["exec_target"] = m.group(1) if m else "?"
        elif result.returncode not in (1, 2, 5, 6):
            got["stop"] = f"exit {result.returncode}: {got['stop']}"

        if args.update:
            case["expected"] = got
            print(f"{case['name']}: recorded ({got['cycles']} cycles, frame {got['frame_sha256'][:12]}...)")
            continue
        expected = case.get("expected")
        if not expected:
            print(f"{case['name']}: FAIL (no references recorded; run with --update once)")
            failures += 1
            continue
        check_fields = FIELDS + ["frame_sha256"]
        if case.get("sound"):
            check_fields.append("sound_sha256")
        if "exec_target" in expected or "exec_target" in got:
            check_fields.append("exec_target")
        diffs = [f"{f}: expected {expected.get(f)!r}, got {got.get(f)!r}"
                 for f in check_fields if expected.get(f) != got.get(f)]
        if diffs:
            failures += 1
            print(f"{case['name']}: FAIL")
            for d in diffs:
                print(f"  {d}")
        else:
            print(f"{case['name']}: ok ({got['cycles']} cycles, {case['frames']} frames)")

    if args.update:
        MANIFEST.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
        print(f"wrote {MANIFEST.relative_to(ROOT)}")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
