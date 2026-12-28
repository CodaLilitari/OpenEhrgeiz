#!/usr/bin/env python3
"""Check Native Versus against the unmodified US disc in PCSX-Redux."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

import check_versus as cv

# Controller presses from Godhand on the default US selection screen.
# Positive steps move right, negative steps move left.
# Limit the check to routes verified with an empty memory card.
ROUTES = {(7, 2): (4, 0), (3, 8): (1, 5), (11, 1): (8, -1), (10, 13): (7, -2),
          (9, 4): (6, 2), (2, 6): (0, 3)}
CASES = ('taprun-7', 'volleymax-3', 'jumplow-2', 'liftlow-3', 'earlyreply-2', 'reply-2',
         'turnguard-7', 'guardroll-8', 'lowcast-8', 'spring-7', 'quickhigh-7', 'rollrun-8',
         'grab-11', 'spring-11', 'finish-11', 'finish-2', 'finish-10',
         'point-13', 'point-3', 'ropethrow-11', 'ropethrow-1', 'ropethrow-2', 'ropethrow-3',
         'gripsidelow-11', 'directhigh-3', 'rear-3', 'neck-3', 'jo-inoba', 'godhand-sasuke',
         'clasphigh-11', 'clasplow-11', 'claspearly-11', 'clasplate-11', 'claspgrip-11',
         'claspright-11', 'clasphigh-2', 'clasplow-8',
         'victory-10', 'victory-2', 'victory-11', 'victory-8',
         'sameduck-1', 'lowered-11', 'lowering-11', 'risen-2', 'rising-2', 'slip-11', 'sliplate-11',
         'riseescape-1', 'riselast-1', 'decider-10', 'decider-2', 'decider-11',
         'cuthigh-11', 'laterhigh-11', 'kickearly-11', 'kickgap-11', 'kicklate-11', 'lowescape-8',
         'cutlow-2', 'laterlow-2')


def schedule(name: str) -> str:
    """Write a data-only Lua table of press/release edges for a known trial."""
    if name not in CASES:
        raise ValueError("Expected a verified US replay")
    one, two, last, *texts = cv.CASES[name]
    start, outfits, _ = cv.selection(name)
    if any(outfits) or name in cv.ARENAS or (one, two) not in ROUTES:
        raise ValueError("Expected a verified Dome route in the default outfits")
    p1, p2 = ROUTES[one, two]
    changes = {}
    for side, text in enumerate(texts, 1):
        previous = 0
        for tick, mask in enumerate(cv.pads(text, start, last)):
            if mask == previous:
                continue
            for key, bit in cv.BUTTONS.items():
                if key != "square" and (previous ^ mask) & bit:
                    down = "true" if mask & bit else "false"
                    changes.setdefault(tick, []).append(f'{{{side}, "{key.upper()}", {down}}}')
            previous = mask
    edges = ",\n".join(f"    [{tick}] = {{{', '.join(changes[tick])}}}" for tick in sorted(changes))
    shots = "true" if name in cv.FLIGHTS else "false"
    score = "true" if name in cv.MATCH_KOS else "false"
    return f"return {{steps = {{{p1}, {p2}}}, ticks = {last-start}, shots = {shots}, score = {score}, edges = {{\n{edges}\n}}}}\n"


def observe(name: str, emulator: Path, bios: Path, disc: Path, folder: Path) -> None:
    (folder / "trial.lua").write_text(schedule(name), encoding="ascii")
    observer = Path(__file__).with_name("observe_redux.lua").resolve()
    command = [emulator, "-cli", "-no-ui", "-testmode", "-safe", "-noupdate", "-no-gdb",
               "-no-webserver", "-no-pcdrv", "-softgpu", "-portable", folder,
               "-memcard1", folder / "test1.mcd", "-memcard2", folder / "test2.mcd",
               "-dynarec", "-bios", bios, "-dofile", observer, "-iso", disc, "-run"]
    env = os.environ.copy()
    for key in ("TEMP", "TMP", "TMPDIR", "HOME", "APPDATA", "LOCALAPPDATA", "XDG_CONFIG_HOME", "XDG_CACHE_HOME"):
        env[key] = str(folder)
    env["SDL_AUDIODRIVER"] = "dummy"
    try:
        result = subprocess.run(command, cwd=folder, env=env, stdin=subprocess.DEVNULL,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=180)
    except subprocess.TimeoutExpired:
        raise SystemExit(f"{name} PCSX-Redux timed out during the disc replay") from None
    trace = folder / "reference.bin"
    length = (cv.CASES[name][2] - cv.selection(name)[0]) * 2 * cv.RECORD
    if result.returncode or not trace.is_file() or trace.stat().st_size != length:
        log = result.stdout[-1200:].decode("utf-8", "replace")
        raise SystemExit(f"{name} PCSX-Redux did not produce a complete recording ({result.returncode})\n{log}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--disc", type=Path, required=True)
    parser.add_argument("--redux", type=Path, required=True, help="PCSX-Redux executable with Lua support")
    parser.add_argument("--bios", type=Path, required=True, help="Normal openbios.bin supplied with PCSX-Redux")
    parser.add_argument("--cc", default=cv.trial.base.find_cc())
    parser.add_argument("--case", choices=CASES, action="append", help="Default is all verified cases")
    args = parser.parse_args()
    if not args.cc:
        parser.error("A C11 compiler is required")
    disc, emulator, bios = (p.resolve(strict=True) for p in (args.disc, args.redux, args.bios))
    manifest = json.loads((cv.trial.ROOT / "data/disc-us.json").read_text(encoding="utf-8"))
    if cv.trial.arcade_cache.digest(disc) != manifest["image"]["sha256"]:
        parser.error("Expected the US raw BIN")
    scratch = cv.trial.arcade_cache.external(Path(tempfile.gettempdir()))
    with tempfile.TemporaryDirectory(dir=scratch, prefix="versus-redux-") as work:
        root = Path(work)
        native = cv.trial.native_driver(args.cc, root, "versus", cv.trial.TOOLS)
        for name in args.case or CASES:
            with tempfile.TemporaryDirectory(dir=root) as temp:
                folder = Path(temp)
                observe(name, emulator, bios, disc, folder)
                digest = hashlib.sha256((folder / "reference.bin").read_bytes()).hexdigest()
                print(f"{name}  PCSX-Redux full reference SHA-256 {digest}", flush=True)
                actual = cv.run_native(name, native, disc, folder)
                start, last = cv.selection(name)[0], cv.CASES[name][2]
                cv.compare(name, folder, start, last, actual)
                cv.check_score(name, folder, start, last, live=True)
                cv.check_shots(name, folder, start, last, live=True)


if __name__ == "__main__":
    main()
