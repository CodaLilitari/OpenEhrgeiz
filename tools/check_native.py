#!/usr/bin/env python3
"""Compare each ported decoder in a real run, then repeat the run using only native decoders.

Give --arcade-work for each verified build_arcade_target.py headless build.
For PlayStation use --psx-work, --exes and --disc after check_runs.py --work-dir.
No game data goes in the JSON output. See docs/native-port.md.
"""
from __future__ import annotations

import argparse
from collections import Counter
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

import arcade_cache
import launch

ROOT = Path(__file__).resolve().parents[1]
SUFFIX = ".exe" if os.name == "nt" else ""
CASES = {"ez00-fight-1600", "rpg00-dungeon-2500", "batflg00-beach-1100", "batpnl00-panel-1100"}
CALL = re.compile(r"^\[(texture|archive)\] (match|native) (\d+) bytes=(\d+)(?: mode=(\d+))?", re.M)


def capture(directory: Path, args: list, frames: int, variant: str, work: Path) -> tuple[dict, list]:
    """Keep captures local to a private temporary directory. A guest crash is never a comparison."""
    files = {flag: work / f"{variant}.{suffix}" for flag, suffix in
             [("ram", "bin"), ("vram-out", "vram"), ("sound", "wav"), ("frame", "ppm")]}
    report = work / (variant + ".txt")
    cmd = [*args, "--option", f"archive={variant}", "--frames", str(frames), "--report", report]
    for flag, path in files.items():
        cmd += ["--" + flag, path]
    env = os.environ.copy()
    env.pop("OPENEHRGEIZ_ARCADE_ROMS", None)
    p = subprocess.run(cmd, cwd=directory, capture_output=True, timeout=300, env=env)
    logs = p.stderr.decode(errors="replace")
    text = report.read_text(encoding="utf-8", errors="replace") if report.exists() else ""
    clock = re.search(r"virtual time: (\d+) cycles, (\d+) frames", text)
    if (p.returncode != launch.PSX_STOP_BUDGET or not text.startswith("stop: budget used up")
            or not clock or int(clock[2]) != frames):
        raise RuntimeError(f"{variant} stopped early ({p.returncode})\n{text[:320]}\n{logs[-500:]}")
    calls = CALL.findall(logs)
    label = {"compare": "match", "trace": "native"}.get(variant)
    if any(record[1] != label for record in calls):
        raise RuntimeError(f"{variant} unexpectedly entered another mode")
    result = {"cycles": int(clock[1]), "frames": frames}
    for key, path in files.items():
        if not path.is_file() or path.stat().st_size <= 44:
            raise RuntimeError(f"{variant} did not write {key}")
        result[key + "_sha256"] = arcade_cache.digest(path)
    return result, [(kind, int(i), int(size), mode) for kind, _, i, size, mode in calls]


def compare(name: str, directory: Path, args: list, frames: int, work: Path, arcade=False) -> dict:
    work = work / name
    work.mkdir()
    reference, _ = capture(directory, args, frames, "reference", work)
    checked, calls = capture(directory, args, frames, "compare", work)
    native, replay = capture(directory, args, frames, "trace", work)
    if not calls or calls != replay:
        raise RuntimeError(f"{name}: native call sequence missing or different")
    counts, totals = Counter(), Counter()
    for kind, number, size, _ in calls:
        counts[kind] += 1
        totals[kind] += size
        if number != counts[kind]:
            raise RuntimeError(f"{name}: incomplete {kind} coverage")
    if not totals["texture"] or (arcade and not totals["archive"]):
        raise RuntimeError(f"{name}: run did not exercise the expected decoders")
    for key, expected in reference.items():
        if expected != checked[key] or expected != native[key]:
            raise RuntimeError(f"{name}: {key} differs between reference, compare and native runs")
    return dict(reference, calls=dict(counts), decoded_bytes=dict(totals))


def psx_checks(args, work: Path) -> dict:
    exes, disc = args.exes.resolve(), args.disc.resolve()
    builds = args.psx_work.resolve() / "build"
    manifest = json.loads((ROOT / "data/runs-us.json").read_text(encoding="utf-8"))
    info = json.loads((ROOT / "data/disc-us.json").read_text(encoding="utf-8"))
    disabled = ",".join(manifest["disable_devices"])
    title = launch.title_state(builds / ("ehrgeiz-headless-top00" + SUFFIX), exes, str(disc),
                               work / "title.bin", disabled)
    results = {}
    for case in manifest["cases"]:
        if case["name"] not in CASES:
            continue
        target = case["target"]
        meta = info["executables"][target]
        exe = exes / meta["path"].lstrip("/")
        if arcade_cache.digest(exe) != meta["sha256"]:
            raise RuntimeError(f"Wrong executable for {target}")
        cmd = [builds / f"ehrgeiz-headless-{target}{SUFFIX}", exe, "--stack", "0x801ffff0", "--disc", disc,
               "--disable-device", disabled, "--input", ROOT / case["input"]]
        if target in launch.NEEDS_TITLE:
            cmd += ["--vram-in", title]
        result = compare(case["name"], work, cmd, case["frames"], work)
        for key in ("cycles", "frame_sha256", "sound_sha256"):
            if key in case["expected"] and result[key] != case["expected"][key]:
                raise RuntimeError(f"{case['name']}: {key} differs from the pinned PlayStation run")
        results[case["name"]] = result
    if results.keys() != CASES:
        raise RuntimeError("Missing a pinned PlayStation case")
    return results


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--psx-work", type=Path)
    parser.add_argument("--exes", type=Path)
    parser.add_argument("--disc", type=Path)
    parser.add_argument("--arcade-work", action="append", type=Path, default=[])
    args = parser.parse_args(argv)
    if any((args.psx_work, args.disc, args.exes)) and not all((args.psx_work, args.disc, args.exes)):
        parser.error("PlayStation needs --psx-work, --exes and --disc together")
    if not args.psx_work and not args.arcade_work:
        parser.error("Give at least one build to check.")
    results = {}
    with tempfile.TemporaryDirectory(prefix="ehrgeiz-native-") as tmp:
        work = Path(tmp)
        if args.psx_work:
            results.update(psx_checks(args, work))
        for path in args.arcade_work:
            path = path.resolve()
            binary = path / "build" / ("ehrgeiz-arcade-headless" + SUFFIX)
            name = next((kind for kind in ("EG2", "EG3") if
                         arcade_cache.source_ready(path, binary, kind == "EG3")), None)
            if not name or name in results:
                parser.error("Use separate, verified EG2 and/or EG3 headless builds.")
            cmd = [binary, "arcade_main.exe", "--ram-4mb", "--vram-2mb",
                   "--input", ROOT / "runs/arcade-fight-1p.txt"]
            results[name] = compare(name, path, cmd, 2580, work, arcade=True)
    print(json.dumps(results, sort_keys=True, indent=2))


if __name__ == "__main__":
    main()
