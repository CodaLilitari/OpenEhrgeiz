"""Portable solver and offline viewer. All default inputs are synthetic."""
from __future__ import annotations

import base64
import hashlib
import json
import os
import platform
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_headless  # noqa: E402
import build_viewer  # noqa: E402
import check_versus  # noqa: E402
import check_redux  # noqa: E402

CC = build_headless.find_cc()
EXE = ".exe" if os.name == "nt" else ""
ADAPTER = ROOT / "tools/native_mcp.py"


def client(root, cli, image, calls):
    cmd = [sys.executable, "-I", "-B", "-X", "utf8", ADAPTER, "--player", cli, "--disc", image]
    config = json.loads(subprocess.check_output([*cmd, "--print-config"], cwd=root, timeout=15))
    entry = config["mcpServers"]["openehrgeiz-native"]
    messages = []
    for i, (name, args) in enumerate(calls):
        method = name if name in ("initialize", "tools/list") else "tools/call"
        params = args if name == method else {"name": name, "arguments": args}
        messages.append(dict(jsonrpc="2.0", id=i+1, method=method, params=params))
    stream = "".join(json.dumps(m)+"\n" for m in messages).encode()
    out = subprocess.check_output([entry["command"], *entry["args"]], input=stream, cwd=root, timeout=75)
    replies = [json.loads(line) for line in out.splitlines()]
    if [r["id"] for r in replies] != list(range(1, len(messages)+1)):
        raise AssertionError("missing or unordered native MCP responses")
    return [r["result"] for r in replies]


class Replay(unittest.TestCase):
    def test_combat_sweeps_cover_the_whole_roster(self):
        # Keep the release recordings intact. Removing a duo must also
        # fail if the remaining trials are internally consistent.
        roster = {1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 19}
        self.assertEqual(len(check_versus.SUITES["baseline"]), 156)
        self.assertEqual(len(check_versus.ROSTER), len(roster))
        sides = {who: side for one, two, side, who in check_versus.ROSTER}
        self.assertEqual(set(sides), roster)
        trials = set()
        for suite, names in check_versus.SUITES.items():
            self.assertTrue(names)
            self.assertFalse(trials.intersection(names))
            trials.update(names)
            if suite == "baseline":
                continue
            if suite == "rounds":
                self.assertEqual({name.split("-")[0] for name in names}, {"ko", "bell"})
                for name in names:
                    self.assertEqual(check_versus.selection(name), (1421, (0, 0), [204, 144]))
                    self.assertGreater(check_versus.CASES[name][2], 5523 if name.startswith("bell-") else 3508)
                continue
            if suite == "routes":
                self.assertEqual(set(names), {"jo-inoba", "godhand-sasuke"})
                for name in names:
                    self.assertIn(name, check_redux.CASES)
                continue
            if suite == "variants":
                self.assertEqual(len(names), 15)
                for kind in ("offhigh", "offlow"):
                    self.assertEqual({int(n.split("-")[1]) for n in names if n.startswith(kind)},
                                     {8, 9, 11, 14})
                for edge, tick in (("early", 1600), ("low", 1601), ("late", 1602)):
                    case = check_versus.CASES[f"clasp{edge}-11"]
                    self.assertEqual(case[3], check_versus.CASES["grab-11"][3] + f"\n{tick} cross 6")
                continue
            if suite == "pivot":
                self.assertEqual(len(names), 12)
                for name in names:
                    case = check_versus.CASES[name]
                    self.assertEqual(case[:3], (14, 4, 2480))
                    self.assertTrue(case[3].startswith(check_versus.CASES["grab-14"][3] + "\n1601 cross "))
                continue
            if suite == "rearchain":
                self.assertEqual(set(names), {"koji-rear-auto", "koji-rear-guard", "koji-rear-limit",
                                              "koji-rear-late", "koji-rear-high"})
                for name in names:
                    case = check_versus.CASES[name]
                    self.assertEqual(case[:3], (14, 4, 2480))
                    self.assertTrue(case[3].startswith(check_versus.CASES["rear-14"][3]))
                continue
            if suite == "angles":
                # The first approach varies with each fighter's stride.
                # Count the cases already in ropes and grips exactly once.
                covered = {"elbow": {1, 3, 6, 13, 14, 15, 16, 17, 19},
                           "neck": {2, 4, 9}, "rear": {4, 7, 8, 10, 11}}
                self.assertIn("gripbackhold-4", check_versus.SUITES["grips"])
                self.assertEqual(len(names), 31)
                for name in names:
                    angle, number = name.split("-")
                    actor = int(number)
                    self.assertNotIn(actor, covered[angle])
                    covered[angle].add(actor)
                    case = check_versus.CASES[name]
                    self.assertEqual(case[sides[actor]], actor)
                    self.assertIn("1600 r2 5", case[3+sides[actor]])
                for actors in covered.values():
                    self.assertEqual(actors, roster - {12})
                continue
            if suite == "grips":
                # Include every shared side/rear catch, then vary the
                # button exactly across Koji's one-tick release window.
                self.assertEqual(len(names), 34)
                paired = roster - {3, 6, 8, 12, 16}
                for key, button in (("high", "triangle"), ("low", "cross")):
                    self.assertEqual({int(n.split("-")[1]) for n in names
                                      if n.startswith(f"gripside{key}-")}, paired)
                    for prefix, tick in (("edge", 1640), ("late", 1641)):
                        edge = check_versus.CASES[f"{prefix}{key}-14"]
                        self.assertEqual(edge[3], check_versus.CASES["ropethrow-14"][3] +
                                         f"\n{tick} {button} 12")
                continue
            if suite == "grabcounters":
                replies = {"jabescape-9", "lowescape-8", "slowkick-14",
                           "kickearly-11", "kickgap-11", "kicklate-11"}
                for move, button in (("high", "triangle"), ("low", "cross")):
                    for who in roster:
                        first = f"cut{move}-{who}"
                        late = f"later{move}-{who}"
                        replies.update((first, late))
                        pair = check_versus.CASES[first]
                        other = check_versus.CASES[late]
                        side = sides[who]
                        self.assertEqual(pair[side], who)
                        self.assertEqual(pair[3+side], other[3+side])
                        tick, key, length = pair[4-side].splitlines()[-1].split()
                        self.assertEqual((key, length), (button, "5"))
                        self.assertEqual(other[4-side].splitlines()[-1], f"{int(tick)+1} {key} 5")
                self.assertEqual(set(names), replies)
                continue
            if suite == "deciders":
                self.assertEqual(set(names), {f"decider-{who}" for who in roster})
                self.assertEqual(set(check_versus.DECIDERS), roster)
                for case in names:
                    one, two, last, *_ = check_versus.CASES[case]
                    first, second, final = check_versus.MATCH_KOS[case]
                    self.assertEqual((one, two)[2-final[1]], int(case.split("-")[1]))
                    self.assertEqual(first, check_versus.KNOCKOUTS[case])
                    self.assertEqual((second[1], final[1]), (3-first[1], first[1]))
                    self.assertGreater(second[0], first[0]+262)
                    self.assertGreater(final[0], second[0]+262)
                    self.assertEqual(last, final[0]+195)
                continue
            if suite == "victories":
                self.assertEqual(set(names), {f"victory-{who}" for who in roster})
                self.assertEqual(set(names), set(check_versus.SECOND_KNOCKOUTS))
                for case in names:
                    who = int(case.split("-")[1])
                    one, two, last, *_ = check_versus.CASES[case]
                    first, loser = check_versus.KNOCKOUTS[case]
                    second, other = check_versus.SECOND_KNOCKOUTS[case]
                    self.assertEqual((one, two)[2-loser], who)
                    self.assertEqual(loser, other)
                    self.assertGreater(second, first+262)
                    self.assertEqual(last, second+195)
                continue
            if suite == "points":
                # Each member of the US roster must win a point. The
                # winner can sit on either side and need not be human.
                winners = set()
                for case in names + check_versus.SUITES["chase"]:
                    if case in names:
                        self.assertIn(case, check_versus.KNOCKOUTS)
                    if case not in check_versus.KNOCKOUTS:
                        continue
                    fighters = check_versus.CASES[case]
                    ko, loser = check_versus.KNOCKOUTS[case]
                    winner = fighters[2-loser]
                    if case.startswith("point-"):
                        self.assertEqual(winner, int(case.split("-")[1]))
                    self.assertGreater(fighters[2], ko+262, case)
                    winners.add(winner)
                self.assertEqual(winners, roster)
                continue
            if suite == "chase":
                self.assertEqual(set(names), {f"finish-{who}" for who in roster} | {"chase-django"})
                self.assertEqual(check_versus.selection("chase-django"), (1404, (0, 0), [204, 192]))
                self.assertEqual(check_versus.selection("django-guard"), (1403, (0, 1), [204, 195]))
                for case in names:
                    a, b, last, *pads = check_versus.CASES[case]
                    actor = 14 if case == "chase-django" else int(case.split("-")[1])
                    self.assertEqual((a, b)[sides[actor]], actor)
                    self.assertEqual(last, 3380)
                    self.assertEqual(pads[sides[actor]].count("cross 6"), 20)
                continue
            if suite == "restarts":
                by_kind = {}
                for name in names:
                    kind, _, stage = name.partition("-")
                    arena = check_versus.ARENAS["arena-" + stage]
                    self.assertEqual(check_versus.ARENAS[name], arena)
                    self.assertEqual(check_versus.selection(name), (arena[3], (0, 0), [204, 144]))
                    by_kind.setdefault(kind, set()).add(arena[0])
                self.assertEqual(by_kind, {"turnover": set(range(1, 12)), "pressure": set(range(1, 12)),
                                           "edge": {2, 3, 4, 5, 7, 9}})
                continue
            if suite == "holds":
                self.assertEqual(len(names), 14)
                _, _, _, p1, p2 = check_versus.CASES["lowcast-14"]
                for name in names:
                    self.assertEqual(check_versus.selection(name), (1421, (0, 0), [204, 144]))
                    self.assertTrue(check_versus.CASES[name][3].startswith(p1 + "\n"))
                    self.assertEqual(check_versus.CASES[name][4], p2)
                continue
            if suite == "matches":
                self.assertEqual(set(names), {"elevator-vincent", "yuffie-juggle", "swords-elevator",
                                              "crossing-computer"})
                self.assertEqual(check_versus.selection("crossing-computer"), (1366, (0, 1), [204, 207]))
                self.assertEqual(check_versus.selection("swords-elevator"), (1359, (0, 1), [234, 183]))
                self.assertEqual(check_versus.selection("elevator-vincent"), (1356, (1, 0), [225, 222]))
                self.assertEqual(check_versus.selection("yuffie-juggle"), (1426, (0, 0), [216, 156]))
                continue
            groups = {}
            for name in names:
                prefix, suffix = name.rsplit("-", 1)
                actor = int(suffix)
                groups.setdefault(prefix, set()).add(actor)
                one, two, _, left, right = check_versus.CASES[name]
                self.assertEqual((one, two)[sides[actor]], actor, name)
                self.assertTrue((left, right)[sides[actor]], name)
            for prefix, actors in groups.items():
                self.assertEqual(actors, roster, prefix)
        self.assertEqual(trials, set(check_versus.CASES))

    def test_native_checksums_cover_all_sweeps_and_release_traces(self):
        expected = json.loads((ROOT / "data/versus-us.json").read_text(encoding="ascii"))
        groups = check_versus.fingerprints(dict.fromkeys(check_versus.CASES, ""))
        self.assertEqual(set(groups), set(expected))
        for value in expected.values():
            self.assertEqual(len(bytes.fromhex(value)), 32)
        release = json.loads((ROOT / "docs/releases/v0.7.0-arenas.json").read_text(encoding="utf-8"))
        traces = {name: data["sha256"] for name, data in release["matched"].items()}
        self.assertEqual(set(traces), set(check_versus.SUITES["baseline"]))
        self.assertEqual(check_versus.fingerprints(traces)["baseline"], expected["baseline"])
        traces["knockout"] = "0"*64
        self.assertNotEqual(check_versus.fingerprints(traces)["baseline"], expected["baseline"])

    def test_reference_knockout_tick_and_player(self):
        # A matching pair of traces can still describe the wrong trial.
        cv = check_versus
        self.assertTrue(cv.KNOCKOUTS.keys() <= cv.CASES.keys())
        for name, (tick, side) in cv.KNOCKOUTS.items():
            self.assertIn(side, (1, 2))
            self.assertTrue(cv.selection(name)[0] < tick <= cv.CASES[name][2])
        joint = cv.JOINT.pack(*([0]*9 + [1, 0, 0, 0]))
        down = bytes(cv.STATE.size) + joint*70
        standing = cv.STATE.pack(*([0]*13 + [1] + [0]*78)) + joint*70
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            trace = down + standing
            (folder / "reference.bin").write_bytes(trace)
            self.assertEqual(cv.compare("finish-2", folder, 2885, 2886, trace)[:2], (1, 140))
            with self.assertRaisesRegex(SystemExit, "first knockout"):
                cv.compare("finish-2", folder, 2886, 2887, trace)
            with self.assertRaisesRegex(SystemExit, "first knockout"):
                cv.compare("finish-11", folder, 2965, 2966, trace)
            trace = standing + down
            (folder / "reference.bin").write_bytes(trace)
            self.assertEqual(cv.compare("pressure-roof", folder, 2963, 2964, trace)[:2], (1, 140))

        # Only a fresh drop to zero after recovery counts as another KO.
        case = "victory-10"
        initial, _ = cv.KNOCKOUTS[case]
        final, _ = cv.SECOND_KNOCKOUTS[case]
        reset = (standing + standing)*(final-initial-2)
        opening = (standing + down)*2 + reset
        self.assertEqual(cv.first_knockout(case, initial-1, opening + standing + down), initial)
        for ending in (b"", down + standing, standing + standing + standing + down):
            with self.assertRaisesRegex(SystemExit, "additional knockouts"):
                cv.first_knockout(case, initial-1, opening + ending)

        # In a split match the second KO must come from the opposite
        # side and both health bars must reset before the deciding hit.
        case = "decider-10"
        first, second, final = [tick for tick, _ in cv.MATCH_KOS[case]]
        live = standing + standing
        start = (standing + down) + live*(second-first-1)
        end = live*(final-second-1) + standing + down
        self.assertEqual(cv.first_knockout(case, first-1, start + down + standing + end), first)
        for middle, tail in ((standing+down, end), (down+standing, b"")):
            with self.assertRaisesRegex(SystemExit, "additional knockouts"):
                cv.first_knockout(case, first-1, start+middle+tail)

    def test_live_score_and_native_verdict(self):
        cv = check_versus
        with tempfile.TemporaryDirectory() as temp:
            folder = Path(temp)
            record = cv.SCORE_FRAME.pack
            one = record(3840, 0, 0, 0, 0, 0)
            other = record(3839, 0, 0, 0, 0, 0)
            (folder / "native-score.bin").write_bytes(one)
            (folder / "reference-score.bin").write_bytes(other)
            with self.assertRaisesRegex(SystemExit, "tick 1415 score native"):
                cv.check_score("victory-10", folder, 1414, 1415, live=True)
            # Even matching samples cannot award the first point early.
            early = record(3840, 1, 0, 0, 0, 0)
            for prefix in ("native", "reference"):
                (folder / f"{prefix}-score.bin").write_bytes(early)
            for live in (True, False):
                with self.assertRaisesRegex(SystemExit, "tick 1415 expected P1"):
                    cv.check_score("victory-10", folder, 1414, 1415, live=live)
            with self.assertRaisesRegex(SystemExit, "incomplete score"):
                cv.check_score("victory-10", folder, 1414, 1416, live=True)

    def test_redux_uses_the_native_input_edges_and_verified_routes(self):
        self.assertRaises(ValueError, check_redux.schedule, "knockout")
        self.assertIn("ticks = 2173, shots = false, score = true", check_redux.schedule("victory-10"))
        self.assertIn("ticks = 3526, shots = false, score = true", check_redux.schedule("decider-10"))
        self.assertIn("score = false", check_redux.schedule("point-13"))
        self.assertEqual({player for case in check_redux.CASES
                          for player in check_versus.CASES[case][:2]},
                         {1, 2, 3, 4, 6, 7, 8, 9, 10, 11, 13})
        self.assertIn("steps = {6, 2}, ticks = 672", check_redux.schedule("jo-inoba"))
        self.assertIn("steps = {0, 3}, ticks = 687", check_redux.schedule("godhand-sasuke"))
        self.assertIn("steps = {7, -2}, ticks = 1966", check_redux.schedule("finish-10"))
        self.assertIn('[100] = {{2, "CROSS", true}}', check_redux.schedule("finish-2"))
        self.assertIn('[1630] = {{1, "CROSS", true}}', check_redux.schedule("finish-11"))
        self.assertIn("steps = {7, -2}, ticks = 2066", check_redux.schedule("point-13"))
        self.assertIn('[110] = {{2, "CROSS", true}}', check_redux.schedule("point-13"))
        self.assertIn('[137] = {{1, "CROSS", true}}', check_redux.schedule("point-3"))
        self.assertIn('[224] = {{1, "CROSS", true}}', check_redux.schedule("gripsidelow-11"))
        for case, tick in (("claspearly-11", 200), ("clasplow-11", 201), ("clasplate-11", 202)):
            self.assertIn(f'[{tick}] = {{{{1, "CROSS", true}}}}', check_redux.schedule(case))
        grip = check_redux.schedule("directhigh-3")
        self.assertIn('[159] = {{1, "TRIANGLE", false}}', grip)
        self.assertEqual(grip.count('{1, "TRIANGLE", true}'), 1)
        run = check_redux.schedule("taprun-7")
        self.assertIn("steps = {4, 0}, ticks = 460", run)
        self.assertEqual([line.strip().rstrip(",") for line in run.splitlines() if "[" in line], [
            '[90] = {{1, "RIGHT", true}}', '[95] = {{1, "RIGHT", false}}',
            '[99] = {{1, "RIGHT", true}}', '[124] = {{1, "RIGHT", false}}'])
        cord = check_redux.schedule("volleymax-3")
        self.assertIn("steps = {1, 5}, ticks = 636", cord)
        self.assertIn('[146] = {{1, "CIRCLE", true}, {2, "CIRCLE", true}}', cord)
        self.assertIn('[154] = {{2, "CIRCLE", false}}', cord)
        self.assertIn('[311] = {{1, "CIRCLE", false}}', cord)
        self.assertIn('[90] = {{2, "CROSS", true}, {2, "L2", true}}', check_redux.schedule("jumplow-2"))
        kick = check_redux.schedule("liftlow-3")
        self.assertIn('[86] = {{1, "L2", true}}', kick)
        self.assertIn('[94] = {{1, "CROSS", true}}', kick)
        # Doza's single-tick reply shifts by just one tick. Everything
        # else, including the six High presses from Godhand, is identical.
        early, late = (check_redux.schedule(case) for case in ("earlyreply-2", "reply-2"))
        first = '[165] = {{1, "TRIANGLE", true}, {2, "TRIANGLE", false}},\n    [166] = {{1, "TRIANGLE", false}}'
        second = ('[165] = {{2, "TRIANGLE", false}},\n    [166] = {{1, "TRIANGLE", true}},'
                  '\n    [167] = {{1, "TRIANGLE", false}}')
        self.assertIn(first, early)
        self.assertEqual(early.replace(first, second), late)
        # Press Guard during Doza's turn, then try a P2 double tap
        # with Guard already down on the Lee vs Yoko route.
        turn = check_redux.schedule("turnguard-7")
        self.assertIn('[96] = {{1, "UP", true}}', turn)
        self.assertIn('[100] = {{1, "R2", true}}', turn)
        roll = check_redux.schedule("guardroll-8")
        self.assertIn('[85] = {{2, "R2", true}}', roll)
        self.assertIn('[86] = {{2, "UP", true}}', roll)
        self.assertIn('[90] = {{2, "UP", false}}', roll)
        self.assertIn('[92] = {{2, "UP", true}}', roll)
        self.assertIn('[97] = {{1, "TRIANGLE", true}}', check_redux.schedule("quickhigh-7"))
        run_out = check_redux.schedule("rollrun-8")
        self.assertIn('[114] = {{2, "R2", false}}', run_out)
        self.assertIn('[146] = {{2, "UP", false}}', run_out)
        ground = check_redux.schedule("lowcast-8")
        self.assertIn("steps = {1, 5}, ticks = 562, shots = true", ground)
        self.assertIn('[324] = {{2, "CIRCLE", true}}', ground)
        self.assertIn('[192] = {{1, "CROSS", true}, {1, "L2", true}}', check_redux.schedule("spring-7"))
        grab = check_redux.schedule("grab-11")
        self.assertIn("steps = {8, -1}, ticks = 760", grab)
        self.assertIn('[160] = {{1, "TRIANGLE", true}, {1, "CROSS", true}, {1, "R2", true}}', grab)
        self.assertIn('[202] = {{1, "CROSS", true}, {1, "L2", true}}', check_redux.schedule("spring-11"))

    def test_projectile_positions_keep_count_and_order_in_time(self):
        saved = json.loads((ROOT / "data/versus-shots-us.json").read_text(encoding="ascii"))
        self.assertEqual(set(saved), check_versus.FLIGHTS)
        self.assertTrue(set(saved).issubset(check_versus.CASES))
        for value in saved.values():
            self.assertEqual(len(bytes.fromhex(value)), 32)

        def frame(*points):
            xyz = [value for point in points for value in point]
            return check_versus.SHOT_FRAME.pack(len(points), *xyz, *([0] * (24-len(xyz))))

        a, b = (-100, 0, 22), (900, 21, 34)
        with tempfile.TemporaryDirectory() as temp:
            base = Path(temp)
            ref, run = base / "reference-shots.bin", base / "native-shots.bin"
            ref.write_bytes(frame() + frame(a, a, b))
            run.write_bytes(frame() + frame(b, a, a))
            check_versus.check_shots("ptap-2", base, 100, 102, live=True)
            for data, error in ((frame() + frame(a, b), "tick 102"),
                                (frame(a, a, b) + frame(), "tick 101"),
                                (frame() + frame(a, a, (900, 21, 35)), "tick 102"),
                                (frame(), "incomplete"), (frame()*2, "no projectile"),
                                (bytes([9]) + frame()[1:] + frame(), "invalid projectile count")):
                run.write_bytes(data)
                with self.assertRaisesRegex(SystemExit, error):
                    check_versus.check_shots("ptap-2", base, 100, 102, live=True)

    def test_mcp_input_matches_both_reference_pads(self):
        for name, (_, _, last, p1, p2) in check_versus.CASES.items():
            with self.subTest(case=name):
                start, _, records = check_versus.selection(name)
                calls = check_versus.mcp_replay(name, last)
                expected = dict(zip(("p1", "p2"), records))
                if name in check_versus.ARENAS:
                    expected["stage"] = check_versus.ARENAS[name][0]
                    self.assertIn(expected["stage"], range(1, 12))
                self.assertEqual(calls[0]["arguments"], expected)
                self.assertEqual(calls[-1], {"name": "pose", "arguments": {}})
                sequence = []
                for batch in calls[1:-1]:
                    self.assertEqual(batch["name"], "step")
                    chunk = batch["arguments"]["sequence"]
                    self.assertTrue(1 <= len(chunk) <= 128)
                    self.assertLessEqual(sum(hold["frames"] for hold in chunk), 7200)
                    sequence.extend(chunk)
                self.assertEqual(len(calls), 2 + (len(sequence)+127)//128)
                for pad, script in (("p1", p1), ("p2", p2)):
                    actual = []
                    for hold in sequence:
                        mask = sum(check_versus.BUTTONS[key] for key in hold.get(pad, []))
                        actual.extend([mask]*hold["frames"])
                    self.assertEqual(actual, check_versus.pads(script, start, last))
                for tick in (start, last+1):
                    self.assertRaises(ValueError, check_versus.mcp_replay, name, tick)


@unittest.skipUnless(CC, "C11 compiler needed")
class NativeFighter(unittest.TestCase):
    def test_curves_targets_bones_transitions_and_depth(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            test = root / ("test" + EXE)
            files = [ROOT / "src" / p for p in build_viewer.sources(False)
                     if p not in ("viewer/main.c", "viewer/entry.c")]
            subprocess.run([CC, "-std=c11", "-O2", "-Wall", "-Wextra", "-Werror",
                            "-D_CRT_SECURE_NO_WARNINGS", "-I", ROOT / "src",
                            ROOT / "tests/native_fighter.c", *files, *([] if EXE else ["-lm"]),
                            "-o", test], check=True, timeout=120, cwd=root)
            subprocess.run([test], cwd=root, check=True, timeout=20)

    @unittest.skipUnless(os.environ.get("EHR_FIGHTER_DISC") and os.environ.get("SDL3_DIR"),
                         "Set EHR_FIGHTER_DISC and SDL3_DIR for a scripted SDL capture")
    def test_hidden_replay_matches_offline_capture(self):
        """Drive the real window entry without a desktop, controller or GPU."""
        disc = Path(os.environ["EHR_FIGHTER_DISC"]).resolve()
        sdk = Path(os.environ["SDL3_DIR"]).resolve()
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            subprocess.run([sys.executable, "-B", ROOT / "tools/build_viewer.py",
                            "--sdl", sdk, "--cc", CC, "--out", root], check=True, timeout=180, cwd=root)
            cmd = [root / ("ehrgeiz-fighter" + EXE), "--versus", "--disc", disc, "--no-textures",
                   "--p1", "180", "--p2", "198", "--input", "draw.txt", "--frames", "216"]
            env = dict(os.environ, SDL_VIDEO_DRIVER="dummy", SDL_AUDIO_DRIVER="dummy")
            window = ["--window", "--hidden", "--software"]
            script = root / "draw.txt"
            script.write_text("86 2 1\n94 2 0\n96 0 0\n146 256 0\n151 0 0\n", encoding="ascii")
            reports = []
            for renderer, args in (("cpu", []), ("software", window)):
                subprocess.run([*cmd, *args, "--report", renderer+".json", "--shot", renderer+".ppm"],
                               cwd=root, env=env, check=True, timeout=30)
                report = json.loads((root / (renderer+".json")).read_bytes())
                self.assertEqual(report.pop("renderer"), renderer)
                self.assertEqual(report["ticks"], 216)
                self.assertTrue(report["players"][0]["equipped"])
                reports.append(report)
            self.assertEqual(reports[0], reports[1])
            self.assertEqual(hashlib.sha256((root/"cpu.ppm").read_bytes()).hexdigest(),
                             hashlib.sha256((root/"software.ppm").read_bytes()).hexdigest())
            script.write_text("0 0 0\n216 0 0\n", encoding="ascii")
            invalid = subprocess.run([*cmd, *window, "--shot", "invalid.ppm"], cwd=root, env=env,
                                     capture_output=True, timeout=30)
            self.assertNotEqual(invalid.returncode, 0)
            self.assertFalse((root/"invalid.ppm").exists())

    @unittest.skipUnless(os.environ.get("EHR_FIGHTER_DISC"), "Set EHR_FIGHTER_DISC for full rematches")
    def test_full_rematches_require_complete_input(self):
        """Check a rematch on each pad and reject a partial or mistimed result."""
        cv = check_versus
        disc = Path(os.environ["EHR_FIGHTER_DISC"]).resolve(strict=True)
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            driver = cv.trial.native_driver(CC, root, "versus", cv.trial.TOOLS)
            for case in ("victory-10", "decider-2"):
                with self.subTest(case=case), tempfile.TemporaryDirectory(dir=root) as work:
                    folder = Path(work)
                    start = cv.selection(case)[0]
                    trace = cv.run_native(case, driver, disc, folder)
                    cv.first_knockout(case, start, trace)
                    cv.check_score(case, folder, start, cv.CASES[case][2], live=False)
                    del trace

            case = "victory-10"
            buttons = cv.trial_buttons(case)
            cmd = [driver, disc, *map(str, cv.selection(case)[2]), "--pipe"]
            for data in (b"", buttons[:-4], buttons+b"\0", buttons+bytes(4)):
                with self.subTest(size=len(data)), tempfile.TemporaryDirectory(dir=root) as work:
                    run = subprocess.run(cmd, input=data, cwd=work, env=cv.trial_env(case),
                                         capture_output=True, timeout=60)
                    self.assertEqual(run.returncode, 6)
                    self.assertIn(b"complete first-to-two match", run.stderr)
                    self.assertEqual(run.stdout, b"")

    def test_standalone_cli_without_sdl_or_translator(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            subprocess.run([sys.executable, "-B", ROOT / "tools/build_viewer.py",
                            "--headless", "--cc", CC, "--out", root], check=True, timeout=180, cwd=root)
            cli = root / ("ehrgeiz-fighter-cli" + EXE)

            def run(*args):
                return subprocess.run([cli, *args], cwd=root, capture_output=True, timeout=180)

            self.assertIn(b"--sequence", run("--help").stdout)
            self.assertIn(b"Native Versus", run("--versus", "--help").stdout)
            roster = run("--versus", "--roster").stdout.decode("ascii").splitlines()
            outfits = {int(first): (" ".join(name), int(last))
                       for first, *name, last in map(str.split, roster)}
            self.assertEqual((len(roster), len(outfits), len(set(outfits.values()))), (44, 44, 44))
            self.assertEqual(len({name for name, _ in outfits.values()}), 17)
            self.assertEqual(outfits[240], ("TIFA LOCKHART", 3))
            self.assertEqual(outfits[195], ("DJANGO", 2))
            names = ["Dome", "Roof", "Airship", "Hong Kong", "Train", "Colosseum",
                     "Dig Site", "Shelter", "Elevator", "Underground", "Computer"]
            stages = [dict(stage=i, name=title) for i, title in enumerate(names, 1)]
            listing = run("--versus", "--stages").stdout.decode("ascii").splitlines()
            self.assertEqual(listing, [f"{i:2}  {name}" for i, name in enumerate(names, 1)])
            init, tools, rows, arenas, missing, bad_args, bad_step, no_disc, idle = client(root, cli, root/"none", [
                ("initialize", {"protocolVersion": "2025-06-18"}), ("tools/list", {}), ("roster", {}), ("stages", {}),
                ("start", {"p1": 145}), ("start", {"disc": "other"}), ("step", {"frames": 10}),
                ("start", {}), ("state", {})])
            self.assertEqual(init["protocolVersion"], "2025-06-18")
            self.assertEqual({t["name"] for t in tools["tools"]},
                             {"start", "step", "state", "pose", "combat", "roster", "stages", "screenshot", "rematch", "stop"})
            schemas = {t["name"]: t["inputSchema"]["properties"] for t in tools["tools"]}
            self.assertEqual(schemas["start"]["wins"]["maximum"], 3)
            self.assertEqual(schemas["step"]["until"]["enum"], ["damage", "block", "action", "verdict", "live", "throw"])
            self.assertEqual(len(json.loads(rows["content"][0]["text"])), 44)
            self.assertEqual(json.loads(arenas["content"][0]["text"]), stages)
            for reply in (missing, bad_args, bad_step, no_disc):
                self.assertTrue(reply["isError"])
            self.assertFalse(json.loads(idle["content"][0]["text"])["running"])
            for args in (("--stage", "0"), ("--stage", "12"), ("--stage", "unused"),
                         ("--width", "1019"), ("--p1", "0"), ("--p2", "145"), ("--wins", "0"),
                         ("--frames", "-2"), ("--frames", "90000"), ("--input", "missing"),
                         ("--agent",), ("--disc", "test", "--agent", "--window"),
                         ("--disc", "test", "--agent", "--frames", "1"), ("--p1", "267"),
                         ("--fighter-detail", "--no-textures"), ("--fighter-detail", "--textures", "."),
                         ("--window",), ("--shot", "f", "--report", "f"), ("--check", "--frames", "5")):
                with self.subTest(args=args):
                    self.assertEqual(run("--versus", *args).returncode, 2)
            for args in (("--pitch", "nan"), ("--frames", "-4"), ("--width", "479"),
                         ("--sequence", "--clip", "2"), ("--bind", "--clip", "0"),
                         ("--bind", "--sequence"), ("--stream",), ("--check", "--shot", "pose.ppm")):
                with self.subTest(args=args):
                    self.assertEqual(run(*args).returncode, 2)
            bad = root / "short.iso"
            data = bytearray(2048*24)
            data[23*2048+14:23*2048+25] = b"SLUS_008.09"
            bad.write_bytes(data)
            self.assertEqual(run(bad, "--shot", "pose.ppm").returncode, 1)
            self.assertFalse((root / "pose.ppm").exists())
            self.assertEqual(run("--versus", bad, "--shot", "match.ppm").returncode, 1)
            self.assertFalse((root / "match.ppm").exists())
            self.assertEqual(bad.read_bytes(), data)
            if media := os.environ.get("EHR_FIGHTER_DISC"):
                image = Path(media).resolve(strict=True)
                # Use menu numbers as well as names. A valid render must load the
                # corresponding Versus PACK and the fighters' local floor heights.
                records = [336, 341, 349, 346, 357, 339, 348, 344, 364, 342, 338]
                floors = [0, 0, 341, 0, 0, 0, 1, 1638, 0, 0, 0]
                for number, title in enumerate(names, 1):
                    value = str(number) if number % 2 == 0 else title.lower().replace(" ", "-")
                    report, shot = f"arena{number}.json", f"arena{number}.ppm"
                    attempt = run("--versus", image, "--stage", value, "--quick", "--frames", "1",
                                  "--report", report, "--shot", shot)
                    self.assertEqual(attempt.returncode, 0, (title, attempt.stderr))
                    state = json.loads((root / report).read_text())
                    self.assertEqual((state["stage"], state["stage_number"], state["stage_record"]),
                                     (title, number, records[number-1]))
                    self.assertEqual([p["floor"] for p in state["players"]], [floors[number-1]]*2)
                    self.assertGreater((root / shot).stat().st_size, 10000)
                # Both x64 packages must reproduce the same software frame.
                # At this exact camera pitch, single-precision sine used to
                # move 80 filtered pixels by one or two color levels on Linux.
                (root / "lift.txt").write_text("0 0 0\n30 1 2\n41 0 0\n78 256 256\n83 0 0\n", encoding="ascii")
                lift = run("--versus", image, "--stage", "Elevator", "--width", "640",
                           "--p1", "234", "--p2", "183", "--no-textures", "--input", "lift.txt",
                           "--frames", "160", "--shot", "lift.ppm", "--report", "lift.json")
                self.assertEqual(lift.returncode, 0, lift.stderr)
                state = json.loads((root / "lift.json").read_bytes())
                self.assertTrue(all(p["equipped"] for p in state["players"]))
                self.assertEqual((state["clock"], state["seconds"]), (3681, 57))
                # US Elevator, records 234 and 183, ticks 1360–1519. Both
                # turn at 1438 before drawing at 1453. Check game state
                # before attributing a changed software frame to rendering.
                self.assertEqual([(p["action"], p["tick"], p["yaw"], p["position"], p["meter"])
                                  for p in state["players"]],
                                 [(0x6382, 25, 3489, [-1477, 882, 1104], 199),
                                  (0x6382, 25, 1441, [1461, 882, -1086], 199)])
                if platform.machine().lower() in ("x86_64", "amd64") and sys.platform in ("win32", "linux"):
                    self.assertEqual(hashlib.sha256((root / "lift.ppm").read_bytes()).hexdigest(),
                                     "f92a94f80e417863c51348f09fa88ab603df8fe0c41d07e7c07fa138c37f88ce")
                # Vincent vs Koji used to loop the same wake roll until
                # Koji sank through the Colosseum floor to Y = -10010.
                roll = run("--versus", image, "--stage", "6", "--quick", "--demo",
                           "--p1", "222", "--p2", "204", "--seed", "71", "--frames", "3345",
                           "--report", "roll.json")
                self.assertEqual(roll.returncode, 0, roll.stderr)
                state = json.loads((root / "roll.json").read_bytes())
                self.assertGreater(state["round"], 1)
                for player in state["players"]:
                    self.assertGreaterEqual(player["position"][1], player["floor"])
                match = run("--versus", image, "--check")
                self.assertEqual(match.returncode, 0, match.stderr)
                self.assertIn(b"1936 costume pairings", match.stdout)
                self.assertRegex(match.stdout, rb"\b[1-9]\d* power starts")
                self.agent_checks(root, cli, image, run)
                self.round_checks(root, cli, image)
                self.conditional_checks(root, cli, image)
                self.arena_rematch_checks(root, cli, image)
                result = run(image, "--check")
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertIn(b"3797 clips, 287031 ticks, 914580 keys, 757 external streams", result.stdout)
                self.assertEqual(result.stdout.count(b"347 vertices  634 triangles"), 2)
                with image.open("rb") as disc:
                    raw = disc.read((1212 + 9848)*2352)
                if raw.startswith(b"\x00" + b"\xff"*10 + b"\x00") and raw[15] == 2:
                    # A different name for each file catches accidental extension swapping.
                    child = root / "Disc \u00e9 \u6b66.bin"
                    child.write_bytes(raw)
                    cue = root / "single track.CUE"
                    lines = (f'FILE "{child.name}" BINARY\n  TRACK 01 MODE2/2352\n'
                             '    INDEX 01 00:00:00\n')
                    cue.write_text(lines, encoding="utf-8-sig")
                    still = ("--bind", "--width", "480", "--stream", "--frames", "1")
                    pixels = run(cue, *still)
                    self.assertEqual(pixels.returncode, 0, pixels.stderr)
                    self.assertEqual(pixels.stdout, run(image, *still).stdout)
                    for wrong in (lines.replace("00:00:00", "00:02:00"),
                                  lines.replace(child.name, str(child)),
                                  lines + "TRACK 02 AUDIO\n", lines + lines):
                        cue.write_text(wrong, encoding="utf-8")
                        self.assertEqual(run(cue, *still).returncode, 1)
                seq = run(image, "--stream", "--width", "480", "--frames", "2", "--tick", "29")
                self.assertEqual(seq.returncode, 0, seq.stderr)
                self.assertEqual(len(seq.stdout), 2*480*270*3)
                self.assertNotEqual(seq.stdout[:480*270*3], seq.stdout[480*270*3:])
                ref = run(image, "--bind", "--bones", "--stream", "--frames", "2", "--width", "480")
                self.assertEqual(ref.returncode, 0, ref.stderr)
                self.assertEqual(len(ref.stdout), 2*480*270*3)
                self.assertEqual(ref.stdout[:480*270*3], ref.stdout[480*270*3:])
                self.assertNotEqual(ref.stdout[:480*270*3], seq.stdout[:480*270*3])
                output = root / "Entr\u00e9e-\u6b66\u8853.ppm"
                result = run(image, "--bind", "--width", "480", "--shot", output)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertTrue(output.read_bytes().startswith(b"P6\n480 270\n255\n"))
                shot = root / "pose.ppm"
                shot.write_bytes(b"keep")
                self.assertNotEqual(run(image, "--shot", shot).returncode, 0)
                self.assertEqual(shot.read_bytes(), b"keep")
                self.assertNotEqual(run(image, "--tick", "120", "--shot", "no.ppm").returncode, 0)
                self.assertFalse((root / "no.ppm").exists())

    def conditional_checks(self, root, cli, image):
        # A pause in the middle or at the last tick of a hold must
        # give the same state and pose as stopping at the known US tick.
        def play(schedule):
            replies = client(root, cli, image, schedule + [("pose", {}), ("state", {}), ("stop", {})])
            self.assertFalse(any(r["isError"] for r in replies))
            return [json.loads(r["content"][0]["text"]) for r in replies[-4:-1]]

        def replay(case, tick):
            return [(call["name"], call["arguments"])
                    for call in check_versus.mcp_replay(case, tick)[:-1]]

        # On the first tick of separation, pose reports the raw hip.
        # The renderer adds post to reach the simulation position.
        _, pose, state = play(replay("koji-rear-auto", 2181))
        lead = state["players"][0]
        hip = next(b["origin"] for b in pose["players"][0]["bones"] if b["id"] == 2)
        self.assertEqual(hip, [2658, 1030, -609])
        self.assertEqual(lead["post"], [27, 0, -77])
        self.assertEqual(lead["position"], [2685, 1030, -686])

        # Both players keep input history across the 128-hold boundary.
        # Compare the final bound joints of the US EZ00.EXE Elevator run
        # in player, bone, axes, origin order, with the two record IDs.
        elevator = replay("elevator-vincent", 2340)
        self.assertEqual([len(args["sequence"]) for _, args in elevator[1:]], [128, 21])
        results = client(root, cli, image, elevator + [("pose", {"bones": list(range(70))}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in results))
        first, last, view = [json.loads(r["content"][0]["text"]) for r in results[1:4]]
        self.assertEqual((first["frame"], last["frame"], view["ticks"]), (839, 984, 984))
        self.assertEqual([(p["record"], p["action"], p["tick"], p["hp"]) for p in last["players"]],
                         [(225, 0x7192, 32, 103), (222, 0x50b3, 15, 184)])
        joints = [[player["record"], b["id"], *sum(b["axes"], []), *b["origin"]]
                  for player in view["players"] for b in player["bones"]]
        self.assertEqual(len(joints), 48)
        digest = hashlib.sha256(json.dumps(joints, separators=(",", ":")).encode("ascii")).hexdigest()
        self.assertEqual(digest, "1d062c46c8cc4f65fcf87b6ec60361a4947435b7fef0bda9ae2b1488dc4f0511")

        for case, event, tick, end in (("knockout", "damage", 1550, 3286), ("guard", "block", 1572, 2150),
                                        ("grab-4", "action", 1423, 1740), ("grab-4", "damage", 1681, 1740)):
            with self.subTest(case=case, event=event):
                expected, pose, state = play(replay(case, tick))
                calls = replay(case, end)
                calls[1][1]["until"] = event
                actual, paused, readback = play(calls)
                self.assertEqual(actual.pop("stop_reason"), event)
                self.assertEqual((actual, paused, readback), (expected, pose, state))
                self.assertEqual(actual["frame"], tick-1421)

        def combat_pair(case, tick):
            calls = replay(case, tick) + [("combat", {}), ("stop", {})]
            replies = client(root, cli, image, calls)
            self.assertFalse(any(r["isError"] for r in replies))
            return json.loads(replies[-2]["content"][0]["text"])["players"]

        # The grab samples both poses before stepping either player.
        # Guard can cross the crouch threshold during that same tick.
        for case, tick, defender, before, after, grab in (
                ("sameduck-1", 1561, 0, False, False, 0x50ad),
                ("lowered-1", 1561, 0, True, True, 0x5077),
                ("lowering-1", 1561, 0, False, True, 0x50ad),
                ("rising-11", 1561, 1, True, False, 0x5077),
                ("risen-11", 1561, 1, False, False, 0x50ad),
                ("riseescape-1", 1572, 0, False, False, 0x5077),
                ("riselast-1", 1572, 0, True, False, 0x5077)):
            with self.subTest(case=case):
                pair = combat_pair(case, tick)
                self.assertIs(pair[defender]["was_crouched"], before)
                self.assertIs(pair[defender]["crouched"], after)
                self.assertEqual(pair[1-defender]["action"], grab)

        # A punch five ticks from active can stop Tifa's grab. At six
        # ticks she gets the same joint and the grab latches. Han's
        # kick at 1562 avoids contact altogether.
        for case, wait, joint, contact in (
                ("cuthigh-11", 5, 15, 0), ("laterhigh-11", 6, 15, 1),
                ("kickearly-11", 7, 7, 1), ("kickgap-11", 8, 0, 0), ("kicklate-11", 9, 17, 1)):
            with self.subTest(case=case):
                tifa, han = combat_pair(case, 1570)
                self.assertEqual(han["start"]-han["tick"]-1, wait)
                self.assertEqual((han["hit_joint"], tifa["contact"]), (joint, contact))

        # A hit on Django's first joint moves his hips immediately.
        # The same reaction after a hit on joint 11 still blends.
        for case, tick, joint, position in (("cutlow-12", 1575, 1, [-856, 639, -15]),
                                            ("django-koji", 1697, 11, [-487, 626, 12])):
            with self.subTest(case=case):
                sample, _, _ = play(replay(case, tick))
                django = sample["players"][0]
                self.assertEqual((django["action"], django["tick"], django["position"]), (0x67b7, 0, position))
                self.assertEqual(combat_pair(case, tick)[0]["hit_joint"], joint)

        # Pause on the actual choice. The next tick must use the
        # reported action for that fighter, on either controller.
        for case, tick, lead, button, key, action in (
                ("grab-11", 1601, 1, ["cross"], "low", 0x65d2),
                ("grab-11", 1601, 1, ["right", "cross"], "right", 0x51fb),
                ("grab-4", 1601, 2, ["triangle", "cross"], "high", 0x591e),
                ("rear-9", 1631, 2, ["cross"], "low", 0x61d1)):
            with self.subTest(case=case, key=key):
                calls = replay(case, 1700)
                calls[1][1]["until"] = "throw"
                replies = client(root, cli, image, calls + [
                    ("combat", {}), ("step", {"frames": 1, f"p{lead}": button}),
                    ("combat", {}), ("stop", {})])
                self.assertFalse(any(r["isError"] for r in replies))
                paused, before, step, after = [json.loads(r["content"][0]["text"]) for r in replies[1:5]]
                self.assertEqual((paused["stop_reason"], paused["frame"]),
                                 ("throw", tick-check_versus.selection(case)[0]))
                choice = before["throw_options"]
                self.assertEqual((choice["lead"], choice[key]), (lead, action))
                self.assertEqual(step["players"][lead-1]["action"], action)
                self.assertIsNone(after["throw_options"])
        direct = replay("grab-3", 1700)
        direct[1][1]["until"] = "throw"
        self.assertEqual(play(direct)[0]["stop_reason"], "limit")

        calls = replay("knockout", 1550)
        calls[1][1].update(until="damage")
        calls[1][1]["sequence"].append({"frames": 30, "p1": ["circle"]})
        event, *_ = play(calls)
        self.assertEqual((event["frame"], event["stop_reason"]), (129, "damage"))

        replies = client(root, cli, image, [
            ("start", {}), ("step", {"frames": 10, "until": "unknown"}),
            ("step", {"frames": 20, "until": None}),
            ("step", {"sequence": [{"frames": 5}, {"frames": 1, "p2": ["bad"]}], "until": "action"}),
            ("state", {}), ("step", {"frames": 100, "until": "damage"}),
            ("step", {"frames": 5000, "until": "verdict"}), ("step", {"frames": 500, "until": "live"}),
            ("step", {"frames": 7200, "until": "damage"}), ("stop", {})])
        self.assertEqual([r["isError"] for r in replies], [False]+[True]*3+[False]*6)
        self.assertEqual(replies[0], replies[4])
        states = [json.loads(r["content"][0]["text"]) for r in replies[5:-1]]
        self.assertEqual([(s["frame"], s["stop_reason"]) for s in states],
                         [(100, "limit"), (3842, "verdict"), (4102, "live"), (8137, "result")])

    def round_checks(self, root, cli, image):
        # Check US EZ00 phase, clock and victories at the frame boundaries.
        # Frame zero of a quick start is tick 1421 in this Dome pairing.
        def checkpoints(opening, first, ticks):
            calls = [(r["name"], r["arguments"]) for r in opening]
            previous = first
            for tick in ticks:
                calls.append(("step", {"frames": tick-previous}))
                previous = tick
            replies = client(root, cli, image, calls + [("screenshot", {}), ("stop", {})])
            self.assertFalse(any(r["isError"] for r in replies))
            self.assertEqual(replies[-2]["content"][1]["type"], "image")
            states = [json.loads(r["content"][0]["text"]) for r in replies[len(opening)-1:-2]]
            self.assertEqual([s["frame"] for s in states], [t-1421 for t in (first, *ticks)])
            return dict(zip((first, *ticks), states))

        def score(state):
            return (state["winner"], state["match_winner"], *(p["wins"] for p in state["players"]))

        # The hit, verdict and point are three distinct frames. The
        # downed animation loops, then the idle advances during Ready.
        opening = check_versus.mcp_replay("knockout", 3247)[:2]
        ko = checkpoints(opening, 3247, (3248, 3249, 3336, 3378, 3379, 3380, 3507, 3508, 3509))
        self.assertEqual(ko[3247]["players"][1]["hp"], 0)
        self.assertEqual([score(ko[t]) for t in (3247, 3248, 3249)],
                         [(0, 0, 0, 0), (1, 0, 0, 0), (1, 0, 1, 0)])
        self.assertEqual([ko[t]["clock"] for t in (3247, 3248, 3249)], [2015, 2014, 2014])
        self.assertFalse(ko[3248]["timed_out"])
        down = ko[3336]["players"][1]
        self.assertEqual((down["action"], down["tick"]), (0x4f01, 0))
        self.assertEqual(ko[3378]["finish_ticks"], 131)
        first = ko[3379]["players"][0]
        self.assertEqual((first["look_z"], first["look_y"], first["twist"]), (-64, 12, -92))
        self.assertEqual([ko[t]["players"][1]["tick"] for t in (3379, 3380, 3507, 3508)], [0, 1, 8, 9])
        self.assertEqual([(ko[t]["screen"], ko[t]["lead_ticks"], ko[t]["seconds"], ko[t]["clock"])
                          for t in (3379, 3507, 3508, 3509)],
                         [("ready", 1, 60, 3840), ("ready", 129, 60, 3840),
                          ("playing", 129, 60, 3840), ("playing", 129, 59, 3839)])

        def round_sample(case, tick):
            replay = check_versus.mcp_replay(case, tick)
            calls = [(c["name"], c["arguments"]) for c in replay[:-1]]
            replies = client(root, cli, image, calls + [("stop", {})])
            self.assertFalse(any(r["isError"] for r in replies))
            state = json.loads(replies[-2]["content"][0]["text"])
            self.assertEqual(state["frame"], tick-check_versus.selection(case)[0])
            return state

        # At 1-1 the second verdict must lead to a new countdown.
        # Check the last Ready pose, the first live pose and P1's
        # deciding blow against the split Cloud vs. Sephiroth replay.
        case = "decider-10"
        first, second, final = (tick for tick, _ in check_versus.MATCH_KOS[case])
        for tick, round_id, phase, wins, remaining in (
                (first+2, 1, "finished", (1, 0), 2981),
                (second+2, 2, "finished", (1, 1), 2748),
                (second+132, 3, "ready", (1, 1), 3840),
                (second+261, 3, "ready", (1, 1), 3840),
                (second+262, 3, "playing", (1, 1), 3840),
                (final+195, 3, "result", (2, 1), 2982)):
            with self.subTest(case=case, tick=tick):
                state = round_sample(case, tick)
                self.assertEqual((state["round"], state["screen"], state["clock"]), (round_id, phase, remaining))
                self.assertEqual(tuple(p["wins"] for p in state["players"]), wins)

        # US EZ00.EXE 0x800f6ca0 and the two point counters. The kick
        # in bell-late still hits, but the decision is already a draw.
        for case, tick, hp, winner in (("bell-last", 5264, 172, 1),
                                        ("bell-late", 5264, 172, 3),
                                        ("bell-throw", 5318, 144, 3)):
            with self.subTest(case=case):
                state = round_sample(case, tick)
                self.assertEqual(score(state), (winner, 0, 1, int(winner == 3)))
                self.assertTrue(state["timed_out"])
                self.assertEqual(state["players"][1]["hp"], hp)

        # Read both sides of the next live tick on the stage's own
        # clock. The same Low earns the point on both stages.
        for course, live in (("train", 4103), ("dig-site", 4102)):
            case = "edge-" + course
            start = check_versus.selection(case)[0]
            for tick in (3973, 3974, live-1, live):
                state = round_sample(case, start+tick)
                self.assertEqual((state["round"], state["clock"], score(state)), (2, 3840, (0, 0, 1, 0)))
                self.assertEqual(state["screen"], "playing" if tick == live else "ready")
                if tick <= 3974:
                    lead = 1 + int(tick == 3974 and live == 4102)
                    self.assertEqual((state["lead_ticks"], state["players"][0]["tick"]), (lead, lead-1))

        for case, ko, winner, live in (("point-13", 2507, 2, 2769), ("point-3", 2488, 1, 2750),
                                       ("point-4", 2966, 2, 3227)):
            with self.subTest(case=case):
                self.assertEqual(score(round_sample(case, ko+2)), (winner, 0, int(winner == 1), int(winner == 2)))
                last_ready = round_sample(case, live-1)
                first_live = round_sample(case, live)
                self.assertEqual((last_ready["screen"], first_live["screen"]), ("ready", "playing"))
                self.assertEqual((first_live["round"], first_live["clock"]), (2, 3840))

        # The starting height changes on Django's first two poses after
        # a knockout. Later, a hit against the ropes carries him below
        # the floor plane for a tick before subtracting one more HP.
        for case, tick, side, action, pose, hp, hip in (
                ("finish-12", 3019, 0, 0x6795, 0, 184, [-1160, 629, 0]),
                ("chase-django", 2720, 1, 0x6795, 0, 184, [1160, 629, 0]),
                ("chase-django", 2722, 1, 0x6795, 1, 184, [1160, 542, 0]),
                ("chase-django", 2997, 1, 0x67b3, 4, 147, [3720, 158, -70]),
                ("chase-django", 2998, 1, 0x67b3, 39, 146, [3720, 155, -71]),
                ("finish-2", 2953, 1, 0x520e, 2, 184, [-3710, 1052, 1039]),
                ("finish-11", 3033, 0, 0x51d4, 0, 184, [3720, 969, -2194])):
            with self.subTest(case=case, tick=tick):
                p = round_sample(case, tick)["players"][side]
                self.assertEqual((p["action"], p["tick"], p["hp"], p["position"]), (action, pose, hp, hip))

        # Inoba's front and side falls start with different impulses.
        # The turn out of 4f12 also changes the reaction on the wall.
        for case, tick, action, yaw, position in (
                ("pressure-train", 2951, 0x4f14, 1479, [4374, 1195, -1507]),
                ("pressure-train", 2952, 0x4fa3, 1479, [4354, 1268, -1500]),
                ("pressure-elevator", 3049, 0x4fa3, 2560, [3367, 1276, 2784]),
                ("pressure-computer", 2978, 0x4f12, 1536, [3580, 139, 63]),
                ("pressure-computer", 2991, 0x4f02, 2560, [3580, 139, 102]),
                ("pressure-underground", 3361, 0x4f02, 0, [-368, 128, 2159])):
            with self.subTest(case=case, tick=tick):
                loser = round_sample(case, tick)["players"][1]
                self.assertEqual((loser["hp"], loser["action"], loser["yaw"], loser["position"]),
                                 (0, action, yaw, position))

        # During the result, High is accepted at 3312 and ignored at
        # 3313. Holding High into Ready differs from a fresh press.
        for case, tick, actions in (("ko-last", 3314, [0x6c15, 0x4f01]),
                                     ("ko-stop", 3314, [0x6b81, 0x4f01]),
                                     ("ko-held", 3508, [0x50ae, 0x50e7]),
                                     ("ko-early", 3508, [0x6b81, 0x595f]),
                                     ("ko-fresh", 3508, [0x6b82, 0x5928]),
                                     ("ko-jump", 3561, [0x595a, 0x595b])):
            with self.subTest(case=case):
                state = round_sample(case, tick)
                self.assertEqual([p["action"] for p in state["players"]], actions)
                self.assertEqual([p["wins"] for p in state["players"]], [1, 0])
                self.assertEqual(state["round"], 1 if tick == 3314 else 2)

        # The second round is tied in both recordings. A lead from
        # round one still wins the match. A 2–2 draw must render safely.
        for lead in (False, True):
            with self.subTest(lead=lead):
                opening = [dict(name="start", arguments={"p1": 204, "p2": 144})]
                if lead:
                    opening.append(dict(name="step", arguments={"sequence": [
                        {"frames": 79}, {"frames": 8, "p1": ["right"], "p2": ["left"]},
                        {"frames": 2, "p1": ["right"]}, {"frames": 50},
                        {"frames": 6, "p1": ["triangle"]}, {"frames": 84},
                        {"frames": 10, "p1": ["right"]}, {"frames": 30}, {"frames": 5, "p1": ["cross"]}]}))
                s = checkpoints(opening, 1695 if lead else 1421,
                                (5262, 5263, 5264, 5394, 5523, 9364, 9365, 9557, 9558))
                self.assertEqual((s[5262]["clock"], s[5262]["winner"]), (0, 0))
                self.assertTrue(s[5263]["timed_out"])
                self.assertEqual(score(s[5263]), (1 if lead else 3, 0, 0, 0))
                self.assertEqual(score(s[5264]), (1, 0, 1, 0) if lead else (3, 0, 1, 1))
                self.assertEqual((s[5394]["round"], s[5394]["screen"]), (2, "ready"))
                self.assertEqual((s[5523]["screen"], s[5523]["clock"]), ("playing", 3840))
                self.assertTrue(s[9364]["timed_out"])
                self.assertEqual(score(s[9365]), (3, 0, 2, 1 if lead else 2))
                self.assertEqual((s[9557]["screen"], s[9558]["screen"]), ("finished", "result"))
                self.assertEqual(score(s[9558]), (3, 1, 2, 1) if lead else (3, 3, 2, 2))

        calls = [("start", {"wins": w}) for w in (0, 4, True, "1", 1)]
        replies = client(root, cli, image, calls + [("step", {"frames": 5000}), ("stop", {})])
        self.assertEqual([r["isError"] for r in replies], [True]*4 + [False]*3)
        tied = json.loads(replies[-2]["content"][0]["text"])
        self.assertEqual((tied["screen"], tied["frame"], score(tied)), ("result", 4036, (3, 3, 1, 1)))

        # Accept on Result uses the same match and both pads. Replaying
        # from the last Ready pose must give the same KO at the same offset.
        first, replay = check_versus.mcp_replay("knockout", 3247)[:2]
        start = ("start", dict(first["arguments"], wins=1))
        attack = ("step", replay["arguments"])
        finish = ("step", {"frames": 500})
        again = ("rematch", {})
        calls = [again, start, again, attack, ("pose", {}), finish,
                 ("rematch", {"stage": 2}), again, ("step", {"frames": 128}),
                 attack, ("pose", {}), finish, ("stop", {})]
        replies = client(root, cli, image, calls)
        self.assertEqual([i for i, r in enumerate(replies) if r["isError"]], [0, 2, 6])
        states = {i: json.loads(r["content"][0]["text"]) for i, r in enumerate(replies) if not r["isError"]}
        ready = states[7]
        self.assertEqual((ready["frame"], ready["round"], ready["screen"], ready["lead_ticks"]),
                         (2021, 1, "ready", 1))
        self.assertEqual(score(ready), (0, 0, 0, 0))
        self.assertEqual(states[8]["players"], states[1]["players"])
        for a, b in ((3, 9), (4, 10), (5, 11)):
            self.assertEqual(states[b]["ticks"] - states[a]["ticks"], 2021 + 128)
            self.assertEqual(states[a]["players"], states[b]["players"])
        self.assertEqual(states[9]["players"][1]["hp"], 0)
        self.assertEqual((states[11]["screen"], score(states[11])), ("result", (1, 1, 1, 0)))

        # Finish a first-to-two match for each fighter, then press
        # Accept. Quick start opens on the last Ready pose, so let the
        # rematch play its first 128 idle ticks before repeating both pads.
        for case, rounds in check_versus.MATCH_KOS.items():
            with self.subTest(case=case):
                final, loser = rounds[-1]
                replay = check_versus.mcp_replay(case, final+195)
                calls = [(r["name"], r["arguments"]) for r in replay]
                size = len(calls)
                repeat = [("rematch", {}), ("step", {"frames": 128})] + calls[1:]
                replies = client(root, cli, image, calls + repeat + [("stop", {})])
                self.assertFalse(any(r["isError"] for r in replies))
                states = [json.loads(r["content"][0]["text"]) for r in replies[:-1]]
                end, ready, last = states[size-2], states[size], states[-2]
                duration = final+195-check_versus.selection(case)[0]
                winner = 3-loser
                self.assertEqual((end["screen"], end["frame"], end["finish_ticks"], end["round"]),
                                 ("result", duration, 195, len(rounds)))
                points = [sum(lost != side for _, lost in rounds) for side in (1, 2)]
                self.assertEqual(score(end), (winner, winner, *points))
                self.assertFalse(end["timed_out"])
                self.assertEqual(end["players"][loser-1]["hp"], 0)
                self.assertEqual((ready["screen"], ready["round"], score(ready)), ("ready", 1, (0, 0, 0, 0)))
                self.assertEqual((last["screen"], last["frame"], score(last)), ("result", 2*duration+128, score(end)))
                for i in range(size):
                    self.assertEqual(states[i]["players"], states[size+1+i]["players"])

    def arena_rematch_checks(self, root, cli, image):
        # The US pressure recordings continue into round two. Use
        # their opening KO in a one-win match to exercise Accept on
        # every stage, including arenas with a longer second Ready.
        cv = check_versus
        cases = [c for c in cv.SUITES["restarts"] if c.startswith("pressure-")]
        self.assertCountEqual([cv.ARENAS[c][0] for c in cases], range(1, 12))
        for case in cases:
            with self.subTest(case=case):
                arena, _, _, start = cv.ARENAS[case]
                ko, loser = cv.KNOCKOUTS[case]
                replay = cv.mcp_replay(case, ko)
                opening = ("start", dict(replay[0]["arguments"], wins=1))
                # Split off the actual hit without changing either pad.
                last = replay[-2]["arguments"]["sequence"][-1]
                self.assertGreater(last["frames"], 1)
                last["frames"] -= 1
                moves = [(r["name"], r["arguments"]) for r in replay[1:-1]]
                moves += [("step", dict(last, frames=1)),
                          ("pose", {"bones": list(range(70))}), ("step", {"frames": 195})]
                calls = [opening, *moves, ("rematch", {}), ("step", {"frames": 128}), *moves, ("stop", {})]
                replies = client(root, cli, image, calls)
                self.assertFalse(any(r["isError"] for r in replies))
                states = [json.loads(r["content"][0]["text"]) for r in replies[:-1]]
                count = len(moves) + 1
                original, ready, rematch = states[:count], states[count], states[count+1:]
                self.assertEqual((ready["screen"], ready["round"], ready["lead_ticks"]), ("ready", 1, 1))
                self.assertEqual([p["wins"] for p in ready["players"]], [0, 0])
                for first, again in zip(original, rematch, strict=True):
                    self.assertEqual(first["players"], again["players"])
                    self.assertEqual(again["ticks"] - first["ticks"], ko-start+195+128)
                before, hit, pose, end = rematch[-4:]
                self.assertEqual(hit["frame"] - rematch[0]["frame"], ko-start)
                self.assertEqual([p["record"] for p in pose["players"] if p["bones"]], [204, 144])
                self.assertEqual((hit["stage_number"], hit["stage_record"]), (arena, original[0]["stage_record"]))
                self.assertEqual([s["players"][loser-1]["hp"] for s in (before, hit)], [4, 0])
                self.assertEqual((end["screen"], end["match_winner"], end["finish_ticks"]),
                                 ("result", 3-loser, 195))

    def agent_checks(self, root, cli, image, run):
        # The same two pad holds must reach the same state and pixels in a
        # finite match, direct standard I/O and a separate stdio MCP client.
        args = ["--versus", image, "--p1", "240", "--p2", "195", "--width", "896"]
        (root/"holds.txt").write_text("100 2 1\n110 0 0\n170 16 0\n", encoding="ascii")
        completed = run(*args, "--input", "holds.txt", "--frames", "173", "--report", "both.json",
                        "--shot", "both.ppm")
        self.assertEqual(completed.returncode, 0, completed.stderr)
        expected = json.loads((root/"both.json").read_bytes())
        frame_hash = hashlib.sha256((root/"both.ppm").read_bytes()).hexdigest()
        self.assertEqual(expected["players"][0]["input"], 16)
        commands = (b"STEP 7201 0 0\nSTEP 1 512 0\nSTEP 0 0 0\nSTEP 2 1 0 extra\nSTATE\n"
                    b"STEP 100 0 0\nSTEP 10 2 1\nSTEP 60 0 0\nSTEP 3 16 0\nPOSE\nSHOT\nSHOT\nSTOP\n")
        (root/"agent.ppm").write_bytes(b"keep")
        output = subprocess.check_output([cli, *args, "--agent"], input=commands, cwd=root, timeout=30)
        lines = output.splitlines()
        self.assertEqual(lines[0], lines[5])
        self.assertEqual(lines[1:5], [b"ERROR"]*4)
        self.assertEqual(lines[-2:], [b"ERROR"]*2)
        self.assertEqual((root/"agent.ppm").read_bytes(), b"keep")
        self.assertEqual(json.loads(lines[9]), expected)
        bad = (b"UNTIL 1 0 0\nUNTIL damagex 1 0 0\nUNTIL block 7201 0 0\n"
               b"UNTIL action 2 1 0 extra\nUNTIL live 1 512 0\nREMATCH\nREMATCH extra\nSTATE\nSTOP\n")
        check = subprocess.check_output([cli, *args, "--agent"], input=bad, cwd=root, timeout=30).splitlines()
        self.assertEqual(check, [lines[0]] + [b"ERROR"]*7 + [lines[0]])
        raw_pose = json.loads(lines[10])
        self.assertEqual(len(raw_pose["players"][1]["bones"]), 34)
        replies = client(root, cli, image, [
            ("start", {"p1": 240, "p2": 195}), ("start", {}),
            ("step", {"sequence": [{"frames": 7}, {"frames": 1, "p1": ["select"]}]}),
            ("step", {"frames": 7201}), ("pose", {"bones": [-1]}), ("state", {}),
            ("step", {"sequence": [{"frames": 100}, {"frames": 10, "p1": ["right"], "p2": ["left"]},
                                    {"frames": 60}, {"frames": 3, "p1": ["square", "triangle"]}]}),
            ("pose", {}), ("pose", {"bones": list(range(70))}), ("screenshot", {}),
            ("screenshot", {}), ("state", {}), ("stop", {}), ("pose", {})])
        for i, reply in enumerate(replies):
            self.assertEqual(reply["isError"], i in (1, 2, 3, 4, 13), i)

        def data(index):
            return json.loads(replies[index]["content"][0]["text"])

        self.assertEqual(data(0), data(5))
        self.assertEqual(data(0)["frame"], 0)
        self.assertEqual(data(0)["stage"], "Dome")
        stage_calls = client(root, cli, image, [
            ("start", {"stage": value}) for value in [0, 12, False, "9", 9]
        ] + [("step", {"frames": 3}), ("stop", {})])
        self.assertEqual([r["isError"] for r in stage_calls], [True]*4 + [False]*3)
        for reply in stage_calls[4:6]:
            state = json.loads(reply["content"][0]["text"])
            self.assertEqual((state["stage_number"], state["stage"]), (9, "Elevator"))
        self.assertEqual(data(6), data(11))
        self.assertEqual({k: data(6)[k] for k in expected}, expected)
        self.assertEqual(data(8), raw_pose)
        for player in data(7)["players"]:
            self.assertEqual([b["id"] for b in player["bones"]], [2, 3, 47])
        self.assertEqual(data(9)["frame_sha256"], frame_hash)
        self.assertEqual(replies[9], replies[10])
        self.assertTrue(base64.b64decode(replies[9]["content"][1]["data"]).startswith(b"\x89PNG\r\n"))
        self.assertFalse(data(12)["running"])

        # Independent US EZ00 checkpoints. At the ropes the old tracking
        # camera got the head angle wrong in run and the twist sign wrong in guard.
        for case, tick, frame, angles in (("run", 1617, 196, (704, 198, 512)),
                                          ("guard", 2289, 868, (768, 131, 133))):
            with self.subTest(case=case, tick=tick):
                replay = check_versus.mcp_replay(case, tick)
                replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in replay] +
                                 [("stop", {})])
                self.assertFalse(any(r["isError"] for r in replies))
                self.assertEqual(data(1)["frame"], frame)
                self.assertEqual(data(2)["ticks"], frame)
                koji = data(1)["players"][0]
                self.assertEqual(koji["record"], 204)
                self.assertEqual((koji["look_z"], koji["look_y"], koji["twist"]), angles)

        def sample(case, tick, bones=None):
            replay = check_versus.mcp_replay(case, tick)
            if bones is not None:
                replay[-1]["arguments"]["bones"] = bones
            calls = [(r["name"], r["arguments"]) for r in replay]
            result = client(root, cli, image, calls + [("combat", {}), ("stop", {})])
            self.assertFalse(any(r["isError"] for r in result))
            return tuple(json.loads(r["content"][0]["text"])["players"] for r in result[-3:-1])

        # The hip moves down alone for three ticks in Koji's High.
        # In the Low, only the follower changes action at the pivot.
        pose, _ = sample("clasphigh-14", 1686, [3])
        self.assertEqual(pose[1]["bones"][0]["axes"][0], [3336, -2165, 1045])
        for tick, action, wrist in ((1647, 0x6c62, [520, 1157, 34]),
                                     (1648, 0x5018, [520, 1117, 7]),
                                     (1651, 0x5018, [347, 1049, -218])):
            pose, values = sample("clasplow-14", tick, [44])
            self.assertEqual(tuple(p["action"] for p in values), (0x6c61, action))
            self.assertEqual(pose[1]["bones"][0]["origin"], wrist)
        for case, tick, action in (("pivot-last", 1656, 0x6b87), ("pivot-limit", 1658, 0x6c5f),
                                    ("pivot-late", 1658, 0x6b87), ("pivot-lowedge", 1658, 0x5067),
                                    ("pivot-finish", 1777, 0x6c46)):
            with self.subTest(case=case):
                _, values = sample(case, tick)
                self.assertEqual(values[0]["action"], action)

        # One tick of full flexion cancels both outer rows of Inoba's
        # elbow cover. The two adjacent bones still have ordinary axes.
        pose, _ = sample("elbow-4", 1614, [34, 35, 36])
        axes = {b["id"]: b["axes"] for b in pose[1]["bones"]}
        self.assertEqual(axes[35], [[0, 0, 0], [0, 0, 4103], [0, 0, 0]])
        self.assertEqual((axes[34][0][0], axes[36][0][0]), (782, -782))
        for case, tick, yaw in (("rear-3", 1611, (2653, 3072)), ("neck-3", 1611, (2913, 3072)),
                                ("rear-14", 1747, (1543, 1821)), ("koji-rear-limit", 1706, (519, 797))):
            with self.subTest(case=case, tick=tick):
                _, values = sample(case, tick)
                self.assertEqual(tuple(p["yaw"] for p in values), yaw)
        pose, _ = sample("rear-16", 1654, [2])
        self.assertEqual(pose[1]["bones"][0]["origin"], [2243, 1431, -16])

        # The shared rear, elbow and neck catches solve different wrists
        # before the two bodies separate. Keep the lead on either pad.
        for case, side, wrist38, wrist44 in (
                ("ropethrow-11", 0, [3868, 1143, -132], [3915, 1105, 125]),
                ("ropethrow-1", 1, [-3873, 1128, -220], [-3637, 1274, -635]),
                ("ropethrow-2", 1, [-3598, 1288, 377], [-3842, 1462, 682])):
            with self.subTest(case=case, side=side):
                pose, _ = sample(case, 1614, [38, 44])
                arms = {b["id"]: b["origin"] for b in pose[side]["bones"]}
                self.assertEqual((arms[38], arms[44]), (wrist38, wrist44))

        # US 3c88 and 3c8c. The fourth rear hit launches Cloud
        # with 6 HP left. The ropes take a further 5 on the next tick.
        for tick, gap, rear, life, next_move in (
                (2116, 30, 0, 50, 0), (2117, 0, 12, 38, 0x4fa8),
                (2195, 0, 34, 16, 0x4fa8), (2242, 0, 44, 6, 0x4f15),
                (2243, 1, 44, 1, 0), (2507, 0, 0, 0, 0x4f65)):
            with self.subTest(case="point-13", tick=tick):
                _, values = sample("point-13", tick)
                self.assertEqual(tuple(values[0][k] for k in
                                      ("hit_interval", "rear_damage", "hp", "next")),
                                 (gap, rear, life, next_move))

        for case in ("point-13", "point-19"):
            _, values = sample(case, 2244)
            self.assertEqual((values[0]["action"], values[0]["hp"]), (0x4fa3, 1))

        # Jo takes the held Back branch and turns out of the
        # crouch before the next Low. Her pivot faces the other player.
        for tick, move, yaw in ((1894, 0x6236, 3713), (1915, 0x624a, 1665), (1996, 0x51d5, 3713)):
            with self.subTest(case="point-9", tick=tick):
                _, values = sample("point-9", tick)
                self.assertEqual((values[1]["action"], values[1]["yaw"]), (move, yaw))

        # A stance on the Ready screen can move the hips enough
        # to change the bearing even before the players can act.
        _, values = sample("point-15", 3165)
        self.assertEqual((values[0]["yaw"], values[0]["heading"]), (3072, 3073))

        # The US running reservation at 3b80 counts to zero. The
        # alternative at 3b88 is cancelled when contact is lost.
        for case, tick, wait, wall in (
                ("finish-14", 1991, 3, 0x520e), ("finish-14", 1993, 1, 0x520e),
                ("finish-14", 1994, 0, 0), ("finish-17", 1911, 10, 0x520e),
                ("finish-17", 1912, 9, 0)):
            with self.subTest(case=case, tick=tick):
                _, values = sample(case, tick)
                run = values[0]
                self.assertEqual((run["run_key"], run["run_wait"], run["wall_move"]),
                                 (32 if wait else 0, wait, wall))
                if tick == 1991:
                    self.assertEqual((run["opening_key"], run["opening_run"]), (32, True))
                if tick == 1994:
                    self.assertEqual(run["action"], 0x520e)

        _, values = sample("chase-django", 2086)
        self.assertEqual(values[1]["hit_joint"], 1)
        _, values = sample("chase-django", 2720)
        self.assertEqual([values[0][key] for key in ("look_z", "look_y", "twist")], [52, 16, -92])

        # The visible pelvis on Dig Site starts 12 units above its
        # floor-adjusted position and settles on the second pose.
        for tick, height in ((5388, 1115), (5389, 1102)):
            poses, _ = sample("edge-dig-site", tick, [2])
            self.assertEqual(poses[0]["bones"][0]["origin"][1], height)

        # US EZ00.EXE 0x800297dc, 0x80038588, 0x80038748. Check the
        # direction of the body and the head and torso correction on
        # the first pose after a change of input, from both sides.
        for case, tick, side, action, yaw, angles in (
                ("tapdodge-14", 1508, 0, 0x50b7, 2992, (49, -158, 57)),
                ("latereverse-14", 1509, 0, 0x50b2, 2992, (55, -149, 29)),
                ("tapdodge-7", 1508, 0, 0x50b2, 2992, (60, -210, 28)),
                ("stepguard-14", 1508, 0, 0x51ea, 2944, (45, -38, -3)),
                ("walkguard-14", 1509, 0, 0x5289, 2944, (10, -27, -13)),
                ("turnguard-7", 1514, 0, 0x5e17, 4032, (-161, -245, -512)),
                ("guardroll-8", 1507, 1, 0x50bf, 1086, (60, -72, 7)),
                ("guardroll-12", 1531, 0, 0x6791, 2523, (87, -374, 0))):
            with self.subTest(case=case):
                _, players = sample(case, tick)
                body = players[side]
                self.assertEqual((body["action"], body["tick"], body["yaw"]), (action, 0, yaw))
                self.assertEqual((body["look_z"], body["look_y"], body["twist"]), angles)
                if case == "guardroll-8":
                    self.assertEqual(body["directions"], [4, 0, 0] + [4] * 4 + [0] * 15)
                    self.assertEqual(players[0]["directions"], [0] * 22)

        # Pause just before the left press. Both traces are neutral, but
        # only the shorter gap still permits the run reversal.
        for case, tick, gap, window in (("tapdodge-14", 1507, 3, 1), ("latereverse-14", 1508, 4, 0)):
            _, players = sample(case, tick)
            p1 = players[0]
            self.assertEqual(p1["input"], 0)
            self.assertEqual(p1["directions"], [0] * gap + [2] * 4 + [0] * (18 - gap))
            self.assertEqual(p1["run_window"], window)

        # A one-tick shift lets Doza start a jab that Godhand interrupts.
        # The US disc boot and the separate observer agree on both paths.
        for case, action, frame, life in (("earlyreply-2", 0x4ff5, 15, 184),
                                          ("reply-2", 0x5dcc, 0, 172)):
            with self.subTest(case=case):
                _, (doza, godhand) = sample(case, 1588)
                self.assertEqual((doza["action"], doza["tick"], doza["hp"]), (action, frame, life))
                self.assertEqual((godhand["action"], godhand["tick"]), (0x553c, 15))

        # US EZ00.EXE +3844 and +3848 count hits separately from the
        # input chain. A deferred rise can take discounted damage and
        # start a fresh counter on that same tick.
        for case, tick, side, hits, air, hp in (
                ("string-15", 1694, 0, 2, 0, 139),
                ("string-6", 1672, 1, 1, 0, 138),
                ("ultimate-15", 1698, 0, 1, 0, 157),
                ("earlyreply-1", 1618, 1, 2, 1, 152),
                ("earlyreply-19", 1679, 1, 3, 0, 119)):
            with self.subTest(case=case):
                pose, player = sample(case, tick)
                self.assertEqual((player[side]["combo_hits"], player[side]["air_hits"]), (hits, air))
                self.assertEqual(player[1-side]["hp"], hp)
                if case == "earlyreply-19":
                    self.assertEqual(pose[0]["bones"][0]["origin"], [-2206, 902, -2])

        # The two High presses reserve different attacks for the same
        # release tick. The early choice changes facing one pose later.
        for case, link in (("quickhigh-7", 0x514b), ("rollhigh-7", 0x514c)):
            with self.subTest(case=case):
                _, (doza, _) = sample(case, 1534)
                self.assertEqual((doza["chain"], doza["chain_time"]), (link, 1))
                _, (doza, _) = sample(case, 1535)
                self.assertEqual((doza["action"], doza["tick"], doza["yaw"]), (link, 0, 4039))
        _, (doza, _) = sample("quickhigh-7", 1536)
        self.assertEqual((doza["action"], doza["tick"], doza["yaw"]), (0x514c, 0, 4039))

        # P2 leaves the roll for a run. P1 tracks the new position on
        # the following tick, including a brief head correction on entry.
        _, (lee, yoko) = sample("rollrun-8", 1534)
        self.assertEqual((yoko["action"], yoko["tick"], yoko["yaw"]), (0x50c3, 0, 884))
        self.assertEqual((lee["look_z"], lee["look_y"], lee["twist"]), (203, 320, 254))
        for case, tick, action, yaw in (("quickhigh-12", 1508, 0x678d, 2822),
                                         ("stephigh-12", 1531, 0x67c6, 2524),
                                         ("steplow-11", 1551, 0x659a, 563)):
            _, (p1, _) = sample(case, tick)
            self.assertEqual((p1["action"], p1["tick"], p1["yaw"]), (action, 0, yaw))

        # A grounded catch targets Inoba's leg. Koji rewinds first
        # on both loops. The receiver displays one last pose at 168.
        pose, _ = sample("lowcast-14", 2032, [36, 38])
        arms = {bone["id"]: bone["origin"] for bone in pose[1]["bones"]}
        self.assertEqual((arms[36], arms[38]), ([141, 507, 90], [19, 272, 136]))
        for case, tick, attacker, victim, hp in (
                ("koji-rear-limit", 1706, (0x6c56, 0), (0x6c55, 0), 144),
                ("koji-rear-late", 1747, (0x6bc6, 0), (0x6bc7, 0), 144),
                ("koji-rear-high", 1747, (0x6c5f, 115), (0x6c60, 115), 144),
                ("koji-rear-high", 1751, (0x6c46, 0), (0x6c47, 0), 144),
                ("directhigh-3", 1571, (0x570c, 0), (0x570d, 0), 184),
                ("edgehigh-14", 1641, (0x502d, 0), (0x502e, 0), 184),
                ("latehigh-14", 1641, (0x5016, 0), (0x5015, 0), 184),
                ("gripsidelow-11", 1669, (0x5067, 44), (0x5069, 44), 184),
                ("gripsidelow-11", 1670, (0x5067, 45), (0x4f63, 0), 156),
                ("gripsidelow-14", 1656, (0x5063, 21), (0x5065, 21), 184),
                ("gripsidelow-14", 1657, (0x5063, 22), (0x5065, 21), 184),
                ("gripsidelow-14", 1658, (0x5063, 23), (0x4f63, 0), 156),
                ("lowcast-14", 2252, (0x6bc6, 89), (0x6bc7, 168), 107),
                ("lowcast-14", 2253, (0x6bc6, 90), (0x6bc7, 90), 106),
                ("lowcast-14", 2331, (0x6bc6, 89), (0x6bc7, 168), 103),
                ("lowcast-14", 2525, (0x6b81, 0), (0x4f01, 0), 84),
                ("koji-limit", 2023, (0x6c56, 0), (0x6c55, 0), 111),
                ("koji-expired", 2023, (0x6bbe, 29), (0x6bbf, 29), 111),
                ("koji-2083", 2084, (0x6c46, 0), (0x6c47, 0), 111),
                ("koji-2084", 2084, (0x6bc6, 0), (0x6bc7, 0), 111),
                ("koji-throw", 2129, (0x6c5a, 0), (0x6c5b, 0), 101),
                ("koji-triple", 2740, (0x6b81, 0), (0x4f01, 0), 69),
                ("spring-11", 1641, (0x5140, 38), (0x4f06, 0), 142),
                ("sweep-14", 1988, (0x6c18, 18), (0x4f01, 45), 111)):
            with self.subTest(case=case, tick=tick):
                _, (p1, p2) = sample(case, tick)
                self.assertEqual((p1["action"], p1["tick"]), attacker)
                self.assertEqual((p2["action"], p2["tick"]), victim)
                self.assertEqual(p2["hp"], hp)

        # The cord pulls Lee below the minimum height of the visible tip.
        replay = check_versus.mcp_replay("lowcast-8", 1773)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in replay[:-1]] +
                         [("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual(data(1)["players"][0]["position"], [-2641, 193, 989])
        self.assertEqual(data(2)["players"][1]["projectiles"][0]["position"], [-2641, 204, 989])

        # Yoko catches Lee mid-cast. US tick 1592 changes the root by
        # (-468,-14), but the hip stays in place until the next pose.
        replay = check_versus.mcp_replay("volleymax-3", 1592)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in replay] +
                         [("step", {"frames": 1}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        lee = data(1)["players"][0]
        self.assertEqual((lee["action"], lee["tick"]), (0x570e, 31))
        hip = data(2)["players"][0]["bones"][0]
        self.assertEqual((hip["id"], hip["origin"]), (2, [-1342, 782, 4]))
        self.assertEqual(lee["post"], [0, 0, 0])
        self.assertEqual(data(3)["players"][0]["action"], 0x5275)

        # P2 Inoba grabs P1 Koji. Check both sides of the hold, the impact
        # frame and the release. The input is the same as the SDL shortcut.
        replay = check_versus.mcp_replay("grab-4", 1561)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in replay] +
                         [("step", {"frames": 33}), ("step", {"frames": 86}),
                          ("step", {"frames": 1}), ("step", {"frames": 78}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual(data(1)["players"][1]["pressed"], 112)
        self.assertEqual([p["action"] for p in data(3)["players"]], [0x500c, 0x500b])
        self.assertEqual(data(4)["players"][0]["hp"], 184)
        self.assertEqual(data(5)["players"][0]["hp"], 149)
        self.assertEqual(data(5)["players"][1]["damage"], 35)
        self.assertEqual([p["action"] for p in data(6)["players"]], [0x6b81, 0x5281])
        self.assertFalse(data(7)["running"])

        # Circle draws a sword for Cloud and changes Jo's entire body.
        # Verify the additional button bit and the first stable equipped poses.
        for name, side, action, meter, angles in (
                ("power-10", 0, 0x6382, 200, (7, 0, 0)),
                ("power-9", 1, 0x6190, 159, (-3, -275, 0))):
            with self.subTest(case=name):
                calls = check_versus.mcp_replay(name, 1561)
                replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                                 [("step", {"frames": 59}), ("pose", {}), ("stop", {})])
                self.assertFalse(any(r["isError"] for r in replies))
                self.assertEqual(data(1)["players"][side]["pressed"], 256)
                fighter = data(3)["players"][side]
                self.assertEqual((fighter["action"], fighter["meter"], fighter["form"]), (action, meter, 1))
                self.assertEqual((fighter["equipped"], fighter["transformed"]), (side == 0, side == 1))
                self.assertEqual((fighter["look_z"], fighter["look_y"], fighter["twist"]), angles)
                self.assertIsNone(fighter["projectile"])

        # Inoba lands just as the 25-tick tumble would repeat.
        # US EZ00 ticks 1581 and 1582. Keep the directional buttons
        # through each attack so Tifa starts the running combination.
        replies = client(root, cli, image, [
            ("start", {"p1": 144, "p2": 186}),
            ("step", {"sequence": [{"frames": 97},
                                    {"frames": 16, "p1": ["right"], "p2": ["left"]},
                                    {"frames": 1, "p1": ["right", "cross"], "p2": ["left"]},
                                    {"frames": 3, "p1": ["right"], "p2": ["left"]},
                                    {"frames": 1, "p1": ["right"], "p2": ["left", "triangle"]},
                                    {"frames": 3, "p1": ["right"], "p2": ["left"]},
                                    {"frames": 5, "p2": ["left"]}, {"frames": 1},
                                    {"frames": 1, "p2": ["triangle"]}, {"frames": 50}]}),
            ("step", {"frames": 1}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(p["action"], p["tick"], p["hp"]) for p in
                          (data(1)["players"][0], data(2)["players"][0])],
                         [(0x5085, 24, 157), (0x5082, 0, 148)])

        # Han has three reserved emitters at US EZ00 tick 1661. The
        # missiles coincide at release, so checking just one masks losses.
        calls = check_versus.mcp_replay("max-1", 1630)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("combat", {}), ("step", {"frames": 31, "p2": ["circle"]}),
                          ("combat", {}), ("step", {"frames": 1, "p2": ["circle"]}),
                          ("combat", {}), ("combat", {"frames": 1}), ("combat", {}),
                          ("state", {}), ("stop", {}), ("combat", {})])
        self.assertEqual([k for k, r in enumerate(replies) if r["isError"]], [8, 12])
        charging = data(3)["players"][1]
        self.assertTrue(charging["charging"])
        self.assertEqual(charging["power_ticks"], 48)
        self.assertEqual(charging["projectiles"], [])
        self.assertEqual([s["launched"] for s in data(5)["players"][1]["projectiles"]], [False]*3)
        self.assertEqual(data(7), data(9))
        self.assertEqual(data(6), data(10))
        self.assertEqual(data(7)["ticks"], data(6)["frame"])
        han = data(7)["players"][1]
        self.assertFalse(han["charging"])
        self.assertEqual(han["power_ticks"], data(7)["power_limit"])
        self.assertEqual([(s["slot"], s["age"], s["launched"], s["position"]) for s in han["projectiles"]],
                         [(slot, 1, True, [695, 1114, -41]) for slot in range(3)])
        self.assertEqual(data(6)["players"][1]["projectile"]["position"], han["projectiles"][0]["position"])

        # A low release sends three stars out from the same point.
        # One stays on the floor while the others rebound.
        calls = check_versus.mcp_replay("drivelow-16", 1598)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("combat", {}), ("step", {"frames": 12, "p1": ["circle"]}),
                          ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(s["aim"], s["launched"], s["position"])
                          for s in data(3)["players"][0]["projectiles"]],
                         [("low", True, [306, 1185, -143])]*3)
        self.assertEqual(sorted(s["position"] for s in data(5)["players"][0]["projectiles"]),
                         [[2325, 204, -17], [2570, 352, 277], [2793, 453, -419]])

        # Cancelling Lee's charge switches the contact mode before the
        # staff disappears, which lets it push the other fighter away.
        calls = check_versus.mcp_replay("driveguard-3", 1586)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("combat", {}), ("step", {"frames": 6, "p1": ["circle", "r2"]}),
                          ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(p["weapon"], p["weapon_mode"], p["cast_pending"]) for p in
                          (data(3)["players"][0], data(5)["players"][0])],
                         [(True, 0, 0x5745), (True, 1, 0)])

        # US EZ00 0x8008c3b8. At tick 1785 all three of Godhand's
        # mines are live. Guard selects one, then the others chain.
        calls = check_versus.mcp_replay("forwardpower-2", 1566)
        repeat = [{"frames": 69}, {"frames": 6, "p2": ["left", "circle"]}]
        sequence = repeat*2 + [{"frames": 69}]
        lead = [(r["name"], r["arguments"]) for r in calls] + [("step", {"sequence": sequence})]
        replies = client(root, cli, image, lead +
                         [("combat", {}), ("step", {"frames": 1, "p2": ["r2"]}),
                          ("combat", {}), ("step", {"frames": 1, "p2": ["r2"]}),
                          ("combat", {}), ("step", {"frames": 7}), ("combat", {}),
                          ("step", {"frames": 1}), ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        samples = [data(i)["players"] for i in (4, 6, 8, 10, 12)]
        mines = [[s["position"] for s in p["projectiles"] if s["mode"] == "mine" and s["launched"]]
                 for _, p in samples]
        self.assertEqual(mines[0], [[412, 30, 317], [414, 30, 316], [416, 30, 315]])
        self.assertEqual(mines[1:], [mines[0][1:]]*3 + [[]])
        self.assertEqual([[p["hp"] for p in pair] for pair in samples], [[184]*2]*2 + [[174]*2]*3)

        # With the same three mines live, moving Power starts the
        # normal charge instead of trying to plant a fourth.
        replies = client(root, cli, image, lead +
                         [("step", {"frames": 1, "p2": ["left", "circle"]}),
                          ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        player = data(5)["players"][1]
        self.assertEqual((player["action"], player["meter"], len(player["projectiles"])), (0x5518, 103, 3))

        # Keep Yoko's charges through their last live tick. One explodes
        # early, while the two others are still bouncing after tick 1684.
        calls = check_versus.mcp_replay("shortair-8", 1588)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("combat", {}), ("step", {"frames": 1}), ("combat", {}),
                          ("step", {"frames": 96}), ("combat", {}),
                          ("step", {"frames": 222}), ("combat", {}),
                          ("step", {"frames": 1}), ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        charges = [data(i)["players"][1]["projectiles"] for i in (3, 5, 7, 9, 11)]
        self.assertEqual([s["launched"] for s in charges[0]], [False]*3)
        self.assertEqual([s["launched"] for s in charges[1]], [True]*3)
        self.assertEqual([sorted(s["position"] for s in shots) for shots in charges[2:]],
                         [[[1592, 123, -521], [3477, 118, 950]],
                          [[-870, 106, 2326], [1090, 116, -1515]], []])

        # US EZ00 0x8002e3b4. Retracting the cord pauses the fractional
        # drain. Yoko spends a unit as soon as the second throw goes live.
        calls = check_versus.mcp_replay("moveagain-8", 1677)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("combat", {}), ("step", {"frames": 1}), ("combat", {}),
                          ("step", {"frames": 1}), ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(p["meter"], p["drain_phase"]) for p in
                          (data(i)["players"][1] for i in (3, 5, 7))],
                         [(146, 2), (146, 3), (145, 0)])

        # Inoba catches Koji a second time. At tick 1938 the victim
        # moves independently of the hold. Landing at 1967 takes 20 HP.
        # The stun delays the ordinary floor action until tick 2031.
        calls = check_versus.mcp_replay("stackguard-4", 1937)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("step", {"frames": 1}), ("step", {"frames": 28}),
                          ("step", {"frames": 1}), ("step", {"frames": 16}), ("combat", {}),
                          ("step", {"frames": 47}), ("combat", {}), ("step", {"frames": 1}),
                          ("combat", {}), ("step", {"frames": 195}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(p["position"], p["hp"]) for p in
                          (data(i)["players"][0] for i in (3, 4, 5))],
                         [([-679, 2074, 481], 104), ([-679, 220, 3197], 104), ([-679, 133, 3294], 84)])
        self.assertEqual([(p["action"], p["tick"], p["floor_lock"]) for p in
                          (data(i)["players"][0] for i in (7, 9, 11))],
                         [(0x4f02, 0, 48), (0x4f02, 47, 1), (0x4f02, 0, 0)])
        self.assertEqual(data(12)["players"][0]["action"], 0x4f03)

        # The same held buttons produce a Heavy on the last opening
        # tick, or a planned follow-up when the Low is one tick later.
        for name, action, pressed, link, wait in (
                ("foldhl2-3", 0x572a, 0, 0, 0), ("foldhl3-3", 0x5735, 32, 0x575b, 11)):
            with self.subTest(case=name):
                calls = check_versus.mcp_replay(name, 1564)
                replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                                 [("combat", {}), ("step", {"frames": 11}), ("combat", {}), ("stop", {})])
                self.assertFalse(any(r["isError"] for r in replies))
                p = data(3)["players"][0]
                self.assertEqual((p["input"], p["pressed"], p["action"], p["chain"], p["chain_time"]),
                                 (48, pressed, action, link, wait))
                self.assertEqual(data(5)["players"][0]["action"], link or action)

        # Lee falls back to standing Heavy on release. The move samples
        # distance before closing, so its far hit has 20 damage, not 25.
        calls = check_versus.mcp_replay("slipm1-3", 1513)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("combat", {}), ("step", {"frames": 1, "p1": ["triangle", "cross"]}),
                          ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(p["action"], p["damage"], p["opening_key"], p["opening_time"],
                           p["opening_run"]) for p in (data(3)["players"][0], data(5)["players"][0])],
                         [(0x5759, 30, 48, 2, True), (0x572a, 20, 0, 0, False)])

        # Running into a delayed Heavy, Inoba is airborne when Tifa
        # interrupts him (US EZ00 tick 1533). Landing costs another 9.
        sequence = [{"frames": 97}, {"frames": 16, "p1": ["right"], "p2": ["left"]},
                    {"frames": 1, "p1": ["right", "cross"], "p2": ["left"]},
                    {"frames": 3, "p1": ["triangle"], "p2": ["left"]},
                    {"frames": 1, "p1": ["triangle"], "p2": ["left", "triangle"]},
                    {"frames": 2, "p1": ["triangle"], "p2": ["triangle"]},
                    {"frames": 4, "p2": ["triangle"]}, {"frames": 6}]
        replies = client(root, cli, image, [("start", {"p1": 144, "p2": 186}),
                         ("step", {"sequence": sequence}), ("combat", {}),
                         ("step", {"frames": 1}), ("combat", {}),
                         ("step", {"frames": 76}), ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(p["action"], p["tick"], p["hp"])
                          for p in (data(i)["players"][0] for i in (2, 4, 6))],
                         [(0x592a, 15, 175), (0x4f10, 0, 175), (0x4f02, 30, 166)])

        # A hit is consumed during Jo's transformation, even before
        # the alternate mesh appears. A simultaneous grab also fails.
        for key in (["triangle"], ["r2", "triangle", "cross"]):
            with self.subTest(interruption=key):
                calls = check_versus.mcp_replay("power-9", 1560)
                replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                                 [("step", {"frames": 5, "p1": key, "p2": ["circle"]}),
                                  ("step", {"frames": 5}), ("combat", {}), ("step", {"frames": 1}),
                                  ("step", {"frames": 33}), ("combat", {}), ("stop", {})])
                self.assertFalse(any(r["isError"] for r in replies))
                before = data(5)["players"]
                self.assertTrue(before[1]["hit_protected"])
                self.assertEqual([p["hp"] for p in before], [184, 184])
                self.assertEqual([p["hp"] for p in data(6)["players"]], [169, 184])
                self.assertFalse(data(8)["players"][1]["hit_protected"])
                self.assertEqual(data(8)["players"][1]["action"], 0x6190)

        # Jo reaches a full stride before the release. The longer
        # stop clip lasts 40 ticks, with a 16-tick blend at each end.
        calls = check_versus.mcp_replay("power-9", 1620)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("step", {"frames": 27, "p2": ["left"]}), ("step", {"frames": 26}),
                          ("step", {"frames": 40}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(p["action"], p["position"], p["meter"]) for p in
                          (data(i)["players"][1] for i in (4, 5))],
                         [(0x61b1, [-1925, 774, -577], 142), (0x6190, [-3720, 516, -577], 128)])

        # Start of Jo's second full stride, and the first turn of a
        # backward run. Both use the new clip even on a repeated ID.
        for direction, frames, action, position, yaw in (
                ("left", 53, 0x6181, [-1920, 774, -577], 1024),
                ("right", 1, 0x6197, [1258, 544, -63], 1658)):
            with self.subTest(wolf=direction):
                replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                                 [("step", {"frames": frames, "p2": [direction]}), ("stop", {})])
                self.assertFalse(any(r["isError"] for r in replies))
                player = data(3)["players"][1]
                self.assertEqual((player["action"], player["position"], player["yaw"]),
                                 (action, position, yaw))

        # Release before the first backward stride, then check the
        # short brake. US tick 1652 is the first pose of 0x61d0.
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("step", {"frames": 5, "p2": ["right"]}), ("step", {"frames": 27}),
                          ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        player = data(4)["players"][1]
        self.assertEqual((player["action"], player["position"], player["yaw"]),
                         (0x61d0, [2026, 544, 191], 1024))

        # US 0x6196 reverts the wolf at tick 1672 without another
        # Power debit. The two landings skip different numbers of poses.
        for hold, change, landing in ((5, [-225, 1973, -385], [-1470, 1058, -414]),
                                      (18, [-247, 2607, -390], [-867, 984, -1577])):
            with self.subTest(wolf_jump=hold):
                sequence = [{"frames": 28, "p2": ["left"]},
                            {"frames": hold, "p2": ["left", "r2", "circle"]},
                            {"frames": 20 - hold, "p2": ["left"]},
                            {"frames": 3, "p2": ["left", "circle"]}]
                replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                                 [("step", {"sequence": sequence}),
                                  ("step", {"frames": 1, "p2": ["left", "circle"]}),
                                  ("step", {"sequence": [{"frames": 1, "p2": ["left", "circle"]},
                                                         {"frames": 19, "p2": ["left"]},
                                                         {"frames": 22}]}), ("stop", {})])
                self.assertFalse(any(r["isError"] for r in replies))
                players = [data(i)["players"][1] for i in (3, 4, 5)]
                self.assertEqual([(p["action"], p["transformed"], p["meter"]) for p in players],
                                 [(0x6196, True, 142), (0x6196, False, 142), (0x6196, False, 142)])
                self.assertEqual([p["position"] for p in players[1:]], [change, landing])

        # The Dome camera tilts as Clair reaches the side. With Jo behind
        # her, the eye governs exactly when the torso starts to turn.
        calls = check_versus.mcp_replay("pacediag-15", 1758)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("combat", {}), ("step", {"frames": 1}), ("combat", {}),
                          ("step", {"frames": 1}), ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual(data(3)["focus"], {"eye": [3600, 3952, 2780], "pitch": -439, "yaw": 0})
        self.assertEqual([(p["heading"], p["yaw"], p["look_y"], p["twist"]) for p in
                          (data(i)["players"][0] for i in (3, 5, 7))],
                         [(2065, 3584, 268, -512), (2066, 3584, 273, -512), (2067, 3584, 283, -484)])

        # A second hit at zero lift sends Sasuke straight down.
        # US EZ00 ticks 1659, 1666, 1679 and 1709 include the floor turn.
        sequence = [{"frames": 127}, {"frames": 7, "p1": ["right"]},
                    {"frames": 2, "p1": ["right", "r2", "cross"]},
                    {"frames": 2, "p1": ["r2", "cross"]}, {"frames": 43},
                    {"frames": 10, "p1": ["triangle"]}, {"frames": 18},
                    {"frames": 5, "p2": ["left"]}, {"frames": 4, "p1": ["triangle"], "p2": ["left"]},
                    {"frames": 15, "p1": ["triangle"]}]
        replies = client(root, cli, image, [("start", {"p1": 216, "p2": 156}),
                         ("step", {"sequence": sequence}), ("step", {"frames": 7}),
                         ("step", {"frames": 13}), ("step", {"frames": 30}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(p["action"], p["hp"], p["position"][1], p["yaw"]) for p in
                          (data(i)["players"][1] for i in (1, 2, 3, 4))],
                         [(0x507d, 142, 2235, 1024), (0x5086, 142, 1939, 1024),
                          (0x4f05, 136, 126, 3072), (0x4f02, 136, 131, 3072)])

        # Django queues a power follow-up one tick before switching clips.
        calls = check_versus.mcp_replay("holdpower-12", 1581)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("combat", {}), ("step", {"frames": 1}), ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual([(p["action"], p["chain"], p["chain_time"]) for p in
                          (data(3)["players"][0], data(5)["players"][0])],
                         [(0x679b, 0x67c8, 1), (0x67c8, 0, 0)])

        # The free end of Yoko's cord reaches the wall before its trailing
        # contact sample. The match report and combat tool follow the tip.
        calls = check_versus.mcp_replay("drivestep-8", 1628)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("combat", {}), ("step", {"frames": 1}), ("combat", {}),
                          ("step", {"frames": 1}), ("combat", {}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        for state, i, point, returning in ((1, 3, [675, 204, -3931], False),
                                           (4, 5, [654, 229, -4028], True),
                                           (6, 7, [715, 458, -4028], True)):
            tip = data(i)["players"][1]["projectiles"][0]
            self.assertEqual((tip["position"], tip["returning"]), (point, returning))
            self.assertEqual(data(state)["players"][1]["projectile"]["position"], point)

        # The yo-yo has connected, but has not finished retracting.
        calls = check_versus.mcp_replay("power-8", 1590)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in calls] +
                         [("step", {"frames": 8}), ("stop", {})])
        self.assertFalse(any(r["isError"] for r in replies))
        self.assertEqual(data(1)["players"][0]["hp"], 180)
        self.assertTrue(data(1)["players"][1]["projectile"]["caught"])
        self.assertIsNone(data(3)["players"][1]["projectile"])

        # A specific half-turn that used to twist the upper body the wrong way.
        # US EZ00 observer ticks 2516 and 2533, including the turn into the kick.
        replay = check_versus.mcp_replay("django-guard", 2516)
        replies = client(root, cli, image, [(r["name"], r["arguments"]) for r in replay] +
                         [("step", {"frames": 17}), ("stop", {})])
        self.assertEqual(data(1)["frame"], 1113)
        self.assertEqual(data(2)["ticks"], 1113)
        for index, expected_pose in ((1, (0x51d6, 0, 3072, -224, 301, -448)),
                                     (3, (0x6b85, 2, 809, -20, 34, 0))):
            p = data(index)["players"][0]
            self.assertEqual(tuple(p[k] for k in ("action", "tick", "yaw", "look_z", "look_y", "twist")),
                             expected_pose)
        self.assertFalse(data(4)["running"])


if __name__ == "__main__":
    unittest.main()
