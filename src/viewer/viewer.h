/* Optional SDL front end. The engine and command-line renderer do not require SDL. */
#ifndef EHR_VIEWER_H
#define EHR_VIEWER_H

#include "scene.h"

typedef struct options {
    const char *disc, *shot;
    unsigned outfit, record, clip, tick, frames, width, scale;
    float yaw, pitch, zoom, speed;
    int sequence, binding, paused, hud, bones, orbit, check, stream;
} options;

int viewer_choose(viewer_disc **result, char **picked_path);
int viewer_window(viewer *v, const options *op);

#endif
