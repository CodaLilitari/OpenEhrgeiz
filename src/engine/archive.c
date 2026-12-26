/* Copyright 2026 Andrei Kiralv. See LICENSE, LICENSE-ADDENDUM.md and NOTICE.
 * Format reference: tools/arcade_rom.py (decompress_lzss). See docs/native-port.md.
 * No CPU, ROM addresses, renderer, operating system or translation runtime here. */
#include "archive.h"

typedef struct bit_reader {
    const uint8_t *next;
    size_t available;
    uint32_t buffered;
    unsigned remaining;
    ehr_archive_result *result;
} bit_reader;

static int take(bit_reader *r, unsigned count, unsigned *value) {
    while (r->remaining < count) {
        if (!r->available) return 0;
        r->buffered = (r->buffered << 8) | *r->next++;
        r->available--;
        r->remaining += 8;
    }
    r->remaining -= count;
    *value = (r->buffered >> r->remaining) & ((1u << count) - 1u);
    if ((r->result->input_bits & 31u) + count > 32u) r->result->split_fields++;
    r->result->input_bits += count;
    return 1;
}

ehr_archive_status ehr_unpack_lzss(const uint8_t *input, size_t bytes, uint8_t *output, size_t capacity,
                                   uint8_t history[EHR_HISTORY], ehr_archive_result *result) {
    if (!input || !output || !history || !result) return EHR_ARCHIVE_ARGUMENT;
    *result = (ehr_archive_result){0};
    if (bytes < 4) return EHR_ARCHIVE_TRUNCATED;
    uint32_t length = (uint32_t)input[0] | (uint32_t)input[1] << 8 | (uint32_t)input[2] << 16 | (uint32_t)input[3] << 24;
    if (!length || length > capacity || length > 0x400000u) return EHR_ARCHIVE_SIZE;
    bit_reader reader = {input + 4, bytes - 4, 0, 0, result};
    unsigned write = 1;
    size_t produced = 0;
    while (produced < length) {
        unsigned literal, index = 0, value = 0, run = 1;
        if (!take(&reader, 1, &literal)) return EHR_ARCHIVE_TRUNCATED;
        if (literal) {
            if (!take(&reader, 8, &value)) return EHR_ARCHIVE_TRUNCATED;
            result->literals++;
        } else {
            if (!take(&reader, 10, &index) || !take(&reader, 4, &run)) return EHR_ARCHIVE_TRUNCATED;
            run += 2;
            result->matches++;
        }
        /* A match may refer to the bytes it is currently expanding. */
        while (run-- && produced < length) {
            uint8_t x = literal ? (uint8_t)value : history[index++ % EHR_HISTORY];
            history[write++ % EHR_HISTORY] = x;
            output[produced++] = x;
        }
    }
    result->size = produced;
    return EHR_ARCHIVE_OK;
}
