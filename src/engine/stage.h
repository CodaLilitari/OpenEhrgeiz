/* US Versus stage selection, spawn points and collision surfaces.
 * Copyright 2026 Andrei Kiralv. See docs/native-versus.md and NOTICE. */
#ifndef EHR_STAGE_H
#define EHR_STAGE_H

#include "contact.h"

enum ehr_stage_id {
    EHR_DOME, EHR_ROOF, EHR_AIRSHIP, EHR_HONG_KONG, EHR_TRAIN, EHR_COLOSSEUM,
    EHR_DIG_SITE, EHR_SHELTER, EHR_ELEVATOR, EHR_UNDERGROUND, EHR_COMPUTER,
    EHR_STAGES
};

enum { EHR_PLANES = 40, EHR_RADIUS = 512 };

/* A rectangular floor, a triangular floor or a bounded vertical wall.
 * Wall normals face into the playable area and have 12 fractional bits. */
typedef struct ehr_plane {
    ehr_vec center, normal;
    int extent, half_height, distance;
    int type, flags;
    ehr_vec corner[3];
} ehr_plane;

typedef struct ehr_stage {
    unsigned index, record, backdrop, count;
    int angle, pitch;
    ehr_vec spawn[2];
    int yaw[2], spawn_y[2];
    ehr_plane plane[EHR_PLANES];
} ehr_stage;

const char *ehr_stage_name(unsigned index);
int ehr_stage_read(const ehr_catalog *assets, ehr_bytes data, unsigned index, ehr_stage *out);
int ehr_stage_floor(const ehr_stage *stage, int x, int z, int height, int fallback);
ehr_vec ehr_stage_shot(const ehr_stage *stage, ehr_vec at, int radius, int *outside);
ehr_vec ehr_stage_ball(const ehr_stage *stage, ehr_vec at, int radius);
ehr_vec ehr_stage_clip(const ehr_stage *stage, ehr_vec pelvis, int bottom, int top, int *wall);
#endif
