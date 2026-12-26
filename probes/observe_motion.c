/* Offline US EZ00.EXE test only. See docs/native-fighter.md and NOTICE.
 * Copyright 2026 Andrei Kiralv. */
#include "devices.h"
#include "recomp_funcs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void original_init(psx_cpu *cpu);

static void call(const psx_cpu *start, psx_func f, uint32_t a, uint32_t b, uint32_t c, uint32_t d) {
    psx_cpu cpu = *start;
    cpu.r[4] = a;
    cpu.r[5] = b;
    cpu.r[6] = c;
    cpu.r[7] = d;
    cpu.r[29] = 0x801ffff0;
    cpu.r[31] = 0x80048090;
    cpu.cycles = 0;
    f(&cpu);
}

/* Byte offsets below refer to the US EZ00.EXE RAM image. */
static unsigned word(unsigned address) {
    uint32_t n;
    memcpy(&n, psx_ram + address, 4);
    return n;
}

/* Reuse player one's resident slot for the compressed stream only. This
 * test does not select or spawn any of the other characters. */
static void sweep(psx_cpu *cpu, uint64_t frame) {
    if (frame != 1569) return;
    psx_game_frame_hook = NULL;
    FILE *src = fopen("banks.bin", "rb"), *dst = fopen("samples.bin", "wbx");
    if (!src || !dst) exit(30);
    /* Existing loader state in the scripted Koji versus Cloud match.
     * The following allocation bounds the available stream storage. */
    enum { SLOT = 0x174860, END = 0x199668, STATE = 0xf83e0, RANGE = 0x11e9c0 + 0xe56 };
    const uint32_t actor = 0x800fbea0, state = 0x80000000u + STATE;
    if (word(0xfbfa8) != state || word(0x126600) != 0x80000000u + SLOT ||
        word(0x11e9c0 + 0x2984) != 0x80000000u + SLOT || word(0x12660c) != 0x80000000u + END)
        exit(31);
    unsigned offset = word(SLOT + 12);
    if (offset != 0x2c78) exit(32);
    for (int k = 0; k < 33; ++k) {
        uint32_t header[3];
        if (fread(header, sizeof header, 1, src) != 1) exit(33);
        unsigned record = header[0], start = header[1], count;
        if (record == 293) {
            if (header[2] || start != 0x4f00) exit(34);
            count = 948;
        } else {
            if (record < 295 || record > 330 || header[2] < 8 || header[2] > END - SLOT - offset) exit(35);
            if (fread(psx_ram + SLOT + offset, 1, header[2], src) != header[2]) exit(36);
            count = word(SLOT + offset);
            if (!count || count > 262 || start + count >= 65535) exit(37);
            uint16_t range[2] = {(uint16_t)start, (uint16_t)(start + count + 1)};
            memcpy(psx_ram + RANGE, range, sizeof range);
        }
        for (unsigned i = 0; i < count; ++i) {
            uint16_t id = (uint16_t)(start + i + 1);
            memcpy(psx_ram + 0xfbfd8, &id, 2);
            call(cpu, f_80049734, actor, state, id, 0);
            call(cpu, f_80049AE8, state, 0, 0, 0);
            unsigned ticks = psx_ram[STATE + 0x550], channels = psx_ram[STATE + 0x49];
            if (!channels || channels > 72 || ticks < 2) exit(38);
            fputc((int)ticks, dst);
            fputc((int)channels, dst);
            /* Match the separate tick-zero and subsequent sampling paths
             * at 0x800480b0 and 0x800482f0. */
            call(cpu, f_80049D14, actor, state, state + 0xa0, 0);
            for (unsigned t = 0; t < ticks; ++t) {
                if (t) call(cpu, f_8004A1C8, state, state + 0xa0, t, ticks - 1);
                if (fwrite(psx_ram + STATE + 0xa0, 2, channels, dst) != channels) exit(39);
            }
        }
    }
    if (fgetc(src) != EOF || !feof(src) || fclose(src) || ferror(dst) || fclose(dst)) exit(40);
    exit(0);
}

void psx_game_init(psx_cpu *cpu) {
    original_init(cpu);
    psx_game_frame_hook = sweep;
}
