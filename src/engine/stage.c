/* Versus courses from the US disc. See docs/native-versus.md.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "stage.h"
#include "numeric.h"
#include <stdlib.h>
#include <string.h>

/* Order of the eleven entries in the US stage menu. Angles are in turns
 * of 4096, from the two-player camera and the direction of a held pad. */
static const struct {
    const char *name;
    int angle, pitch;
} menu[EHR_STAGES] = {
    {"Dome",           0, -216}, {"Roof",        512, -227},
    {"Airship",      316, -260}, {"Hong Kong",   512, -261},
    {"Train",        455, -273}, {"Colosseum",   512, -250},
    {"Dig Site",     512, -386}, {"Shelter",     512, -261},
    {"Elevator",     512, -318}, {"Underground",   0, -318},
    {"Computer",     512, -204}
};

const char *ehr_stage_name(unsigned index) {
    return index < EHR_STAGES ? menu[index].name : NULL;
}

static int half(const uint8_t *p) { return ehr_s16(ehr_u16(p)); }

static ehr_vec point(const uint8_t *p) {
    return (ehr_vec){half(p),half(p+2),half(p+4)};
}

/* US EZ00 0x80084660 indexes the arena file by base stage, but selects
 * the list WITHIN it by loaded variant. Each packet specifies its payload
 * in 32-bit words. Group delimiters do not carry geometry. */
static int planes(ehr_bytes bytes, unsigned offset, ehr_stage *out) {
    if (!bytes.data || offset >= bytes.length || (offset&3)) return 0;
    const uint8_t *p = bytes.data+offset, *end = bytes.data+bytes.length;
    unsigned walls = 0, floors = 0, group = 0;
    while (end-p >= 4) {
        unsigned type = p[0], size = 4*p[1], flags = ehr_u16(p+2);
        p += 4;
        if (size > (size_t)(end-p)) return 0;
        if (!type) return !size && !flags && walls && floors && !group;
        if (type == 128 || type == 129) {
            if (size || group != type-128) return 0;
            group ^= 1;
            continue;
        }
        if (out->count >= EHR_PLANES) return 0;
        ehr_plane *q = out->plane + out->count++;
        q->flags = (int)flags;
        q->type = (int)type;
        if (type >= 2 && type <= 4 && size == 12) {
            q->center = point(p);
            int sign = half(p+6);
            if (abs(sign) != 4096) return 0;
            q->extent = half(p+10);
            q->half_height = half(p+8);
            if (q->extent <= 0 || q->half_height <= 0) return 0;
            if (type == 2) {
                q->normal.y = sign;
                ++floors;
            } else {
                if (type == 3) q->normal.z = sign;
                else q->normal.x = sign;
                ++walls;
            }
        } else if (type == 5 && size == 76) {
            for (unsigned i=0; i<3; ++i) q->corner[i] = point(p+8*i);
            q->center = q->corner[0];
            q->normal = point(p+24);
            if (q->normal.y != 4096 || q->corner[1].y != q->center.y ||
                q->corner[2].y != q->center.y) return 0;
            ++floors;
        } else if (type == 6 && size == 60) {
            ehr_vec a = point(p), b = point(p+16);
            q->center = (ehr_vec){(a.x+b.x)/2,(a.y+b.y)/2,(a.z+b.z)/2};
            q->normal = point(p+32);
            q->distance = half(p+40);
            if (abs(q->normal.x) != 2896 || abs(q->normal.z) != 2896 ||
                q->normal.y || a.y == b.y) return 0;
            q->half_height = (abs(a.y-b.y)+1)/2;
            q->extent = (abs(a.x-b.x)*2896+2048)/4096;
            if (!q->extent) return 0;
            ++walls;
        } else return 0;
        p += size;
    }
    return 0;
}

int ehr_stage_read(const ehr_catalog *assets, ehr_bytes data, unsigned index, ehr_stage *out) {
    if (!out || !assets || !data.data || index >= EHR_STAGES ||
        data.length < EHR_MATCH_DATA_BYTES) return 0;
    /* The existing viewer reads a sector-aligned slice, starting at file
     * offset 0xce800. Resolve all addresses within this slice only. */
    enum { BASE = EHR_EZ_DATA_OFFSET + 0xf800 };
    const uint8_t *p = data.data;
    unsigned id = p[0xde29c-BASE + 2*index], variant = p[0xde2b4-BASE + index];
    if (!id || id >= 23 || variant >= 46 || variant%23 != id) return 0;
    memset(out,0,sizeof *out);
    out->index = index;
    out->angle = menu[index].angle;
    out->pitch = menu[index].pitch;
    out->record = ehr_u32(p+(0xe5a20-BASE)+4*variant);
    if (out->record < 334 || out->record > 369) return 0;
    /* Four arenas use tiled sprites behind their geometry. */
    for (unsigned i=0; i<4; ++i) {
        const uint8_t *sprite = p+(0xea368-BASE)+8*i;
        if (ehr_u16(sprite) == id) out->backdrop = ehr_u16(sprite+2);
    }
    if (out->backdrop && (out->backdrop < 47 || out->backdrop > 50)) return 0;
    unsigned record = ehr_u16(p+(0xe8884-BASE)+2*id);
    unsigned offset = ehr_u32(p+(0xe88b4-BASE)+4*variant)-0x800f4a30u;
    ehr_asset item;
    if (record != 537+id || !ehr_catalog_read(assets,record,&item) ||
        !planes(item.bytes,offset,out)) return 0;
    /* US EZ00 0x80084838. The first two entries are the player starts. */
    unsigned at = ehr_u32(p+(0xe8e80-BASE)+4*variant)-(0x80000000u+BASE);
    if ((at&3) || at > EHR_MATCH_DATA_BYTES-16) return 0;
    for (unsigned i=0; i<2; ++i) {
        const uint8_t *v = p+at+8*i;
        ehr_vec start = point(v);
        int floor = ehr_stage_floor(out,start.x,start.z,start.y,INT32_MIN);
        if (floor == INT32_MIN || abs(floor-start.y)>16) return 0;
        /* At the Dig Site, the first pose uses the authored elevation.
         * Ground support is already at the collision floor. */
        out->spawn_y[i] = start.y;
        start.y = floor;
        out->spawn[i] = start;
        /* Train's first yaw is signed. Normalizing before the first turn
         * changes the ankle transition chosen by the animation player. */
        out->yaw[i] = half(v+6);
    }
    return 1;
}

static int64_t side(ehr_vec a, ehr_vec b, int x, int z) {
    return (int64_t)(b.x-a.x)*(z-a.z) - (int64_t)(b.z-a.z)*(x-a.x);
}

static int inside(const ehr_plane *p, int x, int z) {
    if (p->type == 2)
        return abs(x-p->center.x) <= p->half_height+1 && abs(z-p->center.z) <= p->extent+1;
    const ehr_vec *v = p->corner;
    int64_t a = side(v[0],v[1],x,z), b = side(v[1],v[2],x,z), c = side(v[2],v[0],x,z);
    return (a>=0 && b>=0 && c>=0) || (a<=0 && b<=0 && c<=0);
}

int ehr_stage_floor(const ehr_stage *stage, int x, int z, int height, int fallback) {
    int floor = INT32_MIN;
    for (unsigned i=0; i<stage->count; ++i) {
        const ehr_plane *p = stage->plane+i;
        /* The 0xbxx apron outside a course is out of play. It can
         * overlap a real floor (notably underneath the Airship). */
        if (p->normal.y > 0 && (p->flags&0xf00)!=0xb00 &&
            p->center.y <= height && p->center.y > floor &&
            inside(p,x,z)) floor = p->center.y;
    }
    return floor == INT32_MIN ? fallback : floor;
}

static int wall_yaw(ehr_vec n) {
    if (!n.x) return n.z < 0 ? 2048 : 4096;
    if (!n.z) return n.x < 0 ? 1024 : 3072;
    return n.x < 0 ? (n.z < 0 ? 1536 : 512) : (n.z < 0 ? 2560 : 3584);
}

/* Each end of the body capsule makes a separate pass. Repeat the
 * lower correction at the upper probe's new X/Z (US EZ00 0x80095400).
 * The second pass matters at diagonal faces, even for the same wall. */
static ehr_vec clip_end(const ehr_stage *stage, ehr_vec result, int y, int radius, int *wall, int *outside) {
    for (unsigned i=0; i<stage->count; ++i) {
        const ehr_plane *p = stage->plane+i;
        if (p->normal.y || abs(y-p->center.y) > p->half_height) continue;
        ehr_vec n = p->normal;
        int x = result.x-p->center.x, z = result.z-p->center.z;
        int along = (x*n.z-z*n.x)/4096;
        if (abs(along) > p->extent) continue;
        /* A diagonal packet stores its signed plane constant. Deriving
         * this from the midpoint loses a unit on odd endpoints. */
        int dot = p->type == 6 ? (int)ehr_down(result.x*n.x+result.z*n.z,12)+p->distance
                               : (x*n.x+z*n.z)/4096;
        if (dot >= radius || dot <= -radius) continue;
        /* US EZ00.EXE 0x80076844. The Dome planes above the ropes
         * stop fighters but let a projectile through. Keep the ordinary
         * wall response for the ropes, posts and other arenas. */
        if (outside && stage->index == EHR_DOME && p->flags == 0xc08) {
            *outside = 1;
            continue;
        }
        /* US EZ00 0x800dafe4. Subtract the penetration after rounding. */
        int push = dot - radius;
        result.x -= (int)ehr_down(push*n.x,12);
        result.z -= (int)ehr_down(push*n.z,12);
        *wall = wall_yaw(n);
    }
    return result;
}
ehr_vec ehr_stage_shot(const ehr_stage *stage, ehr_vec at, int radius, int *outside) {
    int wall = 0;
    if (outside) *outside = 0;
    at = clip_end(stage,at,at.y,radius,&wall,outside);
    int floor = ehr_stage_floor(stage,at.x,at.z,at.y+radius,INT32_MIN);
    if (floor != INT32_MIN && at.y < floor+radius) at.y = floor+radius;
    return at;
}

ehr_vec ehr_stage_ball(const ehr_stage *stage, ehr_vec at, int radius) {
    return ehr_stage_shot(stage,at,radius,NULL);
}

ehr_vec ehr_stage_clip(const ehr_stage *stage, ehr_vec pelvis, int bottom, int top, int *wall) {
    *wall = 0;
    int half = (top-bottom)/2;
    ehr_vec at = clip_end(stage,pelvis,bottom+EHR_RADIUS,EHR_RADIUS,wall,NULL);
    if (half >= EHR_RADIUS)
        at = clip_end(stage,at,bottom+2*half-EHR_RADIUS,EHR_RADIUS,wall,NULL);
    return at;
}
