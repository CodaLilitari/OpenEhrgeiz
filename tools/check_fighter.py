#!/usr/bin/env python3
"""Compare the disc-only solver with a separate instrumented US headless build.

Build top00 and ez00 first with tools/build_headless.py in an external work
directory. Only the observer links the existing translated objects. No local
data files or outputs from this check belong in the repository.
"""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess
import tempfile

import arcade_cache
import build_headless as base
import launch

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT / "tools"
SUFFIX = ".exe" if os.name == "nt" else ""
EXPECTED = ("bc6f4f860855f37f52f2069b3219d57e489bdb135c4cd4c2492f24072fb0f924",
            "344f93d3bc0f56fe449176b5cc8af64dfeaa348b763936779e8e6950844a41fe")


def binaries(cc: str, build: Path, folder: Path) -> tuple[Path, Path]:
    objects = build / "build/obj-ez00"
    generated = build / "generated/ez00"
    source = ROOT / "src"
    observe, compare = (folder / (name + SUFFIX) for name in ("observe", "compare"))
    if not objects.is_dir() or not generated.is_dir():
        raise SystemExit("Build ez00 in --psx-work first.")
    flags = [cc, "-std=c11", "-O2", "-D_CRT_SECURE_NO_WARNINGS", "-I", source]

    def compile_with(*args):
        subprocess.run([*flags, *args], cwd=folder, check=True, timeout=120)

    # Wrap just the game's initialiser. Leave the existing objects and players untouched.
    reference = ["-fwrapv", "-fno-strict-aliasing", "-I", base.toolkit() / "runtime", "-I", generated]
    compile_with(*reference, "-Dpsx_game_init=original_init", "-c", source / "ehrgeiz_game.c", "-o", "init.o")
    files = [objects / ("gen_" + p.stem + ".o") for p in
             sorted([*generated.glob("recomp_*.c"), *generated.glob("ovl_*.c")])]
    files += [objects / ("rt_" + Path(name).stem + ".o") for name in base.RUNTIME_SOURCES]
    files += [objects / f"src_{p.parent.name}_{p.stem}.o" for p in base.target_sources("ez00")
              if p.name != "ehrgeiz_game.c"]
    compile_with(*reference, TOOLS / "observe_fighter.c", "init.o", *files,
                 "-lws2_32" if os.name == "nt" else "-rdynamic", "-o", observe)

    units = ("catalog", "motion", "fighter", "rig", "blend", "texture", "combat")
    compile_with("-Wall", "-Wextra", "-Werror", TOOLS / "compare_fighter.c", source / "viewer/disc.c",
                 *(source / "engine" / f"{unit}.c" for unit in units),
                 *([] if os.name == "nt" else ["-lm"]), "-o", compare)
    return observe, compare


def inputs(folder: Path, player: int, actions: str) -> Path:
    script = (ROOT / f"runs/online-p{player}.txt").read_text(encoding="utf-8").splitlines()
    intro = [s for s in script if s and s[0].isdigit() and int(s.split()[0]) < 1280]
    path = folder / f"p{player}.txt"
    path.write_text("\n".join([*intro, actions, ""]), encoding="ascii")
    return path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--psx-work", type=Path, required=True)
    parser.add_argument("--disc", type=Path, required=True, help="US raw BIN")
    parser.add_argument("--exes", type=Path, required=True, help="folder containing TOP00.EXE and EZ00.EXE")
    parser.add_argument("--cc", default=base.find_cc())
    args = parser.parse_args()
    if not args.cc:
        parser.error("A C11 compiler is required.")
    build = arcade_cache.external(args.psx_work)
    exes, disc = args.exes.resolve(), args.disc.resolve()
    manifest = json.loads((ROOT / "data/disc-us.json").read_text(encoding="utf-8"))
    for name in ("top00", "ez00"):
        if arcade_cache.digest(exes / (name.upper() + ".EXE")) != manifest["executables"][name]["sha256"]:
            parser.error(f"Unexpected US executable for {name}")
    disabled = ",".join(json.loads((ROOT / "data/runs-us.json").read_text(encoding="utf-8"))["disable_devices"])
    with tempfile.TemporaryDirectory(dir=build, prefix="fighter-trial-") as temp:
        folder = Path(temp)
        observe, compare = binaries(args.cc, build, folder)
        title = launch.title_state(build / "build" / ("ehrgeiz-headless-top00" + SUFFIX),
                                   exes, str(disc), folder / "title.bin", disabled)
        p1 = inputs(folder, 1, "1500 right 10\n1560 triangle 15\n1600 cross 12")
        p2 = inputs(folder, 2, "1500 left 8\n1640 left 10")
        for outfit, digest in enumerate(EXPECTED, 1):
            run = folder / f"outfit-{outfit}"
            run.mkdir()
            command = [observe, exes / "EZ00.EXE", "--stack", "0x801ffff0", "--disc", disc,
                       "--frames", "1651", "--disable-device", disabled, "--vram-in", title,
                       "--input", p1, "--input2", p2, "--poke", "870:0x800ea9c8=14",
                       "--poke", f"870:0x800f69fc={14 + (outfit - 1)*65536}", "--report", run / "report.txt"]
            result = subprocess.run(command, cwd=run, capture_output=True, timeout=180)
            if result.returncode != launch.PSX_STOP_BUDGET:
                raise SystemExit(f"Observer stopped with {result.returncode}: {result.stderr[-300:]!r}")
            subprocess.run([compare, disc, str(outfit)], cwd=run, check=True, timeout=60)
            matched = run / "matched.bin"
            actual = arcade_cache.digest(matched)
            if matched.stat().st_size != 91*347*12 or actual != digest:
                raise SystemExit(f"Unexpected outfit {outfit} coordinate digest {actual}")
            print(f"Costume {outfit}  91 frames  31,577 vertices matched  SHA-256 {actual}", flush=True)


if __name__ == "__main__":
    main()
