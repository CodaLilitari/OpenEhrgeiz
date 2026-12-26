"""Portable code checked without a game executable, translator, GPU or guest runtime."""
from __future__ import annotations

import csv
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import arcade_rom  # noqa: E402
import build_headless  # noqa: E402

CC = build_headless.find_cc()

CHECK = r"""
#include "engine/archive.h"
#include "arcade/c352_quattro.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void mixer(void) {
    c352_chip chip = {0};
    c352_voice *v = &chip.v[0];
    v->flags = C352_FLG_BUSY;
    v->vol_front = 0x8080;
    v->prev_sample = -32768;
    v->cur_sample = 32512;
    v->frac = 49152;
    int32_t left, right;
    c352_chip_step_stereo(&chip, NULL, 0, &left, &right);
    assert(left == 8096 && right == 8096);
    v->prev_sample = 32512;
    v->cur_sample = -32768;
    c352_chip_step_stereo(&chip, NULL, 0, &left, &right);
    assert(left == -8224 && right == -8224);
}

int main(int argc, char **argv) {
    uint8_t window[EHR_HISTORY], out[65536], input[65536], want[65536];
    ehr_archive_result result;
    uint8_t empty[] = {0, 0, 0, 0};
    uint8_t huge[] = {0, 0, 64, 1};
    uint8_t seed[] = {2, 0, 0, 0, 0x7f, 0xe0}; /* length 2 from history[1023], then [0] */
    assert(ehr_unpack_lzss(NULL, 0, out, sizeof out, window, &result) == EHR_ARCHIVE_ARGUMENT);
    assert(ehr_unpack_lzss(empty, 4, out, sizeof out, window, &result) == EHR_ARCHIVE_SIZE);
    assert(ehr_unpack_lzss(huge, 4, out, sizeof out, window, &result) == EHR_ARCHIVE_SIZE);
    memset(window, 0, sizeof window);
    window[1023] = 4;
    window[0] = 9;
    assert(!ehr_unpack_lzss(seed, sizeof seed, out, 2, window, &result));
    assert(out[0] == 4 && out[1] == 9 && window[1] == 4 && window[2] == 9);
    assert(result.size == 2 && result.input_bits == 15 && result.matches == 1);
    assert(argc == 2);
    FILE *f = fopen(argv[1], "rb");
    assert(f);
    unsigned cases = 0;
    uint32_t lengths[2];
    while (fread(lengths, sizeof lengths, 1, f)) {
        unsigned n = lengths[0], size = lengths[1];
        assert(n < sizeof input && size < sizeof out);
        assert(fread(input, 1, n, f) == n && fread(want, 1, size, f) == size);
        memset(window, 0, sizeof window);
        memset(out, 165, sizeof out);
        assert(ehr_unpack_lzss(input, n, out, size-1, window, &result) == EHR_ARCHIVE_SIZE);
        assert(ehr_unpack_lzss(input, n, out, size, window, &result) == EHR_ARCHIVE_OK);
        assert(result.size == size && !memcmp(out, want, size) && out[size] == 165);
        assert(ehr_unpack_lzss(input, n-1, out, size, window, &result) == EHR_ARCHIVE_TRUNCATED);
        cases++;
    }
    assert(feof(f) && cases == 100);
    fclose(f);
    mixer();
    return 0;
}
"""


def fixture(tokens, trim=0):
    bits = ""
    size = 0
    for token in tokens:
        if isinstance(token, int):
            bits += f"1{token:08b}"
            size += 1
        else:
            index, count = token
            bits += f"0{index:010b}{count - 2:04b}"
            size += count
    bits += "0" * (-len(bits) % 8)
    return struct.pack("<I", size - trim) + int(bits, 2).to_bytes(len(bits) // 8, "big")


class EngineLedger(unittest.TestCase):
    def test_each_active_replacement_has_a_measured_reference(self):
        with (ROOT / "data/engine-boundary.tsv").open(encoding="utf-8", newline="") as f:
            rows = list(csv.DictReader(f, delimiter="\t"))
        checks = json.loads((ROOT / "docs/releases/v0.4.0-native.json").read_text(encoding="utf-8"))
        bindings = set()
        for cfg in (ROOT / "config").glob("*.json"):
            config = json.loads(cfg.read_text(encoding="utf-8"))
            bindings.update((cfg.stem, address, method) for address, method in config.get("wrappers", {}).items())
        self.assertEqual(bindings, {(r["config"], r["entry"], r["adapter"]) for r in rows})
        self.assertEqual(set(checks), {r["check"] for r in rows})
        for row in rows:
            self.assertTrue((ROOT / row["module"]).is_file())
            counts = checks[row["check"]]["calls"]
            self.assertEqual(int(row["calls"]), counts[Path(row["module"]).stem])
            self.assertGreater(int(row["calls"]), 0)


@unittest.skipUnless(CC, "C11 compiler needed")
class PortableCode(unittest.TestCase):
    def test_archive_reader_and_c352_full_range(self):
        rng = random.Random(1219)
        # Overlap, truncated final copy, ring wrap and every token length.
        corpus = [fixture([88]), fixture([42, (1, 17)]), fixture([0, (1, 16)], trim=5),
                  fixture(list(range(256)) * 6 + [(1021, 17)])]
        for _ in range(96):
            corpus.append(fixture([rng.randrange(256) if rng.randrange(2) else
                                    (rng.randrange(1024), rng.randrange(2, 18))
                                    for _ in range(rng.randrange(1, 240))]))
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            with (root / "vectors.bin").open("wb") as f:
                for data in corpus:
                    decoded = arcade_rom.decompress_lzss(data)
                    f.write(struct.pack("=II", len(data), len(decoded)) + data + decoded)
            (root / "check.c").write_text(CHECK, encoding="utf-8")
            binary = root / ("check.exe" if os.name == "nt" else "check")
            subprocess.run([CC, "-std=c11", "-O2", "-I", ROOT / "src", root / "check.c",
                            ROOT / "src/engine/archive.c", ROOT / "src/arcade/c352_quattro.c",
                            "-o", binary], cwd=root, check=True, timeout=90)
            subprocess.run([binary, "vectors.bin"], cwd=root, check=True, timeout=15)


if __name__ == "__main__":
    unittest.main()
