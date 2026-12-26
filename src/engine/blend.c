/* Transition rules observed in Koji's standing punch and kick.
 * Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "blend.h"
#include "numeric.h"
#include <stdlib.h>

/* The negative correction is in addition to rounding the shift down. */
static int step(int delta, unsigned shift) {
    return (int)ehr_down(delta, shift) - (delta < 0);
}

static int wrap(int a) { return (int)((unsigned)(a + 2048) & 4095) - 2048; }

/* Two sets of Euler angles can describe the same orientation. Select the
 * representation that moves least, then divide each shortest arc. */
static void rotation(const int16_t *a, const int16_t *b, unsigned shift, int16_t *out) {
    int direct[3], alternate[3], cost = 0;
    for (unsigned i = 0; i < 3; ++i) {
        direct[i] = wrap(a[i] - b[i]);
        alternate[i] = wrap(2048 + (i == 1 ? -a[i] : a[i]) - b[i]);
        cost += abs(direct[i]) - abs(alternate[i]);
    }
    for (unsigned i = 0; i < 3; ++i)
        out[i] = (int16_t)step(cost > 0 ? alternate[i] : direct[i], shift);
}

void ehr_recover(const ehr_sample *end, const ehr_sample *idle, unsigned ticks_left,
                 ehr_sample *sample) {
    if (!end || !idle || !sample || !ticks_left || ticks_left >= 8) return;
    int factor = 8 - (int)ticks_left;
    for (unsigned i = 0; i < 18; ++i) {
        int delta = idle->channel[i] - end->channel[i];
        if (i % 3 != 1) delta -= idle->channel[i%3] - end->channel[i%3];
        sample->channel[i] = ehr_s16(sample->channel[i] + factor*step(delta, 3));
    }
    /* The base orientation stays with the moving actor. */
    for (unsigned i = 21; i < EHR_CHANNELS; i += 3) {
        int16_t angle[3];
        rotation(idle->channel + i, end->channel + i, 3, angle);
        for (unsigned j = 0; j < 3; ++j)
            sample->channel[i+j] = ehr_s16(sample->channel[i+j] + factor*angle[j]);
    }
}

static int valid(ehr_vec v) {
    return v.x >= -1000000 && v.x <= 1000000 && v.y >= -1000000 &&
           v.y <= 1000000 && v.z >= -1000000 && v.z <= 1000000;
}

int ehr_transition_begin(const ehr_targets *from, const ehr_targets *to, ehr_transition *out) {
    if (!from || !to || !out) return 0;
    for (unsigned i = 0; i < 6; ++i) {
        ehr_vec a = from->point[i], b = to->point[i];
        if (!valid(a) || !valid(b)) return 0;
        ehr_vec d = {step(a.x - b.x, 2), step(a.y - b.y, 2), step(a.z - b.z, 2)};
        out->step[i] = d;
        out->initial[i] = (ehr_vec){a.x - d.x, a.y - d.y, a.z - d.z};
    }
    for (unsigned i = 0; i < EHR_CHANNELS - 18; i += 3)
        rotation(from->rotation + i, to->rotation + i, 2, out->rotation + i);
    return 1;
}

void ehr_transition_apply(const ehr_transition *change, unsigned tick, ehr_targets *targets) {
    if (!change || !targets || tick >= 3) return;
    int factor = 3 - (int)tick;
    for (unsigned i = 0; i < 6; ++i) {
        ehr_vec p = targets->point[i], d = change->step[i];
        targets->point[i] = tick ? (ehr_vec){p.x + factor*d.x, p.y + factor*d.y, p.z + factor*d.z}
                                 : change->initial[i];
    }
    for (unsigned i = 0; i < EHR_CHANNELS - 18; ++i)
        targets->rotation[i] = ehr_s16(targets->rotation[i] + factor*change->rotation[i]);
}
