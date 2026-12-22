#!/usr/bin/env python3
"""Run the pinned scripted runs (data/runs-us.json) and compare them with the recorded references.

    python -B tools/check_runs.py --exes ../psx-work/ehrgeiz/extracted \\
        --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"

Builds every headless target needed by the selected cases (tools/build_headless.py, without --run),
then runs each case straight from the built binary into build/check-runs/<case>/. A case passes when
the frame (and sound, where the case asks for it) hashes and report counters all match
data/runs-us.json. The runs are deterministic across Linux and Windows; frames and sound stay under
build/, only their hashes are committed. The fighter's cases start from the settings TOP00.EXE writes,
as they do in the launchers (tools/launch.py).

--update records the values just produced as the new references (after an intended behaviour
change; say why in the commit) only when every selected case completes. --case NAME runs one
case. Exit status 0 when every case run matches (or was recorded).
"""
from __future__ import annotations

import argparse
import json
import platform
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = ROOT / "data" / "runs-us.json"
sys.path.insert(0, str(ROOT / "tools"))
import build_headless  # noqa: E402
import launch  # noqa: E402

psxruns = build_headless.runner_tools()
parse_report = psxruns.parse_report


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
        for target in (["top00"] if case["target"] in launch.NEEDS_TITLE else []) + [case["target"]]:
            if target not in needed_targets:
                needed_targets.append(target)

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
    disabled = args.disable_device if args.disable_device is not None else manifest.get("disable_devices")
    if isinstance(disabled, list):
        disabled = ",".join(disabled)
    with tempfile.TemporaryDirectory(prefix="ehrgeiz-title-") as tmp:
        title = None
        runs = []
        for case in cases:
            target = case["target"]
            exe_path = exes_dir / disc["executables"][target]["path"].lstrip("/")
            binary = ROOT / "build" / f"ehrgeiz-headless-{target}{suffix}"
            command = [str(binary), str(exe_path), "--stack", stack, "--disc", args.disc]
            for option in ("input", "input2"):
                if case.get(option):
                    command += ["--" + option, str(ROOT / case[option])]
            if disabled:
                command += ["--disable-device", disabled]
            if target in launch.NEEDS_TITLE:
                title = title or launch.title_state(binary.with_name(f"ehrgeiz-headless-top00{suffix}"), exes_dir,
                                                    args.disc, Path(tmp) / "title.bin", disabled)
                command += ["--vram-in", str(title)]
            runs.append((case, command))
        return psxruns.check_cases(MANIFEST, manifest, runs, ROOT / "build" / "check-runs",
                                   update=args.update, exec_targets={"boot-exec": r"cdrom:\TOP00.EXE;1"})


if __name__ == "__main__":
    sys.exit(main())
