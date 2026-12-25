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

enum {
    EZ00_TOC_RAM_ADDR = 0x800e5b98u,
    EZ00_TOC_MAX_ENTRIES = 576u,
    EZ00_STAGE_BUFSIZE_TABLE = 0x80012ca8u,
    EZ00_STAGE_BUFSIZE_MAX_ENTRIES = 32u,
    EZ00_STAGE_MIN_ARCADE_BUF = 0x0000A000u, /* 40 KB (>34.5 KB largest restored Arcade stage) */
    EZAT_HEADER_BYTES = 24u,
    EZAT_ENTRY_BYTES = 16u,
    EZAT_VERSION = 1u,
};

static int g_active;
static FILE *g_allbin_fp;
static uint32_t g_allbin_lba;
static uint32_t g_original_sectors;
static uint32_t g_total_sectors;
static uint32_t g_patched_count;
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
    if (!g_allbin_fp || lba < g_allbin_lba || lba >= g_allbin_lba + g_total_sectors) {
        return 0;
    }
    uint32_t rel = lba - g_allbin_lba;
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
    g_sectors_served++;
    return 1;
}

static void join_path(char *out, size_t cap, const char *dir, const char *name) {
    size_t len = strlen(dir);
    int sep = (len > 0 && (dir[len - 1] == '/' || dir[len - 1] == '\\'));
    snprintf(out, cap, "%s%s%s", dir, sep ? "" : "/", name);
}

void ez_arcade_assets_init(psx_cpu *c) {
    (void)c;
    close_allbin_file();
    g_active = 0;
    g_allbin_lba = 0;
    g_original_sectors = 0;
    g_total_sectors = 0;
    g_patched_count = 0;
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

    uint8_t hdr[EZAT_HEADER_BYTES];
    if (fread(hdr, 1u, sizeof hdr, tf) != sizeof hdr || memcmp(hdr, "EZAT", 4u) != 0) {
        fprintf(stderr, "arcade_assets: invalid EZAT header in %s\n", toc_path);
        fclose(tf);
        psx_game_option_reject("arcade_assets");
        return;
    }

    uint32_t version = rd_le32(hdr + 4u);
    uint32_t allbin_lba = rd_le32(hdr + 8u);
    uint32_t orig_sectors = rd_le32(hdr + 12u);
    uint32_t total_sectors = rd_le32(hdr + 16u);
    uint32_t override_count = rd_le32(hdr + 20u);

    if (version != EZAT_VERSION || override_count > EZ00_TOC_MAX_ENTRIES ||
        total_sectors < orig_sectors || total_sectors == 0u) {
        fprintf(stderr, "arcade_assets: unsupported TOC metadata (v=%u, overrides=%u, sectors=%u/%u)\n",
                version, override_count, total_sectors, orig_sectors);
        fclose(tf);
        psx_game_option_reject("arcade_assets");
        return;
    }

    uint8_t *entries = NULL;
    if (override_count > 0u) {
        entries = (uint8_t *)malloc((size_t)override_count * EZAT_ENTRY_BYTES);
        if (!entries || fread(entries, EZAT_ENTRY_BYTES, override_count, tf) != override_count) {
            fprintf(stderr, "arcade_assets: truncated TOC entries in %s\n", toc_path);
            free(entries);
            fclose(tf);
            psx_game_option_reject("arcade_assets");
            return;
        }
    }
    fclose(tf);

    FILE *bf = fopen(bin_path, "rb");
    if (!bf) {
        fprintf(stderr, "arcade_assets: cannot open %s\n", bin_path);
        free(entries);
        psx_game_option_reject("arcade_assets");
        return;
    }
    if (fseek(bf, 0L, SEEK_END) != 0) {
        fprintf(stderr, "arcade_assets: cannot seek %s\n", bin_path);
        fclose(bf);
        free(entries);
        psx_game_option_reject("arcade_assets");
        return;
    }
    long bin_len = ftell(bf);
    if (bin_len < 0 || (uint64_t)bin_len < (uint64_t)total_sectors * 2048ull) {
        fprintf(stderr, "arcade_assets: %s too short (%ld B, expected >= %llu B)\n",
                bin_path, bin_len, (unsigned long long)((uint64_t)total_sectors * 2048ull));
        fclose(bf);
        free(entries);
        psx_game_option_reject("arcade_assets");
        return;
    }
    fseek(bf, 0L, SEEK_SET);

    /* Patch EZ00.EXE's ALLBIN TOC (0x800e5b98) with ALLBIN-relative sector offsets and sizes.
     * EZ00's own init loop at 0x80063380 adds (allbin_lba << 8) to all 576 entries before reading. */
    for (uint32_t i = 0u; i < override_count; i++) {
        const uint8_t *e = entries + (size_t)i * EZAT_ENTRY_BYTES;
        uint32_t id = rd_le32(e + 0u);
        uint32_t sector = rd_le32(e + 4u);
        uint32_t byte_size = rd_le32(e + 8u);
        uint32_t type_flag = rd_le32(e + 12u);
        if (id >= EZ00_TOC_MAX_ENTRIES || sector >= total_sectors || type_flag > 0xFFu) {
            fprintf(stderr, "arcade_assets: invalid TOC override #%u (id=%u, sec=%u, flag=%u)\n",
                    i, id, sector, type_flag);
            fclose(bf);
            free(entries);
            psx_game_option_reject("arcade_assets");
            return;
        }
        uint32_t w0 = (sector << 8) | (type_flag & 0xFFu);
        write_guest_u32(EZ00_TOC_RAM_ADDR + id * 8u, w0);
        write_guest_u32(EZ00_TOC_RAM_ADDR + id * 8u + 4u, byte_size);
    }
    free(entries);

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
    g_allbin_lba = allbin_lba;
    g_original_sectors = orig_sectors;
    g_total_sectors = total_sectors;
    g_patched_count = override_count;
    g_active = 1;
    psx_disc_set_sector_hook(arcade_allbin_sector_hook);
    atexit(close_allbin_file);

    psx_trace_event(0, "arcade_assets: active (%u TOC overrides, %u stage bufs >=%uKB, %u sectors @ LBA %u..%u, 2MB VRAM on)",
                    g_patched_count, stage_bufs_bumped, EZ00_STAGE_MIN_ARCADE_BUF / 1024u,
                    g_total_sectors, g_allbin_lba, g_allbin_lba + g_total_sectors - 1u);
    fprintf(stderr, "[arcade_assets] active: %u EZ00 TOC overrides, %u stage bufs >=%uKB, %u patched ALLBIN sectors (LBA %u..%u), 2 MB VRAM\n",
            g_patched_count, stage_bufs_bumped, EZ00_STAGE_MIN_ARCADE_BUF / 1024u,
            g_total_sectors, g_allbin_lba, g_allbin_lba + g_total_sectors - 1u);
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
