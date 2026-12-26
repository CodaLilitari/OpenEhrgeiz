/* Standalone media check for the native port. Copyright 2026 Andrei Kiralv.
 * See NOTICE and docs/native-port.md. Opens only local media, writes only numbers.
 * Uses no guest runtime, generated code, SDK, SDL, BIOS or dynamic game library. */
#include "engine/catalog.h"
#include "engine/texture.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RAW = 2352, SECTOR = 2048 };
#define INITIAL UINT64_C(14695981039346656037)

static uint64_t fingerprint(uint64_t value, ehr_bytes data) {
    for (size_t i = 0; i < data.length; ++i)
        value = (value ^ data.data[i]) * UINT64_C(1099511628211);
    return value;
}

typedef struct summary {
    unsigned decoded, total, rejected;
    uint64_t hash;
} summary;

static void inspect(ehr_bytes data, summary *s) {
    if (data.length < 8 || data.data[0] != 11) return;
    const uint8_t *p = data.data;
    unsigned size = p[1] | (unsigned)p[2] << 8 | (unsigned)p[3] << 16;
    if (!size || size % 4 || size > 4194304 || data.length % 4) return;
    ehr_texture_stream stream = {size, 0, p[4] | (uint32_t)p[5] << 8 |
                                   (uint32_t)p[6] << 16 | (uint32_t)p[7] << 24, {0}};
    /* Supply one zero lookahead word after the physical end. The cursor
     * includes that word, so at most the original payload can be consumed. */
    uint8_t *input = malloc(data.length - 4);
    if (!input) { perror("texture buffer"); exit(2); }
    memcpy(input, p + 8, data.length - 8);
    memset(input + data.length - 8, 0, 4);
    size_t cursor = 0;
    uint64_t digest = s->hash;
    while (stream.remaining) {
        uint8_t pixels[EHR_BLOCK_BYTES];
        ehr_texture_block block;
        if (!ehr_unpack_texture_block(&stream, input + cursor, data.length - 4 - cursor, pixels, &block)) {
            ++s->rejected;
            free(input);
            return;
        }
        digest = fingerprint(digest, (ehr_bytes){pixels, block.size});
        cursor += block.consumed;
    }
    free(input);
    s->hash = digest;
    ++s->decoded;
    s->total += size;
}

static int scan(ehr_catalog catalog, unsigned first) {
    for (unsigned i = 0; i < catalog.count; ++i) {
        ehr_asset file;
        if (!ehr_catalog_read(&catalog, i, &file)) {
            fprintf(stderr, "Entry %u is outside the catalog\n", first+i);
            return 1;
        }
        ehr_pack pack;
        unsigned members = 0;
        summary s = {0, 0, 0, INITIAL};
        if (ehr_pack_open(file.bytes, &pack)) {
            members = pack.count;
            for (unsigned j = 0; j < members; ++j) {
                ehr_bytes child;
                if (!ehr_pack_at(&pack, j, &child)) return 1;
                inspect(child, &s);
            }
        } else inspect(file.bytes, &s);
        printf("%u %u %u %zu %" PRIu64 " %u %u %u %" PRIu64 " %u\n",
               first+i, file.sector, file.flags, file.bytes.length, fingerprint(INITIAL, file.bytes),
               members, s.decoded, s.total, s.hash, s.rejected);
    }
    return 0;
}

static int sectors(FILE *f, unsigned lba, unsigned count, uint8_t *out) {
    uint8_t raw[RAW];
    if (fseek(f, (long)lba * RAW, SEEK_SET)) return 0;
    for (unsigned i = 0; i < count; ++i) {
        if (fread(raw, 1, RAW, f) != RAW || raw[15] != 2 || (raw[18] & 32)) return 0;
        memcpy(out + (size_t)i * SECTOR, raw + 24, SECTOR);
    }
    return 1;
}

static int console(void) {
    /* SLUS-00809, EZ00.EXE directory and ALLBIN.BIN. See data/disc-files-us.tsv. */
    FILE *f = fopen("disc.bin", "rb");
    if (!f) { perror("disc.bin"); return 1; }
    enum { TOC = 0xd6398, ENTRIES = 576, SIZE = 9848 * SECTOR };
    uint8_t directory[4 * SECTOR];
    uint8_t *source = malloc(SIZE);
    int ok = source && sectors(f, 753 + TOC / SECTOR, 4, directory) && sectors(f, 1212, 9848, source);
    fclose(f);
    int result = !ok || scan((ehr_catalog){{directory + TOC % SECTOR, ENTRIES * 8},
                                         {source, SIZE}, 0, ENTRIES, 0}, 0);
    free(source);
    return result;
}

static uint8_t *read_bank(const char *name, size_t size) {
    FILE *f = fopen(name, "rb");
    if (!f) { perror(name); return NULL; }
    uint8_t *data = malloc(size);
    if (!data || fread(data, 1, size, f) != size || fgetc(f) != EOF || ferror(f)) {
        free(data);
        data = NULL;
    }
    fclose(f);
    return data;
}

static int board(void) {
    /* EG2 and EG3. Tables use main program ROM file offsets, not PSX addresses. */
    enum { MAIN = 0x400000, BANK = 0x1c00000 };
    uint8_t *program = read_bank("roms/mainrom.bin", MAIN);
    uint8_t *bank = read_bank("roms/bankedroms_raw.bin", BANK);
    int failed = 1;
    if (program && bank) {
        for (size_t i = 0; i < BANK; i += 2) {
            uint8_t tmp = bank[i]; bank[i] = bank[i+1]; bank[i+1] = tmp;
        }
        failed = scan((ehr_catalog){{program+0x14078c,403*8},{bank,BANK},0,403,1}, 0) ||
                 scan((ehr_catalog){{program+0x141424,279*8},{bank,BANK},0x1000000,279,1}, 10001) ||
                 scan((ehr_catalog){{program+0x141cdc,18*8},{program,MAIN},0x1a0000,18,1}, 20001);
    }
    free(program);
    free(bank);
    return failed;
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "psx")) return console();
    if (argc == 2 && !strcmp(argv[1], "arcade")) return board();
    fprintf(stderr, "Run inside an installed game or board folder with psx or arcade.\n");
    return 2;
}
