/* Fighting ring from a local ALLBIN. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_RING_H
#define EHR_RING_H

#include "rig.h"

enum { EHR_RING_TRIANGLES = 768, EHR_RING_SIDE = 256, EHR_STANDS_W = 90, EHR_STANDS_H = 183 };

typedef struct ehr_ring_point {
    ehr_vec position;
    uint8_t u, v, red, green, blue;
} ehr_ring_point;

typedef struct ehr_surface {
    ehr_ring_point point[3];
    int textured, blend, near_side;
} ehr_surface;

typedef struct ehr_arena {
    uint16_t stands[EHR_STANDS_H][EHR_STANDS_W];
    uint16_t texture[EHR_RING_SIDE][EHR_RING_SIDE];
    unsigned count;
    ehr_surface face[EHR_RING_TRIANGLES];
} ehr_arena;

/* The fighting ring is stage record 336. The resulting object owns its data. */
int ehr_ring_open(const ehr_catalog *assets, ehr_arena *out);

#endif
