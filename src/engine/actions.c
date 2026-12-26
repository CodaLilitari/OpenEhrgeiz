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

unsigned ehr_action_follow(const ehr_action *action, unsigned time, unsigned button) {
    if (!action || !action->commands.data || !action->damage || button > 2) return 0;
    const uint8_t *c = action->commands.data;
    for (size_t i = 36; i+8 <= action->commands.length; i += 4) {
        if (c[i] == 9 && c[i+1] == button && time >= c[i+4] && time <= c[i+5] &&
            !c[i+6] && !c[i+7]) return ehr_u16(c+i+2);
    }
    return 0;
}

unsigned ehr_action_ignore(const ehr_action *action, unsigned time) {
    if (!action || !action->commands.data || !action->damage) return 0;
    const uint8_t *c = action->commands.data;
    unsigned ignore = 0;
    for (size_t i = 36; i+8 <= action->commands.length; i += 4)
        if (c[i] == 0x89 && c[i+2] == 1 && c[i+3] == 0 &&
            time >= ehr_u16(c+i+4) && time <= ehr_u16(c+i+6)) {
            for (unsigned k = 0; k < 4; ++k)
                if (c[i+1] & (1u << k)) ignore |= 15u << (4+4*k);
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
        }
    }
    return 1;
}
