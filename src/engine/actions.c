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

/* Read one complete option. A payload may look like a button link or
 * damage event. Check each operand width even with a truncated table. */
static const uint8_t *next_option(const ehr_action *action, size_t *pos) {
    ehr_bytes data = action->commands;
    if (!action->option_words || !data.data || *pos >= data.length) return NULL;
    const uint8_t *c = data.data + *pos;
    if (!*c || *c >= 0xd5) return NULL;
    size_t length = 4u*action->option_words[*c];
    if (!length || length > data.length - *pos) return NULL;
    switch (*c) {
    case 9: case 0x0b: case 0x1c: case 0x25: case 0x2b: case 0x89: case 0x9a: if (length < 8) return NULL; break;
    case 0x3b: case 0x82: case 0x91: case 0xc0: if (length < 8) return NULL; break;
    case 0x20: if (length < 16) return NULL; break;
    case 0x0f: case 0x22: case 0xb4: case 0xa0: case 0x9d: if (length < 12) return NULL; break;
    }
    *pos += length;
    return c;
}

/* The contact command (04) can follow stance options. A low
 * grab, for example, has a 27 command before its attack profile. */
static size_t contact_offset(const ehr_action *a) {
    size_t pos = 8;
    while (pos < a->commands.length && a->commands.data[pos] == 0x27) pos += 4;
    return pos;
}

static size_t options(const ehr_action *a) {
    if (a->damage) return contact_offset(a)+8;
    unsigned first = a->commands.data[0];
    if (first == 0x0b || first == 0x27) return 0;
    return first == 5 || first == 0x21 || (first&0x60) == 0x60 ? 8 : 4;
}

/* US EZ00 0x80030b64, 0x8004da18. The weapon can already be visible
 * while its contact volumes still follow the bare hand. */
void ehr_action_weapon(const ehr_action *action, unsigned time, unsigned *visible, unsigned *mode) {
    if (!action || !action->commands.data || !action->commands.length || !visible || !mode) return;
    size_t pos = options(action);
    const uint8_t *c;
    while ((c = next_option(action,&pos))) {
        if (time != c[2]) continue;
        if ((c[0] == 0xc1 || c[0] == 0xd4) && (c[3]&0x80)) *visible = c[1];
        if (c[0] == 0xc3 && c[3] == 0x40) *mode = c[1];
    }
}

/* A multi-part attack can spend meter more than once, including
 * repeated visits to the same frame inside a bounded action loop. */
unsigned ehr_action_debit(const ehr_action *action, unsigned time) {
    if (!action || !action->debit || !action->commands.data || !action->commands.length) return 0;
    size_t pos = options(action);
    const uint8_t *c;
    unsigned cost = 0;
    while ((c = next_option(action,&pos)))
        if (c[0] == 0xd0 && time == c[2]) cost += c[1];
    return cost;
}

/* US EZ00 0x80039b70 and 0x8003dd4c. A fresh button can reserve
 * a branch before its start. The delay belongs to the link, so it
 * can outlive the contact animation. A zero delay runs immediately. */
static unsigned match_link(const ehr_action *action, unsigned time, const unsigned *keys,
                           unsigned count, unsigned *delay) {
    if (delay) *delay = 0;
    if (!action || !action->commands.data || action->commands.length < 4 ||
        (!action->damage && !action->release)) return 0;
    size_t pos = options(action);
    const uint8_t *c;
    if (!keys || !count) return 0;
    unsigned link = 0, selected = keys[0];
    while ((c = next_option(action,&pos))) {
        /* US EZ00 0x8003095c. Timed branches replace the original
         * link only after their activation tick. */
        /* US EZ00 0x80030164 appends conditions in command order.
         * The first usable condition wins (0x80038a58), even when
         * a fresh press also qualifies for the ordinary branch. */
        unsigned condition = c[1];
        if (link && condition != selected) continue;
        unsigned k = 0;
        while (k < count && keys[k] != condition) ++k;
        if (k == count) continue;
        if (c[0] == 0xb4 && time > c[2]) c += 2;
        else if (c[0] != 9) continue;
        if (time > c[5] || c[7]) continue;
        /* US EZ00 0x80039bb0. With a fixed start tick an input must
         * fall inside its window. Even a press on that last tick is
         * released by the queue on the following update. */
        if (c[6] && (!delay || time < c[4])) continue;
        if ((!delay || k) && time < c[4]) continue;
        selected = condition;
        link = ehr_u16(c+2);
        if (delay) {
            if (c[6]) *delay = c[6] > time ? c[6]-time : 1;
            else *delay = time < c[4] ? c[4]-time : 0;
        }
    }
    return link;
}

unsigned ehr_action_chain(const ehr_action *action, unsigned time, unsigned button,
                          unsigned single, unsigned *delay) {
    const unsigned keys[] = {button,single};
    return match_link(action,time,keys,single ? 2 : 1,delay);
}

unsigned ehr_action_choose(const ehr_action *action, unsigned time, const unsigned *keys,
                           unsigned count) {
    return match_link(action,time,keys,count,NULL);
}

unsigned ehr_action_branch(const ehr_action *action, unsigned time, unsigned button,
                           unsigned *delay) {
    return ehr_action_chain(action,time,button,0,delay);
}

unsigned ehr_action_follow(const ehr_action *action, unsigned time, unsigned button) {
    return ehr_action_branch(action,time,button,NULL);
}

/* US EZ00 0x800305d8 installs a new breakfall action and height
 * at each timed 9d command. A later command can replace the first. */
unsigned ehr_action_breakfall(const ehr_action *action, unsigned time, int *height) {
    if (!action || !action->commands.length || !height) return 0;
    size_t pos = options(action);
    const uint8_t *c;
    unsigned move = 0;
    while ((c = next_option(action,&pos))) {
        if (*c != 0x9d || c[2] > time) continue;
        move = ehr_u16(c+4);
        *height = ehr_s16(ehr_u16(c+8));
    }
    return move;
}

/* A tumbling hit can change animation in flight (1d), loop,
 * then enter the most recent landing branch (91). */
unsigned ehr_action_tumble(const ehr_action *action, unsigned time, int landing) {
    if (!action || !action->tumble || !action->commands.length) return 0;
    size_t pos = options(action);
    const uint8_t *c;
    unsigned move = 0;
    while ((c = next_option(action,&pos))) {
        if (!landing && *c == 0x1d && c[1] == time) return ehr_u16(c+2);
        if (landing && *c == 0x91 && ehr_u16(c+2) <= time) move = ehr_u16(c+4);
    }
    return move;
}

/* US EZ00 0x80039380. The direction is relative to the body.
 * Whether the opponent is behind it chooses the paired condition.
 * Option 3b also turns the body as the second part of a roll starts. */
unsigned ehr_action_roll(const ehr_action *action, unsigned time, unsigned way,
                         int reverse, int *turn) {
    if (!action || !turn || !action->commands.data || !action->commands.length) return 0;
    static const uint8_t conditions[] = {0x7c,0x7e,0x84,0x86};
    if (way >= 4) return 0;
    size_t pos = options(action);
    const uint8_t *c;
    while ((c = next_option(action,&pos))) {
        if (*c != 9 && *c != 0x3b) continue;
        if (time < c[4] || time > c[5]) continue;
        if (c[1] != conditions[way]+!!reverse && c[1] != 0x8a+!!reverse) continue;
        *turn = *c == 0x3b ? ehr_s16(ehr_u16(c+6)) : 0;
        return ehr_u16(c+2);
    }
    return 0;
}

/* US EZ00 0x80030648. Setting attack bit 9 again enables another
 * contact within one action, as in Django's multi-hit wake-up. */
int ehr_action_rearm(const ehr_action *action, unsigned time) {
    if (!action || !action->damage) return 0;
    size_t pos = options(action);
    const uint8_t *c;
    while ((c = next_option(action,&pos)))
        if (c[0] == 0xa1 && c[1] == 9 && c[2] == time) return 1;
    return 0;
}

unsigned ehr_action_ignore(const ehr_action *action, unsigned time) {
    if (!action || !action->damage) return 0;
    size_t pos = options(action);
    unsigned ignore = 0;
    const uint8_t *c;
    while ((c = next_option(action,&pos))) {
        /* 0x80030368 and 0x80030624 both replace the same time
         * window. 89 selects a preset and a0 supplies a literal mask. */
        if ((c[0] != 0x89 && c[0] != 0xa0) || time < ehr_u16(c+2)) continue;
        ignore = 0;
        if (time < ehr_u16(c+4) || time > ehr_u16(c+6)) continue;
        if (c[0] == 0xa0) ignore = ehr_u32(c+8);
        else if (action->ignore_masks && c[1] < EHR_MASKS) ignore = action->ignore_masks[c[1]];
    }
    return ignore;
}

/* A state header can introduce an input window (01) for the lead
 * or a stance option (27) for the victim before the pair command. */
static size_t pair_offset(ehr_bytes data) {
    size_t pos = (data.data[0]&0x60) == 0x60 ? 8 : 0;
    while (pos+4 <= data.length) {
        if (data.data[pos] == 1) pos += 8;
        else if (data.data[pos] == 0x27) pos += 4;
        else break;
    }
    return pos;
}

/* US EZ00. The command at the start of a coupled motion can be
 * preceded by a state header or by a link to the next phase. */
int ehr_action_pair(const ehr_action *a, int lead, ehr_pairing *out) {
    if (!a || !out || !a->commands.data || a->commands.length < 4) return 0;
    *out = (ehr_pairing){0};
    const uint8_t *c = a->commands.data;
    size_t size = a->commands.length;
    if (a->kind == 14 || a->kind == 15 || a->kind == 17) out->floor = EHR_FLOOR;
    if (!lead) out->turn = 2048;
    size_t pos = pair_offset(a->commands);
    if (pos+4 > size) return 0;
    if ((c[0]&0x60) == 0x60 && (c[1]&0x40)) out->floor = EHR_FLOOR + (c[3]>>7);
    c += pos;
    size -= pos;
    /* A directional shove orients the victim before the paired command. */
    while (!lead && size >= 8 && (c[0] == 3 || c[0] == 0x0a)) {
        if (c[0] == 3) out->turn += ehr_s16(ehr_u16(c+2));
        else out->turn = ehr_s16(ehr_u16(c+2));
        c += 4;
        size -= 4;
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
    while (size) {
        if (size < 4) return 0;
        size_t len = 4;
        if (c[0] == 2) out->next = ehr_u16(c+2);
        else if (c[0] == 3) out->turn += ehr_s16(ehr_u16(c+2));
        else if (c[0] == 0x0a) {
            /* Even a zero entry turn keeps authored ankle axes on exit. */
            out->entry = 1;
            out->turn = ehr_s16(ehr_u16(c+2));
        }
        else if (c[0] == (lead ? 0x11 : 0x12)) out->lift = c[2];
        else if (!lead && c[0] == 0x1b) {
            if (size < 20 || !c[2]) return 0;
            /* The off-axis Low throws hand off to a separate fall.
             * Their flight keys address that clip, not the held body. */
            if (ehr_u16(c+14)) out->launch = c;
            else {
                if (ehr_u16(c+4) < c[2] || ehr_u16(c+6) <= ehr_u16(c+4) ||
                    ehr_u16(c+6) > a->clip.ticks) return 0;
                out->toss = c;
            }
            len = 20;
        }
        else if (c[0] == 9) {
            if (size < 8) return 0;
            if (lead && c[4] && c[5] >= c[4] && !c[6] && !c[7] && ehr_u16(c+2)) {
                if (c[1] == 0) out->high = c;
                if (c[1] == 2) out->low = c;
                if (c[1] == 0x37) out->guard = c;
            }
            if (c[1] == 0x1a && c[4] && c[5] >= c[4]) {
                out->branch = ehr_u16(c+2);
                out->branch_tick = c[4];
            }
            len = 8;
        } else if (lead && c[0] == 0x1a) {
            /* US EZ00 0x8002f738. A timer keeps a paired loop live
             * until its last rewind. Positions in the clip start at one. */
            if (size < 8 || !c[1] || c[1] >= c[2] || c[2] > a->clip.ticks) return 0;
            out->loop_from = c[1];
            out->loop_to = c[2];
            out->timer = ehr_u16(c+4);
            out->loops = out->timer ? 1 : c[3];
            len = 8;
        } else if (lead && c[0] == 1) {
            /* On Lee's held High throw the lead goes straight to
             * the authored pose. Its exit turn follows this mask. */
            if (size < 8) return 0;
            if (ehr_u32(c+4)&0x100000) out->snap = 1;
            len = 8;
        } else if (c[0] == 0x0d || (lead && c[0] == 4)) {
            if (size < 8) return 0;
            len = 8;
        }
        else if (c[0] != 0x0e && c[0] != 0x14 && c[0] != 0x23 &&
                 c[0] != 0x27 && c[0] != 0x28) break;
        c += len;
        size -= len;
    }
    return 1;
}

int ehr_action_protected(const ehr_action *action, unsigned time) {
    return action && action->protect && time >= action->protect &&
           (!action->expose || time < action->expose);
}

/* US EZ00 0x8004db7c. A difference of at most five damage points
 * leaves priority to the earlier opening key, even if the two players
 * started their moves on different ticks. */
int ehr_action_priority(const ehr_action *a, const ehr_action *b) {
    int difference = (int)a->damage - (int)b->damage;
    if (difference > 5 || difference < -5) return difference;
    return (int)b->start - (int)a->start;
}

unsigned ehr_action_damage(const ehr_action *action, unsigned tick) {
    if (!action || !action->commands.data || action->commands.length < 4) return 0;
    unsigned damage = 0;
    ehr_bytes s = action->commands;
    size_t pos = pair_offset(s);
    if (s.length < pos+4 || s.data[pos] != 6) return 0;
    pos += 4;
    const uint8_t *c;
    while ((c = next_option(action,&pos)))
        if (c[0] == 0xac && (c[3]&0x40) && c[2] == tick) damage += c[1];
    return damage;
}

static int commands(const ehr_actions *bank, unsigned index, ehr_bytes *out) {
    unsigned count = bank->motion.count;
    const uint8_t *p = bank->commands.data;
    size_t size = bank->commands.length;
    if (!p || index >= count || count > 65535 || size < 4u + 4u*count) return 0;
    size_t start = ehr_u16(p + 4 + 4*index);
    /* Some actions share a command offset but have separate
     * type and release bytes (Django's 67c4 and 67c5). */
    unsigned next = index + 1;
    while (next < count && ehr_u16(p + 4 + 4*next) == start) ++next;
    size_t end = next == count ? size : ehr_u16(p + 4 + 4*next);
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
    out->option_words = tables->option_words;
    out->air = NULL;
    out->tumble = out->stop = out->early_stop = out->stop_tick = out->run_release = 0;
    out->ground_response = out->ground_height = out->ground_distance = 0;
    out->stagger_height = 0;
    out->start = out->finish = out->recovery = out->level = out->damage = out->group = 0;
    out->recoil = out->response = out->counter = out->prepare = out->loop_end = out->fire = out->lock = out->pursue = 0;
    out->force = out->force_counter = out->on_hit = out->on_contact = 0;
    out->height[0] = out->height[1] = out->height[2] = 100;
    out->distance[0] = out->distance[1] = out->distance[2] = 30;
    out->pause_delay = out->pause_length = 0;
    out->moving_charge = out->drain_tick = out->debit = out->cycles = out->change = out->revert = out->emitter = 0;
    /* US EZ00 0x8002ec48, 0x8002f0a8. Nonattack branches can read
     * their recovery tick from the high byte of the command index. */
    out->kind = bank->commands.data[6+4*index];
    out->release = bank->commands.data[7+4*index];
    for (unsigned i = 0; i < 4; ++i) out->reaction[i] = 0;
    out->range_link = out->range_damage = NULL;
    out->drop_tick = out->mirror = out->fixed_stun = out->free_aim = out->aim_lock = 0;
    out->roll_start = out->turn_after = out->lighten = out->face_from = out->face_after = 0;
    out->ignore_masks = tables->ignore_masks;
    out->track = out->pierce = out->rebound = out->jump_start = out->air_mode = 0;
    out->slow_turn_end = 0;
    out->wall_start = out->wall_end = out->split_tick = 0;
    out->protect = out->expose = out->stun_tick = out->stun_time = 0;
    out->entry_turn = out->exit_turn = 0;
    out->hit_window = out->counter_window = 0;
    out->guard_delay = out->hit_delay = out->counter_delay = out->immediate = out->slow = out->skip_prone = 0;
    const uint8_t *c = out->commands.data;
    out->impulse = out->profile = 0;
    size_t hit = contact_offset(out);
    if (out->commands.length >= hit+8 && c[hit] == 4 && ((ehr_u16(c) & 0x260) == 0x260 ||
                                       (ehr_u32(c) & 0x40060) == 0x40060)) {
        /* Windows are one-based on disc. Some commands only start another
         * action. Only count an attack with a nonempty window and damage. */
        if (c[4] && c[4] <= c[5] && c[4] <= out->clip.ticks && c[hit+2]) {
            out->start = c[4];
            out->finish = c[5];
            out->recovery = c[6];
            out->level = c[hit+1];
            out->damage = c[hit+2];
            out->group = c[hit+3];
            out->impulse = ehr_u16(c+hit+4);
            out->profile = ehr_u16(c+hit+6);
            out->counter = out->response = out->level == 2 ? 24 : 1;
        }
    }
    size_t pos = options(out);
    while ((c = next_option(out,&pos))) {
        if (c[0] == 0x28 && c[1] == 15) out->skip_prone = 1;
        if (c[0] == 0x33) out->roll_start = c[2];
        if (c[0] == 0x3a) out->run_release = c[1];
        if (c[0] == 0x27 && c[1] == 19) out->turn_after = ~0u;
        /* Both a single-bit clear and a full mask can release the
         * floor weight. The latter also clears reverse prone facing. */
        if ((c[0] == 0xa2 && c[1] == 28) ||
            (c[0] == 0x82 && (ehr_u32(c+4)&0x10000000))) out->lighten = c[2];
        if (c[0] == 0xa3 && c[1] == 17) out->face_from = c[2];
        if (c[0] == 0xa4 && c[1] == 17) out->face_after = c[2];
        if (c[0] == 0xa4 && c[1] == 19) out->turn_after = c[2];
        if (c[0] == 0xa1 && !c[1]) out->free_aim = c[2];
        if (c[0] == 0xa2 && !c[1]) out->aim_lock = c[2];
        if (c[0] == 0x9a) {
            out->stun_tick = c[2];
            out->stun_time = ehr_u16(c+4);
        }
        if (c[0] == 0x21) out->mirror = ehr_u16(c+2);
        if (c[0] == 0x2f) out->fixed_stun = c[1];
        /* US EZ00 0x8002f6b8 and 0x80030718. Bit 29 of the flags
         * at +0x2c can start set or be toggled during the action. */
        if (c[1] == 29) {
            if (c[0] == 0x14) out->protect = 1;
            if (c[0] == 0xa9) out->protect = c[2];
            if (c[0] == 0xaa) out->expose = c[2];
        }
        if (c[0] == 0xa9 && c[1] == 11) out->wall_start = c[2];
        if (c[0] == 0xaa && c[1] == 11) out->wall_end = c[2];
        if (c[0] == 0x13 && out->kind == 41) out->tumble = 1;
        if (c[0] == 0x28 && c[1] == 4) out->track = 1;
        if (c[0] == 0x28 && c[1] == 20) out->pierce = 1;
        if (c[0] == 0x22 && (c[1] == 0x3b || c[1] == 0x3c)) out->range_link = c;
        if (c[0] == 0x8a) out->drop_tick = c[2];
        if (c[0] == 0x8b && (c[1]&32)) out->split_tick = c[2];
        if (c[0] == 2) out->stop = ehr_u16(c+2);
        if (c[0] == 0xc0 && c[2] && c[2] <= c[1]) {
            out->stop_tick = c[1];
            out->early_stop = ehr_u16(c+4);
        }
        if (c[0] == 0x0a) out->entry_turn = ehr_s16(ehr_u16(c+2));
        if (c[0] == 3) out->exit_turn = ehr_s16(ehr_u16(c+2));
        if (c[0] == 0x0b && c[1] < c[2] && c[2] < c[3] && c[3] <= out->clip.ticks)
            out->air = c;
        if (c[0] == 0x0c) {
            out->jump_start = c[1] ? c[1] : 1;
            out->air_mode = c[3];
        }
        if (c[0] == 0x27 && c[1] == 25) out->rebound = 1;
        if (c[0] == 0x27 && c[1] == 20) out->immediate = 1;
        if (c[0] == 0x27 && c[1] == 21) out->slow = 1;
        if (c[0] == 0xa6 && c[1] == 4) out->slow_turn_end = c[2];
        if (c[0] == 0xa5 && c[1] == 19) out->pursue = c[2];
        if ((c[0] == 0xa3 || c[0] == 0xa6) && c[1] == 19) out->lock = c[2];
        if (c[0] == 0xd0) out->debit = 1;
        if (c[0] == 0xc5) out->drain_tick = c[2];
        if (c[0] == 0x1a && c[1] && c[1] < c[2] && c[2] <= out->clip.ticks) {
            out->prepare = c[1];
            out->loop_end = c[2];
            out->cycles = c[3];
        }
        if (c[0] == 0xc7 && c[3] == 0xc0) {
            out->change = c[2];
            out->revert = c[1] == 2;
        }
        if (c[0] == 0x28 && c[1] == 1) out->moving_charge = 1;
        if (c[0] == 0x1c) {
            if (c[2] == 255) {
                out->prepare = c[5];
                out->loop_end = c[6];
            } else {
                out->fire = c[2];
                out->emitter = c[3];
            }
        }
        if (!out->damage) continue;
        if (c[0] == 0x0f) out->range_damage = c;
        if (c[0] == 0x2b && c[1]<4 && c[6] == 4)
            out->reaction[c[1]] = ehr_u16(c+4);
        if (c[0] == 0x43 && !c[1]) {
            out->pause_delay = c[2];
            out->pause_length = c[3];
        }
        if (c[0] == 7 && c[1] == 3) out->recoil = ehr_u16(c+2);
        if (c[0] == 7 && (c[1] == 13 || c[1] == 15)) out->on_contact = ehr_u16(c+2);
        if (c[0] == 7 && c[1] == 4) out->on_hit = ehr_u16(c+2);
        if (c[0] == 0x20) {
            out->height[0] = c[1];
            out->height[1] = c[2];
            /* US 0x800513f8. A negative distance pulls the victim in. */
            out->distance[0] = (int)(c[8]^128) - 128;
            out->distance[1] = (int)(c[9]^128) - 128;
            out->height[2] = c[13];
            if (c[3] < 86 && c[12]) out->ground_response = c[3];
            out->ground_height = c[12];
            if (out->option_words[0x20] >= 5) out->stagger_height = c[16];
            out->ground_distance = (int)(c[10]^128) - 128;
            out->distance[2] = (int)(c[11]^128) - 128;
            if (c[4] < 86) out->response = c[4];
            if (c[6] < 86) out->counter = c[6];
            if (c[5] < 86) out->force = c[5];
            if (c[7] < 86) out->force_counter = c[7];
        } else if (c[0] == 0x25) {
            out->guard_delay = (int)(c[1]^128) - 128;
            out->hit_delay = (int)(c[2]^128) - 128;
            out->hit_window = (int)(c[3]^128) - 128;
            out->counter_delay = (int)(c[5]^128) - 128;
            out->counter_window = (int)(c[7]^128) - 128;
        }
    }
    return 1;
}
