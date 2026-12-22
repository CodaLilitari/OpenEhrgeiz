/* OpenEhrgeiz: PSY-Q library glue for ez00.
 *
 * Sends the calls that reach hardware (libetc, libapi's root counters, libgpu, libcd, libpress,
 * libspu, libpad and libtap) to psyq-recomp's runtime, so every device model can be switched off
 * (--disable-device).
 */
#include "runtime.h"
#include "devices.h"
#include "cdda.h"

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
