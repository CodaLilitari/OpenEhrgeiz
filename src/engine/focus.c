/* Fixed-point framing for opponent tracking.
 * Copyright 2026 Andrei Kiralv. See NOTICE and docs/native-versus.md. */
#include "focus.h"
#include "contact.h"
#include "numeric.h"
#include <stdlib.h>

typedef ehr_vec vec;
typedef struct plane { int side, depth; } plane;
typedef struct lens {
    vec x, y, z, shift;
} lens;

static int down(int64_t product) { return (int)ehr_down(product,12); }
static int smaller(int a, int b) { return a < b ? a : b; }

static int dot(vec row, vec v) {
    return down((int64_t)row.x*v.x + (int64_t)row.y*v.y + (int64_t)row.z*v.z);
}

static vec project(lens l, vec v) {
    return (vec){l.shift.x + dot(l.x,v), l.shift.y + dot(l.y,v), l.shift.z + dot(l.z,v)};
}

/* US EZ00 0x8005b694. Multiply the camera axes first, including the
 * console's separate rounding of each matrix element. Steering, speed
 * prediction and the motion thresholds all use world coordinates. */
static void axes(const ehr_focus *f, lens *forward, lens *inverse) {
    int s = ehr_sine(f->pitch), c = ehr_sine(f->pitch+1024);
    int u = ehr_sine(f->yaw), v = ehr_sine(f->yaw+1024);
    int height = down(-4706*c), tilt = down(-4706*s);
    *forward = (lens){{down(2880*v),0,down(-2880*u)},
                      {down(tilt*u),height,down(tilt*v)},
                      {down(-c*u),s,down(-c*v)}, {0}};
    forward->shift = project(*forward,(vec){-f->eye.x,-f->eye.y,-f->eye.z});
    *inverse = (lens){{v*640/360,-down(u*s),-down(u*c)},
                      {0,-c,s},
                      {-u*640/360,-down(v*s),-down(v*c)}, {0}};
}

/* The most restrictive subject on each edge determines where the camera
 * can move. Solve in the horizontal and vertical planes separately. */
static plane fit(const vec points[6], int vertical) {
    plane left = vertical ? (plane){-3835,-1439} : (plane){-3888,-1367};
    plane right = vertical ? (plane){3710,-1740} : (plane){3888,-1367};
    int64_t low = INT64_MIN, high = INT64_MIN;
    for (int i=0; i<6; ++i) {
        int64_t x = vertical ? points[i].y : points[i].x, z = points[i].z;
        int64_t a = x*left.side + z*left.depth;
        int64_t b = x*right.side + z*right.depth;
        if (a > low) low = a;
        if (b > high) high = b;
    }
    int pad = down(low) + 512;
    int x = down((int64_t)left.side*pad), z = down((int64_t)left.depth*pad);
    int height = down(high - (int64_t)right.side*x - (int64_t)right.depth*z) + 512;
    int slope = down(right.depth*left.side - right.side*left.depth);
    return (plane){x - (int)((int64_t)left.depth*height/slope),
                   z + (int)((int64_t)left.side*height/slope)};
}

static int move(ehr_focus *f, unsigned bit, int delta, int start, int stop) {
    if (abs(delta) < stop) f->moving &= ~bit;
    if (abs(delta) > start) f->moving |= bit;
    return f->moving & bit ? delta : 0;
}

vec ehr_focus_eye(const ehr_focus *f) {
    return f->eye;
}

static void frame(ehr_focus *f, vec a, vec b, int first_height, int opening) {
    /* Project first, including the independently rounded translation.
     * Both actors already used the previous eye during this tick. */
    lens l, inverse;
    axes(f,&l,&inverse);
    vec player[2] = {a,b}, points[6];
    unsigned recent = (f->oldest+EHR_HISTORY-1)%EHR_HISTORY;
    for (unsigned i=0; i<2; ++i) {
        vec p = player[i], last = f->history[recent][i], old = f->history[f->oldest][i];
        points[i] = project(l,(vec){p.x,p.y-849,p.z});
        points[2+i] = project(l,(vec){p.x,p.y+307,p.z});
        /* Lead a moving fighter by twenty ticks at the average speed. */
        points[4+i] = project(l,(vec){p.x + (last.x-old.x)/EHR_HISTORY*20, p.y,
                                      p.z + (last.z-old.z)/EHR_HISTORY*20});
        f->history[f->oldest][i] = p;
    }
    f->oldest = (f->oldest+1)%EHR_HISTORY;
    plane h = fit(points,0), v = fit(points,1);
    int z = smaller(h.depth,v.depth);
    for (int i=0; i<4; ++i) z = smaller(z,points[i].z-3437);
    int rate = (300-z)*6/800;
    int ticks = opening ? 1 : 18 - (rate < 0 ? 0 : smaller(rate,12));
    vec d = project(inverse,(vec){h.side/ticks,v.side/ticks,z/ticks});

    /* A steeper view keeps both bodies visible when they are in line.
     * Pivot around their mean depth after the dolly step. */
    int xgap = abs(points[0].x-points[1].x), zgap = abs(points[0].z-points[1].z);
    int goal = f->rest;
    /* US EZ00 0x8005b138. The Dome steepens at either side of
     * the ring. The camera position here precedes this tick's dolly. */
    if (f->stage == EHR_DOME && abs(f->eye.x) > 3072)
        goal -= smaller(125,(abs(f->eye.x)-3072)*170/1024);
    /* US EZ00 0x8005af70. Underground steepens over the center;
     * Shelter flattens the viewing angle as the eye backs away. */
    if (f->stage == EHR_UNDERGROUND &&
        smaller(a.x*a.x+a.z*a.z,b.x*b.x+b.z*b.z) > 0x33d428)
        goal = -204;
    if (f->stage == EHR_SHELTER) {
        int distance = ehr_distance((vec){f->eye.x,0,f->eye.z},(vec){0});
        if (distance > 4096) goal += distance*170/14336;
    }
    if (xgap < 2048 && zgap < 3072) {
        int span = ehr_distance((vec){xgap,0,0},(vec){0});
        int steep = f->stage == EHR_ROOF && first_height > 2048 ? f->rest : -455;
        goal = smaller(goal,steep*(2048-span)/2048);
    }
    if (f->stage == EHR_TRAIN && goal < -273) goal = -273;
    int pitch = (f->pitch*(ticks-1)+goal)/ticks;
    int angle = pitch-f->pitch;
    int center = (int)ehr_down((int64_t)points[0].z+points[1].z,1) - z/ticks;
    vec pivot = project(inverse,(vec){0,down((int64_t)ehr_sine(angle)*center),
                                  center + down(-(int64_t)ehr_sine(angle+1024)*center)});
    f->pitch = pitch;
    if (!opening) {
        d.x = move(f,1,d.x,15,10);
        d.y = move(f,2,d.y,10,3);
        d.z = move(f,4,d.z,15,10);
    }
    f->eye.x += d.x + pivot.x;
    f->eye.y += d.y + pivot.y;
    f->eye.z += d.z + pivot.z;
}

void ehr_focus_start(ehr_focus *f, const ehr_stage *stage, vec a, vec b) {
    /* US EZ00 0x8005cb70..0x8005cbf8. Frame the first stance, once
     * from the neutral view and eight more times along the stage axis.
     * The opening bypasses both the dolly delay and the dead bands. */
    *f = (ehr_focus){.eye.z=4096, .rest=stage->pitch, .stage=stage->index};
    for (unsigned n=0; n<EHR_HISTORY; ++n) {
        f->history[n][0] = a;
        f->history[n][1] = b;
    }
    frame(f,a,b,stage->spawn[0].y,1);
    f->yaw = stage->angle;
    for (unsigned n=0; n<8; ++n) frame(f,a,b,stage->spawn[0].y,1);
}

void ehr_focus_step(ehr_focus *f, vec a, vec b, int first_height) {
    frame(f,a,b,first_height,0);
}
