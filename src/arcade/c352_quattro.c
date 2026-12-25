/* OpenEhrgeiz: clean-room Namco C352 PCM synthesizer and Quattro sequencer (C11).
 *
 * Clean-room implementation based on public C352 hardware documentation and
 * binary disassembly of Ehrgeiz System 12's H8/3002 Quattro Ver 2.05 program.
 * Zero retail data embedded; reads all tables, sequences, and PCM samples
 * strictly from caller-supplied ROM buffers at runtime.
 */
#include "c352_quattro.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---- Safe ROM access helpers ------------------------------------------------ */

static inline uint8_t rom_u8(const uint8_t *rom, size_t sz, uint32_t addr) {
    return (addr < sz) ? rom[addr] : 0u;
}

static inline uint16_t rom_le16(const uint8_t *rom, size_t sz, uint32_t addr) {
    return (uint16_t)rom_u8(rom, sz, addr) | ((uint16_t)rom_u8(rom, sz, addr + 1u) << 8);
}

static inline uint16_t rom_be16(const uint8_t *rom, size_t sz, uint32_t addr) {
    return ((uint16_t)rom_u8(rom, sz, addr) << 8) | (uint16_t)rom_u8(rom, sz, addr + 1u);
}

static inline uint8_t seq_u8(const c352_quattro *q, uint8_t bank, uint16_t pc) {
    return rom_u8(q->sub_rom, q->sub_size, ((uint32_t)bank << 16) | pc);
}

static inline uint16_t seq_le16(const c352_quattro *q, uint8_t bank, uint16_t pc) {
    return (uint16_t)seq_u8(q, bank, pc) | ((uint16_t)seq_u8(q, bank, (uint16_t)(pc + 1u)) << 8);
}

/* Lookup tables embedded in sub_h83002.bin (ROM bank 0) */
enum {
    TBL_LFO_WAVE   = 0x6EB0u,
    TBL_ENV_RATE   = 0x7010u,
    TBL_PAN_CURVE  = 0x7110u,
    TBL_VOL_EXP    = 0x7150u,
    TBL_PITCH_SEMI = 0x7250u,
};

/* ---- C352 8-bit mu-law decode (public standard C352 J-law curve) ----------- */

static int16_t c352_decode_mulaw(uint8_t b) {
    int sign = (b & 0x80u) ? -1 : 1;
    int exp  = (b >> 4) & 7;
    int mant = b & 15;
    int mag  = ((mant << 3) + 0x84) << exp;
    mag -= 0x84;
    int val = sign * mag;
    if (val > 32767) val = 32767;
    if (val < -32768) val = -32768;
    return (int16_t)val;
}

static inline int16_t c352_fetch_sample(const c352_chip *chip, const c352_voice *v, uint32_t addr) {
    if (!chip->wave_rom || chip->wave_size == 0) return 0;
    uint8_t raw = chip->wave_rom[addr & chip->wave_mask];
    if (v->flags & C352_FLG_MULAW) {
        return c352_decode_mulaw(raw);
    }
    return (int16_t)((int8_t)raw) * 256;
}

/* ---- C352 PCM chip core ----------------------------------------------------- */

void c352_chip_init(c352_chip *chip, const uint8_t *wave_rom, size_t wave_size) {
    memset(chip, 0, sizeof *chip);
    chip->wave_rom = wave_rom;
    chip->wave_size = wave_size;
    /* Compute power-of-two mask (8 MB -> 0x7FFFFF) */
    uint32_t mask = 0;
    if (wave_size > 0) {
        size_t p = 1;
        while (p < wave_size) p <<= 1;
        mask = (uint32_t)(p - 1);
        if (mask >= wave_size) mask = (uint32_t)(wave_size - 1);
    }
    chip->wave_mask = mask;
    chip->lfsr = 0x1234u;
}

void c352_chip_keyon_flush(c352_chip *chip) {
    for (int i = 0; i < C352_NUM_VOICES; i++) {
        c352_voice *v = &chip->v[i];
        if (v->flags & C352_FLG_KEYOFF) {
            v->flags &= (uint16_t)~(C352_FLG_BUSY | C352_FLG_KEYOFF | C352_FLG_KEYON);
            v->link_active = 0;
        } else if (v->flags & C352_FLG_KEYON) {
            v->flags = (uint16_t)((v->flags & ~(C352_FLG_KEYON | C352_FLG_LOOPHIST)) | C352_FLG_BUSY);
            v->pos = ((uint32_t)(v->wave_bank & 0xFFu) << 16) | v->wave_start;
            v->frac = 0;
            v->moved = 0;
            v->prev_sample = 0;
            v->cur_sample = c352_fetch_sample(chip, v, v->pos);
        }
    }
}

static void c352_advance_linked_segment(c352_voice *v, const uint8_t *sub_rom, size_t sub_size) {
    if (!v->link_active || !sub_rom || v->link_rec_ptr == 0) {
        v->flags &= (uint16_t)~C352_FLG_BUSY;
        return;
    }
    /* Next 8-byte segment at link_rec_ptr: bank(u16), flags(u16), start(u16), end(u16), [loop(u16) if LOOP & !LINK] */
    uint16_t p = v->link_rec_ptr;
    uint16_t bank  = rom_le16(sub_rom, sub_size, p + 0u);
    uint16_t flg   = rom_le16(sub_rom, sub_size, p + 2u);
    uint16_t start = rom_le16(sub_rom, sub_size, p + 4u);
    uint16_t end   = rom_le16(sub_rom, sub_size, p + 6u);
    uint16_t loop  = start;
    if ((flg & C352_FLG_LOOP) && !(flg & C352_FLG_LINK)) {
        loop = rom_le16(sub_rom, sub_size, p + 8u);
    }

    v->wave_bank  = bank;
    v->wave_start = start;
    v->wave_end   = end;
    v->wave_loop  = loop;
    v->flags      = (uint16_t)((flg & 0x003Fu) | C352_FLG_BUSY | C352_FLG_LOOPHIST);
    v->pos        = ((uint32_t)(bank & 0xFFu) << 16) | start;
    v->moved      = 0;

    if (flg & C352_FLG_LINK) {
        v->link_rec_ptr = (uint16_t)(p + 8u);
        v->link_active = 1;
    } else {
        v->link_active = 0;
    }
}

void c352_chip_step_stereo(c352_chip *chip, const uint8_t *sub_rom, size_t sub_size,
                           int32_t *out_l, int32_t *out_r) {
    int32_t sum_l = 0;
    int32_t sum_r = 0;

    for (int i = 0; i < C352_NUM_VOICES; i++) {
        c352_voice *v = &chip->v[i];
        if (!(v->flags & C352_FLG_BUSY)) continue;

        int32_t sample;
        if (v->flags & C352_FLG_NOISE) {
            uint32_t bit = ((chip->lfsr >> 0) ^ (chip->lfsr >> 2) ^ (chip->lfsr >> 3) ^ (chip->lfsr >> 5)) & 1u;
            chip->lfsr = (chip->lfsr >> 1) | (bit << 15);
            sample = (chip->lfsr & 1u) ? 16384 : -16384;
        } else if (v->flags & C352_FLG_FILTER) {
            sample = v->cur_sample;
        } else {
            /* Linear interpolation between prev_sample and cur_sample */
            int32_t diff = (int32_t)v->cur_sample - (int32_t)v->prev_sample;
            sample = (int32_t)v->prev_sample + ((diff * (int32_t)v->frac) >> 16);
        }

        int32_t vl = (int32_t)(v->vol_front >> 8);
        int32_t vr = (int32_t)(v->vol_front & 0xFFu);
        sum_l += (sample * vl) >> 8;
        sum_r += (sample * vr) >> 8;

        /* Advance 16.16 phase */
        uint32_t next_frac = v->frac + (uint32_t)v->freq;
        uint32_t steps = next_frac >> 16;
        v->frac = next_frac & 0xFFFFu;

        while (steps > 0 && (v->flags & C352_FLG_BUSY)) {
            steps--;
            v->prev_sample = v->cur_sample;

            if (v->moved && ((v->pos & 0xFFFFu) == v->wave_end)) {
                if (v->flags & C352_FLG_LINK) {
                    c352_advance_linked_segment(v, sub_rom, sub_size);
                    v->cur_sample = c352_fetch_sample(chip, v, v->pos);
                    continue;
                } else if (v->flags & C352_FLG_LOOP) {
                    v->pos = ((uint32_t)(v->wave_bank & 0xFFu) << 16) | v->wave_loop;
                    v->flags |= C352_FLG_LOOPHIST;
                    v->moved = 0;
                    v->cur_sample = c352_fetch_sample(chip, v, v->pos);
                    continue;
                } else {
                    v->flags &= (uint16_t)~C352_FLG_BUSY;
                    v->cur_sample = 0;
                    break;
                }
            }

            if (v->flags & C352_FLG_REVERSE) {
                v->pos = (v->pos - 1u) & 0x00FFFFFFu;
            } else {
                v->pos = (v->pos + 1u) & 0x00FFFFFFu;
            }
            v->moved = 1;
            v->cur_sample = c352_fetch_sample(chip, v, v->pos);
        }
    }

    *out_l = sum_l;
    *out_r = sum_r;
}

/* ---- Quattro helper functions (matching sub_h83002.bin Ver 2.05) ----------- */

static uint16_t q_rate_table(const c352_quattro *q, uint8_t idx) {
    return rom_be16(q->sub_rom, q->sub_size, TBL_ENV_RATE + (uint32_t)idx * 2u);
}

static uint8_t q_pan_curve(const c352_quattro *q, uint8_t idx) {
    idx &= 0x3Fu;
    if (q->use_custom_pan_tbl) return q->pan_custom_tbl[idx];
    return rom_u8(q->sub_rom, q->sub_size, TBL_PAN_CURVE + idx);
}

static uint8_t q_vol_exp(const c352_quattro *q, uint8_t atten) {
    return rom_u8(q->sub_rom, q->sub_size, TBL_VOL_EXP + atten);
}

static uint16_t q_pitch_lookup(const c352_quattro *q, uint16_t pitch88) {
    /* Mirrors 0x616e..0x61b6: hi byte = semitone index, lo byte = 8-bit fraction */
    uint8_t idx = (uint8_t)(pitch88 >> 8);
    uint8_t frac = (uint8_t)(pitch88 & 0xFFu);
    if (idx >= 107u) {
        return rom_be16(q->sub_rom, q->sub_size, TBL_PITCH_SEMI + 107u * 2u);
    }
    uint16_t p0 = rom_be16(q->sub_rom, q->sub_size, TBL_PITCH_SEMI + (uint32_t)idx * 2u);
    uint16_t p1 = rom_be16(q->sub_rom, q->sub_size, TBL_PITCH_SEMI + (uint32_t)(idx + 1u) * 2u);
    uint32_t diff = (uint32_t)(uint16_t)(p1 - p0);
    return (uint16_t)(p0 + ((diff * (uint32_t)frac) >> 8));
}

static uint8_t q_rng_step(uint16_t *seed) {
    uint8_t hi = (uint8_t)(*seed >> 8);
    uint8_t lo = (uint8_t)(*seed & 0xFFu);
    uint8_t x = (uint8_t)((hi ^ lo) << 2);
    uint16_t s = (uint16_t)((*seed << 1) | ((x >> 7) & 1u));
    if (s == 0) s = 1;
    *seed = s;
    return (uint8_t)(s & 0xFFu);
}

/* Pan helpers: compute 4-channel attenuation [FL, FR, RL, RR] (0=loudest, 255=silent) */
static void q_pan_2d(const c352_quattro *q, uint8_t x_in, uint8_t y_in, uint8_t out[4]) {
    uint8_t fl = 0, fr = 0, rl = 0, rr = 0;
    if (q->pan_curve_mode) {
        /* 0x5e24: curved 2D pan via 0x7110 */
        uint8_t ix = (uint8_t)(((int8_t)x_in + 0x3F) >> 1) & 0x3Fu;
        fl = rl = q_pan_curve(q, ix);
        fr = rr = q_pan_curve(q, (uint8_t)(ix ^ 0x3Fu));
        uint8_t iy = (uint8_t)(((int8_t)y_in + 0x3F) >> 1) & 0x3Fu;
        uint8_t a_rear  = q_pan_curve(q, iy);
        uint8_t a_front = q_pan_curve(q, (uint8_t)(iy ^ 0x3Fu));
        fl = (fl + a_front > 255) ? 255u : (uint8_t)(fl + a_front);
        fr = (fr + a_front > 255) ? 255u : (uint8_t)(fr + a_front);
        rl = (rl + a_rear  > 255) ? 255u : (uint8_t)(rl + a_rear);
        rr = (rr + a_rear  > 255) ? 255u : (uint8_t)(rr + a_rear);
    } else {
        /* 0x5ef2: linear 2D pan */
        int8_t sx = (int8_t)x_in;
        if (sx >= 0) {
            uint8_t a = (uint8_t)((uint8_t)sx << 2);
            fl = rl = a;
        } else {
            uint8_t a = (uint8_t)((uint8_t)(~x_in) << 2);
            fr = rr = a;
        }
        int8_t sy = (int8_t)y_in;
        if (sy >= 0) {
            uint8_t a = (uint8_t)((uint8_t)sy << 2);
            rl = (rl + a > 255) ? 255u : (uint8_t)(rl + a);
            rr = (rr + a > 255) ? 255u : (uint8_t)(rr + a);
        } else {
            uint8_t a = (uint8_t)((uint8_t)(~y_in) << 2);
            fl = (fl + a > 255) ? 255u : (uint8_t)(fl + a);
            fr = (fr + a > 255) ? 255u : (uint8_t)(fr + a);
        }
    }
    out[0] = fl; out[1] = fr; out[2] = rl; out[3] = rr;
}

static void q_pan_surround(const c352_quattro *q, uint8_t angle, uint8_t out[4]) {
    /* Mirrors 0x5fcc / 0x5f7e: 4-quadrant surround pan using 0x7110 table.
     * Note: 0x00 = center front (0x20 -> FL=mid, FR=mid), 0xe0 (-32) = hard left, 0x20 (+32) = hard right. */
    out[0] = out[1] = out[2] = out[3] = 0xFFu;
    uint8_t a = (uint8_t)((angle & q->pan_mask) + 0x20u);
    uint8_t idx = a & 0x3Fu;
    uint8_t c1 = q_pan_curve(q, idx);
    uint8_t c0 = q_pan_curve(q, (uint8_t)(idx ^ 0x3Fu));
    uint8_t quad = (a >> 6) & 3u;
    switch (quad) {
        case 0: out[0] = c1; out[1] = c0; break; /* Front L -> Front R */
        case 1: out[1] = c1; out[3] = c0; break; /* Front R -> Rear R  */
        case 2: out[3] = c1; out[2] = c0; break; /* Rear R  -> Rear L  */
        case 3: out[2] = c1; out[0] = c0; break; /* Rear L  -> Front L */
    }
}

/* ---- Voice priority ownership (0x444e..0x4576) ------------------------------ */

static void q_claim_voice(c352_quattro *q, int slot, int ch_idx, int hw_voice, uint8_t prio) {
    if (hw_voice < 0 || hw_voice >= C352_NUM_VOICES) return;
    q->vprio[hw_voice][slot] = prio;
    q->vsub[hw_voice][slot]  = (uint8_t)ch_idx;

    /* Find highest priority across all 32 slots */
    uint8_t best_p = 0;
    int best_slot = -1;
    for (int s = 0; s < QUATTRO_MAX_SLOTS; s++) {
        if (q->vprio[hw_voice][s] > best_p) {
            best_p = q->vprio[hw_voice][s];
            best_slot = s;
        }
    }
    if (best_slot < 0) {
        q->vowner_slot[hw_voice] = -1;
        q->vowner_ch[hw_voice] = -1;
        return;
    }
    int best_ch = q->vsub[hw_voice][best_slot];
    if (q->vowner_slot[hw_voice] >= 0 &&
        (q->vowner_slot[hw_voice] != best_slot || q->vowner_ch[hw_voice] != best_ch)) {
        q->tracks[q->vowner_slot[hw_voice]].ch[q->vowner_ch[hw_voice]].reg[0x13] = 0;
    }
    q->vowner_slot[hw_voice] = (int16_t)best_slot;
    q->vowner_ch[hw_voice]   = (int16_t)best_ch;
    q->tracks[best_slot].ch[best_ch].reg[0x13] = 0xFFu;
}

static void q_release_slot_voices(c352_quattro *q, int slot) {
    for (int v = 0; v < C352_NUM_VOICES; v++) {
        q->vprio[v][slot] = 0;
    }
    quattro_track *tr = &q->tracks[slot];
    for (int c = 0; c < QUATTRO_SUB_CHANNELS; c++) {
        if (!tr->ch[c].reg[0x13]) continue;
        tr->ch[c].reg[0x13] = 0;
        int hw = tr->ch[c].reg[0x11];
        if (hw < C352_NUM_VOICES) {
            quattro_vstate *vs = &q->vstate[hw];
            vs->ring_rd = vs->ring_wr;
            uint8_t stop_mode = tr->ch[c].reg[0x1D];
            if (stop_mode & 0x7Fu) {
                q->chip.v[hw].flags = 0;
                vs->active = 0;
            } else if (vs->vol_env_id != 0) {
                vs->venv_gate = 1;
            } else {
                q->chip.v[hw].flags &= (uint16_t)~C352_FLG_LOOP;
            }
            /* Re-elect next highest priority owner for hw */
            uint8_t best_p = 0;
            int best_s = -1;
            for (int s = 0; s < QUATTRO_MAX_SLOTS; s++) {
                if (q->vprio[hw][s] > best_p) {
                    best_p = q->vprio[hw][s];
                    best_s = s;
                }
            }
            if (best_s >= 0) {
                int best_c = q->vsub[hw][best_s];
                q->vowner_slot[hw] = (int16_t)best_s;
                q->vowner_ch[hw]   = (int16_t)best_c;
                q->tracks[best_s].ch[best_c].reg[0x13] = 0xFFu;
            } else {
                q->vowner_slot[hw] = -1;
                q->vowner_ch[hw]   = -1;
            }
        }
    }
}

/* ---- Wave loading onto C352 voice (0x6d68..0x6e06) -------------------------- */

static void q_load_wave_to_voice(c352_quattro *q, int hw, uint16_t wave_id) {
    quattro_vstate *vs = &q->vstate[hw];
    c352_voice *cv = &q->chip.v[hw];
    vs->wave_id = wave_id;

    uint16_t ptr_addr = (uint16_t)(q->tbl_wave + wave_id * 2u);
    uint16_t rec = rom_le16(q->sub_rom, q->sub_size, ptr_addr);
    vs->wave_rec_ptr = rec;

    uint8_t b0 = rom_u8(q->sub_rom, q->sub_size, rec + 0u);
    uint8_t b1 = rom_u8(q->sub_rom, q->sub_size, rec + 1u);
    vs->wave_pitch_ofs = (uint16_t)(((uint16_t)b1 << 8) | b0);

    uint16_t bank  = rom_le16(q->sub_rom, q->sub_size, rec + 2u);
    uint16_t flg   = rom_le16(q->sub_rom, q->sub_size, rec + 4u);
    uint16_t start = rom_le16(q->sub_rom, q->sub_size, rec + 6u);
    uint16_t end   = rom_le16(q->sub_rom, q->sub_size, rec + 8u);
    uint16_t loop  = start;
    if ((flg & C352_FLG_LOOP) && !(flg & C352_FLG_LINK)) {
        loop = rom_le16(q->sub_rom, q->sub_size, rec + 10u);
    }

    cv->wave_bank  = bank;
    cv->wave_start = (uint16_t)(start + vs->start_ofs);
    cv->wave_end   = end;
    cv->wave_loop  = loop;
    cv->flags      = flg;
    if (flg & C352_FLG_LINK) {
        cv->link_rec_ptr = (uint16_t)(rec + 10u);
        cv->link_active  = 1;
    } else {
        cv->link_rec_ptr = 0;
        cv->link_active  = 0;
    }
}

/* ---- Volume envelope step (0x6c0a..0x6d36) ---------------------------------- */

static void q_venv_advance(c352_quattro *q, int hw) {
    quattro_vstate *vs = &q->vstate[hw];
    int guard = 16;
    while (guard-- > 0) {
        uint8_t b = rom_u8(q->sub_rom, q->sub_size, vs->venv_ptr);
        if (b == 0x00u) {
            /* Jump to another volume envelope entry relative to tbl_venv */
            uint8_t idx = rom_u8(q->sub_rom, q->sub_size, (uint32_t)vs->venv_ptr + 1u);
            uint16_t p = (uint16_t)(vs->venv_table_ptr + (uint16_t)idx * 2u);
            vs->venv_ptr = rom_le16(q->sub_rom, q->sub_size, p);
            continue;
        }
        if (b == 0xFEu) {
            /* Sustain hold until release (venv_gate -> 0) */
            vs->venv_state = 3;
            return;
        }
        if (b == 0xFFu) {
            /* End of envelope: stop voice */
            q->chip.v[hw].flags = 0;
            vs->active = 0;
            vs->venv_state = 0;
            return;
        }
        uint8_t rate_idx = b;
        uint8_t target = rom_u8(q->sub_rom, q->sub_size, (uint32_t)vs->venv_ptr + 1u);
        vs->venv_ptr = (uint16_t)(vs->venv_ptr + 2u);
        vs->venv_target = target;
        uint8_t cur_hi = (uint8_t)(vs->venv_level >> 8);
        if (cur_hi == target) {
            continue;
        }
        vs->venv_step = q_rate_table(q, rate_idx);
        vs->venv_state = (target > cur_hi) ? 1 : 2;
        return;
    }
}

static void q_venv_release_scan(c352_quattro *q, int hw) {
    /* Mirrors 0x6c68..0x6c94: skip forward to 0xFE marker, then enter release segment */
    quattro_vstate *vs = &q->vstate[hw];
    int guard = 64;
    while (guard-- > 0) {
        uint8_t b = rom_u8(q->sub_rom, q->sub_size, vs->venv_ptr);
        if (b == 0x00u) {
            vs->venv_ptr = (uint16_t)(vs->venv_ptr + 2u);
        } else if (b == 0xFFu) {
            q->chip.v[hw].flags = 0;
            vs->active = 0;
            vs->venv_state = 0;
            return;
        } else if (b == 0xFEu) {
            vs->venv_ptr = (uint16_t)(vs->venv_ptr + 1u);
            q_venv_advance(q, hw);
            return;
        } else {
            vs->venv_ptr = (uint16_t)(vs->venv_ptr + 2u);
        }
    }
}

static void q_venv_tick(c352_quattro *q, int hw) {
    quattro_vstate *vs = &q->vstate[hw];
    if (vs->venv_state == 0) return;

    if (vs->venv_state == 1) {
        /* Increasing attenuation (fading out) */
        uint32_t next = (uint32_t)vs->venv_level + (uint32_t)vs->venv_step;
        if (next > 0xFFFFu || (next >> 8) >= vs->venv_target) {
            vs->venv_level = (uint16_t)(((uint16_t)vs->venv_target << 8) | 0x80u);
            q_venv_advance(q, hw);
            return;
        }
        vs->venv_level = (uint16_t)next;
    } else if (vs->venv_state == 2) {
        /* Decreasing attenuation (attack / fading in) */
        int32_t next = (int32_t)vs->venv_level - (int32_t)vs->venv_step;
        if (next < 0 || (uint32_t)(next >> 8) <= vs->venv_target) {
            vs->venv_level = (uint16_t)(((uint16_t)vs->venv_target << 8) | 0x80u);
            q_venv_advance(q, hw);
            return;
        }
        vs->venv_level = (uint16_t)next;
    }

    /* Check gate countdown (0x6c58) */
    if (vs->venv_gate > 0) {
        vs->venv_gate--;
        if (vs->venv_gate == 0) {
            q_venv_release_scan(q, hw);
        }
    }
}

/* ---- Pitch envelope step (0x666c..0x6792) ----------------------------------- */

static void q_penv_apply(quattro_vstate *vs, uint16_t val88) {
    if (vs->penv_depth == 0) return;
    int32_t delta = (int32_t)val88 - 0x6400;
    int neg = delta < 0;
    uint32_t mag = (uint32_t)(neg ? -delta : delta);
    mag >>= 1;
    uint32_t prod = (mag * (uint32_t)vs->penv_depth) >> 8;
    vs->penv_ofs = neg ? (int16_t)(~(uint16_t)prod) : (int16_t)prod;
}

static void q_penv_tick(c352_quattro *q, int hw) {
    quattro_vstate *vs = &q->vstate[hw];
    if (vs->pitch_env_id == 0) return;

    uint16_t phase_sum = (uint16_t)vs->penv_phase + (uint16_t)vs->penv_speed;
    vs->penv_phase = (uint8_t)phase_sum;
    if (phase_sum >= 256u) {
        vs->penv_cur = rom_u8(q->sub_rom, q->sub_size, vs->penv_ptr);
        vs->penv_ptr = (uint16_t)(vs->penv_ptr + 1u);
    }

    uint8_t nxt = rom_u8(q->sub_rom, q->sub_size, vs->penv_ptr);
    if (nxt < 0xF0u) {
        int16_t diff = (int16_t)nxt - (int16_t)vs->penv_cur;
        int32_t interp = ((int32_t)vs->penv_cur << 8) + ((int32_t)diff * (int32_t)vs->penv_phase);
        q_penv_apply(vs, (uint16_t)interp);
    } else if (nxt == 0xFEu) {
        vs->penv_phase = 0;
        vs->penv_ptr = vs->penv_loop_ptr;
    } else if (nxt == 0xFDu) {
        vs->penv_speed = rom_u8(q->sub_rom, q->sub_size, (uint32_t)vs->penv_ptr + 1u);
        vs->penv_depth = rom_u8(q->sub_rom, q->sub_size, (uint32_t)vs->penv_ptr + 2u);
        vs->penv_ptr = (uint16_t)(vs->penv_ptr + 3u);
        vs->penv_loop_ptr = vs->penv_ptr;
    } else {
        q_penv_apply(vs, (uint16_t)((uint16_t)vs->penv_cur << 8));
        vs->pitch_env_id = 0;
    }
}

/* ---- Portamento / pitch glide (0x65f0..0x666a) ------------------------------ */

static void q_porta_tick(quattro_vstate *vs) {
    uint16_t target = (uint16_t)(((uint16_t)vs->note << 8) | vs->fine_pitch);
    if (vs->porta_speed == 0) {
        vs->cur_pitch = target;
        return;
    }
    int16_t diff = (int16_t)(target - vs->cur_pitch);
    if (diff == 0) return;
    int16_t hi = (int16_t)((int8_t)(diff >> 8));
    int16_t step_base = (hi >= 0) ? (hi + 1) : (hi - 1);
    int16_t step = (int16_t)((step_base * (int16_t)vs->porta_speed) >> 1);
    if (step == 0) step = (diff > 0) ? 1 : -1;
    uint16_t next = (uint16_t)(vs->cur_pitch + (uint16_t)step);
    int16_t rem = (int16_t)(target - next);
    if ((rem ^ diff) < 0) {
        vs->cur_pitch = target;
    } else {
        vs->cur_pitch = next;
    }
}

/* ---- LFO vibrato (0x62a6..0x64e8) ------------------------------------------- */

static void q_lfo_ramp(uint16_t *cur, uint8_t tgt, uint16_t step) {
    uint8_t hi = (uint8_t)(*cur >> 8);
    if (hi == tgt) return;
    if (hi < tgt) {
        uint32_t n = (uint32_t)*cur + (uint32_t)step;
        if (n > 0xFFFFu || (n >> 8) >= tgt) *cur = (uint16_t)((uint16_t)tgt << 8);
        else *cur = (uint16_t)n;
    } else {
        int32_t n = (int32_t)*cur - (int32_t)step;
        if (n < 0 || (uint32_t)(n >> 8) <= tgt) *cur = (uint16_t)((uint16_t)tgt << 8);
        else *cur = (uint16_t)n;
    }
}

static void q_lfo_apply(quattro_vstate *vs, int8_t val) {
    uint8_t depth = (uint8_t)(vs->lfo_depth >> 8);
    int32_t prod;
    if (val >= 0) {
        prod = ((int32_t)val * (int32_t)depth) >> 2;
    } else {
        prod = -(((int32_t)(-val) * (int32_t)depth) >> 2);
    }
    vs->lfo_ofs = (int16_t)prod;
}

static void q_lfo_tick(c352_quattro *q, int hw) {
    quattro_vstate *vs = &q->vstate[hw];
    if (!vs->lfo_active) return;
    if (vs->lfo_delay > 0) {
        vs->lfo_delay--;
        return;
    }
    q_lfo_ramp(&vs->lfo_rate,  vs->lfo_rate_tgt,  vs->lfo_rate_step);
    q_lfo_ramp(&vs->lfo_depth, vs->lfo_depth_tgt, vs->lfo_depth_step);

    if (vs->lfo_wave < 12u) {
        /* Interpolated 16-entry waveform table at 0x6eb0 + wave*32 */
        uint8_t step_idx = (uint8_t)((vs->lfo_phase >> 12) & 0x0Fu);
        uint8_t sub_frac = (uint8_t)((vs->lfo_phase >> 4) & 0xFFu);
        uint32_t tbl_off = TBL_LFO_WAVE + (uint32_t)vs->lfo_wave * 32u + (uint32_t)step_idx * 2u;
        int8_t  base  = (int8_t)rom_u8(q->sub_rom, q->sub_size, tbl_off);
        uint8_t slope = rom_u8(q->sub_rom, q->sub_size, tbl_off + 1u);
        int32_t mag = ((int32_t)(slope & 0x7Fu) * (int32_t)sub_frac) >> 7;
        int8_t val = (int8_t)(base + ((slope & 0x80u) ? -mag : mag));
        q_lfo_apply(vs, val);
        vs->lfo_phase = (uint16_t)(vs->lfo_phase + ((uint16_t)(vs->lfo_rate >> 8) << 4));
    } else if (vs->lfo_wave == 12u) {
        uint8_t p = (uint8_t)((vs->lfo_phase >> 8) + (vs->lfo_rate >> 8));
        vs->lfo_phase = (uint16_t)((uint16_t)p << 8);
        q_lfo_apply(vs, (int8_t)p);
    } else {
        uint8_t r = q_rng_step(&q->rng_lfo);
        q_lfo_apply(vs, (int8_t)r);
    }
}

/* ---- Voice key-on & activation (0x5958..0x5e22) ----------------------------- */

static void q_voice_keyon(c352_quattro *q, int hw, const quattro_event *ev) {
    quattro_vstate *vs = &q->vstate[hw];
    const uint8_t *src_reg;
    uint8_t vol_env_hi = 0, pitch_env_hi = 0;

    if (ev->ch_idx < 0) {
        int preset_id = (-ev->ch_idx) - 1;
        src_reg = q->presets[preset_id & 0xFF];
    } else {
        src_reg = q->tracks[ev->ch_slot].ch[ev->ch_idx].reg;
        vol_env_hi = src_reg[0x1E];
        pitch_env_hi = src_reg[0x1F];
    }

    vs->owner_slot = ev->ch_slot;
    vs->owner_ch   = ev->ch_idx;
    vs->owner_var_vol = ev->use_var_vol ? (int)ev->var_vol_idx : -1;

    uint8_t kind_lo = ev->kind & 0x7Fu;
    int legato = (ev->kind & 0x80u) != 0;

    /* Key-off check (note == 0x7f with kind == 0) */
    if (kind_lo == 0 && ev->param == 0x7Fu) {
        if (vs->vol_env_id != 0) {
            vs->venv_gate = 1;
        } else {
            q->chip.v[hw].flags = 0;
            vs->active = 0;
        }
        return;
    }

    vs->atten      = src_reg[0x02];
    vs->pan_val    = src_reg[0x03];
    vs->fine_pitch = src_reg[0x04];
    vs->note       = src_reg[0x05];

    if (kind_lo == 0) {
        if (ev->param & 0x80u) {
            /* Wave-only retrigger */
            q_load_wave_to_voice(q, hw, (uint16_t)(ev->param & 0x7Fu));
        } else {
            vs->note = ev->param;
        }
    } else if (kind_lo == 1) {
        vs->atten = ev->param;
    } else if (kind_lo == 3) {
        vs->pan_val = ev->param;
        vs->pan_mode = 0x7Fu;
    }

    vs->start_ofs = src_reg[0x0A];
    vs->transpose = src_reg[0x0B];

    /* Check wave slot reload */
    uint16_t raw_wave = ((uint16_t)src_reg[0x00] << 8) | src_reg[0x01];
    int force_wave = (raw_wave & 0x8000u) != 0;
    uint16_t want_wave = raw_wave & 0x7FFFu;
    if (force_wave && ev->ch_idx >= 0) {
        q->tracks[ev->ch_slot].ch[ev->ch_idx].reg[0x00] &= 0x7Fu;
    }
    if (force_wave || want_wave != vs->wave_id || q->chip.v[hw].link_active) {
        q_load_wave_to_voice(q, hw, want_wave);
    }

    vs->vol_env_id   = ((uint16_t)vol_env_hi << 8) | src_reg[0x06];
    vs->pitch_env_id = ((uint16_t)pitch_env_hi << 8) | src_reg[0x07];
    vs->delay_val    = src_reg[0x08];
    vs->gate_val     = src_reg[0x09];
    vs->lfo_id       = src_reg[0x0C];
    vs->porta_speed  = src_reg[0x0D];
    if (kind_lo != 3) vs->pan_mode = src_reg[0x0E];
    vs->pitch_var    = src_reg[0x0F];

    vs->note = (uint8_t)(vs->note + vs->transpose);
    vs->active = 0xFFu;

    if (legato) {
        return; /* Legato: keep envelopes & waveform running, update target pitch/atten only */
    }

    /* Full Key-On (0x5aaa..0x5e22) */
    q->chip.v[hw].flags &= (uint16_t)~C352_FLG_BUSY;
    vs->penv_ofs = 0;
    vs->lfo_ofs  = 0;

    /* 1. Pitch envelope init (0x5abe..0x5b20) */
    if (vs->pitch_env_id != 0) {
        uint16_t p = (uint16_t)(q->tbl_penv + (vs->pitch_env_id - 1u) * 2u);
        uint16_t rec = rom_le16(q->sub_rom, q->sub_size, p);
        vs->penv_speed    = rom_u8(q->sub_rom, q->sub_size, rec + 0u);
        vs->penv_depth    = rom_u8(q->sub_rom, q->sub_size, rec + 1u);
        vs->penv_loop_ptr = (uint16_t)(rec + 2u);
        vs->penv_cur      = rom_u8(q->sub_rom, q->sub_size, rec + 2u);
        vs->penv_ptr      = (uint16_t)(rec + 3u);
        vs->penv_phase    = 0;
    }

    /* 2. Volume envelope init (0x5b20..0x5b86) */
    if (vs->vol_env_id != 0) {
        uint16_t p = (uint16_t)(q->tbl_venv + (vs->vol_env_id - 1u) * 2u);
        vs->venv_table_ptr = p;
        vs->venv_ptr = rom_le16(q->sub_rom, q->sub_size, p);
        vs->venv_gate = vs->gate_val;
        uint8_t first_b = rom_u8(q->sub_rom, q->sub_size, vs->venv_ptr);
        if ((first_b & 0x80u) == 0) {
            vs->venv_level = 0xFFFFu;
        }
        q_venv_advance(q, hw);
    } else {
        vs->venv_level = 0;
        vs->venv_state = 0;
    }

    /* 3. Pan init (0x5b92..0x5d6c) */
    vs->pan_dyn_mode = 0;
    if (vs->pan_mode == 0x7Fu || vs->pan_mode == 0x7Bu) {
        q_pan_surround(q, vs->pan_val, vs->pan_atten);
    } else if (vs->pan_mode == 0x7Du) {
        vs->pan_dyn_mode = 2;
        vs->pan_var_idx = vs->pan_val;
    } else if (vs->pan_mode == 0x7Eu || vs->pan_mode == 0x7Au) {
        /* 1D pan envelope from tbl_panenv (initial static pan fallback + simple sweep) */
        uint16_t p = (uint16_t)(q->tbl_panenv + (uint16_t)((vs->pan_val > 0 ? vs->pan_val - 1u : 0u) * 2u));
        uint16_t rec = rom_le16(q->sub_rom, q->sub_size, p);
        uint8_t start_x = rom_u8(q->sub_rom, q->sub_size, rec + 1u);
        q_pan_surround(q, start_x, vs->pan_atten);
    } else if (vs->pan_mode == 0x7Cu || vs->pan_mode == 0x79u) {
        uint16_t p = (uint16_t)(q->tbl_panenv + (uint16_t)((vs->pan_val > 0 ? vs->pan_val - 1u : 0u) * 2u));
        uint16_t rec = rom_le16(q->sub_rom, q->sub_size, p);
        uint8_t sx = rom_u8(q->sub_rom, q->sub_size, rec + 1u);
        uint8_t sy = rom_u8(q->sub_rom, q->sub_size, rec + 2u);
        q_pan_2d(q, sx, sy, vs->pan_atten);
    } else if ((vs->pan_mode & 0x80u) == 0 && vs->pan_mode >= 0x40u) {
        vs->pan_dyn_mode = 1;
        vs->pan_var_idx = vs->pan_val;
    } else {
        q_pan_2d(q, vs->pan_val, vs->pan_mode, vs->pan_atten);
    }

    /* 4. LFO init (0x5d6c..0x5e02) */
    if (vs->lfo_id != 0) {
        uint16_t rec = (uint16_t)(q->tbl_lfo + (uint16_t)(vs->lfo_id - 1u) * 8u);
        vs->lfo_active     = 1;
        vs->lfo_wave       = rom_u8(q->sub_rom, q->sub_size, rec + 0u);
        vs->lfo_delay      = rom_u8(q->sub_rom, q->sub_size, rec + 1u);
        vs->lfo_rate       = (uint16_t)((uint16_t)rom_u8(q->sub_rom, q->sub_size, rec + 2u) << 8);
        vs->lfo_depth      = (uint16_t)((uint16_t)rom_u8(q->sub_rom, q->sub_size, rec + 3u) << 8);
        vs->lfo_rate_tgt   = rom_u8(q->sub_rom, q->sub_size, rec + 4u);
        vs->lfo_depth_tgt  = rom_u8(q->sub_rom, q->sub_size, rec + 5u);
        vs->lfo_rate_step  = q_rate_table(q, rom_u8(q->sub_rom, q->sub_size, rec + 6u));
        vs->lfo_depth_step = q_rate_table(q, rom_u8(q->sub_rom, q->sub_size, rec + 7u));
        vs->lfo_phase      = 0;
    } else {
        vs->lfo_active = 0;
    }

    /* 5. Snap portamento pitch on fresh key-on when porta_speed == 0 */
    if (vs->porta_speed == 0) {
        vs->cur_pitch = (uint16_t)(((uint16_t)vs->note << 8) | vs->fine_pitch);
    }

    /* 6. Trigger C352 KEYON (0x5e0e..0x5e22) */
    q_load_wave_to_voice(q, hw, vs->wave_id);
    q->chip.v[hw].flags |= C352_FLG_KEYON;
}

/* ---- Per-tick voice modulation update (0x605e..0x62a4) ---------------------- */

static void q_voice_update(c352_quattro *q, int hw) {
    quattro_vstate *vs = &q->vstate[hw];
    c352_voice *cv = &q->chip.v[hw];

    if (!(cv->flags & (C352_FLG_BUSY | C352_FLG_KEYON))) {
        vs->active = 0;
        return;
    }

    if (vs->pitch_var != 0) {
        uint16_t pv = q->vars[vs->pitch_var];
        vs->note       = (uint8_t)(pv >> 8);
        vs->fine_pitch = (uint8_t)(pv & 0xFFu);
    }

    q_venv_tick(q, hw);
    if (!vs->active) return;

    q_porta_tick(vs);
    q_penv_tick(q, hw);
    q_lfo_tick(q, hw);

    /* Dynamic pan variables */
    if (vs->pan_dyn_mode == 1) {
        uint16_t v = q->vars[vs->pan_var_idx];
        q_pan_2d(q, (uint8_t)(v >> 8), (uint8_t)(v & 0xFFu), vs->pan_atten);
    } else if (vs->pan_dyn_mode == 2) {
        uint8_t v = (uint8_t)(q->vars[vs->pan_var_idx] & 0xFFu);
        q_pan_surround(q, v, vs->pan_atten);
    }

    /* Final frequency (0x614e..0x61c2) */
    uint16_t pitch88 = (uint16_t)(vs->cur_pitch + (uint16_t)vs->penv_ofs + (uint16_t)vs->lfo_ofs
                                  + (uint16_t)q->master_pitch + vs->wave_pitch_ofs);
    cv->freq = q_pitch_lookup(q, pitch88);

    /* Final attenuation = venv_hi + ch_atten + track_atten (saturating at 255) */
    uint32_t atten = (uint32_t)(vs->venv_level >> 8) + (uint32_t)vs->atten;
    if (vs->owner_var_vol >= 0) {
        atten += (uint32_t)(q->vars[vs->owner_var_vol] & 0xFFu);
    } else if (vs->owner_slot >= 0 && vs->owner_slot < QUATTRO_MAX_SLOTS) {
        atten += (uint32_t)q->tracks[vs->owner_slot].atten_eff;
    }
    if (atten > 255u) atten = 255u;

    /* Combine with 4-channel pan attenuation and convert via 0x7150 exp curve */
    uint8_t out_vol[4];
    for (int k = 0; k < 4; k++) {
        uint32_t a = atten + (uint32_t)vs->pan_atten[k];
        out_vol[k] = (a >= 256u) ? 0u : q_vol_exp(q, (uint8_t)a);
    }
    cv->vol_front = (uint16_t)(((uint16_t)out_vol[0] << 8) | out_vol[1]);
    cv->vol_rear  = (uint16_t)(((uint16_t)out_vol[2] << 8) | out_vol[3]);
}

/* ---- Note event queueing (0x5074..0x51f0) ----------------------------------- */

static void q_queue_note(c352_quattro *q, int slot, int ch_idx, uint8_t kind, uint8_t val, int indirect) {
    quattro_track *tr = &q->tracks[slot];
    quattro_subch *ch = &tr->ch[ch_idx];
    if (!ch->reg[0x13]) return;

    if (indirect) {
        val = (uint8_t)(q->vars[val] & 0xFFu);
    }

    int target_ch = ch_idx;
    if (ch->reg[0x10] != 0) {
        /* Key-split drum table lookup (0x5166) */
        uint16_t ks_ptr = (uint16_t)(q->tbl_keysplit + (uint16_t)(ch->reg[0x10] - 1u) * 16u);
        uint8_t preset_id = 0;
        if (rom_u8(q->sub_rom, q->sub_size, ks_ptr) == 0xFFu) {
            preset_id = rom_u8(q->sub_rom, q->sub_size, ks_ptr + 15u);
        } else {
            uint16_t p = (uint16_t)(ks_ptr + 1u);
            for (int k = 0; k < 8; k++) {
                uint8_t key_lim = rom_u8(q->sub_rom, q->sub_size, p + 1u);
                if (val < key_lim || k == 7) {
                    preset_id = rom_u8(q->sub_rom, q->sub_size, p);
                    break;
                }
                p = (uint16_t)(p + 2u);
            }
        }
        target_ch = (preset_id != 0) ? (-1 - (int)preset_id) : ch_idx;
    } else if (ch->active_preset >= 0) {
        target_ch = -1 - (int)ch->active_preset;
    }

    if (kind == 2) {
        ch->reg[0x08] = val;
    }

    int hw = ch->reg[0x11];
    if (hw >= C352_NUM_VOICES) return;
    quattro_vstate *vs = &q->vstate[hw];

    uint8_t kbyte = kind;
    if (ch->reg[0x12] > 0) {
        ch->reg[0x12]--;
        kbyte |= 0x80u; /* legato */
    }

    quattro_event *ev = &vs->ring[vs->ring_wr & (QUATTRO_RING_SIZE - 1)];
    vs->ring_wr++;
    ev->time = (uint16_t)(tr->next_tick + (uint16_t)ch->reg[0x08] * 0x40u);
    ev->param = val;
    ev->kind  = kbyte;
    ev->ch_slot = (int16_t)slot;
    ev->ch_idx  = (int16_t)target_ch;
    ev->use_var_vol = (ch->reg[0x1C] != 0) ? 1u : 0u;
    ev->var_vol_idx = ch->reg[0x1C];
}

/* ---- Track start / stop (0x4270..0x4340, 0x526c..0x53f8) --------------------- */

static void q_start_track_slot(c352_quattro *q, int slot) {
    quattro_track *tr = &q->tracks[slot];
    if (tr->cmd & 0x8000u) {
        /* Stop children / existing track on this slot */
        q_release_slot_voices(q, slot);
    }

    uint16_t cmd = q->cmd_words[slot];
    if ((cmd & 0x0800u) == 0) {
        tr->parent_slot = slot;
    }
    cmd = (uint16_t)((cmd & 0x3FFFu) | 0x8000u);
    q->cmd_words[slot] = cmd;

    uint16_t seq_id = cmd & 0x07FFu;
    uint32_t ent = (uint32_t)q->tbl_seq + (uint32_t)seq_id * 3u;
    tr->pc   = rom_le16(q->sub_rom, q->sub_size, ent);
    tr->bank = rom_u8(q->sub_rom, q->sub_size, ent + 2u);
    tr->next_tick = q->global_tick;
    tr->fade_accum = 0;
    tr->rest_ticks = 0;
    tr->call_sp = 0;
    tr->loop_sp = 0;
    tr->brk_sp  = 0;
    tr->skip_wait = 0;
    tr->flags = 0;
    tr->tempo_mode = 0;
    tr->ext_tempo_mode = 0;
    tr->atten_base = 0;
    tr->atten_eff  = 0;
    tr->atten_var  = -1;
    tr->cmd = cmd;
    tr->backward_jumps = 0;
    tr->first_loop_frame = 0;
    tr->last_loop_frame  = 0;

    for (int c = 0; c < QUATTRO_SUB_CHANNELS; c++) {
        memset(&tr->ch[c], 0, sizeof tr->ch[c]);
        tr->ch[c].active_preset = -1;
    }
}

static void q_stop_track_slot(c352_quattro *q, int slot) {
    q_release_slot_voices(q, slot);
    q->cmd_words[slot] &= 0x7FFFu;
    q->tracks[slot].cmd = 0;
    q->tracks[slot].parent_slot = slot;
}

/* ---- Track bytecode execution (0x468a..0x584e) ------------------------------ */

/* Helper for op 0x04 and its wrapper callbacks (0x08, 0x0f, 0x1a, 0x1b, 0x1c, 0x1d, 0x28..0x2b) */
static void q_exec_ch_reg_op(c352_quattro *q, int slot, uint8_t raw_op, int mode) {
    quattro_track *tr = &q->tracks[slot];
    uint8_t mask = seq_u8(q, tr->bank, tr->pc++);
    uint8_t reg_byte = seq_u8(q, tr->bank, tr->pc++);
    int broadcast = (raw_op & 0x40u) != 0;
    int indirect  = (reg_byte & 0x80u) != 0;
    uint8_t reg   = reg_byte & 0x7Fu;

    /* Special case for op 0x1b with reg_byte & 0x80 (indirect 16-bit wave from var, 0x4bbc) */
    if (mode == 0x1B && indirect) {
        uint8_t bval = 0;
        if (broadcast) {
            bval = seq_u8(q, tr->bank, tr->pc++);
        }
        for (int c = 0; c < QUATTRO_SUB_CHANNELS; c++) {
            if (!(mask & (0x80u >> c))) continue;
            uint8_t vi = broadcast ? bval : seq_u8(q, tr->bank, tr->pc++);
            uint16_t w = q->vars[vi];
            tr->ch[c].reg[0x00] = (uint8_t)(w >> 8);
            tr->ch[c].reg[0x01] = (uint8_t)(w & 0xFFu);
        }
        return;
    }

    uint8_t bcast_val = 0;
    uint8_t bcast_hi  = 0;
    if (broadcast) {
        bcast_val = seq_u8(q, tr->bank, tr->pc++);
        if (mode == 0x1B) {
            bcast_hi = seq_u8(q, tr->bank, tr->pc++);
        }
    }

    for (int c = 0; c < QUATTRO_SUB_CHANNELS; c++) {
        if (!(mask & (0x80u >> c))) continue;
        uint8_t v = broadcast ? bcast_val : seq_u8(q, tr->bank, tr->pc++);
        if (indirect) {
            v = (uint8_t)(q->vars[v] & 0xFFu);
        }
        if (reg < 32u) {
            tr->ch[c].reg[reg] = v;
            if (reg == 0x06u) tr->ch[c].reg[0x1E] = 0;
            else if (reg == 0x07u) tr->ch[c].reg[0x1F] = 0;
        }
        switch (mode) {
            case 0x08: tr->ch[c].reg[0x0E] = 0x7Fu; break;
            case 0x1A: tr->ch[c].reg[0x0E] = 0x7Du; break;
            case 0x29: tr->ch[c].reg[0x0E] = 0x7Eu; break;
            case 0x2A: tr->ch[c].reg[0x0E] = 0x7Cu; break;
            case 0x2B: tr->ch[c].reg[0x0E] = 0x7Bu; break;
            case 0x0F: tr->ch[c].active_preset = (v == 0) ? -1 : (int8_t)v; break;
            case 0x1C:
                tr->ch[c].reg[0x01] = v;
                tr->ch[c].reg[0x00] = 0x80u;
                break;
            case 0x1B: {
                uint8_t hi = broadcast ? bcast_hi : seq_u8(q, tr->bank, tr->pc++);
                tr->ch[c].reg[0x01] = v;
                tr->ch[c].reg[0x00] = (uint8_t)(hi | 0x80u);
                break;
            }
            case 0x1D: {
                /* Claim hardware voice reg[0x11] at priority v */
                q_claim_voice(q, slot, c, tr->ch[c].reg[0x11], v);
                break;
            }
            case 0x28:
                tr->ch[c].reg[0x00] |= 0x80u;
                break;
            default: break;
        }
    }
}

static void q_exec_var_alu(c352_quattro *q, quattro_track *tr) {
    /* Mirrors 0x4c2e..0x4d9a */
    uint8_t op = seq_u8(q, tr->bank, tr->pc++);
    uint8_t dst_idx = seq_u8(q, tr->bank, tr->pc++);
    if (op & 0x40u) dst_idx = (uint8_t)(q->vars[dst_idx] & 0xFFu);

    uint16_t rhs;
    if (op & 0x20u) {
        if (op & 0x10u) {
            rhs = seq_le16(q, tr->bank, tr->pc);
            tr->pc = (uint16_t)(tr->pc + 2u);
        } else {
            rhs = seq_u8(q, tr->bank, tr->pc++);
        }
    } else {
        uint8_t si = seq_u8(q, tr->bank, tr->pc++);
        if (op & 0x10u) si = (uint8_t)(q->vars[si] & 0xFFu);
        rhs = q->vars[si];
    }

    uint16_t lhs = q->vars[dst_idx];
    uint32_t res = lhs;
    uint8_t carry = 0;
    switch (op & 0x0Fu) {
        case 0: res = rhs; break;
        case 1: res = (uint32_t)lhs + (uint32_t)rhs; carry = (res > 0xFFFFu); break;
        case 2: res = (uint32_t)lhs - (uint32_t)rhs; carry = (lhs < rhs); break;
        case 3: res = (uint32_t)lhs * (uint32_t)rhs; if (res > 0xFFFFu) { carry = 1; res >>= 16; } break;
        case 4: res = (rhs == 0) ? 0xFFFFu : (uint32_t)(lhs / rhs); break;
        case 5: res = (rhs == 0) ? 0u : (uint32_t)(lhs % rhs); break;
        case 6: res = q_rng_step(&q->rng_seq); if (rhs) res %= rhs; break;
        case 7: res = lhs & rhs; break;
        case 8: res = lhs | rhs; break;
        case 9: res = lhs ^ rhs; break;
        default: break;
    }
    q->vars[dst_idx] = (uint16_t)res;
    q->ccr_flags = (uint8_t)((carry ? 1u : 0u) | (((uint16_t)res == 0) ? 4u : 0u) | (((uint16_t)res & 0x8000u) ? 8u : 0u));
}

static uint16_t q_read_cond_operand(c352_quattro *q, quattro_track *tr, uint8_t bits) {
    if (bits & 2u) {
        if (bits & 1u) {
            uint16_t v = seq_le16(q, tr->bank, tr->pc);
            tr->pc = (uint16_t)(tr->pc + 2u);
            return v;
        }
        return seq_u8(q, tr->bank, tr->pc++);
    }
    uint8_t idx = seq_u8(q, tr->bank, tr->pc++);
    if (bits & 1u) idx = (uint8_t)(q->vars[idx] & 0xFFu);
    return q->vars[idx];
}

static void q_exec_cond_branch(c352_quattro *q, quattro_track *tr) {
    /* Mirrors 0x4d9c..0x4eea */
    uint8_t op = seq_u8(q, tr->bank, tr->pc++);
    uint16_t rhs = q_read_cond_operand(q, tr, (uint8_t)((op >> 6) & 3u));
    uint16_t lhs = q_read_cond_operand(q, tr, (uint8_t)((op >> 4) & 3u));
    int taken = 0;
    switch (op & 0x0Fu) {
        case 0: taken = (lhs == rhs); break;
        case 1: taken = (lhs != rhs); break;
        case 2: taken = (lhs <= rhs); break;
        case 3: taken = (lhs >= rhs); break;
        case 4: taken = (lhs <  rhs); break;
        case 5: taken = (lhs >  rhs); break;
        case 6: taken = (q->ccr_flags & 1u) == 0; break;
        case 7: taken = (q->ccr_flags & 1u) != 0; break;
        case 8: taken = (q->ccr_flags & 8u) == 0; break;
        case 9: taken = (q->ccr_flags & 8u) != 0; break;
        default: break;
    }
    uint16_t t_pc   = seq_le16(q, tr->bank, tr->pc);
    uint8_t  t_bank = seq_u8(q, tr->bank, (uint16_t)(tr->pc + 2u));
    uint16_t f_pc   = seq_le16(q, tr->bank, (uint16_t)(tr->pc + 3u));
    uint8_t  f_bank = seq_u8(q, tr->bank, (uint16_t)(tr->pc + 5u));
    tr->pc   = taken ? t_pc : f_pc;
    tr->bank = taken ? t_bank : f_bank;
}

static void q_step_track(c352_quattro *q, int slot) {
    quattro_track *tr = &q->tracks[slot];
    if ((int16_t)(tr->next_tick - q->global_tick) > 0) {
        return;
    }

    if (tr->rest_ticks > 0) {
        tr->rest_ticks--;
    } else {
        int guard = 256;
        while (guard-- > 0) {
            uint8_t raw = seq_u8(q, tr->bank, tr->pc++);
            if (raw & 0x80u) {
                tr->rest_ticks = raw & 0x7Fu;
                break;
            }
            uint8_t op = raw & 0x3Fu;
            switch (op) {
                case 0x00:
                case 0x05:
                case 0x16:
                    break;
                case 0x01: { /* Write byte to addr (3B) */
                    tr->pc = (uint16_t)(tr->pc + 3u);
                    break;
                }
                case 0x02: { /* Write word to addr (4B): handle 0x00dc -> master_pitch */
                    uint16_t addr = seq_le16(q, tr->bank, tr->pc);
                    uint16_t val  = seq_le16(q, tr->bank, (uint16_t)(tr->pc + 2u));
                    tr->pc = (uint16_t)(tr->pc + 4u);
                    if (addr == 0x00DCu) q->master_pitch = (int16_t)val;
                    break;
                }
                case 0x03: /* Write track byte register */
                case 0x06: /* Clear ext_tempo_mode + write track reg */
                case 0x07: /* Set atten_var = -1 + write track reg */
                case 0x2D: { /* Clear tempo_mult/mode + write track reg */
                    if (op == 0x06) tr->ext_tempo_mode = 0;
                    else if (op == 0x07) tr->atten_var = -1;
                    else if (op == 0x2D) { tr->tempo_mult = 0; tr->tempo_mode = 0; }
                    uint8_t r = seq_u8(q, tr->bank, tr->pc++);
                    uint8_t v = seq_u8(q, tr->bank, tr->pc++);
                    if (r & 0x80u) v = (uint8_t)(q->vars[v] & 0xFFu);
                    switch (r & 0x7Fu) {
                        case 0x06: tr->atten_base = v; break;
                        case 0x07: tr->step_scale = v; break;
                        case 0x08: tr->tempo_frac = v; break;
                        case 0x09: tr->tempo_int  = v; break;
                        case 0x0C: tr->tempo_mult = v; break;
                        case 0x0D: tr->tempo_mode = v; break;
                        case 0x13: tr->skip_wait  = v; break;
                        case 0x17: tr->flags      = v; break;
                        case 0x1A: tr->rest_ticks = v; break;
                        case 0x1B: tr->ext_tempo_mode = v; break;
                        default: break;
                    }
                    break;
                }
                case 0x04: q_exec_ch_reg_op(q, slot, raw, 0x04); break;
                case 0x08: q_exec_ch_reg_op(q, slot, raw, 0x08); break;
                case 0x0F: q_exec_ch_reg_op(q, slot, raw, 0x0F); break;
                case 0x1A: q_exec_ch_reg_op(q, slot, raw, 0x1A); break;
                case 0x1B: q_exec_ch_reg_op(q, slot, raw, 0x1B); break;
                case 0x1C: q_exec_ch_reg_op(q, slot, raw, 0x1C); break;
                case 0x1D: q_exec_ch_reg_op(q, slot, raw, 0x1D); break;
                case 0x28: q_exec_ch_reg_op(q, slot, raw, 0x28); break;
                case 0x29: q_exec_ch_reg_op(q, slot, raw, 0x29); break;
                case 0x2A: q_exec_ch_reg_op(q, slot, raw, 0x2A); break;
                case 0x2B: q_exec_ch_reg_op(q, slot, raw, 0x2B); break;

                case 0x09: { /* External tempo variable */
                    tr->ext_tempo_mode = 0xFFu;
                    tr->ext_tempo_var  = seq_u8(q, tr->bank, tr->pc++);
                    break;
                }
                case 0x0A: { /* External track attenuation variable */
                    tr->atten_var = (int)seq_u8(q, tr->bank, tr->pc++);
                    break;
                }
                case 0x0B: { /* Exponential tempo ramp (0x49ea) */
                    tr->tempo_int  = seq_u8(q, tr->bank, tr->pc++);
                    tr->tempo_frac = 0;
                    uint8_t rate = seq_u8(q, tr->bank, tr->pc++);
                    tr->tempo_mult = (uint8_t)(((uint16_t)rate * 0xA4u) >> 7);
                    tr->tempo_mode = 0xFFu;
                    break;
                }
                case 0x0C: { /* Swing / tempo table (0x4a12) */
                    uint8_t len = seq_u8(q, tr->bank, tr->pc++);
                    tr->tempo_mode = len;
                    tr->tempo_tbl_start = tr->pc;
                    tr->tempo_tbl_ptr   = tr->pc;
                    tr->pc = (uint16_t)(tr->pc + len);
                    break;
                }
                case 0x0D: { /* Spawn child track (immediate seq_id, 0x4a54) */
                    uint8_t child_slot = seq_u8(q, tr->bank, tr->pc++);
                    uint16_t child_seq = seq_le16(q, tr->bank, tr->pc);
                    tr->pc = (uint16_t)(tr->pc + 2u);
                    if (child_slot < QUATTRO_MAX_SLOTS) {
                        q->cmd_words[child_slot] = (uint16_t)((child_seq & 0x07FFu) | 0x4800u);
                        q->tracks[child_slot].parent_slot = slot;
                    }
                    break;
                }
                case 0x0E: { /* Spawn child track (seq_id from var, 0x4a32) */
                    uint8_t child_slot = seq_u8(q, tr->bank, tr->pc++);
                    uint8_t vi = seq_u8(q, tr->bank, tr->pc++);
                    if (child_slot < QUATTRO_MAX_SLOTS) {
                        q->cmd_words[child_slot] = (uint16_t)((q->vars[vi] & 0x07FFu) | 0x4800u);
                        q->tracks[child_slot].parent_slot = slot;
                    }
                    break;
                }
                case 0x10: { /* Unconditional jump (0x5432) */
                    uint16_t old_pc = tr->pc;
                    uint8_t  old_bk = tr->bank;
                    uint16_t npc = seq_le16(q, tr->bank, tr->pc);
                    uint8_t  nbk = seq_u8(q, tr->bank, (uint16_t)(tr->pc + 2u));
                    if (nbk == old_bk && npc < old_pc) {
                        tr->backward_jumps++;
                        if (tr->backward_jumps == 1) tr->first_loop_frame = q->rendered_frames;
                        tr->last_loop_frame = q->rendered_frames;
                    }
                    tr->pc = npc;
                    tr->bank = nbk;
                    break;
                }
                case 0x11: { /* Subroutine call (0x5216) */
                    uint16_t npc = seq_le16(q, tr->bank, tr->pc);
                    uint8_t  nbk = seq_u8(q, tr->bank, (uint16_t)(tr->pc + 2u));
                    if (tr->call_sp < 8u) {
                        tr->call_stack[tr->call_sp].ret_pc   = (uint16_t)(tr->pc + 3u);
                        tr->call_stack[tr->call_sp].ret_bank = tr->bank;
                        tr->call_sp++;
                    }
                    tr->pc = npc;
                    tr->bank = nbk;
                    break;
                }
                case 0x12: { /* Counted loop (0x544a) */
                    uint8_t  cnt = seq_u8(q, tr->bank, tr->pc);
                    uint16_t npc = seq_le16(q, tr->bank, (uint16_t)(tr->pc + 1u));
                    uint8_t  nbk = seq_u8(q, tr->bank, (uint16_t)(tr->pc + 3u));
                    if (tr->loop_sp > 0 &&
                        tr->loop_stack[tr->loop_sp - 1u].pc == tr->pc &&
                        tr->loop_stack[tr->loop_sp - 1u].bank == tr->bank) {
                        tr->loop_stack[tr->loop_sp - 1u].count--;
                        if (tr->loop_stack[tr->loop_sp - 1u].count == 0) {
                            tr->loop_sp--;
                            tr->pc = (uint16_t)(tr->pc + 4u);
                        } else {
                            tr->pc = npc;
                            tr->bank = nbk;
                        }
                    } else {
                        if (tr->loop_sp < 6u) {
                            tr->loop_stack[tr->loop_sp].count = cnt;
                            tr->loop_stack[tr->loop_sp].bank  = tr->bank;
                            tr->loop_stack[tr->loop_sp].pc    = tr->pc;
                            tr->loop_sp++;
                        }
                        tr->pc = npc;
                        tr->bank = nbk;
                    }
                    break;
                }
                case 0x13: { /* Repeat-break on final iteration (0x54ea) */
                    uint8_t  cnt = seq_u8(q, tr->bank, tr->pc);
                    uint16_t npc = seq_le16(q, tr->bank, (uint16_t)(tr->pc + 1u));
                    uint8_t  nbk = seq_u8(q, tr->bank, (uint16_t)(tr->pc + 3u));
                    if (tr->brk_sp > 0 &&
                        tr->brk_stack[tr->brk_sp - 1u].pc == tr->pc &&
                        tr->brk_stack[tr->brk_sp - 1u].bank == tr->bank) {
                        tr->brk_stack[tr->brk_sp - 1u].count--;
                        if (tr->brk_stack[tr->brk_sp - 1u].count == 0) {
                            tr->brk_sp--;
                            tr->pc = npc;
                            tr->bank = nbk;
                        } else {
                            tr->pc = (uint16_t)(tr->pc + 4u);
                        }
                    } else {
                        if (tr->brk_sp < 6u) {
                            tr->brk_stack[tr->brk_sp].count = (uint8_t)(cnt - 1u);
                            tr->brk_stack[tr->brk_sp].bank  = tr->bank;
                            tr->brk_stack[tr->brk_sp].pc    = tr->pc;
                            tr->brk_sp++;
                        }
                        tr->pc = (uint16_t)(tr->pc + 4u);
                    }
                    break;
                }
                case 0x14: { /* Return from call, or stop track if stack empty (0x5262) */
                    if (tr->call_sp > 0) {
                        tr->call_sp--;
                        tr->pc   = tr->call_stack[tr->call_sp].ret_pc;
                        tr->bank = tr->call_stack[tr->call_sp].ret_bank;
                        break;
                    }
                    q_stop_track_slot(q, slot);
                    return;
                }
                case 0x15: { /* Stop track unconditionally (0x526c) */
                    q_stop_track_slot(q, slot);
                    return;
                }
                case 0x17: { /* Null-terminated string / marker (0x51f2) */
                    while (seq_u8(q, tr->bank, tr->pc++) != 0) {}
                    break;
                }
                case 0x18: /* Write masked bytes to sub-channel (0x4ac6) */
                case 0x19: { /* Write masked bytes to preset[id] (0x4ade) */
                    uint8_t idx = seq_u8(q, tr->bank, tr->pc++);
                    uint16_t bmask = seq_le16(q, tr->bank, tr->pc);
                    tr->pc = (uint16_t)(tr->pc + 2u);
                    uint8_t *dst = (op == 0x18)
                        ? tr->ch[(idx > 0 ? idx - 1u : 0u) & 7u].reg
                        : q->presets[idx];
                    if (bmask & 0x8000u) {
                        uint16_t w = seq_le16(q, tr->bank, tr->pc);
                        tr->pc = (uint16_t)(tr->pc + 2u);
                        dst[0] = (uint8_t)(w >> 8);
                        dst[1] = (uint8_t)(w & 0xFFu);
                    }
                    bmask <<= 1;
                    int off = 2;
                    while (bmask != 0 && off < 16) {
                        if (bmask & 0x8000u) {
                            dst[off] = seq_u8(q, tr->bank, tr->pc++);
                        }
                        bmask <<= 1;
                        off++;
                    }
                    break;
                }
                case 0x1E: q_exec_var_alu(q, tr); break;
                case 0x1F: q_exec_cond_branch(q, tr); break;

                case 0x20: case 0x21: case 0x22: case 0x23:
                case 0x24: case 0x25: case 0x26: case 0x27: {
                    /* Note / vel / delay / pan trigger (0x4eec..0x5072) */
                    uint8_t kind = (uint8_t)((op - 0x20u) >> 1);
                    int indirect = (op & 1u) != 0;
                    int broadcast = (raw & 0x40u) != 0;
                    uint8_t mask = seq_u8(q, tr->bank, tr->pc++);
                    uint8_t bval = broadcast ? seq_u8(q, tr->bank, tr->pc++) : 0;

                    if (tr->flags & 0x80u) {
                        if (!broadcast) {
                            for (int c = 0; c < QUATTRO_SUB_CHANNELS; c++) {
                                if (mask & (0x80u >> c)) tr->pc++;
                            }
                        }
                        break;
                    }

                    for (int c = 0; c < QUATTRO_SUB_CHANNELS; c++) {
                        uint8_t bit = (mask & (0x80u >> c)) ? 0x80u : 0u;
                        tr->ch[c].last_mask_bit = bit;
                        if (!bit) continue;
                        uint8_t v = broadcast ? bval : seq_u8(q, tr->bank, tr->pc++);
                        tr->ch[c].last_note = v;
                        q_queue_note(q, slot, c, kind, v, indirect);
                    }

                    /* Echo / linked sub-channels (0x5002..0x5060) */
                    for (int c = 0; c < QUATTRO_SUB_CHANNELS; c++) {
                        if (mask & (0x80u >> c)) continue;
                        uint8_t link = tr->ch[c].reg[0x14];
                        if (link >= 1u && link <= QUATTRO_SUB_CHANNELS) {
                            int src_c = link - 1;
                            if (tr->ch[src_c].last_mask_bit & 0x80u) {
                                q_queue_note(q, slot, c, kind, tr->ch[src_c].last_note, indirect);
                            }
                        }
                    }

                    /* End-of-step wait check (0x46fa..0x4712) */
                    if (tr->flags != 0) break;
                    if (tr->skip_wait > 0) {
                        tr->skip_wait--;
                        break;
                    }
                    goto advance_tick;
                }
                case 0x2C: { /* Select pan curve mode (0x56ac) */
                    q->pan_curve_mode = (seq_u8(q, tr->bank, tr->pc++) != 0) ? 1 : 0;
                    break;
                }
                case 0x2E: { /* Load 64-byte custom pan table (0x56c8) */
                    for (int k = 0; k < 64; k++) q->pan_custom_tbl[k] = seq_u8(q, tr->bank, tr->pc++);
                    q->use_custom_pan_tbl = 1;
                    break;
                }
                case 0x2F: { /* Raw memory read/write into var (0x56ee, 5 bytes) */
                    tr->pc = (uint16_t)(tr->pc + 5u);
                    break;
                }
                case 0x30: { /* Set 16-bit vol/pitch env ID on channel mask (0x5754) */
                    uint8_t mask = seq_u8(q, tr->bank, tr->pc++);
                    uint8_t rbyte = seq_u8(q, tr->bank, tr->pc++);
                    int broadcast = (raw & 0x40u) != 0;
                    int indirect  = (rbyte & 0x80u) != 0;
                    uint8_t reg   = rbyte & 0x7Fu;
                    uint16_t bval = 0;
                    if (broadcast) {
                        if (indirect) {
                            bval = seq_u8(q, tr->bank, tr->pc++);
                        } else {
                            bval = seq_le16(q, tr->bank, tr->pc);
                            tr->pc = (uint16_t)(tr->pc + 2u);
                        }
                    }
                    for (int c = 0; c < QUATTRO_SUB_CHANNELS; c++) {
                        if (!(mask & (0x80u >> c))) continue;
                        uint16_t v;
                        if (broadcast) {
                            v = indirect ? q->vars[bval & 0xFFu] : bval;
                        } else if (indirect) {
                            v = q->vars[seq_u8(q, tr->bank, tr->pc++)];
                        } else {
                            v = seq_le16(q, tr->bank, tr->pc);
                            tr->pc = (uint16_t)(tr->pc + 2u);
                        }
                        if (reg == 0x06u) {
                            tr->ch[c].reg[0x06] = (uint8_t)(v & 0xFFu);
                            tr->ch[c].reg[0x1E] = (uint8_t)(v >> 8);
                        } else {
                            tr->ch[c].reg[0x07] = (uint8_t)(v & 0xFFu);
                            tr->ch[c].reg[0x1F] = (uint8_t)(v >> 8);
                        }
                    }
                    break;
                }
                default:
                    break;
            }
        }
    }

advance_tick:;
    /* Compute delta ticks until next step (0x4722..0x47e6) */
    uint16_t dt;
    if (tr->ext_tempo_mode != 0) {
        dt = q->vars[tr->ext_tempo_var];
    } else {
        uint8_t tempo_used = tr->tempo_int;
        if (tr->tempo_mode == 0xFFu) {
            uint32_t cur = ((uint32_t)tr->tempo_int << 8) | tr->tempo_frac;
            uint32_t prod = (cur * ((uint32_t)tr->tempo_mult << 8)) << 1;
            uint32_t hi16 = prod >> 16;
            if (prod < cur && tr->tempo_mult > 0x80u) {
                tr->tempo_int = 0xFFu;
                tr->tempo_mode = 0;
            } else if (hi16 < 0x0100u) {
                tr->tempo_int = 1u;
                tr->tempo_mode = 0;
            } else {
                tr->tempo_int  = (uint8_t)(hi16 >> 8);
                tr->tempo_frac = (uint8_t)(hi16 & 0xFFu);
            }
        } else if (tr->tempo_mode > 0) {
            tr->tempo_mode--;
            uint8_t b = seq_u8(q, tr->bank, tr->tempo_tbl_ptr);
            if (b == 0xFFu) {
                tr->tempo_mode = 0xFEu;
                tr->tempo_tbl_ptr = tr->tempo_tbl_start;
                b = seq_u8(q, tr->bank, tr->tempo_tbl_ptr);
            }
            tr->tempo_int = b;
            tr->tempo_tbl_ptr++;
            tempo_used = b;
        }
        dt = (uint16_t)((uint16_t)tempo_used * (uint16_t)tr->step_scale);
    }
    tr->next_tick = (uint16_t)(tr->next_tick + dt);
}

/* ---- 120 Hz master Quattro tick (0x4092 + 0x411c + 0x5850) ------------------ */

static void q_tick_120hz(c352_quattro *q) {
    q->global_tick = (uint16_t)(q->global_tick + 0x0040u);

    /* 1. Step all 32 sequence tracks (0x411c..0x41d2) */
    for (int s = 0; s < QUATTRO_MAX_SLOTS; s++) {
        uint16_t cmd = q->cmd_words[s];
        if (cmd & 0x4000u) {
            q_start_track_slot(q, s);
            continue;
        }
        quattro_track *tr = &q->tracks[s];
        if ((tr->cmd & 0x8000u) == 0) continue;

        uint16_t parent_cmd = q->cmd_words[tr->parent_slot];
        tr->cmd = parent_cmd;
        if ((parent_cmd & 0x8000u) == 0) {
            q_stop_track_slot(q, s);
            continue;
        }

        q_step_track(q, s);
        if ((tr->cmd & 0x8000u) == 0) continue;

        /* Fade / mute attenuation update (0x41f2..0x426e) */
        uint8_t base_a = (tr->atten_var >= 0)
            ? (uint8_t)(q->vars[tr->atten_var] & 0xFFu)
            : tr->atten_base;
        uint16_t fm = tr->cmd & 0x3000u;
        if (fm == 0) {
            tr->atten_eff = base_a;
        } else if (fm & 0x2000u) {
            tr->fade_accum = (uint16_t)(tr->fade_accum + ((uint16_t)q->fade_rate << 1));
            if (tr->fade_accum >= 0xD000u) {
                q->cmd_words[s] &= 0x7FFFu;
                tr->atten_eff = 0xFFu;
            } else {
                uint32_t a = (uint32_t)base_a + (uint32_t)(tr->fade_accum >> 8);
                tr->atten_eff = (a > 255u) ? 255u : (uint8_t)a;
            }
        } else {
            uint32_t a = (uint32_t)base_a + (uint32_t)q->mute_atten;
            tr->atten_eff = (a > 255u) ? 255u : (uint8_t)a;
        }
    }

    /* 2. Pop scheduled voice events & run per-voice envelopes/LFO (0x5850..0x5956) */
    for (int hw = 0; hw < C352_NUM_VOICES; hw++) {
        quattro_vstate *vs = &q->vstate[hw];
        while (vs->ring_rd != vs->ring_wr) {
            quattro_event *ev = &vs->ring[vs->ring_rd & (QUATTRO_RING_SIZE - 1)];
            if ((int16_t)(ev->time - q->global_tick) > 0) break;
            vs->ring_rd++;
            /* Pop latest due event (0x5894..0x58da coalesces multiple overdue events) */
            while (vs->ring_rd != vs->ring_wr) {
                quattro_event *nxt = &vs->ring[vs->ring_rd & (QUATTRO_RING_SIZE - 1)];
                if ((int16_t)(nxt->time - q->global_tick) > 0) break;
                ev = nxt;
                vs->ring_rd++;
            }
            q_voice_keyon(q, hw, ev);
        }
        if (vs->active) {
            q_voice_update(q, hw);
        }
    }

    /* 3. Flush C352 key-on latch (write @0x280404) */
    c352_chip_keyon_flush(&q->chip);
}

/* ---- Public API ------------------------------------------------------------- */

void c352_quattro_init(c352_quattro *q,
                       const uint8_t *sub_rom, size_t sub_size,
                       const uint8_t *wave_rom, size_t wave_size) {
    memset(q, 0, sizeof *q);
    q->sub_rom = sub_rom;
    q->sub_size = sub_size;
    c352_chip_init(&q->chip, wave_rom, wave_size);

    q->tbl_seq      = rom_le16(sub_rom, sub_size, 0x8000u);
    q->tbl_wave     = rom_le16(sub_rom, sub_size, 0x8002u);
    q->tbl_penv     = rom_le16(sub_rom, sub_size, 0x8004u);
    q->tbl_venv     = rom_le16(sub_rom, sub_size, 0x8006u);
    q->tbl_panenv   = rom_le16(sub_rom, sub_size, 0x8008u);
    q->tbl_lfo      = rom_le16(sub_rom, sub_size, 0x800Au);
    q->tbl_keysplit = rom_le16(sub_rom, sub_size, 0x800Cu);

    c352_quattro_reset(q);
}

void c352_quattro_reset(c352_quattro *q) {
    const uint8_t *sr = q->sub_rom;
    size_t ss = q->sub_size;
    const uint8_t *wr = q->chip.wave_rom;
    size_t ws = q->chip.wave_size;
    uint16_t t0 = q->tbl_seq, t1 = q->tbl_wave, t2 = q->tbl_penv;
    uint16_t t3 = q->tbl_venv, t4 = q->tbl_panenv, t5 = q->tbl_lfo, t6 = q->tbl_keysplit;

    memset(q, 0, sizeof *q);
    q->sub_rom = sr; q->sub_size = ss;
    q->tbl_seq = t0; q->tbl_wave = t1; q->tbl_penv = t2;
    q->tbl_venv = t3; q->tbl_panenv = t4; q->tbl_lfo = t5; q->tbl_keysplit = t6;
    c352_chip_init(&q->chip, wr, ws);

    q->fade_rate  = 0x86u;
    q->mute_atten = 0x1Cu;
    q->pan_mask   = 0xFFu;
    q->rng_seq    = 0x5555u;
    q->rng_lfo    = 0x5555u;

    for (int i = 0; i < C352_NUM_VOICES; i++) {
        q->vowner_slot[i] = -1;
        q->vowner_ch[i]   = -1;
        q->vstate[i].wave_id    = 0xFFFFu;
        q->vstate[i].owner_slot = -1;
        q->vstate[i].owner_ch   = -1;
        q->vstate[i].owner_var_vol = -1;
    }
    for (int s = 0; s < QUATTRO_MAX_SLOTS; s++) {
        q->tracks[s].parent_slot = s;
        q->tracks[s].atten_var = -1;
    }
}

void c352_quattro_write_cmd(c352_quattro *q, int slot, uint16_t cmd) {
    if (slot < 0 || slot >= QUATTRO_MAX_SLOTS) return;
    q->cmd_words[slot] = cmd;
}

void c352_quattro_start_seq(c352_quattro *q, int slot, uint16_t seq_id) {
    if (slot < 0 || slot >= QUATTRO_MAX_SLOTS) return;
    q->cmd_words[slot] = (uint16_t)((seq_id & 0x07FFu) | 0x4000u);
}

void c352_quattro_stop_slot(c352_quattro *q, int slot) {
    if (slot < 0 || slot >= QUATTRO_MAX_SLOTS) return;
    q_stop_track_slot(q, slot);
}

void c352_quattro_stop_all(c352_quattro *q) {
    for (int s = 0; s < QUATTRO_MAX_SLOTS; s++) {
        q_stop_track_slot(q, s);
    }
}

void c352_quattro_write_var(c352_quattro *q, uint8_t idx, uint16_t val) {
    q->vars[idx] = val;
}

uint16_t c352_quattro_read_var(const c352_quattro *q, uint8_t idx) {
    return q->vars[idx];
}

int c352_quattro_is_active(const c352_quattro *q) {
    for (int s = 0; s < QUATTRO_MAX_SLOTS; s++) {
        if (q->cmd_words[s] & 0xC000u) return 1;
    }
    for (int v = 0; v < C352_NUM_VOICES; v++) {
        if (q->chip.v[v].flags & (C352_FLG_BUSY | C352_FLG_KEYON)) return 1;
    }
    return 0;
}

int c352_quattro_slot_loops(const c352_quattro *q, int slot) {
    if (slot < 0 || slot >= QUATTRO_MAX_SLOTS) return 0;
    return q->tracks[slot].backward_jumps;
}

uint64_t c352_quattro_slot_first_loop_frame(const c352_quattro *q, int slot) {
    if (slot < 0 || slot >= QUATTRO_MAX_SLOTS) return 0;
    return q->tracks[slot].first_loop_frame;
}

uint64_t c352_quattro_slot_last_loop_frame(const c352_quattro *q, int slot) {
    if (slot < 0 || slot >= QUATTRO_MAX_SLOTS) return 0;
    return q->tracks[slot].last_loop_frame;
}

static inline int16_t clamp_s16(int32_t v) {
    if (v > 32767) return 32767;
    if (v < -32768) return -32768;
    return (int16_t)v;
}

void c352_quattro_render(c352_quattro *q, int16_t *stereo_out, size_t frame_count) {
    for (size_t i = 0; i < frame_count; i++) {
        int32_t acc_l = 0, acc_r = 0;
        /* 2 C352 chip samples (88,200 Hz) per 44,100 Hz output frame */
        for (int sub = 0; sub < 2; sub++) {
            if (q->chip_tick_accum == 0) {
                q_tick_120hz(q);
                q->chip_tick_accum = QUATTRO_TICKS_PER_CHIP;
            }
            q->chip_tick_accum--;

            int32_t sl = 0, sr = 0;
            c352_chip_step_stereo(&q->chip, q->sub_rom, q->sub_size, &sl, &sr);
            acc_l += sl;
            acc_r += sr;
        }
        /* Average 2 chip ticks and apply -12 dB (>> 2) headroom for 24-voice BGM mix */
        stereo_out[i * 2 + 0] = clamp_s16(acc_l >> 3);
        stereo_out[i * 2 + 1] = clamp_s16(acc_r >> 3);
        q->rendered_frames++;
    }
}

/* ---- Optional standalone WAV renderer CLI ----------------------------------- */
#ifdef C352_STANDALONE_MAIN

static uint8_t *load_file_bytes(const char *path, size_t *out_size) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return NULL; }
    long sz = ftell(fp);
    if (sz <= 0) { fclose(fp); return NULL; }
    rewind(fp);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) { fclose(fp); return NULL; }
    if (fread(buf, 1, (size_t)sz, fp) != (size_t)sz) {
        free(buf);
        fclose(fp);
        return NULL;
    }
    fclose(fp);
    *out_size = (size_t)sz;
    return buf;
}

static void write_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void write_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static int write_wav_stereo_44100(const char *path, const int16_t *pcm, size_t frames) {
    FILE *fp = fopen(path, "wb");
    if (!fp) return -1;
    uint32_t data_bytes = (uint32_t)(frames * 4u);
    uint8_t hdr[44];
    memcpy(hdr + 0, "RIFF", 4);
    write_le32(hdr + 4, 36u + data_bytes);
    memcpy(hdr + 8, "WAVEfmt ", 8);
    write_le32(hdr + 16, 16u);
    write_le16(hdr + 20, 1u);               /* PCM */
    write_le16(hdr + 22, 2u);               /* stereo */
    write_le32(hdr + 24, C352_OUT_RATE_HZ); /* 44100 Hz */
    write_le32(hdr + 28, C352_OUT_RATE_HZ * 4u);
    write_le16(hdr + 32, 4u);
    write_le16(hdr + 34, 16u);
    memcpy(hdr + 36, "data", 4);
    write_le32(hdr + 40, data_bytes);
    if (fwrite(hdr, 1, sizeof hdr, fp) != sizeof hdr) { fclose(fp); return -1; }
    if (fwrite(pcm, 4, frames, fp) != frames) { fclose(fp); return -1; }
    fclose(fp);
    return 0;
}

int main(int argc, char **argv) {
    if (argc < 5) {
        fprintf(stderr, "Usage: %s <sub_h83002.bin> <c352_wave0.bin> <seq_id> <out.wav> [max_sec] [target_loops]\n", argv[0]);
        return 2;
    }
    size_t sub_sz = 0, wave_sz = 0;
    uint8_t *sub_rom  = load_file_bytes(argv[1], &sub_sz);
    uint8_t *wave_rom = load_file_bytes(argv[2], &wave_sz);
    if (!sub_rom || !wave_rom) {
        fprintf(stderr, "Failed to load sub/wave ROM files\n");
        free(sub_rom); free(wave_rom);
        return 1;
    }
    uint16_t seq_id = (uint16_t)strtoul(argv[3], NULL, 0);
    double max_sec = (argc >= 6) ? atof(argv[5]) : 120.0;
    int target_loops = (argc >= 7) ? atoi(argv[6]) : 1;
    if (max_sec <= 0.0) max_sec = 60.0;

    c352_quattro *q = (c352_quattro *)calloc(1, sizeof *q);
    if (!q) { free(sub_rom); free(wave_rom); return 1; }
    c352_quattro_init(q, sub_rom, sub_sz, wave_rom, wave_sz);

    /* Run seq[0] init for 10 ticks to set default driver vars/pan if present, then stop */
    c352_quattro_start_seq(q, 0, 0);
    int16_t warmup[4096];
    c352_quattro_render(q, warmup, 1024);
    c352_quattro_stop_all(q);
    q->rendered_frames = 0;

    c352_quattro_start_seq(q, 0, seq_id);

    size_t max_frames = (size_t)(max_sec * (double)C352_OUT_RATE_HZ);
    int16_t *pcm = (int16_t *)malloc(max_frames * 2u * sizeof(int16_t));
    if (!pcm) { free(q); free(sub_rom); free(wave_rom); return 1; }

    size_t rendered = 0;
    const size_t chunk = 1024;
    size_t silent_tail = 0;
    int32_t peak = 0;
    while (rendered < max_frames) {
        size_t n = (max_frames - rendered < chunk) ? (max_frames - rendered) : chunk;
        c352_quattro_render(q, pcm + rendered * 2u, n);
        int32_t chunk_peak = 0;
        for (size_t i = 0; i < n * 2u; i++) {
            int32_t a = pcm[(rendered * 2u) + i];
            if (a < 0) a = -a;
            if (a > chunk_peak) chunk_peak = a;
        }
        if (chunk_peak > peak) peak = chunk_peak;
        rendered += n;

        if (target_loops > 0 && c352_quattro_slot_loops(q, 0) >= target_loops && rendered > C352_OUT_RATE_HZ * 5u) {
            break;
        }
        if (!c352_quattro_is_active(q) && rendered > C352_OUT_RATE_HZ / 2u) {
            silent_tail += n;
            if (silent_tail >= C352_OUT_RATE_HZ / 2u) break;
        } else {
            silent_tail = 0;
        }
    }

    /* Trim to exact loop point if looping BGM completed target_loops */
    size_t out_frames = rendered;
    if (target_loops > 0 && c352_quattro_slot_loops(q, 0) >= target_loops) {
        uint64_t lf = c352_quattro_slot_last_loop_frame(q, 0);
        if (lf > C352_OUT_RATE_HZ * 5u && lf <= rendered) {
            out_frames = (size_t)lf;
        }
    }

    int rc = write_wav_stereo_44100(argv[4], pcm, out_frames);
    if (rc == 0) {
        printf("seq=%u frames=%zu dur=%.2fs loops=%d peak=%d\n",
               (unsigned)seq_id, out_frames, (double)out_frames / (double)C352_OUT_RATE_HZ,
               c352_quattro_slot_loops(q, 0), (int)peak);
    } else {
        fprintf(stderr, "Failed to write %s\n", argv[4]);
    }

    free(pcm);
    free(q);
    free(sub_rom);
    free(wave_rom);
    return (rc == 0) ? 0 : 1;
}

#endif /* C352_STANDALONE_MAIN */
