/* PlayStation and System 12 compatibility adapter. Copyright 2026 Andrei Kiralv. See NOTICE.
 * The engine works on bounded buffers. Addresses and virtual time stay on this side.
 * The observable contract and timing measurements are documented in docs/native-port.md. */
#include "runtime.h"
#include "engine/archive.h"
#include "engine/texture.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static enum { PORTABLE, CHECK, TRACE, REFERENCE } mode;
static unsigned calls, blocks;

void ehr_archive_init(void) {
    const char *option = psx_game_option("archive");
    calls = blocks = 0;
    if (!option || !strcmp(option, "native")) mode = PORTABLE;
    else if (!strcmp(option, "compare")) mode = CHECK;
    else if (!strcmp(option, "trace")) mode = TRACE;
    else if (!strcmp(option, "reference")) mode = REFERENCE;
    else psx_stop(PSX_STOP_ERROR, 0, "Use archive=native, compare, trace or reference");
}

/* Charge the translator's observed work on synthetic literal/match streams. A field
 * straddling a word costs more than two whole fields meeting at that boundary. */
static uint64_t service_time(const ehr_archive_result *s) {
    uint64_t n = s->size;
    return 38 + 27 * n - 19 * (n / 4) - (n % 4 == 0)
           + 24ull * s->literals + 55ull * s->matches + 30ull * ((s->input_bits + 31) / 32)
           + 13ull * s->split_fields;
}

static void advance(psx_cpu *c, uint32_t entry, uint64_t left) {
    /* Decoding can last most of a frame. Let the mixer consume its queued samples
     * before the next vblank fills its FIFO, and retain time spent in interrupts. */
    while (psx_next_event <= c->cycles + left) {
        uint64_t step = psx_next_event > c->cycles ? psx_next_event - c->cycles : 0;
        c->cycles += step;
        left -= step;
        psx_events(c, entry);
    }
    c->cycles += left;
}

void ehr_decode_archive(psx_cpu *c, psx_func reference, uint32_t entry) {
    if (mode == REFERENCE) { reference(c); return; }
    const uint32_t mask = 0x1fffffffu, ram = psx_ram_size();
    uint32_t dst = c->r[4] & mask, src = c->r[5] & mask, work = c->r[6];
    if (src >= ram || dst >= ram || src == dst || (work & mask) != 0x1f800000u) {
        if (mode == CHECK || mode == TRACE)
            psx_stop(PSX_STOP_ERROR, entry, "Unrecognized archive arguments %08x %08x %08x", c->r[4], c->r[5], work);
        reference(c);
        return;
    }
    uint32_t available = (src < dst ? dst : ram) - src;
    uint32_t capacity = (dst < src ? src : ram) - dst;
    uint8_t window[EHR_HISTORY];
    psx_guest_read(work, window, sizeof window);
    uint8_t *out = mode == CHECK ? malloc(capacity) : psx_ram + dst;
    if (!out) psx_stop(PSX_STOP_ERROR, entry, "Archive comparison allocation failed");
    ehr_archive_result stats;
    ehr_archive_status status = ehr_unpack_lzss(psx_ram + src, available, out, capacity, window, &stats);
    if (status != EHR_ARCHIVE_OK) {
        if (mode == CHECK) free(out);
        psx_stop(PSX_STOP_ERROR, entry, "Invalid archive at %08x (error %d)", c->r[5], (int)status);
    }
    calls++;
    if (mode == CHECK) {
        uint8_t actual[EHR_HISTORY];
        uint64_t start = c->cycles;
        reference(c);
        psx_guest_read(work, actual, sizeof actual);
        int match = c->r[2] == stats.size && !memcmp(actual, window, sizeof actual)
                    && !memcmp(out, psx_ram + dst, stats.size);
        free(out);
        if (!match) psx_stop(PSX_STOP_ERROR, entry, "Archive difference on call %u", calls);
        fprintf(stderr, "[archive] match %u bytes=%u service=%llu elapsed=%llu\n", calls, (unsigned)stats.size,
                (unsigned long long)service_time(&stats), (unsigned long long)(c->cycles - start));
        return;
    }
    if (mode == TRACE) fprintf(stderr, "[archive] native %u bytes=%u\n", calls, (unsigned)stats.size);
    psx_guest_write(work, window, sizeof window);
    c->r[2] = (uint32_t)stats.size;
    advance(c, entry, service_time(&stats));
}

/* Service time for a DF0B block. Counts from synthetic run lengths, cache
 * references and word boundaries. Interrupt service time is handled separately. */
static unsigned texture_time(const ehr_texture_block *b, unsigned extra) {
    static const unsigned per_symbol[] = {0, 20, 28, 22, 32, 23, 33};
    static const unsigned per_run[] = {0, 14, 14, 7, 7, 5, 5};
    unsigned mode = b->mode, full = b->size == EHR_BLOCK_BYTES;
    if (!b->size) return 123;
    if (!mode) return 137 + full + 6 * (b->size / 4) + 12 * (b->consumed / 4);
    unsigned cost = 158 + full + 2 * (extra < 4) + 10 * (b->consumed / 4);
    cost += mode < 5 ? b->size * 4 : b->size * 5 / 2;
    cost += per_symbol[mode] * b->symbols + per_run[mode] * b->runs + 2 * b->long_runs;
    cost += (mode <= 2 ? 6 : 3) * b->pairs;
    if (mode <= 2)
        cost += 4 * b->high_nibbles + 6 * b->high_odd + 5 * b->low_singles + 6 * b->low_pairs;
    if (mode == 3 || mode == 4) cost -= 2 * b->short_runs;
    if (mode == 4 || mode == 6) cost += 6 * b->hits;
    return cost;
}

static void texture_fallback(psx_cpu *c, psx_func reference, uint32_t entry) {
    if (mode == CHECK || mode == TRACE)
        psx_stop(PSX_STOP_ERROR, entry, "Unhandled texture block %u at %08x -> %08x, stack %08x",
                 blocks + 1, c->r[4], c->r[5], c->r[29]);
    reference(c);
}

void ehr_decode_texture(psx_cpu *c, psx_func reference, uint32_t entry) {
    if (mode == REFERENCE) { reference(c); return; }
    /* Only the observed scratchpad layout is enabled. Leave unfamiliar callers
     * entirely to the original before modifying any guest memory. */
    const uint32_t base = 0x1f800000u, ctrl = c->r[4], dst = c->r[5];
    uint32_t state[27];
    if (ctrl < base || ctrl > base + 1024 - sizeof state - EHR_BLOCK_BYTES ||
        dst != ctrl + sizeof state) {
        texture_fallback(c, reference, entry);
        return;
    }
    psx_guest_read(ctrl, state, sizeof state);
    uint32_t src = state[0] & 0x1fffffffu;
    ehr_texture_stream stream = {state[8], state[1], state[2] | ((uint64_t)state[3] << 32), {0}};
    memcpy(stream.cache, state + 9, sizeof stream.cache);
    uint8_t output[EHR_BLOCK_BYTES];
    ehr_texture_block block;
    if (src >= psx_ram_size() || !ehr_unpack_texture_block(&stream, psx_ram + src, psx_ram_size() - src,
                                                           output, &block)) {
        texture_fallback(c, reference, entry);
        return;
    }
    unsigned cost = texture_time(&block, state[1]);
    state[0] += block.consumed;
    state[1] = stream.extra;
    state[2] = (uint32_t)stream.queue;
    state[3] = (uint32_t)(stream.queue >> 32);
    state[8] = stream.remaining;
    memcpy(state + 9, stream.cache, sizeof stream.cache);
    ++blocks;
    if (mode == CHECK) {
        uint32_t actual[27];
        uint8_t bytes[EHR_BLOCK_BYTES];
        uint64_t start = c->cycles;
        reference(c);
        psx_guest_read(ctrl, actual, sizeof actual);
        psx_guest_read(dst, bytes, block.size);
        if (c->r[2] != block.size || c->r[3] != stream.extra || memcmp(state, actual, sizeof state)
                || memcmp(bytes, output, block.size))
            psx_stop(PSX_STOP_ERROR, entry, "Texture difference on block %u (mode %u)", blocks, block.mode);
        fprintf(stderr, "[texture] match %u bytes=%u mode=%u service=%u elapsed=%llu\n", blocks, block.size,
                block.mode, cost, (unsigned long long)(c->cycles - start));
        return;
    }
    if (mode == TRACE)
        fprintf(stderr, "[texture] native %u bytes=%u mode=%u\n", blocks, block.size, block.mode);
    /* Only commit the public stream state, block and return values. */
    psx_guest_write(ctrl, state, sizeof state);
    psx_guest_write(dst, output, block.size);
    c->r[2] = block.size;
    c->r[3] = stream.extra;
    c->r[5] += block.size;
    advance(c, entry, cost);
}
