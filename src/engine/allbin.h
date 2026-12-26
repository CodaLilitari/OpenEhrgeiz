/* Local ALLBIN extension index. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_ALLBIN_H
#define EHR_ALLBIN_H

#include <stddef.h>
#include <stdint.h>

enum {
    EHR_ALLBIN_SECTOR = 2048,
    EHR_ALLBIN_ENTRIES = 576,
    EHR_ALLBIN_HEADER = 24,
    EHR_ALLBIN_RECORD = 16,
    EHR_ALLBIN_MAX_TOC = EHR_ALLBIN_HEADER + EHR_ALLBIN_ENTRIES * EHR_ALLBIN_RECORD
};

typedef struct ehr_allbin_entry {
    uint32_t id, sector, size, flags;
} ehr_allbin_entry;

typedef struct ehr_allbin_index {
    uint32_t start, original, sectors, count;
    ehr_allbin_entry entries[EHR_ALLBIN_ENTRIES];
} ehr_allbin_index;

/* Read an EZAT v1 index from a locally built pack. sector is relative to
 * the pack file. Each override lives entirely in the appended part.
 * Returns 1 on success. Discard index on error. */
int ehr_allbin_parse(ehr_allbin_index *index, const uint8_t *toc, size_t length, uint64_t file_bytes);

#endif
