/* Test-only recorder for the US EZ00.EXE reference. This executable has
 * no native rig, clip reader or IK solver. Copyright 2026 Andrei Kiralv. */
#include "devices.h"
#include "presentation.h"
#include "fighter_trial.h"
#include "engine/numeric.h"
#include <stdlib.h>
#include <stdio.h>

void original_init(psx_cpu *cpu);
static trial_vertex vertices[TRIAL_CAPACITY];
static unsigned count;
static FILE *stream;

static void observe(const psx_projection *point) {
    if (count >= TRIAL_CAPACITY) exit(20);
    for (unsigned a = 0; a < 3; ++a) {
        vertices[count].local[a] = point->local[a];
        vertices[count].camera[a] = point->camera[a];
    }
    ++count;
}

static int half(unsigned at) { return ehr_s16(ehr_u16(psx_ram + at)); }
static int word(unsigned at) { return ehr_s32(ehr_u32(psx_ram + at)); }

/* The frame hook runs on the following vblank. Capture actor placement,
 * tracking and camera as inputs. Only the projections are expected output. */
static void frame(psx_cpu *cpu, uint64_t n) {
    (void)cpu;
    if (n < FIRST_FRAME || n > LAST_FRAME + 1) return;
    if (n == FIRST_FRAME) {
        stream = fopen("reference.bin", "wbx");
        if (!stream) exit(21);
        psx_projection_hook = observe;
        return;
    }
    trial_frame f = {.frame = (int)n - 1, .clip = half(0xfbfd8) - 0x6b81, .tick = half(0xfbfda) - 1,
                     .yaw = half(0xf8904), .look_z = half(0xf890e), .look_y = half(0xf8910),
                     .twist = half(0xf8912), .locked = psx_ram[0xf8902], .count = count};
    for (unsigned i = 0; i < 3; ++i) {
        f.before[i] = word(0xfbfb8 + 4*i);
        f.after[i] = word(0x11e9c8 + 4*i);
        f.offset[i] = word(0xfc730 + 20 + 4*i);
    }
    for (unsigned i = 0; i < 9; ++i) f.camera[i] = half(0xfc730 + 2*i);
    if (fwrite(&f, sizeof f, 1, stream) != 1 ||
        fwrite(vertices, sizeof *vertices, count, stream) != count) exit(22);
    count = 0;
    if (n == LAST_FRAME + 1) {
        psx_projection_hook = NULL;
        if (fclose(stream)) exit(23);
    }
}

void psx_game_init(psx_cpu *cpu) {
    original_init(cpu);
    psx_game_frame_hook = frame;
}
