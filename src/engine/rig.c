/* Independent fixed-point solver for DreamFactory combat bodies.
 * Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "rig.h"
#include "blend.h"
#include "contact.h"
#include "numeric.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef ehr_vec vec;
typedef ehr_axes axes;
typedef ehr_joint joint;

static vec read_point(const uint8_t *p) {
    return (vec){ehr_s16(ehr_u16(p)), ehr_s16(ehr_u16(p + 2)), ehr_s16(ehr_u16(p + 4))};
}

static int lengths(const vec *v) {
    for (unsigned i = 0; i < 2; ++i) {
        unsigned leg = 3 + 4*i, arm = 14 + 4*i;
        if (v[leg].x <= 0 || v[leg + 1].x <= 0 || v[arm].x <= 0 || v[arm + 1].x <= 0)
            return 0;
    }
    return v[11].x > 0;
}

int ehr_rig_read(ehr_bytes data, ehr_bytes model, ehr_bytes properties, ehr_rig *out) {
    static const uint8_t supported[] = {
        2, 3, 6, 7, 8, 10, 14, 15, 16, 18, 34, 35, 36, 38, 40, 41, 42, 44, 47, 66
    };
    static const uint8_t additional[] = {5,13,33,39,43,46,58,59,62,65,68,69};
    static const uint8_t animal[] = {
        2,3,4,5,6,7,8,10,12,13,14,15,16,18,20,21,22,23,24,25,
        34,35,36,38,40,41,42,44,46,47,48,49,50,51
    };
    if (!out || !data.data || data.length < EHR_EZ_DATA_BYTES ||
        !model.data || model.length < 40 || !properties.data || properties.length < 16 ||
        !ehr_u32(properties.data) || ehr_u32(properties.data) > 17 ||
        ehr_u32(model.data + 8) != 0x90010000 ||
        ehr_u32(model.data + 28) != UINT32_C(0xfffffffc)) return 0;
    size_t size = ehr_u32(model.data + 32);
    if (size < 12 || size > model.length - 28 || (size & 3)) return 0;
    memset(out, 0, sizeof *out);
    out->quadruped = ehr_u32(properties.data) == 12;
    const uint8_t *p = model.data + 36, *end = model.data + 28 + size;
    unsigned height = 0, bones = 0, seen = 0;
    while (end - p >= 8) {
        unsigned tag = ehr_u32(p), length = ehr_u32(p + 4);
        if (length < 8 || (length & 3) || length > (size_t)(end - p)) return 0;
        if (tag == 1 || tag == 2 || tag == 8) {
            if (seen & (1u << tag)) return 0;
            seen |= 1u << tag;
        }
        if (tag == 1) {
            if (length != 8 + 8*EHR_BIND_POINTS) return 0;
            for (unsigned i = 0; i < EHR_BIND_POINTS; ++i) out->bind[i] = read_point(p + 8 + 8*i);
        } else if (tag == 2) {
            if (length != 12) return 0;
            height = ehr_u32(p + 8);
        } else if (tag == 8) {
            if (out->quadruped ? length != 44 : (length != 36 && length != 32)) return 0;
            for (unsigned i = 8; i < length; ++i) {
                unsigned id = p[i];
                if (!id) continue;
                if (id >= EHR_BONES || out->used[id]) return 0;
                out->used[id] = 1;
                ++bones;
            }
        }
        p += length;
    }
    /* Some outfits omit bindings to intermediate joints. The pose
     * solver still computes them when a child needs the transform. */
    if (end - p != 4 || ehr_u32(p) || !(seen & 2) || !height || height > 65535) return 0;
    if (out->quadruped) {
        if (bones != sizeof animal) return 0;
        for (unsigned i = 0; i < sizeof animal; ++i)
            if (!out->used[animal[i]]) return 0;
        /* US EZ00 0x80049c84 saves the four paw offsets in the
         * unscaled bind pose. The visible model uses shorter limbs. */
        for (unsigned limb = 0; limb < 4; ++limb) {
            unsigned start = (limb < 2 ? 2 : 12) + 4*(limb&1);
            vec v = limb < 2 ? (vec){0} : out->bind[26+(limb&1)];
            for (unsigned j = start; j < start+4; ++j) {
                v.x += out->bind[j].x;
                v.y += out->bind[j].y;
                v.z += out->bind[j].z;
            }
            out->paw[limb] = v;
        }
        /* 0x80026244 uses the model height and unit before the
         * normal quadruped height takes over on a round change. */
        unsigned unit = ehr_u32(properties.data + 12);
        if (!unit) return 0;
        out->model_height = (unsigned)((uint64_t)(height*256/unit)*3276 >> 12);
        if (!out->model_height || out->model_height > 1024) return 0;
        memcpy(out->unscaled,out->bind,sizeof out->bind);
        /* Django's actor scales the bind offsets before rotating them. */
        for (unsigned i = 0; i < EHR_BIND_POINTS; ++i) {
            vec v = out->bind[i];
            out->bind[i] = (vec){(int)ehr_down(v.x*3276,12), (int)ehr_down(v.y*3276,12),
                                 (int)ehr_down(v.z*3276,12)};
        }
        out->height = (height*3276 >> 12)/40;
        return out->height && out->height <= 1024 && lengths(out->bind);
    }
    unsigned count = sizeof supported;
    for (unsigned i = 0; i < sizeof additional; ++i) count += out->used[additional[i]];
    if (bones != count) return 0;
    for (unsigned i = 0; i < sizeof supported; ++i)
        if (!out->used[supported[i]]) return 0;
    for (unsigned i = 0; i < 20; ++i)
        out->standard[i] = read_point(data.data + (0xd2538 - EHR_EZ_DATA_OFFSET) + i*8);
    unsigned unit = ehr_u32(properties.data + 12);
    if (!unit) return 0;
    out->height = height * 256 / unit;
    return out->height && out->height <= 1024 && lengths(out->standard) && lengths(out->bind);
}

static vec add(vec a, vec b) { return (vec){a.x + b.x, a.y + b.y, a.z + b.z}; }
static vec sub(vec a, vec b) { return (vec){a.x - b.x, a.y - b.y, a.z - b.z}; }

static int32_t q12(int64_t n) { return (int32_t)ehr_down(n, 12); }

static int64_t dot(const int16_t *row, vec v) {
    return (int64_t)row[0]*v.x + (int64_t)row[1]*v.y + (int64_t)row[2]*v.z;
}

static vec rotate(axes a, vec v) {
    return (vec){q12(dot(a.row[0], v)), q12(dot(a.row[1], v)), q12(dot(a.row[2], v))};
}

static axes transpose(axes a) {
    axes t;
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j) t.row[i][j] = a.row[j][i];
    return t;
}

static vec cross(vec a, vec b) {
    return (vec){q12((int64_t)a.y*b.z - (int64_t)a.z*b.y),
                 q12((int64_t)a.z*b.x - (int64_t)a.x*b.z),
                 q12((int64_t)a.x*b.y - (int64_t)a.y*b.x)};
}

static axes turn(axes m, unsigned axis, int s, int c) {
    unsigned x = (axis + 1) % 3, y = (axis + 2) % 3;
    for (unsigned i = 0; i < 3; ++i) {
        int a = m.row[i][x], b = m.row[i][y];
        m.row[i][x] = ehr_s16(q12((int64_t)a*c + (int64_t)b*s));
        m.row[i][y] = ehr_s16(q12((int64_t)b*c - (int64_t)a*s));
    }
    return m;
}

int ehr_sine(unsigned angle) {
    return (int)lround(4096.0*sin((angle & 4095u)*(3.14159265358979323846/2048.0)));
}

static axes angle(axes m, unsigned axis, int value) {
    unsigned a = (unsigned)value & 4095;
    return a ? turn(m, axis, ehr_sine(a), ehr_sine(a + 1024)) : m;
}

static axes euler(axes m, const int16_t *r) {
    return angle(angle(angle(m, 2, r[2]), 1, r[1]), 0, r[0]);
}

/* Normalize with a seven/eight-bit mantissa. Keeping the two truncations
 * separate matters at the elbows and near full extension. */
static unsigned root(uint64_t n) {
    unsigned v = (unsigned)sqrt((double)n);
    while ((uint64_t)v*v > n) --v;
    while ((uint64_t)(v + 1)*(v + 1) <= n) ++v;
    return v;
}

static int magnitude(uint64_t squared, vec *unit) {
    if (!squared) return 0;
    unsigned power = 0;
    for (uint64_t n = squared; n >= 4; n >>= 2) ++power;
    unsigned index = power < 3 ? (unsigned)(squared << (6 - 2*power)) :
                                (unsigned)(squared >> (2*power - 6));
    if (unit) {
        int inv = (int)root((UINT64_C(1) << 30)/index);
        unit->x = (int)ehr_down((int64_t)unit->x*inv, power);
        unit->y = (int)ehr_down((int64_t)unit->y*inv, power);
        unit->z = (int)ehr_down((int64_t)unit->z*inv, power);
    }
    return (int)(((uint64_t)root(index*262144u) << power) >> 12);
}

static uint64_t square(int x) { return (uint64_t)((int64_t)x*x); }

int ehr_sqrt_q6(unsigned value) {
    return magnitude((uint64_t)value << 12, NULL);
}

int ehr_distance(ehr_vec a, ehr_vec b) {
    vec v = sub(a, b);
    return magnitude(square(v.x) + square(v.y) + square(v.z), NULL);
}

static int normalize(vec *v) {
    return magnitude(square(v->x) + square(v->y) + square(v->z), v);
}

ehr_vec ehr_unit(ehr_vec v) {
    normalize(&v);
    return v;
}

static axes aim(axes m, vec target, int *radius) {
    vec v = rotate(transpose(m), target);
    vec xy = {v.x, v.y, 0};
    vec xz = {normalize(&xy), v.z, 0};
    int d = normalize(&xz);
    if (radius) *radius = d;
    if (xy.x || xy.y) m = turn(m, 2, xy.y, xy.x);
    return d ? turn(m, 1, -xz.y, xz.x) : m;
}

static int bend_cosine(int64_t n, int64_t denominator) {
    if (denominator < 2) return 4096;
    int64_t c = n * 1024 / (denominator / 2);
    return c > 4096 ? 4096 : c < -4096 ? -4096 : (int)c;
}

static int bend_sine(int c) { return magnitude(4096u*4096u - square(c), NULL); }

/* The authored target lives on the common skeleton. The first rotation
 * places the distal segment. A second turn gives the proximal segment. */
static void limb(axes m, vec target, int upper, int lower, int arm, axes *proximal, axes *distal) {
    int r;
    m = aim(m, target, &r);
    if (r >= upper + lower) {
        *proximal = *distal = m;
        return;
    }
    int gap = upper > lower ? upper - lower : lower - upper;
    if (r < gap) r = gap;
    int64_t rr = (int64_t)r*r, aa = (int64_t)upper*upper, bb = (int64_t)lower*lower;
    int c = bend_cosine(rr + bb - aa, (int64_t)r*lower);
    int k = bend_cosine(rr - aa - bb, (int64_t)upper*lower);
    int direction = arm ? 1 : -1;
    *distal = turn(m, 2, direction*bend_sine(c), c);
    *proximal = turn(*distal, 2, -direction*bend_sine(k), k);
}

static vec row(axes a, unsigned i) {
    return (vec){a.row[i][0], a.row[i][1], a.row[i][2]};
}

static vec first_column(axes a) { return (vec){a.row[0][0], a.row[1][0], a.row[2][0]}; }

static int offset(int v, int excess, int weight) {
    return (int)ehr_down(ehr_down((int64_t)v*excess, 8)*weight, 16);
}

/* A separate rigid piece covers each seam. The source adds pairs of packed
 * halfwords, so a carry from the first component reaches the second one. */
static joint seam(joint a, joint b, int limit, int weight) {
    axes mix = {0};
    for (unsigned i = 0; i < 6; i += 2) {
        unsigned p = i/3, q = i%3, u = (i + 1)/3, v = (i + 1)%3;
        unsigned low = (unsigned)(uint16_t)a.axes.row[p][q] + (uint16_t)b.axes.row[p][q];
        mix.row[p][q] = ehr_s16(low);
        mix.row[u][v] = ehr_s16(a.axes.row[u][v] + b.axes.row[u][v] + (int)(low >> 16));
    }
    vec y = row(mix, 1), z = cross(row(mix, 0), y);
    joint result = b;
    /* A folded elbow can cancel both first columns exactly. The US
     * joint retains the normalized middle row and zero cross products. */
    normalize(&y);
    normalize(&z);
    vec x = cross(y, z);
    result.axes = (axes){{{ehr_s16(x.x), ehr_s16(x.y), ehr_s16(x.z)},
                          {ehr_s16(y.x), ehr_s16(y.y), ehr_s16(y.z)},
                          {ehr_s16(z.x), ehr_s16(z.y), ehr_s16(z.z)}}};
    if (weight) {
        vec d = sub(first_column(b.axes), first_column(a.axes));
        int excess = magnitude(square(d.x) + square(d.y) + square(d.z), NULL) - limit;
        if (excess > 0) {
            result.origin = add(b.origin, (vec){offset(d.x, excess, weight), offset(d.y, excess, weight),
                                                offset(d.z, excess, weight)});
        }
    }
    return result;
}

/* The two waist attachments blend the same axes in opposite proportions.
 * Unlike the knee and elbow joints, their halfwords are summed separately. */
static joint waist(joint hip, joint torso, int high) {
    joint a = {0}, b = {0};
    b.origin = torso.origin;
    for (unsigned i = 0; i < 2; ++i)
        for (unsigned j = 0; j < 3; ++j) {
            int h = hip.axes.row[i][j], t = torso.axes.row[i][j];
            b.axes.row[i][j] = ehr_s16(high ? (int)ehr_down(h,1)+t : h+(int)ehr_down(t,1));
        }
    return seam(a,b,0,0);
}

static axes look(axes m, const ehr_actor *actor) {
    m = angle(m, 2, (int)ehr_down(actor->look_z, 1));
    return angle(m, 1, (int)ehr_down(actor->look_y, 1));
}

static int in_bounds(vec v) {
    const int limit = 1000000;
    return v.x >= -limit && v.x <= limit && v.y >= -limit && v.y <= limit &&
           v.z >= -limit && v.z <= limit;
}

/* Torso tracking acts in world space after the common arm solve. A packed
 * negative sine contributes an extra -1 to the last row's middle term. */
static axes swivel(axes m, ehr_tracking direction) {
    int s = direction.sine, c = direction.cosine;
    if (!s && c == 4096) return m;
    for (unsigned i = 0; i < 3; ++i) {
        int x = m.row[0][i], y = m.row[1][i], z = m.row[2][i];
        m.row[0][i] = ehr_s16(q12((int64_t)x*c + (int64_t)z*s));
        m.row[2][i] = ehr_s16(q12((int64_t)z*c - (int64_t)x*s - (s > 0 ? y : 0)));
    }
    return m;
}

int ehr_rig_pose(const ehr_rig *rig, const ehr_sample *sample, const ehr_actor *actor,
                 ehr_skeleton *out) {
    ehr_targets targets;
    return ehr_rig_targets(rig, sample, actor, &targets) && ehr_rig_solve(rig, &targets, actor, out);
}

int ehr_rig_place(const ehr_sample *sample, const ehr_actor *actor, ehr_targets *out) {
    return ehr_rig_targets(NULL, sample, actor, out);
}

int ehr_rig_targets(const ehr_rig *rig, const ehr_sample *sample, const ehr_actor *actor,
                    ehr_targets *out) {
    if (!sample || !actor || !out || !in_bounds(actor->origin)) return 0;
    int s = ehr_sine((unsigned)actor->yaw), c = ehr_sine((unsigned)actor->yaw + 1024);
    unsigned count = rig && rig->quadruped ? 1 : 6;
    memset(out, 0, sizeof *out);
    for (unsigned i = 0; i < count; ++i) {
        const int16_t *p = sample->channel + 3*i;
        vec v = {q12(c*p[0]) + q12(s*p[2]), p[1], q12(c*p[2]) - q12(s*p[0])};
        out->point[i] = add(actor->origin, v);
    }
    memcpy(out->rotation, sample->channel + 3*count, (EHR_CHANNELS-3*count)*sizeof(int16_t));
    return 1;
}

static axes head_axes(axes m) {
    for (unsigned i = 0; i < 3; ++i) {
        int16_t *r = m.row[i], x = r[0], y = r[1];
        r[0] = ehr_s16(-r[2]);
        r[1] = x;
        r[2] = ehr_s16(-y);
    }
    return m;
}

static axes facing_axes(int yaw) {
    int s = ehr_sine((unsigned)yaw), c = ehr_sine((unsigned)yaw + 1024);
    /* Each signed term spills into the next packed entry when negative.
     * Target points instead round each product separately. */
    return (axes){{{(int16_t)c, (int16_t)-(c < 0), (int16_t)s},
                   {(int16_t)-(s < 0), 4096, 0},
                   {(int16_t)-s, (int16_t)-(s > 0), (int16_t)c}}};
}

/* US EZ00 0x80044e50 reads this unscaled anchor when the previous
 * opponent is a quadruped. World yaw and translation have been reset. */
ehr_vec ehr_rig_reset_neck(const ehr_rig *rig, const ehr_targets *previous) {
    axes base = euler(facing_axes(0),previous->rotation);
    axes spine = euler(base,previous->rotation+18);
    return rotate(spine,rig->unscaled[11]);
}

void ehr_rig_staff(ehr_skeleton *pose, int yaw, const int16_t rotation[3]) {
    if (!pose || !rotation) return;
    axes world = {{{4096,0,0},{0,4096,0},{0,0,4096}}};
    pose->bone[44].axes = euler(angle(world,1,yaw),rotation);
}

static ehr_tracking tracking(int twist) {
    return (ehr_tracking){(int16_t)ehr_sine((unsigned)twist + 1024),
                          (int16_t)ehr_sine((unsigned)twist)};
}

static int limit(int v, int max) { return v < -max ? -max : v > max ? max : v; }

static int inclination(const ehr_contact_table *table, int y, int x) {
    int a = ehr_heading(table, -y, -x);
    /* US EZ00 0x800b1dbc applies the sign after its octant lookup.
     * The first bucket can round a small negative angle to -2048. */
    return a > 2048 || (a == 2048 && y < 0) ? a - 4096 : a;
}

static void look_at(const ehr_contact_table *table, ehr_actor *actor, axes basis, vec delta) {
    vec to_body = rotate(transpose(basis), delta);
    int z = inclination(table, to_body.y, to_body.x);
    int y = inclination(table, -to_body.z, magnitude(square(to_body.x) + square(to_body.y), NULL));
    actor->look_z = limit(actor->look_z + limit(z - actor->look_z, 64), 768);
    actor->look_y = limit(actor->look_y + limit(y - actor->look_y, 16), 512);
}

static vec scaled_root(const ehr_rig *rig, const ehr_actor *actor, vec p) {
    if (actor->absolute_y) return p;
    int dy = p.y - actor->origin.y;
    p.y = actor->origin.y + (int)ehr_down((int64_t)dy*rig->height, 8);
    return p;
}

int ehr_rig_face(const ehr_contact_table *table, const ehr_rig *rig, const ehr_targets *targets,
                 const ehr_skeleton *opponent, const ehr_tracking *cache, int blending, ehr_vec eye,
                 ehr_actor *actor) {
    if (!table || !rig || !targets || !opponent || !actor || !cache ||
        !in_bounds(eye) || !in_bounds(actor->origin) || !in_bounds(targets->point[0]) ||
        !in_bounds(targets->point[3]) || !in_bounds(opponent->bone[2].origin) ||
        !in_bounds(opponent->bone[46].origin) || actor->twist < -512 || actor->twist > 512 ||
        actor->look_y < -512 || actor->look_y > 512 ||
        actor->look_z < -768 || actor->look_z > 768) return 0;
    if (actor->aim != EHR_LOCKED) {
        actor->look_z -= (int)ehr_down(actor->look_z, 3);
        actor->look_y -= (int)ehr_down(actor->look_y, 3);
        actor->twist = blending ? actor->twist - (int)ehr_down(actor->twist, 3) : 0;
        return 1;
    }
    const int16_t *rot = targets->rotation;
    vec root = targets->point[0];
    axes base = euler(facing_axes(actor->yaw), rot);
    vec pelvis = scaled_root(rig, actor, root);
    if (rig->quadruped) {
        axes spine = euler(base, rot + 3*6);
        vec neck = add(pelvis, rotate(spine, rig->bind[11]));
        axes gaze = angle(euler(spine, rot + 3*7), 1, -430);
        look_at(table, actor, gaze, sub(opponent->bone[2].origin, neck));
        return 1;
    }
    if (actor->transformed) {
        axes spine = aim(euler(base, rot + 3*6), sub(targets->point[3], root), NULL);
        vec neck = add(pelvis, rotate(spine, (vec){rig->bind[11].x, 0, 0}));
        axes gaze = angle(euler(swivel(spine, *cache), rot + 3*7), 1, -910);
        actor->twist = 0;
        look_at(table, actor, gaze, sub(opponent->bone[2].origin, neck));
        return 1;
    }
    vec to_neck = rotate(transpose(base), sub(opponent->bone[46].origin, root));
    int angle = actor->twist;
    if (to_neck.z < 0) {
        angle = (int)ehr_down(inclination(table, -to_neck.x, -to_neck.z), 1);
    } else {
        /* At the rear limit the character faces the viewing side. Retain
         * the last twist when the camera looks straight across the body. */
        vec view = rotate(transpose(euler(base,rot+3*6)), sub(eye,root));
        if (view.x < 0 && (abs(actor->twist) < 496 || -view.x < 4*abs(view.z)))
            angle = view.z > 0 ? -512 : 512;
    }
    actor->twist += limit(limit(angle, 512) - actor->twist, 92 - abs(actor->twist)/8);
    axes spine = aim(euler(base, rot + 3*6), sub(targets->point[3], root), NULL);
    ehr_tracking twist = tracking(actor->twist);
    vec neck = add(pelvis, rotate(swivel(spine, twist), (vec){rig->bind[11].x, 0, 0}));
    axes head = euler(swivel(spine, actor->twist ? twist : *cache), rot + 3*7);
    look_at(table, actor, head, sub(opponent->bone[2].origin, neck));
    return 1;
}

int ehr_rig_solve(const ehr_rig *rig, const ehr_targets *targets, const ehr_actor *actor,
                  ehr_skeleton *out) {
    ehr_tracking neutral = {4096, 0};
    return ehr_rig_track(rig, targets, actor, &neutral, out);
}

/* US EZ00 uses direct rotations for the four legs. The last channels
 * carry separate knee and elbow hinges, the jaw and two tail bends. */
static void quadruped(const vec *b, const int16_t *rot, const ehr_actor *actor,
                      axes facing, vec pelvis, joint *bone) {
    axes base = euler(facing, rot);
    axes hip = euler(base, rot+3), spine = euler(base, rot+18);
    bone[2] = (joint){hip,pelvis};
    bone[4] = (joint){angle(spine,2,2048),pelvis};
    bone[3] = seam(bone[2],bone[4],0,0);

    /* Retain the two fixed-point rotations around the sight line, even
     * when they cancel geometrically. The rounding affects the jaw. */
    axes gaze = angle(euler(spine,rot+21),1,-430);
    axes neck = look(angle(gaze,1,430),actor);
    axes skull = look(euler(neck,rot+42),actor);
    axes jaw = angle(angle(skull,1,-rot[57]),0,1024);
    bone[46] = (joint){head_axes(neck),add(pelvis,rotate(spine,b[11]))};
    bone[47] = (joint){head_axes(skull),add(bone[46].origin,rotate(neck,b[28]))};
    bone[51] = (joint){head_axes(jaw),add(bone[47].origin,rotate(skull,b[29]))};
    bone[50] = seam(bone[47],bone[51],0,0);

    for (unsigned side = 0; side < 2; ++side) {
        unsigned j = 2 + 4*side, id = 6 + 8*side;
        const int16_t *leg = rot + 6 + 6*side;
        axes thigh = euler(hip,leg), shin = angle(thigh,2,rot[58+side]);
        axes heel = euler(shin,leg+3);
        bone[id] = (joint){thigh,add(pelvis,rotate(hip,b[j]))};
        bone[id+2] = (joint){shin,add(bone[id].origin,rotate(thigh,b[j+1]))};
        bone[id+4] = (joint){heel,add(bone[id+2].origin,rotate(shin,b[j+2]))};
        bone[id+6] = (joint){euler(facing,rot+45+3*side),
                              add(bone[id+4].origin,rotate(heel,b[j+3]))};
        bone[id-1] = seam(bone[2],bone[id],4000,64);
        bone[id+1] = seam(bone[id],bone[id+2],5000,64);

        j = 12 + 4*side;
        id = 34 + 6*side;
        const int16_t *arm = rot + 24 + 9*side;
        axes collar = euler(spine,arm), upper = euler(collar,arm+3);
        axes lower = angle(upper,2,rot[60+side]), wrist = euler(lower,arm+6);
        vec root = add(add(pelvis,rotate(spine,b[j])),rotate(collar,b[j+1]));
        bone[id] = (joint){upper,root};
        bone[id+2] = (joint){lower,add(root,rotate(upper,b[j+2]))};
        bone[id+4] = (joint){wrist,add(bone[id+2].origin,rotate(lower,b[j+3]))};
        bone[48+side] = (joint){euler(facing,rot+51+3*side),
                                add(bone[id+4].origin,rotate(wrist,b[26+side]))};
        bone[id+1] = seam(bone[id],bone[id+2],4000,16);
    }
    joint tail = bone[2];
    for (unsigned i = 0; i < 5; ++i) {
        int z = rot[i ? 65 : 63], y = rot[i ? 66 : 64];
        if (i >= 3) {
            z += (int)ehr_down(z,1);
            y += (int)ehr_down(y,1);
        }
        tail.origin = add(tail.origin,rotate(tail.axes,b[20+i]));
        tail.axes = angle(angle(tail.axes,2,z),1,y);
        bone[21+i] = tail;
    }
}

int ehr_rig_track(const ehr_rig *rig, const ehr_targets *targets, const ehr_actor *actor,
                  ehr_tracking *cache, ehr_skeleton *out) {
    if (!rig || !targets || !actor || !cache || !out || !in_bounds(actor->origin) ||
        !rig->height || rig->height > 1024) return 0;
    const int16_t *rot = targets->rotation;
    const vec *points = targets->point, *b = rig->bind, *common = rig->standard;
    for (unsigned i = 0; i < 6; ++i)
        if (!in_bounds(points[i])) return 0;
    int locked = actor->aim == EHR_LOCKED;
    axes facing = facing_axes(actor->yaw);
    memset(out, 0, sizeof *out);
    joint *bone = out->bone;
    vec pelvis = scaled_root(rig,actor,points[0]);
    if (rig->quadruped) {
        quadruped(b,rot,actor,facing,pelvis,bone);
        return 1;
    }
    axes base = euler(facing, rot);
    axes hip = euler(locked ? angle(base, 1, (int)ehr_down(actor->twist, 1)) : base, rot + 3);
    bone[2] = (joint){hip, pelvis};
    /* US EZ00 0x80044d9c. The neck hold turns the base about its
     * local X axis before the authored rotations and spine aim. */
    if (actor->neck_hold) base = angle(base,0,-256);
    axes spine = aim(euler(base, rot + 3*6), sub(points[3], points[0]), NULL);
    ehr_tracking twist = tracking(actor->twist);
    axes torso = swivel(spine, twist);
    out->torso = (joint){spine,pelvis};
    /* Long bones advance along the local X axis, including on bodies whose
     * bind dimensions contain small nonzero Y or Z components. */
    vec neck = add(pelvis, rotate(torso, (vec){b[11].x, 0, 0}));
    if (actor->twist) *cache = twist;
    axes head_base = locked ? (actor->twist ? torso : swivel(spine, *cache)) : spine;
    axes head = euler(head_base, rot + 3*7);
    if (locked && actor->transformed) head = angle(head, 1, -910);
    head = actor->transformed ? angle(angle(head, 2, actor->look_z), 1, actor->look_y)
                              : look(head, actor);
    vec pivot = add(neck, rotate(head, b[28]));
    bone[46] = (joint){head_axes(head), neck};
    head = look(actor->aim == EHR_AUTHORED ? euler(head, rot + 3*14) : head, actor);
    bone[47] = actor->transformed ? bone[46] : (joint){head_axes(head), pivot};
    bone[66] = (joint){euler(torso, rot + 3*15), neck};
    bone[65] = (joint){angle(euler(torso, rot + 3*16), 2, 2048), pelvis};
    bone[3] = seam(bone[2], bone[65], 0, 0);
    if (rig->used[58]) bone[58] = waist(bone[2],bone[65],1);
    if (rig->used[59]) bone[59] = waist(bone[2],bone[65],0);

    for (unsigned side = 0; side < 2; ++side) {
        unsigned j = 2 + 4*side, id = 6 + 8*side;
        const int16_t *leg = rot + 3*(2 + 2*side);
        vec target = sub(sub(points[1 + side], points[0]), rotate(hip, common[j]));
        axes upper, lower;
        limb(euler(hip, leg), target, common[j + 1].x, common[j + 2].x, 0, &upper, &lower);
        vec root = add(pelvis, rotate(hip, b[j]));
        vec knee = add(root, rotate(upper, (vec){b[j + 1].x, 0, 0}));
        bone[id] = (joint){upper, root};
        bone[id + 2] = (joint){lower, knee};
        vec ankle = add(knee, rotate(lower, (vec){b[j + 2].x, 0, 0}));
        bone[id + 4] = (joint){euler(facing, leg + 3), ankle};
        bone[id + 6].origin = add(ankle, rotate(bone[id + 4].axes, b[j + 3]));
        bone[id - 1] = seam(bone[2], bone[id], 4000, 64);
        bone[68 + side] = (joint){bone[id - 1].axes, root};
        bone[id + 1] = seam(bone[id], bone[id + 2], 5000, 64);

        j = 12 + 4*side;
        id = 34 + 6*side;
        const int16_t *arm = rot + 3*(8 + 3*side);
        axes collar = euler(spine, arm);
        vec shoulder = add(rotate(spine, common[j]), rotate(collar, common[j + 1]));
        target = sub(sub(points[4 + side], points[0]), shoulder);
        limb(euler(collar, arm + 3), target, common[j + 2].x, common[j + 3].x, 1, &upper, &lower);
        axes hand = swivel(euler(lower, arm + 6), twist);
        collar = swivel(collar, twist);
        upper = swivel(upper, twist);
        lower = swivel(lower, twist);
        root = add(add(pelvis, rotate(torso, b[j])), rotate(collar, b[j + 1]));
        vec elbow = add(root, rotate(upper, b[j + 2]));
        bone[id] = (joint){upper, root};
        bone[id + 2] = (joint){lower, elbow};
        bone[id + 4] = (joint){hand, add(elbow, rotate(lower, b[j + 3]))};
        bone[id + 1] = seam(bone[id], bone[id + 2], 4000, 16);
        if (rig->used[id-1]) bone[id-1] = seam((joint){0},bone[id],0,0);
    }
    if (rig->used[62]) {
        vec m = add(bone[6].origin,bone[14].origin);
        bone[62] = seam(bone[6],bone[14],0,0);
        bone[62].origin = (vec){(int)ehr_down(m.x,1),(int)ehr_down(m.y,1),(int)ehr_down(m.z,1)};
    }
    return 1;
}

static int quarter_step(int from, int to, int time) {
    return from + time*(int)ehr_down(to-from,2);
}

enum grasp_mode { GRASP_DIRECT, GRASP_RELEASE, GRASP_TRACK, GRASP_ELBOW, GRASP_STRAIGHT };

/* The hand has to meet a world point on the actual costumed bodies.
 * Include the palm for the reach calculation, then place the wrist at
 * the end of the forearm. US EZ00 0x8004590c and 0x800488b0. */
static void grasp(const ehr_rig *rig, const ehr_targets *q, ehr_skeleton *pose, unsigned side,
                  vec target, enum grasp_mode mode, int entering, int leaving,
                  const ehr_grip *previous) {
    const vec *b = rig->bind;
    const int16_t *arm = q->rotation + 3*(8+3*side);
    unsigned j = 12 + 4*side, id = 34 + 6*side;
    joint *bone = pose->bone;
    axes collar = euler(pose->torso.axes,arm);
    vec shoulder = add(add(pose->torso.origin, rotate(pose->torso.axes,b[j])),
                       rotate(collar,(vec){b[j+1].x,0,0}));
    vec pivot = shoulder;
    if (leaving) {
        vec common = add(add(q->point[0],rotate(pose->torso.axes,rig->standard[j])),
                         rotate(collar,rig->standard[j+1]));
        pivot = (vec){quarter_step(shoulder.x,common.x,leaving),
                      quarter_step(shoulder.y,common.y,leaving),
                      quarter_step(shoulder.z,common.z,leaving)};
    }
    vec v = sub(target,pivot);
    int upper = b[j+2].x, lower = b[j+3].x + b[34].x;
    int16_t angles[3];
    /* 0x800454c8 and 0x80049260. On the elbow hold only the lead's
     * left arm blends toward a fixed bend. Preserve the authored wrist. */
    if (mode == GRASP_ELBOW) {
        const int16_t bend[3] = {1706,1024,-1024};
        int delta[3];
        ehr_rotation_delta(bend,arm+3,delta);
        for (unsigned i = 0; i < 3; ++i)
            angles[i] = entering == 4 ? bend[i] : ehr_s16(arm[3+i]+entering*ehr_down(delta[i],2));
    } else if (mode == GRASP_RELEASE) {
        for (unsigned i = 0; i < 3; ++i)
            angles[i] = entering == 4 ? 0 : ehr_s16(quarter_step(arm[3+i],0,entering));
    } else memcpy(angles,arm+3,sizeof angles);
    if (mode != GRASP_DIRECT) {
        int u = rig->standard[j+2].x, l = rig->standard[j+3].x;
        upper = leaving ? quarter_step(upper,u,leaving) : entering < 4 ? quarter_step(u,upper,entering) : upper;
        lower = leaving ? quarter_step(lower,l,leaving) : entering < 4 ? quarter_step(l,lower,entering) : lower;
    }
    axes a, f;
    axes basis = euler(collar,angles);
    /* 0x80045d4c checks the quantized local vector. Near the
     * shoulder, keep the previous bend and move only the anchor. */
    vec local = rotate(transpose(basis),v);
    if (square(local.x)+square(local.y)+square(local.z) <= 30000) {
        if (!previous) return;
        a = previous->shoulder;
        f = previous->elbow;
    } else if (mode == GRASP_STRAIGHT && entering == 4) {
        /* 0x80045f08. Once attached the follower cannot bend the elbow. */
        a = f = aim(basis,v,NULL);
    } else limb(basis,v,upper,lower,1,&a,&f);
    vec elbow = add(shoulder,rotate(a,b[j+2]));
    bone[id] = (joint){a,shoulder};
    bone[id+2] = (joint){f,elbow};
    bone[id+4] = (joint){euler(f,arm+6),add(elbow,rotate(f,b[j+3]))};
    bone[id+1] = seam(bone[id],bone[id+2],4000,16);
    if (rig->used[id-1]) bone[id-1] = seam((joint){0},bone[id],0,0);
}

/* US EZ00 0x80047094. The free hand reaches past the opponent's
 * forward thigh at hip height. */
static vec thigh_grip(const ehr_actor *actor, const ehr_skeleton *opponent) {
    vec t = opponent->bone[6].origin;
    t.y = opponent->bone[2].origin.y;
    t.x += (int)ehr_down(51*ehr_sine(actor->yaw),10);
    t.z += (int)ehr_down(51*ehr_sine(actor->yaw+1024),10);
    return t;
}

/* US EZ00 0x80046cf4, 0x800473bc and 0x80047488. The follower
 * is solved first. Its hand follows the previous lead pose, then
 * the lead reaches for this tick's elbow, neck or turned chest. */
void ehr_rig_side_grip(const ehr_rig *rig, const ehr_targets *q, const ehr_actor *actor,
                       const ehr_rig *other, const ehr_skeleton *opponent, int lead,
                       ehr_hold hold, unsigned tick, int releasing,
                       ehr_grip hands[2], ehr_skeleton *pose) {
    int time = tick < 3 ? (int)tick+1 : 4;
    if (releasing && time == 4) return;
    unsigned count = lead ? (hold == EHR_NECK_HOLD ? 1 : 2) : (hold == EHR_ELBOW_HOLD);
    for (unsigned side = 0; side < count; ++side) {
        ehr_grip *grip = hands+side;
        enum grasp_mode mode = GRASP_TRACK;
        if (hold == EHR_ELBOW_HOLD && !side) mode = lead ? GRASP_ELBOW : GRASP_STRAIGHT;
        vec t;
        if (releasing) t = q->point[4+side];
        else {
            joint torso = opponent->torso;
            if (hold == EHR_REAR_HOLD)
                t = add(torso.origin,rotate(torso.axes,(vec){102,-256,side ? 204 : -51}));
            else if (hold == EHR_NECK_HOLD) t = opponent->bone[46].origin;
            else if (!lead) t = thigh_grip(actor,opponent);
            else if (side) t = add(torso.origin,rotate(torso.axes,other->bind[33]));
            else {
                t = opponent->bone[36].origin;
                t.x += q12(153*ehr_sine(actor->yaw));
                t.y -= 153;
                t.z += q12(153*ehr_sine(actor->yaw+1024));
            }
            grip->contact = t;
        }
        if (time < 4) {
            vec s = releasing ? grip->contact : grip->start;
            t = (vec){quarter_step(s.x,t.x,time),quarter_step(s.y,t.y,time),quarter_step(s.z,t.z,time)};
        }
        grasp(rig,q,pose,side,t,mode,releasing ? 4 : time,releasing ? time : 0,grip);
        grip->shoulder = pose->bone[34+6*side].axes;
        grip->elbow = pose->bone[36+6*side].axes;
    }
    if (!lead) pose->torso.axes = swivel(pose->torso.axes,tracking(actor->twist));
}

/* US EZ00 0x80047094, 0x800473bc and 0x80047488. On the first
 * frame the low grip tracks the attacker's leg at hip height. While
 * the opponent has no matching grip it eases toward the authored hand
 * by one quarter of the remaining distance on each update. */
void ehr_rig_floor_grip(const ehr_rig *rig, const ehr_targets *q, const ehr_actor *actor,
                        const ehr_skeleton *opponent, int entering, ehr_grip *grip, ehr_skeleton *pose) {
    vec s = entering ? grip->start : grip->contact;
    vec t = entering ? thigh_grip(actor,opponent) : q->point[4];
    grip->contact = (vec){quarter_step(s.x,t.x,1),quarter_step(s.y,t.y,1),quarter_step(s.z,t.z,1)};
    grasp(rig,q,pose,0,grip->contact,GRASP_TRACK,entering ? 1 : 4,!entering,grip);
    grip->shoulder = pose->bone[34].axes;
    grip->elbow = pose->bone[36].axes;
}

void ehr_rig_clinch(const ehr_rig *rig, const ehr_targets *q, const ehr_actor *actor,
                    const ehr_rig *other, const ehr_skeleton *opponent, int lead,
                    unsigned tick, int releasing, ehr_grip *grip, ehr_skeleton *pose) {
    if (lead) {
        if (tick < 3 || releasing) return;
        pose->torso.axes = swivel(pose->torso.axes,tracking(actor->twist));
        vec offset = other->bind[32];
        joint torso = opponent->torso;
        vec right = add(torso.origin,rotate(torso.axes,offset));
        offset.z = 153;
        vec left = add(torso.origin,rotate(torso.axes,offset));
        vec delta = sub(right,pose->bone[44].origin);
        delta.y = 0;
        for (unsigned i = 0; i < EHR_BONES; ++i)
            pose->bone[i].origin = add(pose->bone[i].origin,delta);
        pose->torso.origin = add(pose->torso.origin,delta);
        grasp(rig,q,pose,0,left,GRASP_DIRECT,0,0,NULL);
        grasp(rig,q,pose,1,right,GRASP_DIRECT,0,0,NULL);
        return;
    }
    int time = tick < 3 ? (int)tick+1 : 4;
    vec t;
    if (releasing) {
        if (time == 4) return;
        t = q->point[5];
    } else {
        joint arm = opponent->bone[34];
        int reach = (282 - (int)rig->height)*4;
        if (reach > other->bind[14].x) reach = other->bind[14].x;
        t = reach > 0 ? add(arm.origin,rotate(arm.axes,(vec){reach,0,0})) : arm.origin;
        t.x += q12(-102*ehr_sine(actor->yaw+1024));
        t.z -= q12(-102*ehr_sine(actor->yaw));
        grip->contact = t;
    }
    if (time < 4) {
        vec s = releasing ? grip->contact : grip->start;
        t = (vec){quarter_step(s.x,t.x,time),quarter_step(s.y,t.y,time),quarter_step(s.z,t.z,time)};
    }
    grasp(rig,q,pose,1,t,GRASP_RELEASE,releasing ? 4 : time,releasing ? time : 0,NULL);
    /* The opponent then places both hands on the turned chest.
     * A low clinch can retain visible torso twist past tick three. */
    pose->torso.axes = swivel(pose->torso.axes,tracking(actor->twist));
}

/* Put the targets beyond full extension along the principal axes. The
 * solver then uses the actual bind lengths without introducing a bend.
 * Powers of two normalize exactly. Use the same yaw as the clip viewer. */
int ehr_rig_reference(const ehr_rig *rig, ehr_skeleton *out) {
    if (!rig || !out) return 0;
    const ehr_actor actor = {.yaw = 3072};
    ehr_sample s = {0};
    int16_t *r = s.channel + 18;
    s.channel[10] = 512; /* spine axis */
    r[3] = r[5] = -1024; /* hip */
    r[3*6+1] = 1024;
    r[3*7] = r[3*7+2] = -1024;
    r[3*15+2] = 2048;
    for (unsigned side = 0; side < 2; ++side) {
        int sign = side ? 1 : -1;
        unsigned j = 2 + side*4, k = 12 + side*4;
        const vec *b = rig->standard;
        if (b[j+1].x + b[j+2].x > 2048 || b[k+2].x + b[k+3].x > 2048) return 0;
        int16_t *foot = s.channel + 3*(1 + side), *hand = s.channel + 3*(4 + side);
        foot[0] = ehr_s16(b[j].z);
        foot[1] = ehr_s16(-b[j].x - 2048);
        hand[0] = ehr_s16(b[k].z + sign*(b[k+1].x + 2048));
        hand[1] = ehr_s16(b[k].x);
        hand[2] = ehr_s16(b[k].y);
        r[3*(3 + 2*side)+1] = 1024;
        int16_t *shoulder = r + 3*(8 + 3*side);
        shoulder[0] = shoulder[3] = -1024;
        shoulder[1] = (int16_t)(-sign*1024);
    }
    return ehr_rig_pose(rig, &s, &actor, out);
}

static joint camera_space(joint view, joint bone, vec displacement) {
    joint result;
    result.origin = add(view.origin, add(rotate(view.axes, bone.origin), displacement));
    axes columns = transpose(bone.axes);
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 0; j < 3; ++j)
            result.axes.row[i][j] = ehr_s16(q12(dot(view.axes.row[i], row(columns, j))));
    return result;
}

int ehr_rig_vertices(const ehr_rig *rig, const ehr_skeleton *pose, const ehr_part *part,
                     const ehr_joint *camera, vec post, float (*points)[3], unsigned capacity) {
    if (!rig || !pose || !part || !points || !part->vertices ||
        part->vertices > EHR_VERTICES || part->vertices > capacity ||
        !in_bounds(post) || (camera && !in_bounds(camera->origin))) return 0;
    vec displacement = camera ? rotate(camera->axes, post) : post;
    unsigned last = EHR_BONES;
    joint transform = {0};
    for (unsigned i = 0; i < part->vertices; ++i) {
        const ehr_vertex *v = &part->vertex[i];
        if (v->bone >= EHR_BONES || !rig->used[v->bone]) return 0;
        if (v->bone != last) {
            last = v->bone;
            transform = pose->bone[last];
            if (!in_bounds(transform.origin)) return 0;
            if (camera) transform = camera_space(*camera, transform, displacement);
            else transform.origin = add(transform.origin, displacement);
        }
        vec local = {v->x, v->y, v->z};
        const int origin[] = {transform.origin.x, transform.origin.y, transform.origin.z};
        for (unsigned k = 0; k < 3; ++k)
            points[i][k] = (float)(origin[k] + dot(transform.axes.row[k], local)/4096.0);
    }
    return 1;
}
