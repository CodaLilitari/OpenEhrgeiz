/* OpenEhrgeiz: how the sound sequencer starts, in every program that has one.
 *
 * libsnd stays recompiled, except for the last step of SsInit, which writes the sound chip's registers itself.
 * This takes its place. The values are what the original leaves behind (probes/sequencer.txt compares them);
 * the sequencer's own variables are set where the recompiled part looks for them.
 */
#include "runtime.h"
#include "devices.h"

enum { MAIN_VOLUME = 0x180 };                       /* offsets from 1F801C00h (psx-spx, "SPU I/O Port Summary") */

void ez_sequencer_start(psx_cpu *c, uint32_t reserve_voices, uint32_t table, uint32_t clock);
void ez_sequencer_start(psx_cpu *c, uint32_t reserve_voices, uint32_t table, uint32_t clock) {
    /* A voice: silent, at the sample's own pitch, on SpuInit's empty sample, with a slow release. */
    static const uint16_t voice[8] = { 0, 0, 0x1000, 0x1000 / 8, 0x80FF, 0x4000, 0, 0 };
    static const uint8_t empty[2048];
    const uint32_t ticks[3] = { 0, 0, 60 };         /* a second */
    for (uint32_t n = 0; n < 24u; n++)
        for (uint32_t r = 0; r < 8u; r++) psx_spu_direct_write_reg(16u * n + 2u * r, voice[r]);
    psx_spu_direct_write_reg(MAIN_VOLUME, 0x3FFF);
    psx_spu_direct_write_reg(MAIN_VOLUME + 2, 0x3FFF);
    psx_guest_write(table, empty, sizeof empty);
    psx_guest_write(clock, ticks, sizeof ticks);
    c->r[4] = 24;                                   /* SsSetReservedVoice(24): all of them are the sequencer's */
    psx_call(c, reserve_voices, 0);
}
