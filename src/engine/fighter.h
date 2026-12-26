/* DreamFactory combat models, decoded from local data. No runtime dependencies.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_FIGHTER_H
#define EHR_FIGHTER_H

#include <stddef.h>
#include <stdint.h>

enum {
    EHR_PARTS = 6, EHR_VERTICES = 512, EHR_TRIANGLES = 1024, EHR_TILES = 32,
    EHR_LOOKS = 16, EHR_LOOK_BYTES = 1024 * 1024
};

typedef struct ehr_vertex {
    int16_t x, y, z;
    uint16_t sample, bone;
} ehr_vertex;

typedef struct ehr_face {
    uint16_t index[3], uv[3];
    int sign;
} ehr_face;

typedef struct ehr_part {
    unsigned id, vertices, triangles, samples;
    ehr_vertex vertex[EHR_VERTICES];
    ehr_face face[EHR_TRIANGLES];
    uint32_t solid[EHR_TRIANGLES]; /* ARGB or zero for a textured face */
} ehr_part;

typedef struct ehr_tile {
    uint16_t u, v, w, h;
} ehr_tile;

typedef struct ehr_fighter {
    unsigned record, character, parts, tiles;
    uint64_t outfit;
    ehr_tile tile[EHR_TILES];
    ehr_part part[EHR_PARTS];
} ehr_fighter;

/* Read one decompressed US combat body from the first ALLBIN pack member.
 * Failure leaves the caller-owned output unspecified. Allocate large outputs on the heap. */
int ehr_fighter_body(const uint8_t *model, size_t bytes, ehr_fighter *out);
/* Include solid primitives when there is no original pass underneath. */
int ehr_fighter_complete(const uint8_t *model, size_t bytes, ehr_fighter *out);

/* Read the one-time setup file. On success, return the number of models, or zero for
 * malformed data, unsupported records or insufficient capacity. */
unsigned ehr_fighter_pack(const uint8_t *data, size_t size, ehr_fighter *out, unsigned capacity);

#endif
