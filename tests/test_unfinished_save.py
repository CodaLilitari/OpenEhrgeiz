"""The leftover of a save cut short is deleted from a memory card image, and nothing else changes."""
from __future__ import annotations

import functools
import operator
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "launcher")]
import launch  # noqa: E402
import setup_game as setup  # noqa: E402


def checksum(entry):
    return functools.reduce(operator.xor, entry[:127])


def card(*files):
    """A formatted card. Each file is a name and the blocks it takes, in order."""
    data = bytearray(launch.CARD_BYTES)
    data[:2] = b"MC"
    entries = {i: bytearray([0xA0] + [0] * 7 + [255, 255] + [0] * 118) for i in range(1, 16)}
    for name, blocks in files:
        for k, block in enumerate(blocks):
            last = k + 1 == len(blocks)
            entry = bytearray(128)
            entry[0] = 0x51 if k == 0 else 0x53 if last else 0x52
            entry[8:10] = (0xFFFF if last else blocks[k + 1] - 1).to_bytes(2, "little")
            if k == 0:
                entry[4:8] = (8192 * len(blocks)).to_bytes(4, "little")
                entry[10:10 + len(name)] = name
            entries[block] = entry
            data[block * 8192:block * 8192 + 8192] = bytes([block]) * 8192
    for i, entry in entries.items():
        entry[127] = checksum(entry)
        data[i * 128:i * 128 + 128] = entry
    return bytes(data)


class UnfinishedSave(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.home = Path(temp.name) / "Joué local"
        self.path = self.home / "save.mcd"
        self.home.mkdir()

    def test_only_the_leftover_goes(self):
        before = card((b"BASLUS-00809EHRGEIZ", [1]), (b"BASLUS-00809_TMPFILE", [2, 5, 4]), (b"BASLUS-00562", [3]))
        self.path.write_bytes(before)
        self.assertTrue(launch.drop_unfinished_save(self.path))
        after = self.path.read_bytes()
        for block, state in ((1, 0x51), (2, 0xA1), (3, 0x51), (4, 0xA3), (5, 0xA2), (6, 0xA0)):
            entry = after[block * 128:block * 128 + 128]
            self.assertEqual((entry[0], entry[127]), (state, checksum(entry)), block)
            self.assertEqual(entry[1:127], before[block * 128 + 1:block * 128 + 127])
        self.assertEqual(after[2048:], before[2048:])
        self.assertEqual([p.name for p in self.home.iterdir()], ["save.mcd"])
        self.assertFalse(launch.drop_unfinished_save(self.path))
        self.assertEqual(self.path.read_bytes(), after)

    def test_other_files_are_left_alone(self):
        self.assertFalse(launch.drop_unfinished_save(self.path))
        self.assertFalse(self.path.exists())
        deleted = bytearray(card((b"BASLUS-00809_TMPFILE", [1])))
        deleted[128] = 0xA1
        for data in (b"", b"MC", bytes(launch.CARD_BYTES), card(), card((b"BASLUS-00809EHRGEIZ", [1])), bytes(deleted)):
            self.path.write_bytes(data)
            self.assertFalse(launch.drop_unfinished_save(self.path))
            self.assertEqual(self.path.read_bytes(), data)

    def test_the_launcher_does_it_before_offline_play(self):
        leftover = card((b"BASLUS-00809_TMPFILE", [1]))
        game = self.home / "game"
        game.mkdir()
        manifest = {"executables": {t: {"path": f"/{n}"} for n, t in launch.EXEC_MAP.items()},
                    "system_cnf": {"STACK": "801fff00"}}
        for options, state in (([], 0xA1), (["--host", "7845"], 0x51)):
            for name in ("save.mcd", "save2.mcd"):
                (self.home / name).write_bytes(leftover)
            with (mock.patch.object(setup, "say") as say, mock.patch.object(setup, "title_state"),
                  mock.patch.object(subprocess, "run", return_value=subprocess.CompletedProcess([], 0)) as run):
                setup.play(game, manifest, setup.parse_args(options))
            self.assertEqual(run.call_count, 1)
            self.assertEqual([(self.home / name).read_bytes()[128] for name in ("save.mcd", "save2.mcd")], [state] * 2)
            self.assertEqual(sum("unfinished save" in call.args[0] for call in say.call_args_list), 0 if options else 2)


if __name__ == "__main__":
    unittest.main()
