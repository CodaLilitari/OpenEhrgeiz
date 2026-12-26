/* A complete US combat costume from one ALLBIN record. See docs/native-fighter.md.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "combat.h"
#include "numeric.h"
#include "texture.h"
#include <stdlib.h>
#include <string.h>

int ehr_combat_catalog(ehr_bytes data, ehr_bytes allbin, ehr_catalog *catalog) {
    enum { ENTRIES = 576, TOC = 0xd6398 - EHR_EZ_DATA_OFFSET };
    if (!catalog || !data.data || data.length < EHR_EZ_DATA_BYTES || !allbin.data ||
        allbin.length < 9848*2048) return 0;
    *catalog = (ehr_catalog){{data.data + TOC, ENTRIES*8}, allbin, 0, ENTRIES, 0};
    return 1;
}

/* A DF0B reader prefetches 32 bits. Give it a single lookahead word beyond
 * the last byte of this member, never the first word of the next member. */
static int expand(ehr_bytes packed, uint8_t *dst, unsigned capacity, ehr_bytes *out) {
    if (packed.length < 8 || packed.length > capacity || packed.length % 4 ||
        packed.data[0] != 11) return 0;
    unsigned size = ehr_u32(packed.data) >> 8;
    if (!size || size > capacity || size % 4) return 0;
    ehr_texture_stream s = {size, 0, ehr_u32(packed.data + 4), {0}};
    uint8_t *input = malloc(packed.length - 4);
    if (!input) return 0;
    memcpy(input, packed.data + 8, packed.length - 8);
    memset(input + packed.length - 8, 0, 4);
    size_t at = 0;
    unsigned done = 0;
    while (s.remaining) {
        uint8_t block[EHR_BLOCK_BYTES];
        ehr_texture_block info;
        if (!ehr_unpack_texture_block(&s, input + at, packed.length - 4 - at, block, &info) ||
            !info.size || info.size > size - done || info.consumed > packed.length - 4 - at) break;
        memcpy(dst + done, block, info.size);
        done += info.size;
        at += info.consumed;
    }
    free(input);
    if (done != size) return 0;
    *out = (ehr_bytes){dst, size};
    return 1;
}

static int palette_and_tiles(ehr_bytes bytes, ehr_costume *out) {
    if (bytes.length < 4) return 0;
    unsigned n = ehr_u32(bytes.data);
    if (n < 2 || n > EHR_TILES + 1) return 0;
    const uint8_t *p = bytes.data + 4, *end = bytes.data + bytes.length;
    uint16_t palette[256];
    memset(out->atlas, 0, sizeof out->atlas);
    out->mesh.tiles = 0;
    for (unsigned i = 0; i < n; ++i) {
        if (end - p < 12) return 0;
        unsigned x = 2*ehr_u16(p), y = ehr_u16(p + 2), mode = ehr_u32(p + 4);
        unsigned w = 2*ehr_u16(p + 8), h = ehr_u16(p + 10);
        p += 12;
        if (i == 0) {
            if (mode != 256 || w != 512 || h != 1 || end - p < 512) return 0;
            for (unsigned j = 0; j < 256; ++j) palette[j] = (uint16_t)ehr_u16(p + 2*j);
            p += 512;
            continue;
        }
        if (mode != 1 || !w || !h || x + w > EHR_ATLAS_WIDTH || y + h > EHR_ATLAS_HEIGHT ||
            w*h > (size_t)(end - p)) return 0;
        out->mesh.tile[out->mesh.tiles++] = (ehr_tile){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h};
        for (unsigned v = 0; v < h; ++v)
            for (unsigned u = 0; u < w; ++u)
                out->atlas[y + v][x + u] = palette[*p++];
    }
    return end - p <= 4;
}

int ehr_costume_load(const ehr_catalog *assets, ehr_bytes data, unsigned record, ehr_costume *out) {
    enum { SCRATCH = 65536 };
    ehr_asset item;
    ehr_pack pack;
    ehr_bytes model, tiles, properties, expanded;
    if (!out || (record != 204 && record != 207 && record != 144 && record != 147) ||
        !ehr_catalog_read(assets, record, &item) || !ehr_pack_open(item.bytes, &pack) ||
        !ehr_pack_at(&pack, 0, &model) || !ehr_pack_at(&pack, 2, &tiles) ||
        !ehr_pack_at(&pack, 4, &properties) || properties.length < 16 ||
        ehr_u32(properties.data) != (record - 120)/6) return 0;
    uint8_t *scratch = malloc(SCRATCH);
    if (!scratch) return 0;
    memset(out, 0, sizeof *out);
    int ok = expand(model, scratch, SCRATCH, &expanded) &&
             ehr_fighter_body(expanded.data, expanded.length, &out->mesh) && out->mesh.parts == 1 &&
             ehr_rig_read(data, expanded, properties, &out->rig) &&
             expand(tiles, scratch, SCRATCH, &expanded) && palette_and_tiles(expanded, out);
    free(scratch);
    if (!ok) return 0;
    out->mesh.character = ehr_u32(properties.data);
    out->mesh.record = record;
    const ehr_part *part = out->mesh.part;
    for (unsigned i = 0; i < part->vertices; ++i) {
        unsigned bone = part->vertex[i].bone;
        if (bone >= EHR_BONES || !out->rig.used[bone]) return 0;
    }
    for (unsigned i = 0; i < part->triangles; ++i)
        for (unsigned j = 0; j < 3; ++j)
            if ((part->face[i].uv[j] & 255) >= EHR_ATLAS_WIDTH) return 0;
    return 1;
}
