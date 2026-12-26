"""Portable solver and offline viewer. All default inputs are synthetic."""
from __future__ import annotations

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_headless  # noqa: E402
import build_viewer  # noqa: E402

CC = build_headless.find_cc()
EXE = ".exe" if os.name == "nt" else ""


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

    def test_standalone_cli_without_sdl_or_translator(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            subprocess.run([sys.executable, "-B", ROOT / "tools/build_viewer.py",
                            "--headless", "--cc", CC, "--out", root], check=True, timeout=180, cwd=root)
            cli = root / ("ehrgeiz-fighter-cli" + EXE)

            def run(*args):
                return subprocess.run([cli, *args], cwd=root, capture_output=True, timeout=60)

            self.assertIn(b"--sequence", run("--help").stdout)
            self.assertIn(b"Native Versus", run("--versus", "--help").stdout)
            for args in (("--width", "1019"), ("--p1", "0"), ("--p2", "145"), ("--wins", "0"),
                         ("--frames", "-2"), ("--frames", "90000"), ("--input", "missing"),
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
                match = run("--versus", image, "--check")
                self.assertEqual(match.returncode, 0, match.stderr)
                self.assertIn(b"costume pairings", match.stdout)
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


if __name__ == "__main__":
    unittest.main()
