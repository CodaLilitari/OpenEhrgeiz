/* OpenEhrgeiz: clean-room native PSY-Q library glue for boot.
 *
 * Replaces hardware-touching PSY-Q library boundaries (libetc, libgpu, libcd,
 * libpress, libspu, libpad/libtap) over psyq-recomp's native runtime so all six
 * device models (sio0, cdrom, gpu, mdec, spu, dma) can be switched off.
 */
#include "runtime.h"
#include "devices.h"
#include "cdda.h"

void ez_boot_libetc_vsync(psx_cpu *c) {
    static const psx_libetc_vsync_layout l = { 0x80016174u, 0x80016348u, 0x80016344u, 0x8001633cu, 0x80016340u };
    psx_libetc_vsync(c, 0x80014d14u, &l);
}
void ez_boot_libetc_block_close(psx_cpu *c) {
    static const psx_libetc_blockclose_layout l = { 0x80014fdcu, 0x80016068u, 0x8001606cu, 0x80016070u, 0x80010db4u, 0x80010c54u, 0x80010d94u, 0x80010cb0u };
    psx_libetc_block_close(c, 0x80010c28u, &l);
}
void ez_boot_libetc_block_open(psx_cpu *c) {
    static const psx_libetc_blockopen_layout l = { 0x80014fdcu, 0x80010da4u, 0x80010cf4u, 0x8001606cu, 0x80016070u, 0x80010dc4u, 0x80010d24u };
    psx_libetc_block_open(c, 0x80010cc8u, &l);
}
void ez_boot_libetc_dma_install(psx_cpu *c) {
    static const psx_libcd_install_layout l = { 0x80011b3cu, 0x80016128u, 8u, 0x800118dcu, 0x80016124u, 0x800106d4u, 3u, 0x80011910u, 0x800118f8u, 0x80011a90u };
    psx_libcd_install_handler(c, 0x800118c4u, &l);
}

void ez_boot_gpu_reset_graph(psx_cpu *c) {
    uint32_t m = c->r[4] & 7u;
    if (m == 0u || m == 3u || m == 5u) psx_libgpu_direct_init_guest_env(0x800161d4u);
    psx_libgpu_direct_reset_graph(c, 0x80011c84u, 0x800106a4u);
}
void ez_boot_gpu_set_debug(psx_cpu *c) { psx_libgpu_direct_set_debug(c, 0x80011df8u); }
void ez_boot_gpu_draw_sync_cb(psx_cpu *c) { psx_libgpu_direct_draw_sync_cb(c, 0x80011f08u); }
void ez_boot_gpu_set_disp_mask(psx_cpu *c) { psx_libgpu_direct_set_disp_mask(c, 0x80011f68u); }
void ez_boot_gpu_clear_image(psx_cpu *c) { psx_libgpu_direct_clear_image(c, 0x80012184u); }
void ez_boot_gpu_clear_image2(psx_cpu *c) { psx_libgpu_direct_clear_image(c, 0x80012214u); }
void ez_boot_gpu_load_image(psx_cpu *c) { psx_libgpu_direct_load_image(c, 0x800122acu); }
void ez_boot_gpu_store_image(psx_cpu *c) { psx_libgpu_direct_store_image(c, 0x8001230cu); }
void ez_boot_gpu_move_image(psx_cpu *c) { psx_libgpu_direct_move_image(c, 0x8001236cu); }
void ez_boot_gpu_draw_prim(psx_cpu *c) { psx_libgpu_direct_draw_prim(c, 0x80012598u); }
void ez_boot_gpu_put_draw_env(psx_cpu *c) { psx_libgpu_direct_put_draw_env(c, 0x80012664u); }
void ez_boot_gpu_draw_otag_env(psx_cpu *c) {
    uint32_t ot = c->r[4], env = c->r[5];
    c->r[4] = env; psx_libgpu_direct_put_draw_env(c, 0x80012724u);
    c->r[4] = ot; psx_libgpu_direct_draw_otag(c, 0x80012724u);
}
void ez_boot_gpu_get_draw_env(psx_cpu *c) { psx_libgpu_direct_get_draw_env(c, 0x800127fcu); }
void ez_boot_gpu_put_disp_env(psx_cpu *c) { psx_libgpu_direct_put_disp_env(c, 0x80012830u); }
void ez_boot_gpu_get_disp_env(psx_cpu *c) { psx_libgpu_direct_get_disp_env(c, 0x80012d28u); }

void ez_boot_libetc_block_init(psx_cpu *c) {
    static const psx_libetc_blockinit_layout l = { 0x80014fdcu, 0x80016068u, 0x8001606cu, 0x80016070u, 0x80010d40u, 1050u, 0x80010898u, 0x80011544u, 0x800108a0u, 0x800108a0u };
    psx_libetc_block_init(c, 0x80010838u, &l);
}
