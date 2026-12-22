"""The boot case hands off before the usual frame budget, and the fighter's cases start from the title's settings."""
import io
import json
import os
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import check_runs  # noqa: E402


class TitleSettings(unittest.TestCase):
    def test_only_the_fighter_starts_from_them(self):
        cases = {c["target"]: c for c in json.loads(check_runs.MANIFEST.read_bytes())["cases"]}
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "data").mkdir()
            (root / "data/disc-us.json").write_bytes((ROOT / "data/disc-us.json").read_bytes())
            manifest = root / "data/runs-us.json"
            for exe in ("TOP00.EXE", "EZ00.EXE", "RPG00.EXE"):
                (root / exe).touch()
            for target, builds, extra in (("ez00", ["top00", "ez00"], ["--vram-in", "title.bin"]),
                                          ("rpg00", ["rpg00"], [])):
                with (self.subTest(target=target), patch.object(check_runs, "ROOT", root),
                      patch.object(check_runs, "MANIFEST", manifest),
                      patch.object(subprocess, "run", return_value=Mock(returncode=0)) as build,
                      patch.object(check_runs.launch, "title_state", return_value=Path("title.bin")) as title,
                      patch.object(check_runs.psxruns, "check_cases", return_value=0) as check):
                    manifest.write_text(json.dumps({"disable_devices": ["gpu", "spu"], "cases": [cases[target]] * 2}))
                    self.assertEqual(check_runs.main(["--exes", str(root), "--disc", "test.bin"]), 0)
                    self.assertEqual([c.args[0][c.args[0].index("--target") + 1] for c in build.call_args_list], builds)
                    commands = [command for _, command in check.call_args.args[2]]
                    self.assertEqual(len(commands), 2)
                    for command in commands:
                        at = command.index("--disable-device")
                        self.assertEqual(command[at:], ["--disable-device", "gpu,spu", *extra])
                    self.assertEqual(title.call_count, bool(extra))


class BootCheck(unittest.TestCase):
    def test_require_the_expected_handoff_even_on_update(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "data").mkdir()
            (root / "SLUS_008.09").touch()
            (root / "data/disc-us.json").write_bytes((ROOT / "data/disc-us.json").read_bytes())
            manifest = root / "data/runs-us.json"
            manifest.write_bytes(check_runs.MANIFEST.read_bytes())
            args = ["--exes", str(root), "--disc", "test.bin", "--case", "boot-exec"]

            def runner(command, **kwargs):
                if command[0] == sys.executable:
                    self.assertIn("boot", command)
                    return subprocess.CompletedProcess(command, 0)
                report = Path(command[command.index("--report") + 1])
                report.write_text("stop: exec requested at 80010000\n"
                                  f"exec: cdrom:\\{exe};1 (stack 801ffff0+0)\n"
                                  "virtual time: 15891 cycles, 0 frames\n"
                                  "CD-ROM: 0 sectors read, 0 XA audio sectors played; commands:\n"
                                  "MDEC: 0 macroblocks decoded\nSPU: 0 samples mixed, 0 voices keyed on\n")
                Path(command[command.index("--frame") + 1]).write_bytes(b"P6\n1 1\n255\nabc")
                return subprocess.CompletedProcess(command, 7, "", "")

            with (patch.object(check_runs, "ROOT", root), patch.object(check_runs, "MANIFEST", manifest),
                  patch.object(subprocess, "run", side_effect=runner),
                  redirect_stdout(io.StringIO()), redirect_stderr(io.StringIO())):
                exe = "TOP00.EXE"
                self.assertEqual(check_runs.main(args + ["--update"]), 0)
                self.assertEqual(check_runs.main(args), 0)
                saved = manifest.read_bytes()
                self.assertEqual(json.loads(saved)["cases"][1:], json.loads(
                    (ROOT / "data/runs-us.json").read_bytes())["cases"][1:])
                exe = "WRONG.EXE"
                self.assertEqual(check_runs.main(args + ["--update"]), 1)
                self.assertEqual(manifest.read_bytes(), saved)


class Installed(unittest.TestCase):
    """--installed: the same cases, on the players that the launcher built."""

    def setUp(self):
        sys.path.insert(0, str(ROOT / "launcher"))
        import setup_game
        self.setup = setup_game
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.addCleanup(os.chdir, os.getcwd())
        self.home = Path(folder.name)
        for change in (patch.object(setup_game, "home", lambda: self.home), patch.dict(os.environ),
                       patch("sys.stdout", io.StringIO())):
            change.start()
            self.addCleanup(change.stop)

    def test_every_case_runs_in_the_installed_folder(self):
        (self.home / "game").mkdir()
        (self.home / "game/ready.json").write_text("{}")
        with patch.object(check_runs.psxruns, "check_cases", return_value=0) as check, \
                patch.object(self.setup, "title_state") as title, patch.object(self.setup, "check_player") as start:
            self.assertEqual(check_runs.main(["--installed"]), 0)
        manifest = json.loads(check_runs.MANIFEST.read_text(encoding="utf-8"))
        runs = check.call_args.args[2]
        start.assert_called_once()                              # stands in for the first case, the boot program
        self.assertEqual(manifest["cases"].pop(0)["target"], "boot")
        self.assertEqual([case["name"] for case, _ in runs], [case["name"] for case in manifest["cases"]])
        self.assertEqual(Path.cwd().resolve(), (self.home / "game").resolve())
        self.assertEqual(os.environ["SDL_AUDIO_DRIVER"], "dummy")
        for (case, command), recorded in zip(runs, manifest["cases"]):
            with self.subTest(case["name"]):
                self.assertEqual(Path(command[0]).parent, self.home / "game")
                self.assertIn("--unthrottled", command)
                self.assertIn("--input", command)               # never the keyboard or a gamepad
                self.assertFalse(case["sound"])
                self.assertEqual(case["expected"], {k: v for k, v in recorded["expected"].items() if k != "sound_sha256"})
                self.assertEqual("--vram-in" in command, case["target"] == "ez00")
        title.assert_called_once()
        self.assertFalse(check.call_args.kwargs["update"])

    def test_it_needs_an_installed_game_and_no_other_option(self):
        with self.assertRaisesRegex(SystemExit, "no installed game"):
            check_runs.main(["--installed"])
        for wrong in ([], ["--installed", "--update"], ["--installed", "--disc", "x"], ["--disc", "x"]):
            with self.subTest(wrong), redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as stop:
                check_runs.main(wrong)
            self.assertEqual(stop.exception.code, 2)
