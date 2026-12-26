/* World to camera. All drawing backends use the same geometry, lighting,
 * texture coordinates and order. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "picture.h"
#include <math.h>
#include <stdlib.h>

typedef ehr_vec3 vec;
typedef match_vertex vertex;
enum { NEAR_Z = 136 };

static float unit(float f) { return f < 0 ? 0 : f > 1 ? 1 : f; }
static float follow(float from, float to, float rate) { return from + (to-from)*rate; }

void match_camera(match_view *v, const ehr_duel *d, int cut) {
    ehr_vec a = d->player[0].pelvis, b = d->player[1].pelvis;
    float dx = (float)abs(a.x-b.x), dz = (float)abs(a.z-b.z);
    float x = .5f*(a.x+b.x), z = .5f*(a.z+b.z);
    float y = 993 + fmaxf(0,(float)(a.y+b.y-2450))*.35f;
    float pitch = .333f + .4f*unit((dz - 240)/2500);
    float distance = 4210 + fmaxf(0,dx-2300)*.77f + dz*.51f + (y-993)*.85f;
    float pan = cut ? 1 : .16f;
    v->x = follow(v->x,x,pan);
    v->y = follow(v->y,y,pan);
    v->z = follow(v->z,z,pan);
    v->pitch = follow(v->pitch,pitch,pan);
    v->distance = follow(v->distance,distance,cut ? 1 : distance>v->distance ? .29f : .075f);
    v->focal = 1.19f;
}

typedef struct lens {
    float cx, sy, cy, sx, focal, ox, oy;
    const match_view *v;
} lens;

static vec project(const lens *c, float x, float y, float z) {
    x -= c->v->x;
    y -= c->v->y;
    z -= c->v->z;
    float q = c->sy*x+c->cy*z;
    return (vec){c->cy*x-c->sy*z, -c->cx*y+c->sx*q, c->v->distance-c->cx*q-c->sx*y};
}

static ehr_xy pixel(const lens *c, vec v) {
    float scale = c->focal/v.z;
    return (ehr_xy){c->ox+scale*v.x, c->oy+scale*v.y};
}

static int emit(match_frame *f, vertex p, vertex q, vertex r) {
    if (f->count >= MATCH_FACES*3) return 0;
    f->point[f->count++] = p;
    f->point[f->count++] = q;
    f->point[f->count++] = r;
    return 1;
}

static vertex lerp(vertex a, vertex b, float k) {
    return (vertex){follow(a.x,b.x,k),follow(a.y,b.y,k),follow(a.z,b.z,k),
                    follow(a.u,b.u,k),follow(a.v,b.v,k),
                    {follow(a.color.x,b.color.x,k),follow(a.color.y,b.color.y,k),
                     follow(a.color.z,b.color.z,k)}};
}

/* Long pieces of the floor can extend behind the eye. Clip in camera
 * space before dividing so the same UV is retained at the new edge. */
static int clip(match_frame *f, const lens *c, const vertex *in) {
    vertex v[4], a = in[2];
    unsigned n = 0;
    for (unsigned j = 0; j < 3; ++j) {
        vertex b = in[j];
        if ((a.z < NEAR_Z) != (b.z < NEAR_Z)) {
            v[n] = lerp(a,b,(NEAR_Z-a.z)/(b.z-a.z));
            v[n++].z = NEAR_Z;
        }
        if (b.z >= NEAR_Z) v[n++] = b;
        a = b;
    }
    if (n < 3) return 1;
    for (unsigned j = 0; j < n; ++j) {
        ehr_xy xy = pixel(c,(vec){v[j].x,v[j].y,v[j].z});
        v[j].x = xy.x;
        v[j].y = xy.y;
    }
    return emit(f,v[0],v[1],v[2]) && (n == 3 || emit(f,v[0],v[2],v[3]));
}

/* The spectator sprite repeats across the original 360-wide viewport.
 * Continue the pattern past the edges and pan it slowly with the camera. */
static int stands(match_frame *f, const lens *c) {
    float scale = c->focal / 256.f;
    float size = EHR_STANDS_W*scale;
    float x = fmodf(c->ox - c->v->x*scale*.013f,size) - size;
    float y = fminf(0,(.470f-c->v->pitch)*c->focal - 98*scale);
    for (; x < f->width; x += size) {
        vertex v[4];
        for (unsigned j = 0; j < 4; ++j) {
            float u = j&1 ? EHR_STANDS_W : 0, t = j&2 ? EHR_STANDS_H : 0;
            v[j] = (vertex){x+u*scale,y+t*scale,60000,u,t,{.8f,.84f,.94f}};
        }
        if (!emit(f,v[0],v[1],v[2]) || !emit(f,v[1],v[3],v[2])) return 0;
    }
    return 1;
}

static int ring(match_frame *f, const lens *c, const ehr_arena *r, unsigned layer) {
    for (unsigned i = 0; i < r->count; ++i) {
        const ehr_surface *face = r->face+i;
        if (face->near_side || layer != (face->blend ? MAT_LIGHT : face->textured ? MAT_RING : MAT_PLAIN))
            continue;
        vertex t[3];
        unsigned lo = 255, hi = 0;
        for (unsigned j = 0; j < 3; ++j) {
            unsigned u = face->point[j].u;
            if (u < lo) lo = u;
            if (u > hi) hi = u;
        }
        /* The narrow strips marking the ring are coplanar decals. */
        int line = lo >= 90 && hi <= 127 && hi-lo <= 10;
        for (unsigned j = 0; j < 3; ++j) {
            const ehr_ring_point *p = face->point+j;
            ehr_vec v = p->position;
            if (line && v.y == 0) v.y = 2;
            vec q = project(c,(float)v.x,(float)v.y,(float)v.z);
            float gain = face->textured ? 1.f/128 : 1.f/255;
            t[j] = (vertex){q.x,q.y,q.z,p->u+.5f,p->v+.5f,
                            {gain*p->red,gain*p->green,gain*p->blue}};
        }
        if (!clip(f,c,t)) return 0;
    }
    return 1;
}

static int shadows(match_frame *f, const lens *c, const ehr_combatant *p) {
    const unsigned bone[] = {2,10,18};
    for (unsigned i = 0; i < 3; ++i) {
        ehr_vec v = p->pose.bone[bone[i]].origin;
        float x = (float)(v.x+p->post.x), z = (float)(v.z+p->post.z);
        float opacity = unit(1-(v.y-(i ? 100.f : 1000.f))/(i ? 950.f : 2100.f))*(i ? .60f : .41f);
        if (opacity <= 0) continue;
        float w = i ? 410.f : 1050.f, h = i ? 340.f : 750.f;
        vertex q[4];
        for (unsigned j = 0; j < 4; ++j) {
            float u = j&1 ? 1.f : -1.f, t = j&2 ? 1.f : -1.f;
            vec b = project(c,x+u*w,6.f,z+t*h);
            q[j] = (vertex){b.x,b.y,b.z,u,t,{opacity,0,0}};
        }
        vertex tri[3] = {q[1],q[3],q[2]};
        if (!clip(f,c,q) || !clip(f,c,tri)) return 0;
    }
    return 1;
}

static int fighter(match_frame *f, const lens *c, const match_body *m, const ehr_combatant *p,
                   match_style style) {
    const ehr_part *part = m->suit.mesh.part;
    ehr_pose *view = &f->pose;
    if (!ehr_rig_vertices(&m->suit.rig,&p->pose,part,NULL,p->post,f->xyz,EHR_VERTICES)) return 0;
    int clipped = 0;
    for (unsigned j = 0; j < part->vertices; ++j) {
        float *v = f->xyz[j];
        vec q = project(c,v[0],v[1],v[2]);
        view->camera[j] = q;
        if (q.z < NEAR_Z) clipped = 1;
        else view->screen[j] = pixel(c,q);
    }
    if (style.lighting) ehr_normals(part,view);
    int smooth = style.smooth && m->smooth && !clipped &&
                 ehr_round_joints(part,&m->seams,view,(ehr_xy){c->focal,c->focal});
    for (unsigned i = 0; i < part->triangles; ++i) {
        vertex v[3], mid[3];
        const ehr_face *face = part->face+i;
        for (unsigned j = 0; j < 3; ++j) {
            unsigned k = face->index[j], uv = face->uv[j];
            vec q = view->camera[k];
            vec rgb = style.lighting ? ehr_light(part,view,i,k,m->suit.mesh.character) : (vec){1,1,1};
            v[j] = (vertex){q.x,q.y,q.z,(uv&255)+.5f,(uv>>8)+.5f,rgb};
            if (!clipped) {
                ehr_xy xy = smooth ? view->refined[k] : view->screen[k];
                v[j].x = xy.x;
                v[j].y = xy.y;
            }
        }
        if (clipped) {
            if (!clip(f,c,v)) return 0;
        } else if (!smooth) {
            if (!emit(f,v[0],v[1],v[2])) return 0;
        } else {
            for (unsigned j = 0; j < 3; ++j) {
                ehr_xy xy = view->middle[m->seams.links[i][j]];
                mid[j] = lerp(v[(j+1)%3],v[(j+2)%3],.5f);
                mid[j].x = xy.x;
                mid[j].y = xy.y;
            }
            if (!emit(f,v[0],mid[2],mid[1]) || !emit(f,v[1],mid[0],mid[2]) ||
                !emit(f,v[2],mid[1],mid[0]) || !emit(f,mid[0],mid[1],mid[2])) return 0;
        }
    }
    return 1;
}

int match_submit(match_frame *f, const match_view *v, const match_assets *models,
                 const ehr_duel *d, unsigned width, unsigned height, match_style style) {
    if (!f || !v || !models || !d || !width || !height || width>8192 || height>8192 ||
        !(v->distance>0 && v->focal>0)) return 0;
    f->width = width;
    f->height = height;
    f->count = 0;
    f->filter = style.filter;
    lens c = {cosf(v->pitch),sinf(v->yaw),cosf(v->yaw),sinf(v->pitch),
              v->focal*fminf((float)height,width*.75f),width*.5f,height*.541f,v};
    for (unsigned layer = 0; layer < MAT_TOTAL; ++layer) {
        f->start[layer] = f->count;
        f->surface[layer] = NULL;
        if (layer == MAT_STANDS) {
            f->surface[layer] = &models->stands;
            if (!stands(f,&c)) return 0;
        } else if (layer <= MAT_LIGHT) {
            if (layer != MAT_PLAIN) f->surface[layer] = &models->stage;
            if (!ring(f,&c,&models->ring,layer)) return 0;
        } else if (layer == MAT_SHADOW) {
            if (!shadows(f,&c,d->player) || !shadows(f,&c,d->player+1)) return 0;
        } else {
            const match_body *m = &models->fighter[layer-MAT_P1];
            const ehr_combatant *p = &d->player[layer-MAT_P1];
            if (p->costume != &m->suit) return 0;
            f->surface[layer] = style.hd && m->hd.pixels ? &m->hd : &m->original;
            if (!fighter(f,&c,m,p,style)) return 0;
        }
    }
    f->start[MAT_TOTAL] = f->count;
    return 1;
}
