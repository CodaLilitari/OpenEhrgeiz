/* World to camera. All drawing backends use the same geometry, lighting,
 * texture coordinates and order. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "picture.h"
#include <math.h>
#include <stdlib.h>

typedef ehr_vec3 vec;
typedef match_vertex vertex;
enum { NEAR_Z = 136 };
static const float center_line = .541f;

static float unit(float f) { return f < 0 ? 0 : f > 1 ? 1 : f; }
static float follow(float from, float to, float rate) { return from + (to-from)*rate; }

typedef struct lens {
    float cx, sy, cy, sx, focal, ox, oy;
    const match_view *v;
} lens;

/* Round once after evaluating each angle in double precision. At the
 * Elevator pitch in the sword replay, sinf differs by one float step
 * between the Windows and Linux libraries, shifting filtered colors. */
static lens camera_lens(const match_view *v) {
    return (lens){(float)cos(v->pitch), (float)sin(v->yaw),
                  (float)cos(v->yaw), (float)sin(v->pitch), 1,0,0,v};
}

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

/* Keep both silhouettes clear of the HUD and the edge nearest the camera.
 * Solve the perspective divide for the shortest safe camera distance.
 * Update on simulation ticks so pausing, skipping draws and asking for
 * an extra screenshot all leave the same view. This never drives aim. */
int match_camera(match_view *v, const ehr_duel *d, int cut) {
    ehr_vec a = d->player[0].pelvis, b = d->player[1].pelvis;
    v->yaw = d->stage.angle*(6.2831853f/4096);
    float s = (float)sin(v->yaw), co = (float)cos(v->yaw);
    float dx = fabsf(co*(a.x-b.x)-s*(a.z-b.z)), dz = fabsf(s*(a.x-b.x)+co*(a.z-b.z));
    float lead = fmaxf(0,dz-1800)*.19f;
    float x = .5f*(a.x+b.x) + s*lead, z = .5f*(a.z+b.z) + co*lead;
    float floor_y = .5f*(d->player[0].ground+d->player[1].ground);
    float lift = fmaxf(0,(float)(a.y+b.y-2450)*.5f-floor_y);
    float y = 993 + floor_y + lift;
    float pitch = fmaxf(.333f,-d->stage.pitch*(6.2831853f/4096)) + .4f*unit((dz-240)/2500);
    float distance = 4210 + fmaxf(0,dx-2300)*.77f + dz*.51f + lift*.85f;
    float pan = cut ? 1 : .16f;
    v->x = follow(v->x,x,pan);
    v->y = follow(v->y,y,cut ? 1 : .26f);
    v->z = follow(v->z,z,pan);
    v->pitch = follow(v->pitch,pitch,pan);
    v->focal = 1.19f;
    lens c = camera_lens(v);
    /* Zoom only when the two silhouettes need more room together.
     * Moving the camera along its up vector shifts both projected Y
     * coordinates before division, without changing their depths. */
    /* At 1280 by 720 the usable area runs from y=123 to y=696. */
    float above = (center_line-.171f)/v->focal, below = (.966f-center_line)/v->focal;
    float fit = 0, high = 0, low = 0;
    for (unsigned i=0; i<2; ++i) {
        const ehr_combatant *p = d->player+i;
        const ehr_part *part = p->costume->mesh.part+p->form;
        float xyz[EHR_VERTICES][3];
        if (!ehr_rig_vertices(&p->costume->rig,&p->pose,part,NULL,p->post,xyz,EHR_VERTICES))
            return 0;
        for (unsigned j=0; j<part->vertices; ++j) {
            vec q = project(&c,xyz[j][0],xyz[j][1],xyz[j][2]);
            float depth = v->distance - q.z;
            float across = fabsf(q.x)*v->focal/.84f;
            float minimum = depth + (across>NEAR_Z ? across : NEAR_Z);
            if (minimum>fit) fit = minimum;
            if (depth*above-q.y>high) high = depth*above-q.y;
            if (depth*below+q.y>low) low = depth*below+q.y;
        }
    }
    fit = fmaxf(fit,(high+low)/(above+below));
    distance = fmaxf(distance,fit*1.06f);
    float soft = follow(v->distance,distance,cut ? 1 : distance>v->distance ? .29f : .075f);
    v->distance = fmaxf(fit,soft);
    float shift = fmaxf(high-above*v->distance,fminf(0,below*v->distance-low));
    v->x -= c.sy*c.sx*shift;
    v->y += c.cx*shift;
    v->z -= c.cy*c.sx*shift;
    return 1;
}

static lens portrait(match_view *v, const ehr_combatant *p, unsigned side) {
    float turn = (p->actor.yaw-(side ? 1024 : 3072))*(6.2831853f/4096);
    *v = (match_view){(float)p->actor.origin.x,745.f+p->ground,(float)p->actor.origin.z,
                      .165f,turn + (side ? -.72f : .72f),3800,1};
    return camera_lens(v);
}

/* Fit the complete silhouette once, in the initial stance. Refitting on
 * every frame would make the camera pulse as a fighter breathes. */
int match_preview(match_frame *f, match_assets *models, const ehr_duel *d) {
    for (unsigned i = 0; i < 2; ++i) {
        const ehr_combatant *p = d->player+i;
        const ehr_part *part = p->costume->mesh.part+p->form;
        match_view view;
        lens c = portrait(&view,p,i);
        if (!ehr_rig_vertices(&p->costume->rig,&p->pose,part,NULL,p->post,f->xyz,EHR_VERTICES))
            return 0;
        float left=1e6f, right=-1e6f, top=1e6f, bottom=-1e6f;
        for (unsigned j = 0; j < part->vertices; ++j) {
            const float *v = f->xyz[j];
            vec q = project(&c,v[0],v[1],v[2]);
            if (q.z < NEAR_Z) return 0;
            ehr_xy xy = pixel(&c,q);
            left = fminf(left,xy.x);
            right = fmaxf(right,xy.x);
            top = fminf(top,xy.y);
            bottom = fmaxf(bottom,xy.y);
        }
        if (right<=left || bottom<=top) return 0;
        float focal = fminf(1.23f,fminf(.45f/(right-left),.56f/(bottom-top)));
        models->fighter[i].preview = (vec){(left+right)*.5f,bottom,focal};
    }
    return 1;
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

/* The backdrop repeats across the original 360-wide viewport.
 * Continue the pattern past the edges and pan it slowly with the camera. */
static int stands(match_frame *f, const lens *c) {
    float scale = c->focal / 256.f;
    float w = (float)f->surface[MAT_STANDS]->width;
    float h = (float)f->surface[MAT_STANDS]->height;
    float size = w*scale;
    float x = fmodf(c->ox - c->v->x*scale*.013f,size) - size;
    float y = fminf(0,(.470f-c->v->pitch)*c->focal - 98*scale);
    /* A high pitch reveals more of the floor. Keep the skyline behind
     * the platform as the two players separate on a wide screen. */
    y = fmaxf(y, .50f*f->height - h*scale);
    for (; x < f->width; x += size) {
        vertex v[4];
        for (unsigned j = 0; j < 4; ++j) {
            float u = j&1 ? w : 0, t = j&2 ? h : 0;
            v[j] = (vertex){x+u*scale,y+t*scale,60000,u,t,{.8f,.84f,.94f}};
        }
        if (!emit(f,v[0],v[1],v[2]) || !emit(f,v[1],v[3],v[2])) return 0;
    }
    return 1;
}

static int ring(match_frame *f, const lens *c, const ehr_arena *r, unsigned layer,
                const ehr_stage *stage, unsigned tick) {
    for (unsigned i = 0; i < r->count; ++i) {
        const ehr_surface *face = r->face+i;
        /* The front rails cross the players' silhouettes on a wide
         * shot. Draw these through a separate translucent pass. Member
         * 12 also holds scenery beyond the rail on several courses. */
        unsigned part = face->part;
        int rail = part == 6 || (stage->index == EHR_ROOF && (part == 5 || part == 9)) ||
                   (stage->index == EHR_HONG_KONG && part == 5) ||
                   (part == 12 && stage->index != EHR_HONG_KONG &&
                    (stage->index != EHR_AIRSHIP || face->point[0].group != 1) &&
                    (stage->index != EHR_ELEVATOR || face->point[0].group != 1));
        if (layer != (rail ? MAT_RAIL : face->blend == 2 ? MAT_DIM : face->blend ? MAT_LIGHT :
                      face->textured ? MAT_RING : MAT_PLAIN)) continue;
        vertex t[3];
        for (unsigned j = 0; j < 3; ++j) {
            const ehr_ring_point *p = face->point+j;
            ehr_vec v = ehr_ring_at(r,p,tick);
            vec q = project(c,(float)v.x,(float)v.y,(float)v.z);
            q.x *= face->depth_scale;
            q.y *= face->depth_scale;
            q.z *= face->depth_scale;
            float gain = face->textured ? 1.f/128 : 1.f/255;
            t[j] = (vertex){q.x,q.y,q.z,p->u+.5f,p->v+.5f,
                            {gain*p->red,gain*p->green,gain*p->blue}};
        }
        if (!clip(f,c,t)) return 0;
    }
    return 1;
}

static int shadows(match_frame *f, const lens *c, const ehr_combatant *p) {
    const unsigned bone[] = {2,10,18,38,44};
    for (unsigned i = 0; i < (p->costume->rig.quadruped ? 5u : 3u); ++i) {
        ehr_vec v = p->pose.bone[bone[i]].origin;
        float x = (float)(v.x+p->post.x), z = (float)(v.z+p->post.z);
        float opacity = unit(1-(v.y-p->ground-(i ? 100.f : 1000.f))/(i ? 950.f : 2100.f))*(i ? .60f : .41f);
        if (opacity <= 0) continue;
        float w = i ? 410.f : 1050.f, h = i ? 340.f : 750.f;
        vertex q[4];
        for (unsigned j = 0; j < 4; ++j) {
            float u = j&1 ? 1.f : -1.f, t = j&2 ? 1.f : -1.f;
            vec b = project(c,x+u*w,p->ground+6.f,z+t*h);
            q[j] = (vertex){b.x,b.y,b.z,u,t,{opacity,0,0}};
        }
        vertex tri[3] = {q[1],q[3],q[2]};
        if (!clip(f,c,q) || !clip(f,c,tri)) return 0;
    }
    return 1;
}

static int fighter(match_frame *f, const lens *c, const match_body *m, const ehr_combatant *p,
                   match_style style) {
    const ehr_part *part = m->suit.mesh.part+p->form;
    const ehr_topology *seams = m->seams+p->form;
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
    int smooth = style.smooth && m->smooth[p->form] && !clipped &&
                 ehr_round_joints(part,seams,view,(ehr_xy){c->focal,c->focal});
    for (unsigned i = 0; i < part->triangles; ++i) {
        vertex v[3], mid[3];
        const ehr_face *face = part->face+i;
        for (unsigned j = 0; j < 3; ++j) {
            unsigned k = face->index[j], uv = face->uv[j];
            vec q = view->camera[k];
            vec rgb = style.lighting ? ehr_light(part,view,i,k,m->suit.mesh.character) : (vec){1,1,1};
            v[j] = (vertex){q.x,q.y,q.z,(uv&255)+.5f,(uv>>8)+.5f,rgb};
            uint32_t solid = part->solid[i];
            if (solid) {
                /* Texture U is always nonnegative. Mark flat polygons
                 * before subdivision so both backends keep their tint. */
                v[j].u = -1;
                v[j].color.x *= ((solid>>16)&255)/255.f;
                v[j].color.y *= ((solid>>8)&255)/255.f;
                v[j].color.z *= (solid&255)/255.f;
            }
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
                ehr_xy xy = view->middle[seams->links[i][j]];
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

static vertex point(vec p, float x, float y, float z, vec tint) {
    return (vertex){p.x+x,p.y+y,p.z+z,-1,0,tint};
}

/* A camera-facing ribbon, with independent depth at each end so that
 * an arm can pass in front of the cord or the tail of a projectile. */
static int ribbon(match_frame *f, const lens *c, vec from, vec to, float a, float b,
                  vec start, vec end) {
    float x = to.y-from.y, y = from.x-to.x;
    float length = sqrtf(x*x+y*y);
    if (length < 1) return 1;
    x /= length;
    y /= length;
    vertex p = point(from,a*x,a*y,0,start), q = point(from,-a*x,-a*y,0,start);
    vertex r = point(to,b*x,b*y,0,end), s = point(to,-b*x,-b*y,0,end);
    return clip(f,c,(vertex[]){p,q,r}) && clip(f,c,(vertex[]){r,q,s});
}

static int radial(match_frame *f, const lens *c, vec at, float radius, float phase,
                  unsigned count, float inset, vec center, vec edge) {
    vertex p = point(at,0,0,-radius*.32f,center);
    vertex q = point(at,cosf(phase)*radius,sinf(phase)*radius,0,edge);
    for (unsigned k=1; k<=count; ++k) {
        float angle = phase + 6.2831853f*k/count, r = k&1 ? radius*inset : radius;
        vertex t = point(at,cosf(angle)*r,sinf(angle)*r,0,edge);
        if (!clip(f,c,(vertex[]){p,q,t})) return 0;
        q = t;
    }
    return 1;
}

/* Native effects use the simulation's emission and impact positions.
 * Solid geometry writes depth. Light is added after the two fighters. */
static int effect(match_frame *f, const lens *c, const ehr_duel *d, unsigned i,
                  const ehr_projectile *s, int light) {
    if (!s->duration && !s->flash) return 1;
    if (s->mode == EHR_MINE && s->duration && !ehr_projectile_launched(s)) return 1;
    ehr_vec v = ehr_projectile_position(s);
    vec at = project(c,v.x,v.y,v.z);
    float phase = .27f*(float)(d->elapsed%120);
    vec black = {0}, white = {1,.97f,.85f}, tint;
    switch (s->source) {
    case 8: { /* Yoko */
        /* Her airborne charges travel independently of the wrist. */
        if (s->mode == EHR_BOMB) {
            tint = s->radius ? (vec){1,.23f,.15f} : (vec){1,.63f,.12f};
            break;
        }
        const ehr_combatant *p = d->player+i;
        ehr_vec hand = p->pose.bone[44].origin;
        vec wrist = project(c,hand.x+p->post.x,hand.y+p->post.y,hand.z+p->post.z);
        if (light) {
            /* A luminous fan follows the outward cast. Shorten it near
             * the wrist and stop the sweep when the cord catches. */
            float span = unit((float)s->age/6);
            if (!s->returning && !s->caught && s->age > 1) {
                vec tail = project(c,v.x-s->velocity.x*2.4f*span,v.y-s->velocity.y*2.4f*span,
                                   v.z-s->velocity.z*2.4f*span);
                vec along = {follow(at.x,wrist.x,.40f),follow(at.y,wrist.y,.40f),
                             follow(at.z,wrist.z,.40f)};
                vertex a = point(at,0,0,-3,(vec){.53f,.40f,.14f});
                vertex b = point(along,0,0,-3,(vec){.04f,.33f,.16f});
                vertex c1 = point(tail,0,0,-3,(vec){.31f,.07f,.06f});
                if (!clip(f,c,(vertex[]){a,b,c1})) return 0;
            }
            at.z -= 105;
            return radial(f,c,at,s->caught ? 225 : 173,phase,16,1,(vec){.87f,.64f,.30f},black);
        }
        if (!ribbon(f,c,wrist,at,5,4,white,white)) return 0;
        if (!radial(f,c,at,89,phase,16,1,(vec){1,.38f,.14f},(vec){.51f,.04f,.10f})) return 0;
        at.z -= 25;
        return radial(f,c,at,53,phase,12,1,white,(vec){1,.59f,.13f});
    }
    case 6: case 16: tint = (vec){.26f,.63f,.95f}; break;
    case 11: tint = (vec){.22f,.94f,.79f}; break;
    case 12: tint = (vec){1,.22f,.11f}; break;
    default: tint = (vec){1,.52f,.09f}; break;
    }
    if (s->flash) {
        if (!light) return 1;
        float t = s->flash/8.f;
        at.z -= 126;
        return radial(f,c,at,400-180*t,phase,20,1,
                      (vec){t*tint.x,t*tint.y,t*tint.z},black) &&
               radial(f,c,at,530-220*t,-phase,16,.16f,(vec){t,t,t},black);
    }
    int star = s->source == 6 || s->source == 16;
    if (!light) {
        if (star) return radial(f,c,at,172,phase,8,.34f,white,(vec){.22f,.35f,.55f});
        return radial(f,c,at,73,phase,12,1,white,tint);
    }
    ehr_vec u = s->velocity;
    float scale = fminf(1.6f,415.f/fmaxf(1,sqrtf((float)u.x*u.x+(float)u.y*u.y+(float)u.z*u.z)));
    vec tail = project(c,v.x-u.x*scale,v.y-u.y*scale,v.z-u.z*scale);
    at.z -= 48;
    return radial(f,c,at,star ? 124 : 193,phase,20,1,tint,black) &&
           ribbon(f,c,at,tail,star ? 27 : 65,1,tint,black);
}

static int effects(match_frame *f, const lens *c, const ehr_duel *d, int light) {
    for (unsigned i=0; i<2; ++i)
        for (unsigned j=0; j<EHR_SHOTS; ++j)
            if (!effect(f,c,d,i,&d->shot[i][j],light)) return 0;
    return 1;
}

int match_submit(match_frame *f, const match_view *v, const match_assets *models,
                 const ehr_duel *d, unsigned width, unsigned height, match_style style) {
    if (!f || !v || !models || !d || !d->player[0].costume || !d->player[1].costume ||
        !width || !height || width>8192 || height>8192 ||
        !(v->distance>0 && v->focal>0)) return 0;
    f->width = width;
    f->height = height;
    f->count = 0;
    f->filter = style.filter;
    f->preview = style.preview;
    lens c = camera_lens(v);
    c.focal = v->focal*fminf((float)height,width*.75f);
    c.ox = width*.5f;
    c.oy = height*center_line;
    /* Frame each preview in the open space beside the menu. Keep
     * shadows in the same view, without moving the actors in the duel. */
    lens side[2] = {c,c};
    match_view setup[2];
    if (style.preview) {
        for (unsigned i = 0; i < 2; ++i) {
            vec fit = models->fighter[i].preview;
            side[i] = portrait(&setup[i],d->player+i,i);
            side[i].focal = height*fit.z;
            side[i].ox = width*(i ? .84f : .16f) - fit.x*side[i].focal;
            side[i].oy = height*.76f - fit.y*side[i].focal;
        }
    }
    for (unsigned layer = 0; layer < MAT_TOTAL; ++layer) {
        f->start[layer] = f->count;
        f->surface[layer] = NULL;
        if (layer == MAT_STANDS) {
            if (!models->stands.pixels) continue;
            f->surface[layer] = &models->stands;
            if (!stands(f,&c)) return 0;
        } else if (layer <= MAT_DIM || layer == MAT_RAIL) {
            if (style.preview && layer == MAT_RAIL) continue;
            if (layer != MAT_PLAIN) f->surface[layer] = &models->stage;
            if (!ring(f,&c,&models->ring,layer,&d->stage,EHR_LEAD_IN+d->elapsed)) return 0;
            if (!style.preview && layer == MAT_PLAIN &&
                !effects(f,&c,d,0)) return 0;
        } else if (layer == MAT_SHADOW) {
            if (!shadows(f,&side[0],d->player) || !shadows(f,&side[1],d->player+1)) return 0;
        } else if (layer == MAT_SPARK) {
            if (!style.preview && !effects(f,&c,d,1)) return 0;
        } else {
            const match_body *m = &models->fighter[layer-MAT_P1];
            const ehr_combatant *p = &d->player[layer-MAT_P1];
            if (p->costume != &m->suit) return 0;
            f->surface[layer] = style.hd && m->hd.pixels ? &m->hd : &m->original;
            if (!fighter(f,&side[layer-MAT_P1],m,p,style)) return 0;
        }
    }
    f->start[MAT_TOTAL] = f->count;
    return 1;
}
