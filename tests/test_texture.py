"""Standalone C texture decoding and geometry index checks using synthetic records."""
from __future__ import annotations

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
#include "engine/allbin.h"
#include "engine/catalog.h"
#include "engine/texture.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void catalog_test(void) {
    unsigned char toc[] = {3,1,0,0, 20,0,0,0};
    unsigned char payload[2068] = {0};
    const unsigned char header[] = {2,0,0,0,16,0,0,0,16,0,0,0,20,0,0,0};
    memcpy(payload + 2048, header, sizeof header);
    ehr_catalog c = {{toc, sizeof toc}, {payload, sizeof payload}, 0, 1, 0};
    ehr_asset a;
    ehr_pack pack;
    ehr_bytes part;
    assert(ehr_catalog_read(&c, 0, &a) && a.sector == 1 && a.flags == 3 && a.bytes.length == 20);
    assert(ehr_pack_open(a.bytes, &pack) && pack.count == 2);
    assert(ehr_pack_at(&pack, 0, &part) && part.length == 0);
    assert(ehr_pack_at(&pack, 1, &part) && part.length == 4 && part.data == payload + 2064);
    assert(!ehr_pack_at(&pack, 2, &part));
    for (unsigned i = 0; i < 20; ++i)
        assert(!ehr_pack_open((ehr_bytes){payload + 2048, i}, &pack));
    payload[2048+12] = 15;
    assert(!ehr_pack_open(a.bytes, &pack));
    assert(!ehr_pack_at(&pack, 1, &part));
    assert(!ehr_catalog_read(&c, 1, &a));
    c.arcade = 1;
    toc[0] = 1; toc[1] = 0; toc[4] = 7; toc[5] = 20;
    assert(ehr_catalog_read(&c, 0, &a) && a.sector == 1 && a.flags == 7 && a.bytes.length == 20);
    c.base = 1;
    assert(!ehr_catalog_read(&c, 0, &a));
    c.base = 0; toc[3] = 255;
    assert(!ehr_catalog_read(&c, 0, &a));
    c.directory.length = 7;
    assert(!ehr_catalog_read(&c, 0, &a));
}

static void geometry(void) {
    unsigned char toc[] = {
        'E','Z','A','T', 1,0,0,0, 12,0,0,0, 7,0,0,0, 10,0,0,0, 2,0,0,0,
        11,0,0,0, 7,0,0,0, 1,8,0,0, 1,0,0,0,
        33,1,0,0, 9,0,0,0, 0,8,0,0, 3,0,0,0
    };
    ehr_allbin_index index;
    const uint64_t bytes = 10 * EHR_ALLBIN_SECTOR;
    assert(ehr_allbin_parse(&index, toc, sizeof toc, bytes));
    assert(index.original == 7 && index.count == 2 && index.entries[1].id == 289);
    assert(index.entries[0].size == 2049 && index.entries[1].flags == 3);
    assert(!ehr_allbin_parse(&index, toc, sizeof toc, bytes - 1));
    for (size_t i = 0; i < sizeof toc; ++i) assert(!ehr_allbin_parse(&index, toc, i, bytes));
    const unsigned errors[][2] = {
        {0,0}, {4,2}, {12,11}, {16,0}, {20,1}, {21,9}, {25,3}, {28,6},
        {37,1}, {44,8}, {44,10}, {48,1}, {49,0}, {51,255}
    };
    for (size_t i = 0; i < sizeof errors / sizeof *errors; ++i) {
        unsigned char copy[sizeof toc];
        memcpy(copy, toc, sizeof toc);
        copy[errors[i][0]] = (unsigned char)errors[i][1];
        assert(!ehr_allbin_parse(&index, copy, sizeof copy, bytes));
    }
    toc[40] = 11; toc[41] = 0;
    assert(!ehr_allbin_parse(&index, toc, sizeof toc, bytes));
}

static void invalid(void) {
    uint8_t zeros[128] = {0}, out[256];
    const ehr_texture_stream bad[] = {
        {4, 32, 0, {0}}, {4, 0, UINT64_C(1) << 32, {0}}, {3, 0, 0, {0}},
        {4, 0, 7, {0}}, {4, 0, 15, {0}},
        {4, 0, 0x33, {0}}, /* zero length escape */
        {4, 0, 0x173, {0}} /* run of five, four bytes left */
    };
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i) {
        ehr_texture_block block;
        ehr_texture_stream stream = bad[i];
        assert(!ehr_unpack_texture_block(&stream, zeros, sizeof zeros, out, &block));
        assert(!memcmp(&stream, &bad[i], sizeof stream));
    }
}

int main(int argc, char **argv) {
    catalog_test();
    geometry();
    invalid();
    assert(argc == 2);
    FILE *f = fopen(argv[1], "rb");
    assert(f);
    uint32_t header[4];
    unsigned cases = 0, modes = 0, hits = 0;
    while (fread(header, sizeof header, 1, f)) {
        uint8_t payload[8192], expected[4096], data[257];
        unsigned n = header[0], total = header[1], expected_extra = header[3];
        assert(n < sizeof payload && total <= sizeof expected);
        assert(fread(payload, 1, n, f) == n && fread(expected, 1, total, f) == total);
        ehr_texture_stream stream = {total, 0, header[2], {0}};
        unsigned cursor = 0, at = 0;
        while (at < total) {
            ehr_texture_block block;
            ehr_texture_stream old = stream;
            memset(data, 0xa5, sizeof data);
            assert(ehr_unpack_texture_block(&stream, payload+cursor, n-cursor, data, &block));
            assert(block.size && block.size <= 256 && block.size <= total-at);
            assert(data[block.size] == 0xa5 && !memcmp(data, expected+at, block.size));
            if (block.consumed) {
                ehr_texture_stream copy = old;
                ehr_texture_block discard;
                assert(!ehr_unpack_texture_block(&copy, payload+cursor, block.consumed-1, data, &discard));
                assert(!memcmp(&copy, &old, sizeof old));
            }
            at += block.size;
            cursor += block.consumed;
            assert(stream.remaining == total-at && cursor <= n);
            modes |= 1u << block.mode;
            hits += block.hits;
        }
        assert(cursor == n && stream.extra == expected_extra && !stream.queue);
        ehr_texture_block terminal;
        assert(ehr_unpack_texture_block(&stream, payload+cursor, 0, data, &terminal));
        assert(!terminal.size && !terminal.consumed);
        ++cases;
    }
    assert(feof(f) && cases == 224 && modes == 127 && hits);
    fclose(f);
}
"""


def fixture(rng: random.Random, modes: list[int], tail: int) -> bytes:
    bits = position = 0

    def add(value: int, size: int) -> None:
        nonlocal bits, position
        bits |= value << position
        position += size

    for index, mode in enumerate(modes):
        add(mode, 4)
        width = 4 << ((mode - 1) // 2) if mode else 32
        left = (tail if index == len(modes) - 1 else 256) * 8 // width
        while left:
            if mode == 0:
                add(rng.getrandbits(32), 32)
                left -= 1
                continue
            length = min(left, rng.choice((1, 1, 2, 3, 4, 9, 15, 16, 255, rng.randint(1, 190))))
            if length == 1:
                add(0, 1)
            elif length == 2:
                add(1, 2)
            elif length < 16:
                add(3, 2)
                add(length, 4)
            else:
                add(3, 6)
                add(length, 8)
            reuse = mode % 2 == 0 and rng.getrandbits(1)
            if mode % 2 == 0:
                add(reuse, 1)
            if not reuse:
                add(rng.getrandbits(width), width)
            elif mode > 2:
                add(rng.getrandbits(width // 4), width // 4)
            left -= length
    size = (len(modes) - 1) * 256 + tail
    # The decoder keeps one full word in lookahead, even after the last symbol.
    n = (position + 31) // 32 * 4
    stream = bits.to_bytes(n + 4, "little")
    expected = arcade_rom.decompress_df0b(struct.pack("<I", size << 8 | 11) + stream)
    return struct.pack("=IIII", n, size, bits & 0xffffffff, n * 8 - position) + stream[4:] + expected


@unittest.skipUnless(CC, "C11 compiler needed")
class TextureCorpus(unittest.TestCase):
    def test_all_modes_cross_block_cache_and_invalid_streams(self):
        rng = random.Random(0x735f)
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            with (root / "textures.bin").open("wb") as f:
                for mode in range(7):
                    for i in range(32):
                        modes = [rng.randrange(7) for _ in range(i % 8)] + [mode]
                        f.write(fixture(rng, modes, rng.randint(1, 64) * 4))
            (root / "check.c").write_text(CHECK, encoding="utf-8")
            binary = root / ("check.exe" if os.name == "nt" else "check")
            subprocess.run([CC, "-std=c11", "-O2", "-I", ROOT / "src", root / "check.c",
                            ROOT / "src/engine/texture.c", ROOT / "src/engine/allbin.c",
                            ROOT / "src/engine/catalog.c",
                            "-o", binary], cwd=root, check=True, timeout=90)
            subprocess.run([binary, "textures.bin"], cwd=root, check=True, timeout=20)


if __name__ == "__main__":
    unittest.main()
