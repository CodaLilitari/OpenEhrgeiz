/* Portable action data for native versus. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "actions.h"
#include "numeric.h"

int ehr_actions_open(const ehr_catalog *assets, unsigned record, ehr_actions *out) {
    ehr_asset asset;
    ehr_pack pack;
    if (!out || !ehr_motion_open(assets, record, &out->motion) ||
        !ehr_catalog_read(assets, record, &asset) || !ehr_pack_open(asset.bytes, &pack) ||
        !ehr_pack_at(&pack, 0, &out->slots) || !ehr_pack_at(&pack, 1, &out->commands)) return 0;
    return record == 293 || out->slots.length == 1056;
}

unsigned ehr_action_slot(const ehr_actions *bank, unsigned index) {
    if (!bank || !bank->slots.data || index >= bank->slots.length/2) return 0;
    return ehr_u16(bank->slots.data + index*2);
}

/* Read the command prefix of a normal attack or its recoil. A timing
 * or mask payload can look like a button link when read a word at a time.
 * Leave unsupported commands and the following effects stream alone. */
static const uint8_t *next_option(ehr_bytes data, size_t *pos) {
    if (!data.data || *pos > data.length || data.length - *pos < 4) return NULL;
    const uint8_t *c = data.data + *pos;
    size_t length;
    switch (c[0]) {
    case 7: case 0x14: case 0x27: case 0x28: case 0xa9: length = 4; break;
    case 9: case 0x0b: case 0x25: case 0x89: case 0x90: length = 8; break;
    case 0xa0: length = 12; break;
    case 0x20: length = 20; break;
    default: return NULL;
    }
    if (length > data.length - *pos) return NULL;
    *pos += length;
    return c;
}

unsigned ehr_action_follow(const ehr_action *action, unsigned time, unsigned button) {
    if (!action || (!action->damage && !action->release)) return 0;
    size_t pos = action->damage ? 16 : 4;
    const uint8_t *c;
    while ((c = next_option(action->commands,&pos)))
        if (c[0] == 9 && c[1] == button && time >= c[4] && time <= c[5] &&
            !c[6] && !c[7]) return ehr_u16(c+2);
    return 0;
}

unsigned ehr_action_ignore(const ehr_action *action, unsigned time) {
    if (!action || !action->damage) return 0;
    size_t pos = 16;
    unsigned ignore = 0;
    const uint8_t *c;
    while ((c = next_option(action->commands,&pos))) {
        if ((c[0] != 0x89 && c[0] != 0xa0) || ehr_u16(c+2) != 1 ||
            time < ehr_u16(c+4) || time > ehr_u16(c+6)) continue;
        if (c[0] == 0xa0) ignore |= ehr_u32(c+8);
        else for (unsigned k = 0; k < 4; ++k)
            if (c[1] & (1u << k)) ignore |= 15u << (4+4*k);
    }
    return ignore;
}

static int commands(const ehr_actions *bank, unsigned index, ehr_bytes *out) {
    unsigned count = bank->motion.count;
    const uint8_t *p = bank->commands.data;
    size_t size = bank->commands.length;
    if (!p || index >= count || count > 65535 || size < 4u + 4u*count) return 0;
    size_t start = ehr_u16(p + 4 + 4*index);
    size_t end = index + 1 == count ? size : ehr_u16(p + 8 + 4*index);
    if (start < 4 + 4*count || start >= end || end > size || end - start < 4) return 0;
    *out = (ehr_bytes){p + start, end - start};
    return 1;
}

int ehr_action_load(const ehr_motion_tables *tables, const ehr_actions *character,
                    const ehr_actions *shared, unsigned id, ehr_action *out) {
    if (!out || !tables || !character || !shared) return 0;
    const ehr_actions *bank = id - shared->motion.first_id < shared->motion.count ?
                              shared : character;
    unsigned index = id - bank->motion.first_id;
    if (!commands(bank, index, &out->commands) ||
        !ehr_motion_decode(tables, &bank->motion, index, &out->clip) ||
        !ehr_motion_sample(&out->clip, 0, &out->first) ||
        !ehr_motion_sample(&out->clip, out->clip.ticks - 1, &out->last)) return 0;
    out->id = id;
    out->start = out->finish = out->recovery = out->level = out->damage = out->group = 0;
    out->recoil = out->response = out->counter = 0;
    /* US EZ00 0x8002ec48, 0x8002f0a8. Nonattack branches can read
     * their recovery tick from the high byte of the command index. */
    out->release = bank->commands.data[7+4*index];
    out->guard_delay = out->hit_delay = out->counter_delay = out->immediate = 0;
    const uint8_t *c = out->commands.data;
    if (out->commands.length >= 16 && (ehr_u16(c) & 0x260) == 0x260) {
        /* Windows are one-based on disc. Some commands only start another
         * action. Only count an attack with a nonempty window and damage. */
        if (c[4] && c[4] <= c[5] && c[4] <= out->clip.ticks && c[10]) {
            out->start = c[4];
            out->finish = c[5];
            out->recovery = c[6];
            out->level = c[9];
            out->damage = c[10];
            out->group = c[11];
            out->counter = out->response = out->level == 2 ? 24 : 1;
        }
    }
    size_t pos = out->damage ? 16 : (c[0]&0x60) == 0x60 ? 8 : 4;
    while ((c = next_option(out->commands,&pos))) {
        if (c[0] == 0x27 && c[1] == 20) out->immediate = 1;
        if (!out->damage) continue;
        if (c[0] == 7 && c[1] == 3) out->recoil = ehr_u16(c+2);
        if (c[0] == 0x20) {
            if (c[4] < 86) out->response = c[4];
            if (c[6] < 86) out->counter = c[6];
        } else if (c[0] == 0x25) {
            out->guard_delay = (int)(c[1]^128) - 128;
            out->hit_delay = (int)(c[2]^128) - 128;
            out->counter_delay = (int)(c[5]^128) - 128;
        }
    }
    return 1;
}
