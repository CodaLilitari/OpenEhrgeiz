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

--installed runs the cases on the players that the launcher built on this computer instead, for trying a
release's package. It needs no other option, and leaves out the sound, which goes to a silent device. The
hand-over from the boot program is checked as the launcher does it (--smoke-test).

--update records the values just produced as the new references (after an intended behaviour
change; say why in the commit) only when every selected case completes. --case NAME runs one
case. Exit status 0 when every case run matches (or was recorded).
"""
from __future__ import annotations

import argparse
import json
import os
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


def installed_runs(cases: list[dict], disc: dict, title: Path) -> list[tuple[dict, list[str]]]:
    """The cases for the players in the launcher's `game` folder, which becomes the current folder."""
    sys.path.insert(0, str(ROOT / "launcher"))
    import setup_game
    game = setup_game.home() / "game"
    if not (game / "ready.json").is_file():
        raise SystemExit(f"no installed game in {game}: set it up with the launcher first")
    print(f"checking the players in {game}", flush=True)
    os.chdir(game)
    os.environ.update(SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    if any(case["target"] == "boot" for case in cases):         # its report does not name the next program
        setup_game.check_player(game, disc)
    if any(case["target"] in launch.NEEDS_TITLE for case in cases):
        setup_game.title_state(game, disc, title)
    runs = []
    for case in cases:
        if case["target"] == "boot":
            continue
        command = setup_game.player_command(game, disc, case["target"]) + ["--renderer", "cpu", "--unthrottled"]
        command += ["--input", str(ROOT / case["input"]) if case.get("input") else os.devnull]
        if case.get("input2"):
            command += ["--input2", str(ROOT / case["input2"])]
        if case["target"] in launch.NEEDS_TITLE:
            command += ["--vram-in", str(title)]
        expected = {key: value for key, value in case["expected"].items() if key != "sound_sha256"}
        runs.append((dict(case, sound=False, expected=expected), [str(part) for part in command]))
    return runs


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--exes", help="folder with the six extracted PS-X executables")
    parser.add_argument("--disc", help="your disc's .bin (raw 2352-byte sectors)")
    parser.add_argument("--installed", action="store_true", help="check the players that the launcher built instead")
    parser.add_argument("--work-dir", type=Path, help="external folder for headless generated/ and build/")
    parser.add_argument("--output", type=Path, help="report and capture directory, preferably outside a checkout")
    parser.add_argument("--case", help="run only this case")
    parser.add_argument("--disable-device", help="comma-separated device models to switch off (overrides manifest)")
    parser.add_argument("--update", action="store_true", help="record the produced values as the references")
    args = parser.parse_args(argv)
    if args.installed and (args.exes or args.disc or args.disable_device or args.update or args.work_dir):
        parser.error("--installed goes with --case and --output only")
    if not args.installed and not (args.exes and args.disc):
        parser.error("give --exes and --disc, or --installed")

    work = args.work_dir.resolve() if args.work_dir else ROOT
    output = args.output.resolve() if args.output else work / "build" / ("check-installed" if args.installed else "check-runs")
    manifest = json.loads(MANIFEST.read_text(encoding="utf-8"))
    cases = manifest["cases"]
    if args.case:
        cases = [c for c in cases if c["name"] == args.case]
        if not cases:
            print(f"no case named {args.case} in {MANIFEST}")
            return 2

    disc = json.loads((ROOT / "data" / "disc-us.json").read_text(encoding="utf-8"))
    if args.installed:
        with tempfile.TemporaryDirectory(prefix="ehrgeiz-title-") as tmp:
            runs = installed_runs(cases, disc, Path(tmp) / "title.bin")
            if not runs:                                            # only the boot program was asked for
                return 0
            return psxruns.check_cases(MANIFEST, manifest, runs, output, update=False)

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
                                "--target", target, "--exe", str(exe_path), "--disc", args.disc,
                                *(["--work-dir", str(work)] if args.work_dir else [])])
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
            binary = work / "build" / f"ehrgeiz-headless-{target}{suffix}"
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
        return psxruns.check_cases(MANIFEST, manifest, runs, output,
                                   update=args.update, exec_targets={"boot-exec": r"cdrom:\TOP00.EXE;1"})


if __name__ == "__main__":
    sys.exit(main())
