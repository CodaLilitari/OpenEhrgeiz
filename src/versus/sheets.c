/* Disc materials and HD replacements, all local. See docs/native-versus.md.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "picture.h"
#include <stdlib.h>
#include <string.h>

static uint32_t rgba(unsigned value) {
    if (!value) return 0;
    unsigned c = ((value&31) << 19) | ((value&992) << 6) | ((value&31744) >> 7);
    return 0xff000000u | c | ((c >> 5)&0x070707);
}

static int sheet(match_sheet *result, const uint16_t *pixels, unsigned w, unsigned h,
                 unsigned scale) {
    unsigned width = w*scale, height = h*scale;
    uint32_t *map = malloc(width*height*sizeof(*map));
    if (!map) return 0;
    for (unsigned y = 0; y < height; ++y)
        for (unsigned x = 0; x < width; ++x)
            map[y*width+x] = rgba(pixels[(y/scale)*w + x/scale]);
    *result = (match_sheet){map,width,height,scale,0};
    return 1;
}

void match_body_free(match_body *p) {
    if (!p) return;
    free(p->original.pixels);
    free(p->hd.pixels);
    *p = (match_body){0};
}

void match_assets_free(match_assets *models) {
    if (!models) return;
    match_body_free(models->fighter);
    match_body_free(models->fighter+1);
    free(models->stage.pixels);
    free(models->stands.pixels);
    models->stands = (match_sheet){0};
    models->stage = (match_sheet){0};
}

int match_ring_load(const ehr_catalog *assets, const ehr_stage *stage, match_assets *models) {
    if (!models || !ehr_ring_open(assets,stage,&models->ring)) return 0;
    free(models->stage.pixels);
    free(models->stands.pixels);
    models->stands = (match_sheet){0};
    models->stage = (match_sheet){0};
    return sheet(&models->stage,&models->ring.texture[0][0],EHR_RING_SIDE,EHR_RING_SIDE,1)
        && (!models->ring.width || sheet(&models->stands,models->ring.stands,
                                          models->ring.width,models->ring.height,1));
}

int match_body_load(const ehr_catalog *assets, ehr_bytes data, unsigned record, match_body *p) {
    if (!p) return 0;
    match_body_free(p);
    if (!ehr_costume_load(assets,data,record,&p->suit)) return 0;
    for (unsigned i = 0; i < p->suit.mesh.parts; ++i)
        p->smooth[i] = ehr_topology_open(p->suit.mesh.part+i,p->seams+i);
    return sheet(&p->original,&p->suit.atlas[0][0],EHR_ATLAS_WIDTH,EHR_ATLAS_HEIGHT,1);
}

/* FNV-1a over the same five-byte header and little-endian decoded pixels
 * as the Enhanced setup tool. The native path has no GPU or VRAM dependency. */
static uint64_t byte(uint64_t h, unsigned value) {
    return (h ^ (uint8_t)value)*UINT64_C(0x100000001b3);
}

uint64_t match_tile_id(const match_body *p, unsigned index) {
    if (!p || index >= p->suit.mesh.tiles) return 0;
    ehr_tile t = p->suit.mesh.tile[index];
    uint64_t hash = UINT64_C(0xcbf29ce484222325);
    hash = byte(byte(hash,t.w),t.w>>8);
    hash = byte(byte(hash,t.h),t.h>>8);
    hash = byte(hash,1);
    for (unsigned j = 0; j < t.h; ++j)
        for (unsigned k = 0; k < t.w; ++k) {
            unsigned v = p->suit.atlas[t.v+j][t.u+k];
            hash = byte(byte(hash,v),v>>8);
        }
    return hash;
}

int match_replace(match_body *p, unsigned index, const uint32_t *argb, unsigned w, unsigned h) {
    if (!p || index >= p->suit.mesh.tiles || !argb || !w || !h || w>4096 || h>4096) return 0;
    ehr_tile t = p->suit.mesh.tile[index];
    if (!t.w || !t.h || t.u+t.w>EHR_ATLAS_WIDTH || t.v+t.h>EHR_ATLAS_HEIGHT) return 0;
    if (!p->hd.pixels && !sheet(&p->hd,&p->suit.atlas[0][0],EHR_ATLAS_WIDTH,
                                EHR_ATLAS_HEIGHT,MATCH_SCALE)) return 0;
    unsigned width = t.w*MATCH_SCALE, height = t.h*MATCH_SCALE;
    for (unsigned y = 0; y < height; ++y) {
        uint32_t *dst = p->hd.pixels + (t.v*MATCH_SCALE+y)*MATCH_TEX_WIDTH + t.u*MATCH_SCALE;
        const uint32_t *src = argb + ((2*y+1)*h/(2*height))*w;
        for (unsigned x = 0; x < width; ++x) dst[x] = src[(2*x+1)*w/(2*width)];
    }
    ++p->hd.replacements;
    return 1;
}
