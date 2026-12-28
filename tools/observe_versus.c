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
static FILE *file, *shots, *score;
static unsigned start, end, variant;

static void record(unsigned player) {
    unsigned a = 0x11e9c0 + player*0x3e14;
    unsigned r = 0xf8900 + player*0x1d60;
    unsigned b = 0xfbfb8 + player*0x198;
    versus_trial f = {
        .clip = half(b+32), .time = half(b+34)-1, .yaw = half(r+4)&4095,
        .aim = psx_ram[r+2]+1, .heading = half(a+0x294c)&4095,
        .life = half(a+0x11e), .trail = half(a+0xe14),
        .look_z = half(r+14), .look_y = half(r+16), .twist = half(r+18),
        .meter = half(a+0xe16), .equipped = !!(word(a+0xe08)&0x2000),
        .transformed = !!(word(a+0xe08)&2)
    };
    for (unsigned n = 0; n < 3; ++n) {
        f.origin[n] = word(b + n*4);
        f.pelvis[n] = word(a + 0x268 + n*4);
    }
    for (unsigned n = 0; n < 2; ++n) {
        f.next[n] = word(a + 8 + n*8);
        f.separation[n] = word(a + 0x3e08 + n*8) - f.origin[n*2];
    }
    int animal = psx_ram[a+0x6c];
    for (unsigned n = 0; n < (animal ? 3u : 18u); ++n) f.target[n] = word(b-0x78 + n/3*16 + n%3*4);
    if (animal) {
        /* US EZ00 0x8004cf80 uses the action flags directly for this rig. */
        f.aim = (word(b+36)&0x19f211) ? 1 : 2;
        for (unsigned n = 0; n < 6; ++n) f.target[n+3] = half(b-0x88 + n/3*8 + n%3*2);
        for (unsigned n = 0; n < 5; ++n) f.target[n+9] = half(r+32 + n*2);
        for (unsigned n = 0; n < 4; ++n) f.target[n+14] = half(r+24 + n*2);
    }
    for (unsigned n = 0; n < 51; ++n) f.angles[n] = half(b-0x110 + n/3*8 + n%3*2);
    /* US EZ00 maps draw IDs to slots in the projected matrix array.
     * Read the same slot in the solved world array, before projection. */
    for (unsigned n = 1; n < TRIAL_BONES; ++n) {
        unsigned slot = ehr_u32(psx_ram + a + 0xec4 + 4*n) - (0x80000000u + a + 0x15cc);
        if (slot >= 78*32 || slot%32) exit(34);
        unsigned joint = a + 0x274 + slot;
        f.bone[n].present = 1;
        for (unsigned k = 0; k < 9; ++k) f.bone[n].axes[k] = half(joint + 2*k);
        for (unsigned k = 0; k < 3; ++k) f.bone[n].origin[k] = word(joint + 20 + 4*k);
    }
    if (fwrite(&f,sizeof f,1,file) != 1) exit(31);
}

/* In these single-caster recordings, the six occupied US EZ00.EXE
 * emitter records start at 0x80163fa8. Most publish the contact point
 * at +0xb60. Thrown explosives move at +0xad8 before they arm. Yoko's
 * charges keep moving there while +0xb60 trails by a tick. Ignore
 * attached emitters, embedded stars and spent sword bolts. */
static void record_shots(void) {
    trial_shots f = {0};
    for (unsigned i = 0; i < 6; ++i) {
        unsigned at = 0x163fa8 + i*0xd74;
        unsigned flags = ehr_u32(psx_ram+at);
        unsigned mode = ehr_u32(psx_ram+at+4);
        int thrown = flags == 0x4840212 && (mode & 0x10000);
        /* Free, caught and returning tips use +0xad8. The slot can
         * retain its coordinates after the return flag at +0xc. */
        int cord = (flags == 0x860212 || flags == 0x840212) &&
                   (ehr_u32(psx_ram+at+8) & 12) && !ehr_u32(psx_ram+at+12);
        if (!thrown && !cord && flags != 0x4860212 && flags != 0x5860212 && flags != 0x4860252 &&
            flags != 0x7960212 && !(flags == 0x4060202 && half(at+0xb90) <= 4)) continue;
        unsigned point = thrown || cord || (flags == 0x4860212 && mode == 0x10000) ? 0xad8 : 0xb60;
        for (unsigned k = 0; k < 3; ++k) f.position[f.count][k] = word(at+point+4*k);
        ++f.count;
    }
    /* US EZ00 0x8008cb70, 0x8008d184. The first ten mine records
     * reference separate world objects, outside the emitter list. */
    for (unsigned i = 0; i < 10; ++i) {
        unsigned mine = 0x1ea240 + i*0x24;
        if (half(mine) != 1) continue;
        unsigned index = psx_ram[mine+2];
        if (index >= 128 || f.count >= TRIAL_SHOTS) exit(38);
        unsigned object = 0x1e631c + index*100;
        for (unsigned k = 0; k < 3; ++k) f.position[f.count][k] = word(object+8+4*k);
        ++f.count;
    }
    if (fwrite(&f,sizeof f,1,shots) != 1) exit(37);
}

static void frame(psx_cpu *cpu, uint64_t n) {
    (void)cpu;
    if (n <= start || n > end) return;
    if (n == start+1 && !(file = fopen("reference.bin","wbx"))) exit(30);
    if (variant && ehr_u32(psx_ram+0xf448c) != variant) exit(35);
    record(0);
    record(1);
    if (n == start+1 && getenv("EHR_TRIAL_SHOTS") &&
        !(shots = fopen("reference-shots.bin","wbx"))) exit(36);
    if (shots) record_shots();
    if (n == start+1 && getenv("EHR_TRIAL_SCORE") &&
        !(score = fopen("reference-score.bin","wbx"))) exit(39);
    if (score) {
        /* US EZ00.EXE 0x80019688 and 0x800199d8. The decision byte
         * survives Ready. Sample it only on the actual verdict tick. */
        unsigned phase = psx_ram[0xf6c88];
        trial_score s = {
            ehr_u32(psx_ram+0xf6c94), {ehr_u32(psx_ram+0xf6c20),ehr_u32(psx_ram+0xf6c6c)},
            phase == 4 ? psx_ram[0xf6ca0] : 0, phase == 2, phase == 6
        };
        if (fwrite(&s,sizeof s,1,score) != 1 || (n == end && fclose(score))) exit(40);
    }
    if (n == end && (fclose(file) || (shots && fclose(shots)))) exit(32);
}

void psx_game_init(psx_cpu *cpu) {
    original_init(cpu);
    if (!getenv("EHR_TRIAL_FIRST") || !getenv("EHR_TRIAL_LAST")) exit(33);
    start = (unsigned)atoi(getenv("EHR_TRIAL_FIRST"));
    end = (unsigned)atoi(getenv("EHR_TRIAL_LAST"));
    if (getenv("EHR_TRIAL_VARIANT")) variant = (unsigned)atoi(getenv("EHR_TRIAL_VARIANT"));
    psx_game_frame_hook = frame;
}
