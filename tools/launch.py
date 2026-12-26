#!/usr/bin/env python3
"""Multi-EXE launcher for OpenEhrgeiz: chains SLUS_008.09 -> TOP00.EXE -> mode EXEs over BIOS A(51h).

Ehrgeiz splits its title/menu and each game mode into separate PS-X executables on the disc and
switches between them with BIOS A(51h) LoadAndExecute("cdrom:\\<NAME>.EXE;1", stack, 0), passing
shared option/menu state across executables in off-screen VRAM at (x=960, y=448, w=64, h=64).

This launcher runs a built headless or windowed (`--play`) target, saves VRAM on PSX_STOP_EXEC
(exit code 7), maps the requested disc path to the matching recompiled binary, and hands the
1 MB VRAM snapshot straight to the next executable.

The fighter only reads that state. With none it plays 20-second single sets, and Arcade mode never gets past
its first opponent. So `--start ez00` runs the title program's first frames, unseen, to get the defaults.

Example (windowed SDL3 play from cold boot):
    python -B tools/launch.py --play --exes ../psx-work/ehrgeiz/extracted \\
        --disc "../psx-work/ehrgeiz/Ehrgeiz - God Bless the Ring/Ehrgeiz - God Bless the Ring.bin"
"""
from __future__ import annotations

import argparse
import functools
import json
import operator
import os
import platform
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PSX_STOP_EXEC = 7
PSX_STOP_BUDGET = 6
VRAM_BYTES = 1024 * 512 * 2
# TOP00.EXE writes the shared state's defaults when it starts and finds none (docs/disc-notes.md). The quest
# and the minigames do the same for themselves; EZ00.EXE does not.
NEEDS_TITLE = ("ez00",)
TITLE_FRAMES = 5
CARD_BYTES = 128 * 1024
UNFINISHED_SAVE = b"BASLUS-00809_TMPFILE"

# Map normalised CD-ROM executable basename -> OpenEhrgeiz target name.
EXEC_MAP = {
    "SLUS_008.09": "boot",
    "TOP00.EXE": "top00",
    "EZ00.EXE": "ez00",
    "RPG00.EXE": "rpg00",
    "BATFLG00.EXE": "batflg00",
    "BATPNL00.EXE": "batpnl00",
}

EXEC_RE = re.compile(r"^exec:[ \t]*(\S+)(?:[ \t]+\(stack ([\da-fA-F]{8})\+([\da-fA-F]{1,8})\))?", re.MULTILINE)


def parse_exec_target(text: str) -> str | None:
    """Extract the OpenEhrgeiz target name from a runner's `exec: cdrom:\\NAME.EXE;1` output."""
    return _parse_exec_request(text)[0]


def _parse_exec_request(text: str) -> tuple[str | None, str | None]:
    """Read the target and optional hexadecimal stack base + offset printed by the runner."""
    m = EXEC_RE.search(text)
    if not m:
        return None, None
    raw = m.group(1)
    # Strip cdrom:, leading slashes/backslashes, and ISO ';1' version suffix.
    if ":" in raw:
        raw = raw.split(":", 1)[1]
    raw = raw.replace("\\", "/").lstrip("/")
    if ";" in raw:
        raw = raw.split(";", 1)[0]
    stack = None
    if m.group(2):
        base, offset = int(m.group(2), 16), int(m.group(3), 16)
        stack = f"{(base + offset) & 0xffffffff:08x}" if base else "00000000"
    return EXEC_MAP.get(raw.upper()), stack


def title_state(runner: Path, exes: Path, disc: str, snapshot: Path, disable_device: str | None = None) -> Path:
    """Run the first frames of TOP00.EXE with `runner`, a headless or windowed build of it, and save its VRAM
    as `snapshot`: the defaults every program shares, for one that is started without the title."""
    exe = exes / "TOP00.EXE"
    for path, hint in ((runner, "build target 'top00' first"), (exe, "extract it from the disc")):
        if not path.is_file():
            raise SystemExit(f"missing {path}: {hint}")
    cmd = [str(runner), str(exe), "--stack", "0x801ffff0", "--disc", str(disc),
           "--frames", str(TITLE_FRAMES), "--vram-out", str(snapshot)]
    if disable_device:
        cmd += ["--disable-device", disable_device]
    env = None
    if runner.name.startswith("ehrgeiz-play-"):
        cmd += ["--renderer", "cpu", "--unthrottled", "--input", os.devnull]
        env = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
    snapshot.unlink(missing_ok=True)
    proc = subprocess.run(cmd, capture_output=True, text=True, env=env)
    if proc.returncode != PSX_STOP_BUDGET or not snapshot.is_file() or snapshot.stat().st_size != VRAM_BYTES:
        raise SystemExit(f"the title program did not write its settings (exit {proc.returncode})\n{proc.stderr}".rstrip())
    return snapshot


def drop_unfinished_save(card: Path) -> bool:
    """Delete the file that a save cut short leaves on a memory card image. True if there was one.

    The title program and the quest create it, fill in a title and an icon, rename it and only then write their
    data, so it never holds any. While it is there, the game says its data is corrupted and will not save. The
    memory card screen of a console would delete it. v0.3.0 left one with every save.
    """
    if not card.is_file():
        return False
    data = bytearray(card.read_bytes())
    if len(data) != CARD_BYTES or data[:2] != b"MC":
        return False                                   # not a card: the player says so
    block = next((i for i in range(1, 16) if data[i * 128] == 0x51
                  and data[i * 128 + 10:i * 128 + 31].split(b"\0")[0] == UNFINISHED_SAVE), None)
    if block is None:
        return False
    while block is not None and data[block * 128] & 0xF0 == 0x50:
        entry = block * 128                            # a directory entry of 128 bytes, the last one a checksum
        data[entry] = 0xA0 | data[entry] & 0x0F        # deleted
        data[entry + 127] = functools.reduce(operator.xor, data[entry:entry + 127])
        following = int.from_bytes(data[entry + 8:entry + 10], "little")
        block = following + 1 if following < 15 else None
    changed = card.with_name(card.name + ".new")
    changed.write_bytes(data)
    changed.replace(card)
    return True


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--work-dir", type=Path, help="external folder for generated/ and build/")
    parser.add_argument("--start", choices=tuple(EXEC_MAP.values()), default="boot",
                        help="starting target executable (default: boot / SLUS_008.09)")
    parser.add_argument("--exes", required=True, help="directory containing the extracted Ehrgeiz PS-X executables")
    parser.add_argument("--disc", required=True, help="path to the US Ehrgeiz .bin disc image")
    parser.add_argument("--play", action="store_true", help="use windowed SDL3 build/ehrgeiz-play-* binaries")
    parser.add_argument("--disable-device", help="comma-separated device models to switch off")
    parser.add_argument("--instant-cd", action="store_true", help="skip drive latency on direct-disc CD reads")
    parser.add_argument("--texture-pack", help="with --play: directory of HD PNG texture replacements")
    parser.add_argument("--dump-textures", help="with --play: dump hashed VRAM textures into this directory")
    parser.add_argument("--fighter-packs", action="store_true", help="limit enhancements to the fighter in a chain")
    parser.add_argument("--audio-pack", action="append", default=[], help="directory of Arcade C352 WAV replacements")
    parser.add_argument("--dump-audio", help="dump SPU/XA audio keys into this directory")
    parser.add_argument("--vram-2mb", action="store_true", help="enable System 12 1024x1024 2 MB VRAM")
    parser.add_argument("--ram-4mb", action="store_true", help="enable System 12 4 MB main RAM")
    parser.add_argument("--renderer", choices=("auto", "cpu", "gpu"))
    parser.add_argument("--res-scale", type=int, help="with --play: hardware renderer internal resolution scale (1..8)")
    parser.add_argument("--aspect", choices=("4:3", "16:9", "16:9-wide", "widescreen", "native"),
                        help="with --play: display aspect ratio mode")
    parser.add_argument("--widescreen", action="store_true", help="with --play: enable true 16:9 widescreen projection")
    parser.add_argument("--option", action="append", default=[], metavar="NAME=VALUE",
                        help="pass game-specific option (e.g. arcade_assets=DIR)")
    parser.add_argument("--card", help="memory card image for slot 1")
    parser.add_argument("--card2", help="memory card image for slot 2")
    parser.add_argument("--scale", type=int, default=3, help="with --play: window scale")
    parser.add_argument("--mute", action="store_true", help="with --play: no audio")
    parser.add_argument("--p2", action="store_true", help="enable local P2 (second keyboard layout and second gamepad)")
    parser.add_argument("--gamepad-port", type=int, choices=(1, 2),
                        help="assign the first gamepad to P1 (default) or local P2 (implies --p2)")
    parser.add_argument("--kb-layout", choices=("classic", "wasd"), default="classic",
                        help="local keyboard layout (default: classic)")
    parser.add_argument("--stick-dpad", action=argparse.BooleanOptionalAction, default=True,
                        help="use the left stick for D-pad directions (default: on)")
    parser.add_argument("--host", help="host 2P online match on UDP [ADDR:]PORT (default 7845)")
    parser.add_argument("--join", help="join 2P online match at HOST[:PORT]")
    parser.add_argument("--relay", help="connect via NAT-friendly UDP Relay at HOST[:PORT]")
    parser.add_argument("--room", type=int, help="with --relay: numeric room code (default 1999)")
    parser.add_argument("--relay-host", action="store_true", help="with --relay: register as Player 1 (host)")
    parser.add_argument("--input-delay", type=int, help="with --host/--relay-host: input delay in frames (1..30)")
    parser.add_argument("--net-log", help="write 30-frame online state fingerprints here")
    parser.add_argument("--input", action="append", default=[], metavar="TARGET=FILE",
                        help="per-target pad script for scripted headless chains (e.g. top00=runs/top00.inp)")
    parser.add_argument("--input2", action="append", default=[], metavar="TARGET=FILE",
                        help="per-target offline P2 script, e.g. ez00=runs/online-p2.txt")
    parser.add_argument("--frames", action="append", default=[], metavar="TARGET=N",
                        help="per-target frame limit for scripted chains (e.g. ez00=500)")
    parser.add_argument("--frame-out", help="write final display PPM here when the chain ends")
    parser.add_argument("--max-hops", type=int, default=16, help="maximum LoadAndExecute transitions (default 16)")
    parser.add_argument("--no-chain", action="store_true", help="end when the starting program asks for another one")
    args = parser.parse_args(argv)
    online = any(value is not None for value in (args.host, args.join, args.relay))
    if online and args.input2:
        parser.error("--input2 is for offline play; each peer uses --input for its own pad")
    if args.gamepad_port == 2 and (online or args.input2):
        parser.error("--gamepad-port 2 requires offline play without --input2")
    if not args.play and args.gamepad_port is not None:
        parser.error("--gamepad-port requires --play")
    for card in filter(None, (args.card, args.card2)):
        if not online and drop_unfinished_save(Path(card)):
            print(f"[launch] deleted an unfinished save from {card}, so the game can save again", flush=True)

    work = args.work_dir.resolve() if args.work_dir else ROOT
    disc_meta = json.loads((ROOT / "data" / "disc-us.json").read_text(encoding="utf-8"))
    boot_stack = (disc_meta.get("system_cnf") or {}).get("STACK") or "801ffff0"
    stack = boot_stack
    exes_dir = Path(args.exes)
    inputs = dict(spec.split("=", 1) for spec in args.input)
    inputs2 = dict(spec.split("=", 1) for spec in args.input2)
    frames = {k: int(v) for k, v in (spec.split("=", 1) for spec in args.frames)}
    suffix = ".exe" if platform.system() == "Windows" else ""
    prefix = "ehrgeiz-play-" if args.play else "ehrgeiz-headless-"

    with tempfile.TemporaryDirectory(prefix="ehrgeiz-vram-") as tmpdir:
        vram_in = None
        target = args.start
        if target in NEEDS_TITLE:
            vram_in = title_state(work / "build" / f"{prefix}top00{suffix}", exes_dir, args.disc,
                                  Path(tmpdir) / "title.bin", args.disable_device)
        for hop in range(args.max_hops + 1):
            info = disc_meta["executables"][target]
            exe_name = info["path"].lstrip("/")
            exe_path = exes_dir / exe_name
            binary = work / "build" / f"{prefix}{target}{suffix}"
            if not binary.exists():
                raise SystemExit(f"missing {binary}: build target '{target}' first")
            if not exe_path.exists():
                raise SystemExit(f"missing extracted executable: {exe_path}")

            vram_out = Path(tmpdir) / f"vram-{hop}.bin"
            cmd = [str(binary), str(exe_path), "--stack", "0x" + stack, "--disc", args.disc,
                   "--vram-out", str(vram_out)]
            if vram_in is not None:
                cmd += ["--vram-in", str(vram_in)]
            if args.disable_device:
                cmd += ["--disable-device", args.disable_device]
            if args.instant_cd:
                cmd += ["--instant-cd"]
            enhance = not args.fighter_packs or target == "ez00"
            if args.vram_2mb and enhance:
                cmd += ["--vram-2mb"]
            if args.ram_4mb and enhance:
                cmd += ["--ram-4mb"]
            if enhance:
                for pack in args.audio_pack:
                    cmd += ["--audio-pack", pack]
            if args.dump_audio:
                cmd += ["--dump-audio", args.dump_audio]
            for opt in args.option:
                if opt.startswith(("fighter_pack=", "fighter_style=", "fighter_trace=")):
                    if target != "ez00" or online:
                        continue
                if enhance or not opt.startswith("arcade_assets="):
                    cmd += ["--option", opt]
            if args.card:
                cmd += ["--card", args.card]
            if args.card2:
                cmd += ["--card2", args.card2]
            if args.host:
                cmd += ["--host", args.host]
            if args.join:
                cmd += ["--join", args.join]
            if args.relay:
                cmd += ["--relay", args.relay]
            if args.room is not None:
                cmd += ["--room", str(args.room)]
            if args.relay_host:
                cmd += ["--relay-host"]
            if args.input_delay is not None:
                cmd += ["--input-delay", str(args.input_delay)]
            if args.net_log:
                cmd += ["--net-log", args.net_log]
            if args.p2 and not online:
                cmd.append("--p2")
            if args.play:
                cmd += ["--scale", str(args.scale), "--kb-layout", args.kb_layout, "--title", "OpenEhrgeiz"]
                if args.gamepad_port is not None:
                    cmd += ["--gamepad-port", str(args.gamepad_port)]
                if args.stick_dpad:
                    cmd.append("--stick-dpad")
                if args.mute:
                    cmd += ["--mute"]
                if args.texture_pack and enhance:
                    cmd += ["--texture-pack", args.texture_pack]
                if args.dump_textures:
                    cmd += ["--dump-textures", args.dump_textures]
                if args.renderer:
                    cmd += ["--renderer", args.renderer]
                if args.res_scale is not None:
                    cmd += ["--res-scale", str(args.res_scale)]
                if args.aspect:
                    cmd += ["--aspect", args.aspect]
                if args.widescreen:
                    cmd += ["--widescreen"]
            else:
                cmd += ["--report", str(Path(tmpdir) / f"report-{hop}-{target}.txt")]
            if target in inputs:
                cmd += ["--input", inputs[target]]
            if target in inputs2:
                cmd += ["--input2", inputs2[target]]
            if target in frames:
                cmd += ["--frames", str(frames[target])]
            if args.frame_out:
                cmd += ["--frame", args.frame_out]

            print(f"[launch hop {hop}] {target} ({exe_name})", flush=True)
            # The handoff goes to stdout. Messages on stderr, such as the network status, show while it runs.
            proc = subprocess.run(cmd, stdout=subprocess.PIPE, text=True)
            if proc.stdout:
                sys.stdout.write(proc.stdout)
            if proc.returncode != PSX_STOP_EXEC:
                return 0 if proc.returncode in (0, 5, 6) else proc.returncode
            next_target, requested_stack = _parse_exec_request(proc.stdout)
            if not next_target:
                raise SystemExit(f"target '{target}' requested unknown LoadAndExecute target")
            if args.no_chain:
                print(f"[launch] {target} asked for {next_target}: ending here", flush=True)
                return 0
            allow_2mb_vram = enhance and (args.vram_2mb or any(opt.startswith("arcade_assets=") for opt in args.option))
            expected_vram_sizes = (VRAM_BYTES, VRAM_BYTES * 2) if allow_2mb_vram else (VRAM_BYTES,)
            if not vram_out.is_file() or vram_out.stat().st_size not in expected_vram_sizes:
                raise SystemExit(f"target '{target}' did not write a complete VRAM snapshot")
            vram_in = vram_out
            # The boot stub requests 801ffff0 for TOP00, distinct from SYSTEM.CNF (docs/first-run.md).
            stack = requested_stack or boot_stack
            print(f"[launch] handoff {target} -> {next_target} (VRAM preserved)", flush=True)
            target = next_target
        raise SystemExit(f"exceeded --max-hops ({args.max_hops})")


if __name__ == "__main__":
    sys.exit(main())
