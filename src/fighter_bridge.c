/* Match rendered US EZ00 combat triangles to native poses. Only the queued hardware display
 * list changes. Neither guest memory nor game input, timing or hit detection is modified.
 * Copyright 2026 Andrei Kiralv. See docs/fighter-detail.md and NOTICE. */
#include "runtime.h"
#include "devices.h"
#include "presentation.h"
#include "engine/pose.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_POINTS = 8192, MAX_DRAWS = 8192, BUCKETS = 4096, MAX_PATCHES = 48 };

typedef struct projections {
    unsigned count;
    psx_projection point[MAX_POINTS];
} projections;

typedef struct match {
    unsigned next, page, score, character;
    uint64_t key[3];
    ehr_vec3 gain[3];
    ehr_xy screen[3], edge[3];
    psx_render_tile tile;
    const ehr_fighter *model;
    unsigned face, corner[3];
    int split, stable;
} match;

typedef struct fighters {
    unsigned count, current;
    int detail, smooth, trace;
    unsigned seen[2];
    ehr_fighter model[EHR_LOOKS];
    ehr_topology *cage[EHR_LOOKS];
    projections frame[2];
    unsigned head[BUCKETS];
    match draw[MAX_DRAWS];
    psx_render_patch patch[2][MAX_PATCHES];
    ehr_pose pose;
} fighters;

static fighters *cast;

static void project(const psx_projection *point) {
    projections *p = &cast->frame[cast->current];
    if (p->count < MAX_POINTS) p->point[p->count++] = *point;
}

static int same_vertex(const ehr_vertex *v, const psx_projection *p) {
    return v->x == p->local[0] && v->y == p->local[1] && v->z == p->local[2];
}

static uint64_t key(int x, int y, uint16_t uv) {
    return (uint64_t)(uint16_t)x << 32 | (uint32_t)(uint16_t)y << 16 | uv;
}

static unsigned bucket(const uint64_t *v) {
    /* Draw order and source order can differ. Hash an unordered triple, then
     * verify all three screen positions AND texture coordinates one to one. */
    uint64_t s = v[0] + v[1] + v[2];
    s ^= s >> 27;
    s *= 0x9e3779b97f4a7c15ULL;
    return (unsigned)(s >> 52);
}

static int order(const uint64_t face[3], const uint64_t draw[3], unsigned result[3]) {
    unsigned used = 0;
    for (unsigned i = 0; i < 3; ++i) {
        unsigned k = 0;
        while (k < 3 && ((used & (1u << k)) || face[k] != draw[i])) ++k;
        if (k == 3) return 0;
        result[i] = k;
        used |= 1u << k;
    }
    return 1;
}

static psx_render_tile bounds(const ehr_fighter *model, const ehr_face *f) {
    /* A single image may have been uploaded in several strips. The GPU renderer
     * independently verifies the whole image against its actual VRAM hash. */
    for (unsigned t = 0; t < model->tiles; ++t) {
        ehr_tile tile = model->tile[t];
        int inside = 1, left = 0, top = 0;
        for (unsigned i = 0; i < 3; ++i) {
            int x = (f->uv[i] & 255) - tile.u, y = (f->uv[i] >> 8) - tile.v;
            if (x < 0 || y < 0 || x > tile.w || y > tile.h) inside = 0;
            left |= x < tile.w;
            top |= y < tile.h;
        }
        if (inside && left && top) return (psx_render_tile){tile.u, tile.v, tile.w, tile.h};
    }
    return (psx_render_tile){0};
}

static void map_part(const ehr_fighter *m, const ehr_part *p, const psx_projection *points,
                     const ehr_topology *cage, unsigned score, unsigned sides) {
    ehr_pose *pose = &cast->pose;
    int stable = cast->smooth;
    for (unsigned i = 0; i < p->vertices; ++i) {
        const psx_projection *s = points + p->vertex[i].sample;
        pose->camera[i] = (ehr_vec3){s->camera[0], s->camera[1], s->camera[2]};
        /* Center the half-pixel jitter around the integer coordinates. Avoid
         * moving saturated screens or extrapolating across the near plane. */
        if (s->screen_x < s->x || s->screen_x > s->x+1 ||
            s->screen_y < s->y || s->screen_y > s->y+1 || s->camera[2] <= s->lens_y*.5f) stable = 0;
        pose->screen[i] = (ehr_xy){s->screen_x-.5f, s->screen_y-.5f};
    }
    if (cast->detail) ehr_normals(p, pose);
    int split = stable && cage && ehr_round_joints(p, cage, pose, (ehr_xy){points->lens_x, points->lens_y});
    for (unsigned i = 0; i < p->triangles; ++i) {
        const ehr_face *f = &p->face[i];
        uint64_t v[3];
        for (unsigned k = 0; k < 3; ++k) {
            const psx_projection *s = points + p->vertex[f->index[k]].sample;
            v[k] = key(s->x, s->y, f->uv[k]);
        }
        for (unsigned it = cast->head[bucket(v)]; it; it = cast->draw[it-1].next) {
            match *d = &cast->draw[it-1];
            unsigned ix[3];
            if (d->score >= score || !(sides & (1u << d->page)) || !order(v, d->key, ix)) continue;
            d->score = score;
            d->character = m->character;
            d->split = split;
            d->model = m;
            d->face = i;
            memcpy(d->corner, ix, sizeof ix);
            d->stable = stable;
            d->tile = bounds(m, f);
            for (unsigned j = 0; j < 3; ++j) {
                unsigned k = ix[j], vertex = f->index[k];
                if (cast->detail) d->gain[j] = ehr_light(p, pose, i, vertex, m->character);
                d->screen[j] = split ? pose->refined[vertex] : pose->screen[vertex];
                if (split) d->edge[j] = pose->middle[cage->links[i][k]];
            }
        }
    }
}

/* An outfit can share the same mesh and UVs with another one. Match its
 * first tile before accepting a pose. P2 uses the upper half of CLUT 0x7800,
 * so undo the index offset. Colors themselves can animate during a hit. */
static uint64_t outfit(unsigned side, ehr_tile tile) {
    uint64_t h = 14695981039346656037ULL;
    unsigned x0 = (11 + side)*64 + tile.u/2;
    for (unsigned y = 0; y < tile.h; ++y)
        for (unsigned x = 0; x < tile.w/2; ++x) {
            uint16_t pair = psx_gpu_peek_vram(x0+x, tile.v+y) ^ (side ? 0x8080u : 0u);
            h = (h ^ (pair & 255u)) * 1099511628211ULL;
            h = (h ^ (pair >> 8)) * 1099511628211ULL;
        }
    return h;
}

static void recognize(const projections *src) {
    /* Coordinates of hair and other deforming points need not match the static
     * record. Require a clear majority across a complete transform stream. */
    for (unsigned r = 0; r < cast->count; ++r) {
        const ehr_fighter *m = &cast->model[r];
        unsigned sides = 0;
        for (unsigned s = 0; s < 2; ++s)
            if (m->outfit == outfit(s, m->tile[0])) sides |= 1u << s;
        if (!sides) continue;
        for (unsigned j = 0; j < m->parts; ++j) {
            const ehr_part *p = &m->part[j];
            const ehr_vertex *v = p->vertex;
            if (p->vertices < 7 || p->samples > src->count) continue;
            for (unsigned i = 0; i <= src->count - p->samples; ++i) {
                const psx_projection *a = src->point + i;
                if (!same_vertex(v, a) && !same_vertex(v+3, a+v[3].sample) &&
                    !same_vertex(v+6, a+v[6].sample)) continue;
                unsigned misses = 0;
                for (unsigned k = 0; k < p->vertices; ++k)
                    if (!same_vertex(v+k, a+v[k].sample) && ++misses > p->vertices/3) break;
                if (misses <= p->vertices/3)
                    map_part(m, p, a, cast->cage[r], p->vertices - misses, sides);
            }
        }
    }
}

static uint8_t channel(float v) {
    return v <= 0 ? 0 : v >= 255 ? 255 : (uint8_t)(v+.5f);
}

/* A console quad is culled as one primitive, even if only one half turns
 * away from the camera. A folded knee can then show a hole between visible
 * faces. Recover only front-facing joint facets with all three positions
 * already on screen and a drawn neighbor along at least one welded edge.
 * Never extrapolate to hidden vertices or modify a guest primitive. */
static unsigned close_joints(unsigned side, psx_render_vertex *v, psx_render_edit *edits, unsigned count) {
    const ehr_fighter *m = NULL;
    const ehr_topology *cage = NULL;
    const psx_render_vertex *corner[EHR_VERTICES] = {0};
    unsigned drawn[EHR_TRIANGLES] = {0}, neighbor[EHR_EDGES] = {0}, opposite[EHR_EDGES];
    for (unsigned i = 0; i < count; ++i) {
        const match *d = &cast->draw[i];
        if (!edits[i].split || d->page != side) continue;
        if (!m) {
            m = d->model;
            cage = cast->cage[m - cast->model];
        }
        if (m != d->model || !cage || drawn[d->face]) return 0;
        drawn[d->face] = 1;
        const ehr_face *f = m->part->face + d->face;
        for (unsigned k = 0; k < 3; ++k) {
            unsigned j = d->corner[k], edge = cage->links[d->face][j];
            neighbor[edge] = i+1;
            opposite[edge] = k;
            corner[cage->ring[f->index[j]].weld] = v + 3*i+k;
        }
    }
    if (!m) return 0;
    unsigned added = 0;
    for (unsigned i = 0; i < m->part->triangles && added < MAX_PATCHES; ++i) {
        if (drawn[i]) continue;
        const ehr_face *f = m->part->face + i;
        psx_render_patch *patch = &cast->patch[side][added];
        const unsigned *link = cage->links[i];
        unsigned host = 0, k = 0;
        for (; k < 3; ++k) {
            const ehr_ring *ring = &cage->ring[f->index[k]];
            const psx_render_vertex *source = corner[ring->weld];
            if (!ring->weight || !source) break;
            patch->corner[k] = *source;
            patch->corner[k].u = f->uv[k] & 255;
            patch->corner[k].v = f->uv[k] >> 8;
            unsigned ref = neighbor[link[k]];
            if (ref && !edits[ref-1].before && (!host || ref < host)) host = ref;
        }
        if (k != 3 || !host) continue;
        const psx_render_vertex *a = patch->corner, *b = a+1, *c = a+2;
        float area = (b->x-a->x)*(c->y-a->y) - (b->y-a->y)*(c->x-a->x);
        if (area*f->sign >= -.05f) continue;
        for (k = 0; k < 3; ++k) {
            unsigned ref = neighbor[link[k]];
            if (ref) {
                const float *xy = edits[ref-1].edge[opposite[link[k]]];
                patch->edge[k][0] = xy[0];
                patch->edge[k][1] = xy[1];
            } else {
                const psx_render_vertex *u = a + (k+1)%3, *w = a + (k+2)%3;
                patch->edge[k][0] = (u->x + w->x)*.5f;
                patch->edge[k][1] = (u->y + w->y)*.5f;
            }
        }
        patch->tile = cast->detail ? bounds(m, f) : (psx_render_tile){0};
        edits[host-1].before = patch;
        ++added;
    }
    return added;
}

static void apply(psx_render_vertex *v, psx_render_edit *edits, uint32_t count) {
    /* EZ00 submits the previous frame's ordering table. Rotate even on an empty
     * frame. Never borrow a pose from an earlier fight if a match is missed. */
    cast->current ^= 1;
    projections *src = &cast->frame[cast->current];
    unsigned points = src->count;
    if (!points || !count || count > MAX_DRAWS || points == MAX_POINTS) {
        src->count = 0;
        return;
    }
    unsigned total[2] = {0}, hits[2] = {0}, character[2] = {0};
    unsigned rounded[2] = {0}, tiles[2] = {0};
    int stable[2] = {1, 1};
    memset(cast->head, 0, sizeof cast->head);
    for (unsigned i = 0; i < count; ++i) {
        psx_render_vertex *t = v + 3*i;
        match *d = &cast->draw[i];
        d->score = 0;
        unsigned page = t->tpage & 0x99fu;
        if (t->clut != 0x7800 || (page != 0x8b && page != 0x8c) || t->texwin) continue;
        d->page = page - 0x8b;
        ++total[d->page];
        for (unsigned k = 0; k < 3; ++k)
            d->key[k] = key((int)t[k].x, (int)t[k].y, (uint16_t)((int)t[k].u + 256*(int)t[k].v));
        unsigned b = bucket(d->key);
        d->next = cast->head[b];
        cast->head[b] = i+1;
    }
    if (total[0] >= 20 || total[1] >= 20) recognize(src);
    src->count = 0;
    for (unsigned i = 0; i < count; ++i) {
        const match *d = &cast->draw[i];
        if (!d->score) continue;
        unsigned side = d->page;
        ++hits[side];
        if (!d->stable) stable[side] = 0;
        if (d->score >= 80) character[side] = d->character;
    }
    for (unsigned i = 0; i < count; ++i) {
        const match *d = &cast->draw[i];
        if (!d->score) continue;
        unsigned side = d->page;
        if (!character[side] || total[side] < 20 || hits[side]*10 < total[side]*9) continue;
        int smooth = stable[side] && hits[side] == total[side];
        psx_render_edit *edit = edits+i;
        if (cast->detail) {
            edit->tile = d->tile;
            if (edit->tile.w) ++tiles[side];
        }
        if (smooth && d->split) {
            edit->split = 1;
            ++rounded[side];
        }
        for (unsigned j = 0; j < 3; ++j) {
            psx_render_vertex *corner = v + 3*i+j;
            if (cast->detail) {
                corner->r = channel(corner->r * d->gain[j].x);
                corner->g = channel(corner->g * d->gain[j].y);
                corner->b = channel(corner->b * d->gain[j].z);
            }
            if (smooth) {
                corner->x = d->screen[j].x;
                corner->y = d->screen[j].y;
                if (d->split) {
                    edit->edge[j][0] = d->edge[j].x;
                    edit->edge[j][1] = d->edge[j].y;
                }
            }
        }
    }
    for (unsigned s = 0; s < 2; ++s) {
        if (total[s] < 20) continue;
        unsigned added = rounded[s] ? close_joints(s, v, edits, count) : 0;
        unsigned who = character[s];
        if (!cast->trace && (!who || hits[s] != total[s] || cast->seen[s] == who)) continue;
        fprintf(stderr, "[fighters] P%u character %u matched %u/%u tiles %u stable %d subdivided %u closed %u\n",
                s+1, who, hits[s], total[s], tiles[s], stable[s] && hits[s] == total[s], rounded[s], added);
        cast->seen[s] = who;
    }
}

static void release_models(void) {
    psx_projection_hook = NULL;
    psx_render_filter = NULL;
    if (!cast) return;
    for (unsigned i = 0; i < cast->count; ++i) free(cast->cage[i]);
    free(cast);
    cast = NULL;
}

static int load_models(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    uint8_t *blob = malloc(EHR_LOOK_BYTES + 1);
    size_t n = blob ? fread(blob, 1, EHR_LOOK_BYTES + 1, f) : 0;
    int ok = n && n <= EHR_LOOK_BYTES && !ferror(f);
    fclose(f);
    if (ok) cast->count = ehr_fighter_pack(blob, n, cast->model, EHR_LOOKS);
    free(blob);
    return cast->count != 0;
}

void ehr_fighter_init(int us_fighter) {
    release_models();
    const char *path = psx_game_option("fighter_pack");
    const char *style = psx_game_option("fighter_style");
    const char *trace = psx_game_option("fighter_trace");
    if (!us_fighter || (!path && !style)) return;
    if (!style || (strcmp(style, "detail") && strcmp(style, "smooth") && strcmp(style, "both"))) {
        fprintf(stderr, "[fighters] fighter_style requires detail, smooth or both\n");
        psx_game_option_reject(style ? "fighter_style" : "fighter_pack");
        return;
    }
    if (!path || !*path || !(cast = calloc(1, sizeof *cast)) || !load_models(path)) {
        fprintf(stderr, "[fighters] missing or invalid fighter_pack, rebuild Enhanced PSX\n");
        psx_game_option_reject(path ? "fighter_pack" : "fighter_style");
        release_models();
        return;
    }
    cast->trace = trace && !strcmp(trace, "1");
    cast->detail = strcmp(style, "smooth") != 0;
    cast->smooth = strcmp(style, "detail") != 0;
    if (cast->smooth) {
        for (unsigned i = 0; i < cast->count; ++i) {
            const ehr_fighter *m = &cast->model[i];
            if (m->character != 14 || m->parts != 1) continue;
            ehr_topology *cage = malloc(sizeof *cage);
            if (cage && ehr_topology_build(m->part, cage)) cast->cage[i] = cage;
            else free(cage);
        }
    }
    if (psx_gpu_hw) {
        psx_projection_hook = project;
        psx_render_filter = apply;
        fprintf(stderr, "[fighters] %s enabled, %u combat models\n", style, cast->count);
    } else {
        fprintf(stderr, "[fighters] GPU presentation unavailable, keeping original visuals\n");
        release_models();
    }
}
