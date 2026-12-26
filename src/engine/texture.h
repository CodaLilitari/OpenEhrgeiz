/* DreamFactory block textures. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_TEXTURE_H
#define EHR_TEXTURE_H

#include <stddef.h>
#include <stdint.h>

enum { EHR_BLOCK_BYTES = 256, EHR_CACHE_SLOTS = 16 };

/* The low 32 + extra bits are already in the queue, least significant bit first.
 * Start a DF0B stream with its 24-bit length, one LE word and zeroed cache/extra.
 * State is independent of the memory layout of either game executable. */
typedef struct ehr_texture_stream {
    uint32_t remaining;
    unsigned extra;
    uint64_t queue;
    uint32_t cache[EHR_CACHE_SLOTS];
} ehr_texture_stream;

/* Block statistics let a caller account for the work without parsing a second time. */
typedef struct ehr_texture_block {
    unsigned size, consumed, mode;
    unsigned symbols, pairs, runs, long_runs, hits, short_runs;
    unsigned high_nibbles, high_odd, low_singles, low_pairs;
} ehr_texture_block;

/* Decode up to 256 bytes of a word-aligned texture. next starts after the queued
 * input. On success advance next by block->consumed before the next call.
 * A zero-sized block signals end of stream. Reject invalid or truncated input
 * without advancing the stream. Output and statistics are unspecified on error. */
int ehr_unpack_texture_block(ehr_texture_stream *stream, const uint8_t *next, size_t bytes,
                             uint8_t output[EHR_BLOCK_BYTES], ehr_texture_block *block);
#endif
