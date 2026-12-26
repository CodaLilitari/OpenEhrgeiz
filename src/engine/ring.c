/* DreamFactory ring packets and material pages. No drawing or disc I/O.
 * Copyright 2026 Andrei Kiralv. See docs/native-versus.md and NOTICE. */
#include "ring.h"
#include "numeric.h"
#include <string.h>

typedef struct transform {
    int valid;
    ehr_joint joint;
} transform;

/* Unlike the stage's 4-bit TIMs the audience is a separate 8-bit sprite
 * with the palette *after* the pixel block. Width in the header is in words. */
static int stands(const ehr_catalog *assets, ehr_arena *out) {
    ehr_asset a;
    ehr_pack pack;
    ehr_bytes b;
    if (!ehr_catalog_read(assets,47,&a) || !ehr_pack_open(a.bytes,&pack) ||
        !ehr_pack_at(&pack,1,&b) || b.length != 16 + EHR_STANDS_W*EHR_STANDS_H + 12 + 512 + 2)
        return 0;
    const uint8_t *p = b.data, *image = p + 16, *pal = image + EHR_STANDS_W*EHR_STANDS_H + 12;
    if (ehr_u32(p) != 2 || ehr_u32(p+8) != 1 || ehr_u16(p+12)*2 != EHR_STANDS_W ||
        ehr_u16(p+14) != EHR_STANDS_H || ehr_u16(pal-4) != 256 || ehr_u16(pal-2) != 1)
        return 0;
    for (unsigned y = 0; y < EHR_STANDS_H; ++y)
        for (unsigned x = 0; x < EHR_STANDS_W; ++x)
            out->stands[y][x] = (uint16_t)ehr_u16(pal + 2*(*image++));
    return 1;
}

static int material(ehr_bytes bytes, ehr_arena *out) {
    const uint8_t *p = bytes.data, *end = p + bytes.length;
    if (bytes.length < 4 || ehr_u32(p) != 12) return 0;
    p += 4;
    for (unsigned i = 0; i < 12; ++i) {
        if (end-p < 64 || ehr_u32(p) != 16 || ehr_u32(p+4) != 8 ||
            ehr_u32(p+8) != 44 || ehr_u16(p+12) != 256+16*i || ehr_u16(p+14) != 480 ||
            ehr_u16(p+16) != 16 || ehr_u16(p+18) != 1) return 0;
        const uint8_t *clut = p + 20;
        p += 52;
        unsigned size = ehr_u32(p), col = ehr_u16(p+4), y = ehr_u16(p+6);
        unsigned w = ehr_u16(p+8), h = ehr_u16(p+10);
        if (col < 512 || !w || !h || col+w > 576 || y+h > EHR_RING_SIDE ||
            size != 12+2*w*h || size > (size_t)(end-p)) return 0;
        unsigned x = 4*(col - 512);
        p += 12;
        for (unsigned j = 0; j < h; ++j)
            for (unsigned k = 0; k < w*2; ++k, ++p) {
                out->texture[y+j][x+2*k]   = (uint16_t)ehr_u16(clut + 2*(*p & 15));
                out->texture[y+j][x+2*k+1] = (uint16_t)ehr_u16(clut + 2*(*p >> 4));
            }
    }
    return p == end;
}

static int matrices(const uint8_t *p, unsigned size, transform *group) {
    if (size == 12) return 1;
    if (size != 136 || ehr_u32(p+8) != 14 || ehr_u32(p+12) != 124 ||
        ehr_u32(p+16) || ehr_u32(p+20) != 3) return 0;
    p += 24;
    for (unsigned n = 0; n < 3; ++n, p += 36) {
        unsigned id = ehr_u32(p);
        if (id >= 6 || group[id].valid) return 0;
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

static int mesh(ehr_bytes input, int near_side, ehr_arena *out) {
    const uint8_t *src = input.data;
    if (input.length < 48 || ehr_u32(src) != 0x80000003 || ehr_u32(src+4) != 20) return 0;
    const uint8_t *base = src+20, *end = src+input.length;
    unsigned faces = ehr_u32(base), start = ehr_u32(base+4), colors = ehr_u32(base+12);
    if (start < 32 || start >= faces || faces != ehr_u32(base+8) || faces >= colors ||
        colors > input.length-20 || ((faces-start)&7) || (start&3)) return 0;
    const uint8_t *v = base+start, *f = base+faces, *material = base+colors;
    transform group[6] = {0};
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
            op += arg;
            continue;
        }
        op += 8;
        if (command == -3) {
            if (arg >= 6 || !group[arg].valid) return 0;
            bone = arg;
        } else if (command == 1) {
            if (base+start-op < 4 || arg >= 256) return 0;
            unsigned n = ehr_u32(op);
            op += 4;
            if (!n || n > 256-arg || n > (size_t)(base+faces-v)/8) return 0;
            for (unsigned j = 0; j < n; ++j, v += 8) {
                live[arg+j] = 1;
                slots[arg+j] = vertex(v,&group[bone].joint);
            }
        } else if (command == -7) {
            if (arg < required || (arg&3) || arg > (size_t)(end-material)) return 0;
            material += arg;
            required = 0;
        } else if (command >= 27 && command <= 31) {
            unsigned stride = command == 27 ? 8 : 20;
            if (arg > (size_t)(base+colors-f)/stride) return 0;
            for (unsigned n = 0; n < arg; ++n, f += stride) {
                unsigned corners = command&1 ? 4 : 3;
                ehr_ring_point p[4];
                for (unsigned j = 0; j < corners; ++j) {
                    unsigned index = f[j], color = f[command == 28 || command == 29 ? 5 : 4+j];
                    unsigned need = 4*(color+1);
                    if (!live[index] || need > (size_t)(end-material)) return 0;
                    if (need > required) required = need;
                    const uint8_t *c = material+4*color;
                    static const unsigned offsets[] = {8,12,16,18};
                    const uint8_t *uv = command == 27 ? f : f+offsets[j];
                    p[j] = (ehr_ring_point){slots[index],uv[0],uv[1],c[0],c[1],c[2]};
                }
                unsigned page = command == 27 ? 0 : ehr_u16(f+14);
                if (page && page != 8 && page != 40) return 0;
                if (out->count > EHR_RING_TRIANGLES - (corners-2)) return 0;
                out->face[out->count++] = (ehr_surface){{p[0],p[1],p[2]},page != 0,page == 40,near_side};
                if (corners == 4)
                    out->face[out->count++] = (ehr_surface){{p[0],p[2],p[3]},page != 0,page == 40,near_side};
            }
        } else return 0;
    }
    return 0;
}

int ehr_ring_open(const ehr_catalog *assets, ehr_arena *out) {
    ehr_asset asset;
    ehr_pack pack;
    ehr_bytes q;
    if (!out || !ehr_catalog_read(assets,336,&asset) || !ehr_pack_open(asset.bytes,&pack))
        return 0;
    memset(out,0,sizeof *out);
    if (!ehr_pack_at(&pack,3,&q) || !material(q,out)) return 0;
    const unsigned part[] = {2,6,12};
    for (unsigned n = 0; n < 3; ++n)
        if (!ehr_pack_at(&pack,part[n],&q) || !mesh(q,n!=0,out)) return 0;
    return out->count != 0 && stands(assets,out);
}
