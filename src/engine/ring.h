/* Stage geometry and materials from a local ALLBIN. See NOTICE.
 * Copyright 2026 Andrei Kiralv. */
#ifndef EHR_RING_H
#define EHR_RING_H

#include "stage.h"

enum { EHR_RING_GROUPS = 18, EHR_RING_TRIANGLES = 768, EHR_RING_SIDE = 256, EHR_STANDS_W = 360, EHR_STANDS_H = 255 };

typedef struct ehr_ring_point {
    ehr_vec position;
    uint8_t u, v, red, green, blue, group;
} ehr_ring_point;

typedef struct ehr_surface {
    ehr_ring_point point[3];
    unsigned textured, blend, part;
    float depth_scale;
} ehr_surface;

typedef struct ehr_arena {
    uint16_t stands[EHR_STANDS_W*EHR_STANDS_H];
    uint16_t texture[EHR_RING_SIDE][EHR_RING_SIDE];
    unsigned width, height, count, record, stage;
    ehr_vec pivot[EHR_RING_GROUPS];
    ehr_surface face[EHR_RING_TRIANGLES];
} ehr_arena;

/* Geometry is loaded once per stage change. The object owns its data. */
int ehr_ring_open(const ehr_catalog *assets, const ehr_stage *stage, ehr_arena *out);

/* World-space position at a 60 Hz stage tick, including the lead-in. */
ehr_vec ehr_ring_at(const ehr_arena *ring, const ehr_ring_point *p, unsigned tick);
#endif
