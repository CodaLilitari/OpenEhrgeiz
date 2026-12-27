/* Shared 3D submission for captures and the interactive match.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_PICTURE_H
#define EHR_PICTURE_H

#include "engine/duel.h"
#include "engine/pose.h"
#include "engine/raster.h"
#include "engine/ring.h"

enum {
    MATCH_SCALE = 4, MATCH_TEX_WIDTH = EHR_ATLAS_WIDTH*MATCH_SCALE,
    MATCH_TEX_HEIGHT = EHR_ATLAS_HEIGHT*MATCH_SCALE,
    MATCH_FACES = 4*EHR_RING_TRIANGLES + 8*EHR_TRIANGLES + 1024
};

/* Sheets have a one-to-one mapping between disc coordinates and atlas
 * locations, even if adjacent HD patches have different resolutions. */
typedef struct match_sheet {
    uint32_t *pixels;
    unsigned width, height, scale, replacements;
} match_sheet;

typedef struct match_body {
    ehr_costume suit;
    ehr_topology seams[EHR_FORMS];
    int smooth[EHR_FORMS];
    match_sheet original, hd;
    ehr_vec3 preview; /* projected center, baseline and focal length */
} match_body;

typedef struct match_assets {
    ehr_arena ring;
    match_sheet stage, stands;
    match_body fighter[2];
} match_assets;

typedef struct match_vertex {
    float x, y, z, u, v;
    ehr_vec3 color;
} match_vertex;

typedef enum match_layer {
    MAT_STANDS, MAT_PLAIN, MAT_RING, MAT_LIGHT, MAT_DIM, MAT_SHADOW, MAT_P1, MAT_P2, MAT_RAIL, MAT_SPARK, MAT_TOTAL
} match_layer;

typedef struct match_frame {
    unsigned width, height, count;
    unsigned start[MAT_TOTAL+1];
    const match_sheet *surface[MAT_TOTAL];
    match_vertex point[3* MATCH_FACES];
    ehr_pose pose;
    float xyz[EHR_VERTICES][3];
    int filter, preview;
} match_frame;

typedef struct match_view {
    float x, y, z, pitch, yaw, distance, focal;
} match_view;

typedef struct match_style {
    int hd, lighting, smooth, filter, preview;
} match_style;

int match_ring_load(const ehr_catalog *assets, const ehr_stage *stage, match_assets *models);
int match_body_load(const ehr_catalog *assets, ehr_bytes data, unsigned record, match_body *p);
void match_body_free(match_body *p);
void match_assets_free(match_assets *models);
uint64_t match_tile_id(const match_body *p, unsigned index);
int match_replace(match_body *p, unsigned index, const uint32_t *argb, unsigned w, unsigned h);
int match_camera(match_view *view, const ehr_duel *d, int cut);
int match_preview(match_frame *frame, match_assets *models, const ehr_duel *duel);
int match_submit(match_frame *frame, const match_view *view, const match_assets *models,
                 const ehr_duel *duel, unsigned width, unsigned height, match_style style);
int match_draw(const match_frame *frame, ehr_target target);

#endif
