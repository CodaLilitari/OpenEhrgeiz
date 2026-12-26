#!/usr/bin/env python3
"""Check every compatible Koji frame using the standalone renderer and a local US disc."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile

import build_viewer


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("disc", type=Path, help="SLUS-00809 BIN, single-track CUE or data ISO")
    p.add_argument("--cc", default=build_viewer.compiler(), help="C11 compiler with clang or gcc command line")
    a = p.parse_args()
    if not a.cc:
        p.error("Install clang or gcc, or select one with --cc.")
    image = a.disc.resolve(strict=True)
    root = build_viewer.ROOT
    files = [root / "src" / f for f in build_viewer.sources(False) if f != "viewer/main.c"]
    with tempfile.TemporaryDirectory(prefix="ehr-framing-") as temp:
        exe = Path(temp) / ("framing.exe" if os.name == "nt" else "framing")
        subprocess.run([a.cc, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                        "-D_CRT_SECURE_NO_WARNINGS", *build_viewer.windows_console(a.cc),
                        "-I", root / "src", *files, root / "probes/check_framing.c",
                        *([] if os.name == "nt" else ["-lm"]), "-o", exe],
                       cwd=temp, timeout=180, check=True)
        return subprocess.run([exe, image], cwd=temp, timeout=3600).returncode


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"Framing check failed. {error}")
