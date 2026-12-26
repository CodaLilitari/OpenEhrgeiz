/* Collision volumes and angles for the native fight. See docs/native-versus.md.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_CONTACT_H
#define EHR_CONTACT_H

#include "rig.h"

enum {
    EHR_CONTACTS = 20, EHR_MATCH_DATA_BYTES = 0xc800,
    EHR_HEAD = 0, EHR_CHEST = 2, EHR_WAIST = 3,
    EHR_LEFT_FOOT = 7, EHR_RIGHT_FOOT = 11,
    EHR_LEFT_HAND = 15, EHR_RIGHT_HAND = 19
};

typedef struct ehr_contact_rule {
    int first, second, weight[2], radius;
} ehr_contact_rule;

typedef struct ehr_contact_table {
    ehr_vec head;
    ehr_contact_rule rule[EHR_CONTACTS];
    uint16_t angle[1025];
} ehr_contact_table;

typedef struct ehr_ball {
    ehr_vec center;
    int radius;
} ehr_ball;

typedef struct ehr_collision {
    ehr_ball body[2][EHR_CONTACTS];
    ehr_vec center;
    int overlap;
} ehr_collision;

/* Read the extended numeric table slice from the US disc. */
int ehr_contact_read(ehr_bytes data, ehr_contact_table *table);
/* Angle looking down the negative Z axis at zero, one turn = 4096. */
int ehr_heading(const ehr_contact_table *table, int x, int z);
int ehr_sine(unsigned angle);
int ehr_distance(ehr_vec a, ehr_vec b);
/* Update look and torso from the opponent's posed neck and pelvis. */
int ehr_rig_face(const ehr_contact_table *table, const ehr_rig *rig, const ehr_targets *targets,
                 const ehr_skeleton *opponent, const ehr_tracking *cache, int blending, ehr_vec eye,
                 ehr_actor *actor);

/* All centers are relative to the midpoint of the two pelvis positions. */
int ehr_collide(const ehr_contact_table *table, const ehr_skeleton *one,
                const ehr_skeleton *two, ehr_collision *out);
int ehr_overlap(ehr_ball a, ehr_ball b);
#endif
