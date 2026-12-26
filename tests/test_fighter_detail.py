"""Test the opt-in fighter path without using or packaging any game data."""
from __future__ import annotations

import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import build_arcade_texpack as tx  # noqa: E402
import build_fighter_detail as detail  # noqa: E402
import build_headless  # noqa: E402
import setup_arcade  # noqa: E402

CC = build_headless.find_cc()


def sample():
    commands = struct.pack("<8i", -3, 7, 1, 0, 84, 28, 28, 0)
    vertices = b"".join(struct.pack("<hhhh", i, 0, 20, 0) for i in range(84))
    faces = b"".join(struct.pack("<4BIII", i, i+1, i+2, 0, 1, 6, 0x601) for i in range(0, 84, 3))
    start = 20 + len(commands)
    f = start + len(vertices)
    header = struct.pack("<8x5I", 0x90010000, f, start, f, f + len(faces))
    model = header + commands + vertices + faces
    identity = tx.fnv1a_bytes(tx.FNV1A_OFFSET, bytes(256))
    return struct.pack("<4s4IQ4H", b"EFP1", 1, 231, 1, len(model), identity, 0, 0, 16, 16) + model


def image(rgb, scale):
    data = b"".join((bytes(pixel) * scale) for pixel in rgb)
    return tx.DecodedTile("test", 0, 2*scale, 1, 1, b"", data, 0, 2)


class FighterTests(unittest.TestCase):
    @unittest.skipUnless(CC, "C11 compiler needed")
    def test_native_reader_lighting_topology_and_frame_matching(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            binary = root / ("probe.exe" if os.name == "nt" else "probe")
            (root / "sample.bin").write_bytes(sample())
            subprocess.run([CC, "-std=c11", "-O2", "-D_CRT_SECURE_NO_WARNINGS", "-I", ROOT / "src",
                            "-I", build_headless.toolkit() / "runtime", ROOT / "tests/fighter_probe.c",
                            ROOT / "src/engine/fighter.c", ROOT / "src/engine/pose.c", ROOT / "src/fighter_bridge.c",
                            "-o", binary], cwd=root, check=True, timeout=90)
            subprocess.run([binary], cwd=root, check=True, timeout=15)

    def test_donor_must_be_reviewed_larger_and_close_in_color(self):
        colors = [(5, 91, 193, 255), (12, 103, 210, 255)]
        small, large = image(colors, 1), image(colors, 2)
        shifted = image([tuple(c + 16 for c in rgb[:3]) + (255,) for rgb in colors], 2)
        def lookup(n):
            self.assertEqual(n, 10062)
            return [large] * 11
        self.assertIs(detail.choose(234, 0, small, lookup, True)[0], large)
        self.assertIsNone(detail.choose(234, 0, small, lambda _: [shifted]*11, True)[1])
        self.assertIsNone(detail.choose(234, 0, small, lambda _: [small]*11, True)[1])
        self.assertIsNone(detail.choose(234, 0, small, None, False)[1])
        self.assertIsNone(detail.choose(234, 9, small, None, True)[1])
        self.assertIsNone(detail.choose(198, 0, small, None, True)[1])
        self.assertNotIn(216, detail.RECORDS)

    def test_transparent_neighbors_cannot_lighten_an_edge(self):
        source = image([(40, 50, 60, 255), (240, 180, 99, 0)], 1)
        w, h, result = detail.material(204, 0, source)
        self.assertEqual((w, h), (4, 2))
        self.assertEqual(result, (source.rgba[:4]*2 + source.rgba[4:]*2)*2)

    def test_output_must_be_separate_from_sources_and_ordinary_pack(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for location in (root, root / "tex", root / "tex/nested", root / "source"):
                with self.assertRaisesRegex(ValueError, "separate"):
                    tx.build_texpack(root / "source/file", root / "tex", detail_dir=location)
            self.assertFalse((root / "tex").exists())

    def test_source_pack_builder_also_prepares_detail_on_disc_only(self):
        root = Path("example")
        stages = setup_arcade.build_stage_commands(disc_bin=Path("disc.bin"), out_dir=root, arcade_zip=None,
                                                  skip_audio=True, skip_allbin=True)
        self.assertEqual(len(stages), 1)
        args = stages[0][1]
        self.assertEqual(args[args.index("--fighter-detail-dir")+1], str(root / "detail"))
        self.assertNotIn("--arcade-zip", args)


if __name__ == "__main__":
    unittest.main()
