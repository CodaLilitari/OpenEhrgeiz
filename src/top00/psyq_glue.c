/* OpenEhrgeiz: clean-room native PSY-Q library glue for top00.
 *
 * Replaces hardware-touching PSY-Q library boundaries (libetc, libgpu, libcd,
 * libpress, libspu, libpad/libtap) over psyq-recomp's native runtime so all six
 * device models (sio0, cdrom, gpu, mdec, spu, dma) can be switched off.
 */
#include "runtime.h"
#include "devices.h"
#include "cdda.h"

void ez_top00_libetc_vsync(psx_cpu *c) {
    static const psx_libetc_vsync_layout l = { 0x8006c764u, 0x8006c708u, 0x8006c704u, 0x8006c6fcu, 0x8006c700u };
    psx_libetc_vsync(c, 0x8003c428u, &l);
}
void ez_top00_libetc_block_init(psx_cpu *c) {
    static const psx_libetc_blockinit_layout l = { 0x8006b64cu, 0x8006c6d8u, 0x8006c6dcu, 0x8006c6e0u, 0x8003c324u, 1050u, 0x8003be7cu, 0x8003c3a8u, 0x8003be84u, 0x8003be84u };
    psx_libetc_block_init(c, 0x8003be1cu, &l);
}
void ez_top00_libetc_block_close(psx_cpu *c) {
    static const psx_libetc_blockclose_layout l = { 0x8006b64cu, 0x8006c6d8u, 0x8006c6dcu, 0x8006c6e0u, 0x80035728u, 0x8003c238u, 0x8003c378u, 0x8003c294u };
    psx_libetc_block_close(c, 0x8003c20cu, &l);
}
void ez_top00_libetc_block_open(psx_cpu *c) {
    static const psx_libetc_blockopen_layout l = { 0x8006b64cu, 0x8003c388u, 0x8003c2d8u, 0x8006c6dcu, 0x8006c6e0u, 0x80035738u, 0x8003c308u };
    psx_libetc_block_open(c, 0x8003c2acu, &l);
}
void ez_top00_libetc_dma_install(psx_cpu *c) {
    static const psx_libcd_install_layout l = { 0x8003c8b0u, 0x8006c718u, 8u, 0x8003c650u, 0x8006c714u, 0x8003bcb8u, 3u, 0x8003c684u, 0x8003c66cu, 0x8003c804u };
    psx_libcd_install_handler(c, 0x8003c638u, &l);
}

void ez_top00_gpu_reset_graph(psx_cpu *c) {
    uint32_t m = c->r[4] & 7u;
    if (m == 0u || m == 3u || m == 5u) psx_libgpu_direct_init_guest_env(0x8006c944u);
    psx_libgpu_direct_reset_graph(c, 0x8003d608u, 0x8003bc88u);
}
void ez_top00_gpu_set_debug(psx_cpu *c) { psx_libgpu_direct_set_debug(c, 0x8003d77cu); }
void ez_top00_gpu_draw_sync_cb(psx_cpu *c) { psx_libgpu_direct_draw_sync_cb(c, 0x8003d88cu); }
void ez_top00_gpu_set_disp_mask(psx_cpu *c) { psx_libgpu_direct_set_disp_mask(c, 0x8003d8ecu); }
void ez_top00_gpu_draw_sync(psx_cpu *c) { psx_libgpu_direct_draw_sync(c, 0x8003d984u); }
void ez_top00_gpu_clear_image(psx_cpu *c) { psx_libgpu_direct_clear_image(c, 0x8003db08u); }
void ez_top00_gpu_clear_image2(psx_cpu *c) { psx_libgpu_direct_clear_image(c, 0x8003db98u); }
void ez_top00_gpu_load_image(psx_cpu *c) { psx_libgpu_direct_load_image(c, 0x8003dc30u); }
void ez_top00_gpu_store_image(psx_cpu *c) { psx_libgpu_direct_store_image(c, 0x8003dc90u); }
void ez_top00_gpu_move_image(psx_cpu *c) { psx_libgpu_direct_move_image(c, 0x8003dcf0u); }
void ez_top00_gpu_clear_otag(psx_cpu *c) {
    uint32_t ot = c->r[4], n = c->r[5];
    for (uint32_t i = 0; i < n; i++) {
        uint32_t next = (i + 1u < n) ? ((ot + (i + 1u) * 4u) & 0x00FFFFFFu) : 0x00FFFFFFu;
        psx_guest_write(ot + i * 4u, &next, 4u);
    }
    c->r[2] = ot;
}
void ez_top00_gpu_clear_otag_r(psx_cpu *c) { psx_libgpu_direct_clear_otag_r(c, 0x8003de70u); }
void ez_top00_gpu_draw_prim(psx_cpu *c) { psx_libgpu_direct_draw_prim(c, 0x8003df1cu); }
void ez_top00_gpu_draw_otag(psx_cpu *c) { psx_libgpu_direct_draw_otag(c, 0x8003df78u); }
void ez_top00_gpu_put_draw_env(psx_cpu *c) { psx_libgpu_direct_put_draw_env(c, 0x8003dfe8u); }
void ez_top00_gpu_draw_otag_env(psx_cpu *c) {
    uint32_t ot = c->r[4], env = c->r[5];
    c->r[4] = env; psx_libgpu_direct_put_draw_env(c, 0x8003e0a8u);
    c->r[4] = ot; psx_libgpu_direct_draw_otag(c, 0x8003e0a8u);
}
void ez_top00_gpu_get_draw_env(psx_cpu *c) { psx_libgpu_direct_get_draw_env(c, 0x8003e180u); }
void ez_top00_gpu_put_disp_env(psx_cpu *c) { psx_libgpu_direct_put_disp_env(c, 0x8003e1b4u); }
void ez_top00_gpu_get_disp_env(psx_cpu *c) { psx_libgpu_direct_get_disp_env(c, 0x8003e6acu); }
void ez_top00_gpu_get_ode(psx_cpu *c) { c->r[2] = (psx_gpu_stat(c->cycles) >> 31) & 1u; }
void ez_top00_cd_init(psx_cpu *c) { psx_libcd_direct_init(c, 0x800392f8u); }
void ez_top00_cd_reset(psx_cpu *c) { psx_libcd_direct_init(c, 0x8003b4d4u); }
void ez_top00_cd_flush(psx_cpu *c) { (void)c; }
void ez_top00_cd_st_set_ring(psx_cpu *c) { psx_libcd_direct_st_set_ring(c, 0x80037078u); }
void ez_top00_cd_st_unset_ring(psx_cpu *c) {
    c->r[4] = 0u; psx_libcd_direct_data_callback(c, 0x80037108u);
    psx_libcd_direct_st_clear_ring(c, 0x80037108u);
    c->r[2] = 0u;
}
void ez_top00_cd_st_set_stream(psx_cpu *c) { psx_libcd_direct_st_set_stream(c, 0x80039408u); }
void ez_top00_cd_st_free_ring(psx_cpu *c) { psx_libcd_direct_st_free_ring(c, 0x80039498u); }
void ez_top00_cd_st_get_next(psx_cpu *c) { psx_libcd_direct_st_get_next(c, 0x80039588u); }
void ez_top00_cd_st_set_mask(psx_cpu *c) { psx_libcd_direct_st_set_mask(c, 0x80039648u); }
void ez_top00_cd_st_cd_interrupt(psx_cpu *c) { psx_libcd_direct_st_cd_interrupt(c, 0x80039668u); }
void ez_top00_cd_read(psx_cpu *c) { psx_libcd_direct_read(c, 0x8003a248u); }
void ez_top00_cd_read_sync(psx_cpu *c) { psx_libcd_direct_read_sync(c, 0x8003a4a8u); }
void ez_top00_cd_search_file(psx_cpu *c) { psx_libcd_direct_search_file(c, 0x8003aaa8u); }
void ez_top00_cd_sync(psx_cpu *c) { psx_libcd_direct_sync(c, 0x8003b5dcu); }
void ez_top00_cd_ready(psx_cpu *c) { psx_libcd_direct_ready(c, 0x8003b5fcu); }
void ez_top00_cd_sync_cb(psx_cpu *c) { psx_libcd_direct_sync_callback(c, 0x8003b61cu); }
void ez_top00_cd_ready_cb(psx_cpu *c) { psx_libcd_direct_data_callback(c, 0x8003b630u); }
void ez_top00_cd_control(psx_cpu *c) { psx_libcd_direct_control(c, 0x8003b644u); }
void ez_top00_cd_control_f(psx_cpu *c) { psx_libcd_direct_control_f(c, 0x8003b780u); }
void ez_top00_cd_control_b(psx_cpu *c) { psx_libcd_direct_control_b(c, 0x8003b8b4u); }
void ez_top00_cd_mix(psx_cpu *c) { psx_libcd_direct_mix(c, 0x8003ba00u); }
void ez_top00_cd_get_sector(psx_cpu *c) { psx_libcd_direct_get_sector(c, 0x8003ba20u); }
static uint32_t ez_top00_dma3_cb;
void ez_top00_cd_data_cb(psx_cpu *c) { uint32_t old = ez_top00_dma3_cb; ez_top00_dma3_cb = c->r[4]; c->r[2] = old; }
void ez_top00_cd_data_sync(psx_cpu *c) { psx_libcd_direct_data_sync(c, 0x8003ba84u); }
void ez_top00_cd_int_to_pos(psx_cpu *c) { psx_libcd_direct_int_to_pos(c, 0x8003baa4u); }
void ez_top00_cd_pos_to_int(psx_cpu *c) { psx_libcd_direct_pos_to_int(c, 0x8003bba8u); }
void ez_top00_press_reset(psx_cpu *c) { psx_libpress_dec_dct_reset(c, 0x80043918u); }
void ez_top00_press_set_iq(psx_cpu *c) { psx_libpress_dec_dct_set_iq(c, 0x800439d8u); }
void ez_top00_press_in(psx_cpu *c) { psx_libpress_dec_dct_in(c, 0x80043a7cu); }
void ez_top00_press_out(psx_cpu *c) { psx_libpress_dec_dct_out(c, 0x80043af8u); }
void ez_top00_press_in_sync(psx_cpu *c) { psx_libpress_dec_dct_in_sync(c, 0x80043b18u); }
void ez_top00_press_out_sync(psx_cpu *c) { psx_libpress_dec_dct_out_sync(c, 0x80043b54u); }
void ez_top00_press_in_cb(psx_cpu *c) { psx_libpress_dec_dct_in_callback(c, 0x80043b90u); }
void ez_top00_press_out_cb(psx_cpu *c) { psx_libpress_dec_dct_out_callback(c, 0x80043bb4u); }
void ez_top00_spu_ss_clear(psx_cpu *c) {
    uint16_t vtbl[8], mtbl[16];
    psx_guest_read(0x80072e18u, vtbl, sizeof vtbl);
    psx_guest_read(0x80072e28u, mtbl, sizeof mtbl);
    for (uint32_t v = 0; v < 24u; v++)
        for (uint32_t j = 0; j < 8u; j++)
            psx_spu_direct_write_reg(v * 16u + j * 2u, vtbl[j]);
    for (uint32_t j = 0; j < 16u; j++)
        psx_spu_direct_write_reg(0x180u + j * 2u, mtbl[j]);
    c->r[4] = 24u; psx_call(c, 0x80046488u, 0x80044088u);
    uint8_t zeros[2048]; memset(zeros, 0, sizeof zeros);
    psx_guest_write(0x80182458u, zeros, sizeof zeros);
    uint32_t sixty = 60u, zero = 0u;
    psx_guest_write(0x801823d4u, &sixty, 4u);
    psx_guest_write(0x801823d0u, &zero, 4u);
    psx_guest_write(0x801823ccu, &zero, 4u);
}
void ez_top00_spu_init(psx_cpu *c) { psx_libspu_init(c, 0x8004a1a8u, 0x8003bc88u); uint32_t idle = 1u; psx_guest_write(0x800730e0u, &idle, 4u); }
void ez_top00_spu_quit(psx_cpu *c) { c->r[2] = 0u; }
void ez_top00_spu_set_noise_voice(psx_cpu *c) { psx_libspu_set_noise_voice(c, 0x80049128u); }
void ez_top00_spu_set_pitch_mod_voice(psx_cpu *c) { psx_libspu_set_pitch_mod_voice(c, 0x80049798u); }
void ez_top00_spu_set_noise_clock(psx_cpu *c) {
    int32_t clk = (int32_t)c->r[4];
    if (clk < 0) clk = 0; else if (clk > 63) clk = 63;
    uint16_t cnt = (uint16_t)((psx_spu_direct_read_reg(0x1AAu) & 0xC0FFu) | ((uint16_t)clk << 8));
    psx_spu_direct_write_reg(0x1AAu, cnt);
    c->r[2] = (uint32_t)clk;
}
void ez_top00_spu_set_common_attr(psx_cpu *c) { psx_libspu_set_common_attr(c, 0x800491d8u); }
void ez_top00_spu_set_key(psx_cpu *c) { psx_libspu_set_key(c, 0x80049588u); }
void ez_top00_spu_set_transfer_mode(psx_cpu *c) { psx_libspu_set_transfer_mode(c, 0x800497c8u); }
void ez_top00_spu_set_transfer_start_addr(psx_cpu *c) { psx_libspu_set_transfer_start_addr(c, 0x800497f8u); }
void ez_top00_spu_set_voice_attr(psx_cpu *c) { psx_libspu_set_voice_attr(c, 0x80049858u); }
void ez_top00_spu_write(psx_cpu *c) { psx_libspu_write(c, 0x8004a148u); uint32_t idle = 1u; psx_guest_write(0x800730e0u, &idle, 4u); }
void ez_top00_spu_is_transfer_completed(psx_cpu *c) { psx_libspu_is_transfer_completed(c, 0x8004b188u); uint32_t idle = 1u; psx_guest_write(0x800730e0u, &idle, 4u); }
void ez_top00_pad_start_com(psx_cpu *c) { psx_libpad_start_com(c, 0x80041458u); }
void ez_top00_pad_stop_com(psx_cpu *c) { psx_libpad_stop_com(c, 0x80041478u); }
void ez_top00_tap_init(psx_cpu *c) {
    /* InitTAP(buf1, len1, buf2, len2) -> psx_libpad_init_direct(buf1, buf2). */
    c->r[5] = c->r[6]; psx_libpad_init_direct(c, 0x8004cac8u);
}
void ez_top00_tap_start(psx_cpu *c) { psx_libpad_start_com(c, 0x8004cae8u); }
void ez_top00_tap_stop(psx_cpu *c) { psx_libpad_stop_com(c, 0x8004cb08u); }
void ez_top00_tap_send(psx_cpu *c) { c->r[2] = 1u; }
void ez_top00_tap_enable(psx_cpu *c) { c->r[2] = 1u; }
void ez_top00_tap_disable(psx_cpu *c) { c->r[2] = 1u; }

void ez_top00_spu_get_voice_env(psx_cpu *c) {
    uint16_t envx = psx_spu_direct_read_reg((c->r[4] & 0x1Fu) * 16u + 12u);
    psx_guest_write(c->r[5], &envx, 2u);
    c->r[2] = envx;
}
void ez_top00_pad_clear_sio0(psx_cpu *c) { c->r[2] = 0u; }
