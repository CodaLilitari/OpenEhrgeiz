/* Independent playback state shared by the window and offscreen viewer. */
#ifndef EHR_VIEWER_PLAYER_H
#define EHR_VIEWER_PLAYER_H

#include "disc.h"
#include "engine/raster.h"

enum { KOJI = 308, SHARED = 293, PROFILE_BANDS = 64, SEQUENCE_TICKS = 120 };
typedef struct viewer {
    const viewer_disc *disc;
    ehr_costume costume;
    ehr_motion_bank bank;
    ehr_clip clip;
    ehr_targets sequence_pose[SEQUENCE_TICKS];
    int sequence, binding;
    unsigned outfit, record, index, tick;
    float yaw, pitch, zoom, speed;
    struct { float yaw, pitch, zoom; int orbit; } motion_camera;
    int paused, hud, bones, help, orbit, pad;
    double fraction;
    ehr_vec3 focus;
    float floor, distance, base_distance, half_height, radius[PROFILE_BANDS];
    ehr_skeleton skeleton;
    float xyz[EHR_VERTICES][3];
    ehr_pose pose;
} viewer;

typedef enum viewer_action {
    ACT_NONE, ACT_PAUSE, ACT_BACK, ACT_FORWARD, ACT_PREV, ACT_NEXT, ACT_PREV10, ACT_NEXT10,
    ACT_COSTUME, ACT_BANK, ACT_BONES, ACT_HUD, ACT_HELP, ACT_RESET, ACT_ORBIT,
    ACT_SLOWER, ACT_FASTER, ACT_START, ACT_IDLE, ACT_PUNCH, ACT_KICK, ACT_SEQUENCE, ACT_BIND
} viewer_action;

static inline unsigned viewer_length(const viewer *v) {
    return v->sequence ? SEQUENCE_TICKS : v->clip.ticks;
}

int viewer_init(viewer *v, const viewer_disc *disc, unsigned outfit, unsigned record, unsigned index);
int viewer_select(viewer *v, unsigned record, unsigned index);
int viewer_act(viewer *v, viewer_action action);
int viewer_pose(viewer *v);
void viewer_move(viewer *v, float degrees, float tilt, float magnify);
void viewer_advance(viewer *v, double seconds);

#endif
