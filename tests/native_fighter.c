/* Invented inputs for the standalone fighter library. No game image, SDL,
 * translator or runtime. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "engine/blend.h"
#include "engine/numeric.h"
#include "viewer/scene.h"
#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static void put(uint8_t *p, unsigned x) {
    for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(x >> (8*i));
}

static void bits(uint8_t *p, unsigned *at, unsigned width, unsigned value) {
    for (unsigned i = 0; i < width; ++i, ++*at)
        p[*at / 8] |= (uint8_t)(((value >> i) & 1) << (*at % 8));
}

static void tables(void) {
    uint8_t data[EHR_EZ_DATA_BYTES] = {0};
    ehr_bytes view = {data, sizeof data};
    ehr_motion_tables t;
    assert(!ehr_motion_read_tables(view, &t));
    uint8_t *head = data + (0xdae40 - EHR_EZ_DATA_OFFSET);
    put(head, EHR_CHANNELS);
    for (unsigned i = 0; i < 4; ++i) put(head + 4 + 4*i, 18);
    uint8_t *desc = head + 0x74;
    for (unsigned i = 0; i < 40; ++i) desc[i*5] = 2;
    for (unsigned i = 0; i < 7; ++i) put(head + 0x34 + 4*i, 0x8000f800 + 0xdafbc);
    uint8_t *prefix = desc + 264;
    for (unsigned i = 0; i < 2; ++i) {
        prefix[10*i] = (uint8_t)i;
        prefix[10*i+1] = 1;
        prefix[10*i+2] = 6;
        prefix[10*i+4] = 63;
        prefix[10*i+6] = 10;
    }
    assert(ehr_motion_read_tables(view, &t));
    assert(t.codes[6][63].bias == 10 && t.codes[0][0].bits == 6);
    prefix[10] = 0; /* duplicate low-bit prefix */
    assert(!ehr_motion_read_tables(view, &t));
    prefix[10] = 1;
    put(head + 0x34, UINT32_MAX);
    assert(!ehr_motion_read_tables(view, &t));
}

static void stream(void) {
    ehr_motion_tables t = {.split = {3, 3, 3, 18}};
    for (unsigned i = 0; i < 7; ++i)
        for (unsigned j = 0; j < 64; ++j) t.codes[i][j] = (ehr_code){1, 6, -16};
    t.choices[0][0] = 5; /* one line with three keys */
    t.choices[1][0] = 2; /* constant */
    uint8_t container[128] = {0}, dir[309*8] = {0};
    uint8_t *member = container + 28, *header = member + 8, *p = header + 16;
    put(container, 3);
    put(container + 4, 20);
    put(container + 8, 20);
    put(container + 12, 28);
    put(container + 20, 2u << 16);
    put(member, 1);
    put(member + 4, 8);
    header[1] = 4;
    header[2] = 6;
    header[3] = 33;
    header[6] = 3;
    header[7] = 27;
    header[8] = header[9] = header[10] = 1;
    unsigned a = 8;
    bits(p, &a, 3, 0);
    bits(p, &a, 4, 1);
    bits(p, &a, 7, 2*18); /* first value 2 */
    bits(p, &a, 16, 65515);
    a = ((a + 7) / 8)*8;
    unsigned external = a/8;
    bits(p, &a, 8, 0);
    bits(p, &a, 7, 2*22); /* 8 at tick 2 */
    bits(p, &a, 4, 2);
    bits(p, &a, 7, 2*7);  /* -1 at tick 5 */
    size_t length = (size_t)(p - container) + (a + 7)/8;
    put(container + 16, (unsigned)length);
    put(dir + 308*8 + 4, (unsigned)length);
    ehr_catalog cat = {{dir, sizeof dir}, {container, length}, 0, 309, 0};
    ehr_motion_bank bank;
    ehr_clip clip;
    ehr_sample sample;
    assert(ehr_motion_open(&cat, 308, &bank));
    assert(bank.count == 1 && bank.first_id == 1);
    assert(!ehr_motion_decode(&t, &bank, 1, &clip));
    assert(ehr_motion_decode(&t, &bank, 0, &clip));
    assert(clip.keys == 3 && clip.ticks == 6 && clip.auxiliary == 1 && clip.aux[0] == -21);
    const int values[] = {2,5,8,5,2,-1};
    for (unsigned tick = 0; tick < 6; ++tick) {
        assert(ehr_motion_sample(&clip, tick, &sample));
        assert(sample.channel[0] == values[tick] && sample.channel[1] == -1024);
    }
    assert(!ehr_motion_sample(&clip, 6, &sample));
    size_t full = bank.clips.length;
    for (size_t n = 0; n < full; ++n) {
        bank.clips.length = n;
        assert(!ehr_motion_decode(&t, &bank, 0, &clip));
    }
    bank.clips.length = full;
    p[external] = 1;
    assert(!ehr_motion_decode(&t, &bank, 0, &clip));
    uint8_t offsets[12] = {0};
    put(offsets + 8, 3);
    bank.offsets = (ehr_bytes){offsets, sizeof offsets};
    bank.deltas = (ehr_bytes){p + external + 1, 3};
    bank.clips.length -= 3;
    assert(ehr_motion_decode(&t, &bank, 0, &clip) && clip.external);
    assert(ehr_motion_sample(&clip, 3, &sample) && sample.channel[0] == 5);
    offsets[8] = 4;
    assert(!ehr_motion_decode(&t, &bank, 0, &clip));
    offsets[8] = 3;
    p[external+2] = 0; /* interior tick zero */
    assert(!ehr_motion_decode(&t, &bank, 0, &clip));
    put(container + 16, 36); /* too short for a clip header */
    assert(!ehr_motion_open(&cat, 308, &bank));
}

static void curves(void) {
    ehr_clip clip = {.ticks = 9, .keys = 2, .key = {{-32, 4, 0}, {32, -4, 8}}};
    ehr_sample v;
    clip.curve[0] = (ehr_curve){0, 2, 6};
    assert(ehr_motion_sample(&clip, 2, &v) && v.channel[0] == -22);
    clip.curve[0].kind = 7;
    assert(ehr_motion_sample(&clip, 4, &v) && v.channel[0] == 8);
    clip.curve[0].start = 1;
    assert(!ehr_motion_sample(&clip, 2, &v));
    assert(ehr_s16(65535) == -1 && ehr_s32(UINT32_MAX) == -1);
    assert(ehr_down(-3, 1) == -2 && ehr_down(INT64_MIN, 1) == INT64_MIN/2);
}

static void transitions(void) {
    ehr_sample idle = {0}, end = {0}, s = {0};
    end.channel[0] = 500;
    end.channel[3] = 524;
    end.channel[18] = 300;
    idle.channel[24] = 800;
    ehr_recover(&end, &idle, 8, &s);
    assert(!s.channel[3]);
    ehr_recover(&end, &idle, 6, &s);
    assert(s.channel[0] == 0 && s.channel[3] == -8 && s.channel[18] == 0 && s.channel[24] == 200);
    ehr_targets old = {.point = {{-12, 6, 8}}, .rotation = {0, 1024, 0}}, first = {0};
    first.rotation[0] = first.rotation[2] = 2048;
    first.rotation[1] = 1024; /* same angles, other Euler representation */
    ehr_transition d;
    assert(ehr_transition_begin(&old, &first, &d));
    assert(!d.rotation[0] && !d.rotation[1] && !d.rotation[2]);
    const int expected[] = {-8,-8,-4,0};
    for (unsigned tick = 0; tick < 4; ++tick) {
        ehr_targets t = first;
        ehr_transition_apply(&d, tick, &t);
        assert(t.point[0].x == expected[tick]);
    }
}

static void skeleton(void) {
    static const uint8_t bones[] = {2,3,5,6,7,8,10,13,14,15,16,18,34,35,36,38,40,41,42,44,47,65,66,68,69};
    uint8_t props[16] = {14}, model[400] = {0}, data[EHR_EZ_DATA_BYTES] = {0};
    ehr_bytes asset = {model, sizeof model}, base = {data, sizeof data}, config = {props, sizeof props};
    ehr_rig rig;
    put(props + 12, 1500);
    put(model + 8, 0x90010000);
    put(model + 28, 0xfffffffc);
    put(model + 32, sizeof model - 28);
    uint8_t *tag = model + 36;
    put(tag, 1); put(tag+4, 312);
    for (unsigned i = 0; i < EHR_BIND_POINTS; ++i) {
        put(tag + 8 + i*8, 150);
        put(data + 0x538 + i*8, 100);
    }
    tag += 312;
    put(tag, 2); put(tag + 4, 12); put(tag + 8, 1500);
    tag += 12;
    put(tag, 8); put(tag + 4, 36);
    memcpy(tag + 8, bones, sizeof bones);
    assert(ehr_rig_read(base, asset, config, &rig));
    assert(rig.height == 256 && rig.bind[11].x == 150 && rig.standard[11].x == 100);
    ehr_actor a = {.origin = {4, 5, 6}, .yaw = 0};
    ehr_sample sample = {0};
    sample.channel[3] = sample.channel[6] = 612;
    sample.channel[9] = 128;
    sample.channel[12] = sample.channel[15] = 712;
    ehr_skeleton pose;
    assert(ehr_rig_reference(&rig, &pose));
    assert(pose.bone[10].origin.y == -450 && pose.bone[18].origin.y == -450);
    assert(ehr_rig_pose(&rig, &sample, &a, &pose));
    assert(pose.bone[2].origin.y == 5);
    assert(pose.bone[8].origin.x == 304 && pose.bone[10].origin.x == 454);
    assert(pose.bone[38].origin.x == 604 && pose.bone[66].origin.x == 154);
    assert(pose.bone[7].axes.row[0][0] == 4096 && pose.bone[7].origin.x == 304);
    ehr_part part = {.vertices = 1, .vertex = {{1, 2, 3, 0, 8}}};
    float xyz[1][3];
    ehr_vec move = {1, -1, 2};
    assert(!ehr_rig_vertices(&rig, &pose, &part, NULL, move, xyz, 0));
    assert(ehr_rig_vertices(&rig, &pose, &part, NULL, move, xyz, 1));
    assert(xyz[0][0] == 306 && xyz[0][1] == 6 && xyz[0][2] == 11);
    ehr_joint eye = {.axes = {{{0,4096,0},{-4096,0,0},{0,0,4096}}}, .origin = {0, 0, 600}};
    assert(ehr_rig_vertices(&rig, &pose, &part, &eye, move, xyz, 1));
    assert(xyz[0][0] == 6 && xyz[0][1] == -306 && xyz[0][2] == 611);
    part.vertex[0].bone = EHR_BONES;
    assert(!ehr_rig_vertices(&rig, &pose, &part, NULL, move, xyz, 1));
    a.yaw = -1024;
    ehr_targets q;
    assert(ehr_rig_place(&sample, &a, &q) && q.point[1].z == 618);
    tag[8] = tag[9];
    assert(!ehr_rig_read(base, asset, config, &rig));
    tag[8] = bones[0];
    asset.length--;
    assert(!ehr_rig_read(base, asset, config, &rig));
}

static void raster(void) {
    uint32_t color[256] = {0};
    float depth[256] = {0};
    ehr_target dst = {16,16,color,depth};
    ehr_costume *costume = calloc(1, sizeof *costume);
    assert(costume);
    costume->atlas[0][1] = 31;
    costume->atlas[0][2] = 31 << 10;
    costume->mesh.parts = 1;
    ehr_part *p = costume->mesh.part;
    p->vertices = 6;
    p->triangles = 2;
    p->face[0] = (ehr_face){{0,1,2},{1,1,1},1};
    p->face[1] = (ehr_face){{3,4,5},{2,2,2},1};
    ehr_pose pose = {.screen = {{1,1},{14,1},{1,14},{1,1},{14,1},{1,14}}};
    for (unsigned j = 0; j < 6; ++j) pose.camera[j].z = j < 3 ? 2 : 4;
    assert(ehr_raster(costume, &pose, dst, 0) == 2 && color[34] == 0xffff0000u && !color[255]);
    memset(depth, 0, sizeof depth);
    costume->atlas[0][1] = 0; /* transparent texels write neither depth nor color */
    assert(ehr_raster(costume, &pose, dst, 0) == 2 && color[34] == 0xff0000ffu);
    p->face[0].index[2] = 6;
    assert(!ehr_raster(costume, &pose, dst, 0));
    p->face[0].index[2] = 2;
    pose.camera[0].z = NAN;
    assert(!ehr_raster(costume, &pose, dst, 0));
    free(costume);
}

int main(void) {
    tables();
    stream();
    curves();
    transitions();
    skeleton();
    raster();
    return 0;
}
