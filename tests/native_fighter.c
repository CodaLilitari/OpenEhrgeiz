/* Invented inputs for the standalone fighter library. No game image, SDL,
 * translator or runtime. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "engine/blend.h"
#include "engine/actions.h"
#include "engine/contact.h"
#include "engine/numeric.h"
#include "viewer/scene.h"
#include "versus/picture.h"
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
    put(data + (0xd3f9c - EHR_EZ_DATA_OFFSET) + 8*4, 0xf00);
    assert(ehr_motion_read_tables(view, &t));
    assert(t.ignore_masks[8] == 0xf00 && !t.ignore_masks[9]);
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
    /* The planted arm outlives the rotation blend in the Low release. */
    d.point_time[1] = 16;
    d.step[1].x = 5;
    d.rotation[3] = 27;
    ehr_targets t = first;
    ehr_transition_apply(&d,10,&t);
    assert(t.point[1].x == 25 && !t.rotation[3] && !t.point[0].x);
    t = first;
    ehr_transition_apply(&d,15,&t);
    assert(!t.point[1].x);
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
        put(data + (0xd2538 - EHR_EZ_DATA_OFFSET) + i*8, 100);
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

static void quadruped(void) {
    static const uint8_t bones[] = {
        2,3,4,5,6,7,8,10,12,13,14,15,16,18,20,21,22,23,24,25,
        34,35,36,38,40,41,42,44,46,47,48,49,50,51
    };
    uint8_t props[16] = {12}, model[408] = {0}, data[EHR_EZ_DATA_BYTES] = {0};
    ehr_bytes asset = {model,sizeof model}, base = {data,sizeof data}, config = {props,sizeof props};
    put(model+8,0x90010000);
    put(model+28,0xfffffffc);
    put(model+32,sizeof model-28);
    uint8_t *tag = model + 36;
    put(tag,1); put(tag+4,312);
    for (unsigned i = 0; i < EHR_BIND_POINTS; ++i) put(tag+8+i*8,150);
    tag += 312;
    put(tag,2); put(tag+4,12); put(tag+8,1500);
    tag += 12;
    put(tag,8); put(tag+4,44);
    memcpy(tag+8,bones,sizeof bones);
    ehr_rig rig;
    assert(!ehr_rig_read(base,asset,config,&rig)); /* missing model unit */
    put(props+12,8192);
    assert(ehr_rig_read(base,asset,config,&rig));
    assert(rig.quadruped && rig.bind[11].x == 119 && rig.height == 29);
    assert(rig.unscaled[11].x == 150 && rig.model_height == 36);
    ehr_targets previous = {0};
    previous.point[0] = (ehr_vec){800,1200,-400};
    ehr_vec neck = ehr_rig_reset_neck(&rig,&previous);
    assert(neck.x == 150 && !neck.y && !neck.z);
    ehr_actor actor = {0};
    ehr_sample sample = {0};
    ehr_skeleton a,b;
    assert(ehr_rig_pose(&rig,&sample,&actor,&a));
    sample.channel[60] = 512; /* jaw */
    sample.channel[66] = 1024; /* tail */
    assert(ehr_rig_pose(&rig,&sample,&actor,&b));
    assert(memcmp(&a.bone[51].axes,&b.bone[51].axes,sizeof(ehr_axes)));
    assert(memcmp(&a.bone[25].origin,&b.bone[25].origin,sizeof(ehr_vec)));
    assert(!memcmp(&a.bone[47],&b.bone[47],sizeof(ehr_joint)));
    props[0] = 14;
    assert(!ehr_rig_read(base,asset,config,&rig));
    props[0] = 12;
    tag[8] = 69;
    assert(!ehr_rig_read(base,asset,config,&rig));
    tag[8] = bones[0];
    put(tag+4,40);
    assert(!ehr_rig_read(base,asset,config,&rig));
}

static void staff(void) {
    /* A two-key curve on each axis. The first two move in opposite
     * directions over four ticks, with zero slopes at the endpoints. */
    uint8_t data[80] = {6,0,14,0,76};
    uint8_t *block = data+16;
    block[0] = 1;
    block[2] = 4;
    block[4] = 60;
    block[6] = 63;
    for (unsigned i=0; i<3; ++i) {
        block[10+2*i] = (uint8_t)(16+12*i);
        uint8_t *key = block+22+14*i;
        key[5] = 2;
        key[9] = 2;
        if (i != 2) key[10] = 128;
        if (i == 1) key[11] = 255;
    }
    int16_t angle[3];
    ehr_bytes view = {data,sizeof data};
    const int expected[] = {20,64,108,128,128};
    for (unsigned t=0; t<5; ++t) {
        assert(ehr_staff_angles(view,0,t,angle));
        assert(angle[0]==expected[t] && angle[1]==-expected[t] && !angle[2]);
    }
    assert(!ehr_staff_angles(view,6,0,angle));
    assert(!ehr_staff_angles(view,0,255,angle));
    for (view.length=0; view.length<sizeof data; ++view.length)
        assert(!ehr_staff_angles(view,0,0,angle));
    block[22+5] = 12;
    assert(!ehr_staff_angles(view,0,0,angle));
    block[22+5] = 2;
    block[22+9] = 0;
    assert(!ehr_staff_angles(view,0,0,angle));
}

static void contact(void) {
    ehr_contact_table table = {.count = {1,EHR_MAX_CONTACTS}};
    ehr_collision before = {0}, after = {0};
    unsigned last = EHR_MAX_CONTACTS-1;
    table.strikes[1][2] = 1u<<last;
    ehr_ball target = {{0,0,0},10};
    before.body[0][0] = after.body[0][0] = target;
    before.body[1][last] = (ehr_ball){{-80,12,0},5};
    after.body[1][last] = (ehr_ball){{80,12,0},5};
    assert(!ehr_overlap(target,before.body[1][last]) && !ehr_overlap(target,after.body[1][last]));
    assert(ehr_strike_mask(&table,&before,&after,1,2,0) == 1);
    /* Catches inspect the entire mask, including lower numbered joints. */
    table.count[0] = 2;
    after.body[0][1] = target;
    table.hit_joint[1] = table.joint[0][1] = 6;
    assert(ehr_strike_mask(&table,&before,&after,1,2,0) == (1u | 1u<<6));
    table.hit_joint[0] = table.joint[0][0] = 13;
    assert(ehr_strike_mask(&table,&before,&after,1,2,0) == (1u<<6 | 1u<<13));
    /* A weapon protects its own spheres, never the fighter behind it. */
    table.hit_joint[0] = table.joint[0][0] = 17;
    assert(ehr_strike_mask(&table,&before,&after,1,2,1u<<17) == (1u<<6));
    table.count[0] = 1;
    assert(!ehr_strike_mask(&table,&before,&after,1,2,1u<<17));
    assert(ehr_strike_mask(&table,&before,&after,1,2,0) == (1u<<17));
    /* The tail can attack as joint 22, but takes a hit at the pelvis. */
    table.joint[0][0] = 22;
    table.hit_joint[0] = 1;
    assert(ehr_strike_mask(&table,&before,&after,1,2,0) == (1u<<1));
    assert(!ehr_strike_mask(&table,&before,&after,1,2,1u<<22));
    table.hit_joint[0] = table.joint[0][0] = 17;
    assert(!ehr_strike_mask(&table,&before,&after,1,1,0));
    assert(!ehr_strike_mask(&table,&before,&after,0,2,0));
    assert(!ehr_strike_mask(&table,&before,&after,1,EHR_GROUPS,0));
    ++table.count[1];
    assert(!ehr_strike_mask(&table,&before,&after,1,2,0));
    --table.count[1];
    after.body[0][0].center.y = -4;
    assert(!ehr_strike_mask(&table,&before,&after,1,2,0));
    after.body[0][0] = target;
    before.body[1][last].radius = 0;
    assert(!ehr_strike_mask(&table,&before,&after,1,2,0));

    /* US lifthigh-19 at tick 1522. A floating-point capsule misses
     * this guard by less than two units. Moving the target one unit
     * farther away must still miss in the quantized projection. */
    before.body[1][last] = (ehr_ball){{-228,89,51},133};
    after.body[1][last] = (ehr_ball){{-175,998,-75},133};
    after.body[0][0] = (ehr_ball){{-441,163,109},92};
    assert(ehr_strike_mask(&table,&before,&after,1,2,0) == (1u<<17));
    --after.body[0][0].center.x;
    assert(!ehr_strike_mask(&table,&before,&after,1,2,0));
}

static void options(void) {
    uint8_t data[56] = {0};
    /* A false link embedded in a response option, then a timed mask
     * followed by a real link. */
    data[16] = 0x20;
    const uint8_t link[] = {9,2,34,1,4,9,0,0};
    memcpy(data+20,link,sizeof link);
    data[22] = 17;
    data[36] = 0xa0; data[38] = 1; data[40] = 2; data[42] = 6;
    put(data+44,0x10100);
    memcpy(data+48,link,sizeof link);
    const uint8_t words[0xd5] = {
        [9]=2,[0x20]=5,[0x89]=2,[0xa0]=3,[0xb4]=3,[0xc1]=1,[0xc3]=1,[0xd0]=1
    };
    ehr_action a = {.commands = {data,sizeof data},.damage=1,.option_words=words};
    ehr_action quick = {.damage=10,.start=13}, heavy = {.damage=16,.start=14};
    assert(ehr_action_priority(&quick,&heavy)<0 && ehr_action_priority(&heavy,&quick)>0);
    --heavy.damage;
    assert(ehr_action_priority(&quick,&heavy)>0 && ehr_action_priority(&heavy,&quick)<0);
    --heavy.start;
    assert(!ehr_action_priority(&quick,&heavy) && !ehr_action_priority(&heavy,&quick));
    ehr_action change = {.protect=5,.expose=12};
    assert(!ehr_action_protected(&change,4) && ehr_action_protected(&change,5));
    assert(ehr_action_protected(&change,11) && !ehr_action_protected(&change,12));
    change.expose = 0;
    assert(ehr_action_protected(&change,12));

    /* The victim's free flight starts and lands inside the paired
     * action. A partial key or an empty interval cannot launch it. */
    uint8_t toss[24] = {6,0,15,0, 0x1b,100,5,0, 14,0,15,0};
    ehr_action victim = {.kind=15,.clip={.ticks=20},.commands={toss,sizeof toss}};
    ehr_pairing pair;
    assert(ehr_action_pair(&victim,0,&pair) && pair.toss==toss+4 && pair.hit==15);
    for (size_t n=8; n<sizeof toss; ++n) {
        victim.commands.length=n;
        assert(!ehr_action_pair(&victim,0,&pair));
    }
    victim.commands.length=sizeof toss;
    toss[10]=5;
    assert(!ehr_action_pair(&victim,0,&pair));
    toss[10]=21;
    assert(!ehr_action_pair(&victim,0,&pair));
    /* A separate fall has its own timeline. Its last key need not fit
     * inside the held clip. */
    toss[18]=0x63; toss[19]=0x4f;
    assert(ehr_action_pair(&victim,0,&pair) && pair.launch==toss+4 && !pair.toss);

    /* Yuffie and Sasuke insert option 23 between the catch and flight. */
    uint8_t linked[28] = {6,0,15,0, 0x23,1,0,0, 0x1b,100,5,0, 14,0,15,0};
    victim.commands = (ehr_bytes){linked,sizeof linked};
    assert(ehr_action_pair(&victim,0,&pair) && pair.toss==linked+8 && !pair.launch);
    victim.commands.length--;
    assert(!ehr_action_pair(&victim,0,&pair));

    uint8_t direct[20] = {5,0,9,1,0,0,0,0, 1,0,0,0,0,0,0x10,0, 3,0,0,8};
    ehr_action grab = {.kind=24,.commands={direct,sizeof direct}};
    assert(ehr_action_pair(&grab,1,&pair) && pair.snap && pair.turn==2048);
    grab.commands.length=12;
    assert(!ehr_action_pair(&grab,1,&pair));

    /* A floor pair can have a state header, a command with an
     * eight-byte payload and a timed rewind. A header on its own,
     * truncated loop or reversed interval is not playable. */
    uint8_t lead[] = {
        0x61,0,0,0,0,0,0,0, 1,0,0,0,5,1,1,0,
        5,3,9,1,0,0,0,0, 4,0,0,0,3,0,1,0,
        9,0x1a,10,1,20,21,0,0, 0x1a,3,19,0,25,0,0,0
    };
    ehr_action hold = {.clip={.ticks=24},.commands={lead,sizeof lead}};
    assert(ehr_action_pair(&hold,1,&pair));
    assert(pair.partner==265 && pair.damage==3 && pair.turn==0);
    assert(pair.branch==266 && pair.branch_tick==20);
    assert(pair.loop_from==3 && pair.loop_to==19 && pair.timer==25 && pair.loops==1);
    for (size_t n=0; n<24; ++n) {
        hold.commands.length=n;
        assert(!ehr_action_pair(&hold,1,&pair));
    }
    for (size_t n=41; n<sizeof lead; ++n) {
        hold.commands.length=n;
        assert(!ehr_action_pair(&hold,1,&pair));
    }
    hold.commands.length=sizeof lead;
    lead[42]=25;
    assert(!ehr_action_pair(&hold,1,&pair));
    lead[42]=3;
    assert(!ehr_action_pair(&hold,1,&pair));
    lead[42]=19;
    lead[43]=2;
    lead[44]=0;
    assert(ehr_action_pair(&hold,1,&pair) && pair.timer==0 && pair.loops==2);
    uint8_t follow[] = {0x61,0x40,0,0x80,0,0,0,0, 0x27,7,0,0, 6,0,5,0};
    victim.commands=(ehr_bytes){follow,sizeof follow};
    assert(ehr_action_pair(&victim,0,&pair) && pair.hit==5 && pair.floor==EHR_FLOOR+1);

    assert(!ehr_action_ignore(&a,1) && ehr_action_ignore(&a,6) == 0x10100);
    assert(!ehr_action_ignore(&a,7));
    assert(!ehr_action_follow(&a,3,2) && !ehr_action_follow(&a,7,1));
    assert(ehr_action_follow(&a,4,2) == 290 && ehr_action_follow(&a,9,2) == 290);
    for (unsigned n=0; n<sizeof data; ++n) {
        a.commands.length=n;
        assert(!ehr_action_follow(&a,7,2));
        if (n<48) assert(!ehr_action_ignore(&a,5));
    }
    a.damage=0;
    a.release=3;
    a.commands=(ehr_bytes){data+44,12};
    assert(ehr_action_follow(&a,7,2)==290);

    /* A preset replaces the literal, even if the first window has
     * not yet closed. A truncated preset cannot change the mask. */
    uint8_t masks[] = {
        [16]=0xa0,0,1,0, 1,0,12,0, 1,0,0,0,
        0x89,8,3,0, 4,0,6,0
    };
    const uint32_t presets[EHR_MASKS] = {[8]=0xf00};
    ehr_action strike = {.commands={masks,sizeof masks},.damage=1,
                         .option_words=words,.ignore_masks=presets};
    assert(ehr_action_ignore(&strike,2)==1 && !ehr_action_ignore(&strike,3));
    assert(ehr_action_ignore(&strike,4)==0xf00 && !ehr_action_ignore(&strike,7));
    masks[29] = EHR_MASKS;
    assert(!ehr_action_ignore(&strike,4));
    for (strike.commands.length=28; strike.commands.length<sizeof masks; ++strike.commands.length)
        assert(ehr_action_ignore(&strike,4)==1);

    /* A new press can queue a link before the active window. A timed
     * replacement becomes eligible the frame after it activates. */
    const uint8_t branches[] = {
        2,0,0,0, 9,2,34,1,4,9,0,0,
        0xb4,2,5,0,35,1,8,11,0,0,0,0
    };
    a.commands = (ehr_bytes){branches,sizeof branches};
    unsigned delay = 99;
    assert(ehr_action_branch(&a,1,2,&delay)==290 && delay==3);
    assert(!ehr_action_branch(&a,1,3,&delay) && !delay);
    assert(ehr_action_branch(&a,5,2,&delay)==290 && !delay);
    assert(ehr_action_branch(&a,6,2,&delay)==291 && delay==2);
    assert(ehr_action_follow(&a,6,2)==290 && ehr_action_follow(&a,8,2)==291);
    assert(!ehr_action_branch(&a,12,2,&delay) && !delay);
    --a.commands.length;
    assert(ehr_action_branch(&a,6,2,&delay)==290 && !delay);
    /* A new press and an ordinary link can overlap. Use command
     * order for priority, and only queue the regular branch early. */
    const uint8_t priority[] = {
        2,0,0,0, 9,0x3f,36,1,4,9,0,0, 9,2,37,1,4,12,0,0,
        9,0,38,1,4,9,0,0, 9,0x3d,39,1,4,12,0,0
    };
    a.commands = (ehr_bytes){priority,sizeof priority};
    assert(ehr_action_chain(&a,5,2,0x3f,&delay)==292 && !delay);
    assert(ehr_action_chain(&a,5,2,0,&delay)==293 && !delay);
    assert(ehr_action_chain(&a,1,2,0x3f,&delay)==293 && delay==3);
    assert(ehr_action_chain(&a,5,0,0x3d,&delay)==294 && !delay);
    assert(ehr_action_chain(&a,10,0,0x3d,&delay)==295 && !delay);

    /* Guard can precede the dedicated high chord or follow it,
     * depending on the fighter. Array order is immaterial. */
    uint8_t chords[] = {2,0,0,0, 9,0x37,1,1,5,12,0,0, 9,0x38,2,1,3,12,0,0, 9,0,3,1,2,12,0,0};
    a.commands = (ehr_bytes){chords,sizeof chords};
    const unsigned held[] = {0,0x38,0x37};
    assert(!ehr_action_choose(&a,5,NULL,0));
    assert(ehr_action_choose(&a,2,held,3)==259);
    assert(ehr_action_choose(&a,4,held,3)==258);
    assert(ehr_action_choose(&a,6,held,3)==257);
    assert(ehr_action_choose(&a,6,held,2)==258);
    assert(!ehr_action_choose(&a,13,held,3));

    /* A fixed start differs from an ordinary early reservation.
     * A press at the deadline still waits for the next update. */
    const uint8_t queue[] = {2,0,0,0, 9,1,88,1,6,16,16,0};
    a.commands = (ehr_bytes){queue,sizeof queue};
    assert(!ehr_action_branch(&a,5,1,&delay) && !delay);
    assert(ehr_action_branch(&a,6,1,&delay)==344 && delay==10);
    assert(ehr_action_branch(&a,15,1,&delay)==344 && delay==1);
    assert(ehr_action_branch(&a,16,1,&delay)==344 && delay==1);
    assert(!ehr_action_branch(&a,17,1,&delay) && !delay);
    assert(!ehr_action_follow(&a,12,1));

    /* Tumble loops change motion on a marker, and keep the most
     * recent complete landing option if the next one is truncated. */
    const uint8_t fall[] = {
        0x0b,1,6,8, 0,0,0,0, 0x1d,4,34,1,
        0x91,0,2,0, 35,1,0,0, 0x91,0,6,0, 36,1,0,0
    };
    const uint8_t widths[0xd5] = {[0x0b]=2,[0x1d]=1,[0x91]=2};
    ehr_action roll = {.commands={fall,sizeof fall},.option_words=widths,.tumble=1};
    assert(!ehr_action_tumble(&roll,3,0));
    assert(ehr_action_tumble(&roll,4,0) == 290);
    assert(!ehr_action_tumble(&roll,1,1));
    assert(ehr_action_tumble(&roll,5,1) == 291);
    assert(ehr_action_tumble(&roll,6,1) == 292);
    for (roll.commands.length=0; roll.commands.length<sizeof fall; ++roll.commands.length)
        assert(ehr_action_tumble(&roll,6,1) == (roll.commands.length >= 20 ? 291u : 0u));

    /* A later breakfall marker replaces both the action and its
     * landing plane. A partial operand must not replace either. */
    const uint8_t recovery[] = {
        0x0b,1,6,8, 0,0,0,0, 0x9d,0,1,0x40, 37,1,0,0, 12,3,0,0,
        0x9d,0,4,0x40, 38,1,0,0, 44,0,0,0
    };
    const uint8_t planes[0xd5] = {[0x0b]=2,[0x9d]=3};
    ehr_action tech = {.commands={recovery,sizeof recovery},.option_words=planes};
    int height = 0;
    assert(!ehr_action_breakfall(&tech,0,&height));
    assert(ehr_action_breakfall(&tech,1,&height)==293 && height==780);
    assert(ehr_action_breakfall(&tech,4,&height)==294 && height==44);
    for (tech.commands.length=0; tech.commands.length<sizeof recovery; ++tech.commands.length) {
        height = 0;
        assert(ehr_action_breakfall(&tech,5,&height)==(tech.commands.length >= 20 ? 293u : 0u));
        assert(height==(tech.commands.length >= 20 ? 780 : 0));
    }

    const uint8_t expenses[] = {
        2,0,0,0, 0xd0,6,3,0, 0xd0,3,3,0, 0xd0,8,4,0,
        0xff,1,1,1, 0xd0,9,3,0
    };
    a.debit=1;
    a.commands = (ehr_bytes){expenses,sizeof expenses};
    assert(ehr_action_debit(&a,3)==9 && ehr_action_debit(&a,4)==8);
    assert(!ehr_action_debit(&a,1));
    a.commands = (ehr_bytes){0};
    assert(!ehr_action_debit(&a,3));
    a.debit=0;

    /* Visibility and the contact table change on independent ticks.
     * The four bytes at offset 4 are part of the header. */
    const uint8_t switcher[] = {5,0,0,0, 0xc1,1,1,0x80, 0xc1,1,2,0x80,
                                0xc3,2,3,0x40, 0xc1,0,5,0x80};
    a.commands = (ehr_bytes){switcher,sizeof switcher};
    unsigned weapon = 0, mode = 1;
    for (unsigned t=1; t<=5; ++t) {
        ehr_action_weapon(&a,t,&weapon,&mode);
        assert(weapon == (t>=2 && t<5) && mode == (t<3 ? 1u : 2u));
    }
    for (a.commands.length=0; a.commands.length<12; ++a.commands.length) {
        ehr_action_weapon(&a,2,&weapon,&mode);
        assert(!weapon);
    }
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

static void terrain(void) {
    /* The same X/Z can have an apron, two playable floors and a ceiling. */
    ehr_stage s = {0};
    s.plane[0] = (ehr_plane){.type=2, .normal.y=4096, .center.y=-800, .half_height=400, .extent=600};
    s.plane[1] = (ehr_plane){.type=5, .normal.y=4096,
                             .corner={{0,0,0},{400,0,0},{0,0,400}}};
    s.plane[2] = s.plane[3] = s.plane[0];
    s.plane[2].center.y = 50;
    s.plane[2].flags = 0xb44;
    s.plane[3].center.y = 200;
    s.plane[3].normal.y = -4096;
    s.count = 4;
    assert(ehr_stage_floor(&s,100,100,500,42)==0);
    assert(ehr_stage_floor(&s,200,200,0,42)==0);
    assert(ehr_stage_floor(&s,201,200,0,42)==-800);
    assert(ehr_stage_floor(&s,100,100,-1,42)==-800);
    assert(ehr_stage_floor(&s,500,100,100,42)==42);
    assert(ehr_stage_floor(&s,100,100,-801,42)==42);

    /* A finite wall, then a diagonal. Rounding down on the first
     * correction leaves the second capsule probe one unit to resolve. */
    int wall;
    ehr_vec base = {0,0,0};
    s.count = 1;
    s.plane[0] = (ehr_plane){.type=4, .normal.x=-4096, .center={200,700,0},
                             .half_height=700, .extent=300};
    assert(ehr_stage_clip(&s,base,0,1700,&wall).x==-312 && wall==1024);
    assert(ehr_stage_clip(&s,base,1600,3300,&wall).x==0 && !wall);
    assert(ehr_stage_clip(&s,(ehr_vec){0,0,350},0,1700,&wall).x==0 && !wall);
    int outside;
    s.plane[0].flags = 0xc08;
    assert(ehr_stage_shot(&s,base,204,&outside).x==0 && outside);
    assert(ehr_stage_ball(&s,base,204).x==-4);
    assert(ehr_stage_clip(&s,base,0,1700,&wall).x==-312 && wall==1024);
    s.plane[0].flags = 0x5008;
    assert(ehr_stage_shot(&s,base,204,&outside).x==-4 && !outside);
    s.plane[0].type = 6;
    s.plane[0].normal = (ehr_vec){2896,0,2896};
    s.plane[0].center.x = 0;
    ehr_vec v = ehr_stage_clip(&s,base,0,1700,&wall);
    assert(v.x==363 && v.z==363 && wall==3584);
}

static void scenery(void) {
    ehr_arena *r = calloc(1,sizeof *r);
    assert(r);
    r->stage = EHR_TRAIN;
    ehr_ring_point p = {.group=3};
    assert(ehr_ring_at(r,&p,15).x==1780);
    assert(ehr_ring_at(r,&p,16).x==-30656);
    assert(ehr_ring_at(r,&p,257).x==0);
    p.group = 8;
    assert(ehr_ring_at(r,&p,16).x==1904);
    p.group = 2;
    assert(ehr_ring_at(r,&p,60).z==120 && ehr_ring_at(r,&p,120).z==-120);
    r->stage = EHR_ELEVATOR;
    p.group = 11;
    ehr_vec a = ehr_ring_at(r,&p,2), b = ehr_ring_at(r,&p,129);
    assert(a.y==36 && a.z==-76 && b.y==-4776 && b.z==9548);
    p.group = 17;
    assert(ehr_ring_at(r,&p,129).y==4772);
    r->stage = EHR_AIRSHIP;
    r->pivot[5].y = 100;
    p.position.y = 900;
    p.group = 5;
    ehr_vec c = ehr_ring_at(r,&p,1024);
    assert(c.y==100 && c.z==800);
    p.group = 1;
    assert(ehr_ring_at(r,&p,1024).y==900);
    free(r);
}

static void material_edges(void) {
    uint32_t ink = 0xff00ff00u, color;
    float depth;
    ehr_target dst = {1,1,&color,&depth};
    match_sheet test = {&ink,1,1,1,0};
    match_frame *f = calloc(1,sizeof *f);
    assert(f);
    f->width = f->height = 1;
    f->count = 3;
    for (unsigned i=MAT_P1+1; i<=MAT_TOTAL; ++i) f->start[i] = 3;
    f->surface[MAT_P1] = &test;
    /* The edge covers the pixel within raster tolerance. Its interpolated
     * U is slightly negative even though the triangle is textured. */
    f->point[0] = (match_vertex){.50001f,0,1,0,0,{1,1,1}};
    f->point[1] = (match_vertex){4,0,1,1,0,{1,1,1}};
    f->point[2] = (match_vertex){.50001f,4,1,0,1,{1,1,1}};
    for (int filter=0; filter<=1; ++filter) {
        f->filter = filter;
        assert(match_draw(f,dst) && color==ink);
    }
    for (unsigned i=0; i<3; ++i) f->point[i].u = -1;
    assert(match_draw(f,dst) && color==0xffffffffu);
    /* Red light behind an opaque green fighter is hidden. In front it
     * adds yellow, leaving the fighter's depth available for other light. */
    f->count = f->start[MAT_TOTAL] = 6;
    for (unsigned i=0; i<3; ++i) {
        f->point[i].u = 0;
        f->point[i].z = 2;
        f->point[i+3] = f->point[i];
        f->point[i+3].z = 4;
        f->point[i+3].color = (ehr_vec3){1,0,0};
    }
    assert(match_draw(f,dst) && color==ink);
    float solid = depth;
    for (unsigned i=3; i<6; ++i) f->point[i].z = 1;
    assert(match_draw(f,dst) && color==0xffffff00u && depth==solid);
    /* Foreground rails are visible on a wide shot and disappear before
     * they reach the lens. Both views preserve the player's depth. */
    f->start[MAT_SPARK] = 6;
    for (unsigned i=0; i<3; ++i) f->point[i].z = 5000;
    assert(match_draw(f,dst) && color==ink);
    solid = depth;
    for (unsigned i=3; i<6; ++i) f->point[i].z = 4000;
    assert(match_draw(f,dst) && color==0xff798500u && depth==solid);
    for (unsigned i=3; i<6; ++i) f->point[i].z = 6000;
    assert(match_draw(f,dst) && color==ink && depth==solid);
    free(f);
}

int main(void) {
    tables();
    stream();
    curves();
    transitions();
    skeleton();
    quadruped();
    staff();
    contact();
    terrain();
    scenery();
    options();
    raster();
    material_edges();
    return 0;
}
