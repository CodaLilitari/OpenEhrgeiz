/* The offscreen and interactive viewers draw into the same CPU buffer. */
#ifndef EHR_VIEWER_SCENE_H
#define EHR_VIEWER_SCENE_H
#include "player.h"

typedef struct scene {
    ehr_target target;
    uint32_t *background, *pixels;
    unsigned width, height, scale;
    float floor, distance, pitch, zoom;
} scene;

int scene_create(scene *s, unsigned width, unsigned height, unsigned scale);
void scene_free(scene *s);
int scene_draw(scene *s, viewer *v);

#endif
