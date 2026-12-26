/* Contact volumes built from the posed skeleton. No console runtime.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "contact.h"
#include "numeric.h"
#include <limits.h>

static int read_body(ehr_bytes data, int animal, ehr_contact_rule *rule, unsigned *count) {
    const uint8_t *p = data.data + ((animal ? 0xd7f3c : 0xd838c) - EHR_EZ_DATA_OFFSET);
    *count = animal ? EHR_MAX_CONTACTS : EHR_CONTACTS;
    for (unsigned i = 0; i < *count; ++i, p += 12) {
        ehr_contact_rule *r = rule+i;
        r->first = p[8];
        r->second = p[9] == 255 ? -1 : p[9];
        r->radius = (int)ehr_u16(p + 10);
        int max = animal ? 24 : 17;
        if (r->first < 1 || r->first > max || r->second > max ||
            r->radius <= 0 || r->radius > 1024) return 0;
        if (i == EHR_HEAD || (animal && (i == EHR_LEFT_HAND || i == EHR_RIGHT_HAND))) {
            if (r->first != (i == EHR_HEAD ? 11 : i == EHR_LEFT_HAND ? 14 : 17) ||
                r->second != -1) return 0;
            r->offset = (ehr_vec){ehr_s16(ehr_u16(p)), ehr_s16(ehr_u16(p+2)),
                                  ehr_s16(ehr_u16(p+4))};
        } else {
            if (r->second < 0) return 0;
            for (unsigned k = 0; k < 2; ++k) {
                r->weight[k] = ehr_s32(ehr_u32(p + k*4));
                if (r->weight[k] < -8192 || r->weight[k] > 8192) return 0;
            }
        }
    }
    return 1;
}

int ehr_contact_read(ehr_bytes data, const ehr_rig *one, const ehr_rig *two, ehr_contact_table *table) {
    if (!table || !data.data || data.length < EHR_MATCH_DATA_BYTES || !one || !two ||
        !read_body(data,one->quadruped,table->rule[0],&table->count[0]) ||
        !read_body(data,two->quadruped,table->rule[1],&table->count[1])) return 0;
    /* A strike selects joints, including every sphere on each selected
     * joint. The first endpoint in a contact rule need not be its joint. */
    for (unsigned side = 0; side < 2; ++side) {
        int animal = (side ? two : one)->quadruped;
        const uint8_t *joints = data.data + ((animal ? 0xd3c64 : 0xd3a84) - EHR_EZ_DATA_OFFSET);
        for (unsigned g = 0; g < EHR_GROUPS; ++g) {
            uint32_t set = ehr_u32(data.data + (0xd3d90 - EHR_EZ_DATA_OFFSET) + g*4);
            uint32_t mask = 0;
            for (unsigned i = 0; i < table->count[side]; ++i) {
                if (!(set & (1u<<i))) continue;
                unsigned joint = ehr_u32(joints + i*4);
                for (unsigned k = 0; k < table->count[side]; ++k)
                    if (ehr_u32(joints+k*4) == joint) mask |= 1u<<k;
            }
            table->strikes[side][g] = mask;
        }
    }
    const uint8_t *p = data.data + (0xdde54 - EHR_EZ_DATA_OFFSET);
    for (unsigned i = 0; i <= 1024; ++i) {
        unsigned x = ehr_u16(p + 2*i);
        if (x > 512 || (i && x < table->angle[i - 1])) return 0;
        table->angle[i] = (uint16_t)x;
    }
    return table->angle[0] == 0 && table->angle[1024] == 512;
}

int ehr_heading(const ehr_contact_table *table, int x, int z) {
    if (!table || (!x && !z)) return 0;
    int64_t u = x < 0 ? -(int64_t)x : x, v = z < 0 ? -(int64_t)z : z;
    int a = u > v ? 1024 - table->angle[v*1024/u] : table->angle[u*1024/v];
    if (z > 0) a = 2048 - a;
    return x > 0 ? (4096 - a) & 4095 : a;
}

static int weighted(int a, int b, const int *w) {
    /* Rounding each product before the addition affects light contact. */
    return (int)(ehr_down((int64_t)a*w[0], 12) + ehr_down((int64_t)b*w[1], 12));
}

static int local_offset(const int16_t *row, ehr_vec v, int head) {
    if (!head) return (int)ehr_down((int64_t)row[0]*v.x + (int64_t)row[1]*v.y +
                                    (int64_t)row[2]*v.z, 12);
    /* Bone 46 is already in mesh coordinates. Undo its axis permutation. */
    return (int)ehr_down((int64_t)row[1]*v.x - (int64_t)row[2]*v.y - (int64_t)row[0]*v.z, 12);
}

static ehr_vec relative(ehr_vec a, ehr_vec c) {
    return (ehr_vec){a.x - c.x, a.y - c.y, a.z - c.z};
}

static int body(const ehr_contact_table *table, unsigned side, const ehr_skeleton *pose, ehr_vec center,
                ehr_ball *out) {
    static const uint8_t joint[] = {0, 2, 6, 8, 10, 12, 14, 16, 18, 20, 0, 46,
                                    34, 36, 38, 40, 42, 44, 0, 0, 21, 22, 23, 24, 25};
    if (table->count[side] > EHR_MAX_CONTACTS) return 0;
    for (unsigned i = 0; i < table->count[side]; ++i) {
        const ehr_contact_rule *r = table->rule[side] + i;
        if (r->first < 1 || r->first > 24 || r->second > 24 || r->second < -1) return 0;
        const ehr_joint *j = pose->bone + joint[r->first];
        ehr_vec a = relative(j->origin, center);
        if (r->second == -1) {
            a.x += local_offset(j->axes.row[0], r->offset, i==EHR_HEAD);
            a.y += local_offset(j->axes.row[1], r->offset, i==EHR_HEAD);
            a.z += local_offset(j->axes.row[2], r->offset, i==EHR_HEAD);
        } else if (r->second) {
            ehr_vec b = relative(pose->bone[joint[r->second]].origin, center);
            a.x = weighted(a.x, b.x, r->weight);
            a.y = weighted(a.y, b.y, r->weight);
            a.z = weighted(a.z, b.z, r->weight);
        }
        out[i] = (ehr_ball){a, r->radius};
    }
    return 1;
}

static int midpoint(int a, int b) { return (int)ehr_down((int64_t)a + b, 1); }

int ehr_overlap(ehr_ball a, ehr_ball b) {
    int r = a.radius + b.radius;
    int64_t x = (int64_t)a.center.x - b.center.x, y = (int64_t)a.center.y - b.center.y;
    int64_t z = (int64_t)a.center.z - b.center.z;
    if (x > r || x < -r || y > r || y < -r || z > r || z < -r ||
        x*x + y*y + z*z > (int64_t)r*r) return 0;
    return r - ehr_distance(a.center, b.center);
}

/* Point-to-segment distance, using each tick's ring-relative space.
 * This also catches an arm or paw that has crossed a target between ticks.
 * Keep the products in double to avoid overflowing squared dot products. */
static int crosses(ehr_ball from, ehr_ball to, ehr_ball target) {
    double ax = (double)target.center.x - from.center.x;
    double ay = (double)target.center.y - from.center.y;
    double az = (double)target.center.z - from.center.z;
    double x = (double)to.center.x - from.center.x;
    double y = (double)to.center.y - from.center.y;
    double z = (double)to.center.z - from.center.z;
    double radius = (double)to.radius + target.radius;
    double length = x*x + y*y + z*z;
    double t = ax*x + ay*y + az*z;
    if (t <= 0) return ax*ax + ay*ay + az*az <= radius*radius;
    if (t < length) return (ax*ax + ay*ay + az*az - radius*radius)*length <= t*t;
    ax -= x; ay -= y; az -= z;
    return ax*ax + ay*ay + az*az <= radius*radius;
}

int ehr_strike(const ehr_contact_table *table, const ehr_collision *before,
               const ehr_collision *now, unsigned side, unsigned group) {
    if (!table || !before || !now || side > 1 || group >= EHR_GROUPS ||
        table->count[0] > EHR_MAX_CONTACTS || table->count[1] > EHR_MAX_CONTACTS) return 0;
    unsigned mask = table->strikes[side][group];
    for (unsigned i = 0; i < table->count[side]; ++i) {
        if (!(mask & (1u<<i))) continue;
        ehr_ball a = before->body[side][i], b = now->body[side][i];
        if (!a.radius) a = b;
        for (unsigned j = 0; j < table->count[1-side]; ++j)
            if (crosses(a,b,now->body[1-side][j])) return 1;
    }
    return 0;
}

int ehr_collide(const ehr_contact_table *table, const ehr_skeleton *one,
                const ehr_skeleton *two, ehr_collision *out) {
    if (!table || !one || !two || !out) return 0;
    ehr_vec a = one->bone[2].origin, b = two->bone[2].origin;
    out->center = (ehr_vec){midpoint(a.x,b.x), midpoint(a.y,b.y), midpoint(a.z,b.z)};
    if (!body(table, 0, one, out->center, out->body[0]) ||
        !body(table, 1, two, out->center, out->body[1])) return 0;
    out->overlap = 0;
    for (unsigned i = 0; i < table->count[0]; ++i) {
        for (unsigned j = 0; j < table->count[1]; ++j) {
            int depth = ehr_overlap(out->body[0][i], out->body[1][j]);
            if (depth > out->overlap) out->overlap = depth;
        }
    }
    return 1;
}
