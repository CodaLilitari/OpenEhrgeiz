/* Contact volumes built from the posed skeleton. No console runtime.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "contact.h"
#include "numeric.h"
#include <limits.h>

static int read_body(const uint8_t *p, int animal, ehr_contact_rule *rule, unsigned *count) {
    *count = animal ? EHR_MAX_CONTACTS : EHR_CONTACTS;
    for (unsigned i = 0; i < *count; ++i, p += 12) {
        ehr_contact_rule *r = rule+i;
        r->first = p[8];
        r->second = p[9] == 255 ? -1 : p[9];
        r->radius = (int)ehr_u16(p + 10);
        int max = animal ? 24 : 17;
        if (r->first < 1 || r->first > max || r->second > max ||
            r->radius <= 0 || r->radius > 1024) return 0;
        if (i == EHR_HEAD || r->second == -1) {
            if (r->second != -1 || (i == EHR_HEAD ? r->first != 11 :
                (r->first != 14 && r->first != 17))) return 0;
            r->offset = (ehr_vec){ehr_s16(ehr_u16(p)), ehr_s16(ehr_u16(p+2)),
                                  ehr_s16(ehr_u16(p+4))};
        } else {
            if (r->second < 0) return 0;
            for (unsigned k = 0; k < 2; ++k) {
                r->weight[k] = ehr_s32(ehr_u32(p + k*4));
                /* Clair's extended weapons (US shape 0xd8278) extrapolate
                 * 2.7 forearms beyond each hand with signed Q12 weights. */
                if (r->weight[k] < -11059 || r->weight[k] > 15155) return 0;
            }
        }
    }
    return 1;
}

/* Each fighter selects a family of four pairs of tables. All offsets
 * below refer to the US EZ00.EXE. Validate both pointers before following
 * either one, including the extra end points used by Django. */
int ehr_contact_equip(ehr_bytes data, unsigned side, unsigned fighter, unsigned mode,
                      ehr_contact_table *table) {
    if (!data.data || data.length < EHR_MATCH_DATA_BYTES || !table || side > 1 ||
        fighter > 17 || mode > 3) return 0;
    unsigned family = ehr_u32(data.data + (0xd84a0 - EHR_EZ_DATA_OFFSET) + 4*fighter);
    if (family >= 8) return 0;
    size_t at = family*16 + 4*mode;
    unsigned shape = ehr_u32(data.data + (0xd84ec - EHR_EZ_DATA_OFFSET) + at) - 0x8000f800u;
    unsigned ids = ehr_u32(data.data + (0xd3d10 - EHR_EZ_DATA_OFFSET) + at) - 0x8000f800u;
    unsigned count = fighter == 12 ? EHR_MAX_CONTACTS : EHR_CONTACTS;
    if (shape < 0xd78c4 || shape > 0xd84a0 - 12*count || ids < 0xd3a84 ||
        ids > 0xd3d10 - 4*count) return 0;
    if (!read_body(data.data + (shape - EHR_EZ_DATA_OFFSET),fighter == 12,
                   table->rule[side],&table->count[side])) return 0;
    const uint8_t *joints = data.data + (ids - EHR_EZ_DATA_OFFSET);
    /* A strike selects joints, including every sphere on each selected
     * joint. The first endpoint in a contact rule need not be its joint. */
    for (unsigned i = 0; i < table->count[side]; ++i) {
        unsigned id = ehr_u32(joints + i*4);
        /* 0x800542f0 uses the equipped joint for weapon exclusion.
         * 0x80054648 uses a fixed table for reactions instead. Django's
         * three tail spheres all register in the pelvis region. */
        unsigned hit = ehr_u32(data.data + (0xd41a4 - EHR_EZ_DATA_OFFSET) + i*4);
        if (id > 31 || hit > 31) return 0;
        table->joint[side][i] = (unsigned char)id;
        table->hit_joint[i] = (unsigned char)hit;
    }
    for (unsigned g = 0; g < EHR_GROUPS; ++g) {
        uint32_t set = ehr_u32(data.data + (0xd3d90 - EHR_EZ_DATA_OFFSET) + g*4);
        uint32_t mask = 0;
        for (unsigned i = 0; i < table->count[side]; ++i) {
            if (!(set & (1u<<i))) continue;
            unsigned joint = table->joint[side][i];
            for (unsigned k = 0; k < table->count[side]; ++k)
                if (table->joint[side][k] == joint) mask |= 1u<<k;
        }
        table->strikes[side][g] = mask;
    }
    return 1;
}

int ehr_contact_read(ehr_bytes data, const ehr_rig *one, const ehr_rig *two, ehr_contact_table *table) {
    if (!one || !two || !ehr_contact_equip(data,0,one->quadruped ? 12 : 0,0,table) ||
        !ehr_contact_equip(data,1,two->quadruped ? 12 : 0,0,table)) return 0;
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
            /* US 0x80053f64 computes Django's extra three spheres
             * in world space. Round the two products there, then
             * subtract the shared center, not the other way around. */
            int extra = i >= EHR_CONTACTS;
            ehr_vec zero = {0};
            if (extra) a = j->origin;
            ehr_vec b = relative(pose->bone[joint[r->second]].origin, extra ? zero : center);
            a.x = weighted(a.x, b.x, r->weight);
            a.y = weighted(a.y, b.y, r->weight);
            a.z = weighted(a.z, b.z, r->weight);
            if (extra) a = relative(a,center);
        }
        out[i] = (ehr_ball){a, r->radius};
    }
    /* 0x80054004 fills the three unused quadruped slots with
     * zero-radius points at the human head. Even if the head sphere
     * is masked, these can still participate in body separation. */
    for (unsigned i = table->count[side]; i < EHR_MAX_CONTACTS; ++i)
        out[i] = (ehr_ball){out[EHR_HEAD].center,0};
    return 1;
}

static int midpoint(int a, int b) { return (int)ehr_down((int64_t)a + b, 1); }

static int penetration(ehr_ball a, ehr_ball b) {
    int r = a.radius + b.radius;
    int64_t x = (int64_t)a.center.x - b.center.x, y = (int64_t)a.center.y - b.center.y;
    int64_t z = (int64_t)a.center.z - b.center.z;
    if (x > r || x < -r || y > r || y < -r || z > r || z < -r ||
        x*x + y*y + z*z > (int64_t)r*r) return -1;
    return r - ehr_distance(a.center, b.center);
}

int ehr_overlap(ehr_ball a, ehr_ball b) {
    int depth = penetration(a,b);
    return depth < 0 ? 0 : depth;
}

/* US EZ00 0x800531e0 and 0x80054d28. Resolve the first ten
 * intersecting pairs in table order. A tangency takes a slot too. */
int ehr_contact_depth(const ehr_collision *c, unsigned mask_a, unsigned mask_b) {
    int depth = 0;
    unsigned pairs = 0;
    if (!c) return 0;
    for (unsigned i = 0; i < EHR_MAX_CONTACTS; ++i) {
        if (mask_a & (1u<<i)) continue;
        for (unsigned j = 0; j < EHR_MAX_CONTACTS; ++j) {
            if (mask_b & (1u<<j)) continue;
            int d = penetration(c->body[0][i],c->body[1][j]);
            if (d < 0) continue;
            if (d > depth) depth = d;
            if (++pairs == 10) return depth;
        }
    }
    return depth;
}

/* US EZ00.EXE 0x80054554..0x80054620 and 0x8005499c. Project from
 * the current centre back to the previous one. The two projections
 * are rounded independently, which matters on a glancing strike. */
static int projection(ehr_vec axis, ehr_vec point) {
    return (int)ehr_down((int64_t)axis.x*point.x + (int64_t)axis.y*point.y +
                         (int64_t)axis.z*point.z,12);
}

static int crosses(ehr_ball from, ehr_ball to, ehr_ball target, ehr_vec axis, int base, int length) {
    int radius = to.radius + target.radius;
    int t = projection(axis,target.center) - base;
    if (t <= 0) return t > -radius && penetration(to,target) >= 0;
    if (t > length) {
        from.radius = to.radius;
        return t <= length+radius && penetration(from,target) >= 0;
    }
    ehr_vec delta = relative(target.center,to.center);
    int64_t squared = (int64_t)delta.x*delta.x + (int64_t)delta.y*delta.y + (int64_t)delta.z*delta.z;
    return squared <= (int64_t)radius*radius + (int64_t)t*t;
}

uint32_t ehr_strike_mask(const ehr_contact_table *table, const ehr_collision *before,
                         const ehr_collision *now, unsigned side, unsigned group, uint32_t ignore) {
    if (!table || !before || !now || side > 1 || group >= EHR_GROUPS ||
        table->count[0] > EHR_MAX_CONTACTS || table->count[1] > EHR_MAX_CONTACTS) return 0;
    unsigned mask = table->strikes[side][group];
    uint32_t hit = 0;
    for (unsigned i = 0; i < table->count[side]; ++i) {
        if (!(mask & (1u<<i))) continue;
        ehr_ball a = before->body[side][i], b = now->body[side][i];
        if (!a.radius) a = b;
        ehr_vec axis = ehr_unit(relative(a.center,b.center));
        int base = projection(axis,b.center);
        int length = projection(axis,a.center) - base;
        for (unsigned j = 0; j < table->count[1-side]; ++j) {
            unsigned joint = table->joint[1-side][j];
            if (joint > 31 || (ignore & (1u << joint))) continue;
            if (table->hit_joint[j] > 31) continue;
            uint32_t bit = 1u << table->hit_joint[j];
            if (!(hit & bit) && crosses(a,b,now->body[1-side][j],axis,base,length)) hit |= bit;
        }
    }
    return hit;
}

int ehr_collide(const ehr_contact_table *table, const ehr_skeleton *one,
                const ehr_skeleton *two, ehr_collision *out) {
    if (!table || !one || !two || !out) return 0;
    ehr_vec a = one->bone[2].origin, b = two->bone[2].origin;
    out->center = (ehr_vec){midpoint(a.x,b.x), midpoint(a.y,b.y), midpoint(a.z,b.z)};
    if (!body(table, 0, one, out->center, out->body[0]) ||
        !body(table, 1, two, out->center, out->body[1])) return 0;
    out->overlap = ehr_contact_depth(out,0,0);
    return 1;
}
