/* CPU triangle drawing for the independent fighter path. See NOTICE. */
#ifndef EHR_RASTER_H
#define EHR_RASTER_H

#include "combat.h"
#include "pose.h"

typedef struct ehr_target {
    unsigned width, height;
    uint32_t *color; /* ARGB8888, one word per pixel */
    float *depth;    /* reciprocal depth. Clear to 0 before the first draw */
} ehr_target;

/* Supply camera XYZ and pixel-space XY for each vertex. This path accepts
 * the fully visible actor produced by the orbit camera (all depths positive).
 * The return value counts triangles submitted, including hidden surfaces. */
unsigned ehr_raster(const ehr_costume *body, ehr_pose *pose, ehr_target dst, int lighting);

#endif
