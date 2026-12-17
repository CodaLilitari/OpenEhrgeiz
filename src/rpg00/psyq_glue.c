/* OpenEhrgeiz: clean-room native PSY-Q library glue for rpg00.
 *
 * Replaces hardware-touching PSY-Q library boundaries (libetc, libgpu, libcd,
 * libpress, libspu, libpad/libtap) over psyq-recomp's native runtime so all six
 * device models (sio0, cdrom, gpu, mdec, spu, dma) can be switched off.
 */
#include "runtime.h"
#include "devices.h"
#include "cdda.h"

void ez_rpg00_libetc_vsync(psx_cpu *c) {
    static const psx_libetc_vsync_layout l = { 0x800acd3cu, 0x800abc10u, 0x800abc0cu, 0x800abc04u, 0x800abc08u };
    psx_libetc_vsync(c, 0x80081dd8u, &l);
}
void ez_rpg00_libetc_block_init(psx_cpu *c) {
    static const psx_libetc_blockinit_layout l = { 0x800abc74u, 0x800acd00u, 0x800acd04u, 0x800acd08u, 0x80082684u, 1050u, 0x800821dcu, 0x800826a8u, 0x800821e4u, 0x800821e4u };
    psx_libetc_block_init(c, 0x8008217cu, &l);
}
void ez_rpg00_libetc_block_close(psx_cpu *c) {
    static const psx_libetc_blockclose_layout l = { 0x800abc74u, 0x800acd00u, 0x800acd04u, 0x800acd08u, 0x800813b8u, 0x80082598u, 0x800826e8u, 0x800825f4u };
    psx_libetc_block_close(c, 0x8008256cu, &l);
}
void ez_rpg00_libetc_block_open(psx_cpu *c) {
    static const psx_libetc_blockopen_layout l = { 0x800abc74u, 0x800826f8u, 0x80082638u, 0x800acd04u, 0x800acd08u, 0x800813c8u, 0x80082668u };
    psx_libetc_block_open(c, 0x8008260cu, &l);
}
void ez_rpg00_libetc_dma_install(psx_cpu *c) {
    static const psx_libcd_install_layout l = { 0x80082aa0u, 0x800acd50u, 8u, 0x80082840u, 0x800acd4cu, 0x80082018u, 3u, 0x80082874u, 0x8008285cu, 0x800829f4u };
    psx_libcd_install_handler(c, 0x80082828u, &l);
}

void ez_rpg00_gpu_reset_graph(psx_cpu *c) {
    uint32_t m = c->r[4] & 7u;
    if (m == 0u || m == 3u || m == 5u) psx_libgpu_direct_init_guest_env(0x800a5234u);
    psx_libgpu_direct_reset_graph(c, 0x80070bb8u, 0x80081fe8u);
}
void ez_rpg00_gpu_set_debug(psx_cpu *c) { psx_libgpu_direct_set_debug(c, 0x80070d2cu); }
void ez_rpg00_gpu_draw_sync_cb(psx_cpu *c) { psx_libgpu_direct_draw_sync_cb(c, 0x80070e3cu); }
void ez_rpg00_gpu_set_disp_mask(psx_cpu *c) { psx_libgpu_direct_set_disp_mask(c, 0x80070e9cu); }
void ez_rpg00_gpu_draw_sync(psx_cpu *c) { psx_libgpu_direct_draw_sync(c, 0x80070f34u); }
void ez_rpg00_gpu_clear_image(psx_cpu *c) { psx_libgpu_direct_clear_image(c, 0x800710b8u); }
void ez_rpg00_gpu_clear_image2(psx_cpu *c) { psx_libgpu_direct_clear_image(c, 0x80071148u); }
void ez_rpg00_gpu_load_image(psx_cpu *c) { psx_libgpu_direct_load_image(c, 0x800711e0u); }
void ez_rpg00_gpu_store_image(psx_cpu *c) { psx_libgpu_direct_store_image(c, 0x80071240u); }
void ez_rpg00_gpu_move_image(psx_cpu *c) { psx_libgpu_direct_move_image(c, 0x800712a0u); }
void ez_rpg00_gpu_clear_otag(psx_cpu *c) {
    uint32_t ot = c->r[4], n = c->r[5];
    for (uint32_t i = 0; i < n; i++) {
        uint32_t next = (i + 1u < n) ? ((ot + (i + 1u) * 4u) & 0x00FFFFFFu) : 0x00FFFFFFu;
        psx_guest_write(ot + i * 4u, &next, 4u);
    }
    c->r[2] = ot;
}
void ez_rpg00_gpu_clear_otag_r(psx_cpu *c) { psx_libgpu_direct_clear_otag_r(c, 0x80071420u); }
void ez_rpg00_gpu_draw_prim(psx_cpu *c) { psx_libgpu_direct_draw_prim(c, 0x800714ccu); }
void ez_rpg00_gpu_draw_otag(psx_cpu *c) { psx_libgpu_direct_draw_otag(c, 0x80071528u); }
void ez_rpg00_gpu_put_draw_env(psx_cpu *c) { psx_libgpu_direct_put_draw_env(c, 0x80071598u); }
void ez_rpg00_gpu_draw_otag_env(psx_cpu *c) {
    uint32_t ot = c->r[4], env = c->r[5];
    c->r[4] = env; psx_libgpu_direct_put_draw_env(c, 0x80071658u);
    c->r[4] = ot; psx_libgpu_direct_draw_otag(c, 0x80071658u);
}
void ez_rpg00_gpu_get_draw_env(psx_cpu *c) { psx_libgpu_direct_get_draw_env(c, 0x80071730u); }
void ez_rpg00_gpu_put_disp_env(psx_cpu *c) { psx_libgpu_direct_put_disp_env(c, 0x80071764u); }
void ez_rpg00_gpu_get_disp_env(psx_cpu *c) { psx_libgpu_direct_get_disp_env(c, 0x80071c5cu); }
void ez_rpg00_gpu_get_ode(psx_cpu *c) { c->r[2] = (psx_gpu_stat(c->cycles) >> 31) & 1u; }
void ez_rpg00_cd_init(psx_cpu *c) { psx_libcd_direct_init(c, 0x8006c798u); }
void ez_rpg00_cd_reset(psx_cpu *c) { psx_libcd_direct_init(c, 0x8006c8e4u); }
void ez_rpg00_cd_flush(psx_cpu *c) { (void)c; }
void ez_rpg00_cd_st_set_ring(psx_cpu *c) { psx_libcd_direct_st_set_ring(c, 0x8006c768u); }
void ez_rpg00_cd_st_unset_ring(psx_cpu *c) {
    c->r[4] = 0u; psx_libcd_direct_data_callback(c, 0x8006f9f8u);
    psx_libcd_direct_st_clear_ring(c, 0x8006f9f8u);
    c->r[2] = 0u;
}
void ez_rpg00_cd_st_set_stream(psx_cpu *c) { psx_libcd_direct_st_set_stream(c, 0x8006fb68u); }
void ez_rpg00_cd_st_free_ring(psx_cpu *c) { psx_libcd_direct_st_free_ring(c, 0x8006fbf8u); }
void ez_rpg00_cd_st_get_next(psx_cpu *c) { psx_libcd_direct_st_get_next(c, 0x8006fce8u); }
void ez_rpg00_cd_st_set_mask(psx_cpu *c) { psx_libcd_direct_st_set_mask(c, 0x8006fda8u); }
void ez_rpg00_cd_st_cd_interrupt(psx_cpu *c) { psx_libcd_direct_st_cd_interrupt(c, 0x8006fdc8u); }
void ez_rpg00_cd_read(psx_cpu *c) { psx_libcd_direct_read(c, 0x8006f138u); }
void ez_rpg00_cd_read_sync(psx_cpu *c) { psx_libcd_direct_read_sync(c, 0x8006f398u); }
void ez_rpg00_cd_search_file(psx_cpu *c) { psx_libcd_direct_search_file(c, 0x8006e7b8u); }
void ez_rpg00_cd_sync(psx_cpu *c) { psx_libcd_direct_sync(c, 0x8006c9ecu); }
void ez_rpg00_cd_ready(psx_cpu *c) { psx_libcd_direct_ready(c, 0x8006ca0cu); }
void ez_rpg00_cd_sync_cb(psx_cpu *c) { psx_libcd_direct_sync_callback(c, 0x8006ca2cu); }
void ez_rpg00_cd_ready_cb(psx_cpu *c) { psx_libcd_direct_data_callback(c, 0x8006ca40u); }
void ez_rpg00_cd_control(psx_cpu *c) { psx_libcd_direct_control(c, 0x8006ca54u); }
void ez_rpg00_cd_control_f(psx_cpu *c) { psx_libcd_direct_control_f(c, 0x8006cb90u); }
void ez_rpg00_cd_control_b(psx_cpu *c) { psx_libcd_direct_control_b(c, 0x8006ccc4u); }
void ez_rpg00_cd_mix(psx_cpu *c) { psx_libcd_direct_mix(c, 0x8006ce10u); }
void ez_rpg00_cd_get_sector(psx_cpu *c) { psx_libcd_direct_get_sector(c, 0x8006ce30u); }
static uint32_t ez_rpg00_dma3_cb;
void ez_rpg00_cd_data_cb(psx_cpu *c) { uint32_t old = ez_rpg00_dma3_cb; ez_rpg00_dma3_cb = c->r[4]; c->r[2] = old; }
void ez_rpg00_cd_data_sync(psx_cpu *c) { psx_libcd_direct_data_sync(c, 0x8006ce94u); }
void ez_rpg00_cd_int_to_pos(psx_cpu *c) { psx_libcd_direct_int_to_pos(c, 0x8006ceb4u); }
void ez_rpg00_cd_pos_to_int(psx_cpu *c) { psx_libcd_direct_pos_to_int(c, 0x8006cfb8u); }
void ez_rpg00_press_reset(psx_cpu *c) { psx_libpress_dec_dct_reset(c, 0x80077bf8u); }
void ez_rpg00_press_set_iq(psx_cpu *c) { psx_libpress_dec_dct_set_iq(c, 0x80077cb8u); }
void ez_rpg00_press_in(psx_cpu *c) { psx_libpress_dec_dct_in(c, 0x80077d5cu); }
void ez_rpg00_press_out(psx_cpu *c) { psx_libpress_dec_dct_out(c, 0x80077dd8u); }
void ez_rpg00_press_in_sync(psx_cpu *c) { psx_libpress_dec_dct_in_sync(c, 0x80077df8u); }
void ez_rpg00_press_out_sync(psx_cpu *c) { psx_libpress_dec_dct_out_sync(c, 0x80077e34u); }
void ez_rpg00_press_in_cb(psx_cpu *c) { psx_libpress_dec_dct_in_callback(c, 0x80077e70u); }
void ez_rpg00_press_out_cb(psx_cpu *c) { psx_libpress_dec_dct_out_callback(c, 0x80077e94u); }
void ez_rpg00_spu_ss_clear(psx_cpu *c) {
    uint16_t vtbl[8], mtbl[16];
    psx_guest_read(0x800ab888u, vtbl, sizeof vtbl);
    psx_guest_read(0x800ab898u, mtbl, sizeof mtbl);
    for (uint32_t v = 0; v < 24u; v++)
        for (uint32_t j = 0; j < 8u; j++)
            psx_spu_direct_write_reg(v * 16u + j * 2u, vtbl[j]);
    for (uint32_t j = 0; j < 16u; j++)
        psx_spu_direct_write_reg(0x180u + j * 2u, mtbl[j]);
    c->r[4] = 24u; psx_call(c, 0x8007abe8u, 0x800787e8u);
    uint8_t zeros[2048]; memset(zeros, 0, sizeof zeros);
    psx_guest_write(0x801fb1b0u, zeros, sizeof zeros);
    uint32_t sixty = 60u, zero = 0u;
    psx_guest_write(0x801fb12cu, &sixty, 4u);
    psx_guest_write(0x801fb128u, &zero, 4u);
    psx_guest_write(0x801fb124u, &zero, 4u);
}
void ez_rpg00_spu_init(psx_cpu *c) { psx_libspu_init(c, 0x8007d888u, 0x80081fe8u); uint32_t idle = 1u; psx_guest_write(0x800abb20u, &idle, 4u); }
void ez_rpg00_spu_quit(psx_cpu *c) { c->r[2] = 0u; }
void ez_rpg00_spu_set_noise_voice(psx_cpu *c) { psx_libspu_set_noise_voice(c, 0x8007eca8u); }
void ez_rpg00_spu_set_pitch_mod_voice(psx_cpu *c) { psx_libspu_set_pitch_mod_voice(c, 0x8007efe8u); }
void ez_rpg00_spu_set_noise_clock(psx_cpu *c) {
    int32_t clk = (int32_t)c->r[4];
    if (clk < 0) clk = 0; else if (clk > 63) clk = 63;
    uint16_t cnt = (uint16_t)((psx_spu_direct_read_reg(0x1AAu) & 0xC0FFu) | ((uint16_t)clk << 8));
    psx_spu_direct_write_reg(0x1AAu, cnt);
    c->r[2] = (uint32_t)clk;
}
void ez_rpg00_spu_set_common_attr(psx_cpu *c) { psx_libspu_set_common_attr(c, 0x8007f3b8u); }
void ez_rpg00_spu_set_key(psx_cpu *c) { psx_libspu_set_key(c, 0x8007f018u); }
void ez_rpg00_spu_set_transfer_mode(psx_cpu *c) { psx_libspu_set_transfer_mode(c, 0x8007f298u); }
void ez_rpg00_spu_set_transfer_start_addr(psx_cpu *c) { psx_libspu_set_transfer_start_addr(c, 0x8007f238u); }
void ez_rpg00_spu_set_voice_attr(psx_cpu *c) { psx_libspu_set_voice_attr(c, 0x8007f738u); }
void ez_rpg00_spu_write(psx_cpu *c) { psx_libspu_write(c, 0x8007f1d8u); uint32_t idle = 1u; psx_guest_write(0x800abb20u, &idle, 4u); }
void ez_rpg00_spu_is_transfer_completed(psx_cpu *c) { psx_libspu_is_transfer_completed(c, 0x8007f2c8u); uint32_t idle = 1u; psx_guest_write(0x800abb20u, &idle, 4u); }
void ez_rpg00_pad_start_com(psx_cpu *c) { psx_libpad_start_com(c, 0x80075bb8u); }
void ez_rpg00_pad_stop_com(psx_cpu *c) { psx_libpad_stop_com(c, 0x80075bd8u); }
void ez_rpg00_tap_init(psx_cpu *c) {
    /* InitTAP(buf1, len1, buf2, len2) -> psx_libpad_init_direct(buf1, buf2). */
    c->r[5] = c->r[6]; psx_libpad_init_direct(c, 0x80081228u);
}
void ez_rpg00_tap_start(psx_cpu *c) { psx_libpad_start_com(c, 0x80081248u); }
void ez_rpg00_tap_stop(psx_cpu *c) { psx_libpad_stop_com(c, 0x80081268u); }
void ez_rpg00_tap_send(psx_cpu *c) { c->r[2] = 1u; }
void ez_rpg00_tap_enable(psx_cpu *c) { c->r[2] = 1u; }
void ez_rpg00_tap_disable(psx_cpu *c) { c->r[2] = 1u; }

void ez_rpg00_spu_get_voice_env(psx_cpu *c) {
    uint16_t envx = psx_spu_direct_read_reg((c->r[4] & 0x1Fu) * 16u + 12u);
    psx_guest_write(c->r[5], &envx, 2u);
    c->r[2] = envx;
}
void ez_rpg00_pad_clear_sio0(psx_cpu *c) { c->r[2] = 0u; }
