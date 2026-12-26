/* Copyright 2026 Andrei Kiralv. See LICENSE, LICENSE-ADDENDUM.md and NOTICE. */
#include "catalog.h"

static uint32_t word(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int ehr_catalog_read(const ehr_catalog *c, unsigned i, ehr_asset *out) {
    if (!c || !out || !c->directory.data || !c->source.data || i >= c->count ||
        c->count > c->directory.length / 8 || c->base > c->source.length) return 0;
    const uint8_t *p = c->directory.data + (size_t)i * 8;
    uint32_t first = word(p), second = word(p + 4);
    uint32_t sector = c->arcade ? first : first >> 8;
    uint32_t bytes = c->arcade ? second >> 8 : second;
    size_t room = c->source.length - c->base;
    if (!bytes || bytes > room || sector > (room - bytes) / 2048) return 0;
    out->sector = sector;
    out->flags = (c->arcade ? second : first) & 255;
    out->bytes = (ehr_bytes){c->source.data + c->base + (size_t)sector * 2048, bytes};
    return 1;
}

/* Only accept the PACK form with an explicit end offset. A leading small count
 * alone also occurs in non-archive data. Empty members are legal. */
int ehr_pack_open(ehr_bytes data, ehr_pack *out) {
    if (!out || !data.data || data.length < 12) return 0;
    uint32_t count = word(data.data);
    if (!count || count > 256 || (count + 2) * 4 > data.length) return 0;
    uint32_t offset = word(data.data + 4);
    if (offset != (count + 2) * 4) return 0;
    for (unsigned i = 0; i < count; ++i) {
        uint32_t next = word(data.data + 8 + 4 * i);
        if (next < offset || next > data.length) return 0;
        offset = next;
    }
    *out = (ehr_pack){data, count};
    return 1;
}

int ehr_pack_at(const ehr_pack *pack, unsigned i, ehr_bytes *out) {
    if (!pack || !out || !pack->bytes.data || i >= pack->count || pack->count > 256 ||
        (pack->count + 2) * 4 > pack->bytes.length) return 0;
    uint32_t lo = word(pack->bytes.data + 4 + 4 * i);
    uint32_t hi = word(pack->bytes.data + 8 + 4 * i);
    if (lo < (pack->count + 2) * 4 || hi < lo || hi > pack->bytes.length) return 0;
    *out = (ehr_bytes){pack->bytes.data + lo, hi - lo};
    return 1;
}
