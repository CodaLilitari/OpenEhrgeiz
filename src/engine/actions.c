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

/* Read one complete option. A timing or mask payload can look like
 * a button link or damage event when read a word at a time. Stop at
 * unknown commands rather than interpreting their operands as opcodes. */
static const uint8_t *next_option(ehr_bytes data, size_t *pos) {
    if (!data.data || *pos > data.length || data.length - *pos < 4) return NULL;
    const uint8_t *c = data.data + *pos;
    size_t length;
    switch (c[0]) {
    case 2: case 3: case 7: case 0x0a: case 0x0e: case 0x14:
    case 0x27: case 0x28: case 0x39: case 0x3c: case 0x43:
    case 0x88: case 0x8b: case 0x9c: case 0xa2: case 0xa3: case 0xa5:
    case 0xa6: case 0xa9: case 0xac: case 0xc1: case 0xc2: case 0xc3:
    case 0xc4: case 0xc7: case 0xd0: case 0xd4: length = 4; break;
    case 9: case 0x0b: case 0x0d: case 0x1c: case 0x25: case 0x37:
    case 0x80: case 0x89: case 0x90: case 0x99: case 0xbc: length = 8; break;
    case 0xa0: length = 12; break;
    case 0x20: length = 20; break;
    default: return NULL;
    }
    if (length > data.length - *pos) return NULL;
    *pos += length;
    return c;
}

static size_t options(const ehr_action *a) {
    if (a->damage) return 16;
    unsigned first = a->commands.data[0];
    return first == 5 || (first&0x60) == 0x60 ? 8 : 4;
}

/* US EZ00 0x80030b64, 0x8004da18. The weapon can already be visible
 * while its contact volumes still follow the bare hand. */
void ehr_action_weapon(const ehr_action *action, unsigned time, unsigned *visible, unsigned *mode) {
    if (!action || !action->commands.data || !action->commands.length || !visible || !mode) return;
    size_t pos = options(action);
    const uint8_t *c;
    while ((c = next_option(action->commands,&pos))) {
        if (time != c[2]) continue;
        if (c[0] == 0xc1 && c[3] == 0x80) *visible = c[1];
        if (c[0] == 0xc3 && c[3] == 0x40) *mode = c[1];
    }
}

unsigned ehr_action_follow(const ehr_action *action, unsigned time, unsigned button) {
    if (!action || !action->commands.data || action->commands.length < 4 ||
        (!action->damage && !action->release)) return 0;
    size_t pos = options(action);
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
        if ((c[0] != 0x89 && c[0] != 0xa0) || time < ehr_u16(c+2) ||
            time < ehr_u16(c+4) || time > ehr_u16(c+6)) continue;
        if (c[0] == 0xa0) ignore |= ehr_u32(c+8);
        else for (unsigned k = 0; k < 4; ++k)
            if (c[1] & (1u << k)) ignore |= 15u << (4+4*k);
    }
    return ignore;
}

/* US EZ00. The command at the start of a coupled motion can be
 * preceded by a state header or by a link to the next phase. */
int ehr_action_pair(const ehr_action *a, int lead, ehr_pairing *out) {
    if (!a || !out || !a->commands.data || a->commands.length < 4) return 0;
    *out = (ehr_pairing){0};
    const uint8_t *c = a->commands.data;
    size_t size = a->commands.length;
    if (a->kind == 14 || a->kind == 15) out->floor = EHR_FLOOR;
    if (!lead) out->turn = 2048;
    if ((c[0]&0x60) == 0x60) {
        if (size < 12) return 0;
        if (c[1]&0x40) out->floor = EHR_FLOOR + (c[3]>>7);
        c += 8;
        size -= 8;
    }
    if (c[0] == 2 && ehr_u16(c+2) == 0xffff) {
        if (!lead) return 1;
        if (size < 12) return 0;
        c += 4;
        size -= 4;
    }
    if (lead) {
        if (c[0] != 5 || size < 8) return 0;
        out->damage = c[1];
        out->partner = ehr_u16(c+2);
        if (!out->partner) return 0;
        c += 8;
        size -= 8;
    } else {
        if (c[0] != 6) return 0;
        out->hit = ehr_u16(c+2);
        c += 4;
        size -= 4;
    }
    while (size >= 4) {
        size_t len = 4;
        if (c[0] == 2) out->next = ehr_u16(c+2);
        else if (c[0] == 3) out->turn += ehr_s16(ehr_u16(c+2));
        else if (c[0] == 0x0a) out->turn = ehr_s16(ehr_u16(c+2));
        else if (c[0] == 9 && size >= 8) {
            if (c[1] == 0x1a && c[4] && c[5] >= c[4]) {
                out->branch = ehr_u16(c+2);
                out->branch_tick = c[4];
            }
            len = 8;
        } else if (c[0] == 0x0d && size >= 8) len = 8;
        else if (c[0] != 0x0e && c[0] != 0x14 && c[0] != 0x27 && c[0] != 0x28) break;
        c += len;
        size -= len;
    }
    return 1;
}

unsigned ehr_action_damage(const ehr_action *action, unsigned tick) {
    if (!action || !action->commands.data || action->commands.length < 4) return 0;
    unsigned damage = 0;
    ehr_bytes s = action->commands;
    size_t pos = (s.data[0]&0x60) == 0x60 ? 8 : 0;
    if (s.length < pos+4 || s.data[pos] != 6) return 0;
    pos += 4;
    const uint8_t *c;
    while ((c = next_option(s,&pos)))
        if (c[0] == 0xac && (c[3]&0x40) && c[2] == tick) damage += c[1];
    return damage;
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
    out->recoil = out->response = out->counter = out->prepare = out->fire = out->lock = 0;
    out->force = out->force_counter = 0;
    out->pause_delay = out->pause_length = 0;
    out->debit = out->debit_time = out->change = 0;
    /* US EZ00 0x8002ec48, 0x8002f0a8. Nonattack branches can read
     * their recovery tick from the high byte of the command index. */
    out->kind = bank->commands.data[6+4*index];
    out->release = bank->commands.data[7+4*index];
    out->guard_delay = out->hit_delay = out->counter_delay = out->immediate = out->slow = 0;
    const uint8_t *c = out->commands.data;
    if (out->commands.length >= 16 && ((ehr_u16(c) & 0x260) == 0x260 ||
                                       (ehr_u32(c) & 0x40060) == 0x40060)) {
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
    size_t pos = options(out);
    while ((c = next_option(out->commands,&pos))) {
        if (c[0] == 0x27 && c[1] == 20) out->immediate = 1;
        if (c[0] == 0x27 && c[1] == 21) out->slow = 1;
        if (c[0] == 0xa3 && c[1] == 19) out->lock = c[2];
        if (c[0] == 0xd0) {
            out->debit = c[1];
            out->debit_time = c[2];
        }
        if (c[0] == 0xc7 && c[3] == 0xc0) out->change = c[2];
        if (c[0] == 0x1c) {
            if (c[2] == 255) out->prepare = c[5];
            else out->fire = c[2];
        }
        if (!out->damage) continue;
        if (c[0] == 0x43 && !c[1]) {
            out->pause_delay = c[2];
            out->pause_length = c[3];
        }
        if (c[0] == 7 && c[1] == 3) out->recoil = ehr_u16(c+2);
        if (c[0] == 0x20) {
            if (c[4] < 86) out->response = c[4];
            if (c[6] < 86) out->counter = c[6];
            if (c[5] < 86) out->force = c[5];
            if (c[7] < 86) out->force_counter = c[7];
        } else if (c[0] == 0x25) {
            out->guard_delay = (int)(c[1]^128) - 128;
            out->hit_delay = (int)(c[2]^128) - 128;
            out->counter_delay = (int)(c[5]^128) - 128;
        }
    }
    return 1;
}
