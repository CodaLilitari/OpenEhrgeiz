/* Original orbit camera and training floor. See docs/native-fighter.md.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "scene.h"
#include "overlay.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define RAD .01745329252f

typedef struct camera {
    float cx, sx, cy, sy, lens, ox, oy, distance;
    ehr_vec3 target;
} camera;

static ehr_vec3 view(const camera *c, float x, float y, float z) {
    x -= c->target.x;
    y -= c->target.y;
    z -= c->target.z;
    float q = c->sx*x + c->cx*z;
    return (ehr_vec3){c->cx*x - c->sx*z, -c->cy*y + c->sy*q, c->distance - c->cy*q - c->sy*y};
}

static ehr_xy screen(const camera *c, ehr_vec3 p) {
    return (ehr_xy){c->ox + p.x*c->lens/p.z, c->oy + p.y*c->lens/p.z};
}

int scene_create(scene *s, unsigned width, unsigned height, unsigned scale) {
    if (!s || width < 480 || height < 270 || (scale != 1 && scale != 2) ||
        width > 4096/scale || height > 2304/scale) return 0;
    *s = (scene){.width = width, .height = height, .scale = scale};
    size_t pixels = width*height, count = pixels*scale*scale;
    s->target.width = width*scale;
    s->target.height = height*scale;
    s->target.color = malloc(count*sizeof(uint32_t));
    s->target.depth = malloc(count*sizeof(float));
    s->background = malloc(count*sizeof(uint32_t));
    s->pixels = scale == 1 ? s->target.color : malloc(pixels*sizeof(uint32_t));
    if (s->target.color && s->target.depth && s->background && s->pixels) return 1;
    scene_free(s);
    return 0;
}

void scene_free(scene *s) {
    if (s->scale != 1) free(s->pixels);
    free(s->target.color);
    free(s->target.depth);
    free(s->background);
    *s = (scene){0};
}

static float unit(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }

static uint32_t color(float r, float g, float b) {
    return 0xff000000u | (unsigned)(unit(r/255)*255) << 16 |
           (unsigned)(unit(g/255)*255) << 8 | (unsigned)(unit(b/255)*255);
}

static float band(float from, float radius, float half_width) {
    return unit(half_width + 1.5f - fabsf(from - radius))*.75f;
}

/* Intersect screen rays with a horizontal plane. The circular markings are
 * rotationally symmetric, so orbiting the fighter reuses this surface. */
static void floor_and_lights(scene *s, const camera *c, float floor, float pitch, float zoom) {
    float h = (float)s->target.height, w = (float)s->target.width;
    float height = c->target.y - floor;
    if (height == s->floor && c->distance == s->distance && pitch == s->pitch && zoom == s->zoom)
        return;
    s->floor = height;
    s->distance = c->distance;
    s->pitch = pitch;
    s->zoom = zoom;
    float eye_height = height + c->distance*c->sy;
    float step = fmaxf(1.f, c->distance/4800);
    uint32_t seed = 137;
    for (unsigned y = 0; y < s->target.height; ++y) {
        float sy = (y + .5f - c->oy)/c->lens;
        float depth = (c->sy + sy*c->cy > .001f && eye_height > 0) ?
                      eye_height/(c->sy + sy*c->cy) : 0;
        float z = (c->distance*c->cy - depth*(c->cy - sy*c->sy))/step;
        float ground = depth > 0 ? unit((z + 3320)/1600) : 0;
        float v = (float)y/h, down = v - .48f;
        for (unsigned x = 0; x < s->target.width; ++x) {
            float u = (x + .5f - w*.5f)/h;
            float radius = u*u + 1.7f*down*down;
            float glow = 1.f/(1.f + 6.f*radius);
            float shade = unit(1.25f - .85f*radius);
            float mist = 1.f/(1 + (v - .56f)*(v - .56f)*60);
            seed = seed*1664525u + 1013904223u;
            float grain = (int)(seed >> 29)*.47f - 1.5f;
            float r = 9 + 12*glow + 27*mist;
            float g = 10 + 24*glow + 19*mist;
            float b = 19 + 41*glow + 24*mist;
            if (ground > 0) {
                float q = (x + .5f - c->ox)*depth/(c->lens*step);
                float rad = sqrtf(q*q + z*z);
                float lamp = unit(1 - rad/2350);
                float rim = band(rad, 1350, 8) + band(rad, 1422, 2) + band(rad, 2016, 4);
                float line = band(rad, 1280, 1) + band(rad, 1200, 1) + band(rad, 1940, 1);
                float f = (rad < 1350 ? 11.f : 0) + line*35 + lamp*75;
                r += ground*(24 + f - r + rim*148);
                g += ground*(30 + f - g + rim*87);
                b += ground*(48 + f - b + rim*38);
            }
            s->background[(size_t)y*s->target.width + x] = color(r*shade + grain, g*shade + grain, b*shade + grain);
        }
    }
}

static void shadow(ehr_target dst, ehr_xy center, float rx, float ry, float strength) {
    int left = (int)fmaxf(0, center.x - rx), right = (int)fminf(dst.width, center.x + rx);
    int top = (int)fmaxf(0, center.y - ry), bottom = (int)fminf(dst.height, center.y + ry);
    for (int y = top; y < bottom; ++y) {
        float v = (y - center.y)/ry;
        for (int x = left; x < right; ++x) {
            float u = (x - center.x)/rx;
            float ds = 1.f - u*u - v*v;
            if (ds <= 0) continue;
            unsigned f = (unsigned)(256*(1.f - strength*ds*ds));
            uint32_t *p = dst.color + y*dst.width + x;
            *p = 0xff000000u | ((((*p & 0xff00ff)*f) >> 8) & 0xff00ff) |
                               ((((*p & 0x00ff00)*f) >> 8) & 0x00ff00);
        }
    }
}

static void shadows(ehr_target dst, const viewer *v, const camera *c) {
    if (c->target.y + c->distance*c->sy < v->floor) return;
    static const unsigned joints[] = {2, 10, 18};
    for (unsigned i = 0; i < 3; ++i) {
        ehr_vec q = v->skeleton.bone[joints[i]].origin;
        float x = (float)q.x, y = v->floor, z = (float)q.z;
        float strength = .53f*unit(1.f - (q.y - y)/3000.f);
        if (i) {
            /* Average the lowest part of the moving shoe. Allow the support
             * plane to follow small authored height changes, never a kick. */
            const ehr_part *part = v->costume.mesh.part;
            float low = 1e9f;
            for (unsigned k = 0; k < part->vertices; ++k)
                if (part->vertex[k].bone == joints[i] && v->xyz[k][1] < low) low = v->xyz[k][1];
            float sx = 0, sz = 0, weight = 0;
            for (unsigned k = 0; k < part->vertices; ++k) {
                if (part->vertex[k].bone != joints[i]) continue;
                float w = unit(1 - (v->xyz[k][1] - low)/90);
                sx += w*v->xyz[k][0];
                sz += w*v->xyz[k][2];
                weight += w;
            }
            if (weight <= 0) continue;
            x = sx/weight;
            z = sz/weight;
            y = fminf(30, low);
            strength = .88f*unit(1 - (low - y)/510);
        }
        ehr_vec3 p = view(c, x, y, z);
        if (p.z < 1) continue;
        float radius = c->lens*(i ? 262 : 1090)/p.z;
        shadow(dst, screen(c, p), radius, radius*(.17f + .52f*fmaxf(0, c->sy)), strength);
    }
}

static void joints(ehr_target dst, const viewer *v, const camera *c) {
    static const unsigned char links[][2] = {
        {2,66}, {66,47}, {66,34}, {34,36}, {36,38}, {66,40}, {40,42}, {42,44},
        {2,6}, {6,8}, {8,10}, {2,14}, {14,16}, {16,18}
    };
    ehr_xy where[EHR_BONES];
    for (unsigned i = 0; i < EHR_BONES; ++i) {
        ehr_vec p = v->skeleton.bone[i].origin;
        where[i] = screen(c, view(c, (float)p.x, (float)p.y, (float)p.z));
    }
    for (unsigned i = 0; i < sizeof links/sizeof links[0]; ++i) {
        ehr_xy a = where[links[i][0]], b = where[links[i][1]];
        joint_line(dst, a, b, (i >= 5 && i < 8) || i >= 11 ? 0xffffae4c : 0xff49fbed, 1);
    }
}

static void resolve(scene *s) {
    if (s->scale == 1) return;
    for (unsigned y = 0; y < s->height; ++y) {
        const uint32_t *row = s->target.color + 2*y*s->target.width;
        for (unsigned x = 0; x < s->width; ++x, row += 2) {
            uint32_t a = row[0], b = row[1], c = row[s->target.width], d = row[s->target.width + 1];
            unsigned rb = (a & 0xff00ff) + (b & 0xff00ff) + (c & 0xff00ff) + (d & 0xff00ff);
            unsigned g = (a & 0xff00) + (b & 0xff00) + (c & 0xff00) + (d & 0xff00);
            s->pixels[y*s->width + x] = 0xff000000u | ((rb >> 2) & 0xff00ff) | ((g >> 2) & 0xff00);
        }
    }
}

int scene_draw(scene *s, viewer *v) {
    if (!viewer_pose(v)) return 0;
    ehr_target dst = s->target;
    camera c = {cosf(v->yaw*RAD), sinf(v->yaw*RAD), cosf(v->pitch*RAD), sinf(v->pitch*RAD),
                dst.height*1.93f*v->zoom, dst.width*.5f, dst.height*.492f, v->distance, v->focus};
    floor_and_lights(s, &c, v->floor, v->pitch, v->zoom);
    size_t count = dst.width*dst.height;
    memcpy(dst.color, s->background, count*sizeof(uint32_t));
    memset(dst.depth, 0, count*sizeof(float));
    shadows(dst, v, &c);
    const ehr_part *part = v->costume.mesh.part;
    for (unsigned i = 0; i < part->vertices; ++i) {
        float *q = v->xyz[i];
        ehr_vec3 point = view(&c, q[0], q[1], q[2]);
        if (point.z < 1) return 0;
        v->pose.camera[i] = point;
        v->pose.screen[i] = screen(&c, point);
    }
    if (!ehr_raster(&v->costume, &v->pose, dst, 1)) return 0;
    if (v->bones) joints(dst, v, &c);
    resolve(s);
    if (v->hud || v->help) overlay(s->pixels, s->width, s->height, v);
    return 1;
}
