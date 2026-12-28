/* Collision volumes and angles for the native fight. See docs/native-versus.md.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_CONTACT_H
#define EHR_CONTACT_H

#include "rig.h"

enum {
    EHR_CONTACTS = 20, EHR_MAX_CONTACTS = 23, EHR_GROUPS = 29,
    EHR_MATCH_DATA_BYTES = 0xde800 - EHR_EZ_DATA_OFFSET,
    EHR_HEAD = 0, EHR_CHEST = 2, EHR_WAIST = 3,
    EHR_LEFT_FOOT = 7, EHR_RIGHT_FOOT = 11,
    EHR_LEFT_HAND = 15, EHR_RIGHT_HAND = 19
};

typedef struct ehr_contact_rule {
    int first, second, weight[2], radius;
    ehr_vec offset;
} ehr_contact_rule;

typedef struct ehr_contact_table {
    unsigned count[2];
    unsigned char joint[2][EHR_MAX_CONTACTS]; /* current weapon and strike groups */
    unsigned char hit_joint[EHR_MAX_CONTACTS]; /* body region used by the defender */
    ehr_contact_rule rule[2][EHR_MAX_CONTACTS];
    uint16_t angle[1025];
    uint32_t strikes[2][EHR_GROUPS];
} ehr_contact_table;

typedef struct ehr_ball {
    ehr_vec center;
    int radius;
} ehr_ball;

typedef struct ehr_collision {
    ehr_ball body[2][EHR_MAX_CONTACTS];
    ehr_vec center;
    int overlap;
} ehr_collision;

/* Read the extended numeric table slice from the US disc. */
int ehr_contact_read(ehr_bytes data, const ehr_rig *one, const ehr_rig *two, ehr_contact_table *table);
int ehr_contact_equip(ehr_bytes data, unsigned side, unsigned fighter, unsigned mode,
                      ehr_contact_table *table);
/* Angle looking down the negative Z axis at zero, one turn = 4096. */
int ehr_heading(const ehr_contact_table *table, int x, int z);
int ehr_sine(unsigned angle);
int ehr_distance(ehr_vec a, ehr_vec b);
/* Quantized direction, with 4096 representing one. Zero stays zero. */
ehr_vec ehr_unit(ehr_vec v);
int ehr_sqrt_q6(unsigned value);
/* Update look and torso from the opponent's posed neck and pelvis. */
int ehr_rig_face(const ehr_contact_table *table, const ehr_rig *rig, const ehr_targets *targets,
                 const ehr_skeleton *opponent, const ehr_tracking *cache, int blending, ehr_vec eye,
                 ehr_actor *actor);

/* All centers are relative to the midpoint of the two pelvis positions. */
int ehr_collide(const ehr_contact_table *table, const ehr_skeleton *one,
                const ehr_skeleton *two, ehr_collision *out);
int ehr_overlap(ehr_ball a, ehr_ball b);
int ehr_contact_depth(const ehr_collision *c, unsigned mask_a, unsigned mask_b);
/* Sweep active strike volumes between consecutive snapshots. Ignore the
 * selected target joints for damage only. Return a bit per body region hit. */
uint32_t ehr_strike_mask(const ehr_contact_table *table, const ehr_collision *before,
                         const ehr_collision *now, unsigned side, unsigned group, uint32_t ignore);
#endif
