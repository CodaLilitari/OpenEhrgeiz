/* Local test protocol for a single US EZ00.EXE bout. No runtime headers or
 * player files enter the native program. See docs/native-fighter.md. */
#ifndef EHR_FIGHTER_TRIAL_H
#define EHR_FIGHTER_TRIAL_H

#include <stdint.h>

enum { FIRST_FRAME = 1559, LAST_FRAME = 1649, TRIAL_CAPACITY = 4096 };
typedef struct trial_vertex {
    int32_t local[3];
    float camera[3];
} trial_vertex;

typedef struct trial_frame {
    int32_t frame, clip, tick, before[3], after[3];
    int32_t yaw, look_z, look_y, twist, locked;
    int32_t camera[9], offset[3];
    uint32_t count;
} trial_frame;
#endif
