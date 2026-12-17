"""Clean-room repository checks for OpenEhrgeiz metadata and tools (no game data required)."""
from __future__ import annotations

import csv
import json
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TARGETS = ("boot", "top00", "ez00", "rpg00", "batflg00", "batpnl00")


class SetupMetadataTest(unittest.TestCase):
    def test_disc_json(self) -> None:
        disc = json.loads((ROOT / "data" / "disc-us.json").read_text(encoding="utf-8"))
        self.assertEqual(disc["serial"], "SLUS-00809")
        self.assertEqual(disc["image"]["tracks"], 1)
        self.assertEqual(disc["boot"]["path"], "/SLUS_008.09")
        self.assertEqual(set(disc["executables"].keys()), set(TARGETS))
        for tag in TARGETS:
            self.assertEqual(len(disc["executables"][tag]["sha256"]), 64)

    def test_tables_and_configs(self) -> None:
        with (ROOT / "data" / "disc-files-us.tsv").open(encoding="utf-8") as handle:
            files = list(csv.DictReader(handle, delimiter="\t"))
        self.assertEqual(len(files), 32)
        for tag in TARGETS:
            cfg = json.loads((ROOT / "config" / f"{tag}.json").read_text(encoding="utf-8"))
            self.assertIsInstance(cfg["roots"], list)
            self.assertIsInstance(cfg["overrides"], dict)
            self.assertTrue((ROOT / "data" / f"libraries-{tag}-us.tsv").exists())
            self.assertTrue((ROOT / "data" / f"library-boundary-{tag}-us.tsv").exists())


if __name__ == "__main__":
    unittest.main()
