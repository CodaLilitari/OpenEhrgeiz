/* Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "player.h"
#include "engine/blend.h"
#include <math.h>
#include <string.h>

/* For each height band keep the largest horizontal reach of any vertex.
 * Fit the worst azimuth of that cylinder against all four camera planes.
 * This avoids clipping at three-quarter views without zooming every tick. */
static void frame_clip(viewer *v) {
    float s = sinf(v->pitch*.01745329252f), c = cosf(v->pitch*.01745329252f);
    float top = 1.93f/(.492f - .08f), bottom = 1.93f/(.894f - .492f);
    float side = 1.93f/(8.f/9 - .06f);
    float distance = v->base_distance;
    for (unsigned i = 0; i < PROFILE_BANDS; ++i) {
        float radius = v->radius[i];
        if (!radius) continue;
        float low = (2.f*i/PROFILE_BANDS - 1)*v->half_height;
        float high = low + 2*v->half_height/PROFILE_BANDS;
        distance = fmaxf(distance, (s + top*c)*high + fabsf(c - top*s)*radius);
        distance = fmaxf(distance, (s - bottom*c)*low + fabsf(c + bottom*s)*radius);
        distance = fmaxf(distance, s*(s < 0 ? low : high) + hypotf(c, side)*radius);
    }
    v->distance = distance;
}

static void reset(viewer *v) {
    v->yaw = v->binding ? 90 : 24;
    v->pitch = 9;
    v->zoom = 1;
    v->orbit = 0;
    frame_clip(v);
}

void viewer_move(viewer *v, float degrees, float tilt, float magnify) {
    v->yaw = fmodf(v->yaw + degrees, 360.f);
    v->pitch = fmaxf(-18, fminf(70, v->pitch + tilt));
    v->zoom = fmaxf(.5f, fminf(3, v->zoom*magnify));
    frame_clip(v);
}

/* Preview three retail clips as one continuous move. Follow the net
 * horizontal travel of each move at a constant speed. This is a viewing
 * choice, independent of match physics and the opponent. Cache only placed
 * targets, so random access and live playback run the same bone solver. */
static int sequence(viewer *v) {
    const unsigned ids[] = {0, 1, 4}, lengths[] = {30, 40, 50};
    ehr_motion_bank bank;
    ehr_sample idle;
    if (!ehr_motion_open(&v->disc->assets, KOJI, &bank)) return 0;
    unsigned start = 0;
    for (unsigned n = 0; n < 3; ++n) {
        ehr_clip clip;
        ehr_sample first, last, end;
        if (!ehr_motion_decode(&v->disc->tables, &bank, ids[n], &clip) ||
            !ehr_motion_sample(&clip, 0, &first) ||
            !ehr_motion_sample(&clip, lengths[n] - 1, &last) ||
            !ehr_motion_sample(&clip, clip.ticks - 1, &end)) return 0;
        if (!n) idle = first;
        for (unsigned tick = 0; tick < lengths[n]; ++tick) {
            ehr_sample sample;
            if (!ehr_motion_sample(&clip, tick, &sample)) return 0;
            if (n) ehr_recover(&end, &idle, clip.ticks - tick, &sample);
            int t = (int)tick, span = (int)lengths[n] - 1;
            int x = first.channel[0] + (last.channel[0] - first.channel[0])*t/span;
            int z = first.channel[2] + (last.channel[2] - first.channel[2])*t/span;
            ehr_actor actor = {.origin = {z, 0, -x}, .yaw = 3072};
            if (!ehr_rig_place(&sample, &actor, &v->sequence_pose[start++])) return 0;
        }
    }
    start = 0;
    for (unsigned n = 0; n < 3; ++n) {
        ehr_transition transition;
        unsigned previous = start ? start - 1 : SEQUENCE_TICKS - 1;
        if (!ehr_transition_begin(v->sequence_pose + previous, v->sequence_pose + start, &transition))
            return 0;
        for (unsigned t = 0; t < 3; ++t)
            ehr_transition_apply(&transition, t, &v->sequence_pose[start + t]);
        start += lengths[n];
    }
    return 1;
}

int viewer_pose(viewer *v) {
    if (v->tick >= viewer_length(v)) return 0;
    ehr_actor actor = {.yaw = 3072};
    if (v->binding) {
        if (!ehr_rig_reference(&v->costume.rig, &v->skeleton)) return 0;
        /* Place the lowest transformed vertex on the viewing floor. */
        const ehr_part *part = v->costume.mesh.part;
        if (!ehr_rig_vertices(&v->costume.rig, &v->skeleton, part, NULL, (ehr_vec){0},
                              v->xyz, EHR_VERTICES)) return 0;
        float bottom = v->xyz[0][1];
        for (unsigned i = 1; i < part->vertices; ++i) bottom = fminf(bottom, v->xyz[i][1]);
        for (unsigned i = 0; i < EHR_BONES; ++i)
            if (v->costume.rig.used[i]) v->skeleton.bone[i].origin.y -= (int)floorf(bottom);
    } else if (v->sequence) {
        actor.aim = EHR_FREE;
        if (!ehr_rig_solve(&v->costume.rig, &v->sequence_pose[v->tick], &actor, &v->skeleton)) return 0;
    } else {
        ehr_sample sample;
        if (!ehr_motion_sample(&v->clip, v->tick, &sample) ||
            !ehr_rig_pose(&v->costume.rig, &sample, &actor, &v->skeleton)) return 0;
    }
    return ehr_rig_vertices(&v->costume.rig, &v->skeleton, v->costume.mesh.part, NULL,
                            (ehr_vec){0}, v->xyz, EHR_VERTICES);
}

/* Use a single framing for the complete motion so jumps and horizontal
 * travel are visible. Changing the clip or outfit refits, scrubbing does not. */
static int fit(viewer *v) {
    float lo[] = {1e9f,1e9f,1e9f}, hi[] = {-1e9f,-1e9f,-1e9f};
    unsigned saved = v->tick, length = v->binding ? 1 : viewer_length(v);
    for (v->tick = 0; v->tick < length; ++v->tick) {
        if (!viewer_pose(v)) return 0;
        for (unsigned i = 0; i < v->costume.mesh.part->vertices; ++i)
            for (unsigned j = 0; j < 3; ++j) {
                float p = v->xyz[i][j];
                if (p < lo[j]) lo[j] = p;
                if (p > hi[j]) hi[j] = p;
            }
    }
    v->tick = saved;
    v->floor = fminf(0, fmaxf(-30, lo[1]));
    v->focus = (ehr_vec3){(lo[0] + hi[0])/2, (lo[1] + hi[1])/2, (lo[2] + hi[2])/2};
    float span = fmaxf(hi[1] - lo[1], 1550.f);
    float reach = hypotf(hi[0] - lo[0], hi[2] - lo[2]);
    v->base_distance = fmaxf(2.65f*span, 1.73f*reach);
    v->half_height = fmaxf(1, (hi[1] - lo[1])*.5f);
    memset(v->radius, 0, sizeof v->radius);
    for (v->tick = 0; v->tick < length; ++v->tick) {
        if (!viewer_pose(v)) return 0;
        for (unsigned i = 0; i < v->costume.mesh.part->vertices; ++i) {
            float *p = v->xyz[i];
            unsigned band = (unsigned)fmaxf(0, (p[1] - lo[1])*PROFILE_BANDS/(2*v->half_height));
            if (band >= PROFILE_BANDS) band = PROFILE_BANDS - 1;
            float x = p[0] - v->focus.x, z = p[2] - v->focus.z;
            float squared = x*x + z*z;
            if (squared > v->radius[band]) v->radius[band] = squared;
        }
    }
    for (unsigned i = 0; i < PROFILE_BANDS; ++i) v->radius[i] = sqrtf(v->radius[i]);
    frame_clip(v);
    v->tick = saved;
    return viewer_pose(v);
}

/* Bind view has its own framing. Always return to the saved motion camera,
 * including when a shortcut switches straight from the rig to another clip. */
static void leave_bind(viewer *v) {
    if (!v->binding) return;
    v->binding = 0;
    v->yaw = v->motion_camera.yaw;
    v->pitch = v->motion_camera.pitch;
    v->zoom = v->motion_camera.zoom;
    v->orbit = v->motion_camera.orbit;
}

int viewer_select(viewer *v, unsigned record, unsigned index) {
    ehr_motion_bank bank;
    ehr_clip clip;
    if ((record != KOJI && record != SHARED) || !ehr_motion_open(&v->disc->assets, record, &bank) ||
        !ehr_motion_decode(&v->disc->tables, &bank, index, &clip) || (clip.flags & 7) != 3)
        return 0;
    leave_bind(v);
    v->sequence = 0;
    v->bank = bank;
    v->clip = clip;
    v->record = record;
    v->index = index;
    v->fraction = v->tick = 0;
    return fit(v);
}

int viewer_init(viewer *v, const viewer_disc *disc, unsigned outfit, unsigned record, unsigned index) {
    memset(v, 0, sizeof *v);
    v->disc = disc;
    v->outfit = outfit;
    v->speed = 1;
    v->hud = 1;
    reset(v);
    return viewer_costume(disc, outfit, &v->costume) && viewer_select(v, record, index);
}

void viewer_advance(viewer *v, double seconds) {
    if (!(seconds > 0 && seconds < 60)) return;
    if (v->orbit && !v->help) viewer_move(v, (float)(seconds*27), 0, 1);
    if (v->paused || v->help || v->binding) return;
    v->fraction += seconds*60*v->speed;
    unsigned ticks = (unsigned)(v->fraction + 1e-9);
    v->fraction -= ticks;
    v->tick = (v->tick + ticks) % viewer_length(v);
}

static int next_clip(viewer *v, int step) {
    unsigned count = v->bank.count;
    unsigned dir = step < 0 ? count - 1 : 1;
    unsigned index = (v->index + (unsigned)((int)count + step)) % count;
    /* Some shared entries use a different target layout. Leave their
     * original indices intact rather than re-numbering the rest of the bank. */
    for (unsigned n = 0; n < count; ++n, index = (index + dir) % count)
        if (viewer_select(v, v->record, index)) return 1;
    return 0;
}

int viewer_act(viewer *v, viewer_action action) {
    if (v->help && action != ACT_HELP) return 1;
    if (v->binding && (action == ACT_PAUSE || action == ACT_START || action == ACT_BACK ||
                       action == ACT_FORWARD)) {
        leave_bind(v);
        if (!fit(v)) return 0;
        if (action == ACT_PAUSE) {
            v->paused = 0;
            return 1;
        }
    }
    switch (action) {
    case ACT_PAUSE: v->paused ^= 1; break;
    case ACT_PREV: return next_clip(v, -1);
    case ACT_NEXT: return next_clip(v, 1);
    case ACT_PREV10: return next_clip(v, -10);
    case ACT_NEXT10: return next_clip(v, 10);
    case ACT_START: case ACT_BACK: case ACT_FORWARD:
        v->paused = 1;
        v->fraction = 0;
        if (action == ACT_START) v->tick = 0;
        else v->tick = (v->tick + (action == ACT_BACK ? viewer_length(v) - 1 : 1)) % viewer_length(v);
        break;
    case ACT_COSTUME:
        v->outfit = 3 - v->outfit;
        return viewer_costume(v->disc, v->outfit, &v->costume) && fit(v);
    case ACT_BANK: return viewer_select(v, v->record == KOJI ? SHARED : KOJI, 0);
    case ACT_BIND:
        if (v->binding) {
            leave_bind(v);
        } else {
            v->motion_camera.yaw = v->yaw;
            v->motion_camera.pitch = v->pitch;
            v->motion_camera.zoom = v->zoom;
            v->motion_camera.orbit = v->orbit;
            v->binding = 1;
            reset(v);
        }
        return fit(v);
    case ACT_SEQUENCE:
        if (!v->sequence && !sequence(v)) return 0;
        v->sequence = v->binding || !v->sequence;
        leave_bind(v);
        v->fraction = v->tick = 0;
        return fit(v);
    case ACT_IDLE: return viewer_select(v, KOJI, 0);
    case ACT_PUNCH: return viewer_select(v, KOJI, 1);
    case ACT_KICK: return viewer_select(v, KOJI, 4);
    case ACT_BONES: v->bones ^= 1; break;
    case ACT_HUD: v->hud ^= 1; break;
    case ACT_HELP: v->help ^= 1; break;
    case ACT_ORBIT: v->orbit ^= 1; break;
    case ACT_RESET: reset(v); break;
    case ACT_FASTER: v->speed = fminf(2, v->speed*2); break;
    case ACT_SLOWER: v->speed = fmaxf(.125f, v->speed/2); break;
    case ACT_NONE: break;
    }
    return 1;
}
