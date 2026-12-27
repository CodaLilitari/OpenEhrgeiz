/* A complete US combat costume from one ALLBIN record. See docs/native-fighter.md.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "combat.h"
#include "numeric.h"
#include "texture.h"
#include <stdlib.h>
#include <string.h>

/* The late US records all carry property type 17, including alternate
 * costumes. Use the selection table to identify their actual fighter. */
#define PAIR(record, id, name, label) \
    {record, id, 0, name, label "  /  01"}, {record+3, id, 1, name, label "  /  02"}
#define TRIO(record, extra, id, name, label) \
    PAIR(record, id, name, label), {extra, id, 2, name, label "  /  03"}
static const ehr_outfit roster[] = {
    PAIR(204,14,"KOJI MASUDA","KOJI"),
    TRIO(144,261,4,"INOBA","INOBA"),
    TRIO(126,252,1,"HAN DAEHAN","HAN"),
    TRIO(132,258,2,"GODHAND","GODHAND"),
    TRIO(138,243,3,"LEE SHUWEN","LEE"),
    TRIO(156,249,6,"SASUKE","SASUKE"),
    TRIO(162,255,7,"PRINCE DOZA","DOZA"),
    TRIO(168,231,8,"YOKO KISHIBOJIN","YOKO"),
    TRIO(174,264,9,"JO","JO"),
    PAIR(210,15,"CLAIR ANDREWS","CLAIR"),
    TRIO(180,246,10,"CLOUD STRIFE","CLOUD"),
    TRIO(186,240,11,"TIFA LOCKHART","TIFA"),
    PAIR(198,13,"SEPHIROTH","SEPH"),
    PAIR(216,16,"YUFFIE KISARAGI","YUFFIE"),
    PAIR(222,17,"VINCENT VALENTINE","VINCENT"),
    PAIR(234,19,"ZACK FAIR","ZACK"),
    PAIR(192,12,"DJANGO","DJANGO"),
};
#undef TRIO
#undef PAIR

const ehr_outfit *ehr_outfit_at(unsigned index) {
    return index < sizeof roster / sizeof roster[0] ? roster+index : NULL;
}

const ehr_outfit *ehr_outfit_find(unsigned record) {
    for (unsigned i = 0; i < sizeof roster / sizeof roster[0]; ++i)
        if (roster[i].record == record) return roster+i;
    return NULL;
}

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
    if (n < 2 || n > EHR_TILES * 2) return 0;
    const uint8_t *p = bytes.data + 4, *end = bytes.data + bytes.length;
    uint16_t palette[256];
    memset(out->atlas, 0, sizeof out->atlas);
    out->mesh.tiles = 0;
    for (unsigned i = 0; i < n; ++i) {
        if (end - p < 12) return 0;
        unsigned x = 2*ehr_u16(p), y = ehr_u16(p + 2), mode = ehr_u32(p + 4);
        unsigned w = 2*ehr_u16(p + 8), h = ehr_u16(p + 10);
        p += 12;
        if (mode == 256) {
            if (w != 512 || h != 1 || end - p < 512) return 0;
            for (unsigned j = 0; j < 256; ++j) palette[j] = (uint16_t)ehr_u16(p + 2*j);
            p += 512;
            continue;
        }
        if (!i || mode != 1 || out->mesh.tiles >= EHR_TILES ||
            !w || !h || x + w > EHR_ATLAS_WIDTH || y + h > EHR_ATLAS_HEIGHT ||
            w*h > (size_t)(end - p)) return 0;
        out->mesh.tile[out->mesh.tiles++] = (ehr_tile){(uint16_t)x, (uint16_t)y, (uint16_t)w, (uint16_t)h};
        for (unsigned v = 0; v < h; ++v)
            for (unsigned u = 0; u < w; ++u)
                out->atlas[y + v][x + u] = palette[*p++];
    }
    return out->mesh.tiles && end - p <= 4;
}

/* Tag 7 contains shape keys relative to the vertex stream. The first key
 * replaces the resting hands, notably on Tifa's two standard outfits.
 * Scaled (shift 3) shapes retain their authored full-precision rest pose. */
static int hands(uint8_t *model, size_t size) {
    if (size < 40) return 0;
    unsigned start = ehr_u32(model+16), faces = ehr_u32(model+20);
    unsigned hierarchy = ehr_u32(model+32);
    if (start >= faces || faces > size-8 || hierarchy < 12 || hierarchy > size-28) return 0;
    uint8_t *base = model+8+start;
    unsigned bytes = faces-start;
    const uint8_t *p = model+36, *end = model+28+hierarchy;
    while (end-p >= 8) {
        unsigned tag = ehr_u32(p), length = ehr_u32(p+4);
        if (length < 8 || length > (size_t)(end-p)) return 0;
        if (tag == 7) {
            if (length < 20 || ehr_u32(p+8) != 4) return 0;
            unsigned count = ehr_u32(p+16);
            if (count > (length-20)/36) return 0;
            if (ehr_u32(p+12)) return 1;
            for (unsigned i = 0; i < count; ++i) {
                const uint8_t *key = p+20+36*i;
                unsigned states = ehr_u32(key+8), n = ehr_u32(key+12);
                unsigned at = ehr_u32(key+16), src = ehr_u32(key+20);
                if (!states || at > bytes || src > bytes || n > (bytes-at)/8 ||
                    n > (bytes-src)/4/states) return 0;
                if (ehr_u32(key+4) > 1) continue;
                for (unsigned j = 0; j < n; ++j) {
                    unsigned v = ehr_u32(base+src+j*4);
                    unsigned xyz[3] = {(((v>>10)&2047)^1024)-1024u,
                                       ((v&1023)^512)-512u, ((v>>21)^1024)-1024u};
                    for (unsigned k = 0; k < 3; ++k) {
                        base[at+8*j+2*k] = (uint8_t)xyz[k];
                        base[at+8*j+2*k+1] = (uint8_t)(xyz[k]>>8);
                    }
                }
            }
            return 1;
        }
        p += length;
    }
    return 1;
}

/* Flatten the visible parts for one pass through lighting, seams and
 * clipping. Each part restarts its own vertex and projection indices. */
static int assemble(const ehr_fighter *mesh, unsigned mask, ehr_part *dst) {
    unsigned first = 1;
    for (unsigned i = 0; i < mesh->parts; ++i) {
        const ehr_part *p = mesh->part+i;
        if (p->id >= 6 || !(mask & (1u << p->id))) continue;
        if (first) {
            *dst = *p;
            first = 0;
            continue;
        }
        if (p->vertices > EHR_VERTICES - dst->vertices ||
            p->triangles > EHR_TRIANGLES - dst->triangles) return 0;
        for (unsigned j = 0; j < p->vertices; ++j) {
            ehr_vertex v = p->vertex[j];
            v.sample += (uint16_t)dst->samples;
            dst->vertex[dst->vertices+j] = v;
        }
        for (unsigned j = 0; j < p->triangles; ++j) {
            ehr_face f = p->face[j];
            for (unsigned k = 0; k < 3; ++k) f.index[k] += (uint16_t)dst->vertices;
            dst->solid[dst->triangles] = p->solid[j];
            dst->face[dst->triangles++] = f;
        }
        dst->vertices += p->vertices;
        dst->samples += p->samples;
    }
    return !first;
}

/* US body groups at player + 0xebc. Keep the detailed mesh throughout
 * the move, including frames where the console switches to its coarse
 * version. The held, stowed and alternate parts share a single atlas. */
static int forms(ehr_bytes expanded, ehr_fighter *mesh) {
    unsigned masks[EHR_FORMS] = {11};
    switch (mesh->character) {
    case 2:  masks[0] = 7; masks[1] = 35; masks[2] = 19; break;
    case 3:  masks[1] = 13; break;
    case 9:  masks[1] = 17; break;
    case 10: case 17: case 19: masks[1] = 19; break;
    case 13: masks[1] = 19; masks[2] = 35; break;
    case 15: masks[0] = 13; masks[1] = 29; break;
    }
    ehr_fighter *raw = calloc(1,sizeof *raw);
    if (!raw) return 0;
    int ok = ehr_fighter_complete(expanded.data,expanded.length,raw);
    for (unsigned i = 0; ok && i < EHR_FORMS && masks[i]; ++i) {
        ok = assemble(raw,masks[i],mesh->part+i);
        ++mesh->parts;
    }
    free(raw);
    return ok;
}

int ehr_costume_load(const ehr_catalog *assets, ehr_bytes data, unsigned record, ehr_costume *out) {
    enum { SCRATCH = 65536 };
    ehr_asset item;
    ehr_pack pack;
    ehr_bytes model, tiles, properties, expanded;
    const ehr_outfit *choice = ehr_outfit_find(record);
    if (!out || !choice ||
        !ehr_catalog_read(assets, record, &item) || !ehr_pack_open(item.bytes, &pack) ||
        !ehr_pack_at(&pack, 0, &model) || !ehr_pack_at(&pack, 2, &tiles) ||
        !ehr_pack_at(&pack, 4, &properties) || properties.length < 16 ||
        ehr_u32(properties.data) != (record >= 228 ? 17 : choice->character)) return 0;
    uint8_t *scratch = malloc(SCRATCH);
    if (!scratch) return 0;
    memset(out, 0, sizeof *out);
    out->mesh.character = choice->character;
    out->mesh.record = record;
    int ok = expand(model, scratch, SCRATCH, &expanded) && hands(scratch, expanded.length) &&
             forms(expanded,&out->mesh) &&
             ehr_rig_read(data, expanded, properties, &out->rig) &&
             expand(tiles, scratch, SCRATCH, &expanded) && palette_and_tiles(expanded, out);
    free(scratch);
    if (!ok) return 0;
    for (unsigned n = 0; n < out->mesh.parts; ++n) {
        const ehr_part *part = out->mesh.part+n;
        for (unsigned i = 0; i < part->vertices; ++i) {
            unsigned bone = part->vertex[i].bone;
            if (bone >= EHR_BONES || !out->rig.used[bone]) return 0;
        }
        for (unsigned i = 0; i < part->triangles; ++i)
            for (unsigned j = 0; j < 3; ++j)
                if ((part->face[i].uv[j] & 255) >= EHR_ATLAS_WIDTH) return 0;
    }
    return 1;
}
