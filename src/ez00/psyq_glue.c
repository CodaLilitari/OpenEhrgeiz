/* OpenEhrgeiz: PSY-Q library glue for ez00.
 *
 * Sends the calls that reach hardware (libetc, libapi's root counters, libgpu, libcd, libpress,
 * libspu, libpad and libtap) to psyq-recomp's runtime, so every device model can be switched off
 * (--disable-device).
 */
#include "runtime.h"
#include "devices.h"
#include "cdda.h"
#include "../arcade_assets.h"

/* DreamFactory VRAM Y<512 upload hooks: strictly no-op when --option arcade_assets is unset
 * (preserving 100% bit-identical stock PlayStation cycles and hashes). When active, handles
 * 2nd-MB (512 <= Y < 1024) uploads before the original guest Y<512 guard skips them. */
void ez_ez00_guard_load_image_hook(psx_cpu *c) {
    if (!ez_arcade_assets_active()) return;
    int16_t y = 0;
    psx_guest_read(c->r[4] + 2u, &y, sizeof y);
    if (y >= 512 && y < 1024) {
        uint32_t a0 = c->r[4], a1 = c->r[5];
        ez_arcade_assets_note_2mb_upload();
        psx_libgpu_direct_load_image(c, 0x8001b7d8u);
        c->r[4] = a0;
        c->r[5] = a1;
    }
}

void ez_ez00_guard_move_image_hook(psx_cpu *c) {
    if (!ez_arcade_assets_active()) return;
    int16_t y = 0;
    psx_guest_read(c->r[4] + 2u, &y, sizeof y);
    int32_t dst_y = (int32_t)c->r[6];
    if (y < 1024 && dst_y < 1024 && (y >= 512 || dst_y >= 512)) {
        uint32_t a0 = c->r[4], a1 = c->r[5], a2 = c->r[6];
        ez_arcade_assets_note_2mb_upload();
        psx_libgpu_direct_move_image(c, 0x8001b814u);
        c->r[4] = a0;
        c->r[5] = a1;
        c->r[6] = a2;
    }
}

/* Relocate Arcade 2nd-MB fighter polygons (tpage bit 11 set, CLUT Y=992..996) without
 * disturbing 1st-MB PSX-exclusive fighters (Sephiroth, Yuffie, Vincent, Zack, Clair, Koji).
 * No-op when --option arcade_assets is unset (0 cycle drift on stock PSX). */
void ez_ez00_relocate_tpage_hook(psx_cpu *c) {
    if (!ez_arcade_assets_active()) return;
    uint8_t enabled = 0u;
    psx_guest_read(0x800f40ccu, &enabled, 1u);
    if (!enabled) return;

    uint32_t clut_w = 0u, tpage_w = 0u, add_clut = 0u, add_tpage = 0u;
    psx_guest_read(c->r[4], &clut_w, 4u);
    psx_guest_read(c->r[5], &tpage_w, 4u);
    psx_guest_read(0x800f63a8u, &add_clut, 4u);
    psx_guest_read(0x800f63c4u, &add_tpage, 4u);

    if ((tpage_w & 0x08000000u) == 0u) return;

    if (add_tpage == 0x000b0000u && add_clut == 0x78000000u) {
        /* P1 Arcade 2nd-MB: keep native X=768..895, Y=768..991, CLUT=(768, 992..996). */
        clut_w -= 0x78000000u;
        tpage_w -= 0x000b0000u;
        psx_guest_write(c->r[4], &clut_w, 4u);
        psx_guest_write(c->r[5], &tpage_w, 4u);
    } else if (add_tpage == 0x000c0000u && add_clut == 0x78000000u) {
        /* P2 Arcade 2nd-MB: place at X=896..1023 (+2 pages), CLUT=(768, 1008..1012) (+16 rows). */
        clut_w -= 0x74000000u;
        tpage_w -= 0x000a0000u;
        psx_guest_write(c->r[4], &clut_w, 4u);
        psx_guest_write(c->r[5], &tpage_w, 4u);
    }
}

/* DreamFactory's streaming ROBTEX/strip uploader hook (0x8005efcc): no-op for stock PSX and
 * 1st-MB strips. For strips reaching Y>=512 under arcade_assets, undoes PSX's 1st-MB slot
 * offsets (+704/+768 X, +128/+480 CLUT, 128-color clamping/shifting), places Arcade P1 at
 * X=768..895 / CLUT Y=992..996 and Arcade P2 at X=896..1023 / CLUT Y=1008..1012 in 2 MB VRAM,
 * and sets a3 (height) = 0 so the original guest loop exits cleanly. */
void ez_ez00_upload_robtex_strip_hook(psx_cpu *c) {
    if (!ez_arcade_assets_active()) return;
    uint16_t x = (uint16_t)(c->r[4] & 0xFFFFu);
    uint16_t cur_y = (uint16_t)(c->r[5] & 0xFFFFu);
    uint16_t w = (uint16_t)(c->r[6] & 0xFFFFu);
    uint16_t rem = (uint16_t)(c->r[7] & 0xFFFFu);
    if (rem == 0u || (int32_t)(int16_t)cur_y + (int32_t)rem <= 512) return;

    uint32_t is_clut = 0u, rob_flags = 0u;
    psx_guest_read(c->r[29] + 0x10u, &is_clut, sizeof is_clut);
    psx_guest_read(0x800f4464u, &rob_flags, sizeof rob_flags);

    int arcade_2mb_fighter = 0;
    if (!is_clut && x >= 1472u && cur_y >= 768u) {
        arcade_2mb_fighter = 1;
        if (rob_flags == 3u) {
            /* P2: undo PSX +768 X offset, apply Arcade P2 +128 X (896..1023). */
            x = (uint16_t)(x - 768u + 128u);
        } else {
            /* P1 / mode 2: undo PSX +704 X offset (768..895). */
            x = (uint16_t)(x - 704u);
        }
    } else if (is_clut && cur_y >= 1472u) {
        arcade_2mb_fighter = 1;
        if (rob_flags == 3u) {
            /* P2 CLUT: undo PSX (+128, +480), apply Arcade P2 (0, +16) -> (768, 1008..1012). */
            x = (uint16_t)(x - 128u);
            cur_y = (uint16_t)(cur_y - 480u + 16u);
        } else {
            /* P1 CLUT: undo PSX (0, +480) -> (768, 992..996). */
            cur_y = (uint16_t)(cur_y - 480u);
        }
    }

    uint32_t saved_r4 = c->r[4], saved_r5 = c->r[5], saved_r6 = c->r[6];
    uint32_t sp_orig = c->r[29];
    c->r[29] = sp_orig - 32u;
    uint32_t rect_addr = c->r[29] + 16u;

    c->r[4] = 1024u;
    psx_call(c, 0x80093888u, 0x8005f00cu);
    uint32_t buf = c->r[2];

    uint32_t max_rows = (w != 0u) ? (512u / (uint32_t)w) : 0u;
    if (rem > 512u) {
        c->r[4] = 0x80012c00u;
        c->r[5] = rem;
        psx_call(c, 0x8001dbc8u, 0x8005f064u);
    }

    int16_t y_limit = (int16_t)ez_arcade_assets_vram_y_limit();
    uint32_t strip_idx = 0u;
    while (rem != 0u) {
        uint16_t rows = (max_rows < (uint32_t)rem) ? (uint16_t)max_rows : rem;
        if (rows == 0u) break;
        int16_t rect[4] = { (int16_t)x, (int16_t)cur_y, (int16_t)w, (int16_t)rows };
        psx_guest_write(rect_addr, rect, sizeof rect);

        c->r[4] = buf;
        c->r[5] = (uint32_t)w * (uint32_t)rows * 2u;
        psx_call(c, 0x800639ccu, 0x8005f09cu);

        if (x != 0u || cur_y != 0u) {
            psx_call(c, 0x800bebb0u, 0x8005f0b8u);
            int16_t ry = 0;
            psx_guest_read(rect_addr + 2u, &ry, sizeof ry);
            if (ry < y_limit) {
                int16_t skip_odd = 0;
                psx_guest_read(c->r[28] + 0x4c6u, &skip_odd, sizeof skip_odd);
                if (skip_odd == 0 || (strip_idx & 1u) == 0u) {
                    if (!arcade_2mb_fighter) {
                        c->r[4] = rect_addr;
                        c->r[5] = buf;
                        c->r[6] = is_clut;
                        psx_call(c, 0x8005ef24u, 0x8005f0f4u);
                    }

                    uint32_t one = 1u;
                    psx_guest_write(0x800f406cu, &one, sizeof one);
                    uint32_t flag = 0u;
                    psx_guest_read(0x800f4070u, &flag, sizeof flag);
                    if (flag != 0u) {
                        c->r[4] = 2u;
                        psx_call(c, 0x8001dc7cu, 0x8005f11cu);
                    }
                    if (ry >= 512) ez_arcade_assets_note_2mb_upload();
                    c->r[4] = rect_addr;
                    c->r[5] = buf;
                    psx_libgpu_direct_load_image(c, 0x8005f128u);
                    c->r[4] = 0u;
                    psx_libgpu_direct_draw_sync(c, 0x8005f130u);
                    uint32_t zero = 0u;
                    psx_guest_write(0x800f406cu, &zero, sizeof zero);
                    cur_y = (uint16_t)(cur_y + rows);
                }
                strip_idx++;
            }
        }
        rem = (uint16_t)(rem - rows);
    }

    psx_call(c, 0x80093980u, 0x8005f158u);
    c->r[29] = sp_orig;
    /* Restore a0..a2 (w must stay non-zero for 512/w div) and set a3=0 so original body skips loop. */
    c->r[4] = saved_r4;
    c->r[5] = saved_r5;
    c->r[6] = saved_r6;
    c->r[7] = 0u;
}

/* libetc: every function of its callbacks, masks and VSync. The library's own interrupt handler never runs. */
void ez_ez00_libetc_vsync(psx_cpu *c) { psx_libetc_vsync(c, 0x800ac3ccu); }
void ez_ez00_libetc_reset_callback(psx_cpu *c) { psx_libetc_reset_callback(c, 0x800abc3cu); }
void ez_ez00_libetc_interrupt_callback(psx_cpu *c) { psx_libetc_interrupt_callback(c, 0x800abc6cu); }
void ez_ez00_libetc_dma_callback(psx_cpu *c) { psx_libetc_dma_callback(c, 0x800abc9cu); }
void ez_ez00_libetc_vsync_callback(psx_cpu *c) { psx_libetc_vsync_callback(c, 0x800abcccu); }
void ez_ez00_libetc_vsync_callbacks(psx_cpu *c) { psx_libetc_vsync_callbacks(c, 0x800abd00u); }
void ez_ez00_libetc_stop_callback(psx_cpu *c) { psx_libetc_stop_callback(c, 0x800abd30u); }
void ez_ez00_libetc_restart_callback(psx_cpu *c) { psx_libetc_restart_callback(c, 0x800abd60u); }
void ez_ez00_libetc_check_callback(psx_cpu *c) { psx_libetc_check_callback(c, 0x800abd90u); }
void ez_ez00_libetc_get_intr_mask(psx_cpu *c) { psx_libetc_get_intr_mask(c, 0x800abda0u); }
void ez_ez00_libetc_set_intr_mask(psx_cpu *c) { psx_libetc_set_intr_mask(c, 0x800abdb8u); }
/* libapi: the root counters. */
void ez_ez00_libapi_set_rcnt(psx_cpu *c) { psx_libapi_set_rcnt(c, 0x800a627cu); }
void ez_ez00_libapi_get_rcnt(psx_cpu *c) { psx_libapi_get_rcnt(c, 0x800a6318u); }
void ez_ez00_libapi_start_rcnt(psx_cpu *c) { psx_libapi_start_rcnt(c, 0x800a6350u); }
void ez_ez00_libapi_stop_rcnt(psx_cpu *c) { psx_libapi_stop_rcnt(c, 0x800a6380u); }
void ez_ez00_libapi_reset_rcnt(psx_cpu *c) { psx_libapi_reset_rcnt(c, 0x800a63b4u); }

void ez_ez00_gpu_reset_graph(psx_cpu *c) {
    uint32_t m = c->r[4] & 7u;
    if (m == 0u || m == 3u || m == 5u) psx_libgpu_direct_init_guest_env(0x800ed1e4u);
    psx_libgpu_direct_reset_graph(c, 0x800add6cu, 0x800abc3cu);
}
void ez_ez00_gpu_set_debug(psx_cpu *c) { psx_libgpu_direct_set_debug(c, 0x800adee0u); }
void ez_ez00_gpu_draw_sync_cb(psx_cpu *c) { psx_libgpu_direct_draw_sync_cb(c, 0x800adff0u); }
void ez_ez00_gpu_set_disp_mask(psx_cpu *c) { psx_libgpu_direct_set_disp_mask(c, 0x800ae050u); }
void ez_ez00_gpu_draw_sync(psx_cpu *c) { psx_libgpu_direct_draw_sync(c, 0x800ae0e8u); }
void ez_ez00_gpu_clear_image(psx_cpu *c) { psx_libgpu_direct_clear_image(c, 0x800ae26cu); }
void ez_ez00_gpu_clear_image2(psx_cpu *c) { psx_libgpu_direct_clear_image2(c, 0x800ae2fcu); }
void ez_ez00_gpu_load_image(psx_cpu *c) { psx_libgpu_direct_load_image(c, 0x800ae394u); }
void ez_ez00_gpu_store_image(psx_cpu *c) { psx_libgpu_direct_store_image(c, 0x800ae3f4u); }
void ez_ez00_gpu_move_image(psx_cpu *c) { psx_libgpu_direct_move_image(c, 0x800ae454u); }
void ez_ez00_gpu_clear_otag(psx_cpu *c) { psx_libgpu_direct_clear_otag(c, 0x800ae50cu); }
void ez_ez00_gpu_clear_otag_r(psx_cpu *c) { psx_libgpu_direct_clear_otag_r(c, 0x800ae5d4u); }
void ez_ez00_gpu_draw_prim(psx_cpu *c) { psx_libgpu_direct_draw_prim(c, 0x800ae680u); }
void ez_ez00_gpu_draw_otag(psx_cpu *c) { psx_libgpu_direct_draw_otag(c, 0x800ae6dcu); }
void ez_ez00_gpu_put_draw_env(psx_cpu *c) { psx_libgpu_direct_put_draw_env(c, 0x800ae74cu); }
void ez_ez00_gpu_draw_otag_env(psx_cpu *c) {
    uint32_t ot = c->r[4], env = c->r[5];
    c->r[4] = env; psx_libgpu_direct_put_draw_env(c, 0x800ae80cu);
    c->r[4] = ot; psx_libgpu_direct_draw_otag(c, 0x800ae80cu);
}
void ez_ez00_gpu_get_draw_env(psx_cpu *c) { psx_libgpu_direct_get_draw_env(c, 0x800ae8e4u); }
void ez_ez00_gpu_put_disp_env(psx_cpu *c) { psx_libgpu_direct_put_disp_env(c, 0x800ae918u); }
void ez_ez00_gpu_get_disp_env(psx_cpu *c) { psx_libgpu_direct_get_disp_env(c, 0x800aee10u); }
void ez_ez00_gpu_get_ode(psx_cpu *c) { c->r[2] = (psx_gpu_stat(c->cycles) >> 31) & 1u; }
void ez_ez00_gpu_break_draw(psx_cpu *c) { c->r[2] = 0u; }
void ez_ez00_gpu_is_idle(psx_cpu *c) { c->r[2] = 0u; }
void ez_ez00_gpu_continue_draw(psx_cpu *c) {
    if (c->r[4]) psx_libgpu_direct_draw_otag(c, 0x800ad760u);
    c->r[2] = 0u;
}
void ez_ez00_gpu_load_image2(psx_cpu *c) {
    psx_libgpu_direct_load_image(c, 0x800b0910u);
    c->r[2] = (c->r[2] == 0xFFFFFFFFu) ? 0xFFFFFFFFu : 0u;
}
void ez_ez00_gpu_store_image2(psx_cpu *c) {
    psx_libgpu_direct_store_image(c, 0x800b09fcu);
    c->r[2] = (c->r[2] == 0xFFFFFFFFu) ? 0xFFFFFFFFu : 0u;
}
void ez_ez00_gpu_move_image2(psx_cpu *c) {
    psx_libgpu_direct_move_image(c, 0x800b0ae8u);
    c->r[2] = (c->r[2] == 0xFFFFFFFFu) ? 0xFFFFFFFFu : 0u;
}
void ez_ez00_cd_init(psx_cpu *c) { psx_libcd_direct_init(c, 0x800a92acu, 0x800abc3cu); }
void ez_ez00_cd_reset(psx_cpu *c) { psx_libcd_direct_init(c, 0x800ab488u, 0x800abc3cu); }
void ez_ez00_cd_flush(psx_cpu *c) { (void)c; }
void ez_ez00_cd_st_set_ring(psx_cpu *c) { psx_libcd_direct_st_set_ring(c, 0x800a6ffcu); }
void ez_ez00_cd_st_unset_ring(psx_cpu *c) {
    c->r[4] = 0u; psx_libcd_direct_data_callback(c, 0x800a708cu);
    psx_libcd_direct_st_clear_ring(c, 0x800a708cu);
    c->r[2] = 0u;
}
void ez_ez00_cd_st_set_stream(psx_cpu *c) { psx_libcd_direct_st_set_stream(c, 0x800a93bcu); }
void ez_ez00_cd_st_free_ring(psx_cpu *c) { psx_libcd_direct_st_free_ring(c, 0x800a944cu); }
void ez_ez00_cd_st_get_next(psx_cpu *c) { psx_libcd_direct_st_get_next(c, 0x800a953cu); }
void ez_ez00_cd_st_set_mask(psx_cpu *c) { psx_libcd_direct_st_set_mask(c, 0x800a95fcu); }
void ez_ez00_cd_st_cd_interrupt(psx_cpu *c) { psx_libcd_direct_st_cd_interrupt(c, 0x800a961cu); }
void ez_ez00_cd_read(psx_cpu *c) { psx_libcd_direct_read(c, 0x800aa7acu); }
void ez_ez00_cd_read_sync(psx_cpu *c) { psx_libcd_direct_read_sync(c, 0x800aa8acu); }
void ez_ez00_cd_search_file(psx_cpu *c) { psx_libcd_direct_search_file(c, 0x800aaa5cu); }
void ez_ez00_cd_sync(psx_cpu *c) { psx_libcd_direct_sync(c, 0x800ab590u); }
void ez_ez00_cd_ready(psx_cpu *c) { psx_libcd_direct_ready(c, 0x800ab5b0u); }
void ez_ez00_cd_sync_cb(psx_cpu *c) { psx_libcd_direct_sync_callback(c, 0x800ab5d0u); }
void ez_ez00_cd_ready_cb(psx_cpu *c) { psx_libcd_direct_data_callback(c, 0x800ab5e4u); }
void ez_ez00_cd_control(psx_cpu *c) { psx_libcd_direct_control(c, 0x800ab5f8u); }
void ez_ez00_cd_control_f(psx_cpu *c) { psx_libcd_direct_control_f(c, 0x800ab734u); }
void ez_ez00_cd_control_b(psx_cpu *c) { psx_libcd_direct_control_b(c, 0x800ab868u); }
void ez_ez00_cd_mix(psx_cpu *c) { psx_libcd_direct_mix(c, 0x800ab9b4u); }
void ez_ez00_cd_get_sector(psx_cpu *c) { psx_libcd_direct_get_sector(c, 0x800ab9d4u); }
static uint32_t ez_ez00_dma3_cb;
void ez_ez00_cd_data_cb(psx_cpu *c) { uint32_t old = ez_ez00_dma3_cb; ez_ez00_dma3_cb = c->r[4]; c->r[2] = old; }
void ez_ez00_cd_data_sync(psx_cpu *c) { psx_libcd_direct_data_sync(c, 0x800aba38u); }
void ez_ez00_cd_int_to_pos(psx_cpu *c) { psx_libcd_direct_int_to_pos(c, 0x800aba58u); }
void ez_ez00_cd_pos_to_int(psx_cpu *c) { psx_libcd_direct_pos_to_int(c, 0x800abb5cu); }
void ez_ez00_press_reset(psx_cpu *c) { psx_libpress_dec_dct_reset(c, 0x800b4fdcu); }
void ez_ez00_press_set_iq(psx_cpu *c) { psx_libpress_dec_dct_set_iq(c, 0x800b509cu); }
void ez_ez00_press_in(psx_cpu *c) { psx_libpress_dec_dct_in(c, 0x800b5140u); }
void ez_ez00_press_out(psx_cpu *c) { psx_libpress_dec_dct_out(c, 0x800b51bcu); }
void ez_ez00_press_in_sync(psx_cpu *c) { psx_libpress_dec_dct_in_sync(c, 0x800b51dcu); }
void ez_ez00_press_out_sync(psx_cpu *c) { psx_libpress_dec_dct_out_sync(c, 0x800b5218u); }
void ez_ez00_press_in_cb(psx_cpu *c) { psx_libpress_dec_dct_in_callback(c, 0x800b5254u); }
void ez_ez00_press_out_cb(psx_cpu *c) { psx_libpress_dec_dct_out_callback(c, 0x800b5278u); }
void ez_sequencer_start(psx_cpu *c, uint32_t reserve_voices, uint32_t table, uint32_t clock);   /* src/sequencer.c */
void ez_ez00_sequencer_start(psx_cpu *c) { ez_sequencer_start(c, 0x800b7b4cu, 0x801f5b40u, 0x801f5ab4u); }
void ez_ez00_spu_init(psx_cpu *c) { psx_libspu_init(c, 0x800bb88cu, 0x800abc3cu); uint32_t idle = 1u; psx_guest_write(0x800ef990u, &idle, 4u); }
void ez_ez00_spu_quit(psx_cpu *c) { c->r[2] = 0u; }
void ez_ez00_spu_set_noise_voice(psx_cpu *c) { psx_libspu_set_noise_voice(c, 0x800ba7ecu); }
void ez_ez00_spu_set_reverb_voice(psx_cpu *c) { psx_libspu_set_reverb_voice(c, 0x800bae7cu); }
void ez_ez00_spu_set_noise_clock(psx_cpu *c) {
    int32_t clk = (int32_t)c->r[4];
    if (clk < 0) clk = 0; else if (clk > 63) clk = 63;
    uint16_t cnt = (uint16_t)((psx_spu_direct_read_reg(0x1AAu) & 0xC0FFu) | ((uint16_t)clk << 8));
    psx_spu_direct_write_reg(0x1AAu, cnt);
    c->r[2] = (uint32_t)clk;
}
void ez_ez00_spu_set_common_attr(psx_cpu *c) { psx_libspu_set_common_attr(c, 0x800ba8bcu); }
void ez_ez00_spu_set_key(psx_cpu *c) { psx_libspu_set_key(c, 0x800bac6cu); }
void ez_ez00_spu_set_transfer_mode(psx_cpu *c) { psx_libspu_set_transfer_mode(c, 0x800baeacu); }
void ez_ez00_spu_set_transfer_start_addr(psx_cpu *c) { psx_libspu_set_transfer_start_addr(c, 0x800baedcu); }
void ez_ez00_spu_set_voice_attr(psx_cpu *c) { psx_libspu_set_voice_attr(c, 0x800baf3cu); }
void ez_ez00_spu_write(psx_cpu *c) { psx_libspu_write(c, 0x800bb82cu); uint32_t idle = 1u; psx_guest_write(0x800ef990u, &idle, 4u); }
void ez_ez00_spu_is_transfer_completed(psx_cpu *c) { psx_libspu_is_transfer_completed(c, 0x800bc88cu); uint32_t idle = 1u; psx_guest_write(0x800ef990u, &idle, 4u); }
void ez_ez00_pad_start_com(psx_cpu *c) { psx_libpad_start_com(c, 0x800b2b1cu); }
void ez_ez00_pad_stop_com(psx_cpu *c) { psx_libpad_stop_com(c, 0x800b2b3cu); }
void ez_ez00_tap_init(psx_cpu *c) {
    /* InitTAP(buf1, len1, buf2, len2) clears both buffers. The rest is PadInitDirect(buf1, buf2). */
    static const uint8_t none[256];
    psx_guest_write(c->r[4], none, c->r[5] < sizeof none ? c->r[5] : sizeof none);
    psx_guest_write(c->r[6], none, c->r[7] < sizeof none ? c->r[7] : sizeof none);
    c->r[5] = c->r[6];
    psx_libpad_init_direct(c, 0x800be1dcu);
}
void ez_ez00_tap_start(psx_cpu *c) { psx_libpad_start_com(c, 0x800be1fcu); }
void ez_ez00_tap_stop(psx_cpu *c) { psx_libpad_stop_com(c, 0x800be21cu); }
void ez_ez00_tap_send(psx_cpu *c) { c->r[2] = 1u; }
void ez_ez00_tap_enable(psx_cpu *c) { c->r[2] = 1u; }
void ez_ez00_tap_disable(psx_cpu *c) { c->r[2] = 1u; }

void ez_ez00_spu_get_voice_env(psx_cpu *c) {
    uint16_t envx = psx_spu_direct_read_reg((c->r[4] & 0x1Fu) * 16u + 12u);
    psx_guest_write(c->r[5], &envx, 2u);
    c->r[2] = envx;
}

/* The controller patch hooks the interrupts: on a vertical blank (the test) it resets the port (the action). */
void ez_ez00_pad_vblank_pending(psx_cpu *c) { c->r[2] = (psx_i_stat & psx_i_mask) >> IRQ_VBLANK & 1u; }
void ez_ez00_pad_clear_sio0(psx_cpu *c) { c->r[2] = 0u; }
