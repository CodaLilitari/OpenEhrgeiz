/* Native per-pose lighting and a weighted subdivision pass. Rendering only.
 * Copyright 2026 Andrei Kiralv. See docs/fighter-detail.md and NOTICE. */
#include "pose.h"
#if !defined(__clang__) && !defined(__GNUC__)
#include <math.h>
#endif
#include <string.h>

typedef ehr_vec3 vec;
static vec add(vec a, vec b) { return (vec){a.x+b.x, a.y+b.y, a.z+b.z}; }
static vec sub(vec a, vec b) { return (vec){a.x-b.x, a.y-b.y, a.z-b.z}; }
static vec mul(vec v, float k) { return (vec){v.x*k, v.y*k, v.z*k}; }
static vec cross(vec a, vec b) { return (vec){a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
static float dot(vec a, vec b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
static float unit(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float root(float x) {
    /* Avoid a libm dependency in the self-contained Linux player. */
#if defined(__clang__) || defined(__GNUC__)
    return __builtin_sqrtf(x > 0 ? x : 0);
#else
    return sqrtf(x > 0 ? x : 0);
#endif
}
static vec normalized(vec v) {
    float d = dot(v, v);
    return d < .00001f ? (vec){0,0,0} : mul(v, 1 / root(d));
}

void ehr_normals(const ehr_part *p, ehr_pose *pose) {
    memset(pose->normal, 0, p->vertices * sizeof *pose->normal);
    for (unsigned i = 0; i < p->triangles; ++i) {
        const ehr_face *f = p->face + i;
        vec a = pose->camera[f->index[0]], b = pose->camera[f->index[1]], c = pose->camera[f->index[2]];
        vec n = mul(cross(sub(b, a), sub(c, a)), (float)f->sign);
        float len = root(dot(n, n));
        pose->surface[i] = len < .001f ? (vec){0,0,0} : mul(n, 1 / len);
        vec weighted = mul(pose->surface[i], root(len));
        for (unsigned k = 0; k < 3; ++k) {
            unsigned j = f->index[k];
            pose->normal[j] = add(pose->normal[j], weighted);
        }
    }
    for (unsigned j = 0; j < p->vertices; ++j)
        pose->normal[j] = normalized(pose->normal[j]);
}

vec ehr_light(const ehr_part *p, const ehr_pose *pose, unsigned face, unsigned vertex, unsigned character) {
    vec normal = pose->normal[vertex], flat = pose->surface[face];
    /* Keep the hard edge of a plate or sword even when it shares a corner with another face. */
    normal = dot(normal, flat) < .14f ? flat : normalized(add(mul(normal, .82f), mul(flat, .18f)));
    vec eye = normalized(mul(pose->camera[vertex], -1));
    if (dot(normal, eye) < 0) normal = mul(normal, -1);
    vec lamp = {.38f, -.79f, -.48f};
    float view = unit(dot(normal, eye)), key = dot(normal, lamp);
    float fill = dot(normal, (vec){-.84f, -.48f, .25f});
    float shine = unit(dot(normal, normalized(add(eye, lamp))));
    shine *= shine; shine *= shine; shine *= shine;
    float gain = .903f + .171f*key + .035f*unit(-normal.y) + .025f*unit(fill);
    unsigned bone = p->vertex[vertex].bone;
    float strength = (bone == 47 || bone == 63 || bone == 64) ? .52f : 1.f;
    if (character == 15 || character < 13) strength *= .8f;
    if (character == 13 && p->id >= 3) strength = .62f;
    int metal = character == 13 && (bone == 5 || bone == 6 || bone == 13 || bone == 14 || bone == 68 || bone == 69);
    float k = 1 + (gain + (metal ? .18f : .032f)*shine - 1)*strength;
    float rim = .11f*(1-view)*(1-view)*unit(.4f + .6f*fill)*strength;
    return (vec){k + rim*.66f + .011f*key*strength, k + rim*.85f, k + rim*1.36f - .010f*key*strength};
}

/* Keep the head, gloves, feet, waist and torso fixed. */
static float weight(unsigned bone) {
    switch (bone) {
    case 7: case 15: case 35: case 41: return .88f;
    case 6: case 8: case 14: case 16: return .45f;
    case 34: case 36: case 40: case 42: return .42f;
    default: return 0;
    }
}

static int adjacent(ehr_ring *r, unsigned b, int open) {
    if (r->count == EHR_NEIGHBORS) {
        r->weight = 0;
        return open;
    }
    r->adjacent[r->count++] = b;
    return 1;
}

static int connect(ehr_topology *t, unsigned a, unsigned b, unsigned c, unsigned *link, int open) {
    if (b < a) { unsigned tmp = a; a = b; b = tmp; }
    ehr_ring *r = &t->ring[a], *s = &t->ring[b];
    if (a == b || c == a || c == b) {
        if (!open) return 0;
        r->weight = s->weight = 0;
    }
    for (unsigned i = 0; i < t->count; ++i) {
        ehr_edge *e = &t->edge[i];
        if (e->a != a || e->b != b) continue;
        if (e->d != EHR_VERTICES || e->c == c) {
            if (!open) return 0;
            r->weight = s->weight = 0;
        } else e->d = c;
        *link = i;
        return 1;
    }
    if (t->count == EHR_EDGES || !adjacent(r,b,open) || !adjacent(s,a,open)) return 0;
    *link = t->count;
    t->edge[t->count++] = (ehr_edge){a, b, c, EHR_VERTICES};
    return 1;
}

static int topology(const ehr_part *p, ehr_topology *t, int open) {
    if (!p || !t || !p->vertices || !p->triangles ||
        p->vertices > EHR_VERTICES || p->triangles > EHR_TRIANGLES) return 0;
    memset(t, 0, sizeof *t);
    for (unsigned i = 0; i < p->vertices; ++i) {
        ehr_vertex v = p->vertex[i];
        unsigned j = 0;
        for (; j < i; ++j) {
            ehr_vertex a = p->vertex[j];
            if (v.bone == a.bone && a.x == v.x && a.y == v.y && a.z == v.z) break;
        }
        t->ring[i].weld = j;
        t->ring[i].weight = weight(v.bone);
    }
    for (unsigned i = 0; i < p->triangles; ++i) {
        unsigned v[3];
        for (unsigned j = 0; j < 3; ++j) {
            if (p->face[i].index[j] >= p->vertices) return 0;
            v[j] = t->ring[p->face[i].index[j]].weld;
        }
        for (unsigned j = 0; j < 3; ++j)
            if (!connect(t, v[(j+1)%3], v[(j+2)%3], v[j], &t->links[i][j],open)) return 0;
    }
    for (unsigned i = 0; i < t->count; ++i) {
        ehr_edge *e = &t->edge[i];
        if (e->d != EHR_VERTICES) continue;
        if (!open) return 0;
        t->ring[e->a].weight = t->ring[e->b].weight = 0;
    }
    for (unsigned i = 0; i < p->vertices; ++i) {
        ehr_ring *r = &t->ring[t->ring[i].weld];
        if (r->count >= 3) continue;
        if (!open) return 0;
        r->weight = 0;
    }
    return 1;
}

int ehr_topology_build(const ehr_part *p, ehr_topology *t) { return topology(p,t,0); }
int ehr_topology_open(const ehr_part *p, ehr_topology *t) { return topology(p,t,1); }

/* Add a camera-space displacement to the observed projection. Retain the
 * original perspective division, including the selected widescreen scale. */
static ehr_xy move(ehr_xy px, vec a, vec b, ehr_xy lens) {
    return (ehr_xy){px.x + lens.x*(b.x/b.z - a.x/a.z), px.y + lens.y*(b.y/b.z - a.y/a.z)};
}

int ehr_round_joints(const ehr_part *p, const ehr_topology *t, ehr_pose *pose, ehr_xy lens) {
    if (lens.x <= 0 || lens.y <= 0) return 0;
    const vec *x = pose->camera;
    for (unsigned i = 0; i < p->vertices; ++i)
        if (x[i].z <= lens.y * .5f) return 0;
    for (unsigned i = 0; i < p->vertices; ++i) {
        unsigned v = t->ring[i].weld;
        const ehr_ring *r = &t->ring[v];
        if (!r->weight) {
            pose->refined[i] = pose->screen[v];
            continue;
        }
        vec sum = {0,0,0};
        for (unsigned j = 0; j < r->count; ++j)
            sum = add(sum, sub(x[r->adjacent[j]], x[v]));
        float beta = r->count == 3 ? 3.f/16.f : 3.f/(8.f*r->count);
        pose->refined[i] = move(pose->screen[v], x[v], add(x[v], mul(sum, beta*r->weight)), lens);
    }
    for (unsigned i = 0; i < t->count; ++i) {
        ehr_edge e = t->edge[i];
        ehr_xy s = pose->screen[e.a], d = pose->screen[e.b];
        ehr_xy pixel = {(s.x+d.x)*.5f, (s.y+d.y)*.5f};
        if (e.d == EHR_VERTICES || !t->ring[e.a].weight || !t->ring[e.b].weight) {
            pose->middle[i] = pixel;
            continue;
        }
        vec a = x[e.a], b = x[e.b], axis = sub(b, a), mid = mul(add(a, b), .5f);
        float amount = (t->ring[e.a].weight + t->ring[e.b].weight)/16;
        vec delta = mul(sub(add(x[e.c], x[e.d]), add(a, b)), amount);
        float length = dot(delta, delta), limit = dot(axis, axis)*.0324f;
        if (length > limit) delta = mul(delta, root(limit / length));
        pose->middle[i] = move(pixel, mid, add(mid, delta), lens);
    }
    return 1;
}
