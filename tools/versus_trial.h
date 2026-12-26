/* Numeric outputs for one player at one input tick. See docs/native-versus.md.
 * Neither executable reads the other's results. Copyright 2026 Andrei Kiralv. */
#ifndef EHR_VERSUS_TRIAL_H
#define EHR_VERSUS_TRIAL_H
#include <stdint.h>

enum { TRIAL_START = 1421 };
typedef struct versus_trial {
    int32_t clip, time, origin[3], yaw, aim, next[2], pelvis[3], heading;
    int32_t life, trail, separation[2], target[18], angles[51];
    int32_t look_z, look_y, twist;
} versus_trial;
_Static_assert(sizeof(versus_trial) == 89*4, "unexpected trial layout");
#endif
