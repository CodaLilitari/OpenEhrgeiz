/* Copyright 2026 Andrei Kiralv. See LICENSE, LICENSE-ADDENDUM.md and NOTICE.
 * DF0B as documented by tools/arcade_rom.py. See docs/native-port.md. */
#include "texture.h"
#include <string.h>

typedef struct bits {
    const uint8_t *p;
    size_t remaining;
    uint64_t queue;
    unsigned extra;
    int failed;
} bits;

static uint32_t read_bits(bits *b, unsigned width) {
    if (b->failed) return 0;
    uint32_t value = (uint32_t)(b->queue & ((UINT64_C(1) << width) - 1));
    b->queue >>= width;
    if (b->extra < width) {
        if (b->remaining < 4) {
            b->failed = 1;
            return 0;
        }
        uint32_t word = (uint32_t)b->p[0] | (uint32_t)b->p[1] << 8 |
                        (uint32_t)b->p[2] << 16 | (uint32_t)b->p[3] << 24;
        b->p += 4;
        b->remaining -= 4;
        b->extra += 32;
        b->queue |= (uint64_t)word << (b->extra - width);
    }
    b->extra -= width;
    return value;
}

static unsigned run_length(bits *b, ehr_texture_block *block) {
    if (!read_bits(b, 1)) return 1;
    if (!read_bits(b, 1)) {
        ++block->pairs;
        return 2;
    }
    ++block->runs;
    unsigned count = read_bits(b, 4);
    if (!count) {
        count = read_bits(b, 8);
        ++block->long_runs;
    }
    if (count <= 4) ++block->short_runs;
    return count;
}

static void put_word(uint8_t *out, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) out[i] = (uint8_t)(value >> (8 * i));
}

int ehr_unpack_texture_block(ehr_texture_stream *stream, const uint8_t *next, size_t bytes,
                             uint8_t output[EHR_BLOCK_BYTES], ehr_texture_block *block) {
    if (!stream || !next || !output || !block || stream->extra > 31 ||
        stream->queue >> (32 + stream->extra) || (stream->remaining & 3)) return 0;
    *block = (ehr_texture_block){0};
    if (!stream->remaining) return 1;
    block->size = stream->remaining < EHR_BLOCK_BYTES ? stream->remaining : EHR_BLOCK_BYTES;
    bits b = {next, bytes, stream->queue, stream->extra, 0};
    unsigned mode = block->mode = read_bits(&b, 4);
    if (mode > 6 || b.failed) return 0;
    if (mode == 0) {
        for (unsigned at = 0; at < block->size; at += 4) put_word(output + at, read_bits(&b, 32));
        if (b.failed) return 0;
    } else {
        unsigned width = 4u << ((mode - 1) / 2);   /* 4, 8 or 16 bits per symbol */
        unsigned slots = 1u << (width / 4);
        unsigned cursor = 0;
        uint32_t cache[EHR_CACHE_SLOTS];
        memcpy(cache, stream->cache, sizeof cache);
        unsigned count = block->size * 8 / width;
        for (unsigned at = 0; at < count;) {
            unsigned run = run_length(&b, block);
            if (b.failed || !run || run > count - at) return 0;
            ++block->symbols;
            if (width == 4) {
                if (at & 1) {
                    ++block->high_nibbles;
                    block->high_odd += run & 1;
                } else {
                    block->low_singles += run == 1;
                    block->low_pairs += run == 2;
                }
            }
            uint32_t value;
            if (mode & 1) value = read_bits(&b, width);
            else {
                cursor = (cursor + 1) % slots;
                if (read_bits(&b, 1)) {
                    unsigned index = width == 4 ? cursor : read_bits(&b, width / 4);
                    value = cache[index];
                    ++block->hits;
                } else value = read_bits(&b, width);
                cache[cursor] = value;
            }
            if (b.failed) return 0;
            for (unsigned end = at + run; at < end; ++at) {
                if (width == 4) {
                    if (at & 1) output[at / 2] |= (uint8_t)(value << 4);
                    else output[at / 2] = (uint8_t)(value & 15u);
                } else if (width == 8) output[at] = (uint8_t)value;
                else {
                    output[at * 2] = (uint8_t)value;
                    output[at * 2 + 1] = (uint8_t)(value >> 8);
                }
            }
        }
        memcpy(stream->cache, cache, sizeof cache);
    }
    block->consumed = (unsigned)(bytes - b.remaining);
    stream->extra = b.extra;
    stream->queue = b.queue;
    stream->remaining -= block->size;
    return 1;
}
