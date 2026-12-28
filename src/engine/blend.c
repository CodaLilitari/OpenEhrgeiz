/* World target interpolation and local recovery in combat.
 * Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "blend.h"
#include "numeric.h"
#include <stdlib.h>

/* The game approximates division by the duration with two arithmetic
 * shifts. Rounding them separately matters even for powers of two. */
static int step(int delta, unsigned duration) {
    static const unsigned char shifts[16][2] = {
        {0,31}, {1,31}, {2,3}, {2,31}, {3,4}, {3,5}, {3,6}, {3,31},
        {4,5}, {4,5}, {4,6}, {4,6}, {4,6}, {4,7}, {4,8}, {4,31}
    };
    const unsigned char *s = shifts[duration - 1];
    return (int)(ehr_down(delta, s[0]) + ehr_down(delta, s[1]));
}

static int wrap(int a) { return (int)((unsigned)(a + 2048) & 4095) - 2048; }

void ehr_rotation_delta(const int16_t *a, const int16_t *b, int delta[3]) {
    int direct[3], alternate[3], cost = 0;
    for (unsigned i = 0; i < 3; ++i) {
        direct[i] = wrap(a[i] - b[i]);
        alternate[i] = wrap(2048 + (i == 1 ? -a[i] : a[i]) - b[i]);
        cost += abs(direct[i]) - abs(alternate[i]);
    }
    for (unsigned i = 0; i < 3; ++i)
        delta[i] = cost > 0 ? alternate[i] : direct[i];
}

/* Two sets of Euler angles can describe the same orientation. Select the
 * representation that moves least, then divide each shortest arc. */
static void rotation(const int16_t *a, const int16_t *b, unsigned duration, unsigned joint,
                     int16_t *out) {
    /* When a foot changes stance, turning it more than a quarter revolution
     * around the middle axis would take the ankle through the floor. */
    if ((joint == 3 || joint == 5) && abs(ehr_s16(a[1] - b[1])) > 1024) {
        out[0] = out[1] = out[2] = 0;
        return;
    }
    int delta[3];
    ehr_rotation_delta(a,b,delta);
    for (unsigned i = 0; i < 3; ++i)
        out[i] = (int16_t)step(delta[i], duration);
}

void ehr_recover(const ehr_sample *end, const ehr_sample *idle, unsigned ticks_left,
                 ehr_sample *sample) {
    ehr_blend_recover(end, idle, ticks_left, 8, 0, sample);
}

void ehr_blend_recover(const ehr_sample *end, const ehr_sample *idle, unsigned ticks_left,
                       unsigned duration, int anchor, ehr_sample *sample) {
    if (!end || !idle || !sample || !ticks_left || ticks_left >= duration ||
        duration > 16 || anchor < -1 || anchor >= 6) return;
    int factor = (int)(duration - ticks_left);
    for (unsigned i = 0; i < 18; ++i) {
        int delta = idle->channel[i] - end->channel[i];
        if (anchor >= 0 && i % 3 != 1) {
            unsigned j = (unsigned)anchor*3 + i%3;
            delta -= idle->channel[j] - end->channel[j];
        }
        sample->channel[i] = ehr_s16(sample->channel[i] + factor*step(delta, duration));
    }
    /* The base orientation stays with the moving actor. */
    for (unsigned i = 21; i < EHR_CHANNELS; i += 3) {
        int16_t angle[3];
        rotation(idle->channel + i, end->channel + i, duration, (i - 18)/3, angle);
        for (unsigned j = 0; j < 3; ++j)
            sample->channel[i+j] = ehr_s16(sample->channel[i+j] + factor*angle[j]);
    }
}

void ehr_recover_quadruped(const ehr_sample *end, const ehr_sample *idle, unsigned ticks_left,
                            unsigned duration, ehr_sample *sample) {
    if (!end || !idle || !sample || !ticks_left || ticks_left >= duration || duration > 16) return;
    int factor = (int)(duration-ticks_left);
    for (unsigned i = 6; i < 60; i += 3) {
        int16_t delta[3];
        rotation(idle->channel+i,end->channel+i,duration,(i-3)/3,delta);
        for (unsigned k = 0; k < 3; ++k)
            sample->channel[i+k] = ehr_s16(sample->channel[i+k] + factor*delta[k]);
    }
    for (unsigned i = 1; i < 65; i = i == 1 ? 60 : i+1) {
        int delta = idle->channel[i] - end->channel[i];
        sample->channel[i] = ehr_s16(sample->channel[i] + factor*step(delta,duration));
    }
}

static int valid(ehr_vec v) {
    return v.x >= -1000000 && v.x <= 1000000 && v.y >= -1000000 &&
           v.y <= 1000000 && v.z >= -1000000 && v.z <= 1000000;
}

int ehr_transition_begin(const ehr_targets *from, const ehr_targets *to, ehr_transition *out) {
    return ehr_blend_begin(from, to, 4, -1, out);
}

int ehr_blend_begin(const ehr_targets *from, const ehr_targets *to, unsigned duration,
                    int anchor, ehr_transition *out) {
    if (!from || !to || !out || !duration || duration > 16 || anchor < -1 || anchor >= 6) return 0;
    int x = 0, z = 0;
    if (anchor >= 0) {
        ehr_vec a = from->point[anchor], b = to->point[anchor];
        if (!valid(a) || !valid(b)) return 0;
        x = a.x - b.x;
        z = a.z - b.z;
    }
    out->duration = duration;
    for (unsigned i = 0; i < 6; ++i) {
        ehr_vec a = from->point[i], b = to->point[i];
        if (!valid(a) || !valid(b)) return 0;
        ehr_vec d = {step(a.x - b.x - x, duration), step(a.y - b.y, duration),
                     step(a.z - b.z - z, duration)};
        out->step[i] = d;
        out->point_time[i] = (unsigned char)duration;
        out->initial[i] = (ehr_vec){a.x - d.x, a.y - d.y, a.z - d.z};
    }
    out->rotation[0] = out->rotation[1] = out->rotation[2] = 0;
    for (unsigned i = 3; i < EHR_ROTATIONS; i += 3)
        rotation(from->rotation + i, to->rotation + i, duration, i/3, out->rotation + i);
    return 1;
}

/* The jaw and the knee/elbow hinges are scalar channels. The tail is
 * animated directly. Neither is a triple of Euler angles. */
void ehr_blend_hinges(const ehr_targets *from, const ehr_targets *to, ehr_transition *out) {
    if (!from || !to || !out || !out->duration || out->duration > 16) return;
    for (unsigned i = 57; i < 62; ++i)
        out->rotation[i] = ehr_s16(step(from->rotation[i]-to->rotation[i],out->duration));
    for (unsigned i = 62; i < EHR_ROTATIONS; ++i) out->rotation[i] = 0;
    out->step[0] = (ehr_vec){0};
}

/* US EZ00 0x8004a938 and 0x800481c0. Returning to stance from
 * a planted paw shifts the root on the entry tick. Only the remainder
 * after dividing the step moves the origin on subsequent ticks. */
void ehr_blend_paw(const ehr_targets *from, const ehr_targets *to, ehr_vec delta,
                   ehr_actor *actor, ehr_transition *out) {
    if (!from || !to || !actor || !out || !out->duration || out->duration > 16) return;
    int n = (int)out->duration;
    int x = ehr_s16(delta.x), z = ehr_s16(delta.z);
    int sx = step(x,n), sz = step(z,n);
    ehr_vec v = from->point[0];
    out->initial[0] = (ehr_vec){v.x+sx, v.y+step(v.y-to->point[0].y,n), v.z+sz};
    actor->origin.x += x-sx*n;
    actor->origin.z += z-sz*n;
}

void ehr_transition_apply(const ehr_transition *change, unsigned tick, ehr_targets *targets) {
    if (!change || !targets || change->duration > 16 || change->duration <= 1 ||
        tick >= 15) return;
    /* A planted target can keep its own sixteen-tick timer after
     * the shorter rotation blend ends, as on the side throw 5065. */
    for (unsigned i = 0; i < 6; ++i) {
        if (tick+1 >= change->point_time[i]) continue;
        int left = (int)(change->point_time[i]-1-tick);
        ehr_vec p = targets->point[i], d = change->step[i];
        targets->point[i] = tick ? (ehr_vec){p.x + left*d.x, p.y + left*d.y, p.z + left*d.z}
                                 : change->initial[i];
    }
    if (tick >= change->duration - 1) return;
    int factor = (int)(change->duration - 1 - tick);
    for (unsigned i = 0; i < EHR_ROTATIONS; ++i)
        targets->rotation[i] = ehr_s16(targets->rotation[i] + factor*change->rotation[i]);
}
