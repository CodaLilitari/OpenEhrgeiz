#!/usr/bin/env python3
"""One-command clean-room Arcade enhancement asset builder for OpenEhrgeiz.

Runs all three local offline asset builders from the user's own read-only Ehrgeiz
Arcade ROM (`ehrgeiz.zip`, optional `ehrgeizua.zip`) and US PSX disc (`SLUS-00809`):

  1. `tools/build_arcade_texpack.py` -> `<out>/texpack/` and `<out>/detail/` (HD and fighter options)
  2. `tools/build_arcade_audio.py`   -> `<out>/audio-pack/`  (C352/Quattro BGM + SFX WAVs)
  3. `tools/build_arcade_allbin.py`  -> `<out>/allbin/`      (Restored stages + 2MB VRAM fighters)

Zero copyrighted bytes are ever stored in the repository; `--out` must reside outside
the OpenEhrgeiz git checkout.

Usage:
    python -B tools/setup_arcade.py \\
        --arcade-zip /path/to/ehrgeiz.zip \\
        --bin "/path/to/Ehrgeiz - God Bless the Ring.bin" \\
        --out ../psx-work/ehrgeiz/arcade
"""
from __future__ import annotations

import argparse
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def validate_external_out(out_dir: Path) -> Path:
    """Refuse writing copyrighted extracted/built game assets inside the git checkout."""
    resolved = out_dir.expanduser().resolve()
    repo_root = ROOT.resolve()
    try:
        resolved.relative_to(repo_root)
    except ValueError:
        return resolved
    raise SystemExit(
        f"Output directory ({resolved}) is inside the OpenEhrgeiz git checkout ({repo_root}). "
        "Choose an external directory so built game assets are never committed."
    )


def build_stage_commands(
    disc_bin: Path,
    out_dir: Path,
    arcade_zip: Path | None = None,
    clone_zip: Path | None = None,
    bgm_mode: str = "arcade-only",
    fighter_variant: str = "best",
    skip_texpack: bool = False,
    skip_audio: bool = False,
    skip_allbin: bool = False,
    no_sfx: bool = False,
    compiler: str | None = None,
) -> list[tuple[str, list[str], Path]]:
    """Construct the subprocess commands for each enabled Arcade asset pack."""
    if arcade_zip is None and not (skip_audio and skip_allbin):
        raise ValueError("--arcade-zip is required unless both --skip-audio and --skip-allbin are set")

    stages: list[tuple[str, list[str], Path]] = []

    if not skip_texpack:
        tex_out = out_dir / "texpack"
        cmd = [
            sys.executable, "-B", str(ROOT / "tools" / "build_arcade_texpack.py"),
            "--psx-disc", str(disc_bin),
            "--out", str(tex_out),
            "--fighter-detail-dir", str(out_dir / "detail"),
        ]
        if arcade_zip is not None:
            cmd += ["--arcade-zip", str(arcade_zip)]
        if clone_zip is not None:
            cmd += ["--clone-zip", str(clone_zip)]
        stages.append(("texpack", cmd, tex_out))

    if not skip_audio:
        assert arcade_zip is not None
        aud_out = out_dir / "audio-pack"
        cmd = [
            sys.executable, "-B", str(ROOT / "tools" / "build_arcade_audio.py"),
            "--arcade-zip", str(arcade_zip),
            "--psx-disc", str(disc_bin),
            "--out", str(aud_out),
            "--bgm-mode", bgm_mode,
        ]
        if clone_zip is not None:
            cmd += ["--clone-zip", str(clone_zip)]
        if no_sfx:
            cmd.append("--no-sfx")
        if compiler:
            cmd += ["--compiler", compiler]
        stages.append(("audio-pack", cmd, aud_out))

    if not skip_allbin:
        assert arcade_zip is not None
        allbin_out = out_dir / "allbin"
        cmd = [
            sys.executable, "-B", str(ROOT / "tools" / "build_arcade_allbin.py"),
            "--psx-disc", str(disc_bin),
            "--arcade-zip", str(arcade_zip),
            "--out-dir", str(allbin_out),
            "--fighter-variant", fighter_variant,
        ]
        if clone_zip is not None:
            cmd += ["--clone-zip", str(clone_zip)]
        stages.append(("allbin", cmd, allbin_out))

    return stages


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--arcade-zip", type=Path, default=None,
                        help="Path to MAME ehrgeiz.zip (EG2/VER.A, read-only)")
    parser.add_argument("--clone-zip", type=Path, default=None,
                        help="Optional path to MAME ehrgeizua.zip (EG3/VER.A, read-only)")
    parser.add_argument("--bin", "--disc", dest="disc_bin", type=Path, required=True,
                        help="Path to US SLUS-00809 .bin or .cue disc image (read-only)")
    parser.add_argument("--out", type=Path, required=True,
                        help="External output directory (creates texpack/, detail/, audio-pack/, allbin/)")
    parser.add_argument("--bgm-mode", choices=("all", "arcade-only", "none"), default="arcade-only",
                        help="Arcade BGM replacement mode for build_arcade_audio.py (default: arcade-only, retain PSX arrangements)")
    parser.add_argument("--no-sfx", action="store_true",
                        help="Skip C352 SPU VAG SFX/voice replacement WAVs")
    parser.add_argument("--fighter-variant", choices=("v1", "v2", "best"), default="best",
                        help="Arcade fighter mesh variant for build_arcade_allbin.py (default: best)")
    parser.add_argument("--compiler", default=None,
                        help="Optional C11 compiler override for c352_quattro.c")
    parser.add_argument("--skip-texpack", action="store_true", help="Skip HD texture pack build")
    parser.add_argument("--skip-audio", action="store_true", help="Skip C352 audio pack build")
    parser.add_argument("--skip-allbin", action="store_true", help="Skip Arcade ALLBIN patcher")
    args = parser.parse_args(argv)

    out_dir = validate_external_out(args.out)
    disc_bin = args.disc_bin.expanduser().resolve()
    arcade_zip = args.arcade_zip.expanduser().resolve() if args.arcade_zip else None
    clone_zip = args.clone_zip.expanduser().resolve() if args.clone_zip else None

    if not disc_bin.exists():
        raise SystemExit(f"PSX disc image not found: {disc_bin}")
    if arcade_zip is not None and not arcade_zip.exists():
        raise SystemExit(f"Arcade ROM zip not found: {arcade_zip}")
    if clone_zip is not None and not clone_zip.exists():
        raise SystemExit(f"Arcade clone ROM zip not found: {clone_zip}")

    try:
        stages = build_stage_commands(
            disc_bin=disc_bin,
            out_dir=out_dir,
            arcade_zip=arcade_zip,
            clone_zip=clone_zip,
            bgm_mode=args.bgm_mode,
            fighter_variant=args.fighter_variant,
            skip_texpack=args.skip_texpack,
            skip_audio=args.skip_audio,
            skip_allbin=args.skip_allbin,
            no_sfx=args.no_sfx,
            compiler=args.compiler,
        )
    except ValueError as exc:
        raise SystemExit(str(exc)) from exc

    if not stages:
        raise SystemExit("Nothing to build: all three packs were skipped")

    out_dir.mkdir(parents=True, exist_ok=True)
    completed: dict[str, str] = {}
    for idx, (name, cmd, dest) in enumerate(stages, start=1):
        print(f"[{idx}/{len(stages)}] Building {name} -> {dest}", flush=True)
        res = subprocess.run(cmd)
        if res.returncode != 0:
            return res.returncode
        completed[name] = str(dest)

    summary = {
        "schema": "openehrgeiz-arcade-setup-v1",
        "out_dir": str(out_dir),
        "arcade_zip": str(arcade_zip) if arcade_zip else None,
        "clone_zip": str(clone_zip) if clone_zip else None,
        "disc_bin": str(disc_bin),
        "packs": completed,
    }
    manifest_path = out_dir / "arcade-setup-manifest.json"
    manifest_path.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print(f"Arcade enhancement setup complete -> {manifest_path}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
