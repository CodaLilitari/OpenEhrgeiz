/* A synthetic rule-of-three transform stream and a tiny closed mesh.
 * No disc, generated code or hardware renderer needed. */
#include "runtime.h"
#include "devices.h"
#include "presentation.h"
#include "engine/pose.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static psx_gpu_hw_sink dummy;
const psx_gpu_hw_sink *psx_gpu_hw = &dummy;
void (*psx_projection_hook)(const psx_projection *point);
void (*psx_render_filter)(psx_render_vertex *, psx_render_edit *, uint32_t);
void ehr_fighter_init(int us_fighter);

static int rejected, wrong_palette;
static const char *mode = "both";
const char *psx_game_option(const char *key) {
    if (!strcmp(key, "fighter_pack")) return "sample.bin";
    if (!strcmp(key, "fighter_style")) return mode;
    return NULL;
}
void psx_game_option_reject(const char *key) { (void)key; ++rejected; }
uint16_t psx_gpu_peek_vram(uint32_t x, uint32_t y) {
    assert(y < 16 && (x-704 < 8 || x-768 < 8));
    return (uint16_t)(wrong_palette && x == 711 && y == 15);
}

static void reader(void) {
    ehr_fighter *m = calloc(1, sizeof *m);
    unsigned char b[2048];
    FILE *fp = fopen("sample.bin", "rb");
    assert(fp && m);
    size_t n = fread(b, 1, sizeof b, fp);
    fclose(fp);
    assert(n > 100 && n < sizeof b);
    for (size_t i = 0; i < n; ++i) assert(!ehr_fighter_pack(b, i, m, 1));
    assert(!ehr_fighter_pack(b, n+1, m, 1));
    assert(!ehr_fighter_pack(b, n, m, 0));
    assert(ehr_fighter_pack(b, n, m, 1) == 1);
    assert(m->character == 8 && m->record == 231 && m->parts == 1 && m->tiles == 1);
    assert(m->part->triangles == 28 && m->part->vertices == 84 && m->part->samples == 84);
    assert(m->part->face[0].uv[1] == 6 && m->part->vertex[0].bone == 7);
    b[8] = 255;
    assert(!ehr_fighter_pack(b, n, m, 1));
    b[8] = 231;
    b[32] = 129; /* tile past the edge */
    assert(!ehr_fighter_pack(b, n, m, 1));
    b[32] = 16;
    b[n-16] = 84; /* unbound vertex */
    assert(!ehr_fighter_pack(b, n, m, 1));
    free(m);
}

static void joints(void) {
    ehr_part part = {
        .vertices = 5, .triangles = 4,
        .vertex = {{0,0,0,0,7}, {4,0,0,0,7}, {0,4,0,0,7}, {0,0,4,0,47}, {0,0,0,1,7}},
        .face = {{{0,1,2},{0},1}, {{4,2,3},{0},1}, {{4,3,1},{0},1}, {{1,3,2},{0},1}}
    };
    ehr_topology t;
    ehr_pose p = {
        .camera = {{0,0,64},{4,0,64},{0,4,64},{0,0,68},{0,0,64}},
        .screen = {{5,6},{9,6},{5,10},{5,6},{5,6}}
    };
    assert(ehr_topology_build(&part, &t));
    assert(t.count == 6 && t.ring[4].weld == 0 && t.links[0][1] == t.links[1][2]);
    assert(ehr_round_joints(&part, &t, &p, (ehr_xy){64,64}));
    assert(p.refined[0].x > 5 && p.refined[0].y > 6);
    assert(p.refined[3].x == 5 && p.refined[3].y == 6);
    assert(p.refined[0].x == p.refined[4].x && p.refined[0].y == p.refined[4].y);
    p.camera[2].z = 1;
    assert(!ehr_round_joints(&part, &t, &p, (ehr_xy){64,64}));
    part.vertex[4].bone++;
    assert(!ehr_topology_build(&part, &t));
    part.vertex[4].bone--;
    part.triangles = 3;
    assert(!ehr_topology_build(&part, &t));
    p.camera[2].z = 64;
    assert(ehr_topology_open(&part, &t));
    assert(ehr_round_joints(&part, &t, &p, (ehr_xy){64,64}));
    /* The open edge 1..2 stays straight and the interior still rounds. */
    assert(p.refined[0].x > 5 && p.refined[0].y > 6);
    assert(p.refined[1].x == 9 && p.refined[1].y == 6);
    assert(p.middle[t.links[0][0]].x == 7 && p.middle[t.links[0][0]].y == 8);
    part.triangles = 4;
    part.face[3] = part.face[0];
    assert(!ehr_topology_build(&part, &t) && ehr_topology_open(&part, &t));
    assert(ehr_round_joints(&part, &t, &p, (ehr_xy){64,64}));
    assert(p.refined[0].x == 5 && p.refined[0].y == 6);
    part.face[3].index[1] = 4;
    assert(ehr_topology_open(&part, &t));
    assert(ehr_round_joints(&part, &t, &p, (ehr_xy){64,64}));
    part.face[3].index[1] = 5;
    assert(!ehr_topology_build(&part, &t));
    assert(!ehr_topology_open(&part, &t));
}

static void match(int mismatch, int detail, int smooth) {
    psx_render_vertex v[84] = {0};
    psx_render_edit e[28] = {0};
    for (unsigned i = 0; i < 84; ++i) {
        int x = 6*(int)(i/3) + (i%3 == 1 ? 4 : 0);
        int y = i%3 == 2 ? 8 : 4;
        psx_projection sample = {
            {(int)i, 0, 20}, {x, y, 500}, x, y, x+.75f, y+.25f, 64, 64
        };
        psx_projection_hook(&sample);
        v[i] = (psx_render_vertex){x,y,i%3==1 ? 6 : 1,i%3==2 ? 6 : 0,200,180,160,255,0x8b,0x7800,0,0};
    }
    if (mismatch) v[83].u = 4;
    psx_render_filter(NULL, NULL, 0);
    psx_render_filter(v, e, 28);
    assert(v[0].x == (smooth ? .25f : 0) && v[0].y == (smooth ? 3.75f : 4));
    assert((e[0].tile.w == 16) == detail);
    assert((v[0].r != 200 || v[0].g != 180 || v[0].b != 160) == detail);
    assert(!e[0].split && !e[0].before);
    assert(e[27].tile.w == (mismatch || !detail ? 0 : 16));
    /* A new list cannot use a pose left over from the previous frame. */
    memset(e, 0, sizeof e);
    psx_render_filter(v, e, 28);
    assert(!e[0].tile.w);
}

int main(void) {
    reader();
    joints();
    ehr_fighter_init(0);
    assert(!psx_projection_hook && !psx_render_filter);
    ehr_fighter_init(1);
    assert(psx_projection_hook && psx_render_filter && !rejected);
    match(0, 1, 1);
    match(1, 1, 0); /* never change positions on an incomplete match */
    wrong_palette = 1;
    match(0, 0, 0);
    wrong_palette = 0;
    mode = "detail";
    ehr_fighter_init(1);
    match(0, 1, 0);
    mode = "smooth";
    ehr_fighter_init(1);
    match(0, 0, 1);
    psx_gpu_hw = NULL;
    ehr_fighter_init(1);
    assert(!psx_projection_hook && !psx_render_filter && !rejected);
    mode = "bad";
    ehr_fighter_init(1);
    assert(rejected == 1 && !psx_projection_hook && !psx_render_filter);
    return 0;
}
