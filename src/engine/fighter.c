/* Portable reader for the combat model subset used by Enhanced.
 * Copyright 2026 Andrei Kiralv. See docs/fighter-detail.md and NOTICE. */
#include "fighter.h"
#include <string.h>

static uint16_t u16(const uint8_t *p) {
    return (uint16_t)(p[0] | (p[1] << 8));
}

static uint32_t u32(const uint8_t *p) {
    return u16(p) | ((uint32_t)u16(p + 2) << 16);
}

static int triangle(ehr_part *part, const uint8_t *src, const uint8_t *uv,
                    const uint16_t *slots, unsigned a, unsigned b, unsigned c, int sign) {
    static const unsigned offsets[4] = {0, 4, 8, 10};
    unsigned order[3] = {a, b, c};
    if (part->triangles >= EHR_TRIANGLES) return 0;
    part->solid[part->triangles] = 0;
    ehr_face *f = &part->face[part->triangles++];
    f->sign = sign;
    for (unsigned j = 0; j < 3; ++j) {
        unsigned k = order[j];
        uint16_t i = slots[src[k]];
        if (i >= part->vertices) return 0;
        f->index[j] = i;
        f->uv[j] = uv ? u16(uv + offsets[k]) : 0;
    }
    return 1;
}

static int read_body(const uint8_t *model, size_t bytes, ehr_fighter *out, int complete) {
    if (!model || !out || bytes < 32 || bytes > EHR_LOOK_BYTES ||
        u32(model + 8) != 0x90010000u) return 0;
    const uint8_t *base = model + 8;
    unsigned start = u32(base + 8), faces = u32(base + 4), end = u32(base + 16);
    if (start < 24 || faces <= start || end <= faces || end > bytes - 8 ||
        faces != u32(base + 12) || (start & 3) || (faces & 3)) return 0;
    size_t palette = end;
    unsigned vpos = start, at = 20, fpos = faces, bone = 0;
    uint16_t slots[256];
    memset(slots, 0xff, sizeof slots);
    out->parts = 0;
    ehr_part *p = &out->part[0];
    p->vertices = p->triangles = p->samples = p->id = 0;

    while (at + 4 <= start) {
        int command = (int32_t)u32(base + at);
        if (!command) {
            /* Additional vectors live between the last transformed point and the
             * face table. Only command 1 consumes model coordinates. */
            if (at + 4 != start || fpos != end || !p->vertices || !p->triangles) return 0;
            ++out->parts;
            return 1;
        }
        if (at + 8 > start) return 0;
        unsigned arg = u32(base + at + 4), step = 8;
        switch (command) {
        case -4: /* embedded hierarchy */
            step = arg;
            break;
        case -13: /* alternate body or attachment, with its own transform stream */
            if (at + 12 > start || arg > 255) return 0;
            step = u32(base + at + 8);
            if (step < 12) return 0;
            if (p->vertices) {
                if (!p->triangles || ++out->parts >= EHR_PARTS) return 0;
                p = &out->part[out->parts];
            }
            p->id = arg;
            p->vertices = p->triangles = p->samples = 0;
            memset(slots, 0xff, sizeof slots);
            break;
        case -3:
            if (arg > 255) return 0;
            bone = arg;
            break;
        case -7:
            if (complete) {
                if (arg > bytes - 8 - palette || (arg & 3)) return 0;
                palette += arg;
            }
            break;
        case 6:
            break;
        case 1: {
            /* A later group can reuse a scratch index. Resolve each face while the
             * corresponding group is current. Three vertices share one transform. */
            if (at + 12 > start || arg >= 256) return 0;
            unsigned n = u32(base + at + 8);
            if (!n || n > 256 - arg || n > EHR_VERTICES - p->vertices || n > (faces - vpos) / 8) return 0;
            for (unsigned j = 0; j < n; ++j, vpos += 8) {
                const uint8_t *q = base + vpos;
                slots[arg + j] = (uint16_t)p->vertices;
                p->vertex[p->vertices++] = (ehr_vertex){
                    (int16_t)u16(q), (int16_t)u16(q + 2), (int16_t)u16(q + 4),
                    (uint16_t)(p->samples + j), (uint16_t)bone};
            }
            p->samples += (n + 2) / 3 * 3;
            step = 12;
            break;
        }
        case 24:
        case 25:
        case 28:
        case 29: {
            unsigned stride = command == 24 ? 4 : command == 25 ? 8 : command == 28 ? 16 : 20;
            if (arg > (end - fpos) / stride) return 0;
            for (unsigned j = 0; j < arg; ++j, fpos += stride) {
                const uint8_t *f = base + fpos;
                if (command < 28) {
                    if (!complete) continue;
                    unsigned offset = f[command == 24 ? 3 : 5]*4;
                    if (offset + 4 > bytes - 8 - palette) return 0;
                    const uint8_t *c = base + palette + offset;
                    uint32_t color = 0xff000000u | ((unsigned)c[0]<<16) | ((unsigned)c[1]<<8) | c[2];
                    unsigned first = p->triangles;
                    if (!triangle(p, f, NULL, slots, 0, 1, command == 24 ? 2 : 3, -1)) return 0;
                    if (command == 25 && !triangle(p, f, NULL, slots, 1, 3, 2, 1)) return 0;
                    while (first < p->triangles) p->solid[first++] = color;
                    continue;
                }
                const uint8_t *uv = f + stride - 12;
                if (!triangle(p, f, uv, slots, 0, 1, command == 28 ? 2 : 3, -1)) return 0;
                if (command == 29 && !triangle(p, f, uv, slots, 1, 3, 2, 1)) return 0;
            }
            break;
        }
        default:
            return 0;
        }
        if (step < 8 || (step & 3) || step > start - at) return 0;
        at += step;
    }
    return 0;
}

int ehr_fighter_body(const uint8_t *model, size_t bytes, ehr_fighter *out) {
    return read_body(model,bytes,out,0);
}

int ehr_fighter_complete(const uint8_t *model, size_t bytes, ehr_fighter *out) {
    return read_body(model,bytes,out,1);
}

static unsigned character(unsigned id) {
    switch (id) {
    case 198: case 201: return 13;
    case 204: case 207: return 14;
    case 210: case 213: return 15;
    case 222: case 225: return 17;
    case 234: case 237: return 19;
    case 252: return 1;
    case 261: return 4;
    case 231: return 8;
    case 246: return 10;
    default: return 0;
    }
}

unsigned ehr_fighter_pack(const uint8_t *data, size_t size, ehr_fighter *out, unsigned capacity) {
    if (!data || !out || size < 8 || size > EHR_LOOK_BYTES || memcmp(data, "EFP1", 4)) return 0;
    unsigned count = u32(data + 4);
    if (!count || count > capacity || count > EHR_LOOKS) return 0;
    size_t offset = 8;
    for (unsigned i = 0; i < count; ++i) {
        if (size - offset < 20) return 0;
        ehr_fighter *m = out + i;
        m->record = u32(data + offset);
        m->character = character(m->record);
        m->tiles = u32(data + offset + 4);
        unsigned length = u32(data + offset + 8);
        m->outfit = u32(data + offset + 12) | (uint64_t)u32(data + offset + 16) << 32;
        offset += 20;
        if (!m->character || !m->tiles || m->tiles > EHR_TILES || m->tiles > (size - offset) / 8) return 0;
        for (unsigned j = 0; j < i; ++j)
            if (out[j].record == m->record) return 0;
        for (unsigned j = 0; j < m->tiles; ++j, offset += 8) {
            const uint8_t *t = data + offset;
            ehr_tile tile = {u16(t), u16(t + 2), u16(t + 4), u16(t + 6)};
            if (!tile.w || !tile.h || ((tile.u | tile.w) & 1) ||
                tile.u + tile.w > 128 || tile.v + tile.h > 256) return 0;
            m->tile[j] = tile;
        }
        if (length > size - offset || !ehr_fighter_body(data + offset, length, m)) return 0;
        offset += length;
    }
    return offset == size ? count : 0;
}
