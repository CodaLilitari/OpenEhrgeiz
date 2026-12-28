/* Standalone combat skeleton. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_RIG_H
#define EHR_RIG_H

#include "fighter.h"
#include "motion.h"

enum { EHR_BIND_POINTS = 38, EHR_BONES = 70, EHR_ROTATIONS = EHR_CHANNELS - 3 };

typedef struct ehr_vec { int32_t x, y, z; } ehr_vec;
typedef struct ehr_axes { int16_t row[3][3]; } ehr_axes;
typedef struct ehr_joint {
    ehr_axes axes; /* local to parent, 4096 == 1 */
    ehr_vec origin;
} ehr_joint;

typedef struct ehr_rig {
    ehr_vec bind[EHR_BIND_POINTS], standard[20];
    ehr_vec paw[4]; /* unscaled quadruped plant offsets */
    ehr_vec unscaled[EHR_BIND_POINTS]; /* quadruped offsets before the first draw */
    unsigned height, model_height;
    int quadruped;
    uint8_t used[EHR_BONES];
} ehr_rig;

/* The isolated viewer uses the rotations stored in the clip. An actor in a
 * bout can instead aim independently, with or without a locked opponent. */
typedef enum ehr_aim { EHR_AUTHORED, EHR_FREE, EHR_LOCKED } ehr_aim;

typedef struct ehr_actor {
    ehr_vec origin;
    int yaw, look_z, look_y; /* signed angles, 4096 units per revolution */
    int twist;
    ehr_aim aim;
    int absolute_y; /* an airborne root already has its world height */
    int transformed; /* alternate head pivot on the biped skeleton */
    int neck_hold; /* rotate the spine basis before aiming at the neck */
} ehr_actor;

typedef struct ehr_targets {
    ehr_vec point[6]; /* pelvis, ankles, neck, wrists in world coordinates */
    int16_t rotation[EHR_ROTATIONS]; /* after six human targets or one animal root */
} ehr_targets;

typedef struct ehr_skeleton {
    ehr_joint bone[EHR_BONES]; /* command -3 indices, in world space */
    ehr_joint torso; /* before the costume's upper-body rotations */
} ehr_skeleton;

/* The three shared off-axis catches use different hand targets. */
typedef enum ehr_hold {
    EHR_FRONT_HOLD, EHR_ELBOW_HOLD, EHR_NECK_HOLD, EHR_REAR_HOLD
} ehr_hold;

typedef struct ehr_grip {
    ehr_vec start, contact;
    ehr_axes shoulder, elbow;
} ehr_grip;

/* Initial quadruped look target between rounds. */
ehr_vec ehr_rig_reset_neck(const ehr_rig *rig, const ehr_targets *previous);

/* Keep the solved wrist position while orienting the held weapon. */
void ehr_rig_staff(ehr_skeleton *pose, int yaw, const int16_t rotation[3]);

void ehr_rig_floor_grip(const ehr_rig *rig, const ehr_targets *q, const ehr_actor *actor,
                        const ehr_skeleton *opponent, int entering, ehr_grip *grip, ehr_skeleton *pose);

void ehr_rig_side_grip(const ehr_rig *rig, const ehr_targets *q, const ehr_actor *actor,
                       const ehr_rig *other, const ehr_skeleton *opponent, int lead,
                       ehr_hold hold, unsigned tick, int releasing,
                       ehr_grip hands[2], ehr_skeleton *pose);

/* Resolve a two-person clinch after solving the authored positions. */
void ehr_rig_clinch(const ehr_rig *rig, const ehr_targets *targets, const ehr_actor *actor,
                    const ehr_rig *other, const ehr_skeleton *opponent, int lead,
                    unsigned tick, int releasing, ehr_grip *grip, ehr_skeleton *pose);

typedef struct ehr_tracking {
    int16_t cosine, sine;
} ehr_tracking;

/* Combat body layout. Supply the same data slice as for
 * ehr_motion_read_tables and the decompressed body and PACK member 4. */
int ehr_rig_read(ehr_bytes data, ehr_bytes model, ehr_bytes properties, ehr_rig *out);

/* Pose is a convenience wrapper for place + solve. Keeping these separate
 * lets a clip transition interpolate world targets before the IK pass. */
int ehr_rig_place(const ehr_sample *sample, const ehr_actor *actor, ehr_targets *out);
int ehr_rig_targets(const ehr_rig *rig, const ehr_sample *sample, const ehr_actor *actor,
                    ehr_targets *out);
int ehr_rig_solve(const ehr_rig *rig, const ehr_targets *targets, const ehr_actor *actor,
                  ehr_skeleton *out);
/* While locked, the head reuses the last nonzero tracking rotation even
 * when the torso returns to zero. Initialize to {4095, 0} for a new bout. */
int ehr_rig_track(const ehr_rig *rig, const ehr_targets *targets, const ehr_actor *actor,
                  ehr_tracking *cache, ehr_skeleton *out);
int ehr_rig_pose(const ehr_rig *rig, const ehr_sample *sample, const ehr_actor *actor,
                 ehr_skeleton *out);

/* Construct an inspection T-pose from the bind dimensions. The pelvis
 * is at the origin. The viewer chooses the axes for inspection. */
int ehr_rig_reference(const ehr_rig *rig, ehr_skeleton *out);

/* Apply an optional camera to the world transforms, then transform all local
 * vertices. Post is a world displacement applied after solving the skeleton. */
int ehr_rig_vertices(const ehr_rig *rig, const ehr_skeleton *pose, const ehr_part *part,
                     const ehr_joint *camera, ehr_vec post, float (*points)[3], unsigned capacity);

#endif
