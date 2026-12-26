/* OpenEhrgeiz: clean-room runtime loader for user-built Arcade ALLBIN enhancements.
 *
 * Reads `--option arcade_assets=DIR` containing `arcade-allbin.bin` and `arcade-allbin.toc`
 * built locally by `tools/build_arcade_allbin.py`. Zero copyrighted assets exist in code.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arcade_assets.h"
#include "devices.h"
#include "engine/allbin.h"
#include "engine/catalog.h"

enum {
    EZ00_TOC_RAM_ADDR = 0x800e5b98u,
    EZ00_DISC_SECTORS = 296584u, /* First virtual LBA after the US disc. */
    EZ00_STAGE_BUFSIZE_TABLE = 0x80012ca8u,
    EZ00_STAGE_BUFSIZE_MAX_ENTRIES = 32u,
    EZ00_STAGE_MIN_ARCADE_BUF = 0x0000A000u, /* 40 KB (>34.5 KB largest restored Arcade stage) */
};

static int g_active;
static FILE *g_allbin_fp;
static ehr_allbin_index g_index;
static uint8_t g_seen[EHR_ALLBIN_ENTRIES];
static uint64_t g_sectors_served;
static uint64_t g_vram_2mb_uploads;

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint8_t to_bcd(unsigned v) {
    return (uint8_t)(((v / 10u) << 4) | (v % 10u));
}

static uint32_t read_guest_u32(uint32_t addr) {
    uint8_t raw[4];
    psx_guest_read(addr, raw, 4u);
    return rd_le32(raw);
}

static void write_guest_u32(uint32_t addr, uint32_t val) {
    uint8_t raw[4];
    raw[0] = (uint8_t)(val & 0xFFu);
    raw[1] = (uint8_t)((val >> 8) & 0xFFu);
    raw[2] = (uint8_t)((val >> 16) & 0xFFu);
    raw[3] = (uint8_t)((val >> 24) & 0xFFu);
    psx_guest_write(addr, raw, 4u);
}

/* Verify that the currently loaded PS-X executable in guest RAM is US EZ00.EXE before
 * patching its ALLBIN TOC or registering the ALLBIN sector range. Other executables in a
 * multi-EXE chain (SLUS_008.09, TOP00, RPG00, BATFLG00, BATPNL00) accept --option cleanly
 * and remain 100% untouched. */
static int is_us_ez00_loaded(void) {
    uint32_t e0_w0 = read_guest_u32(EZ00_TOC_RAM_ADDR + 0u * 8u);
    uint32_t e0_w1 = read_guest_u32(EZ00_TOC_RAM_ADDR + 0u * 8u + 4u);
    uint32_t e1_w0 = read_guest_u32(EZ00_TOC_RAM_ADDR + 1u * 8u);
    uint32_t e1_w1 = read_guest_u32(EZ00_TOC_RAM_ADDR + 1u * 8u + 4u);
    uint32_t e126_w0 = read_guest_u32(EZ00_TOC_RAM_ADDR + 126u * 8u);
    uint32_t e126_w1 = read_guest_u32(EZ00_TOC_RAM_ADDR + 126u * 8u + 4u);
    uint32_t e560_w0 = read_guest_u32(EZ00_TOC_RAM_ADDR + 560u * 8u);
    uint32_t e560_w1 = read_guest_u32(EZ00_TOC_RAM_ADDR + 560u * 8u + 4u);
    return e0_w0 == 0x00000000u && e0_w1 == 0x00002000u &&
           e1_w0 == 0x00000400u && e1_w1 == 0x00002000u &&
           e126_w0 == 0x001ea201u && e126_w1 == 0x00008090u &&
           e560_w0 == 0x00153f00u && e560_w1 == 0x00002a62u;
}

static void close_allbin_file(void) {
    if (g_allbin_fp) {
        fclose(g_allbin_fp);
        g_allbin_fp = NULL;
    }
}

/* Virtual disc sector hook serving patched ALLBIN.BIN sectors wrapped in valid Mode 2 Form 1
 * 2,352-byte CD-ROM sector framing (sync + BCD MSF + mode 2 + Form 1 data subheader + 2048 B payload). */
static int arcade_allbin_sector_hook(uint32_t lba, uint8_t out[2352]) {
    /* The physical disc's RPG00 and RPGBIN immediately follow ALLBIN.
     * Only serve the appended records, beyond the last real disc LBA. */
    if (!g_allbin_fp || lba < EZ00_DISC_SECTORS ||
        lba - EZ00_DISC_SECTORS >= g_index.sectors - g_index.original) return 0;
    uint32_t rel = g_index.original + (lba - EZ00_DISC_SECTORS);
    if (fseek(g_allbin_fp, (long)((uint64_t)rel * 2048ull), SEEK_SET) != 0) {
        return 0;
    }
    if (fread(out + 24, 1u, 2048u, g_allbin_fp) != 2048u) {
        return 0;
    }
    static const uint8_t sync[12] = {
        0x00u, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu,
        0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0x00u,
    };
    memcpy(out, sync, sizeof sync);
    uint32_t msf = lba + 150u;
    out[12] = to_bcd(msf / 4500u);
    out[13] = to_bcd((msf / 75u) % 60u);
    out[14] = to_bcd(msf % 75u);
    out[15] = 0x02u; /* Mode 2 */
    /* Mode 2 Form 1 Data subheader + duplicate copy (submode 0x08 = Data, non-XA-audio). */
    out[16] = 0x00u; out[17] = 0x00u; out[18] = 0x08u; out[19] = 0x00u;
    out[20] = 0x00u; out[21] = 0x00u; out[22] = 0x08u; out[23] = 0x00u;
    for (uint32_t i = 0; i < g_index.count; ++i) {
        const ehr_allbin_entry *e = &g_index.entries[i];
        if (e->sector == rel && !g_seen[i]) {
            g_seen[i] = 1;
            fprintf(stderr, "[arcade_assets] read TOC entry %u (%u bytes) at sector %u\n",
                    e->id, e->size, rel);
        }
    }
    g_sectors_served++;
    return 1;
}

static void join_path(char *out, size_t cap, const char *dir, const char *name) {
    size_t len = strlen(dir);
    int sep = (len > 0 && (dir[len - 1] == '/' || dir[len - 1] == '\\'));
    snprintf(out, cap, "%s%s%s", dir, sep ? "" : "/", name);
}

/* Check member boundaries in the locally generated fighter and stage packs
 * before handing them to the game. Only the extension needs this second read. */
static int valid_members(FILE *file) {
    for (uint32_t i = 0; i < g_index.count; ++i) {
        const ehr_allbin_entry *e = &g_index.entries[i];
        if (e->size > 4u * 1024u * 1024u || fseek(file, (long)e->sector * EHR_ALLBIN_SECTOR, SEEK_SET))
            return 0;
        uint8_t *bytes = malloc(e->size);
        if (!bytes) return 0;
        ehr_pack pack;
        int ok = fread(bytes, 1, e->size, file) == e->size &&
                 ehr_pack_open((ehr_bytes){bytes, e->size}, &pack);
        free(bytes);
        if (!ok) return 0;
    }
    return 1;
}

void ez_arcade_assets_init(psx_cpu *c) {
    (void)c;
    close_allbin_file();
    g_active = 0;
    memset(g_seen, 0, sizeof g_seen);
    psx_disc_set_sector_hook(NULL);
    g_sectors_served = 0;
    g_vram_2mb_uploads = 0;

    const char *dir = psx_game_option("arcade_assets");
    if (!dir || !dir[0]) {
        return;
    }

    if (!is_us_ez00_loaded()) {
        psx_trace_event(0, "arcade_assets: non-EZ00 executable loaded; leaving disc & TOC stock");
        return;
    }

    char toc_path[1024], bin_path[1024];
    join_path(toc_path, sizeof toc_path, dir, "arcade-allbin.toc");
    join_path(bin_path, sizeof bin_path, dir, "arcade-allbin.bin");

    FILE *tf = fopen(toc_path, "rb");
    if (!tf) {
        fprintf(stderr, "arcade_assets: cannot open %s (run tools/build_arcade_allbin.py)\n", toc_path);
        psx_game_option_reject("arcade_assets");
        return;
    }

    uint8_t toc[EHR_ALLBIN_MAX_TOC + 1];
    size_t length = fread(toc, 1, sizeof toc, tf);
    int read_ok = !ferror(tf);
    fclose(tf);
    FILE *bf = fopen(bin_path, "rb");
    long bin_len = bf && fseek(bf, 0L, SEEK_END) == 0 ? ftell(bf) : -1;
    /* Reject the entire index before touching a single guest table entry.
     * 99:59:74 is the last two-digit BCD minute, with a 150-sector lead-in. */
    if (!read_ok || bin_len < 0 || !ehr_allbin_parse(&g_index, toc, length, (uint64_t)bin_len) ||
        g_index.start != 1212u || g_index.original != 9848u ||
        g_index.sectors - g_index.original > 450000u - 150u - EZ00_DISC_SECTORS || !valid_members(bf)) {
        fprintf(stderr, "arcade_assets: invalid or incomplete geometry pack in %s\n", dir);
        if (bf) fclose(bf);
        psx_game_option_reject("arcade_assets");
        return;
    }

    /* EZ00 adds the ALLBIN base LBA at startup. Relocate only the overrides. */
    for (uint32_t i = 0; i < g_index.count; ++i) {
        const ehr_allbin_entry *e = &g_index.entries[i];
        uint32_t sector = EZ00_DISC_SECTORS - g_index.start + (e->sector - g_index.original);
        write_guest_u32(EZ00_TOC_RAM_ADDR + e->id * 8u, (sector << 8) | e->flags);
        write_guest_u32(EZ00_TOC_RAM_ADDR + e->id * 8u + 4u, e->size);
    }

    /* Expand EZ00's per-stage background mesh buffer table (0x80012ca8, read by 0x800628a8)
     * so the 11 restored Arcade stages (+42 submeshes, up to 34.5 KB total) never trip
     * DreamFactory's OBJ0SIZE0BG_OVER guard or overflow heap slot 10. */
    uint32_t stage_bufs_bumped = 0u;
    for (uint32_t i = 0u; i < EZ00_STAGE_BUFSIZE_MAX_ENTRIES; i++) {
        uint32_t addr = EZ00_STAGE_BUFSIZE_TABLE + i * 8u;
        int32_t stage_id = (int32_t)read_guest_u32(addr);
        if (stage_id == -1) break;
        uint32_t sz = read_guest_u32(addr + 4u);
        if (sz < EZ00_STAGE_MIN_ARCADE_BUF) {
            write_guest_u32(addr + 4u, EZ00_STAGE_MIN_ARCADE_BUF);
            stage_bufs_bumped++;
        }
    }

    psx_gpu_set_vram_2mb(1);

    g_allbin_fp = bf;
    g_active = 1;
    psx_disc_set_sector_hook(arcade_allbin_sector_hook);
    /* This read-only stream lives for the player process. Reinitialization
     * closes it above. The packaged Linux startup has no CRT atexit shim. */

    uint32_t added = g_index.sectors - g_index.original;
    psx_trace_event(0, "arcade_assets: active (%u TOC overrides, %u stage bufs, %u virtual sectors)",
                    g_index.count, stage_bufs_bumped, added);
    fprintf(stderr, "[arcade_assets] active: %u EZ00 TOC overrides, %u stage bufs >=%uKB, %u virtual sectors (LBA %u..%u), 2 MB VRAM\n",
            g_index.count, stage_bufs_bumped, EZ00_STAGE_MIN_ARCADE_BUF / 1024u,
            added, EZ00_DISC_SECTORS, EZ00_DISC_SECTORS + added - 1u);
}

int ez_arcade_assets_active(void) {
    return g_active;
}

uint32_t ez_arcade_assets_vram_y_limit(void) {
    return g_active ? 1024u : 512u;
}

void ez_arcade_assets_note_2mb_upload(void) {
    g_vram_2mb_uploads++;
    if (g_vram_2mb_uploads == 1u) {
        psx_trace_event(0, "arcade_assets: first 2nd-MB VRAM (Y>=512) ROBTEX/image upload completed");
        fprintf(stderr, "[arcade_assets] 2nd-MB VRAM (Y>=512) uploads active\n");
    }
}

uint64_t ez_arcade_assets_2mb_uploads(void) {
    return g_vram_2mb_uploads;
}

uint64_t ez_arcade_assets_sectors_served(void) {
    return g_sectors_served;
}
