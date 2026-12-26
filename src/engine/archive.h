/* Portable DreamFactory archive reader. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_ARCHIVE_H
#define EHR_ARCHIVE_H

#include <stddef.h>
#include <stdint.h>

enum { EHR_HISTORY = 1024 };

typedef struct ehr_archive_result {
    size_t size, input_bits;
    uint32_t literals, matches, split_fields;
} ehr_archive_result;

typedef enum ehr_archive_status {
    EHR_ARCHIVE_OK, EHR_ARCHIVE_ARGUMENT, EHR_ARCHIVE_SIZE, EHR_ARCHIVE_TRUNCATED
} ehr_archive_status;

/* Read a little-endian length followed by MSB-first tokens. All buffers are caller-owned,
 * non-overlapping, and accessible for the indicated length. Seed history with zero for
 * a fresh stream. History and output are unspecified on failure. No game runtime required. */
ehr_archive_status ehr_unpack_lzss(const uint8_t *input, size_t bytes, uint8_t *output, size_t capacity,
                                   uint8_t history[EHR_HISTORY], ehr_archive_result *result);
#endif
