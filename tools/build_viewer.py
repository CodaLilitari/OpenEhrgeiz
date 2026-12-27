#!/usr/bin/env python3
"""Build native US Versus and the fighter viewer. Only a C11 compiler and optionally SDL3 are required."""
from __future__ import annotations

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
ENGINE = ("catalog", "texture", "fighter", "motion", "rig", "blend", "combat", "contact",
          "actions", "duel", "focus", "stage", "ring", "pose", "raster")
VERSUS = ("sheets", "picture", "software", "play", "hud", "agent", "main")
VIEWER = ("entry", "main", "disc", "player", "scene", "overlay")


def sources(window: bool) -> list[str]:
    """Sources relative to src. Keep this list independent of the translated player."""
    return [*(f"engine/{unit}.c" for unit in ENGINE), *(f"viewer/{unit}.c" for unit in VIEWER),
            *(f"versus/{unit}.c" for unit in VERSUS),
            *(["viewer/window.c", "versus/hd.c", "versus/profile.c",
                "versus/video.c", "versus/graphics.c", "versus/controls.c",
                "versus/sound.c", "versus/window.c"] if window else [])]


def compiler() -> str | None:
    if os.environ.get("CC"):
        return os.environ["CC"]
    cc = shutil.which("clang")
    if not cc and os.name == "nt":
        installed = Path(r"C:\Program Files\LLVM\bin\clang.exe")
        if installed.is_file():
            return str(installed)
    return cc or shutil.which("gcc") or shutil.which("cc")


def sdl_flags(path: Path | None) -> tuple[list[str], Path | None]:
    if not path:
        if os.name == "nt":
            raise ValueError("Pass --sdl with the extracted SDL3 VC development folder.")
        flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "sdl3"], text=True, timeout=20)
        return shlex.split(flags), None
    if not (path / "include/SDL3/SDL.h").is_file():
        raise ValueError(f"Missing SDL3 headers under {path / 'include'}")
    flags = ["-I", str(path / "include")]
    if os.name == "nt":
        win = path / "lib/x64"
        return [*flags, str(win / "SDL3.lib")], win / "SDL3.dll"
    return [*flags, "-L", str(path / "lib"), "-lSDL3"], None


def windows_console(cc: str) -> list[str]:
    if os.name != "nt":
        return []
    triple = subprocess.check_output([cc, "-dumpmachine"], text=True, timeout=15)
    return [] if "msvc" in triple else ["-municode"]


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--out", type=Path, required=True, help="Build directory, preferably outside the checkout")
    p.add_argument("--cc", default=compiler(), help="C11 compiler with clang or gcc command line")
    p.add_argument("--sdl", type=Path, default=os.environ.get("SDL3_DIR"), help="SDL3 installation or VC archive root")
    p.add_argument("--headless", action="store_true", help="Build just the CPU renderer, media check and frame export")
    p.add_argument("--test-controls", action="store_true", help="Build and run the SDL3 virtual input test instead")
    a = p.parse_args()
    if a.headless and a.test_controls:
        p.error("The controls test needs SDL3.")
    if not a.cc:
        p.error("Install clang or gcc, or select one with --cc.")
    folder = a.out.resolve()
    folder.mkdir(parents=True, exist_ok=True)
    app = folder / ("ehrgeiz-fighter" + ("-cli" if a.headless else "") + (".exe" if os.name == "nt" else ""))
    if a.test_controls:
        app = folder / ("test-controls.exe" if os.name == "nt" else "test-controls")
    flags = ["-std=c11", "-O2", "-Wall", "-Wextra", "-Werror", "-I", str(ROOT / "src")]
    if os.name == "nt":
        flags.append("-D_CRT_SECURE_NO_WARNINGS")
    libs, dll = [], None
    if a.headless:
        flags.extend(windows_console(a.cc))
    else:
        flags.append("-DEHR_WINDOW")
        libs, dll = sdl_flags(a.sdl.resolve() if a.sdl else None)
        if dll:
            triple = subprocess.check_output([a.cc, "-dumpmachine"], text=True, timeout=15)
            if not a.test_controls:
                flags.append("-Wl,/subsystem:windows" if "msvc" in triple else "-mwindows")
            target = folder / dll.name
            if target.exists() and target.read_bytes() != dll.read_bytes():
                p.error("Another SDL3.dll is already in --out. Choose a fresh build directory.")
    files = [ROOT / "src" / path for path in sources(not a.headless)]
    if a.test_controls:
        files.remove(ROOT / "src/viewer/entry.c")
        files.append(ROOT / "tests/native_controls.c")
    if os.name != "nt":
        libs.append("-lm")
    subprocess.run([a.cc, *flags, *files, *libs, "-o", app], cwd=folder, check=True, timeout=180)
    if dll and not (folder / dll.name).exists():
        shutil.copyfile(dll, folder / dll.name)
    print(app)
    if a.test_controls:
        return subprocess.run([app], cwd=folder, timeout=30,
                              env=dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")).returncode
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except subprocess.CalledProcessError as error:
        sys.exit(f"Viewer build failed with exit code {error.returncode}.")
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        sys.exit(f"Viewer build failed. {error}")
