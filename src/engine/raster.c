/* Z-buffered, perspective-correct drawing of a posed fighting model.
 * Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "raster.h"
#include <math.h>

typedef struct corner {
    float x, y, inv, u, v;
    ehr_vec3 gain;
} corner;

static float edge(corner a, corner b, float x, float y) {
    return (x - a.x)*(b.y - a.y) - (y - a.y)*(b.x - a.x);
}

static unsigned component(unsigned c, float gain) {
    float level = (c & 31)*(255.f/31)*gain;
    return level > 255.f ? 255u : level > 0.f ? (unsigned)(level + .5f) : 0;
}

static void triangle(const ehr_costume *m, ehr_target dst, corner a, corner b, corner c) {
    float area = edge(a, b, c.x, c.y);
    if (fabsf(area) < 0.0001f) return;
    float xmin = fmaxf(0, fminf(a.x, fminf(b.x, c.x)));
    float ymin = fmaxf(0, fminf(a.y, fminf(b.y, c.y)));
    float xmax = fminf((float)dst.width - 1, fmaxf(a.x, fmaxf(b.x, c.x)));
    float ymax = fminf((float)dst.height - 1, fmaxf(a.y, fmaxf(b.y, c.y)));
    if (xmax < xmin || ymax < ymin) return;
    unsigned x0 = (unsigned)xmin, x1 = (unsigned)xmax, y0 = (unsigned)ymin, y1 = (unsigned)ymax;
    float scale = 1.f / area;
    for (unsigned y = y0; y <= y1; ++y) {
        size_t i = (size_t)dst.width*y + x0;
        for (unsigned x = x0; x <= x1; ++x, ++i) {
            float l = edge(b, c, x + .5f, y + .5f)*scale;
            float r = edge(c, a, x + .5f, y + .5f)*scale;
            float t = 1 - l - r;
            if (l < -.00001f || r < -.00001f || t < -.00001f) continue;
            l *= a.inv;
            r *= b.inv;
            t *= c.inv;
            float depth = l + r + t;
            if (depth <= dst.depth[i]) continue;
            float z = 1.f/depth;
            int u = (int)((a.u*l + b.u*r + c.u*t)*z + .5f);
            int v = (int)((a.v*l + b.v*r + c.v*t)*z + .5f);
            if ((unsigned)u >= EHR_ATLAS_WIDTH || (unsigned)v >= EHR_ATLAS_HEIGHT) continue;
            uint16_t ink = m->atlas[v][u];
            if (!ink) continue;
            unsigned red   = component(ink,       (a.gain.x*l + b.gain.x*r + c.gain.x*t)*z);
            unsigned green = component(ink >> 5,  (a.gain.y*l + b.gain.y*r + c.gain.y*t)*z);
            unsigned blue  = component(ink >> 10, (a.gain.z*l + b.gain.z*r + c.gain.z*t)*z);
            dst.color[i] = 0xff000000u | red << 16 | green << 8 | blue;
            dst.depth[i] = depth;
        }
    }
}

unsigned ehr_raster(const ehr_costume *body, ehr_pose *pose, ehr_target dst, int lighting) {
    if (!body || !pose || !dst.color || !dst.depth || !dst.width || !dst.height ||
        dst.width > 8192 || dst.height > 8192 || !body->mesh.parts || body->mesh.parts > EHR_FORMS) return 0;
    const ehr_part *p = body->mesh.part;
    if (!p->vertices || p->vertices > EHR_VERTICES || p->triangles > EHR_TRIANGLES) return 0;
    for (unsigned i = 0; i < p->vertices; ++i) {
        ehr_vec3 q = pose->camera[i];
        ehr_xy s = pose->screen[i];
        if (!isfinite(q.x) || !isfinite(q.y) || !(q.z >= 1 && q.z <= 10000000) ||
            !(fabsf(s.x) <= 1000000) || !(fabsf(s.y) <= 1000000)) return 0;
    }
    for (unsigned i = 0; i < p->triangles; ++i)
        for (unsigned j = 0; j < 3; ++j)
            if (p->face[i].index[j] >= p->vertices) return 0;
    if (lighting) ehr_normals(p, pose);
    for (unsigned i = 0; i < p->triangles; ++i) {
        corner q[3];
        for (unsigned k = 0; k < 3; ++k) {
            unsigned j = p->face[i].index[k], uv = p->face[i].uv[k];
            ehr_vec3 gain = lighting ? ehr_light(p, pose, i, j, body->mesh.character) : (ehr_vec3){1,1,1};
            q[k] = (corner){pose->screen[j].x, pose->screen[j].y, 1.f/pose->camera[j].z,
                            (float)(uv & 255), (float)(uv >> 8), gain};
        }
        triangle(body, dst, q[0], q[1], q[2]);
    }
    return p->triangles;
}
