/* Portable keyframe reader and integer sampler for US EZ00 combat clips.
 * Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "motion.h"
#include "numeric.h"
#include <string.h>

enum { BASE = EHR_EZ_DATA_OFFSET, MAX_CLIPS = 1024 };

/* US ALLBIN 454 uses uncompressed cubic curves instead of the body
 * motion bitstream. Each key spans eight bytes. The type and count
 * occupy the unused incoming slope of the first key, and the final
 * key omits its outgoing slope. Times are in 1/128ths of a tick. */
static int staff_curve(ehr_bytes data, size_t pos, int time, int16_t *out) {
    if (pos < 4 || pos > data.length || data.length-pos < 2) return 0;
    const uint8_t *key = data.data+(pos-4);
    unsigned count = key[5];
    if (key[4] != 0 || count < 2 || count > 127 || (count-1)*8 > data.length-pos-2) return 0;
    int start = ehr_s16(ehr_u16(key)), value = ehr_s16(ehr_u16(key+2));
    for (unsigned i = 1; i < count && time > start; ++i) {
        int end = ehr_s16(ehr_u16(key+8)), next = ehr_s16(ehr_u16(key+10));
        if (end <= start) return 0;
        if (time < end) {
            int t = ((time-start)*4096)/(end-start);
            int left = ehr_s16(ehr_u16(key+6)), right = ehr_s16(ehr_u16(key+12));
            int delta = next-value;
            int a = left+right-2*delta, b = 3*delta-2*left-right;
            int u = b + (int)ehr_down((int64_t)t*a,12);
            int v = left + (int)ehr_down((int64_t)t*u,12);
            value += (int)ehr_down((int64_t)t*v,12);
            break;
        }
        start = end;
        value = next;
        key += 8;
    }
    *out = ehr_s16(value);
    return 1;
}

int ehr_staff_angles(ehr_bytes data, unsigned track, unsigned tick, int16_t angles[3]) {
    if (!data.data || !angles || track >= 6 || tick >= 255 || data.length < 16 ||
        ehr_u16(data.data) != 6) return 0;
    size_t start = 2+track*2, end = start+2;
    start += ehr_u16(data.data+start);
    end += ehr_u16(data.data+end);
    if (start < 16 || end < start+22 || end > data.length) return 0;
    const uint8_t *p = data.data+start;
    if (ehr_u16(p) != 1 || ehr_u16(p+2) != 4 || ehr_u16(p+4) != end-start-4 ||
        ehr_u16(p+6) != 63 || ehr_u16(p+8)) return 0;
    ehr_bytes block = {p,end-start};
    for (unsigned i = 0; i < 3; ++i) {
        unsigned pos = 10+2*i;
        size_t curve = pos + ehr_u16(p+pos);
        if (curve < 26 || !staff_curve(block,curve,(int)(tick+1)*128,angles+i)) return 0;
    }
    return 1;
}

int ehr_motion_read_tables(ehr_bytes data, ehr_motion_tables *out) {
    if (!out || !data.data || data.length < EHR_EZ_DATA_BYTES) return 0;
    const uint8_t *p = data.data + (0xdae40 - BASE);
    if (ehr_u32(p) != EHR_CHANNELS) return 0;
    memset(out, 0, sizeof *out);
    /* US EZ00 0x8002fd40 and 0x80030e70 use different word counts
     * for the control list and the timed effects that follow it. */
    for (unsigned i = 0; i < EHR_MASKS; ++i)
        out->ignore_masks[i] = ehr_u32(data.data + (0xd3f9c - BASE) + 4*i);
    memcpy(out->option_words, data.data + (0xcee6b - BASE), 0x49);
    memcpy(out->option_words+0x80, data.data + (0xceeb4 - BASE), 0x55);
    for (unsigned i = 0; i < 4; ++i) {
        unsigned n = ehr_u32(p + 4 + 4*i);
        if (!n || n > EHR_CHANNELS || n % 3) return 0;
        out->split[i] = (uint8_t)n;
    }
    const uint8_t *desc = data.data + (0xdaeb4 - BASE);
    const uint8_t *end = data.data + (0xdafbc - BASE);
    for (unsigned i = 0; i < EHR_CHANNELS; ++i) {
        if (desc == end || *desc > 3) return 0;
        unsigned kind = out->selector[i] = *desc++;
        unsigned n = kind < 2 ? 1 : kind == 2 ? 4 : 0;
        if (n > (unsigned)(end - desc)) return 0;
        for (unsigned j = 0; j < n; ++j) {
            if (*desc > 7) return 0;
            out->choices[i][j] = *desc++;
        }
    }
    if (desc != end) return 0;
    /* Expand the low-bit-first prefix sets. Every six-bit window must have
     * exactly one interpretation, including short codes with long payloads. */
    for (unsigned i = 0; i < 7; ++i) {
        uint32_t address = ehr_u32(p + 0x34 + 4*i);
        size_t at = address - (UINT32_C(0x8000f800) + BASE);
        unsigned assigned = 0;
        if (at < 0xdafbc - BASE) return 0;
        while (assigned != 64) {
            if (at > EHR_EZ_DATA_BYTES - 10) return 0;
            const uint8_t *row = data.data + at;
            unsigned pat = row[0], len = row[1], bits = ehr_u16(row + 2);
            if (!len || len > 6 || pat >= (1u << len) || bits > 16 ||
                ehr_u16(row + 4) != (1u << bits) - 1) return 0;
            for (unsigned k = pat; k < 64; k += 1u << len) {
                ehr_code *code = &out->codes[i][k];
                if (code->prefix) return 0;
                *code = (ehr_code){(uint8_t)len, (uint8_t)bits, ehr_s16(ehr_u16(row + 6))};
                ++assigned;
            }
            at += 10;
        }
    }
    return 1;
}

int ehr_motion_open(const ehr_catalog *assets, unsigned record, ehr_motion_bank *out) {
    ehr_asset asset;
    ehr_pack pack;
    ehr_bytes ids, clips;
    if (!out || record < 293 || record > 330 ||
        !ehr_catalog_read(assets, record, &asset) || !ehr_pack_open(asset.bytes, &pack) ||
        !ehr_pack_at(&pack, 1, &ids) || !ehr_pack_at(&pack, 2, &clips) ||
        ids.length < 4 || clips.length < 16) return 0;
    unsigned count = ehr_u32(clips.data), base = ehr_u16(ids.data);
    if (!count || count > MAX_CLIPS || clips.length < 4 + count*4 ||
        ids.length < 4 + count*4 || base + count + 1 != ehr_u16(ids.data + 2)) return 0;
    size_t pos = 4 + count*4;
    for (unsigned i = 0; i < count; ++i) {
        unsigned start = ehr_u32(clips.data + 4 + 4*i);
        if (start < pos || (!i && start != pos) || start > clips.length - 16) return 0;
        pos = (size_t)start + 16;
    }
    *out = (ehr_motion_bank){.clips = clips, .count = count, .first_id = base + 1};
    if (record == 293) {
        if (!ehr_catalog_read(assets, 331, &asset) || asset.bytes.length < 8 + count*4) return 0;
        out->offsets = asset.bytes;
        if (!ehr_catalog_read(assets, 332, &asset)) return 0;
        out->deltas = asset.bytes;
    }
    return 1;
}

typedef struct bit_reader {
    const uint8_t *p;
    size_t bytes;
    unsigned shift;
    int error;
} bit_reader;

/* At most 16 bits requested, possibly starting seven bits into a byte. */
static unsigned peek(const bit_reader *r) {
    unsigned v = r->bytes ? r->p[0] : 0;
    if (r->bytes > 1) v |= (unsigned)r->p[1] << 8;
    if (r->bytes > 2) v |= (unsigned)r->p[2] << 16;
    return v >> r->shift;
}

static unsigned take(bit_reader *r, unsigned n) {
    if (r->error || n > 16 || (n + r->shift + 7)/8 > r->bytes) {
        r->error = 1;
        return 0;
    }
    unsigned v = peek(r) & ((1u << n) - 1);
    unsigned used = r->shift + n;
    r->p += used / 8;
    r->bytes -= used / 8;
    r->shift = used % 8;
    return v;
}

static int number(bit_reader *r, const ehr_motion_tables *t, unsigned set) {
    ehr_code c = t->codes[set][peek(r) & 63];
    if (!c.prefix || c.prefix > 6) r->error = 1;
    take(r, c.prefix);
    return c.bias + (int)take(r, c.bits);
}

static int16_t slope(bit_reader *r, const ehr_motion_tables *t, int position, unsigned kind) {
    if (kind != 7) return 0;
    return ehr_s16(position ? number(r, t, 5) : (int)take(r, 16));
}

static int selectors(bit_reader *r, const ehr_motion_tables *t, ehr_clip *out, unsigned count) {
    take(r, 8);
    for (unsigned i = 0; i < count; ++i) {
        unsigned v;
        switch (t->selector[i]) {
        case 0: v = t->choices[i][0]; break;
        case 1: v = take(r, 1) ? take(r, 3) : t->choices[i][0]; break;
        case 2: v = t->choices[i][take(r, 2)]; break;
        case 3: v = take(r, 3); break;
        default: return 0;
        }
        if (v > 7) return 0;
        out->curve[i].kind = (uint8_t)v;
    }
    /* Overrides are stored in runs of at most seven channel/value pairs. */
    for (unsigned run; (run = take(r, 3)) != 0;) {
        for (unsigned j = 0; j < run; ++j) {
            unsigned i = take(r, 7);
            if (i >= count) return 0;
            out->curve[i].kind = (uint8_t)take(r, 3);
        }
    }
    return !r->error;
}

static int follow_deltas(const ehr_motion_bank *bank, unsigned index, bit_reader *r) {
    if (!bank->offsets.data || !bank->deltas.data ||
        bank->offsets.length < index*4 + 12) return 0;
    const uint8_t *p = bank->offsets.data + 4 + 4*index;
    unsigned lo = ehr_u32(p), hi = ehr_u32(p + 4);
    if (lo >= hi || hi > bank->deltas.length) return 0;
    *r = (bit_reader){.p = bank->deltas.data + lo, .bytes = hi - lo};
    return 1;
}

int ehr_motion_decode(const ehr_motion_tables *t, const ehr_motion_bank *bank,
                      unsigned index, ehr_clip *out) {
    if (!t || !out || !bank || !bank->clips.data || index >= bank->count ||
        bank->count > MAX_CLIPS || bank->clips.length < 4 + bank->count*4) return 0;
    const uint8_t *p = bank->clips.data + 4 + 4*index;
    size_t lo = ehr_u32(p);
    size_t hi = index + 1 == bank->count ? bank->clips.length : ehr_u32(p + 4);
    if (lo < 4 + 4*bank->count || lo > hi || hi > bank->clips.length || hi - lo < 16) return 0;
    const uint8_t *src = bank->clips.data + lo;
    unsigned ticks = src[2], flags = src[6], channels = src[7]*8/3;
    unsigned widths = src[8], aux = src[9], interior = ehr_u16(src + 10);
    if (ehr_u16(src) != 0x400 || ticks < 2 || !channels || channels > EHR_CHANNELS ||
        (flags & 7) >= 4 || widths > EHR_CHANNELS + 1 || aux > EHR_AUX ||
        src[3] != 5 + src[7] + widths) return 0;
    static const uint8_t packed_lengths[] = {24, 27, 26, 27};
    if (src[7] != packed_lengths[flags & 7]) return 0;
    unsigned split = t->split[flags & 7];
    if (!split || split > channels) return 0;
    memset(out, 0, sizeof *out);
    out->ticks = ticks;
    out->flags = flags;
    out->auxiliary = aux;
    bit_reader r = {.p = src + 16, .bytes = hi - lo - 16};
    if (!selectors(&r, t, out, channels)) return 0;

    unsigned bits = 4, counts[EHR_CHANNELS + 1];
    while ((1u << bits) <= ticks) ++bits;
    for (unsigned i = 0; i < widths; ++i) counts[i] = take(&r, bits);

    /* Each tick owns a LIFO list of channels whose next key is due to be
     * decoded. A channel can have only one pending interval at a time. */
    unsigned head[256] = {0}, next[EHR_CHANNELS], written[EHR_CHANNELS];
    unsigned dynamic = 0, total = 0;
    for (unsigned i = 0; i < channels; ++i) {
        ehr_curve *c = &out->curve[i];
        if (c->kind < 4) continue;
        unsigned n = 1;
        if (c->kind > 4) {
            if (dynamic >= widths) return 0;
            n = counts[dynamic++] + 2;
            if (n > ticks) return 0;
            total += n - 2;
            next[i] = head[0];
            head[0] = i + 1;
        }
        if (n > EHR_KEYS - out->keys) return 0;
        c->start = (uint16_t)out->keys;
        c->count = (uint16_t)n;
        ehr_key *k = &out->key[c->start];
        k->value = ehr_s16(number(&r, t, i < split ? i % 3 : 3));
        k->tangent = slope(&r, t, i < split, c->kind);
        written[i] = 1;
        out->keys += n;
    }
    if (dynamic + (flags >> 7) != widths || total != interior) return 0;
    for (unsigned i = 0; i < aux; ++i) out->aux[i] = ehr_s16(take(&r, 16));
    if (r.shift) take(&r, 8 - r.shift);
    out->external = take(&r, 8);
    if (r.error || out->external > 1 || (out->external && !follow_deltas(bank, index, &r))) return 0;

    for (unsigned tick = 0; tick + 1 < ticks; ++tick) {
        while (head[tick]) {
            unsigned i = head[tick] - 1;
            head[tick] = next[i];
            const ehr_curve *c = &out->curve[i];
            ehr_key *k = &out->key[c->start + written[i]++];
            k->value = ehr_s16(k[-1].value + number(&r, t, i < split ? 4 : 6));
            k->tangent = slope(&r, t, i < split, c->kind);
            unsigned when = ticks - 1;
            if (written[i] < c->count) {
                when = take(&r, bits);
                if (when <= tick || when >= ticks - 1) return 0;
                next[i] = head[when];
                head[when] = i + 1;
            }
            if (r.error) return 0;
            k->tick = (uint8_t)when;
        }
    }
    return 1;
}

/* Nonlinear segments use a signed, precision-reduced Hermite polynomial.
 * All products are wide until the motion format's 32-bit quotient step. */
static int64_t quotient(int64_t numerator, int64_t denominator) {
    int64_t v = ehr_s32(numerator);
    return denominator ? v / denominator : v < 0 ? 1 : -1;
}

static int16_t interval(unsigned kind, const ehr_key *a, const ehr_key *b, unsigned tick) {
    int64_t x = tick - a->tick, n = b->tick - a->tick;
    int diff = a->value - b->value;
    if (kind == 5) return ehr_s16(a->value - x*diff/n);
    unsigned scale = (unsigned)((x >> 6) + (n >> 6));
    unsigned extra = kind == 7 ? (unsigned)(diff < 0 ? -diff : diff) >> 12 : 0;
    int64_t poly = ehr_down(x*x*(2*x - 3*n), scale);
    int64_t value = a->value + quotient(poly * ehr_down(diff, extra), n*n*n >> (scale + extra));
    if (kind == 7) {
        int64_t tangent = x*(x*(a->tangent + b->tangent) - n*a->tangent);
        value += quotient(ehr_down(tangent, scale)*(x - n), n*n >> scale);
    }
    return ehr_s16(value);
}

int ehr_motion_sample(const ehr_clip *clip, unsigned tick, ehr_sample *out) {
    static const int16_t constants[4] = {0, 1024, -1024, 2048};
    if (!clip || !out || tick >= clip->ticks || clip->ticks > 255 || clip->keys > EHR_KEYS) return 0;
    for (unsigned i = 0; i < EHR_CHANNELS; ++i) {
        const ehr_curve *c = &clip->curve[i];
        if (c->kind < 4) {
            out->channel[i] = constants[c->kind];
            continue;
        }
        if (c->kind > 7 || !c->count || c->start + c->count > clip->keys) return 0;
        const ehr_key *keys = clip->key + c->start;
        if (keys->tick) return 0;
        if (c->kind == 4 || !tick) {
            out->channel[i] = keys->value;
            continue;
        }
        unsigned lo = 0, hi = c->count - 1;
        if (!hi || keys[hi].tick + 1u != clip->ticks) return 0;
        while (lo + 1 < hi) {
            unsigned mid = (lo + hi) / 2;
            if (keys[mid].tick < tick) lo = mid;
            else hi = mid;
        }
        if (keys[hi].tick < tick || keys[lo].tick >= tick) return 0;
        out->channel[i] = tick == keys[hi].tick ? keys[hi].value :
                          interval(c->kind, keys + lo, keys + hi, tick);
    }
    return 1;
}
