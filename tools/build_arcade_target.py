#!/usr/bin/env python3
"""Clean-room builder for the native Namco System 12 Ehrgeiz arcade target (512x480i + live C352 audio).

    python3 -B tools/build_arcade_target.py \
        --arcade-zip /path/to/ehrgeiz.zip \
        [--clone-zip /path/to/ehrgeizua.zip] \
        --work-dir /path/to/external/work-dir \
        [--target headless|play|both]

Unpacks and verifies the user-supplied System 12 ROM archive(s) read-only into <work-dir>/roms/,
wraps the MIPS R3000A program region (mainrom 0x028000..0x16D000 -> RAM 0x80010000) in a standard
2,048-byte PS-X EXE header at <work-dir>/arcade_main.exe, recompiles with psyq-recomp +
config/arcade.json into <work-dir>/gen/, and compiles/links:
  - <work-dir>/build/ehrgeiz-arcade-headless
  - <work-dir>/build/ehrgeiz-arcade-play  (SDL3 + gpu_hw.c)

Standard library only (Python 3.10+); zero retail bytes are written inside the repository.
"""
from __future__ import annotations

import argparse
import concurrent.futures
import os
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import arcade_rom  # noqa: E402

# Main MIPS executable layout inside Ehrgeiz System 12 mainrom (EG2/VER.A and EG3/VER.A):
#   ROM 0x028000 .. 0x16CDD8 loads to RAM 0x80010000 .. 0x80154DD8 (0x144DD8 bytes, rounded to 0x145000).
#   _start (0x8001C1C8) zeroes .bss (0x80154DD8..0x803F0120), sets gp=0x80153B34, sp=0x80400000,
#   calls InitHeap, and jumps to main() (0x80015468).
ARCADE_ROM_CODE_OFF = 0x028000
ARCADE_TEXT_ADDR    = 0x80010000
ARCADE_TEXT_SIZE    = 0x145000
ARCADE_ENTRY_PC     = 0x8001C1C8
ARCADE_INIT_GP      = 0x80153B34
ARCADE_INIT_SP      = 0x803FFF00

HEADLESS_RUNTIME_SOURCES = [
    "cpu.c", "memory.c", "bios.c", "gte.c", "time.c", "irq.c", "timers.c", "gpu.c", "dma.c",
    "cdrom.c", "spu.c", "audio_pack.c", "sio0.c", "mdec.c", "fiber.c", "card.c", "libapi.c", "libetc.c",
    "libcd_direct.c", "libgpu_direct.c", "libpad.c", "libmcrd.c", "libpress.c", "libspu.c",
    "net.c", "headless.c",
]

PLAY_RUNTIME_SOURCES = [
    name if name != "headless.c" else "play.c" for name in HEADLESS_RUNTIME_SOURCES
] + ["gpu_hw.c", "png_io.c"]

ARCADE_SOURCES = [
    ROOT / "src" / "engine" / "archive.c",
    ROOT / "src" / "engine" / "texture.c",
    ROOT / "src" / "archive_bridge.c",
    ROOT / "src" / "arcade" / "s12_glue.c",
    ROOT / "src" / "arcade" / "c352_quattro.c",
]


def find_toolkit() -> Path:
    for candidate in (ROOT / "psyq-recomp", ROOT.parent / "psyq-recomp"):
        if (candidate / "recomp" / "psxrecomp.py").is_file():
            return candidate
    raise SystemExit("psyq-recomp not found: run `git submodule update --init`")


def find_cc() -> str:
    if os.environ.get("CC"):
        return os.environ["CC"]
    candidates = [shutil.which("gcc"), shutil.which("clang")]
    if platform.system() == "Windows":
        candidates.append(r"C:\Program Files\LLVM\bin\clang.exe")
    with tempfile.TemporaryDirectory() as tmp:
        probe = Path(tmp) / "probe.c"
        probe.write_text("#include <stdint.h>\nint main(void) { return 0; }\n", encoding="utf-8")
        for cc in candidates:
            if cc and Path(cc).exists():
                res = subprocess.run([cc, "-std=c11", "-c", str(probe), "-o", str(Path(tmp) / "probe.o")],
                                     capture_output=True)
                if res.returncode == 0:
                    return cc
    raise SystemExit("no C11 compiler found: install gcc or clang, or pass --cc")


def find_sdl(given: str | None, cc: str) -> tuple[list[str], list[str], Path | None]:
    if given:
        sdl = Path(given)
        cflags = ["-I", str(sdl / "include")]
        if platform.system() == "Windows":
            libdir = sdl / "lib" / "x64"
            dll = libdir / "SDL3.dll"
            if "gcc" in Path(cc).name:
                return cflags, ["-L", str(libdir), "-l:SDL3.dll"], dll
            return cflags, [str(libdir / "SDL3.lib")], dll
        return cflags, ["-L", str(sdl / "lib"), "-lSDL3"], None
    pkg = shutil.which("pkg-config")
    if pkg:
        out = subprocess.run([pkg, "--cflags", "--libs", "sdl3"], capture_output=True, text=True)
        if out.returncode == 0:
            flags = out.stdout.split()
            return [f for f in flags if f.startswith("-I")], [f for f in flags if not f.startswith("-I")], None
    raise SystemExit("SDL3 not found: pass --sdl <dir> or install SDL3 dev package (pkg-config sdl3)")


def write_if_changed(path: Path, data: bytes) -> None:
    if path.is_file() and path.stat().st_size == len(data) and path.read_bytes() == data:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def wrap_psx_exe(mainrom: bytes) -> bytes:
    code = mainrom[ARCADE_ROM_CODE_OFF : ARCADE_ROM_CODE_OFF + ARCADE_TEXT_SIZE]
    if len(code) != ARCADE_TEXT_SIZE:
        raise SystemExit(f"mainrom too short ({len(mainrom):#x}) for executable slice")
    hdr = bytearray(0x800)
    hdr[0:8] = b"PS-X EXE"
    struct.pack_into(
        "<10I", hdr, 0x10,
        ARCADE_ENTRY_PC, ARCADE_INIT_GP,
        ARCADE_TEXT_ADDR, ARCADE_TEXT_SIZE,
        0, 0, 0, 0,
        ARCADE_INIT_SP, 0,
    )
    return bytes(hdr) + code


def compile_one(cc: str, flags: list[str], source: Path, obj: Path, newest_header: float) -> str | None:
    if obj.is_file() and obj.stat().st_mtime >= max(source.stat().st_mtime, newest_header):
        return None
    res = subprocess.run([cc, *flags, "-c", str(source), "-o", str(obj)], capture_output=True, text=True)
    if res.returncode != 0:
        return f"error: {source.name}:\n{res.stderr}"
    if res.stderr.strip() and "-w" not in flags:
        return f"warning: {source.name}:\n{res.stderr}"
    return None


def build_variant(
    kind: str,
    kit: Path,
    gen_dir: Path,
    build_dir: Path,
    cc: str,
    opt: str,
    jobs_n: int,
    sdl_dir: str | None,
) -> Path:
    is_play = (kind == "play")
    obj_dir = build_dir / f"obj-arcade-{kind}"
    obj_dir.mkdir(parents=True, exist_ok=True)

    sdl_cflags: list[str] = []
    sdl_libs: list[str] = []
    sdl_dll: Path | None = None
    if is_play:
        sdl_cflags, sdl_libs, sdl_dll = find_sdl(sdl_dir or os.environ.get("SDL3_DIR"), cc)

    base_flags = [
        "-std=c11", "-fwrapv", "-fno-strict-aliasing", "-g",
        "-I", str(kit / "runtime"),
        "-I", str(gen_dir),
        "-I", str(ROOT / "src" / "arcade"),
        *sdl_cflags,
    ]
    if platform.system() == "Windows":
        base_flags.append("-D_CRT_SECURE_NO_WARNINGS")

    rt_sources = PLAY_RUNTIME_SOURCES if is_play else HEADLESS_RUNTIME_SOURCES
    compile_jobs: list[tuple[Path, Path, list[str]]] = []
    for src in sorted(gen_dir.glob("recomp_*.c")):
        compile_jobs.append((src, obj_dir / f"gen_{src.stem}.o", base_flags + [opt, "-w"]))
    for name in rt_sources:
        src = kit / "runtime" / name
        compile_jobs.append((src, obj_dir / f"rt_{src.stem}.o", base_flags + ["-O2", "-Wall"]))
    for src in ARCADE_SOURCES:
        wflags = ["-O2", "-Wall", "-Wextra", "-Wpedantic"] if src.name == "c352_quattro.c" else ["-O2", "-Wall", "-Wextra"]
        compile_jobs.append((src, obj_dir / f"s12_{src.stem}.o", base_flags + wflags))

    headers = [
        *(kit / "runtime").glob("*.h"),
        *gen_dir.glob("*.h"),
        *(ROOT / "src" / "arcade").glob("*.h"),
        *(ROOT / "src" / "engine").glob("*.h"),
    ]
    newest_header = max(h.stat().st_mtime for h in headers)

    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs_n) as pool:
        msgs = [m for m in pool.map(lambda j: compile_one(cc, j[2], j[0], j[1], newest_header), compile_jobs) if m]
    if msgs:
        print("\n".join(msgs), file=sys.stderr, flush=True)
    if any(m.startswith("error:") for m in msgs):
        raise SystemExit(1)

    ext = ".exe" if platform.system() == "Windows" else ""
    binary = build_dir / f"ehrgeiz-arcade-{kind}{ext}"
    link = [cc, *[str(obj) for _, obj, _ in compile_jobs], *sdl_libs, "-o", str(binary)]
    if platform.system() == "Linux":
        link += ["-rdynamic", "-lm"]
        if is_play:
            link.append("-pthread")
    elif platform.system() == "Darwin":
        link.append("-lm")
        if is_play:
            link.append("-pthread")
    elif platform.system() == "Windows":
        link.append("-lws2_32")

    subprocess.run(link, check=True)
    if sdl_dll and sdl_dll.is_file():
        shutil.copy2(sdl_dll, binary.parent / sdl_dll.name)
    print(f"built {binary} from {len(compile_jobs)} sources with {cc}", flush=True)
    return binary


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--arcade-zip", required=True, help="path to parent MAME archive (ehrgeiz.zip, EG2/VER.A)")
    parser.add_argument("--clone-zip", help="optional path to US clone MAME archive (ehrgeizua.zip, EG3/VER.A)")
    parser.add_argument("--work-dir", default=str(ROOT.parent / "ehrgeiz-arcade-work"),
                        help="external output directory for unpacked ROMs, generated C, and binaries")
    parser.add_argument("--target", choices=("headless", "play", "both"), default="both",
                        help="which binary target(s) to build (default: both)")
    parser.add_argument("--sdl", help="SDL3 prefix directory (default: $SDL3_DIR, else pkg-config)")
    parser.add_argument("--cc", help="C11 compiler (default: $CC, else gcc or clang)")
    parser.add_argument("--opt", default="-O1", help="optimization level for generated C (default: -O1)")
    parser.add_argument("--jobs", type=int, default=min(os.cpu_count() or 2, 6), help="parallel compile jobs")
    parser.add_argument("--no-verify", action="store_true", help="skip ROM CRC32/SHA-1 verification")
    args = parser.parse_args(argv)

    work_dir = Path(args.work_dir).resolve()
    try:
        work_dir.relative_to(ROOT)
        raise SystemExit(f"refusing to write retail/build outputs inside git repo: {work_dir}")
    except ValueError:
        pass

    import arcade_cache as cache
    if any(p and Path(p).resolve().is_relative_to(work_dir) for p in [args.arcade_zip, args.clone_zip]):
        raise SystemExit("Use a work folder separate from the input archives.")
    roms = arcade_rom.load_arcade_roms(args.arcade_zip, clone_zip=args.clone_zip, verify=not args.no_verify)
    with cache.staged(work_dir) as staging:
        cache.save_roms(staging, roms, wrap_psx_exe)
        build_programs(staging, args)
        cache.seal(staging, roms.variant if not args.no_verify else "unverified", "source-1")
    print(f"Installed {roms.variant} in {work_dir}", flush=True)
    return 0


def build_programs(work_dir, args):
    gen_dir = work_dir / "gen"
    build_dir = work_dir / "build"
    exe_path = work_dir / "arcade_main.exe"
    config_path = ROOT / "config" / "arcade.json"
    kit = find_toolkit()
    gen_dir.mkdir(parents=True, exist_ok=True)
    subprocess.run(
        [
            sys.executable, "-B", str(kit / "recomp" / "psxrecomp.py"),
            str(exe_path), "--out", str(gen_dir), "--config", str(config_path),
        ],
        check=True,
    )

    cc = args.cc or find_cc()
    targets = ("headless", "play") if args.target == "both" else (args.target,)
    for kind in targets:
        build_variant(kind, kit, gen_dir, build_dir, cc, args.opt, args.jobs, args.sdl)
    return 0


if __name__ == "__main__":
    sys.exit(main())
