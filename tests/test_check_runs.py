"""The boot case hands off before the usual frame budget."""
import io
import json
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stderr, redirect_stdout
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import check_runs  # noqa: E402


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
