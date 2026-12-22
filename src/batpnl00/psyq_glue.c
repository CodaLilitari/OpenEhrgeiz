/* OpenEhrgeiz: PSY-Q library glue for batpnl00.
 *
 * Sends the calls that reach hardware (libetc, libapi's root counters, libgpu, libcd, libpress,
 * libspu, libpad and libtap) to psyq-recomp's runtime, so every device model can be switched off
 * (--disable-device).
 */
#include "runtime.h"
#include "devices.h"
#include "cdda.h"

/* libetc: every function of its callbacks, masks and VSync. The library's own interrupt handler never runs. */
void ez_batpnl00_libetc_vsync(psx_cpu *c) { psx_libetc_vsync(c, 0x8004ab80u); }
void ez_batpnl00_libetc_reset_callback(psx_cpu *c) { psx_libetc_reset_callback(c, 0x8004a3d0u); }
void ez_batpnl00_libetc_interrupt_callback(psx_cpu *c) { psx_libetc_interrupt_callback(c, 0x8004a400u); }
void ez_batpnl00_libetc_dma_callback(psx_cpu *c) { psx_libetc_dma_callback(c, 0x8004a430u); }
void ez_batpnl00_libetc_vsync_callback(psx_cpu *c) { psx_libetc_vsync_callback(c, 0x8004a460u); }
void ez_batpnl00_libetc_vsync_callbacks(psx_cpu *c) { psx_libetc_vsync_callbacks(c, 0x8004a494u); }
void ez_batpnl00_libetc_stop_callback(psx_cpu *c) { psx_libetc_stop_callback(c, 0x8004a4c4u); }
void ez_batpnl00_libetc_restart_callback(psx_cpu *c) { psx_libetc_restart_callback(c, 0x8004a4f4u); }
void ez_batpnl00_libetc_check_callback(psx_cpu *c) { psx_libetc_check_callback(c, 0x8004a524u); }
void ez_batpnl00_libetc_get_intr_mask(psx_cpu *c) { psx_libetc_get_intr_mask(c, 0x8004a534u); }
void ez_batpnl00_libetc_set_intr_mask(psx_cpu *c) { psx_libetc_set_intr_mask(c, 0x8004a54cu); }
/* libapi: the root counters. */
void ez_batpnl00_libapi_set_rcnt(psx_cpu *c) { psx_libapi_set_rcnt(c, 0x80044af0u); }
void ez_batpnl00_libapi_get_rcnt(psx_cpu *c) { psx_libapi_get_rcnt(c, 0x80044b8cu); }
void ez_batpnl00_libapi_start_rcnt(psx_cpu *c) { psx_libapi_start_rcnt(c, 0x80044bc4u); }
void ez_batpnl00_libapi_stop_rcnt(psx_cpu *c) { psx_libapi_stop_rcnt(c, 0x80044bf4u); }
void ez_batpnl00_libapi_reset_rcnt(psx_cpu *c) { psx_libapi_reset_rcnt(c, 0x80044c28u); }

void ez_batpnl00_gpu_reset_graph(psx_cpu *c) {
    uint32_t m = c->r[4] & 7u;
    if (m == 0u || m == 3u || m == 5u) psx_libgpu_direct_init_guest_env(0x8007b1ecu);
    psx_libgpu_direct_reset_graph(c, 0x8004c220u, 0x8004a3d0u);
}
void ez_batpnl00_gpu_set_debug(psx_cpu *c) { psx_libgpu_direct_set_debug(c, 0x8004c394u); }
void ez_batpnl00_gpu_draw_sync_cb(psx_cpu *c) { psx_libgpu_direct_draw_sync_cb(c, 0x8004c4a4u); }
void ez_batpnl00_gpu_set_disp_mask(psx_cpu *c) { psx_libgpu_direct_set_disp_mask(c, 0x8004c504u); }
void ez_batpnl00_gpu_draw_sync(psx_cpu *c) { psx_libgpu_direct_draw_sync(c, 0x8004c59cu); }
void ez_batpnl00_gpu_clear_image(psx_cpu *c) { psx_libgpu_direct_clear_image(c, 0x8004c720u); }
void ez_batpnl00_gpu_clear_image2(psx_cpu *c) { psx_libgpu_direct_clear_image2(c, 0x8004c7b0u); }
void ez_batpnl00_gpu_load_image(psx_cpu *c) { psx_libgpu_direct_load_image(c, 0x8004c848u); }
void ez_batpnl00_gpu_store_image(psx_cpu *c) { psx_libgpu_direct_store_image(c, 0x8004c8a8u); }
void ez_batpnl00_gpu_move_image(psx_cpu *c) { psx_libgpu_direct_move_image(c, 0x8004c908u); }
void ez_batpnl00_gpu_clear_otag(psx_cpu *c) { psx_libgpu_direct_clear_otag(c, 0x8004c9c0u); }
void ez_batpnl00_gpu_clear_otag_r(psx_cpu *c) { psx_libgpu_direct_clear_otag_r(c, 0x8004ca88u); }
void ez_batpnl00_gpu_draw_prim(psx_cpu *c) { psx_libgpu_direct_draw_prim(c, 0x8004cb34u); }
void ez_batpnl00_gpu_draw_otag(psx_cpu *c) { psx_libgpu_direct_draw_otag(c, 0x8004cb90u); }
void ez_batpnl00_gpu_put_draw_env(psx_cpu *c) { psx_libgpu_direct_put_draw_env(c, 0x8004cc00u); }
void ez_batpnl00_gpu_draw_otag_env(psx_cpu *c) {
    uint32_t ot = c->r[4], env = c->r[5];
    c->r[4] = env; psx_libgpu_direct_put_draw_env(c, 0x8004ccc0u);
    c->r[4] = ot; psx_libgpu_direct_draw_otag(c, 0x8004ccc0u);
}
void ez_batpnl00_gpu_get_draw_env(psx_cpu *c) { psx_libgpu_direct_get_draw_env(c, 0x8004cd98u); }
void ez_batpnl00_gpu_put_disp_env(psx_cpu *c) { psx_libgpu_direct_put_disp_env(c, 0x8004cdccu); }
void ez_batpnl00_gpu_get_disp_env(psx_cpu *c) { psx_libgpu_direct_get_disp_env(c, 0x8004d2c4u); }
void ez_batpnl00_gpu_get_ode(psx_cpu *c) { c->r[2] = (psx_gpu_stat(c->cycles) >> 31) & 1u; }
void ez_batpnl00_cd_init(psx_cpu *c) { psx_libcd_direct_init(c, 0x80047a00u, 0x8004a3d0u); }
void ez_batpnl00_cd_reset(psx_cpu *c) { psx_libcd_direct_init(c, 0x80049c1cu, 0x8004a3d0u); }
void ez_batpnl00_cd_flush(psx_cpu *c) { (void)c; }
void ez_batpnl00_cd_st_set_ring(psx_cpu *c) { psx_libcd_direct_st_set_ring(c, 0x80045750u); }
void ez_batpnl00_cd_st_unset_ring(psx_cpu *c) {
    c->r[4] = 0u; psx_libcd_direct_data_callback(c, 0x800457e0u);
    psx_libcd_direct_st_clear_ring(c, 0x800457e0u);
    c->r[2] = 0u;
}
void ez_batpnl00_cd_st_set_stream(psx_cpu *c) { psx_libcd_direct_st_set_stream(c, 0x80047b10u); }
void ez_batpnl00_cd_st_free_ring(psx_cpu *c) { psx_libcd_direct_st_free_ring(c, 0x80047ba0u); }
void ez_batpnl00_cd_st_get_next(psx_cpu *c) { psx_libcd_direct_st_get_next(c, 0x80047c90u); }
void ez_batpnl00_cd_st_set_mask(psx_cpu *c) { psx_libcd_direct_st_set_mask(c, 0x80047d50u); }
void ez_batpnl00_cd_st_cd_interrupt(psx_cpu *c) { psx_libcd_direct_st_cd_interrupt(c, 0x80047d70u); }
void ez_batpnl00_cd_read(psx_cpu *c) { psx_libcd_direct_read(c, 0x80048f00u); }
void ez_batpnl00_cd_read_sync(psx_cpu *c) { psx_libcd_direct_read_sync(c, 0x80049000u); }
void ez_batpnl00_cd_search_file(psx_cpu *c) { psx_libcd_direct_search_file(c, 0x800491b0u); }
void ez_batpnl00_cd_sync(psx_cpu *c) { psx_libcd_direct_sync(c, 0x80049d24u); }
void ez_batpnl00_cd_ready(psx_cpu *c) { psx_libcd_direct_ready(c, 0x80049d44u); }
void ez_batpnl00_cd_sync_cb(psx_cpu *c) { psx_libcd_direct_sync_callback(c, 0x80049d64u); }
void ez_batpnl00_cd_ready_cb(psx_cpu *c) { psx_libcd_direct_data_callback(c, 0x80049d78u); }
void ez_batpnl00_cd_control(psx_cpu *c) { psx_libcd_direct_control(c, 0x80049d8cu); }
void ez_batpnl00_cd_control_f(psx_cpu *c) { psx_libcd_direct_control_f(c, 0x80049ec8u); }
void ez_batpnl00_cd_control_b(psx_cpu *c) { psx_libcd_direct_control_b(c, 0x80049ffcu); }
void ez_batpnl00_cd_mix(psx_cpu *c) { psx_libcd_direct_mix(c, 0x8004a148u); }
void ez_batpnl00_cd_get_sector(psx_cpu *c) { psx_libcd_direct_get_sector(c, 0x8004a168u); }
static uint32_t ez_batpnl00_dma3_cb;
void ez_batpnl00_cd_data_cb(psx_cpu *c) { uint32_t old = ez_batpnl00_dma3_cb; ez_batpnl00_dma3_cb = c->r[4]; c->r[2] = old; }
void ez_batpnl00_cd_data_sync(psx_cpu *c) { psx_libcd_direct_data_sync(c, 0x8004a1ccu); }
void ez_batpnl00_cd_int_to_pos(psx_cpu *c) { psx_libcd_direct_int_to_pos(c, 0x8004a1ecu); }
void ez_batpnl00_cd_pos_to_int(psx_cpu *c) { psx_libcd_direct_pos_to_int(c, 0x8004a2f0u); }
void ez_batpnl00_press_reset(psx_cpu *c) { psx_libpress_dec_dct_reset(c, 0x800525e0u); }
void ez_batpnl00_press_set_iq(psx_cpu *c) { psx_libpress_dec_dct_set_iq(c, 0x800526a0u); }
void ez_batpnl00_press_in(psx_cpu *c) { psx_libpress_dec_dct_in(c, 0x80052744u); }
void ez_batpnl00_press_out(psx_cpu *c) { psx_libpress_dec_dct_out(c, 0x800527c0u); }
void ez_batpnl00_press_in_sync(psx_cpu *c) { psx_libpress_dec_dct_in_sync(c, 0x800527e0u); }
void ez_batpnl00_press_out_sync(psx_cpu *c) { psx_libpress_dec_dct_out_sync(c, 0x8005281cu); }
void ez_batpnl00_press_in_cb(psx_cpu *c) { psx_libpress_dec_dct_in_callback(c, 0x80052858u); }
void ez_batpnl00_press_out_cb(psx_cpu *c) { psx_libpress_dec_dct_out_callback(c, 0x8005287cu); }
void ez_sequencer_start(psx_cpu *c, uint32_t reserve_voices, uint32_t table, uint32_t clock);   /* src/sequencer.c */
void ez_batpnl00_sequencer_start(psx_cpu *c) { ez_sequencer_start(c, 0x80055150u, 0x801a4310u, 0x801a4284u); }
void ez_batpnl00_spu_init(psx_cpu *c) { psx_libspu_init(c, 0x80058e70u, 0x8004a3d0u); uint32_t idle = 1u; psx_guest_write(0x80081988u, &idle, 4u); }
void ez_batpnl00_spu_quit(psx_cpu *c) { c->r[2] = 0u; }
void ez_batpnl00_spu_set_noise_voice(psx_cpu *c) { psx_libspu_set_noise_voice(c, 0x80057df0u); }
void ez_batpnl00_spu_set_reverb_voice(psx_cpu *c) { psx_libspu_set_reverb_voice(c, 0x80058460u); }
void ez_batpnl00_spu_set_noise_clock(psx_cpu *c) {
    int32_t clk = (int32_t)c->r[4];
    if (clk < 0) clk = 0; else if (clk > 63) clk = 63;
    uint16_t cnt = (uint16_t)((psx_spu_direct_read_reg(0x1AAu) & 0xC0FFu) | ((uint16_t)clk << 8));
    psx_spu_direct_write_reg(0x1AAu, cnt);
    c->r[2] = (uint32_t)clk;
}
void ez_batpnl00_spu_set_common_attr(psx_cpu *c) { psx_libspu_set_common_attr(c, 0x80057ea0u); }
void ez_batpnl00_spu_set_key(psx_cpu *c) { psx_libspu_set_key(c, 0x80058250u); }
void ez_batpnl00_spu_set_transfer_mode(psx_cpu *c) { psx_libspu_set_transfer_mode(c, 0x80058490u); }
void ez_batpnl00_spu_set_transfer_start_addr(psx_cpu *c) { psx_libspu_set_transfer_start_addr(c, 0x800584c0u); }
void ez_batpnl00_spu_set_voice_attr(psx_cpu *c) { psx_libspu_set_voice_attr(c, 0x80058520u); }
void ez_batpnl00_spu_write(psx_cpu *c) { psx_libspu_write(c, 0x80058e10u); uint32_t idle = 1u; psx_guest_write(0x80081988u, &idle, 4u); }
void ez_batpnl00_spu_is_transfer_completed(psx_cpu *c) { psx_libspu_is_transfer_completed(c, 0x80059e70u); uint32_t idle = 1u; psx_guest_write(0x80081988u, &idle, 4u); }
void ez_batpnl00_pad_start_com(psx_cpu *c) { psx_libpad_start_com(c, 0x80050120u); }
void ez_batpnl00_pad_stop_com(psx_cpu *c) { psx_libpad_stop_com(c, 0x80050140u); }
void ez_batpnl00_tap_init(psx_cpu *c) {
    /* InitTAP(buf1, len1, buf2, len2) clears both buffers. The rest is PadInitDirect(buf1, buf2). */
    static const uint8_t none[256];
    psx_guest_write(c->r[4], none, c->r[5] < sizeof none ? c->r[5] : sizeof none);
    psx_guest_write(c->r[6], none, c->r[7] < sizeof none ? c->r[7] : sizeof none);
    c->r[5] = c->r[6];
    psx_libpad_init_direct(c, 0x8005b7c0u);
}
void ez_batpnl00_tap_start(psx_cpu *c) { psx_libpad_start_com(c, 0x8005b7e0u); }
void ez_batpnl00_tap_stop(psx_cpu *c) { psx_libpad_stop_com(c, 0x8005b800u); }
void ez_batpnl00_tap_send(psx_cpu *c) { c->r[2] = 1u; }
void ez_batpnl00_tap_enable(psx_cpu *c) { c->r[2] = 1u; }
void ez_batpnl00_tap_disable(psx_cpu *c) { c->r[2] = 1u; }

void ez_batpnl00_spu_get_voice_env(psx_cpu *c) {
    uint16_t envx = psx_spu_direct_read_reg((c->r[4] & 0x1Fu) * 16u + 12u);
    psx_guest_write(c->r[5], &envx, 2u);
    c->r[2] = envx;
}

/* The controller patch hooks the interrupts: on a vertical blank (the test) it resets the port (the action). */
void ez_batpnl00_pad_vblank_pending(psx_cpu *c) { c->r[2] = (psx_i_stat & psx_i_mask) >> IRQ_VBLANK & 1u; }
void ez_batpnl00_pad_clear_sio0(psx_cpu *c) { c->r[2] = 0u; }
