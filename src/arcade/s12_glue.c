/* OpenEhrgeiz: clean-room Namco System 12 hardware & PSY-Q runtime glue for Ehrgeiz Arcade.
 *
 * Bridges the recompiled Ehrgeiz System 12 MIPS binary (EG2/VER.A or EG3/VER.A) to:
 *   1. psyq-recomp's 4 MB main RAM, 2 MB VRAM (1024x1024, 512x480i), and direct libgpu/libetc/libapi.
 *   2. External-bus ROM & board MMIO (psx_ext_bus_read / psx_ext_bus_write):
 *        - 0x1F000000:            2 MB banked-ROM page select register
 *        - 0x1F010000..0x1F01FFFF: board control / watchdog pet (0x1F018000)
 *        - 0x1F080000..0x1F083FFF: 16 KB H8/3002 dual-port shared SRAM
 *                                  (Quattro sound command slots, H8 handshake, RTC, JAMMA switches, coins)
 *        - 0x1F140000..0x1F14FFFF: 8 KB parallel EEPROM (16-bit bus, low byte valid)
 *        - 0x1F1B0000..0x1F1BFFFF: COH-700 board control latches
 *        - 0x1FA00000..0x1FBFFFFF: 2 MB banked asset ROM window (ALLBIN + ALLBIN2)
 *        - 0x1FC00000..0x1FFFFFFF: 4 MB main ROM (region word at 0x1FC201FE, ALLBINP at 0x1FDA0000)
 *   3. Live 44.1 kHz stereo Namco C352 + Quattro Ver 2.05 sound synthesis (c352_quattro.c),
 *      fed deterministically each vblank into psyq-recomp's SPU CD audio mixer.
 *   4. Deterministic JAMMA P1/P2 switch & coin-chute updates from psx_pad_buttons[0..1],
 *      supporting both offline play and lockstep 2-player UDP/Relay netplay.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__)
#include <unistd.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#elif defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "runtime.h"
#include "net.h"
#include "devices.h"
#include "c352_quattro.h"

/* ---- System 12 hardware state (deterministic from ROMs + psx_pad_buttons + psx_frames) ---------- */
enum {
    S12_SRAM_SIZE   = 0x4000u,
    S12_EEPROM_SIZE = 0x2000u,
    S12_BANK_BYTES  = 0x200000u,
    S12_AUDIO_CHUNK = 1024u,
};

static uint8_t *g_mainrom;
static size_t   g_mainrom_size;
static uint8_t *g_bankedrom;
static size_t   g_bankedrom_size;
static uint8_t *g_subrom;
static size_t   g_subrom_size;
static uint8_t *g_waverom;
static size_t   g_waverom_size;

static uint8_t  g_sram[S12_SRAM_SIZE];
static uint8_t  g_eeprom[S12_EEPROM_SIZE];
static uint16_t g_bank_sel;
static uint16_t g_prev_pad[2];
static uint16_t g_coin_count[2];
static uint16_t g_board_latch[2];

static c352_quattro g_quattro;
static int          g_quattro_ready;
static uint64_t     g_audio_samples_emitted;
static int16_t      g_audio_buf[S12_AUDIO_CHUNK * 2u];
static int          g_s12_loaded;

/* ---- little-endian helpers for SRAM & ROM reads ------------------------------------------------- */
static void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static uint32_t read_buf_le(const uint8_t *buf, size_t len, size_t off, int size) {
    if (!buf || off + (size_t)size > len) return 0u;
    uint32_t v = 0u;
    for (int i = 0; i < size; i++) v |= (uint32_t)buf[off + (size_t)i] << (i * 8);
    return v;
}

static void write_buf_le(uint8_t *buf, size_t len, size_t off, uint32_t value, int size) {
    if (!buf || off + (size_t)size > len) return;
    for (int i = 0; i < size; i++) buf[off + (size_t)i] = (uint8_t)((value >> (i * 8)) & 0xFFu);
}

/* ---- file & ROM directory discovery ------------------------------------------------------------- */
static uint8_t *load_file_bytes(const char *path, size_t *out_size) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz <= 0 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    if (!buf) { fclose(f); return NULL; }
    if (fread(buf, 1, (size_t)sz, f) != (size_t)sz) {
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *out_size = (size_t)sz;
    return buf;
}

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int dir_has_roms(const char *dir) {
    if (!dir || !dir[0]) return 0;
    char probe[1024];
    int n = snprintf(probe, sizeof probe, "%s/mainrom.bin", dir);
    return n > 0 && (size_t)n < sizeof probe && file_exists(probe);
}

static int find_roms_dir(char *out, size_t cap) {
    const char *opt = psx_game_option("roms");
    if (opt && dir_has_roms(opt)) {
        snprintf(out, cap, "%s", opt);
        return 1;
    }
    const char *env = getenv("OPENEHRGEIZ_ARCADE_ROMS");
    if (env && dir_has_roms(env)) {
        snprintf(out, cap, "%s", env);
        return 1;
    }
    /* Auto-discover <exe_dir>/../roms and <exe_dir>/roms so headless/play/netplay need zero options. */
    char exe_path[1024];
    exe_path[0] = '\0';
#if defined(__linux__)
    ssize_t rlen = readlink("/proc/self/exe", exe_path, sizeof exe_path - 1u);
    if (rlen > 0) exe_path[rlen] = '\0';
#elif defined(__APPLE__)
    uint32_t elen = (uint32_t)(sizeof exe_path - 1u);
    if (_NSGetExecutablePath(exe_path, &elen) != 0) exe_path[0] = '\0';
#elif defined(_WIN32)
    DWORD wlen = GetModuleFileNameA(NULL, exe_path, (DWORD)(sizeof exe_path - 1u));
    if (wlen > 0 && wlen < sizeof exe_path) exe_path[wlen] = '\0';
#endif
    if (exe_path[0]) {
        char *slash = strrchr(exe_path, '/');
#if defined(_WIN32)
        char *bslash = strrchr(exe_path, '\\');
        if (bslash && (!slash || bslash > slash)) slash = bslash;
#endif
        if (slash) {
            *slash = '\0';
            char cand[1024];
            if (snprintf(cand, sizeof cand, "%s/../roms", exe_path) < (int)sizeof cand && dir_has_roms(cand)) {
                snprintf(out, cap, "%s", cand);
                return 1;
            }
            if (snprintf(cand, sizeof cand, "%s/roms", exe_path) < (int)sizeof cand && dir_has_roms(cand)) {
                snprintf(out, cap, "%s", cand);
                return 1;
            }
        }
    }
    if (dir_has_roms("roms")) {
        snprintf(out, cap, "roms");
        return 1;
    }
    return 0;
}

/* ---- H8/3002 dual-port shared SRAM model (0x1F080000..0x1F083FFF) ------------------------------- */
static void s12_init_sram_defaults(void) {
    memset(g_sram, 0, sizeof g_sram);
    memset(g_eeprom, 0, sizeof g_eeprom);
    g_bank_sel = 0u;
    g_prev_pad[0] = 0u;
    g_prev_pad[1] = 0u;
    g_coin_count[0] = 0u;
    g_coin_count[1] = 0u;
    g_board_latch[0] = 0u;
    g_board_latch[1] = 0u;

    /* Quattro sound driver version string at 0x0400 (big-endian bytes packed in halfwords,
     * copied by Ehrgeiz 0x800e88a0 when 0x04FA changes). */
    static const char qver[] = "QUATTRO Ver 2.05";
    for (size_t i = 0; i < sizeof qver; i += 2u) {
        uint8_t hi = (uint8_t)qver[i];
        uint8_t lo = (i + 1u < sizeof qver) ? (uint8_t)qver[i + 1u] : 0u;
        wr_le16(g_sram + 0x0400u + i, (uint16_t)(((uint16_t)hi << 8) | lo));
    }
    wr_le16(g_sram + 0x04FAu, 0x0001u);

    /* Deterministic BCD RTC at 0x3030..0x3037 (1998-06-01 Mon 12:00:00).
     * Ehrgeiz 0x800be3d8 reads 8 bytes via 0x800e8cc0 (high byte first from each u16)
     * and validates byte[0] == 0x19 (BCD century 19) or 0x20 (BCD century 20). */
    wr_le16(g_sram + 0x3030u, 0x1998u); /* century=0x19, year=0x98 */
    wr_le16(g_sram + 0x3032u, 0x0601u); /* month=0x06, day=0x01 */
    wr_le16(g_sram + 0x3034u, 0x0112u); /* dow=0x01, hour=0x12 */
    wr_le16(g_sram + 0x3036u, 0x0000u); /* min=0x00, sec=0x00 */

    /* H8/3002 standard JAMMA mode (0x3004 = 0: JAMMA direct, not JVS). */
    wr_le16(g_sram + 0x3004u, 0x0000u);
    /* Ready / non-busy flags (0x3006, 0x30F0, 0x3240, 0x3300, 0x3800, 0x3802, 0x3806, 0x3940, 0x3A00 = 0). */
}

/* Map PSX_PAD_* (devices.h) to System 12 JAMMA raw switch word (0x1F083140 / 0x1F083142).
 * Verified from Ehrgeiz's own decoder at 0x800e93e4..0x800e9488 and Switch Test at 0x80137c54:
 *   0x8000=START, 0x2000=UP, 0x1000=DOWN, 0x0800=LEFT, 0x0400=RIGHT,
 *   0x0200=BTN1 (Low/Confirm -> CROSS), 0x0100=BTN2 (High -> TRIANGLE),
 *   0x0080=BTN3 (Special -> SQUARE), 0x0040=BTN4 (Guard -> R1 or CIRCLE),
 *   0x0020=BTN5 (L1), 0x0010=BTN6 (L2), 0x0008=EXTRA1, 0x0004=R2.
 * SELECT rising edge inserts a coin in the player's coin chute (0x1F083900 / 0x1F083902). */
static uint16_t pad_to_jamma(uint16_t pad) {
    uint16_t j = 0u;
    if (pad & PSX_PAD_START)    j |= 0x8000u;
    if (pad & PSX_PAD_UP)       j |= 0x2000u;
    if (pad & PSX_PAD_DOWN)     j |= 0x1000u;
    if (pad & PSX_PAD_LEFT)     j |= 0x0800u;
    if (pad & PSX_PAD_RIGHT)    j |= 0x0400u;
    if (pad & PSX_PAD_CROSS)    j |= 0x0200u; /* BUTTON 1 (Low / Confirm) */
    if (pad & PSX_PAD_TRIANGLE) j |= 0x0100u; /* BUTTON 2 (High) */
    if (pad & PSX_PAD_SQUARE)   j |= 0x0080u; /* BUTTON 3 (Special) */
    if (pad & (PSX_PAD_CIRCLE | PSX_PAD_R1)) j |= 0x0040u; /* BUTTON 4 (Guard) */
    if (pad & PSX_PAD_L1)       j |= 0x0020u; /* BUTTON 5 -> L1 */
    if (pad & PSX_PAD_L2)       j |= 0x0010u; /* BUTTON 6 -> L2 */
    if (pad & PSX_PAD_R2)       j |= 0x0004u; /* Extra -> R2 */
    return j;
}

static void s12_update_inputs(void) {
    for (int p = 0; p < 2; p++) {
        uint16_t cur = psx_pad_buttons[p];
        uint16_t rising = (uint16_t)(cur & ~g_prev_pad[p]);
        g_prev_pad[p] = cur;

        /* SELECT rising edge drops 1 coin into Coin Chute 1 (P1) or Coin Chute 2 (P2). */
        if (rising & PSX_PAD_SELECT) {
            g_coin_count[p] = (uint16_t)(g_coin_count[p] + 1u);
            wr_le16(g_sram + 0x3900u + (size_t)p * 2u, g_coin_count[p]);
        }

        uint16_t j = pad_to_jamma(cur);
        wr_le16(g_sram + 0x3140u + (size_t)p * 2u, j);
    }
    /* System switches (0x3380 = Test/DIP1/DIP2): all off during normal arcade gameplay. */
    wr_le16(g_sram + 0x3380u, 0x0000u);
    wr_le16(g_sram + 0x3382u, 0x0000u);
    wr_le16(g_sram + 0x3384u, 0x0000u);
}

static uint32_t s12_sram_read(uint32_t off, int size) {
    off &= (S12_SRAM_SIZE - 1u);
    /* Quattro command/status slots (0x0100..0x013F): reflect live sequencer slot state. */
    if (g_quattro_ready && size == 2 && off >= 0x0100u && off < 0x0140u && (off & 1u) == 0u) {
        int slot = (int)((off - 0x0100u) >> 1);
        return (uint32_t)g_quattro.cmd_words[slot];
    }
    /* Quattro shared variables (0x0200..0x03F9). */
    if (g_quattro_ready && size == 2 && off >= 0x0200u && off < 0x03FAu && (off & 1u) == 0u) {
        uint8_t idx = (uint8_t)((off - 0x0200u) >> 1);
        return (uint32_t)c352_quattro_read_var(&g_quattro, idx);
    }
    return read_buf_le(g_sram, sizeof g_sram, off, size);
}

static void s12_sram_write(uint32_t off, uint32_t value, int size) {
    off &= (S12_SRAM_SIZE - 1u);
    write_buf_le(g_sram, sizeof g_sram, off, value, size);

    if (size != 2 || (off & 1u) != 0u) return;
    uint16_t v16 = (uint16_t)(value & 0xFFFFu);

    /* Quattro 32 command slots (0x0100..0x013E). */
    if (off >= 0x0100u && off < 0x0140u) {
        if (g_quattro_ready) {
            int slot = (int)((off - 0x0100u) >> 1);
            c352_quattro_write_cmd(&g_quattro, slot, v16);
        }
        return;
    }

    /* Quattro shared variables (0x0200..0x03F8). */
    if (off >= 0x0200u && off < 0x03FAu) {
        if (g_quattro_ready) {
            uint8_t idx = (uint8_t)((off - 0x0200u) >> 1);
            c352_quattro_write_var(&g_quattro, idx, v16);
        }
        return;
    }

    /* Quattro volume/sync register: 0x800664f4 waits until SRAM[0x03FC] == SRAM[0x03FE]. */
    if (off == 0x03FEu) {
        wr_le16(g_sram + 0x03FCu, v16);
        return;
    }

    /* H8/3002 boot handshake (main() 0x8001557c writes 0x3163 and polls until 0x7601). */
    if (off == 0x3002u && v16 == 0x3163u) {
        wr_le16(g_sram + 0x3002u, 0x7601u);
        return;
    }

    /* H8/3002 command completion registers (MIPS polls until cleared to 0). */
    if (off == 0x30F0u || off == 0x3800u || off == 0x3A00u) {
        wr_le16(g_sram + off, 0x0000u);
        return;
    }
}

/* ---- External bus hooks (registered on psx_ext_bus_read / psx_ext_bus_write) -------------------- */
static int s12_ext_read(uint32_t physical, int size, uint32_t *out) {
    /* 0x1F000000: Bank select register */
    if (physical >= 0x1F000000u && physical < 0x1F000010u) {
        *out = (uint32_t)g_bank_sel;
        return 1;
    }
    /* 0x1F010000..0x1F01FFFF: Board control / watchdog */
    if (physical >= 0x1F010000u && physical < 0x1F020000u) {
        *out = 0u;
        return 1;
    }
    /* 0x1F080000..0x1F08FFFF: 16 KB H8/3002 dual-port shared SRAM (mirrored) */
    if (physical >= 0x1F080000u && physical < 0x1F090000u) {
        *out = s12_sram_read(physical - 0x1F080000u, size);
        return 1;
    }
    /* 0x1F140000..0x1F14FFFF: 8 KB Parallel EEPROM (16-bit bus stride = 2) */
    if (physical >= 0x1F140000u && physical < 0x1F150000u) {
        uint32_t idx = ((physical - 0x1F140000u) >> 1) & (S12_EEPROM_SIZE - 1u);
        *out = (uint32_t)g_eeprom[idx];
        return 1;
    }
    /* 0x1F1B0000..0x1F1BFFFF: COH-700 board control */
    if (physical >= 0x1F1B0000u && physical < 0x1F1C0000u) {
        if (physical == 0x1F1BFF0Au) *out = g_board_latch[0];
        else if (physical == 0x1F1BFF0Cu) *out = g_board_latch[1];
        else *out = 0u;
        return 1;
    }
    /* 0x1FA00000..0x1FBFFFFF: 2 MB Banked ROM window (raw interleaved bytes; guest swaps 16-bit) */
    if (physical >= 0x1FA00000u && physical < 0x1FC00000u) {
        size_t off = ((size_t)g_bank_sel * S12_BANK_BYTES) + (size_t)(physical - 0x1FA00000u);
        *out = read_buf_le(g_bankedrom, g_bankedrom_size, off, size);
        return 1;
    }
    /* 0x1FC00000..0x1FFFFFFF: 4 MB Main ROM (region word at 0x1FC201FE, ALLBINP at 0x1FDA0000) */
    if (physical >= 0x1FC00000u) {
        size_t off = (size_t)(physical - 0x1FC00000u);
        *out = read_buf_le(g_mainrom, g_mainrom_size, off, size);
        return 1;
    }
    return 0;
}

static int s12_ext_write(uint32_t physical, uint32_t value, int size) {
    /* 0x1F000000: Bank select register */
    if (physical >= 0x1F000000u && physical < 0x1F000010u) {
        g_bank_sel = (uint16_t)(value & 0xFFFFu);
        return 1;
    }
    /* 0x1F010000..0x1F01FFFF: Board control / watchdog pet */
    if (physical >= 0x1F010000u && physical < 0x1F020000u) {
        return 1;
    }
    /* 0x1F080000..0x1F08FFFF: 16 KB H8/3002 dual-port shared SRAM */
    if (physical >= 0x1F080000u && physical < 0x1F090000u) {
        s12_sram_write(physical - 0x1F080000u, value, size);
        return 1;
    }
    /* 0x1F140000..0x1F14FFFF: 8 KB Parallel EEPROM (16-bit bus stride = 2) */
    if (physical >= 0x1F140000u && physical < 0x1F150000u) {
        uint32_t idx = ((physical - 0x1F140000u) >> 1) & (S12_EEPROM_SIZE - 1u);
        g_eeprom[idx] = (uint8_t)(value & 0xFFu);
        return 1;
    }
    /* 0x1F1B0000..0x1F1BFFFF: COH-700 board control */
    if (physical >= 0x1F1B0000u && physical < 0x1F1C0000u) {
        if (physical == 0x1F1BFF0Au) g_board_latch[0] = (uint16_t)(value & 0xFFFFu);
        else if (physical == 0x1F1BFF0Cu) g_board_latch[1] = (uint16_t)(value & 0xFFFFu);
        return 1;
    }
    return 0;
}

/* ---- Per-vblank System 12 hook: deterministic JAMMA update + live C352/Quattro audio ------------ */
static void s12_on_vblank(psx_cpu *c, uint64_t frame) {
    (void)c;
    s12_update_inputs();

    /* Keep SPU CD-audio passthrough active so C352 audio flows to both --sound WAV and SDL3 audio. */
    psx_spu_enable_cd_audio();

    if (g_quattro_ready) {
        /* Exact SPU sample consumption per NTSC frame: PSX_CYCLES_PER_FRAME / 768 (~737.29 pairs). */
        uint64_t target = (frame * (uint64_t)PSX_CYCLES_PER_FRAME) / 768ull;
        if (target > g_audio_samples_emitted) {
            uint64_t todo = target - g_audio_samples_emitted;
            while (todo > 0u) {
                size_t chunk = (todo > S12_AUDIO_CHUNK) ? S12_AUDIO_CHUNK : (size_t)todo;
                c352_quattro_render(&g_quattro, g_audio_buf, chunk);
                psx_spu_cd_samples(g_audio_buf, (unsigned)chunk, C352_OUT_RATE_HZ);
                g_audio_samples_emitted += (uint64_t)chunk;
                todo -= (uint64_t)chunk;
            }
        }
    }
}

/* Compare ROM sets before starting. These fingerprints are synchronization
 * diagnostics only. The importer verifies each archive member separately. */
static uint64_t mix_bytes(uint64_t h, const void *src, size_t bytes) {
    const uint8_t *p = src;
    for (size_t i = 0; i < bytes; ++i) h = (h ^ p[i]) * 1099511628211ull;
    return h;
}

static uint64_t board_state(void) {
    uint64_t h = 14695981039346656037ull;
    /* Only fixed-width fields and arrays. Never hash a pointer or struct padding. */
#define MIX(v) h = mix_bytes(h, &(v), sizeof(v))
    MIX(g_sram); MIX(g_eeprom); MIX(g_bank_sel); MIX(g_prev_pad);
    MIX(g_coin_count); MIX(g_board_latch); MIX(g_audio_samples_emitted);
    MIX(g_quattro.global_tick); MIX(g_quattro.cmd_words); MIX(g_quattro.vars);
    MIX(g_quattro.rng_seq); MIX(g_quattro.rng_lfo); MIX(g_quattro.chip.lfsr);
    for (unsigned i = 0; i < QUATTRO_MAX_SLOTS; i++) {
        const quattro_track *t = &g_quattro.tracks[i];
        MIX(t->cmd); MIX(t->next_tick); MIX(t->pc); MIX(t->bank); MIX(t->rest_ticks);
    }
    for (unsigned i = 0; i < C352_NUM_VOICES; i++) {
        const c352_voice *v = &g_quattro.chip.v[i];
        MIX(v->flags); MIX(v->pos); MIX(v->frac); MIX(v->cur_sample);
        MIX(v->prev_sample); MIX(v->freq); MIX(v->vol_front); MIX(v->vol_rear);
    }
#undef MIX
    return h;
}

/* ---- Game init entry point called by headless.c and play.c -------------------------------------- */
void ehr_archive_init(void);
void psx_game_init(psx_cpu *c) {
    (void)c;
    /* System 12 capacity (safety net in case --ram-4mb/--vram-2mb flags were omitted). */
    psx_memory_set_ram_4mb(1);
    psx_gpu_set_vram_2mb(1);
    psx_overflow_wraps = 1;
    ehr_archive_init();

    if (!g_s12_loaded) {
        char roms_dir[1024];
        if (!find_roms_dir(roms_dir, sizeof roms_dir)) {
            psx_stop(PSX_STOP_ERROR, 0,
                     "System 12 roms/ directory not found (set OPENEHRGEIZ_ARCADE_ROMS or --option roms=DIR)");
        }
        char path[1152];

        snprintf(path, sizeof path, "%s/mainrom.bin", roms_dir);
        g_mainrom = load_file_bytes(path, &g_mainrom_size);
        if (!g_mainrom) psx_stop(PSX_STOP_ERROR, 0, "cannot read %s", path);

        snprintf(path, sizeof path, "%s/bankedroms_raw.bin", roms_dir);
        g_bankedrom = load_file_bytes(path, &g_bankedrom_size);
        if (!g_bankedrom) psx_stop(PSX_STOP_ERROR, 0, "cannot read %s", path);

        snprintf(path, sizeof path, "%s/sub_h83002.bin", roms_dir);
        g_subrom = load_file_bytes(path, &g_subrom_size);

        snprintf(path, sizeof path, "%s/c352_wave0.bin", roms_dir);
        g_waverom = load_file_bytes(path, &g_waverom_size);

        if (g_mainrom_size != 0x400000u || g_bankedrom_size != 0x1c00000u ||
            !g_subrom || g_subrom_size != 0x80000u || !g_waverom || g_waverom_size != 0x800000u)
            psx_stop(PSX_STOP_ERROR, 0, "Incomplete System 12 ROM set. Repeat arcade setup.");
        uint64_t id = mix_bytes(14695981039346656037ull, g_mainrom, g_mainrom_size);
        id = mix_bytes(id, g_bankedrom, g_bankedrom_size);
        id = mix_bytes(id, g_subrom, g_subrom_size);
        id = mix_bytes(id, g_waverom, g_waverom_size);
        id ^= 0x4548524100040001ull;  /* simulation revision, separate from local presentation */
        psx_net_extension(id ? id : 1u, board_state);
        g_s12_loaded = 1;
    }

    s12_init_sram_defaults();
    g_audio_samples_emitted = 0u;
    g_quattro_ready = 0;

    if (g_subrom && g_waverom) {
        c352_quattro_init(&g_quattro, g_subrom, g_subrom_size, g_waverom, g_waverom_size);
        c352_quattro_reset(&g_quattro);
        g_quattro_ready = 1;
    }

    psx_spu_enable_cd_audio();
    psx_ext_bus_read = s12_ext_read;
    psx_ext_bus_write = s12_ext_write;
    psx_game_frame_hook = s12_on_vblank;
}

/* ---- PSY-Q direct library overrides for Ehrgeiz Arcade (config/arcade.json) --------------------- */

/* libapi: root counters */
void s12_libapi_set_rcnt(psx_cpu *c)   { psx_libapi_set_rcnt(c, 0x800cb170u); }
void s12_libapi_get_rcnt(psx_cpu *c)   { psx_libapi_get_rcnt(c, 0x800cb20cu); }
void s12_libapi_start_rcnt(psx_cpu *c) { psx_libapi_start_rcnt(c, 0x800cb244u); }
void s12_libapi_stop_rcnt(psx_cpu *c)  { psx_libapi_stop_rcnt(c, 0x800cb274u); }
void s12_libapi_reset_rcnt(psx_cpu *c) { psx_libapi_reset_rcnt(c, 0x800cb2a8u); }

/* libetc: callbacks, masks, VSync */
void s12_libetc_vsync(psx_cpu *c)              { psx_libetc_vsync(c, 0x800cee64u); }
void s12_libetc_reset_callback(psx_cpu *c)     { psx_libetc_reset_callback(c, 0x800cef60u); }
void s12_libetc_interrupt_callback(psx_cpu *c) { psx_libetc_interrupt_callback(c, 0x800cef90u); }
void s12_libetc_dma_callback(psx_cpu *c)       { psx_libetc_dma_callback(c, 0x800cefc0u); }
void s12_libetc_vsync_callback(psx_cpu *c)     { psx_libetc_vsync_callback(c, 0x800ceff0u); }
void s12_libetc_vsync_callbacks(psx_cpu *c)    { psx_libetc_vsync_callbacks(c, 0x800cf024u); }
void s12_libetc_stop_callback(psx_cpu *c)      { psx_libetc_stop_callback(c, 0x800cf054u); }
void s12_libetc_restart_callback(psx_cpu *c)   { psx_libetc_restart_callback(c, 0x800cf084u); }
void s12_libetc_check_callback(psx_cpu *c)     { psx_libetc_check_callback(c, 0x800cf0b4u); }
void s12_libetc_get_intr_mask(psx_cpu *c)      { psx_libetc_get_intr_mask(c, 0x800cf0c4u); }
void s12_libetc_set_intr_mask(psx_cpu *c)      { psx_libetc_set_intr_mask(c, 0x800cf0dcu); }

/* libgpu: direct GPU (2 MB CXD8654Q VRAM + 512x480i interlace) */
void s12_gpu_reset_graph(psx_cpu *c) {
    uint32_t m = c->r[4] & 7u;
    if (m == 0u || m == 3u || m == 5u) {
        /* System 12 arcade libgpu graph_type table (0x80139ccc / 0x80139ce0):
         *   0=1024x512, 1/2=legacy 1024x1024 (shifted tpage), 3=1024x512, 4=CXD8654Q 1024x1024 (bit-11 Y512). */
        psx_libgpu_direct_init_guest_env(0x80139c4cu);
        uint8_t s12_graph_type = 4u;
        psx_guest_write(0x80139c4cu, &s12_graph_type, 1u);
    }
    psx_libgpu_direct_reset_graph(c, 0x800cbc68u, 0x800cef60u);
    if (m == 0u || m == 3u || m == 5u) c->r[2] = 4u;
}
void s12_gpu_set_debug(psx_cpu *c)     { psx_libgpu_direct_set_debug(c, 0x800cbf00u); }
void s12_gpu_draw_sync_cb(psx_cpu *c)  { psx_libgpu_direct_draw_sync_cb(c, 0x800cc030u); }
void s12_gpu_set_disp_mask(psx_cpu *c) { psx_libgpu_direct_set_disp_mask(c, 0x800cc08cu); }
void s12_gpu_draw_sync(psx_cpu *c)     { psx_libgpu_direct_draw_sync(c, 0x800cc128u); }
void s12_gpu_clear_image(psx_cpu *c)   { psx_libgpu_direct_clear_image(c, 0x800cc2bcu); }
void s12_gpu_clear_image2(psx_cpu *c)  { psx_libgpu_direct_clear_image2(c, 0x800cc350u); }
void s12_gpu_load_image(psx_cpu *c)    { psx_libgpu_direct_load_image(c, 0x800cc3ecu); }
void s12_gpu_store_image(psx_cpu *c)   { psx_libgpu_direct_store_image(c, 0x800cc450u); }
void s12_gpu_move_image(psx_cpu *c)    { psx_libgpu_direct_move_image(c, 0x800cc4b4u); }
void s12_gpu_clear_otag(psx_cpu *c)    { psx_libgpu_direct_clear_otag(c, 0x800cc578u); }
void s12_gpu_clear_otag_r(psx_cpu *c)  { psx_libgpu_direct_clear_otag_r(c, 0x800cc630u); }
void s12_gpu_draw_prim(psx_cpu *c)     { psx_libgpu_direct_draw_prim(c, 0x800cc6c8u); }
void s12_gpu_draw_otag(psx_cpu *c)     { psx_libgpu_direct_draw_otag(c, 0x800cc728u); }
void s12_gpu_put_draw_env(psx_cpu *c)  { psx_libgpu_direct_put_draw_env(c, 0x800cc79cu); }
void s12_gpu_draw_otag_env(psx_cpu *c) {
    uint32_t ot = c->r[4], env = c->r[5];
    c->r[4] = env; psx_libgpu_direct_put_draw_env(c, 0x800cc8a0u);
    c->r[4] = ot;  psx_libgpu_direct_draw_otag(c, 0x800cc8a0u);
}
void s12_gpu_get_draw_env(psx_cpu *c)  { psx_libgpu_direct_get_draw_env(c, 0x800cc9bcu); }
void s12_gpu_put_disp_env(psx_cpu *c)  { psx_libgpu_direct_put_disp_env(c, 0x800cc9f4u); }
void s12_gpu_get_disp_env(psx_cpu *c)  { psx_libgpu_direct_get_disp_env(c, 0x800cce9cu); }
void s12_gpu_get_ode(psx_cpu *c)       { c->r[2] = (psx_gpu_stat(c->cycles) >> 31) & 1u; }
