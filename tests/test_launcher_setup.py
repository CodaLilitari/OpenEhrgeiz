"""Offline launcher tests with synthetic sectors and stand-ins for native processes."""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

from test_launcher_disc import ROOT, make_disc

sys.path.insert(0, str(ROOT / "tools"))
import build_headless  # noqa: E402
import setup_game as setup  # noqa: E402

psxruns = build_headless.runner_tools()


class WindowsSetup(unittest.TestCase):
    """The setup of the Windows package. LinuxSetup below runs the same tests on the other one's."""
    HOST = {"WINDOWS": True, "SDL": "SDL3.dll"}
    DATA = "LOCALAPPDATA"

    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.app = Path(temp.name) / "app"
        self.source, self.manifest = make_disc(Path(temp.name) / "disc")
        self.home = Path(temp.name) / "Joué local" / setup.PROJECT / "us"
        self.game = self.home / "game"
        engine = self.app / "engine"
        engine.mkdir(parents=True)
        (engine / self.HOST["SDL"]).write_bytes(b"test library")
        (self.app / "data").mkdir()
        (self.app / "data/disc-us.json").write_text(json.dumps(self.manifest))
        (self.app / "version.txt").write_text("1")
        self.built = []
        for patch in (
            mock.patch.dict(os.environ, {self.DATA: str(self.home.parents[1])}),
            mock.patch.multiple(setup.psxhost, **self.HOST),
            mock.patch.multiple(setup, APP=self.app, ENGINE=engine, say=mock.Mock()),
            mock.patch.object(setup, "compile_target", self.compile_fixture),
            mock.patch.object(setup, "invoke", self.run_fixture),
        ):
            patch.start()
            self.addCleanup(patch.stop)

    def compile_fixture(self, target, disc, manifest):
        self.built.append(target)
        self.assertEqual(disc.name, setup.DISC)
        self.assertTrue((disc.parent / setup.executable(manifest, target)).is_file())
        (disc.parent / setup.player(target)).write_bytes(target.encode("ascii"))

    def run_fixture(self, cmd, directory, env, stage, *, expected):
        self.assertTrue(all(str(arg).isascii() for arg in cmd[1:]))
        self.assertEqual(cmd[cmd.index("--disc") + 1], setup.DISC)
        self.assertEqual(env["SDL_VIDEO_DRIVER"], "dummy")
        self.assertNotIn("--mute", cmd)
        self.assertEqual((directory / cmd[cmd.index("--input") + 1]).read_bytes(), b"")
        report = directory / cmd[cmd.index("--report") + 1]
        self.assertFalse(report.exists())
        if expected == 7:
            (directory / cmd[cmd.index("--vram-out") + 1]).write_bytes(bytes(1024**2))
            report.write_text("stop: exec requested at 80010000\nvirtual time: 10 cycles, 0 frames\n")
            return "exec: cdrom:\\TOP00.EXE;1 (stack 801ff000+ff0)\n"
        if "--vram-in" in cmd:
            self.assertEqual(cmd[1], "TOP00.EXE")
            self.assertEqual(cmd[cmd.index("--stack") + 1], "0x801ffff0")
            self.assertEqual((directory / cmd[cmd.index("--vram-in") + 1]).stat().st_size, 1024**2)
        self.assertEqual(expected, 6)
        frames = cmd[cmd.index("--frames") + 1]
        report.write_text("stop: budget used up at 80010000\n"
                          f"virtual time: 999 cycles, {frames} frames\n"
                          "CD-ROM: 2 sectors read, 1 XA audio sectors played (direct disc)\n"
                          "MDEC: 1 macroblocks decoded\nSPU: 32 samples mixed, 0 voices keyed on\n")
        (directory / cmd[cmd.index("--frame") + 1]).write_bytes(b"P6\n1 1\n255\nabc")

    def install(self):
        self.assertEqual(setup.main(["--disc", str(self.source), "--setup-only"]), 0)
        self.assertTrue((self.game / "ready.json").is_file())

    def test_fresh_cache_update_and_save_preservation(self):
        self.assertEqual(setup.main([]), 10)
        originals = {p: p.read_bytes() for p in self.source.parent.iterdir()}
        self.install()
        self.assertEqual(setup.main(["--smoke-test"]), 0)
        self.assertEqual(self.built, list(setup.TARGETS))
        for name in ("save.mcd", "save2.mcd"):
            (self.home / name).write_bytes(b"saved")
        (self.game / "extra.txt").write_text("user")
        (self.app / "version.txt").write_text("2")
        self.assertEqual(setup.main(["--setup-only"]), 0)
        self.assertEqual(self.built, list(setup.TARGETS) * 2)
        self.assertTrue(setup.cached(self.game, self.manifest, "2"))
        for name in ("save.mcd", "save2.mcd"):
            self.assertEqual((self.home / name).read_bytes(), b"saved")
        self.assertEqual([p.read_text() for p in self.home.glob("preserved-*/game/extra.txt")], ["user"])
        self.assertEqual(originals, {p: p.read_bytes() for p in originals})

    def test_corruption_and_failed_setup(self):
        self.install()
        marker = (self.game / "ready.json").read_bytes()
        for name in (setup.MEDIA[-1], setup.player(setup.TARGETS[-1]), self.HOST["SDL"]):
            path = self.game / name
            original = path.read_bytes()
            path.write_bytes(bytes([original[0] ^ 1]) + original[1:])
            self.assertFalse(setup.cached(self.game, self.manifest, "1"), name)
            path.write_bytes(original)
        with mock.patch.object(setup, "invoke", side_effect=RuntimeError("failed probe")):
            with self.assertRaisesRegex(RuntimeError, "failed probe"):
                self.install()
        self.assertEqual((self.game / "ready.json").read_bytes(), marker)
        self.assertTrue(setup.cached(self.game, self.manifest, "1"))

    def test_too_little_space_stops_an_update_before_it_starts(self):
        self.install()
        marker = (self.game / "ready.json").read_bytes()
        disc = self.manifest["image"]["bytes"] + sum(track["bytes"] for track in self.manifest.get("audio", []))
        for free, words in ((5_000_000, "Setup needs 55 MB of space on .* but only 5 MB are free"), (disc + setup.BUILD - 1, "Setup needs")):
            with mock.patch.object(setup.shutil, "disk_usage", return_value=mock.Mock(free=free)):
                with self.assertRaisesRegex(ValueError, words):
                    self.install()
        self.assertEqual((self.game / "ready.json").read_bytes(), marker)
        self.assertEqual([p.name for p in self.home.iterdir()], ["game"])
        self.assertEqual(self.built, list(setup.TARGETS))

    def test_recover_interrupted_update_and_check_pinned_movie(self):
        self.install()
        self.game.rename(self.home / "previous")
        expected = {"cycles": 999, "xa_played": 1, "samples_mixed": 32,
                    "frame_sha256": hashlib.sha256(b"P6\n1 1\n255\nabc").hexdigest()}
        case = {"name": setup.MOVIE, "frames": 8, "target": "top00", "expected": expected}
        runs = self.app / "data/runs-us.json"
        runs.write_text(json.dumps({"cases": [case]}))
        self.assertEqual(setup.main(["--verify-reference"]), 0)
        self.assertTrue(self.game.is_dir())
        expected["xa_played"] = 2
        runs.write_text(json.dumps({"cases": [case]}))
        with self.assertRaisesRegex(RuntimeError, "xa_played"):
            setup.main(["--verify-reference"])

    def test_offline_controls_and_online_isolation(self):
        classic = setup.controls(setup.parse_args([]))
        self.assertIn("--stick-dpad", classic)
        self.assertIn("../save.mcd", classic)
        self.assertNotIn("--p2", classic)
        self.assertIn("--p2", setup.controls(setup.parse_args(["--mode", "two"])))
        mixed = setup.controls(setup.parse_args(["--mode", "mixed", "--kb-layout", "wasd", "--no-stick-dpad"]))
        self.assertEqual(mixed[mixed.index("--gamepad-port") + 1], "2")
        self.assertIn("wasd", mixed)
        self.assertNotIn("--stick-dpad", mixed)
        relay = ["--relay", "example.invalid:7847", "--room", "123", "--relay-host", "--input-delay", "3"]
        online = setup.controls(setup.parse_args(relay))
        for arg in relay:
            self.assertIn(arg, online)
        self.assertNotIn("--card", online)
        with mock.patch("sys.stderr"), self.assertRaises(SystemExit):
            setup.parse_args(["--mode", "mixed", "--host", "7845"])

    def test_the_fighter_alone_starts_from_the_title_settings(self):
        self.install()
        settings = bytes(range(256)) * 4096

        def title(cmd, directory, env, stage, *, expected):
            self.assertEqual((directory, expected, env["SDL_VIDEO_DRIVER"]), (self.game, 6, "dummy"))
            self.assertEqual(cmd[:2], [self.game / setup.player("top00"), "TOP00.EXE"])
            self.assertTrue(all(str(arg).isascii() for arg in cmd[1:]))
            self.assertEqual(cmd[cmd.index("--stack") + 1], "0x801ffff0")
            self.assertNotIn("--host", cmd)
            (directory / cmd[cmd.index("--vram-out") + 1]).write_bytes(settings)

        def match(cmd, cwd, **kwargs):
            self.assertEqual(cmd[1], "EZ00.EXE")
            self.assertEqual(cmd[cmd.index("--host") + 1], "7845")
            self.assertEqual((cwd / cmd[cmd.index("--vram-in") + 1]).read_bytes(), settings)
            return subprocess.CompletedProcess(cmd, 0)

        with (mock.patch.object(setup, "invoke", side_effect=title) as invoke,
              mock.patch.object(subprocess, "run", side_effect=match) as run):
            self.assertEqual(setup.main(["--host", "7845"]), 0)
            self.assertEqual((invoke.call_count, run.call_count), (1, 1))
            # A session of the MCP adapter runs in a folder of its own next to the game.
            agent = self.home / "local-agent-1"
            agent.mkdir()
            self.assertEqual(setup.start_options(self.game, self.manifest, "rpg00", agent), [])
            self.assertEqual(setup.start_options(self.game, self.manifest, "ez00", agent), ["--vram-in", "title.bin"])
            self.assertEqual((agent / "title.bin").read_bytes(), settings)
            settings = settings[:-1]
            with self.assertRaisesRegex(RuntimeError, "settings"):
                setup.main(["--host", "7845"])
            self.assertEqual(run.call_count, 1)

    def test_live_chain_carries_controls_and_checks_vram(self):
        self.install()
        seen = []

        def run(cmd, cwd, **kwargs):
            seen.append(cmd[1])
            self.assertEqual(cmd[cmd.index("--gamepad-port") + 1], "2")
            self.assertIn("--stick-dpad", cmd)
            self.assertNotIn("--mute", cmd)
            snapshot = cwd / cmd[cmd.index("--vram-out") + 1]
            self.assertFalse(snapshot.exists())
            if len(seen) > 1:
                src = cwd / cmd[cmd.index("--vram-in") + 1]
                self.assertEqual(src.read_bytes(), bytes([len(seen) - 1]) * 1024**2)
            if len(seen) == 3:
                return subprocess.CompletedProcess(cmd, 0)
            target = ("TOP00.EXE", "EZ00.EXE")[len(seen) - 1]
            snapshot.write_bytes(bytes([len(seen)]) * 1024**2)
            return subprocess.CompletedProcess(cmd, 7, f"exec: cdrom:\\{target};1 (stack 801ffff0+0)\n")

        with mock.patch.object(subprocess, "run", side_effect=run):
            self.assertEqual(setup.main(["--mode", "mixed"]), 0)
        self.assertEqual(seen, ["SLUS_008.09", "TOP00.EXE", "EZ00.EXE"])
        with self.assertRaisesRegex(RuntimeError, "VRAM"):
            setup.handoff("exec: TOP00.EXE (stack 801ffff0+0)", self.source)
        with self.assertRaisesRegex(RuntimeError, "unknown"):
            setup.handoff("exec: OTHER.EXE (stack 801ffff0+0)", self.source)


class LinuxSetup(WindowsSetup):
    HOST = {"WINDOWS": False, "SDL": "libSDL3.so.0"}
    DATA = "XDG_DATA_HOME"

    def test_the_programs_have_no_suffix(self):
        self.install()
        self.assertTrue({setup.player(target) for target in setup.TARGETS} <= {p.name for p in self.game.iterdir()})
        self.assertFalse([p.name for p in self.game.iterdir() if p.suffix in (".exe", ".dll")])    # EZ00.EXE is the disc's


if __name__ == "__main__":
    unittest.main()
