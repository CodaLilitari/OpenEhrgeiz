/* Independent fixed-point solver for DreamFactory combat bodies.
 * Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "rig.h"
#include "numeric.h"
#include <math.h>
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
        2, 3, 5, 6, 7, 8, 10, 13, 14, 15, 16, 18, 34, 35, 36, 38, 40, 41, 42, 44,
        47, 65, 66, 68, 69
    };
    if (!out || !data.data || data.length < EHR_EZ_DATA_BYTES ||
        !model.data || model.length < 40 || !properties.data || properties.length < 16 ||
        ehr_u32(properties.data) != 14 || ehr_u32(model.data + 8) != 0x90010000 ||
        ehr_u32(model.data + 28) != UINT32_C(0xfffffffc)) return 0;
    size_t size = ehr_u32(model.data + 32);
    if (size < 12 || size > model.length - 28 || (size & 3)) return 0;
    memset(out, 0, sizeof *out);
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
            if (length != 36) return 0;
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
    if (end - p != 4 || ehr_u32(p) || bones != sizeof supported) return 0;
    for (unsigned i = 0; i < sizeof supported; ++i)
        if (!out->used[supported[i]]) return 0;
    for (unsigned i = 0; i < 20; ++i)
        out->standard[i] = read_point(data.data + (0xd2538 - EHR_EZ_DATA_OFFSET) + i*8);
    unsigned unit = ehr_u32(properties.data + 12);
    if (!unit || !height || height > 65535) return 0;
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

static int sine(unsigned angle) {
    return (int)lround(4096.0*sin((angle & 4095u)*(3.14159265358979323846/2048.0)));
}

static axes angle(axes m, unsigned axis, int value) {
    unsigned a = (unsigned)value & 4095;
    return a ? turn(m, axis, sine(a), sine(a + 1024)) : m;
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

static int normalize(vec *v) {
    return magnitude(square(v->x) + square(v->y) + square(v->z), v);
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
    if (normalize(&y) && normalize(&z)) {
        vec x = cross(y, z);
        result.axes = (axes){{{ehr_s16(x.x), ehr_s16(x.y), ehr_s16(x.z)},
                              {ehr_s16(y.x), ehr_s16(y.y), ehr_s16(y.z)},
                              {ehr_s16(z.x), ehr_s16(z.y), ehr_s16(z.z)}}};
    }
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
static axes swivel(axes m, int twist) {
    if (!twist) return m;
    int s = sine((unsigned)twist), c = sine((unsigned)twist + 1024);
    for (unsigned i = 0; i < 3; ++i) {
        int x = m.row[0][i], y = m.row[1][i], z = m.row[2][i];
        m.row[0][i] = ehr_s16(q12(x*c + z*s));
        m.row[2][i] = ehr_s16(q12(z*c - x*s - (s > 0 ? y : 0)));
    }
    return m;
}

int ehr_rig_pose(const ehr_rig *rig, const ehr_sample *sample, const ehr_actor *actor,
                 ehr_skeleton *out) {
    ehr_targets targets;
    return ehr_rig_place(sample, actor, &targets) && ehr_rig_solve(rig, &targets, actor, out);
}

int ehr_rig_place(const ehr_sample *sample, const ehr_actor *actor, ehr_targets *out) {
    if (!sample || !actor || !out || !in_bounds(actor->origin)) return 0;
    int s = sine((unsigned)actor->yaw), c = sine((unsigned)actor->yaw + 1024);
    for (unsigned i = 0; i < 6; ++i) {
        const int16_t *p = sample->channel + 3*i;
        vec v = {q12(c*p[0]) + q12(s*p[2]), p[1], q12(c*p[2]) - q12(s*p[0])};
        out->point[i] = add(actor->origin, v);
    }
    memcpy(out->rotation, sample->channel + 18, sizeof out->rotation);
    return 1;
}

int ehr_rig_solve(const ehr_rig *rig, const ehr_targets *targets, const ehr_actor *actor,
                  ehr_skeleton *out) {
    if (!rig || !targets || !actor || !out || !in_bounds(actor->origin) ||
        !rig->height || rig->height > 1024) return 0;
    const int16_t *rot = targets->rotation;
    const vec *points = targets->point, *b = rig->bind, *common = rig->standard;
    for (unsigned i = 0; i < 6; ++i)
        if (!in_bounds(points[i])) return 0;
    int locked = actor->aim == EHR_LOCKED;
    int s = sine((unsigned)actor->yaw), c = sine((unsigned)actor->yaw + 1024);
    /* Preserve the sign bit that spills into the next packed entry for a
     * negative sine. Target points instead round each product separately. */
    axes facing = {{{(int16_t)c, 0, (int16_t)s}, {(int16_t)-(s < 0), 4096, 0},
                    {(int16_t)-s, 0, (int16_t)c}}};
    memset(out, 0, sizeof *out);
    joint *bone = out->bone;
    vec pelvis = points[0];
    int dy = pelvis.y - actor->origin.y;
    pelvis.y = actor->origin.y + (int)ehr_down((int64_t)dy*rig->height, 8);
    axes base = euler(facing, rot);
    axes hip = euler(locked ? angle(base, 1, (int)ehr_down(actor->twist, 1)) : base, rot + 3);
    bone[2] = (joint){hip, pelvis};
    axes spine = aim(euler(base, rot + 3*6), sub(points[3], points[0]), NULL);
    axes torso = swivel(spine, actor->twist);
    vec neck = add(pelvis, rotate(torso, b[11]));
    axes head = look(euler(locked ? torso : spine, rot + 3*7), actor);
    vec pivot = add(neck, rotate(head, b[28]));
    head = look(actor->aim == EHR_AUTHORED ? euler(head, rot + 3*14) : head, actor);
    for (unsigned i = 0; i < 3; ++i) {
        int16_t *r = head.row[i], x = r[0], y = r[1];
        r[0] = ehr_s16(-r[2]);
        r[1] = x;
        r[2] = ehr_s16(-y);
    }
    bone[47] = (joint){head, pivot};
    bone[66] = (joint){euler(torso, rot + 3*15), neck};
    bone[65] = (joint){angle(euler(torso, rot + 3*16), 2, 2048), pelvis};
    bone[3] = seam(bone[2], bone[65], 0, 0);

    for (unsigned side = 0; side < 2; ++side) {
        unsigned j = 2 + 4*side, id = 6 + 8*side;
        const int16_t *leg = rot + 3*(2 + 2*side);
        vec target = sub(sub(points[1 + side], points[0]), rotate(hip, common[j]));
        axes upper, lower;
        limb(euler(hip, leg), target, common[j + 1].x, common[j + 2].x, 0, &upper, &lower);
        vec root = add(pelvis, rotate(hip, b[j]));
        vec knee = add(root, rotate(upper, b[j + 1]));
        bone[id] = (joint){upper, root};
        bone[id + 2] = (joint){lower, knee};
        bone[id + 4] = (joint){euler(facing, leg + 3), add(knee, rotate(lower, b[j + 2]))};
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
        axes hand = swivel(euler(lower, arm + 6), actor->twist);
        collar = swivel(collar, actor->twist);
        upper = swivel(upper, actor->twist);
        lower = swivel(lower, actor->twist);
        root = add(add(pelvis, rotate(torso, b[j])), rotate(collar, b[j + 1]));
        vec elbow = add(root, rotate(upper, b[j + 2]));
        bone[id] = (joint){upper, root};
        bone[id + 2] = (joint){lower, elbow};
        bone[id + 4] = (joint){hand, add(elbow, rotate(lower, b[j + 3]))};
        bone[id + 1] = seam(bone[id], bone[id + 2], 4000, 16);
    }
    return 1;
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
