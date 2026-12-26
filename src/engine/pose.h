/* Lighting and mesh refinement for an already posed character. No guest state.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_POSE_H
#define EHR_POSE_H
#include "fighter.h"

enum { EHR_NEIGHBORS = 12, EHR_EDGES = EHR_TRIANGLES * 3 / 2 };
typedef struct ehr_vec3 { float x, y, z; } ehr_vec3;
typedef struct ehr_xy { float x, y; } ehr_xy;
typedef struct ehr_edge { unsigned a, b, c, d; } ehr_edge;
typedef struct ehr_ring {
    unsigned weld, count, adjacent[EHR_NEIGHBORS];
    float weight;
} ehr_ring;
typedef struct ehr_topology {
    unsigned count, links[EHR_TRIANGLES][3];
    ehr_ring ring[EHR_VERTICES];
    ehr_edge edge[EHR_EDGES];
} ehr_topology;

typedef struct ehr_pose {
    ehr_vec3 camera[EHR_VERTICES], normal[EHR_VERTICES], surface[EHR_TRIANGLES];
    ehr_xy screen[EHR_VERTICES], refined[EHR_VERTICES], middle[EHR_EDGES];
} ehr_pose;

void ehr_normals(const ehr_part *p, ehr_pose *pose);
ehr_vec3 ehr_light(const ehr_part *p, const ehr_pose *pose, unsigned face, unsigned vertex, unsigned character);
/* A closed triangle mesh is required. A seam is welded only within the same bone. */
int ehr_topology_build(const ehr_part *p, ehr_topology *topology);
/* Native Versus owns the whole mesh. Pin boundaries and shared seams
 * while refining the remaining two-sided edges. */
int ehr_topology_open(const ehr_part *p, ehr_topology *topology);
int ehr_round_joints(const ehr_part *p, const ehr_topology *topology, ehr_pose *pose, ehr_xy lens);
#endif
