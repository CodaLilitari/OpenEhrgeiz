/* DreamFactory stage packets and material pages. No drawing or disc I/O.
 * Copyright 2026 Andrei Kiralv. See docs/native-versus.md and NOTICE. */
#include "ring.h"
#include "numeric.h"
#include <string.h>

enum { GROUPS = EHR_RING_GROUPS, TILES = 16 };

typedef struct transform {
    int valid;
    ehr_joint joint;
} transform;

/* Each picture consists of one or two side-by-side 8-bit strips with
 * the common palette AFTER the pixel blocks. Width is in words. */
static int stands(const ehr_catalog *assets, unsigned record, ehr_arena *out) {
    ehr_asset a;
    ehr_pack pack;
    ehr_bytes b;
    if (!ehr_catalog_read(assets,record,&a) || !ehr_pack_open(a.bytes,&pack) ||
        !ehr_pack_at(&pack,1,&b) || b.length < 4) return 0;
    const uint8_t *p = b.data, *end = p+b.length, *image[2];
    unsigned strips = ehr_u32(p)-1, width[2];
    if (strips != 1 && strips != 2) return 0;
    p += 4;
    for (unsigned i=0; i<strips; ++i) {
        if (end-p < 12 || ehr_u32(p+4) != 1) return 0;
        width[i] = 2*ehr_u16(p+8);
        unsigned height = ehr_u16(p+10);
        if (!width[i] || width[i] > EHR_STANDS_W-out->width ||
            !height || height > EHR_STANDS_H || (i && height != out->height)) return 0;
        p += 12;
        if (width[i]*height > (size_t)(end-p)) return 0;
        image[i] = p;
        p += width[i]*height;
        out->width += width[i];
        out->height = height;
    }
    if ((size_t)(end-p) != 524+((size_t)(p-b.data)&2) || ehr_u32(p+4) != 256 ||
        ehr_u16(p+8) != 256 || ehr_u16(p+10) != 1) return 0;
    const uint8_t *pal = p+12;
    uint16_t *dst = out->stands;
    for (unsigned y=0; y<out->height; ++y)
        for (unsigned i=0; i<strips; ++i)
            for (unsigned x=0; x<width[i]; ++x)
                *dst++ = (uint16_t)ehr_u16(pal + 2*(*image[i]++));
    return 1;
}

typedef struct tile {
    unsigned id, u, v, width, height, bpp;
} tile;

static int material(ehr_bytes bytes, tile *tiles, ehr_arena *out) {
    const uint8_t *p = bytes.data, *end = p + bytes.length;
    if (bytes.length < 4) return 0;
    unsigned count = ehr_u32(p);
    if (!count || count > TILES) return 0;
    p += 4;
    for (unsigned i=0; i<count; ++i) {
        if (end-p < 20 || ehr_u32(p) != 16) return 0;
        unsigned format = ehr_u32(p+4);
        if (format != 8 && format != 9) return 0;
        unsigned colors = format == 8 ? 16 : 256, size = 12+2*colors;
        unsigned cx = ehr_u16(p+12), cy = ehr_u16(p+14);
        if (ehr_u32(p+8) != size || (cx&15) || cx+colors > 1024 || cy >= 512 ||
            ehr_u16(p+16) != colors || ehr_u16(p+18) != 1 ||
            size+20 > (size_t)(end-p)) return 0;
        const uint8_t *clut = p+20;
        p += 8+size;
        unsigned col = ehr_u16(p+4), y = ehr_u16(p+6);
        unsigned w = ehr_u16(p+8), h = ehr_u16(p+10);
        if (col < 512 || !w || !h || col+w > 576 || y+h > EHR_RING_SIDE ||
            ehr_u32(p) != 12+2*w*h || 12+2*w*h > (size_t)(end-p)) return 0;
        unsigned pixels = format == 8 ? 4 : 2, x = 4*(col-512);
        tiles[i] = (tile){cy*64+cx/16, pixels*(col-512),y,pixels*w,h,16/pixels};
        p += 12;
        for (unsigned j=0; j<h; ++j, p+=2*w)
            for (unsigned k=0; k<w*pixels; ++k) {
                unsigned index = format == 8 ? (p[k/2] >> (4*(k&1)))&15 : p[k];
                out->texture[y+j][x+k] = (uint16_t)ehr_u16(clut+2*index);
            }
    }
    return p == end;
}

static const tile *find(const tile *tiles, unsigned id) {
    for (unsigned i=0; i<TILES; ++i)
        if (tiles[i].width && tiles[i].id == id) return tiles+i;
    return NULL;
}

static int matrices(const uint8_t *p, unsigned size, transform *group) {
    if (size == 12) return !ehr_u32(p+8);
    if (size < 28 || ehr_u32(p+8) != 14 || ehr_u32(p+12) != size-12 ||
        ehr_u32(p+16) || ehr_u32(p+size-4)) return 0;
    unsigned count = ehr_u32(p+20);
    if (count > GROUPS || size != 28+36*count) return 0;
    p += 24;
    for (unsigned n = 0; n < count; ++n, p += 36) {
        unsigned id = ehr_u32(p);
        if (id >= GROUPS || group[id].valid) return 0;
        group[id].valid = 1;
        ehr_joint *m = &group[id].joint;
        for (unsigned k = 0; k < 9; ++k) {
            int v = ehr_s16(ehr_u16(p+4+2*k));
            if (v < -4096 || v > 4096) return 0;
            m->axes.row[k/3][k%3] = (int16_t)v;
        }
        int x = ehr_s32(ehr_u32(p+24)), y = ehr_s32(ehr_u32(p+28)), z = ehr_s32(ehr_u32(p+32));
        if (x < -8192 || x > 8192 || y < -8192 || y > 8192 || z < -8192 || z > 8192)
            return 0;
        m->origin = (ehr_vec){x,y,z};
    }
    return 1;
}

static ehr_vec vertex(const uint8_t *p, const ehr_joint *m) {
    int x = ehr_s16(ehr_u16(p)), y = ehr_s16(ehr_u16(p+2)), z = ehr_s16(ehr_u16(p+4));
    int v[3];
    for (unsigned i = 0; i < 3; ++i) {
        const int16_t *r = m->axes.row[i];
        v[i] = (int)ehr_down((int64_t)r[0]*x + (int64_t)r[1]*y + (int64_t)r[2]*z,12);
    }
    /* The ring vertices use quarter units relative to player coordinates. */
    return (ehr_vec){4*(v[0]+m->origin.x),4*(v[1]+m->origin.y),4*(v[2]+m->origin.z)};
}

static int mesh(ehr_bytes input, unsigned part, const tile *tiles, ehr_arena *out) {
    const uint8_t *src = input.data;
    if (input.length < 48 || ehr_u32(src) != 0x80000003 || ehr_u32(src+4) != 20) return 0;
    const uint8_t *base = src+20, *end = src+input.length;
    unsigned faces = ehr_u32(base), start = ehr_u32(base+4), colors = ehr_u32(base+12);
    if (start < 32 || start >= faces || faces != ehr_u32(base+8) || faces >= colors ||
        colors > input.length-20 || ((faces-start)&7) || (start&3)) return 0;
    const uint8_t *v = base+start, *f = base+faces, *material = base+colors;
    transform group[GROUPS] = {0};
    group[1].valid = 1;
    for (unsigned i = 0; i < 3; ++i) group[1].joint.axes.row[i][i] = 4096;
    ehr_vec slots[256];
    uint8_t live[256] = {0};
    unsigned bone = 1, required = 0;
    const uint8_t *op = base+16;
    while (base+start-op >= 4) {
        int command = ehr_s32(ehr_u32(op));
        if (!command) return op+4 == base+start && v == base+faces &&
                             f == base+colors && material == end && !required;
        if (base+start-op < 8) return 0;
        unsigned arg = ehr_u32(op+4);
        if (command == -4) {
            if (arg > (size_t)(base+start-op) || !matrices(op,arg,group)) return 0;
            if (part == 2) {
                for (unsigned k=0; k<GROUPS; ++k) {
                    ehr_vec pivot = group[k].joint.origin;
                    out->pivot[k] = (ehr_vec){4*pivot.x,4*pivot.y,4*pivot.z};
                }
            }
            op += arg;
            continue;
        }
        op += 8;
        if (command == -3) {
            if (arg >= GROUPS || !group[arg].valid) return 0;
            bone = arg;
        } else if (command == 1) {
            if (base+start-op < 4 || arg >= 256) return 0;
            unsigned n = ehr_u32(op);
            op += 4;
            if (!n || n > 256-arg || n > (size_t)(base+faces-v)/8) return 0;
            for (unsigned j = 0; j < n; ++j, v += 8) {
                live[arg+j] = (uint8_t)(bone+1);
                slots[arg+j] = vertex(v,&group[bone].joint);
            }
        } else if (command == -7) {
            if (arg < required || (arg&3) || arg > (size_t)(end-material)) return 0;
            material += arg;
            required = 0;
        } else if (command == 6) {
            /* Ordering-table bias for the original painter. Both native
             * renderers already depth-test the triangles. */
            continue;
        } else if (command == 25 || (command >= 27 && command <= 31)) {
            unsigned stride = command < 28 ? 8 : 20;
            if (arg > (size_t)(base+colors-f)/stride) return 0;
            for (unsigned n = 0; n < arg; ++n, f += stride) {
                unsigned corners = command&1 ? 4 : 3;
                unsigned page = stride == 8 ? 0 : ehr_u16(f+14);
                const tile *t = page ? find(tiles,ehr_u16(f+10)) : NULL;
                if (stride == 20 && (!t || (page & ~0xe0u) != 8 ||
                    t->bpp != (page&128 ? 8u : 4u))) return 0;
                ehr_ring_point p[4];
                for (unsigned j = 0; j < corners; ++j) {
                    unsigned index = f[j];
                    unsigned color = f[command == 27 || command >= 30 ? 4+j : 5];
                    unsigned need = 4*(color+1);
                    if (!live[index] || need > (size_t)(end-material)) return 0;
                    if (need > required) required = need;
                    const uint8_t *c = material+4*color;
                    unsigned u = 0, v = 0;
                    if (t) {
                        static const unsigned offsets[] = {8,12,16,18};
                        u = f[offsets[j]];
                        v = f[offsets[j]+1];
                        if (u-t->u >= t->width || v-t->v >= t->height) return 0;
                        /* The 8-bit panels use half the page's UV width. */
                        if (t->bpp == 8) u += t->u;
                    }
                    p[j] = (ehr_ring_point){slots[index],(uint8_t)u,(uint8_t)v,
                                            c[0],c[1],c[2],(uint8_t)(live[index]-1)};
                }
                /* Small painted details can sit exactly on their backing
                 * quad. Give the entire authored polygon a consistent
                 * depth bias without changing any world positions. */
                float span = 0;
                for (unsigned j=0; j<corners; ++j) {
                    ehr_vec a = p[j].position, b = p[(j+1)%corners].position;
                    float x = (float)(a.x-b.x), y = (float)(a.y-b.y), z = (float)(a.z-b.z);
                    span += x*x + y*y + z*z;
                }
                float scale = 1.f - .00040f/(1.f + span/8000000.f);
                unsigned blend = (page>>5)&3;
                if (out->count > EHR_RING_TRIANGLES - (corners-2)) return 0;
                out->face[out->count++] = (ehr_surface){{p[0],p[1],p[2]},page != 0,blend,part,scale};
                if (corners == 4)
                    out->face[out->count++] = (ehr_surface){{p[0],p[2],p[3]},page != 0,blend,part,scale};
            }
        } else return 0;
    }
    return 0;
}

int ehr_ring_open(const ehr_catalog *assets, const ehr_stage *stage, ehr_arena *out) {
    ehr_asset asset;
    ehr_pack pack;
    ehr_bytes q;
    tile tiles[TILES] = {0};
    if (!out || !stage || !ehr_catalog_read(assets,stage->record,&asset) ||
        !ehr_pack_open(asset.bytes,&pack) || pack.count != 29) return 0;
    memset(out,0,sizeof *out);
    if (!ehr_pack_at(&pack,3,&q) || !material(q,tiles,out)) return 0;
    /* Member 0 is stage metadata, 3 contains TIMs, and the other
     * members are models or empty placeholders. */
    for (unsigned i=1; i<pack.count; ++i) {
        if (i == 3) continue;
        if (!ehr_pack_at(&pack,i,&q)) return 0;
        if (q.length <= 12) {
            if (i == 2) return 0;
            continue;
        }
        if (!mesh(q,i,tiles,out)) return 0;
    }
    if (!out->count || (stage->backdrop && !stands(assets,stage->backdrop,out))) return 0;
    out->record = stage->record;
    out->stage = stage->index;
    return 1;
}

/* The moving meshes have local pivots in the PACK. Translation uses
 * quarter-size coordinates, as in vertex(). Keep the simulation's
 * floor planes independent of the scenery. */
static void rotate(int *x, int *y, int a, int b, unsigned angle) {
    int s = ehr_sine(angle), c = ehr_sine(angle+1024);
    int u = *x-a, v = *y-b;
    *x = a + 4*(int)ehr_down((int64_t)u*c-(int64_t)v*s,14);
    *y = b + 4*(int)ehr_down((int64_t)u*s+(int64_t)v*c,14);
}

ehr_vec ehr_ring_at(const ehr_arena *r, const ehr_ring_point *p, unsigned tick) {
    unsigned group = p->group;
    ehr_vec v = p->position;
    if (group < 2 || group >= GROUPS) return v;
    ehr_vec pivot = r->pivot[group];
    unsigned phase = ((tick-1)*16)&4095;
    if (r->stage == EHR_TRAIN) {
        /* US EZ00 0x80059514. Six passing sections wrap independently
         * in reverse group order. The coupled car sways with its axle. */
        if (group >= 3 && group <= 8) {
            int x = (int)(phase*8140 >> 12);
            if (x + (8-group)*1365 >= 7287) x -= 8140;
            v.x += 4*x;
        }
        if (group >= 9 && group <= 11)
            rotate(&v.x,&v.y,pivot.x,pivot.y,tick*100);
        if (group == 2 || group == 11) {
            int z = (int)(tick%120);
            v.z += 4*(z<60 ? z-30 : 90-z);
        }
    } else if (r->stage == EHR_ELEVATOR && group >= 11 && group <= 17) {
        /* US EZ00 0x80058f68. The shaft moves down two depth units
         * per unit of rise. Round each axis before wrapping. */
        int travel = (int)phase*2387;
        int y = travel >> 12, z = (int)ehr_down(-2*travel,12);
        if (y + (17-group)*341 >= 2114) {
            y -= 2387;
            z += 4774;
        }
        v.y += 4*y;
        v.z += 4*z;
    } else if (r->stage == EHR_AIRSHIP && group == 5) {
        /* US EZ00 0x80058c7c, propeller around the X axis. */
        rotate(&v.y,&v.z,pivot.y,pivot.z,0u-tick*15);
    }
    return v;
}
