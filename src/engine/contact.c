/* Contact volumes built from the posed skeleton. No console runtime.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "contact.h"
#include "numeric.h"
#include <limits.h>

int ehr_contact_read(ehr_bytes data, ehr_contact_table *table) {
    if (!table || !data.data || data.length < EHR_MATCH_DATA_BYTES) return 0;
    const uint8_t *p = data.data + (0xd838c - EHR_EZ_DATA_OFFSET);
    table->head = (ehr_vec){ehr_s16(ehr_u16(p)), ehr_s16(ehr_u16(p + 2)),
                            ehr_s16(ehr_u16(p + 4))};
    for (unsigned i = 0; i < EHR_CONTACTS; ++i, p += 12) {
        ehr_contact_rule *r = &table->rule[i];
        r->first = p[8];
        r->second = p[9] == 255 ? -1 : p[9];
        r->radius = (int)ehr_u16(p + 10);
        if (r->first < 1 || r->first > 17 || r->second > 17 ||
            r->radius <= 0 || r->radius > 1024) return 0;
        if (i == EHR_HEAD) {
            if (r->first != 11 || r->second != -1) return 0;
            r->weight[0] = r->weight[1] = 0;
        } else {
            if (r->second < 0) return 0;
            for (unsigned k = 0; k < 2; ++k) {
                r->weight[k] = ehr_s32(ehr_u32(p + k*4));
                if (r->weight[k] < -8192 || r->weight[k] > 8192) return 0;
            }
        }
    }
    p = data.data + (0xdde54 - EHR_EZ_DATA_OFFSET);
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

static int head_offset(const int16_t *row, ehr_vec v) {
    /* Bone 46 is already in mesh coordinates. Undo its axis permutation. */
    return (int)ehr_down((int64_t)row[1]*v.x - (int64_t)row[2]*v.y - (int64_t)row[0]*v.z, 12);
}

static ehr_vec relative(ehr_vec a, ehr_vec c) {
    return (ehr_vec){a.x - c.x, a.y - c.y, a.z - c.z};
}

static int body(const ehr_contact_table *table, const ehr_skeleton *pose, ehr_vec center,
                ehr_ball *out) {
    static const uint8_t joint[] = {0, 2, 6, 8, 10, 12, 14, 16, 18, 20, 0, 46,
                                    34, 36, 38, 40, 42, 44};
    for (unsigned i = 0; i < EHR_CONTACTS; ++i) {
        const ehr_contact_rule *r = table->rule + i;
        if (r->first < 1 || r->first > 17 || r->second > 17 || r->second < -1) return 0;
        const ehr_joint *j = pose->bone + joint[r->first];
        ehr_vec a = relative(j->origin, center);
        if (r->second == -1) {
            a.x += head_offset(j->axes.row[0], table->head);
            a.y += head_offset(j->axes.row[1], table->head);
            a.z += head_offset(j->axes.row[2], table->head);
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

int ehr_collide(const ehr_contact_table *table, const ehr_skeleton *one,
                const ehr_skeleton *two, ehr_collision *out) {
    if (!table || !one || !two || !out) return 0;
    ehr_vec a = one->bone[2].origin, b = two->bone[2].origin;
    out->center = (ehr_vec){midpoint(a.x,b.x), midpoint(a.y,b.y), midpoint(a.z,b.z)};
    if (!body(table, one, out->center, out->body[0]) ||
        !body(table, two, out->center, out->body[1])) return 0;
    out->overlap = 0;
    for (unsigned i = 0; i < EHR_CONTACTS; ++i) {
        for (unsigned j = 0; j < EHR_CONTACTS; ++j) {
            int depth = ehr_overlap(out->body[0][i], out->body[1][j]);
            if (depth > out->overlap) out->overlap = depth;
        }
    }
    return 1;
}
