/* Reference software rasterizer for the native match and CPU-only machines.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "picture.h"
#include <math.h>
#include <string.h>

typedef match_vertex vertex;
static float edge(vertex a, vertex b, float x, float y) {
    return (x-a.x)*(b.y-a.y) - (y-a.y)*(b.x-a.x);
}

static unsigned channel(float v) {
    return v > 255 ? 255 : v > 0 ? (unsigned)(v+.5f) : 0;
}

static uint32_t between(uint32_t a, uint32_t b, unsigned k) {
    uint32_t r = ((a&0xff00ff)*(256-k)+(b&0xff00ff)*k) & 0xff00ff00;
    uint32_t g = (((a>>8)&0xff00ff)*(256-k)+((b>>8)&0xff00ff)*k) & 0xff00ff00;
    return (r>>8)|g;
}

static uint32_t sample(const match_sheet *s, float u, float v, int filter) {
    u *= s->scale;
    v *= s->scale;
    if (u < 0) u = 0;
    else if (u >= s->width) u = s->width-.5f;
    if (v < 0) v = 0;
    else if (v >= s->height) v = s->height-.5f;
    if (!filter) return s->pixels[(unsigned)v*s->width+(unsigned)u];
    u = u > .5f ? u-.5f : 0;
    v = v > .5f ? v-.5f : 0;
    unsigned x = (unsigned)u, y = (unsigned)v;
    unsigned du = (unsigned)((u-x)*256), dv = (unsigned)((v-y)*256);
    const uint32_t *a = s->pixels + y*s->width + x;
    unsigned inc = x+1 < s->width, row = y+1 < s->height ? s->width : 0;
    return between(between(a[0],a[inc],du),between(a[row],a[row+inc],du),dv);
}

static void triangle(ehr_target dst, unsigned layer, const match_sheet *s, int filter,
                     vertex a, vertex b, vertex c) {
    float area = edge(a,b,c.x,c.y);
    if (fabsf(area) < .0001f) return;
    float l = fmaxf(0,fminf(a.x,fminf(b.x,c.x)));
    float r = fminf(dst.width-1.f,fmaxf(a.x,fmaxf(b.x,c.x)));
    float t = fmaxf(0,fminf(a.y,fminf(b.y,c.y)));
    float d = fminf(dst.height-1.f,fmaxf(a.y,fmaxf(b.y,c.y)));
    /* The last pixel's center lies half a unit past its integer index. */
    if (floorf(l)>r || floorf(t)>d) return;
    unsigned x0 = (unsigned)l, y0 = (unsigned)t, x1 = (unsigned)r, y1 = (unsigned)d;
    float scale = 1.f/area;
    float ia = 1.f/a.z, ib = 1.f/b.z, ic = 1.f/c.z;
    for (unsigned y = y0; y <= y1; ++y) {
        size_t off = (size_t)y*dst.width+x0;
        for (unsigned x = x0; x <= x1; ++x, ++off) {
            float p = edge(b,c,x+.5f,y+.5f)*scale;
            float q = edge(c,a,x+.5f,y+.5f)*scale;
            float h = 1-p-q;
            if (p < -.00001f || q < -.00001f || h < -.00001f) continue;
            p *= ia; q *= ib; h *= ic;
            float depth = p+q+h;
            if (depth <= dst.depth[off]) continue;
            float z = 1.f/depth;
            float u = (a.u*p+b.u*q+c.u*h)*z, v = (a.v*p+b.v*q+c.v*h)*z;
            float gx = (a.color.x*p+b.color.x*q+c.color.x*h)*z;
            if (layer == MAT_SHADOW) {
                float alpha = 1-u*u-v*v;
                if (alpha > 0)
                    dst.color[off] = between(dst.color[off],0xff0c091eu,channel(255*gx*alpha*alpha));
                continue;
            }
            uint32_t ink = s && a.u>=0 ? sample(s,u,v,filter) : 0xffffffffu;
            if (ink < 0x80000000u) continue;
            float gy = (a.color.y*p+b.color.y*q+c.color.y*h)*z;
            float gz = (a.color.z*p+b.color.z*q+c.color.z*h)*z;
            float red = (ink>>16 & 255)*gx, green = (ink>>8 & 255)*gy, blue = (ink & 255)*gz;
            if (layer == MAT_RAIL) {
                /* Fade the camera-side rail before a close-up. Match
                 * the fragment shader, retaining the fighters' depth. */
                float alpha = .48f*fminf(1,fmaxf(0,(z-1100.f)/2400.f));
                uint32_t rail = 0xff000000u | channel(red)<<16 | channel(green)<<8 | channel(blue);
                dst.color[off] = between(dst.color[off],rail,channel(255*alpha));
                continue;
            }
            if (layer == MAT_LIGHT || layer == MAT_DIM || layer == MAT_SPARK) {
                uint32_t old = dst.color[off];
                float sign = layer == MAT_DIM ? -1.f : 1.f;
                red = (old>>16 & 255) + sign*red;
                green = (old>>8 & 255) + sign*green;
                blue = (old & 255) + sign*blue;
            } else dst.depth[off] = depth;
            dst.color[off] = 0xff000000u | channel(red)<<16 | channel(green)<<8 | channel(blue);
        }
    }
}

int match_draw(const match_frame *f, ehr_target dst) {
    if (!f || !dst.color || !dst.depth || dst.width != f->width || dst.height != f->height ||
        !dst.width || !dst.height || dst.width>8192 || dst.height>8192 ||
        f->count > MATCH_FACES*3 || f->start[MAT_TOTAL] != f->count) return 0;
    size_t n = (size_t)dst.width*dst.height;
    memset(dst.depth,0,n*sizeof(float));
    for (size_t i = 0; i < n; ++i) dst.color[i] = 0xff06060bu;
    for (unsigned j = 0; j < f->count; ++j) {
        vertex p = f->point[j];
        if (!(p.z >= 1 && p.z < 1e7f && fabsf(p.x) < 1e7f && fabsf(p.y) < 1e7f)) return 0;
    }
    for (unsigned layer = 0; layer < MAT_TOTAL; ++layer) {
        if (f->start[layer] > f->start[layer+1] || f->start[layer+1]>f->count ||
            f->start[layer+1]%3) return 0;
        /* Selector portraits use their own camera and depth range. */
        if (layer == MAT_SHADOW && f->preview) memset(dst.depth,0,n*sizeof(float));
        const match_sheet *s = f->surface[layer];
        if (s && (!s->pixels || !s->width || !s->height)) return 0;
        for (unsigned j = f->start[layer]; j < f->start[layer+1]; j += 3) {
            const vertex *v = f->point+j;
            triangle(dst,layer,s,f->filter,v[0],v[1],v[2]);
        }
    }
    return 1;
}
