#!/usr/bin/env python3
"""Optional Native Versus test session. Python 3.10+, stdio only.
Paths come from the launcher or the person starting this server, never from tool calls.
"""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time
from queue import Queue

APP = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(APP), str(APP / "psyq-recomp/tools")]
import psxmcp  # noqa: E402

BUTTONS = dict(left=1, right=2, up=4, down=8, triangle=16, square=16, cross=32, r2=64, l2=128, circle=256)
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
TRIGGERS = ("damage", "block", "action", "verdict", "live", "throw")


def pad(bits: int) -> int:
    value = 0
    for index, name in enumerate(psxmcp.BUTTONS):
        if bits & (1 << index):
            if name not in BUTTONS:
                raise ValueError(f"{name} is not a Native Versus button.")
            value |= BUTTONS[name]
    return value


def tools():
    tool = {t["name"]: t for t in psxmcp.tools([])}
    record = {"type": "integer", "description": "Costume record returned by roster."}
    stage = {"type": "integer", "minimum": 1, "maximum": 11,
             "description": "Arena number returned by stages. Defaults to 1 (Dome)."}
    wins = {"type": "integer", "minimum": 1, "maximum": 3,
            "description": "Round wins needed to finish the match. Defaults to 2."}
    tool["start"].update(description="Start an isolated native two-player fight at tick zero. "
                         "Default Koji (204) vs Inoba (144). Stop before restarting.",
                         inputSchema=psxmcp.object_schema({"p1": record, "p2": record, "stage": stage, "wins": wins}))
    tool["rematch"] = dict(name="rematch", description="Accept a rematch at the result screen. "
                           "Keep the fighters, stage and win target. Reset the score and enter Ready "
                           "without advancing the session clock.",
                           inputSchema=psxmcp.object_schema({}))
    tool["state"]["description"] = ("Read the paused match, round clock, scores, round and match winners, "
                                    "actions, inputs, health, head/torso angles, "
                                    "arena, floor heights, power meter, equipment and the first occupied projectile slot.")
    tool["combat"] = dict(name="combat", description="Read the paused tracking camera, both players' head and torso angles, "
                          "direction history (newest first), reversal timer, buffered inputs, queued actions, opening button window, "
                          "running reservations, throw options, current and previous crouch, wall attacks, "
                          "hit joints, damage, melee hit counts, charge timing, "
                          "weapon mode, hit protection and pause counters. Includes projectile aim and attached emitters. "
                          "Does not advance the match.",
                          inputSchema=psxmcp.object_schema({}))
    step = tool["step"]
    step["description"] = ("Hold buttons for 60 Hz ticks or submit a sequence. Omitted buttons release. "
                           "Triangle/square high, cross low, r2 guard, l2 jump, circle power. "
                           "Press r2 + triangle + cross together to grab. Stops at match result. "
                           "Use until to pause at an event during the sequence.")
    props = step["inputSchema"]["properties"]
    props["until"] = dict(type="string", enum=list(TRIGGERS),
                          description="Pause on HP loss, a deflection, an action ID change, "
                                      "the round verdict, the start of play or the one-tick throw choice.")
    for group in (props, props["sequence"]["items"]["properties"]):
        for key in ("p1", "p2"):
            group[key]["items"]["enum"] = list(BUTTONS)
    tool["roster"] = dict(name="roster", description="List fighters, costume numbers and records.",
                          inputSchema=psxmcp.object_schema({}))
    tool["stages"] = dict(name="stages", description="List the arena numbers and names in menu order.",
                          inputSchema=psxmcp.object_schema({}))
    tool["pose"] = dict(name="pose", description="Inspect world joint origins and axes (4096 = 1) without "
                        "advancing. Omit bones for the pelvis (2), torso (3) and head (47).",
                        inputSchema=psxmcp.object_schema({"bones": {
                            "type": "array", "items": {"type": "integer", "minimum": 0, "maximum": 69},
                            "minItems": 1, "maxItems": 70}}))
    return list(tool.values())


def result(value):
    return {"content": [{"type": "text", "text": json.dumps(value)}], "isError": False}


class Session(psxmcp.Session):
    """Share the package's MCP validation, deadlines, PNG conversion and child cleanup."""

    def __init__(self, player: Path, disc: Path):
        self.player, self.disc = player, disc
        self.project = "OpenEhrgeiz-Native"
        self.presets = {"native": {}}
        self.state = {"running": False}
        self.child = self.temp = None
        self.records = {}
        self.pair = (204, 144)
        self.stage = 1
        self.wins = 2

    def roster(self):
        if not self.records:
            output = subprocess.check_output([self.player, "--versus", "--roster"], encoding="ascii",
                                             stderr=subprocess.DEVNULL, timeout=15, creationflags=NO_WINDOW)
            records = {}
            for line in output.splitlines():
                number, *name, costume = line.split()
                records[int(number)] = dict(record=int(number), name=" ".join(name), costume=int(costume))
            self.records = records
        return self.records

    def stages(self):
        output = subprocess.check_output([self.player, "--versus", "--stages"], encoding="ascii",
                                         stderr=subprocess.DEVNULL, timeout=15, creationflags=NO_WINDOW)
        return [dict(stage=int(n), name=title) for n, title in
                (line.split(maxsplit=1) for line in output.splitlines())]

    def read_state(self, line, expected, *, early=False):
        state = json.loads(line)
        actual = state["ticks"]
        if early:
            if not self.state["frame"] < actual <= expected:
                raise RuntimeError("The event belongs to another tick.")
        elif actual != expected and not (state["screen"] == "result" and self.state["frame"] <= actual < expected):
            raise RuntimeError("Native player tick mismatch.")
        self.state = dict(state, running=True, frame=actual, target="native", project=self.project)

    def start(self, preset, deadline):
        if not self.disc.is_file():
            raise RuntimeError("Set up the US disc first, or provide --disc when launching this server.")
        self.temp = tempfile.TemporaryDirectory(prefix="ehr-versus-")
        self.cwd = Path(self.temp.name)
        one, two = self.pair
        cmd = [self.player, "--versus", "--agent", "--disc", self.disc, "--width", "896",
               "--p1", str(one), "--p2", str(two), "--stage", str(self.stage), "--wins", str(self.wins)]
        self.child = subprocess.Popen(cmd, cwd=self.cwd, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                      stderr=subprocess.DEVNULL, text=True, encoding="ascii", creationflags=NO_WINDOW)
        self.lines = Queue()
        self.reader = threading.Thread(target=psxmcp.pump, args=(self.child.stdout, self.lines), daemon=True)
        self.reader.start()
        self.read_state(self.command(None, deadline), 0)

    def call(self, name, args):
        if not isinstance(args, dict):
            raise ValueError("Expected tool arguments.")
        if name == "roster" and not args:
            return result(list(self.roster().values()))
        if name == "stages" and not args:
            return result(self.stages())
        if name == "start":
            stage = args.get("stage", 1)
            if type(stage) is not int or not 1 <= stage <= 11:
                raise ValueError("Supply an arena number from stages (1 through 11).")
            wins = args.get("wins", 2)
            if type(wins) is not int or not 1 <= wins <= 3:
                raise ValueError("Supply the number of round wins needed (1 through 3).")
            pair = (args.get("p1", 204), args.get("p2", 144))
            if set(args) - {"p1", "p2", "stage", "wins"} or any(
                    type(n) is not int or n not in self.roster() for n in pair):
                raise ValueError("Supply p1 and p2 costume records from roster.")
            self.pair, self.stage, self.wins = pair, stage, wins
            args = {"preset": "native"}
        elif name == "rematch":
            if args:
                raise ValueError("Rematch takes no arguments.")
            if not self.child or self.state.get("screen") != "result":
                raise ValueError("Finish the match before requesting a rematch.")
            try:
                self.read_state(self.command("REMATCH", time.monotonic() + 10), self.state["frame"])
                if self.state["screen"] != "ready":
                    raise RuntimeError("The rematch did not reach Ready.")
                return result(self.state)
            except Exception:
                self.stop()
                raise
        elif name == "step":
            # Reject a bad sequence before advancing even its first hold.
            if "until" in args and args["until"] not in TRIGGERS:
                raise ValueError("Use damage, block, action, verdict, live or throw for until.")
            until = args.get("until")
            holds = {k: v for k, v in args.items() if k != "until"}
            steps = [(n, pad(a), pad(b)) for n, a, b in psxmcp.holds(holds)]
            if not self.child:
                raise ValueError("Start a session first.")
            deadline = time.monotonic() + 120
            try:
                request = f"UNTIL {until}" if until else "STEP"
                for count, one, two in steps:
                    if self.state["screen"] == "result":
                        break
                    line = self.command(f"{request} {count} {one} {two}", deadline)
                    hit = until is not None and line.startswith("BREAK ")
                    self.read_state(line[6:] if hit else line, self.state["frame"] + count, early=hit)
                    if hit:
                        return result(dict(self.state, stop_reason=until))
                if until:
                    reason = "result" if self.state["screen"] == "result" else "limit"
                    return result(dict(self.state, stop_reason=reason))
                return result(self.state)
            except Exception:
                self.stop()
                raise
        elif name in ("pose", "combat"):
            if name == "pose":
                bones = args.get("bones", [2, 3, 47])
                if (set(args) - {"bones"} or not isinstance(bones, list) or not 1 <= len(bones) <= 70
                        or any(type(n) is not int or not 0 <= n < 70 for n in bones)):
                    raise ValueError("Supply 1 to 70 joint indices between 0 and 69.")
            elif args:
                raise ValueError("Combat takes no arguments.")
            if not self.child:
                raise ValueError("Start a session first.")
            try:
                sample = json.loads(self.command(name.upper(), time.monotonic() + 10))
                if sample["ticks"] != self.state["frame"]:
                    raise RuntimeError(f"{name.capitalize()} belongs to another tick.")
                if name == "pose":
                    for player in sample["players"]:
                        player["bones"] = [b for b in player["bones"] if b["id"] in bones]
                return result(sample)
            except Exception:
                self.stop()
                raise
        return super().call(name, args)


def dispatch(session, message):
    reply = psxmcp.dispatch(session, message)
    if reply and "result" in reply and message["method"] == "tools/list":
        reply["result"]["tools"] = tools()
    return reply


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--player", type=Path, help="Override packaged native executable for source tests")
    parser.add_argument("--disc", type=Path, help="Use this US image instead of the launcher installation")
    parser.add_argument("--print-config", action="store_true", help="Print a local client entry and exit")
    args = parser.parse_args()
    command = ["-I", "-B", "-X", "utf8", str(Path(__file__).resolve())]
    for flag, path in (("--player", args.player), ("--disc", args.disc)):
        if path:
            command.extend([flag, str(path.resolve())])
    if args.print_config:
        print(json.dumps({"mcpServers": {"openehrgeiz-native": {"command": sys.executable, "args": command}}},
                         indent=2))
        return
    player = args.player or APP / "engine" / ("ehrgeiz-fighter.exe" if os.name == "nt" else "ehrgeiz-fighter")
    disc = args.disc
    if not disc:
        import psxhost
        disc = psxhost.data_folder() / "OpenEhrgeiz/us/game/disc.bin"
    session = Session(player.resolve(), disc.resolve())
    try:
        for line in sys.stdin.buffer:
            try:
                reply = dispatch(session, json.loads(line))
            except (ValueError, RecursionError):
                reply = {"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": "Invalid JSON"}}
            if reply is not None:
                print(json.dumps(reply, separators=(",", ":")), flush=True)
    finally:
        session.stop()


if __name__ == "__main__":
    main()
