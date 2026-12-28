/* Numeric outputs for one player at one input tick. See docs/native-versus.md.
 * Neither executable reads the other's results. Copyright 2026 Andrei Kiralv. */
#ifndef EHR_VERSUS_TRIAL_H
#define EHR_VERSUS_TRIAL_H
#include <stdint.h>

/* Kept separate to preserve the release fighter recordings. */
enum { TRIAL_SHOTS = 8 };
typedef struct trial_shots {
    uint32_t count;
    int32_t position[TRIAL_SHOTS][3];
} trial_shots;
_Static_assert(sizeof(trial_shots) == 100, "unexpected shot layout");

/* One sample for both players per tick in first-to-two wins. */
typedef struct trial_score {
    uint32_t clock, points[2], verdict, ready, result;
} trial_score;
_Static_assert(sizeof(trial_score) == 24, "unexpected score layout");

enum { TRIAL_BONES = 70 };
typedef struct trial_joint {
    int16_t axes[9], present;
    int32_t origin[3];
} trial_joint;
_Static_assert(sizeof(trial_joint) == 32, "unexpected joint layout");

typedef struct versus_trial {
    int32_t clip, time, origin[3], yaw, aim, next[2], pelvis[3], heading;
    /* Django has one XYZ target. The remaining 15 values are two
     * Euler triples, five hinges and four tail angles, in that order. */
    int32_t life, trail, separation[2], target[18], angles[51];
    int32_t look_z, look_y, twist, meter, equipped, transformed;
    trial_joint bone[TRIAL_BONES];
} versus_trial;
_Static_assert(sizeof(versus_trial) == 92*4 + TRIAL_BONES*32, "unexpected trial layout");
#endif
