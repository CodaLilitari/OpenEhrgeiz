/* US EZ00 reference, test-only. No native game code linked into the observer.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "devices.h"
#include "engine/numeric.h"
#include "versus_trial.h"
#include <stdio.h>
#include <stdlib.h>

void original_init(psx_cpu *cpu);
static int half(unsigned at) { return ehr_s16(ehr_u16(psx_ram+at)); }
static int word(unsigned at) { return ehr_s32(ehr_u32(psx_ram+at)); }
static FILE *file;
static unsigned end;

static void record(unsigned player) {
    unsigned a = 0x11e9c0 + player*0x3e14;
    unsigned r = 0xf8900 + player*0x1d60;
    unsigned b = 0xfbfb8 + player*0x198;
    versus_trial f = {
        .clip = half(b+32), .time = half(b+34)-1, .yaw = half(r+4)&4095,
        .aim = psx_ram[r+2]+1, .heading = half(a+0x294c)&4095,
        .life = half(a+0x11e), .trail = half(a+0xe14),
        .look_z = half(r+14), .look_y = half(r+16), .twist = half(r+18)
    };
    for (unsigned n = 0; n < 3; ++n) {
        f.origin[n] = word(b + n*4);
        f.pelvis[n] = word(a + 0x268 + n*4);
    }
    for (unsigned n = 0; n < 2; ++n) {
        f.next[n] = word(a + 8 + n*8);
        f.separation[n] = word(a + 0x3e08 + n*8) - f.origin[n*2];
    }
    for (unsigned n = 0; n < 18; ++n) f.target[n] = word(b-0x78 + n/3*16 + n%3*4);
    for (unsigned n = 0; n < 51; ++n) f.angles[n] = half(b-0x110 + n/3*8 + n%3*2);
    if (fwrite(&f,sizeof f,1,file) != 1) exit(31);
}

static void frame(psx_cpu *cpu, uint64_t n) {
    (void)cpu;
    if (n <= TRIAL_START || n > end) return;
    if (n == TRIAL_START+1 && !(file = fopen("reference.bin","wbx"))) exit(30);
    record(0);
    record(1);
    if (n == end && fclose(file)) exit(32);
}

void psx_game_init(psx_cpu *cpu) {
    original_init(cpu);
    if (!getenv("EHR_TRIAL_LAST")) exit(33);
    end = (unsigned)atoi(getenv("EHR_TRIAL_LAST"));
    psx_game_frame_hook = frame;
}
