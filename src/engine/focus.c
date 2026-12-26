/* Fixed-point framing for opponent tracking in The Ring.
 * Copyright 2026 Andrei Kiralv. See NOTICE and docs/native-versus.md. */
#include "focus.h"
#include "contact.h"
#include "numeric.h"
#include <stdlib.h>

typedef ehr_vec vec;
typedef struct plane { int side, depth; } plane;
typedef struct lens {
    int sine, cosine, height, tilt;
    vec shift;
} lens;

static int down(int64_t product) { return (int)ehr_down(product,12); }
static int smaller(int a, int b) { return a < b ? a : b; }

static vec project(lens l, vec v) {
    return (vec){l.shift.x + down(2880LL*v.x),
                 l.shift.y + down((int64_t)l.height*v.y + (int64_t)l.tilt*v.z),
                 l.shift.z + down((int64_t)l.sine*v.y - (int64_t)l.cosine*v.z)};
}

static vec unproject(lens l, vec v) {
    return (vec){down(7281LL*v.x),
                 down((int64_t)l.sine*v.z - (int64_t)l.cosine*v.y),
                 down(-(int64_t)l.sine*v.y - (int64_t)l.cosine*v.z)};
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

void ehr_focus_start(ehr_focus *f, vec a, vec b) {
    *f = (ehr_focus){.eye={15,2283,3725}, .pitch=-216};
    for (unsigned n=0; n<EHR_HISTORY; ++n) {
        f->history[n][0] = a;
        f->history[n][1] = b;
    }
}

void ehr_focus_step(ehr_focus *f, vec a, vec b) {
    /* Project first, including the independently rounded translation.
     * Both actors already used the previous eye during this tick. */
    lens l = {.sine=ehr_sine(f->pitch), .cosine=ehr_sine(f->pitch+1024)};
    l.height = down(-4706*l.cosine);
    l.tilt = down(-4706*l.sine);
    l.shift = project(l,(vec){-f->eye.x,-f->eye.y,-f->eye.z});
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
    int ticks = 18 - (rate < 0 ? 0 : smaller(rate,12));
    vec d = unproject(l,(vec){h.side/ticks,v.side/ticks,z/ticks});

    /* A steeper view keeps both bodies visible when they are in line.
     * Pivot around their mean depth after the dolly step. */
    int xgap = abs(points[0].x-points[1].x), zgap = abs(points[0].z-points[1].z);
    int goal = -216;
    if (xgap < 2048 && zgap < 3072) {
        int span = ehr_distance((vec){xgap,0,0},(vec){0});
        goal = smaller(goal,-455*(2048-span)/2048);
    }
    int pitch = (f->pitch*(ticks-1)+goal)/ticks;
    int angle = pitch-f->pitch;
    int center = (int)ehr_down((int64_t)points[0].z+points[1].z,1) - z/ticks;
    vec pivot = unproject(l,(vec){0,down((int64_t)ehr_sine(angle)*center),
                                  center + down(-(int64_t)ehr_sine(angle+1024)*center)});
    f->pitch = pitch;
    f->eye.x += move(f,1,d.x,15,10) + pivot.x;
    f->eye.y += move(f,2,d.y,10,3) + pivot.y;
    f->eye.z += move(f,4,d.z,15,10) + pivot.z;
}
