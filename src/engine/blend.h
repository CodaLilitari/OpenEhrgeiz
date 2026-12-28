/* Combat motion transitions. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_BLEND_H
#define EHR_BLEND_H

#include "rig.h"

typedef struct ehr_transition {
    ehr_vec initial[6], step[6];
    int16_t rotation[EHR_ROTATIONS];
    unsigned duration;
    unsigned char point_time[6];
} ehr_transition;

/* Shortest equivalent Euler rotation from b to a, in 4096ths of a turn. */
void ehr_rotation_delta(const int16_t *a, const int16_t *b, int delta[3]);

/* In a bout, a transition may hold an ankle in place. Use point 0 for
 * the pelvis, 1 or 2 for an ankle, or -1 to blend in world space.
 * Durations include the destination tick and range from 1 to 16. */
int ehr_blend_begin(const ehr_targets *from, const ehr_targets *to, unsigned duration,
                    int anchor, ehr_transition *out);
void ehr_blend_hinges(const ehr_targets *from, const ehr_targets *to, ehr_transition *out);
void ehr_blend_paw(const ehr_targets *from, const ehr_targets *to, ehr_vec delta,
                   ehr_actor *actor, ehr_transition *out);
void ehr_recover_quadruped(const ehr_sample *end, const ehr_sample *idle, unsigned ticks_left,
                            unsigned duration, ehr_sample *sample);
void ehr_blend_recover(const ehr_sample *end, const ehr_sample *idle, unsigned ticks_left,
                       unsigned duration, int anchor, ehr_sample *sample);

/* For the final seven ticks, ease the attack's local targets back toward
 * idle. Keep the attack's travel. This precedes ehr_rig_place. */
void ehr_recover(const ehr_sample *end, const ehr_sample *idle, unsigned ticks_left,
                 ehr_sample *sample);

/* Start once with the outgoing and first incoming world targets. Apply to
 * fresh targets at ticks 0, 1 and 2 of the new clip before ehr_rig_solve. */
int ehr_transition_begin(const ehr_targets *from, const ehr_targets *to, ehr_transition *out);
void ehr_transition_apply(const ehr_transition *change, unsigned tick, ehr_targets *targets);

#endif
