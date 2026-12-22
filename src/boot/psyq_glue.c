/* OpenEhrgeiz: PSY-Q library glue for boot.
 *
 * Sends the calls that reach hardware in libetc and libgpu to psyq-recomp's runtime, so every
 * device model can be switched off (--disable-device).
 */
#include "runtime.h"
#include "devices.h"
#include "cdda.h"

/* libetc: every function of its callbacks, masks and VSync. The library's own interrupt handler never runs. */
void ez_boot_libetc_vsync(psx_cpu *c) { psx_libetc_vsync(c, 0x80014d14u); }
void ez_boot_libetc_reset_callback(psx_cpu *c) { psx_libetc_reset_callback(c, 0x800106a4u); }
void ez_boot_libetc_interrupt_callback(psx_cpu *c) { psx_libetc_interrupt_callback(c, 0x800106d4u); }
void ez_boot_libetc_dma_callback(psx_cpu *c) { psx_libetc_dma_callback(c, 0x80010704u); }
void ez_boot_libetc_vsync_callback(psx_cpu *c) { psx_libetc_vsync_callback(c, 0x80010734u); }
void ez_boot_libetc_vsync_callbacks(psx_cpu *c) { psx_libetc_vsync_callbacks(c, 0x80010768u); }
void ez_boot_libetc_stop_callback(psx_cpu *c) { psx_libetc_stop_callback(c, 0x80010798u); }
void ez_boot_libetc_restart_callback(psx_cpu *c) { psx_libetc_restart_callback(c, 0x800107c8u); }
void ez_boot_libetc_check_callback(psx_cpu *c) { psx_libetc_check_callback(c, 0x800107f8u); }
void ez_boot_libetc_get_intr_mask(psx_cpu *c) { psx_libetc_get_intr_mask(c, 0x80010808u); }
void ez_boot_libetc_set_intr_mask(psx_cpu *c) { psx_libetc_set_intr_mask(c, 0x80010820u); }

void ez_boot_gpu_reset_graph(psx_cpu *c) {
    uint32_t m = c->r[4] & 7u;
    if (m == 0u || m == 3u || m == 5u) psx_libgpu_direct_init_guest_env(0x800161d4u);
    psx_libgpu_direct_reset_graph(c, 0x80011c84u, 0x800106a4u);
}
void ez_boot_gpu_set_debug(psx_cpu *c) { psx_libgpu_direct_set_debug(c, 0x80011df8u); }
void ez_boot_gpu_draw_sync_cb(psx_cpu *c) { psx_libgpu_direct_draw_sync_cb(c, 0x80011f08u); }
void ez_boot_gpu_set_disp_mask(psx_cpu *c) { psx_libgpu_direct_set_disp_mask(c, 0x80011f68u); }
void ez_boot_gpu_clear_image(psx_cpu *c) { psx_libgpu_direct_clear_image(c, 0x80012184u); }
void ez_boot_gpu_clear_image2(psx_cpu *c) { psx_libgpu_direct_clear_image2(c, 0x80012214u); }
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
