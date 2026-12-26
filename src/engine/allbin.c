/* Copyright 2026 Andrei Kiralv. See LICENSE, LICENSE-ADDENDUM.md and NOTICE. */
#include "allbin.h"
#include <string.h>

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int ehr_allbin_parse(ehr_allbin_index *index, const uint8_t *toc, size_t length, uint64_t file_bytes) {
    if (!index || !toc || length < EHR_ALLBIN_HEADER || memcmp(toc, "EZAT", 4) || le32(toc + 4) != 1)
        return 0;
    index->start = le32(toc + 8);
    index->original = le32(toc + 12);
    index->sectors = le32(toc + 16);
    index->count = le32(toc + 20);
    if (!index->original || index->original >= index->sectors ||
        (uint64_t)index->sectors * EHR_ALLBIN_SECTOR != file_bytes ||
        !index->count || index->count > EHR_ALLBIN_ENTRIES ||
        length != EHR_ALLBIN_HEADER + EHR_ALLBIN_RECORD * index->count)
        return 0;
    for (uint32_t i = 0; i < index->count; ++i) {
        const uint8_t *p = toc + EHR_ALLBIN_HEADER + EHR_ALLBIN_RECORD * i;
        ehr_allbin_entry *e = &index->entries[i];
        *e = (ehr_allbin_entry){le32(p), le32(p + 4), le32(p + 8), le32(p + 12)};
        if (e->id >= EHR_ALLBIN_ENTRIES || e->flags > 255 || !e->size ||
            e->sector < index->original || e->sector >= index->sectors ||
            (uint64_t)e->sector * EHR_ALLBIN_SECTOR + e->size > file_bytes)
            return 0;
        for (uint32_t j = 0; j < i; ++j) {
            const ehr_allbin_entry *prev = &index->entries[j];
            uint64_t a = (uint64_t)e->sector * EHR_ALLBIN_SECTOR;
            uint64_t b = (uint64_t)prev->sector * EHR_ALLBIN_SECTOR;
            if (e->id == prev->id || (a < b + prev->size && b < a + e->size))
                return 0;
        }
    }
    return 1;
}
