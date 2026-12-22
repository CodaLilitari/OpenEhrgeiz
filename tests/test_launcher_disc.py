"""Synthetic raw sectors only. These checks do not read any commercial game."""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "launcher"), str(ROOT / "tools")]
import build_headless  # noqa: E402
sys.path.insert(0, str(build_headless.toolkit() / "tools"))
import disc_setup  # noqa: E402


def sector(block: bytes) -> bytes:
    raw = bytearray(2352)
    raw[:12] = b"\x00" + b"\xff" * 10 + b"\x00"
    raw[15] = 2
    raw[18] = raw[22] = 8
    raw[24:24 + len(block)] = block
    return bytes(raw)


def make_disc(directory: Path) -> tuple[Path, dict]:
    """Use the known names with small, synthetic payloads and their own checksums."""
    directory.mkdir(exist_ok=True)
    manifest = json.loads((ROOT / "data" / "disc-us.json").read_text(encoding="utf-8"))
    data = bytearray(sector(b"test only"))
    for num, entry in enumerate(manifest["executables"].values(), 1):
        block = entry["path"].encode("ascii") + bytes([num]) * 2048
        entry.update(lba=len(data) // 2352, bytes=len(block), sha256=hashlib.sha256(block).hexdigest())
        data += sector(block[:2048]) + sector(block[2048:])
    manifest["image"].update(sectors=len(data) // 2352, bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
    manifest["boot"] = dict(manifest["executables"]["boot"])
    image = directory / "raw test.bin"
    image.write_bytes(data)
    return image, manifest


class LauncherDiscTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.image, self.manifest = make_disc(self.root / "source")
        self.dest = self.root / "dest"
        self.dest.mkdir()
        self.cue = self.image.with_suffix(".cue")
        self.sheet = 'FILE "raw test.bin" BINARY\n  TRACK 01 MODE2/2352\n    INDEX 01 00:00:00\n'

    def stage(self, source):
        return disc_setup.stage_disc(source, self.dest, self.manifest, lambda msg: None)

    def test_raw_bin_cue_and_raw_iso(self):
        self.cue.write_text(self.sheet, encoding="utf-8-sig")
        iso = self.image.with_suffix(".iso")
        iso.write_bytes(self.image.read_bytes())
        originals = {p: p.read_bytes() for p in (self.image, self.cue, iso)}
        for num, source in enumerate(originals):
            with self.subTest(source=source.name):
                self.dest = self.root / str(num)
                self.dest.mkdir()
                result = self.stage(source)
                self.assertEqual(result, self.dest.resolve() / "disc.bin")
                self.assertEqual(result.read_bytes(), originals[self.image])
                self.assertEqual(len(list(self.dest.iterdir())), 7)
                for entry in self.manifest["executables"].values():
                    blob = (self.dest / entry["path"][1:]).read_bytes()
                    self.assertEqual(len(blob), entry["bytes"])
                    self.assertEqual(hashlib.sha256(blob).hexdigest(), entry["sha256"])
                for path, expected in originals.items():
                    self.assertEqual(path.read_bytes(), expected)

    def test_a_cue_may_spell_the_name_in_another_case(self):
        """Windows does not care. Elsewhere a CUE that says GAME.BIN next to game.bin has to work as well."""
        self.cue.write_text(self.sheet.replace("raw test.bin", "RAW Test.BIN"), encoding="utf-8")
        self.assertEqual(self.stage(self.cue).read_bytes(), self.image.read_bytes())

    def test_wrong_size_and_same_size_corruption(self):
        data = self.image.read_bytes()
        for invalid in (data[:-1], data[:-1] + b"!"):
            self.image.write_bytes(invalid)
            with self.assertRaises(ValueError):
                self.stage(self.image)
            self.assertEqual(list(self.dest.iterdir()), [])

    def test_exe_mismatch_is_not_published(self):
        self.manifest["executables"]["batpnl00"]["sha256"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "BATPNL00.EXE"):
            self.stage(self.image)
        self.assertEqual(list(self.dest.iterdir()), [])

    def test_reject_outside_paths_offsets_and_extra_tracks(self):
        outside = self.root / "another.bin"
        outside.write_bytes(self.image.read_bytes())
        for bad in (self.sheet.replace("raw test.bin", r"..\another.bin"),
                    self.sheet.replace("raw test.bin", str(outside)),
                    self.sheet.replace("00:00:00", "00:02:00"),
                    self.sheet.replace("MODE2/2352", "MODE1/2048"),
                    self.sheet + "TRACK 02 AUDIO\nINDEX 01 00:00:01\n"):
            with self.subTest(sheet=bad), self.assertRaises(ValueError):
                self.cue.write_text(bad, encoding="utf-8")
                self.stage(self.cue)
        self.assertEqual(list(self.dest.iterdir()), [])

    def test_never_overwrite_existing_files(self):
        existing = self.dest / "disc.bin"
        existing.write_bytes(b"keep")
        with self.assertRaisesRegex(ValueError, "empty"):
            self.stage(self.image)
        self.assertEqual(existing.read_bytes(), b"keep")
