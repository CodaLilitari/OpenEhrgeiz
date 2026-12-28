/* Native two-player combat. See docs/native-versus.md for the supported rules.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "duel.h"
#include "numeric.h"
#include <string.h>
#include <stdlib.h>

enum {
    STOP_FRONT = 0x5142, STOP_SIDE = 0x520a, FALL = 0x4f12,
    BLAST = 0x4f17, BOUNCE = 0x4fa3, DOWN = 0x4f01, PARRY_LOW = 0x4ff2,
    BREAK_HOLD = 0x509f, DJANGO_HURT = 0x67b7, DJANGO_FALL = 0x67b3, DJANGO_DOWN = 0x6786,
    BEAST_IDLE = 0x6190, REVERT = 0x618d, BLADE_CHARGE = 0x63d0,
    YOYO_LOW = 0x5fb5, YOYO_CAST = 0x5fb6, YOYO_HIGH = 0x5fb7,
    YOYO_WAIT = 0x5faf, YOYO_END = 0x5fb8, PULLED = 0x5275
};

enum { HAN = 1, GODHAND = 2, LEE = 3, SASUKE = 6, DOZA = 7, YOKO = 8,
       CLOUD = 10, TIFA = 11, DJANGO = 12, SEPHIROTH = 13, YUFFIE = 16, VINCENT = 17, ZACK = 19 };

/* Zack uses Cloud's combat tables, including on a forced disarm. */
static unsigned fighter_bank(unsigned id) { return id == ZACK ? CLOUD : id; }

static int yoyo_cast(unsigned id) { return id >= YOYO_LOW && id <= YOYO_HIGH; }
static int wrap(int angle) { return (int)((unsigned)(angle+2048)&4095)-2048; }
static int limit(int x, int n) { return x < -n ? -n : x > n ? n : x; }

static ehr_vec plus(ehr_vec a, ehr_vec b) {
    return (ehr_vec){a.x + b.x, a.y + b.y, a.z + b.z};
}

static ehr_vec minus(ehr_vec a, ehr_vec b) {
    return (ehr_vec){a.x - b.x, a.y - b.y, a.z - b.z};
}

/* Each partial product rounds independently, even for a small yaw step. */
static int product(int n, int x) { return (int)ehr_down((int64_t)n*x, 12); }

static ehr_vec turn(int x, int z, int yaw) {
    int c = ehr_sine(yaw + 1024), s = ehr_sine(yaw);
    return (ehr_vec){product(c,x) + product(s,z), 0, product(c,z) - product(s,x)};
}

static void steer(ehr_combatant *p, int target, int speed) {
    int step = limit(wrap(target - p->actor.yaw), speed);
    if (!step) return;
    ehr_vec delta = minus(p->actor.origin, p->pelvis);
    ehr_vec v = plus(p->pelvis, turn(delta.x, delta.z, step));
    p->actor.origin.x = v.x;
    p->actor.origin.z = v.z;
    p->actor.yaw = (p->actor.yaw + step)&4095;
}

static int direction(unsigned pad) {
    int x = !!(pad&EHR_RIGHT) - !!(pad&EHR_LEFT);
    int z = !!(pad&EHR_DOWN) - !!(pad&EHR_UP);
    if (!x) return !z ? -1 : z > 0 ? 2048 : 0;
    return (x > 0 ? 3072 : 1024) - x*z*512;
}

/* US EZ00 0x80036cfc widens the side sectors when facing across
 * the screen. The same relative directions drive walking and flight. */
static unsigned pad_sector(const ehr_duel *d, int yaw, int dir) {
    int side = (d->stage.angle-yaw)&2047;
    int bias = side >= 524 && side <= 772 ? -250 :
               side >= 1275 && side <= 1523 ? 250 : 0;
    return ((unsigned)(dir-yaw-bias+256) >> 9)&7;
}

static unsigned slot(const ehr_combatant *p, unsigned i) {
    return ehr_action_slot(&p->actions, i);
}

/* While transformed, Jo keeps the same motion bank but uses a second
 * action map embedded in the US executable. */
static unsigned beast_slot(const ehr_duel *d, unsigned index) {
    size_t base = 0xd3488 - EHR_EZ_DATA_OFFSET;
    if (index >= 528 || d->data.length < base+1056) return 0;
    return ehr_u16(d->data.data+base+2*index);
}

static unsigned form_slot(const ehr_duel *d, const ehr_combatant *p, unsigned index) {
    return p->actor.transformed ? beast_slot(d,index) : slot(p,index);
}

static int fighter_distance(const ehr_duel *d) {
    ehr_vec gap = minus(d->player[0].pelvis,d->player[1].pelvis);
    gap.y = 0;
    return ehr_distance(gap,(ehr_vec){0});
}

static int load_from(const ehr_duel *d, ehr_combatant *p, const ehr_actions *bank,
                     unsigned id, ehr_state state) {
    /* Reversing the guard entry clears the low attack bank. Rising
     * from an established crouch keeps it (US EZ00 0x800273c0). */
    p->from_walk = p->state == EHR_WALKING;
    p->guard_cancel = state == EHR_RECOVERING && p->state == EHR_BLOCKING &&
                      (p->action.id == slot(p,EHR_BLOCK) || p->action.id == slot(p,EHR_FAR_BLOCK));
    if (!id || !ehr_action_load(d->tables, bank, &d->common, id, &p->action)) return 0;
    /* US EZ00 0x8002f5d8. Option 0f samples the horizontal gap at
     * entry. Keep this damage even as a rushing strike closes in. */
    const uint8_t *range = p->action.range_damage;
    if (range) {
        unsigned distance = (unsigned)fighter_distance(d);
        unsigned near_limit = ehr_u32(range+4), far_limit = ehr_u32(range+8);
        if (near_limit && distance <= near_limit) p->action.damage = range[2];
        if (far_limit && distance >= far_limit) p->action.damage = range[3];
    }
    p->loops = p->tick = p->contact = p->cast_pending = 0;
    p->opening_time = p->run_key = 0;
    p->breakfall = p->skip_recovery = p->floor_delay = p->low_bounce = 0;
    if (state != EHR_RECOILING) p->chain = p->chain_time = 0;
    if (state == EHR_CHARGING) p->power_ticks = p->volley = p->combo_charge = 0;
    if (state != EHR_FALLING && state != EHR_PRONE) p->grounded = p->bounced = p->wall = 0;
    if (state != EHR_JUMPING) p->landing_move = 0;
    p->air_attack = p->ready_delay = p->entry_tick = p->wake_power = 0;
    p->pause_delay = p->pause_length = 0;
    if (id == BEAST_IDLE || id == p->stance) p->idle = p->action.first;
    p->state = state;
    return 1;
}

static int load(const ehr_duel *d, ehr_combatant *p, unsigned id, ehr_state state) {
    return load_from(d,p,&p->actions,id,state);
}

enum pair_phase { PAIR_START, PAIR_CONTINUE, PAIR_BRANCH };

static int paired(ehr_duel *d, unsigned id, enum pair_phase phase) {
    /* Both clips belong to the attacking bank, even when the victim
     * has no corresponding action. Keep each fighter's own rig. */
    ehr_grapple *g = &d->grapple;
    ehr_combatant *p = &d->player[g->lead], *q = &d->player[1-g->lead];
    g->release_grip = g->side_strike ||
                      (!g->special && p->action.kind == 8 && p->action.id != id) ||
                      (g->special && q->action.kind == 7);
    if (!load(d,p,id,EHR_GRAPPLING) || !ehr_action_pair(&p->action,1,&g->attack) ||
        !load_from(d,q,&p->actions,g->attack.partner,EHR_GRAPPLING) ||
        !ehr_action_pair(&q->action,0,&g->victim)) return 0;
    if (g->victim.launch && g->victim.launch[2] >= p->action.clip.ticks) return 0;
    /* A direct throw can set the receiver's initial facing explicitly.
     * Even a zero turn cancels the usual half-turn. On an active branch
     * each fighter exits the old move independently. Passive changes
     * keep the receiver facing along the lead's turn. */
    if (phase == PAIR_START) {
        if (g->victim.entry || (g->special && q->action.entry_turn))
            g->yaw = (q->actor.yaw+q->action.entry_turn)&4095;
    } else if (phase == PAIR_BRANCH) {
        /* A continued slam without a facing key stays aligned.
         * Do not turn the receiver as though the throw had ended. */
        g->yaw = g->victim.entry ? (g->yaw+q->action.entry_turn)&4095 : p->actor.yaw;
    } else if (!g->special) {
        g->yaw = (g->yaw+p->action.entry_turn)&4095;
    }
    p->next = q->next = p->buffered = q->buffered = p->impact = 0;
    if (id != slot(p,EHR_TACKLE) && !g->carry_hit) q->impact = 0;
    g->carry_hit = 0;
    g->next = 0;
    return 1;
}

static int release_actor(const ehr_duel *d, ehr_combatant *p, const ehr_pairing *move) {
    p->actor.yaw = (p->actor.yaw + move->turn)&4095;
    if (move->floor) return load(d,p,slot(p,move->floor),EHR_PRONE);
    return load(d,p,p->stance,EHR_STANDING);
}

static int wall_fall(const ehr_duel *d, ehr_combatant *p);

static void thrown(const ehr_duel *d, ehr_combatant *p, const uint8_t *key);

/* The paired handler checks its own button windows before taking the
 * automatic exit. 0x8003aeb4 and 0x80039e2c also allow a final strike
 * just after a regular High or Low link has stopped accepting input. */
static unsigned hold_input(ehr_combatant *p, const ehr_pairing *pair) {
    if (p->chain) return --p->chain_time ? 0 : p->chain;
    unsigned time = p->tick+1;
    const uint8_t *key = (p->input&EHR_GUARD) && pair->guard && time < pair->guard[5] ?
                         pair->guard : p->pressed&EHR_HIGH ? pair->high :
                         p->pressed&EHR_LOW ? pair->low : NULL;
    if (!key || time > key[5]+1u) return 0;
    unsigned link = ehr_u16(key+2);
    if (time+1 < key[4]) p->chain_time = key[4]-(time+1);
    else if (time == key[5]) {
        /* 0x80039e2c accepts the tick after the window directly.
         * A single-tick link cannot buffer on the marker itself. */
        if (key[4] == key[5]) return 0;
        p->chain_time = 1;
    } else return link;
    p->chain = link;
    return 0;
}

static int hold_fall(ehr_duel *d, ehr_combatant *q, const uint8_t *key);

static void grip_damage(ehr_duel *d, ehr_combatant *q) {
    unsigned damage = d->grapple.attack.damage;
    if (damage && q->life) {
        q->life = q->life > damage ? q->life - damage : 0;
        d->event[d->grapple.lead] = q->life ? EHR_HIT : EHR_KO;
    }
}

/* US EZ00 0x8003ab50, table 0x800df4f4. Early strikes use three
 * separate indices. The hold uses the first index plus the variant. */
static unsigned side_throw(const ehr_duel *d, unsigned buttons, int strike) {
    const ehr_grapple *g = &d->grapple;
    unsigned row = g->hold == EHR_REAR_HOLD ? 3 : g->hold-1;
    const uint8_t *options = d->data.data + (0xcfcf4 - EHR_EZ_DATA_OFFSET) + row*6;
    unsigned variant = buttons&EHR_HIGH ? 1 : buttons&EHR_LOW ? 2 : 0;
    unsigned index = strike ? ehr_u16(options+2*variant) : ehr_u16(options)+variant;
    return slot(&d->player[g->lead],index);
}

unsigned ehr_duel_throw(const ehr_duel *d, unsigned pad) {
    const ehr_grapple *g = &d->grapple;
    const ehr_combatant *p = &d->player[g->lead];
    if (p->state != EHR_GRAPPLING || p->action.kind != 8 || g->special) return 0;
    if (g->hold) return side_throw(d,pad,0);
    /* US EZ00 0x8003afc8. A shove has priority over the held
     * High, Low and neutral throws at slots 452-454. */
    int dir = direction(pad);
    if (dir >= 0) {
        int relative = dir+d->stage.angle-p->actor.yaw;
        return slot(p,EHR_PUSH+(((unsigned)(relative+512)>>10)&3));
    }
    return slot(p,pad&EHR_HIGH ? EHR_THROW_HIGH : pad&EHR_LOW ? EHR_THROW_LOW : EHR_THROW);
}

static int advance_grapple(ehr_duel *d) {
    ehr_grapple *g = &d->grapple;
    ehr_combatant *p = &d->player[g->lead], *q = &d->player[1-g->lead];
    g->lift = p->pose.bone[2].origin.y - p->targets.point[0].y;
    if (g->next) {
        for (unsigned i = 0; i < 2; ++i) {
            const ehr_joint *bone = (i ? p : q)->pose.bone;
            for (unsigned j = 0; j < 2; ++j) {
                g->hands[i][j].start = bone[38+6*j].origin;
                g->hands[i][j].shoulder = bone[34+6*j].axes;
                g->hands[i][j].elbow = bone[36+6*j].axes;
            }
        }
        return paired(d,g->next,PAIR_START);
    }
    /* The shared hold lasts one tick before the character-specific
     * release. A branch can take the pair directly into a second throw. */
    int lead = p->state == EHR_GRAPPLING;
    /* A fresh strike interrupts the catch before the one-tick hold. */
    if (lead && !g->special && p->action.kind == 6 && p->action.id == slot(p,EHR_CLINCH) &&
        (p->pressed & (EHR_HIGH | EHR_LOW))) {
        unsigned key = (p->pressed&EHR_HIGH) ? EHR_CLINCH_HIGH : EHR_CLINCH_LOW;
        if (!load(d,p,slot(p,key),EHR_STRIKING) || !load(d,q,BREAK_HOLD,EHR_REELING)) return 0;
        p->buffered = p->buffer_time = q->buffered = q->buffer_time = 0;
        q->stun = 29;
        q->align_hit = 1;
        q->action.exit_turn = 2048;
        d->event[g->lead] = EHR_SWING;
        return 1;
    }
    if (lead && g->hold && p->action.kind == 6 && (p->pressed&(EHR_HIGH|EHR_LOW))) {
        g->side_strike = 1;
        return paired(d,side_throw(d,p->pressed,1),PAIR_CONTINUE);
    }
    if (lead && p->action.kind == 8) {
        unsigned id = g->special ? slot(p,EHR_SLAM) : ehr_duel_throw(d,p->input);
        g->side_strike = 0;
        return paired(d,id,PAIR_CONTINUE);
    }
    /* US EZ00 0x8002a3b4 advances both actors through the same
     * loop. Rewinding the pair makes the victim's damage events fire
     * again on their authored frames. */
    if (lead && g->attack.loops && q->state == EHR_GRAPPLING) {
        if (g->attack.timer && p->tick >= 7) --g->attack.timer;
        if (p->tick+2 == g->attack.loop_to) {
            unsigned span = g->attack.loop_to-g->attack.loop_from;
            if (q->tick+1 < span) return 0;
            if (!g->attack.timer) --g->attack.loops;
            p->tick = g->attack.loop_from-1;
            /* The follower was already sampled in this tick. Keep
             * that pose through the rewind and resume on the next. */
            ++q->tick;
            g->rewind = span;
            return 1;
        }
    }
    /* A buffered follow-up has priority over the automatic branch, even
     * if the actual throw starts later (Koji's rear hold at 115/120). */
    unsigned link = lead && (g->floor_catch || g->hold == EHR_REAR_HOLD || g->attack.branch) ?
                    hold_input(p,&g->attack) : 0;
    if (link || (lead && !p->chain && g->attack.branch && p->tick+1 == g->attack.branch_tick)) {
        p->actor.yaw = (g->yaw+g->attack.turn)&4095;
        g->yaw = (g->yaw+g->victim.turn)&4095;
        return paired(d,link ? link : g->attack.branch,PAIR_BRANCH);
    }
    if (lead && ++p->tick >= p->action.clip.ticks) {
        if (g->attack.next) {
            /* A passive clip change keeps the hit set up at the catch
             * (US EZ00 0x8002aa78). Only an active branch arms a new hit. */
            unsigned damage = g->attack.damage;
            if (!paired(d,g->attack.next,PAIR_CONTINUE)) return 0;
            g->attack.damage = damage;
            return 1;
        }
        if (!release_actor(d,p,&g->attack)) return 0;
    }
    if (q->state != EHR_GRAPPLING) return 1;
    if (q->wall) {
        q->actor.yaw = (q->actor.yaw+g->victim.turn)&4095;
        return wall_fall(d,q);
    }
    if (g->rewind) {
        q->tick -= g->rewind;
        g->rewind = 0;
    }
    /* The thrower's clock controls the handoff. The victim can
     * reach the last frame of the catch one tick earlier. */
    if (g->victim.launch) {
        if (p->tick == g->victim.launch[2]) return hold_fall(d,q,g->victim.launch);
        if (q->tick+1 < q->action.clip.ticks) ++q->tick;
        return 1;
    }
    if (++q->tick >= q->action.clip.ticks) {
        /* A front-to-rear pivot changes the follower's clip first.
         * Keep the lead's action, clock and stored follow-up intact. */
        if (lead && g->victim.next && g->victim.next != 0xffff)
            return load_from(d,q,&p->actions,g->victim.next,EHR_GRAPPLING) &&
                   ehr_action_pair(&q->action,0,&g->victim);
        return release_actor(d,q,&g->victim);
    }
    /* 0x800321ac counts down through the hold. After zero the
     * status clears, the floor handler schedules a restart, and the
     * following tick loads the ordinary prone action. */
    if (q->tick+1 == q->action.stun_tick) q->floor_lock = q->action.stun_time+4;
    if (g->victim.toss) thrown(d,q,g->victim.toss);
    if (q->tick+1 == g->victim.hit) grip_damage(d,q);
    return 1;
}

enum { GRAVITY = 677, THROW_WINDUP = 2 };

/* The launch velocity is in 1/64 units. The contact time and landing
 * height are fields of the reaction, so a wall can replace the flight
 * without cutting off its landing frames. */
static void resistance(const ehr_duel *d, ehr_combatant *p, ehr_vec v, int speed, int drag) {
    int64_t length = (int64_t)v.x*v.x + (int64_t)v.z*v.z + (int64_t)speed*speed;
    int loss = length ? (int)((int64_t)drag*drag*4096/length) : 4096;
    int part = loss < 4096 ? ehr_sqrt_q6((unsigned)loss) : 4096;
    p->lift = product(4096-part,speed);
    p->flight = (ehr_vec){product(4096-part,v.x),0,product(4096-part,v.z)};
    /* A long launch can quantize the proportional loss to zero. In
     * this case only horizontal speed decreases (US EZ00 0x80031254). */
    if (!loss && (v.x || v.z)) {
        int yaw = ehr_heading(&d->volumes,-v.x,-v.z);
        ehr_vec friction = turn(0,drag,yaw);
        p->flight.x -= limit(friction.x,abs(v.x));
        p->flight.z -= limit(friction.z,abs(v.z));
    }
}

/* US EZ00 0x800311cc. Low sliding attacks keep the lighter ground
 * friction at takeoff and after landing, including the last skid. */
static int ground_drag(const ehr_combatant *p) {
    return (ehr_u16(p->action.commands.data)&0x4000) ? (GRAVITY*12517)>>16 : GRAVITY*3/4;
}

static void launch_velocity(const ehr_duel *d, ehr_combatant *p, ehr_vec v, int speed, int drag) {
    resistance(d,p,v,speed,drag);
    p->grounded = p->fraction = p->wall = p->bounced = 0;
}

static ehr_vec flight_step(ehr_combatant *p) {
    ehr_vec step = plus(p->remainder,p->flight);
    p->remainder.x = step.x&63;
    p->remainder.z = step.z&63;
    return (ehr_vec){(int)ehr_down(step.x,6),0,(int)ehr_down(step.z,6)};
}

static void drift(ehr_combatant *p) {
    p->origin = plus(p->origin,flight_step(p));
}

static ehr_bytes flight_config(const ehr_action *a) {
    ehr_bytes s = a->commands;
    if (s.length >= 4 && (s.data[0] == 0x0a || s.data[0] == 3)) {
        s.data += 4;
        s.length -= 4;
    }
    return s;
}

/* Option 03 turns the actor on exit. The landing blend already
 * targets that facing, even while the falling clip is in flight. */
static int floor_turn(const ehr_combatant *p) {
    ehr_bytes s = flight_config(&p->action);
    if (p->action.commands.data[0] == 3) return ehr_s16(ehr_u16(p->action.commands.data+2));
    if (s.length >= 16 && s.data[8] == 0x27 && s.data[12] == 3)
        return ehr_s16(ehr_u16(s.data+14));
    return s.length >= 12 && s.data[8] == 3 ? ehr_s16(ehr_u16(s.data+10)) : 0;
}

static int floor_slide(const ehr_action *a) {
    return a->kind == 38 && a->commands.length >= 2 && a->commands.data[0] == 0x16;
}

/* A flight command can follow an entry or exit turn. Preserve its
 * horizontal velocity into the floor pose. Wall rebounds start a
 * separate recovery with zero lateral velocity. */
static int slides(const ehr_action *a) {
    if (a->kind < 38 || a->kind > 41 || a->id == BOUNCE) return 0;
    /* Equal keys hand off to the next tumble without blending to rest. */
    ehr_bytes s = flight_config(a);
    return s.length >= 8 && s.data[0] == 0x0b && s.data[3] > s.data[2];
}

static unsigned floor_damage(const ehr_duel *d, const ehr_combatant *p);

static int launch(const ehr_duel *d, ehr_combatant *p, int apply_drag) {
    ehr_bytes config = flight_config(&p->action);
    if (config.length < 8 || !config.data[3]) return 0;
    unsigned start = config.data[1];
    if (start > config.data[3] || config.data[3] > p->action.clip.ticks) return 0;
    p->windup = p->tick+1 < start;
    if (p->windup) {
        p->origin = (ehr_vec){p->pelvis.x,p->ground,p->pelvis.z};
        p->flight = (ehr_vec){0};
        p->grounded = p->wall = 0;
        return 1;
    }
    int duration = config.data[3] - (start ? (int)start-1 : 0);
    int target = p->ground + ehr_s16(ehr_u16(config.data+4));
    int speed = duration*GRAVITY*(int)p->elevation/200;
    /* 0x80028ff0 skips the height correction on a zero-lift hit.
     * The fighter starts falling from the current airborne pose. */
    int height = p->pelvis.y - target;
    if (speed) speed -= (int)((int64_t)height*64*GRAVITY/speed/2);
    speed = speed*80/((int)p->weight/13 + 73);
    p->origin = p->pelvis;
    /* A mid-flight hit suspends vertical travel for the entry tick.
     * It reuses the fractional position and the previous wall contact. */
    /* 0x800290dc. A downward launch keeps its entry height and
     * reflects upward speed about the horizontal plane. */
    if (p->downward) speed = -abs(speed);
    else if (p->juggled) p->origin.y -= (int)ehr_down(speed,6);
    else if (!p->tick) p->origin.y += (int)ehr_down(speed,7);
    p->downward = 0;
    ehr_vec v = {p->knockback.x*64,0,p->knockback.z*64};
    int drag = (GRAVITY*12517) >> 16;
    /* US EZ00 0x80029184 estimates the flight before the first drag
     * step. Fractional movement carries across successive launches. */
    p->lift = speed + (p->juggled ? GRAVITY : 0);
    p->landing_damage = floor_damage(d,p);
    p->grounded = p->wall = 0;
    if (apply_drag && p->juggled) {
        resistance(d,p,v,p->lift,drag);
    } else if (p->juggled) {
        p->flight = v;
        p->lift = speed;
    } else {
        p->bounced = 0;
        resistance(d,p,v,speed,drag);
    }
    p->juggled = 0;
    return 1;
}

/* US EZ00 0x80033fd4. The flight clock uses the preceding solved pelvis,
 * with the same quantized square root as the skeleton. */
static int flight_time(const ehr_duel *d, const ehr_combatant *p, int target, int lift) {
    int64_t s = GRAVITY/2 - lift;
    int64_t h = p->pelvis.y - target;
    int n = (int)ehr_down(ehr_s32(s*s + h*128*GRAVITY),20);
    unsigned root = n > 0 ? (unsigned)ehr_sqrt_q6((unsigned)n) : 0;
    if (n < -1) {
        /* A rope can catch a stumbling fighter below the landing plane.
         * The GTE counts leading sign bits. On this path the US routine
         * at 0x800b10bc reads *before* the positive root table. Preserve
         * its bounded data lookup and logical shift, including zeroes. */
        unsigned bits = 0;
        for (unsigned u = (unsigned)~n; u; u >>= 2) bits += 2;
        int index = bits <= 8 ? n*(1 << (8-bits)) : (int)ehr_down(n,bits-8);
        size_t at = (0xddb34-EHR_EZ_DATA_OFFSET) + 2*(index-64);
        if (at + 2 <= d->data.length) {
            unsigned value = (uint32_t)ehr_s16(ehr_u16(d->data.data+at));
            root = value >> (7-bits/2);
        }
    }
    int q = ehr_s32(((int64_t)root*16-s)*4096)/GRAVITY;
    return (int)ehr_down(q+4095,12);
}

/* US EZ00 0x8002a874..0x8002a9f8. Option 1b switches a carried
 * fighter to a free trajectory without changing clips. The launch
 * uses whole-unit gravity, then the usual 1/64-unit flight clock. */
static void thrown(const ehr_duel *d, ehr_combatant *p, const uint8_t *key) {
    unsigned time = p->tick+1, start = key[2], land = ehr_u16(key+6);
    if (time < start) return;
    int target = p->ground+ehr_s32(ehr_u32(key+8));
    if (p->grounded) {
        p->origin.y = p->ground;
        resistance(d,p,p->flight,0,(GRAVITY*12517)>>16);
        drift(p);
        return;
    }
    if (time == start) {
        int ticks = (int)(land-start);
        int gravity = GRAVITY>>6;
        int lift = (ticks/2)*gravity*key[1]/100*64;
        if (lift) lift -= (int)((int64_t)(p->pelvis.y-target)*gravity*4096/lift/2);
        int yaw = p->actor.yaw+ehr_u16(key+12);
        int speed = ehr_s32(ehr_u32(key+16))/ticks*64;
        p->origin = p->pelvis;
        resistance(d,p,turn(0,speed,yaw),lift,(GRAVITY*12517)>>16);
    } else p->lift -= GRAVITY;
    int step = p->lift+p->fraction;
    p->fraction = step&63;
    int dy = (int)ehr_down(step,6);
    if (dy < 0 && (p->origin.y+dy <= target || flight_time(d,p,target,p->lift+GRAVITY) < 2)) {
        p->tick = land-1;
        p->origin.y = p->ground+dy;
        p->grounded = 1;
    } else {
        p->origin.y += dy;
        if (time > ehr_u16(key+4)) p->tick = ehr_u16(key+4)-1;
    }
    drift(p);
}

/* US EZ00 0x8002ac2c. A linked fall gets its height and duration
 * from the new flight command but its direction and power from the
 * throw. The first pose stays on the floor before momentum takes over. */
static int hold_fall(ehr_duel *d, ehr_combatant *q, const uint8_t *key) {
    q->actor.yaw = (q->actor.yaw+d->grapple.victim.turn)&4095;
    if (!load(d,q,ehr_u16(key+14),EHR_FALLING)) return 0;
    ehr_bytes config = flight_config(&q->action);
    if (config.length < 8 || config.data[0] != 0x0b || config.data[1] >= config.data[3] ||
        config.data[3] > q->action.clip.ticks) return 0;
    int gravity = GRAVITY>>6;
    int lift = (config.data[3]-config.data[1])*gravity*key[1]/200*64;
    int target = q->ground+ehr_s16(ehr_u16(config.data+4));
    if (lift) lift -= (int)((int64_t)(q->pelvis.y-target)*gravity*4096/lift/2);
    q->lift = lift;
    q->windup = THROW_WINDUP;
    q->flight = turn(0,1280,q->actor.yaw+ehr_u16(key+12));
    int distance = key[3] < 128 ? key[3] : (int)key[3]-256;
    q->flight.x = q->flight.x * distance/30;
    q->flight.z = q->flight.z * distance/30;
    q->grounded = q->wall = q->bounced = q->fraction = q->landing_damage = 0;
    q->origin = (ehr_vec){q->pelvis.x,q->ground,q->pelvis.z};
    grip_damage(d,q);
    return 1;
}

static int landing_time(const ehr_duel *d, const ehr_combatant *p, int target) {
    return flight_time(d,p,target,p->lift);
}

/* US EZ00 0x800284c8. Steer in eighth-turns relative to the previous
 * pose. The speed comparison drops fractional bits twice. A turn which
 * would cross the cap is still allowed if it slows the fighter. */
static int air_speed(ehr_vec v) {
    int x = (int)ehr_down(v.x,6), z = (int)ehr_down(v.z,6);
    return (x*x + z*z) >> 10;
}

static ehr_vec air_control(const ehr_duel *d, const ehr_combatant *p, ehr_vec v) {
    int dir = direction(p->input);
    if (dir < 0) {
        if (p->tap_jump) return v; /* No neutral drag for a double tap (0x80028624). */
        v.x -= (int)ehr_down(v.x,4);
        v.z -= (int)ehr_down(v.z,4);
        return v;
    }
    int yaw = p->actor.yaw;
    int snapped = yaw + (int)pad_sector(d,yaw,dir+d->stage.angle)*512;
    ehr_vec next = minus(v,turn(0,9*64,snapped));
    int speed = air_speed(next);
    return speed <= (81*81 >> 10) || speed <= air_speed(v) ? next : v;
}

/* US EZ00 0x80027d38..0x800280e4. Some attacks supply their own
 * takeoff and tracking mode. The horizontal speed is fixed on takeoff.
 * A shot starting inside the requested gap backs off at two thirds speed. */
static ehr_vec strike_velocity(const ehr_duel *d, const ehr_combatant *p, int ticks) {
    int mode = p->action.air_mode;
    int speed = 0, yaw = p->actor.yaw;
    if (mode == 1 || mode == 2) {
        int gap = mode == 1 ? 204 : 1024;
        ehr_vec delta = minus(d->player[0].pelvis,d->player[1].pelvis);
        delta.y = 0;
        int spacing = ehr_distance(delta,(ehr_vec){0});
        int distance = spacing < 3072 ? spacing - gap :
                       mode == 1 ? 3072 : 1024;
        yaw = p->heading;
        speed = abs(distance)/ticks;
        if (distance < 0) {
            yaw += 2048;
            speed = speed*2/3;
        }
    } else if (mode == 3) speed = 81;
    else if (mode == 12) speed = 61;
    return turn(0,-64*speed,yaw);
}

static int diving(const ehr_action *a) {
    return (ehr_u16(a->commands.data)&0x4000) && a->air && a->exit_turn;
}

static int jumping_strike(const ehr_combatant *p) {
    return p->state == EHR_STRIKING && !p->air_attack && p->action.air &&
           p->action.air[1] && p->action.jump_start;
}

/* Free jumps hold the airborne pose until the remaining animation can
 * reach its landing key in time. Vertical motion keeps the 1/64 residual. */
static int jump_held(const ehr_combatant *p) {
    return p->tap_jump ? direction(p->input) >= 0 : !!(p->input&EHR_LEAP);
}

static int leap(const ehr_duel *d, ehr_combatant *p, int old_yaw) {
    int hop = jumping_strike(p);
    int extended = p->action.id == form_slot(d,p,EHR_LONG_JUMP);
    const uint8_t *key = p->action.air;
    if (!key || (!key[1] && !p->air_attack)) return 0;
    unsigned start = key[1] ? key[1]-1 : 0, hold = key[2]-1, land = key[3]-1;
    /* The jump clock uses the previous solved floor sample. This gives
     * a fighter one final pose as they sail past a platform edge. */
    int target = p->last_ground + ehr_s16(ehr_u16(key+4));
    /* Switching clips retains the launch timing and charge from slot 45. */
    if (!extended && !p->air_attack && !p->tick) {
        p->jump_ticks = (int)(land-start+1);
        p->charge = 0;
    } else if (!hop && p->tick < start && jump_held(p)) ++p->charge;
    if (p->tick < start || p->tick > land) return 1;
    if (p->tick == start && !p->air_attack) {
        int ticks = hop ? (int)(land-start+1) : p->jump_ticks;
        if (!ticks) return 0;
        int speed = (target-p->pelvis.y)/ticks + 5*(ticks+1);
        /* US EZ00 0x80026dc8..0x80026e18. The wolf gains less
         * height per tick of held jump than the human form. */
        int gain = 1024 + (p->actor.transformed ? 102 : 133)*
                          ((int)p->charge > 2 ? (int)p->charge-2 : 0);
        speed = speed*gain/1024;
        p->origin = p->pelvis;
        p->origin.y += speed;
        /* US EZ00 0x80026d88. A running take-off uses the faster
         * stride. A direction pressed together with jump starts at rest. */
        int stride = p->running_jump ? 81 : 54;
        /* US EZ00 0x80028068 checks the current stick on lift-off.
         * Releasing the run during startup can give a vertical jump. */
        ehr_vec v = p->direction < 0 || (!p->tap_jump && direction(p->input) < 0) ?
                    (ehr_vec){0} : turn(0,-64*stride,p->direction);
        if (hop) v = strike_velocity(d,p,ticks);
        int fraction = p->fraction;
        launch_velocity(d,p,hop ? v : air_control(d,p,v),speed*64,ground_drag(p));
        p->fraction = fraction;
    } else {
        /* Air casts renew the vertical velocity and kick back along the
         * shooter's facing, one tick after emission (US 0x80028330). */
        unsigned fire = p->action.fire;
        if (p->air_attack && p->action.air_mode == 13 && !p->tick) {
            /* US EZ00 0x80027960 leads a dive using the last grounded
             * displacement of the opponent and the predicted flight. */
            const ehr_combatant *q = &d->player[p == d->player];
            p->lift = 0x1980;
            int time = landing_time(d,p,target);
            if (!time) time = 15;
            time += (p->pelvis.y - q->pelvis.y)/204;
            if (!time) time = 15;
            if (time < 10) time = 10;
            int x = p->pelvis.x-q->pelvis.x-q->stride.x*time;
            int z = p->pelvis.z-q->pelvis.z-q->stride.z*time;
            int yaw = ehr_heading(&d->volumes,-x,-z);
            unsigned sq = (unsigned)((int64_t)x*x+(int64_t)z*z) >> 10;
            int distance = ehr_sqrt_q6(sq*4) >> 2;
            p->flight = turn(0,-64*(limit(distance,2048)/time),yaw);
        } else if (p->air_attack && p->action.change && !p->tick) {
            p->lift = 0x1980;
            p->flight = turn(0,51,p->actor.yaw*4096/360);
            p->flight.x *= 64;
            p->flight.z *= 64;
        } else if (p->air_attack && fire && p->tick >= fire) {
            if (p->tick == fire) {
                p->lift = 0x1980;
                p->flight = turn(0,51,old_yaw);
                p->flight.x *= 64;
                p->flight.z *= 64;
            }
        } else if (!hop && (!p->air_attack || (!p->action.air_mode && !p->action.damage && !fire))) {
            /* US EZ00 0x800284b4 keeps horizontal momentum during an
             * aerial strike, even after the movement key is released. */
            p->flight = air_control(d,p,p->flight);
        }
        if (!p->air_attack && !hop) {
            /* US EZ00 0x80032af8 rotates the root around the previous
             * pelvis before integrating travel, including on free jumps. */
            p->actor.origin = p->origin;
            steer(p,p->heading,64);
            p->origin = p->actor.origin;
        }
        int remaining = (int)(land+1 - p->tick);
        int ticks = p->touchdown ? 0 : landing_time(d,p,target);
        if (ticks > remaining && p->tick > hold) --p->tick;
        else if (ticks < remaining && ticks < 2) {
            /* A jump to a landing key over four frames ahead cancels
             * the automatic blend to idle (US EZ00 0x80031098). */
            p->skip_recovery = remaining > 4;
            /* A short landing skip advances the sample immediately
             * while the recovery blend still advances one step at a time. */
            if (p->action.revert)
                p->floor_delay = p->skip_recovery ? 0 : land - p->tick;
            else if (p->tick+16 <= p->action.clip.ticks && land+16 > p->action.clip.ticks)
                p->floor_delay = land+16-p->action.clip.ticks;
            p->tick = land;
        }
        p->lift -= GRAVITY;
    }
    int dy = p->lift + p->fraction;
    if (!p->touchdown) {
        p->fraction = dy & 63;
        p->origin.y += (int)ehr_down(dy,6);
    }
    /* The landing key's height is a prediction target. Crossing it
     * with more than one tick on the clock does not end the jump. */
    if (p->tick == land || (p->origin.y <= p->ground && p->lift <= 0)) {
        p->tick = land;
        p->jump_yaw = p->heading;
        p->flight.x = (int)ehr_down(p->flight.x,1);
        p->flight.z = (int)ehr_down(p->flight.z,1);
        p->slide = p->flight.x || p->flight.z;
        /* Remove the integral part of the old lift, then apply gravity
         * with the carried fraction (US EZ00 0x800286b0, 0x80031370). */
        if (p->touchdown) {
            /* US EZ00 0x80031018. A ledge under the feet can end a jump
             * before the pelvis reaches the predicted landing height.
             * The first grounded step already has surface resistance. */
            p->origin.y = p->ground;
            resistance(d,p,p->flight,0,ground_drag(p));
        } else p->origin.y = p->ground + (int)(ehr_down(dy,6) - ehr_down(p->lift+GRAVITY,6));
        p->lift = 0;
    } else p->actor.absolute_y = 1;
    drift(p);
    return 1;
}

/* Running over a ledge starts a short airborne clip after the first
 * unsupported step. Its command gives the last floating pose and the
 * landing pose. A long drop holds the former while gravity catches up. */
static int descend(const ehr_duel *d, ehr_combatant *p) {
    const ehr_bytes c = p->action.commands;
    if (c.length < 14 || c.data[8] != 0x0b || c.data[9] || !c.data[10] ||
        c.data[10]+1 != c.data[11] || c.data[11] > p->action.clip.ticks) return 0;
    unsigned land = c.data[11]-1;
    int target = p->ground + ehr_s16(ehr_u16(c.data+12));
    if (p->tick > land) return 1;
    /* A previous free jump leaves its last steering target in the
     * actor, even after the landing (US EZ00 0x800281e8, 0x800329a8). */
    if (p->tick && p->jump_ticks) {
        p->actor.origin = p->origin;
        steer(p,p->jump_yaw,64);
        p->origin = p->actor.origin;
    }
    if (landing_time(d,p,target) <= 1) p->tick = land;
    else if (p->tick == land) --p->tick;
    p->lift -= GRAVITY;
    int dy = p->lift+p->fraction;
    p->fraction = dy&63;
    if (p->tick == land) {
        p->origin.y = p->ground;
        p->slide = 1;
    } else p->actor.absolute_y = 1;
    p->origin.y += (int)ehr_down(dy,6);
    drift(p);
    return 1;
}

static unsigned floor_damage(const ehr_duel *d, const ehr_combatant *p) {
    ehr_bytes config = flight_config(&p->action);
    if (!p->life || config.length < 8) return 0;
    int time = landing_time(d,p,p->ground + ehr_s16(ehr_u16(config.data+4)));
    return time < 0 || time > 50 ? 15u : (unsigned)time*3/10;
}

static int fall(const ehr_duel *d, ehr_combatant *p, int done) {
    unsigned down = p->costume->rig.quadruped ? DJANGO_DOWN : DOWN;
    /* Front and back landings keep their own resting clips
     * through the verdict, including subsequent breathing loops. */
    if ((p->action.kind == 38 || p->action.kind == 40) && p->grounded)
        down = slot(p,EHR_FLOOR);
    if (p->action.tumble && !p->grounded && !p->wall) {
        unsigned next = ehr_action_tumble(&p->action,p->tick+1,0);
        if (next || done) {
            if (!load(d,p,next ? next : p->action.id,EHR_FALLING)) return 0;
            done = 0;
        }
    }
    if (p->action.id == down || p->action.id == slot(p,EHR_FLOOR)) {
        /* The downed fighter keeps breathing through the verdict.
         * Loop the pose without replaying the landing transition. */
        if (done) {
            p->tick = 0;
            p->transition.duration = 1;
        }
        return 1;
    }
    if (done) {
        if (p->action.commands.data[0] == 0x0a)
            p->actor.yaw = (p->actor.yaw+ehr_u16(p->action.commands.data+2))&4095;
        p->actor.yaw = (p->actor.yaw + floor_turn(p))&4095;
        return load(d,p,down,EHR_PRONE);
    }
    if (p->windup == THROW_WINDUP) {
        p->origin.y = p->pelvis.y;
        p->windup = 0;
        resistance(d,p,p->flight,p->lift,(GRAVITY*12517)>>16);
        return 1;
    }
    if (p->windup) {
        if (p->tick+1 < flight_config(&p->action).data[1]) return 1;
        return launch(d,p,0);
    }
    if (p->grounded) return 1;
    if (p->wall && !p->bounced) {
        /* A rebound interrupts the fall. Finish the outgoing turn
         * before switching clips, even on a diagonal wall. */
        p->actor.yaw = (p->actor.yaw+floor_turn(p))&4095;
        if (!load(d,p,p->costume->rig.quadruped ? DJANGO_FALL : BOUNCE,EHR_FALLING)) return 0;
        p->wall = 0;
        /* Django reuses the fall clip for the rebound. The action ID
         * alone cannot tell us whether this flight already hit a rope. */
        p->bounced = 1;
        if (p->costume->rig.quadruped) {
            p->origin.x = p->pelvis.x;
            p->origin.z = p->pelvis.z;
        }
        p->lift = (int)ehr_down(p->lift,6)*64;
        p->origin.y += (int)ehr_down(p->lift,7);
        p->flight = (ehr_vec){0};
        p->landing_damage = floor_damage(d,p);
    }
    if (p->tick && (p->pressed&EHR_GUARD)) p->breakfall = 1;
    if (p->skimming) resistance(d,p,p->flight,p->lift,(GRAVITY*12517)>>16);
    else p->lift -= GRAVITY;
    return 1;
}

/* A shove or a grounded launch can reach the rope below the landing
 * plane. Start the bounce at the point of contact. */
static int wall_fall(const ehr_duel *d, ehr_combatant *p) {
    p->origin = p->pelvis;
    p->lift = p->fraction = p->grounded = 0;
    if (!fall(d,p,0)) return 0;
    p->lift = 0;
    p->landing_damage = floor_damage(d,p);
    p->low_bounce = p->landing_damage != 0;
    return 1;
}

static int airborne(const ehr_duel *d, ehr_combatant *p) {
    if (p->action.id == DOWN || p->action.id == DJANGO_DOWN || p->grounded || p->windup) return 1;
    ehr_bytes config = flight_config(&p->action);
    if (config.length < 8) return 0;
    int target = p->ground + ehr_s16(ehr_u16(config.data+4));
    int height = 0;
    unsigned roll = p->breakfall && p->life ?
                    ehr_action_breakfall(&p->action,p->tick,&height) : 0;
    if (roll) target = p->ground+height;
    int takeoff = (p->tick+1 <= config.data[1] || !p->tick) && !p->action.tumble;
    int remaining = takeoff ? 2 : flight_time(d,p,target,p->lift+GRAVITY);
    /* If the preceding pelvis already crossed the plane, 0x80029314
     * clears airborne motion before the next subpixel integration. */
    int step = p->lift + p->fraction;
    if (!p->tick || p->pelvis.y >= target || p->lift > 0) p->fraction = step & 63;
    int dy = (int)ehr_down(step,6);
    /* The entry tick of a wall collision still plays in full even if
     * the new landing plane is already above the fighter's pelvis. */
    if (!takeoff && (remaining < 2 || p->pelvis.y + dy <= target) && dy < 0) {
        /* US EZ00.EXE 0x800304b0 stores the landing link from
         * command 91. A tumble can wrap to tick zero on contact.
         * The first option is then live even though the new clip
         * has yet to advance (5085 lands in 5082). */
        unsigned time = p->tick ? p->tick : 1;
        unsigned landing = p->action.tumble ? ehr_action_tumble(&p->action,time,1) : 0;
        p->skip_recovery = config.data[2] >= p->tick+4;
        /* Keep the blend clock separate when landing advances the
         * motion past the first frame of the recovery window. */
        p->floor_delay = p->tick+16 < p->action.clip.ticks &&
                         config.data[3]+15u > p->action.clip.ticks ?
                         config.data[3]+15u-p->action.clip.ticks : 0;
        p->tick = config.data[3] > config.data[2] ? config.data[3]-1 : config.data[2];
        p->origin.y = p->ground + (p->pelvis.y < target ? 0 : dy);
        if (roll) {
            /* US EZ00 0x80029344. A breakfall replaces the landing
             * before the floor damage and recovery blend are applied. */
            if (!load(d,p,roll,EHR_GETTING_UP)) return 0;
            p->breakfall = 1;
            p->landing_damage = 0;
            p->flight = (ehr_vec){0};
            p->actor.yaw = (p->actor.yaw+p->action.entry_turn)&4095;
            return 1;
        }
        p->grounded = 1;
        /* The landing itself cannot take the final hit point. */
        if (p->life) p->life = p->landing_damage >= p->life ? 1 : p->life - p->landing_damage;
        p->landing_damage = 0;
        if (landing) {
            /* 0x80031388 updates the fractional carry even when the
             * landing link replaces this tick's whole-unit travel. */
            flight_step(p);
            p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
            return load(d,p,landing,EHR_FALLING);
        }
    } else {
        if (!p->action.tumble && p->tick >= config.data[2] && config.data[2]) {
            unsigned held = config.data[2]-1;
            /* Some airborne combinations reserve two frames for landing.
             * Release the hold in time to play both. */
            if (config.data[3] > held+2 && p->origin.y+2*dy-(GRAVITY>>6) <= target)
                ++held;
            p->tick = held;
        }
        p->origin.y += dy;
    }
    if (!p->grounded || slides(&p->action)) drift(p);
    return p->tick < p->action.clip.ticks;
}

static int facing_yaw(const ehr_combatant *p) {
    int yaw = p->actor.yaw;
    /* 0x80032c70 uses the outgoing direction once option a4
     * releases the animated turn, before the stance is selected. */
    if (p->action.id == BREAK_HOLD) yaw += 2048;
    else if ((p->state == EHR_STRIKING && diving(&p->action)) ||
             (p->state == EHR_DEFLECTING && p->tick)) yaw += p->action.exit_turn;
    else if (p->state == EHR_GETTING_UP &&
             ((p->action.face_after && p->tick+1 >= p->action.face_after) ||
              p->wake_power || (p->action.damage && !(p->action.commands.data[3]&0x10))))
        yaw += p->action.exit_turn;
    else if ((p->state == EHR_RUNNING || p->state == EHR_EVADING ||
              p->state == EHR_STRIKING) && p->action.face_from)
        yaw += p->turn_sample;
    else if (p->state == EHR_RUNNING || p->state == EHR_GETTING_UP || p->state == EHR_TURNING)
        yaw += p->targets.rotation[1];
    return yaw&4095;
}

static int in_reach(const ehr_duel *d, unsigned i) {
    const ehr_combatant *p = d->player+i;
    /* US EZ00 0x8001a09c clears the close stance flag when the
     * result countdown drops below 64. The mask applies next tick.
     * Ready has no previous live mask, even at a close spawn. */
    unsigned hold = d->final_round ? EHR_MATCH_COUNT : EHR_ROUND_COUNT;
    return d->elapsed && d->player[1-i].life && d->finish < hold-64+3 && p->in_front &&
           d->stance_distance < (p->state == EHR_BLOCKING ? 0xb99 : 0xc00);
}

static int reaching(const ehr_combatant *p) {
    return !p->costume->rig.quadruped && (p->action.id == slot(p,EHR_GRAB) ||
           p->action.id == slot(p,EHR_LOW_GRAB));
}

static int start_move(ehr_duel *d, ehr_combatant *p, unsigned id) {
    if (!load(d,p,id,id == slot(p,EHR_CHARGE) ? EHR_CHARGING : EHR_STRIKING)) return 0;
    if ((id == slot(p,EHR_BACK_GRAB) || p->action.kind == 44) && !p->action.damage &&
        p->state == EHR_STRIKING) p->state = EHR_RECOILING;
    if (id == slot(p,EHR_MOVE_POWER) && p->state != EHR_CHARGING && !p->action.damage)
        p->state = p->action.kind == 44 ? EHR_ARMED : EHR_CASTING;
    return 1;
}

/* Landing attacks still have to turn towards a fighter crossed
 * during a running jump, just like a fresh attack from the ground. */
static int face_move(ehr_duel *d, ehr_combatant *p, unsigned id) {
    int bearing = wrap(p->heading - p->actor.yaw);
    if (!p->costume->rig.quadruped && abs(bearing) > 512) {
        int reverse = abs(bearing) >= 1536;
        p->turn_yaw = (p->actor.yaw + (reverse ? 2048 : bearing < 0 ? -1024 : 1024))&4095;
        p->recover = id;
        unsigned pivot = reverse ? EHR_ABOUT_FACE + (bearing < 0) : EHR_TURN - (bearing < 0);
        return load(d,p,slot(p,pivot),EHR_TURNING);
    }
    return start_move(d,p,id);
}

static int sword(unsigned source) {
    return source == CLOUD || source == ZACK || source == SEPHIROTH;
}

/* US EZ00 0x80036cfc. Expand the four cardinal sectors near
 * a diagonal facing. The stick is relative to the current stage. */
static unsigned sector(const ehr_duel *d, const ehr_combatant *p, int dir) {
    return pad_sector(d,facing_yaw(p),dir);
}

/* US EZ00 0x80036dd4 and 0x80038fd4. A diagonal sets both bits.
 * The clip's link order decides which one wins. */
static unsigned direction_keys(const ehr_duel *d, const ehr_combatant *p, int dir, unsigned *keys) {
    if (dir < 0) return 0;
    unsigned way = 8 - sector(d,p,dir);
    keys[0] = 0x50 + ((way >> 1)&3);
    if (way&1) keys[1] = 0x50 + (((way+1) >> 1)&3);
    return 1 + (way&1);
}

/* US EZ00.EXE 0x80038a58. Test all matching conditions together.
 * Cloud's draw checks a guarded slash before Guard itself, while
 * Sephiroth's draw checks Guard first. A held stance and a draw
 * also have different input windows. */
static unsigned stance_link(const ehr_duel *d, const ehr_combatant *p, int dir, int floor) {
    unsigned keys[12], n = 0;
    unsigned press = p->pressed;
    if (!floor && !p->meter) keys[n++] = 0xb5;
    if (press&EHR_GUARD) keys[n++] = 0x37;
    if (p->input&EHR_GUARD) {
        if (press&EHR_HIGH) keys[n++] = 0x38;
        if (press&EHR_LOW) keys[n++] = 0x3a;
    }
    if ((press&(EHR_HIGH|EHR_LOW)) == (EHR_HIGH|EHR_LOW)) keys[n++] = 0x9a;
    if (press&EHR_HIGH) keys[n++] = 0;
    if ((press&EHR_POWER) && p->meter) keys[n++] = 1;
    if (press&EHR_LOW) keys[n++] = 2;
    if (!floor && (p->input&EHR_POWER)) keys[n++] = 0x47;
    n += direction_keys(d,p,dir,keys+n);
    /* The edge queue uses the upcoming command tick. A held
     * direction is polled against the current stance instead. */
    unsigned edge = p->state == EHR_CHARGING && (press&(EHR_HIGH|EHR_LOW));
    return ehr_action_choose(&p->action,p->tick+edge,keys,n);
}

static int weapon_move(ehr_duel *d, unsigned i, unsigned link) {
    ehr_combatant *p = d->player+i;
    p->buffered = p->buffer_time = 0;
    /* A step carries a held Power into a new charge. A two-button
     * attack with Power held goes through the same pose without
     * starting a second meter clock. */
    if (link == BLADE_CHARGE) return load(d,p,link,EHR_CHARGING);
    if (!load(d,p,link,EHR_ARMED)) return 0;
    if (p->action.damage) {
        p->state = EHR_STRIKING;
        d->event[i] = EHR_SWING;
    } else if (p->action.kind != 44) p->state = EHR_CASTING;
    else if (link == 0x638a || link == 0x69f7 || link == 0x6a05 || link == 0x6a19)
        p->state = EHR_RECOILING;
    return 1;
}

/* US EZ00 0x8002b1f8..0x8002b734. The charge clock continues while
 * command 0x1c loops the held pose. Slot 322 is the automatic release. */
static void spend(ehr_combatant *p, unsigned cost);

static int prepare(ehr_duel *d, ehr_combatant *p, int done, int dir) {
    unsigned time = p->tick;
    unsigned id = p->cast_pending;
    if (!id) id = ehr_action_follow(&p->action,time,0x1a);
    if (!id) {
        if (!done && time+1 < p->action.prepare) {
            /* Moving charge clips with option 28/1 keep counting
             * during the step even before the next input window. */
            if (p->action.moving_charge && !(++p->power_ticks%3)) spend(p,1);
            return 1;
        }
        if (!p->power_ticks && sword(p->costume->mesh.character))
            p->combo_charge = !!(p->input&(EHR_HIGH|EHR_LOW));
        ++p->power_ticks;
        int held = (p->input&EHR_POWER) && (p->power_history&1) &&
                   p->meter && p->power_ticks < EHR_MAX_POWER_TICKS;
        /* US EZ00.EXE 0x8002b378..0x8002b5c4. Guard puts the
         * charge away on the next tick. The two attack buttons
         * have independent slots. Low wins a simultaneous press. */
        if (held && !sword(p->costume->mesh.character)) {
            if ((p->pressed&EHR_GUARD) && slot(p,EHR_CANCEL_POWER)) {
                p->buffered = p->buffer_time = 0;
                p->cast_pending = slot(p,EHR_CANCEL_POWER);
                return 1;
            }
            unsigned attack = p->pressed & (EHR_HIGH|EHR_LOW);
            if (attack) {
                id = slot(p,attack&EHR_LOW ? EHR_CAST_LOW : EHR_CAST_HIGH);
                if (id) {
                    p->buffered = p->buffer_time = 0;
                    ehr_action release;
                    if (!ehr_action_load(d->tables,&p->actions,&d->common,id,&release)) return 0;
                    if (!release.fire) {
                        p->cast_pending = id;
                        return 1;
                    }
                    if (!(p->power_ticks%3)) spend(p,1);
                    held = 0;
                }
            }
            if (held && dir >= 0 && (p->pressed&15)) {
                unsigned way = ((unsigned)(dir-p->actor.yaw+256)>>9)&7;
                unsigned step = way ? slot(p,EHR_POWER_STEP+way) : 0;
                if (step) {
                    unsigned ticks = p->power_ticks;
                    if (!load(d,p,step,EHR_CHARGING)) return 0;
                    p->power_ticks = ticks;
                    if (!(ticks%3)) spend(p,1);
                    return 1;
                }
            }
        }
        if (held && p->action.prepare && p->action.loop_end > p->action.prepare &&
            p->action.loop_end <= p->action.clip.ticks) {
            if (time+1 >= p->action.loop_end) {
                p->tick = p->action.prepare-1;
                ++p->loops;
            }
            if (!p->combo_charge && !(p->power_ticks%3)) spend(p,1);
            return 1;
        }
        /* Sword draws have an explicit release link. Other banks choose
         * their normal or fully charged cast through the slot table. */
        if (!id && p->power_ticks < EHR_MAX_POWER_TICKS) id = ehr_action_follow(&p->action,time,0x56);
        if (!id) {
            id = slot(p,p->power_ticks >= EHR_MAX_POWER_TICKS ? EHR_MAX_CAST : EHR_CAST);
            if (!id) return done ? load(d,p,p->stance,EHR_STANDING) : 1;
            ehr_action release;
            if (!ehr_action_load(d->tables,&p->actions,&d->common,id,&release)) return 0;
            if (!release.fire && !done) {
                p->cast_pending = id;
                return 1;
            }
            if (!p->combo_charge && !(p->power_ticks%3)) spend(p,1);
        }
    }
    p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
    if (!load(d,p,id,EHR_CASTING)) return 0;
    if (p->action.damage) p->state = EHR_STRIKING;
    if (p->action.kind == 44) p->state = id == slot(p,EHR_CANCEL_POWER) ? EHR_RECOILING : EHR_ARMED;
    return 1;
}

static int blade(const ehr_combatant *p) {
    return p->weapon && sword(p->costume->mesh.character);
}

/* Sword stances have their own button links, including a forced
 * sheathe at zero power and a timed return from each slash or step. */
static int armed(ehr_duel *d, unsigned i, int dir, int done) {
    ehr_combatant *p = d->player+i;
    unsigned link = stance_link(d,p,dir,0);
    if (!link) link = ehr_action_follow(&p->action,p->tick,0x1a);
    if (!link || link == p->action.id) {
        if (done || link) p->tick = 0;
        return 1;
    }
    return weapon_move(d,i,link);
}

static int beast_run(const ehr_duel *d, unsigned id) {
    return id == beast_slot(d,EHR_RUN) || id == beast_slot(d,EHR_RUN+1);
}

static int start_jump(ehr_duel *d, ehr_combatant *p, int dir);

static int beast(ehr_duel *d, unsigned i, int dir, int done) {
    ehr_combatant *p = d->player+i;
    if (!p->meter || (p->buffered&EHR_POWER)) {
        p->buffered = p->buffer_time = 0;
        return load(d,p,REVERT,EHR_REVERTING);
    }
    if (p->buffered & EHR_LEAP) return start_jump(d,p,dir);
    if (p->buffered&(EHR_HIGH|EHR_LOW)) {
        unsigned key = p->buffered&EHR_LOW ? EHR_KICK : EHR_PUNCH;
        p->buffered = p->buffer_time = 0;
        d->event[i] = EHR_SWING;
        return load(d,p,beast_slot(d,key),EHR_STRIKING);
    }
    if (p->state == EHR_BEAST_MOVE) {
        /* US 0x800275fc, 0x80030ac0. A released direction can take
         * the scheduled short stop, otherwise use the clip's exit. */
        if (dir >= 0) p->run_yaw = dir;
        int early = dir < 0 && p->action.early_stop && p->tick+1 == p->action.stop_tick;
        if (done || early) {
            p->actor.yaw = (p->actor.yaw+p->action.entry_turn+p->action.exit_turn)&4095;
            if (dir < 0) return load(d,p,early ? p->action.early_stop : p->action.stop,EHR_BEAST_STOP);
            return load(d,p,beast_slot(d,EHR_RUN),EHR_BEAST_MOVE);
        }
        return 1;
    }
    if (dir >= 0) {
        unsigned way = ((unsigned)(dir-p->actor.yaw+256)>>9)&7;
        p->run_yaw = dir;
        return load(d,p,beast_slot(d,EHR_START_RUN+way),EHR_BEAST_MOVE);
    }
    if (done) {
        if (p->state != EHR_BEAST) {
            p->actor.yaw = (p->actor.yaw+p->action.entry_turn+p->action.exit_turn)&4095;
            return load(d,p,BEAST_IDLE,EHR_BEAST);
        }
        p->tick = 0;
        p->transition.duration = 1;
    }
    return 1;
}

/* The link scan uses a fresh edge. Holding a button after a successful
 * link must not silently queue another copy. US EZ00 0x80038b2c and
 * 0x80038e58 also distinguish a press after twelve clear input ticks. */
static unsigned chain_input(ehr_combatant *p) {
    if (p->chain) return --p->chain_time ? 0 : p->chain;
    unsigned key, single;
    if (p->pressed&EHR_HIGH) {
        key = 0;
        single = p->high_history ? 0 : 0x3d;
    } else if (p->pressed&EHR_LOW) {
        key = 2;
        single = p->low_history ? 0 : 0x3f;
    } else if (p->pressed&EHR_POWER) {
        key = 1;
        single = p->power_history ? 0 : 0x3e;
    } else return 0;
    unsigned time = p->tick+1;
    unsigned link = ehr_action_chain(&p->action,time,key,single,&p->chain_time);
    if (!link) return 0;
    p->buffered = p->buffer_time = 0;
    if (!p->chain_time) return link;
    p->chain = link;
    return 0;
}

static int start_link(ehr_duel *d, unsigned i, unsigned link) {
    ehr_combatant *p = d->player+i;
    p->chain = p->chain_time = 0;
    d->event[i] = EHR_SWING;
    if (p->action.kind == 45) p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
    if (!start_move(d,p,link)) return 0;
    if (p->action.kind == 45) p->state = EHR_RECOILING;
    if (p->action.fire) {
        /* A Power link starts with an empty counter. The first
         * charge update happens one tick after entering the move. */
        p->power_ticks = 0;
        if (p->action.fire == 1) ++p->action.fire;
        if (!p->action.damage) p->state = EHR_CASTING;
    }
    return 1;
}

/* US EZ00 0x8003cc54. The current press must share at least one
 * direction with every poll since neutral. The earlier press can be a
 * single poll, up to twelve ticks before that neutral sample. */
static int double_tap(const ehr_combatant *p) {
    const uint8_t *pad = p->pad_history;
    if (!pad[0] || (p->input&EHR_GUARD)) return 0;
    unsigned n = 1;
    while (n < 10 && pad[n]) {
        if (!(pad[n] & pad[0])) return 0;
        ++n;
    }
    if (n < 6 || n >= 10) return 0;
    for (unsigned i = 1; i <= 12; ++i)
        if (pad[n+i] & pad[0]) return 1;
    return 0;
}

/* US EZ00 0x8003cab4 and 0x80038588. A fresh press after
 * neutral can roll from guard. The earlier press must fit in
 * twelve samples and start within fifteen polls. */
static int guard_repeat(const ehr_combatant *p) {
    const uint8_t *pad = p->pad_history;
    if (!pad[0] || pad[1]) return 0;
    unsigned end = 2;
    while (end <= 15 && !pad[end]) ++end;
    if (end > 15 || pad[end] != pad[0]) return 0;
    unsigned k = end+1;
    while (k <= 15 && pad[k] == pad[0]) ++k;
    return k-end <= 12 && !pad[k];
}

/* 0x8003d2e4. An eighth direction poll commits the player to
 * walking. A shorter tap can finish with a step on release. */
static int guard_tap(const ehr_combatant *p) {
    const uint8_t *pad = p->pad_history;
    if (pad[0] || !pad[1]) return 0;
    for (unsigned k = 2; k <= 8; ++k)
        if (!pad[k]) return 1;
    return 0;
}

static int start_jump(ehr_duel *d, ehr_combatant *p, int dir) {
    p->tap_jump = 0;
    p->buffered = p->buffer_time = 0;
    p->running_jump = (p->state == EHR_RUNNING || p->state == EHR_BEAST_MOVE) && dir >= 0;
    if (p->running_jump) p->actor.yaw = dir;
    p->direction = dir;
    return load(d,p,form_slot(d,p,EHR_JUMP),EHR_JUMPING);
}

/* 0x80032c70 selects the final heading once a4 releases the turn. */
static int run_facing(const ehr_combatant *p) {
    if (p->state == EHR_RUNNING && p->action.face_after && p->tick >= p->action.face_after)
        return (p->actor.yaw + p->action.exit_turn)&4095;
    return facing_yaw(p);
}

/* 0x800376d0 and 0x80028014. The direction relative to the fighter
 * is latched on entry, even if released before takeoff. */
static int tap_jump(ehr_duel *d, ehr_combatant *p, int dir) {
    int yaw = run_facing(p);
    p->actor.yaw = yaw;
    p->direction = (yaw + (int)pad_sector(d,yaw,dir)*512)&4095;
    p->tap_jump = p->running_jump = 1;
    p->buffered = p->buffer_time = 0;
    return load(d,p,form_slot(d,p,EHR_JUMP),EHR_JUMPING);
}

/* US EZ00 0x800296a4. The stick supplies a world-space velocity,
 * while the animation uses the sector relative to the other fighter. */
static int walk(const ehr_duel *d, ehr_combatant *p, int dir, int done) {
    unsigned way = sector(d,p,dir), id = p->action.id;
    int dash = slot(p,EHR_DASH) != 0;
    int previous = p->direction;
    p->direction = dir;
    if (p->costume->rig.quadruped) {
        if (p->state == EHR_RUNNING) {
            if (!done) return 1;
            return load(d,p,slot(p,EHR_WALK),EHR_RUNNING);
        }
        if (p->pressed&(EHR_GUARD|EHR_LEFT|EHR_RIGHT|EHR_UP|EHR_DOWN)) {
            unsigned dodge = slot(p,EHR_SIDESTEP+way);
            if (dodge) return load(d,p,dodge,EHR_DODGING);
        }
        if ((p->pressed&EHR_GUARD) && p->state == EHR_STANDING && !done) return 1;
        return load(d,p,slot(p,EHR_START_WALK),EHR_RUNNING);
    }
    if (p->state == EHR_WALKING) {
        /* The US controller keeps the previous sixteen directions
         * across neutral input. An opposite entry eight polls back
         * restarts the opening step (US EZ00 0x80029930). */
        if (!dash && p->step_history[(p->step_index+8)&15] == ((dir+2048)&4095)) {
            for (unsigned j = 0; j < 16; ++j) p->step_history[j] = dir;
            p->walk_way = way;
            return load(d,p,slot(p,EHR_START_WALK+way),EHR_WALKING);
        }
        static const unsigned follow_key[] = {0xaa,0xac,0xab,0xad};
        unsigned follow = ehr_action_follow(&p->action,p->tick,follow_key[((way+1)&7)/2]);
        if (follow) return load(d,p,follow,EHR_WALKING);
        if (!done && p->walk_way == way) return 1;
        unsigned tick = done ? 0 : p->tick;
        unsigned move = slot(p,EHR_WALK+way);
        if (!move) move = slot(p,EHR_WALK);
        if (!load(d,p,move,EHR_WALKING)) return 0;
        if (tick < p->action.clip.ticks) p->tick = p->entry_tick = tick;
        if (id == move) p->transition.duration = 1;
    } else {
        unsigned index = EHR_START_WALK+way;
        if (dash && p->state != EHR_BRAKING) {
            if (p->state == EHR_RUNNING) {
                if (!done && previous == dir) {
                    p->run_yaw = p->heading;
                    return 1;
                }
                index = EHR_WALK+way;
            } else index = EHR_DASH+(((way+1)&7)/2);
        }
        if (!load(d,p,slot(p,index),EHR_WALKING)) return 0;
    }
    p->walk_way = way;
    return 1;
}

static unsigned roll_way(const ehr_duel *d, const ehr_combatant *p, int dir) {
    unsigned way = sector(d,p,dir);
    return !way ? 0 : way == 4 ? 1 : way < 4 ? 2 : 3;
}

enum { WAKE_TIMEOUT = 195 };

/* US EZ00 0x800287c4. A knockdown selects one of two banks.
 * Within each bank the low bit picks the opposite-facing move. */
static int rise(ehr_duel *d, unsigned i, int dir, int done) {
    ehr_combatant *p = &d->player[i];
    int reverse = abs(wrap(p->heading-p->actor.yaw)) > 1024;
    /* US EZ00 0x8002af94, 0x80030590. After a timed stun the
     * ordinary floor action restarts before accepting wake inputs. */
    if (p->floor_lock == 1) {
        p->stun = 0;
        return load(d,p,p->action.id,EHR_PRONE);
    }
    if (p->floor_lock) {
        if (done) p->tick = 0;
        return 1;
    }
    unsigned stand = p->action.id == slot(p,EHR_FLOOR) ? EHR_WAKE : EHR_WAKE_BACK;
    ++p->stun;
    if (p->stun >= 3 && p->life) {
        unsigned act = stand+reverse;
        /* Holding a button through a knockdown does not count as
         * a new wake input. Keep the automatic timeout independent. */
        unsigned key = p->pressed;
        int ordinary = 0;
        if (key&EHR_LEAP) act = stand+22;
        else if ((key&EHR_GUARD) || p->stun >= WAKE_TIMEOUT) ordinary = 1;
        else if ((key&(EHR_HIGH|EHR_LOW)) == (EHR_HIGH|EHR_LOW)) act += 18;
        else if (key&EHR_HIGH) act += 10;
        else if (key&EHR_LOW) act += 14;
        else if ((key&EHR_POWER) && p->meter) act += 20;
        else if (dir >= 0) {
            act += 2 + 2*roll_way(d,p,dir);
        } else act = 0;
        if (act && slot(p,act)) {
            p->buffered = p->buffer_time = 0;
            if (ordinary && stand == EHR_WAKE_BACK && !reverse)
                p->actor.yaw = (p->actor.yaw+2048)&4095;
            int special = act == stand+reverse+20;
            if (!load(d,p,slot(p,act),special ? EHR_CHARGING : EHR_GETTING_UP)) return 0;
            /* Most Power wake-ups enter the charge loop. Jo changes
             * form in the strike itself. The sword users turn and get
             * out of the way without going through a separate cast. */
            if (special && !p->action.prepare) {
                p->wake_power = 1;
                p->state = p->action.change ? EHR_STRIKING : EHR_GETTING_UP;
                if (p->action.entry_turn) {
                    p->action.exit_turn = p->action.entry_turn;
                    p->actor.yaw = (p->actor.yaw+p->action.entry_turn)&4095;
                }
            }
            if (p->action.damage) d->event[i] = EHR_SWING;
            if (p->action.kind == 44 && !p->action.slow) p->state = EHR_RECOILING;
            return 1;
        }
    }
    if (done) {
        p->tick = 0;
        p->transition.duration = 1;
    }
    return 1;
}

/* A fighter can stay on the floor in a looping stance. Koji can
 * strike, charge or move from it before the next automatic link. */
static int floor_link(ehr_duel *d, unsigned i, int dir) {
    ehr_combatant *p = d->player+i;
    const ehr_action *a = &p->action;
    unsigned next = ehr_action_follow(a,p->tick,0x1a);
    /* Early roll inputs can select the wrong side of the rise by
     * the time the attack starts. Use the incoming pose before the
     * exit turn and let the authored 88/89 window decide. */
    if (!next && a->damage && a->slow_turn_end) {
        int front = ((p->heading-p->actor.yaw+3072)&2048) != 0;
        next = ehr_action_follow(a,p->tick,front ? 0x88 : 0x89);
        /* The same swing can switch direction twice as the other
         * fighter rolls past. Neither correction is a new attack. */
        if (next) return load(d,p,next,EHR_GETTING_UP);
    }
    if (!next && a->slow) next = stance_link(d,p,dir,1);
    if (!next) return -1;
    p->buffered = p->buffer_time = 0;
    if (!load(d,p,next,EHR_GETTING_UP)) return 0;
    if (p->action.prepare) {
        p->power_ticks = p->volley = 0;
        p->state = EHR_CHARGING;
    }
    if (p->action.damage) d->event[i] = EHR_SWING;
    return 1;
}

static unsigned planted(const ehr_duel *d, unsigned i) {
    unsigned count = 0;
    for (unsigned j = 0; j < EHR_SHOTS; ++j) {
        const ehr_projectile *s = &d->shot[i][j];
        if (s->mode == EHR_MINE && ehr_projectile_launched(s)) ++count;
    }
    return count;
}

/* US EZ00 0x800335ac and 0x800338f0. The wall branch needs sustained
 * contact, a nearly cardinal facing and a separate forward probe. */
static int at_run_wall(const ehr_duel *d, const ehr_combatant *p) {
    int yaw = facing_yaw(p);
    if (p->wall_pressure < 5 || ((yaw+341)&1023) >= 682) return 0;
    ehr_vec probe = minus(p->pelvis,turn(0,204,yaw));
    probe.y -= 409;
    ehr_vec hit = ehr_stage_ball(&d->stage,probe,EHR_RADIUS);
    return hit.x != probe.x || hit.z != probe.z;
}

static int ground_attack(ehr_duel *d, unsigned i, unsigned key, int dir, int running,
                         int low, unsigned window) {
    ehr_combatant *p = &d->player[i];
    int animal = p->costume->rig.quadruped;
    unsigned act = key&EHR_LOW ? EHR_KICK : EHR_PUNCH;
    if ((key & (EHR_HIGH|EHR_LOW)) == (EHR_HIGH|EHR_LOW))
        act = key & EHR_GUARD ? EHR_GRAB : EHR_HEAVY;
    else if (key & EHR_GUARD) ++act;
    else if ((key & EHR_POWER) && (key & (EHR_HIGH|EHR_LOW)))
        act = key & EHR_HIGH ? EHR_HIGH_POWER : EHR_LOW_POWER;
    if (running && act == EHR_HEAVY && slot(p,EHR_RUN_HEAVY))
        act = EHR_RUN_HEAVY;
    if (running && !animal) {
        if (act == EHR_PUNCH) act = EHR_RUN_PUNCH;
        if (act == EHR_KICK) act = EHR_RUN_KICK;
        if (act == EHR_GRAB) act = EHR_RUN_GRAB;
        if (act == EHR_KICK+1 && slot(p,EHR_RUN_DUCK_LOW)) act = EHR_RUN_DUCK_LOW;
        if (act == EHR_PUNCH+1 && slot(p,EHR_RUN_DUCK_HIGH)) act = EHR_RUN_DUCK_HIGH;
    }
    /* US EZ00.EXE 0x80037be4 and 0x80038310 read the opponent's
     * last sampled crouch bit (0x80032d44). Guard can be held while
     * still high, or released while still low. Sample both pads alike. */
    if (!animal && act == EHR_GRAB && d->player[1-i].was_crouched &&
        slot(p,EHR_LOW_GRAB)) act = EHR_LOW_GRAB;
    if (low && act >= EHR_PUNCH && act <= EHR_LOW_POWER && slot(p,act+7)) act += 7;
    if (!slot(p,act)) act = key&EHR_LOW ? EHR_KICK : EHR_PUNCH;
    if ((key&EHR_POWER) && !(key&(EHR_HIGH|EHR_LOW))) {
        if (p->meter >= p->cost && slot(p,EHR_CHARGE))
            act = dir >= 0 && slot(p,EHR_MOVE_POWER) &&
                  (p->costume->mesh.character != GODHAND || planted(d,i) < 3) ?
                  EHR_MOVE_POWER : EHR_CHARGE;
        else {
            p->buffered = p->buffer_time = 0;
            return load(d,p,p->stance,EHR_STANDING);
        }
    }
    /* On the initial chord High has priority. A second strike during
     * startup observes the opposite priority (0x80037634, 0x8003b4a8). */
    if (key&EHR_LEAP) {
        unsigned jump = key&EHR_HIGH ? EHR_JUMP_PUNCH : EHR_JUMP_KICK;
        if (!(key&(EHR_HIGH|EHR_LOW)) || !slot(p,jump)) return start_jump(d,p,dir);
        act = jump;
    }
    /* 0x8003757c and 0x800380c4. A runner already at the ropes
     * attacks immediately. A turn with option 3a reserves the input
     * and checks the wall again when the turn releases the attack. */
    int dash = act == EHR_RUN_PUNCH || act == EHR_RUN_KICK;
    if (dash && p->state == EHR_RUNNING) {
        if (slot(p,act+1) && (!p->run_key || p->run_wall) && at_run_wall(d,p)) ++act;
        else if (p->tick < p->action.run_release && p->action.run_release < p->action.clip.ticks) {
            p->run_key = p->opening_key = key;
            p->opening_run = 1;
            p->run_wall = slot(p,act+1);
            p->opening_time = 3;
            p->buffered = p->buffer_time = 0;
            return 1;
        }
    }
    if (p->state == EHR_RUNNING && !animal) p->actor.yaw = run_facing(p);
    p->buffered = p->buffer_time = 0;
    d->event[i] = EHR_SWING;
    /* US EZ00 0x80037bd0, 0x80037f74 and 0x800382fc. Standing
     * clinches and a fresh directional Power bypass the pivot. Neutral
     * Power still goes through 0x800383cc even if both slots share a clip. */
    unsigned id = slot(p,act);
    int direct = dash || !window || ((p->pressed&EHR_POWER) && act == EHR_MOVE_POWER) ||
                 (!animal && (act == EHR_GRAB || act == EHR_LOW_GRAB));
    if (!(direct ? start_move(d,p,id) : face_move(d,p,id))) return 0;
    if (p->state != EHR_TURNING && window) {
        p->opening_key = key;
        p->opening_run = running || (key == EHR_POWER && dir >= 0 && !(p->pressed&EHR_POWER));
        p->opening_time = window;
    }
    return 1;
}

/* US EZ00 0x800297dc. The sixteen direction samples also record
 * whether each poll started in a stride. A short reversal can use
 * the special turn before that slot fills or the run window ends. */
static unsigned reverse_run(const ehr_combatant *p, int dir) {
    if (!p->run_window || p->costume->mesh.character == DOZA ||
        (p->step_moving & (1u << p->step_index)) ||
        (p->state != EHR_RUNNING && p->state != EHR_BRAKING)) return 0;
    if (p->state == EHR_RUNNING && (dir == p->direction ||
        (p->action.face_from && p->tick < p->action.face_after))) return 0;
    unsigned facing = (unsigned)(run_facing(p)+2048) >> 9;
    unsigned side = (facing - ((unsigned)dir >> 9))&7;
    if (side && !(p->wall_ticks && (side == 1 || side == 7))) return 0;
    return slot(p,EHR_REVERSE_RUN + (p->tick+1 >= 9));
}

static int brake(const ehr_duel *d, ehr_combatant *p) {
    /* The requested direction can still be several ticks of steering
     * away. Stop facing the outgoing pose, even during a U-turn. */
    p->direction = (p->actor.yaw+p->action.exit_turn)&4095;
    return load(d,p,p->action.early_stop ? p->action.early_stop : STOP_FRONT,EHR_BRAKING);
}

static int start_run(const ehr_duel *d, ehr_combatant *p, int dir) {
    unsigned way = ((unsigned)(dir - p->actor.yaw + 256) >> 9) & 7;
    p->direction = dir;
    p->run_yaw = (dir - (int)way*512)&4095;
    return load(d,p,slot(p,EHR_START_RUN + way),EHR_RUNNING);
}

/* US EZ00 0x80019d54 and 0x8001a09c. The result is settled
 * before control ends. Both pads are disabled when the post-round
 * countdown drops below 64. The counter starts on the scoring tick. */
static int live_pad(const ehr_duel *d, const ehr_combatant *p) {
    unsigned length = d->final_round ? EHR_MATCH_COUNT : EHR_ROUND_COUNT;
    return d->winner < 0 || (p->life && d->finish < length-64+2);
}

/* US EZ00 0x80038edc..0x80038f54. Reserve the front or back
 * attack on the press. The roll can still turn before it comes out. */
static unsigned roll_input(ehr_combatant *p) {
    if (p->chain) return --p->chain_time ? 0 : p->chain;
    if (!(p->pressed&(EHR_HIGH|EHR_LOW))) return 0;
    unsigned key = p->pressed&EHR_HIGH ? 6 : 0x49;
    if (!p->in_front) key += 2;
    unsigned link = ehr_action_branch(&p->action,p->tick+1,key,&p->chain_time);
    if (!link) return 0;
    p->buffered = p->buffer_time = 0;
    if (!p->chain_time) return link;
    p->chain = link;
    return 0;
}

static int guard_strike(ehr_duel *d, unsigned i, unsigned move) {
    ehr_combatant *p = d->player+i;
    p->buffer_time = p->buffered = 0;
    d->event[i] = EHR_SWING;
    if (!start_move(d,p,move)) return 0;
    /* Some Low slots open a crouching stance with its own links. */
    if (p->action.kind == 45) p->state = EHR_RECOILING;
    return 1;
}

/* A contact affects health immediately and changes motion on the next tick. */
static int decide(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i];
    unsigned id = p->action.id;
    int active = live_pad(d,p);
    int dir = direction(p->input), done = ++p->tick >= p->action.clip.ticks;
    if (dir >= 0) dir = (dir + d->stage.angle)&4095;
    int animal = p->costume->rig.quadruped;
    if (done && p->air_attack && p->action.release > p->action.clip.ticks && !p->loops) {
        --p->tick;
        p->loops = 1;
        done = 0;
    }
    /* Accept a link on the contact tick before the block recoil replaces
     * the attack. A reserved link keeps counting down through recoil. */
    if (p->next && p->response == EHR_RECOILING) {
        /* A compulsory contact link (07/0d) owns the next tick,
         * including a button reserved before the block. */
        if (p->action.on_contact == p->next) p->chain = p->chain_time = 0;
        unsigned link = p->action.on_contact == p->next ? 0 : chain_input(p);
        if (link) {
            p->next = 0;
            return start_link(d,i,link);
        }
    }
    if (p->next) {
        id = p->next;
        p->next = p->buffered = p->buffer_time = 0;
        if (p->response == EHR_FALLING) {
            int bounced = p->state == EHR_PRONE && p->bounced;
            int from_dive = p->state == EHR_STRIKING && diving(&p->action);
            if (from_dive || p->state == EHR_GETTING_UP) p->actor.yaw = facing_yaw(p);
            int lifted = p->juggled && !p->actor.absolute_y &&
                         (p->state != EHR_FALLING || p->grounded);
            if (p->state == EHR_FALLING)
                p->actor.yaw = (p->actor.yaw+floor_turn(p))&4095;
            if (!load(d,p,animal ? DJANGO_FALL : id,EHR_FALLING)) return 0;
            /* The same force table also selects grounded knockdowns
             * (option 16). Their second word is not a landing key. */
            ehr_bytes config = flight_config(&p->action);
            if (config.length >= 4 && config.data[0] == 0x16) {
                p->origin = (ehr_vec){p->pelvis.x,p->ground,p->pelvis.z};
                p->actor.yaw = (p->actor.yaw+p->action.entry_turn)&4095;
                p->state = EHR_STUMBLING;
                p->flight = (ehr_vec){0};
                p->slide = 0;
                p->wall = p->grounded = p->bounced = 0;
                return 1;
            }
            /* 0x8002911c adds back gravity during a juggle. A grounded
             * reaction with raised feet has no previous fall step. */
            if (!launch(d,p,from_dive || lifted)) return 0;
            if (bounced || p->action.kind == 38 || p->action.kind == 39) p->bounced = 1;
            /* The entry turn can follow the flight command (507d).
             * Apply it after the interrupted motion's exit turn. */
            int entry = p->action.commands.data[0] == 0x0a ?
                        ehr_s16(ehr_u16(p->action.commands.data+2)) : p->action.entry_turn;
            p->actor.yaw = (p->actor.yaw+entry)&4095;
            return 1;
        }
        if (p->response == EHR_RECOILING) {
            if (p->state == EHR_GETTING_UP && p->action.exit_turn && !animal)
                p->actor.yaw = (p->actor.yaw+p->targets.rotation[53])&4095;
            return load(d,p,id,EHR_RECOILING);
        }
        if (p->response == EHR_TETHERED) return load(d,p,id,EHR_TETHERED);
        if (p->response == EHR_STUMBLING ||
            (p->state != EHR_STANDING && p->state != EHR_BLOCKING)) {
            int height = p->response == EHR_REELING && p->actor.absolute_y ? p->origin.y : p->ground;
            p->origin = (ehr_vec){p->pelvis.x,height,p->pelvis.z};
        }
        p->actor.yaw = facing_yaw(p);
        p->align_hit = (p->state == EHR_STRIKING &&
                        (!(p->action.clip.flags&3) || p->was_crouched)) ||
                       (p->response == EHR_DEFLECTING &&
                        (p->state == EHR_STRIKING || p->state == EHR_RECOILING)) ||
                       p->state == EHR_DEFLECTING || p->state == EHR_REELING ||
                       p->state == EHR_RECOVERING || p->state == EHR_RUNNING || p->state == EHR_BRAKING ||
                       (p->response == EHR_STUMBLING && p->state == EHR_BLOCKING);
        return load(d,p,animal ? DJANGO_HURT : id,p->response);
    }
    /* US EZ00.EXE 0x80036c30, 0x80037268 and 0x80038098. The first
     * press and two more ticks form a chord. A second button can
     * replace an attack already in its first poses. A runner can
     * also release the direction to take the standing branch. */
    if (p->run_key) {
        if (p->state == EHR_BRAKING) {
            if (!ground_attack(d,i,p->run_key,dir,1,0,0)) return 0;
            /* A stop during the reservation uses the paired lead
             * foot, if this action supplies one (option 21). */
            return !p->action.mirror || start_move(d,p,p->action.mirror);
        }
        if (p->tick >= p->action.run_release)
            return ground_attack(d,i,p->run_key,dir,1,0,p->opening_time > 1 ? p->opening_time-1 : 0);
        /* Losing the wall while turning cancels the alternative,
         * even if contact returns before the attack can start. */
        if (!at_run_wall(d,p)) p->run_wall = 0;
        if (dir < 0 && p->tick+1 == p->action.stop_tick && !p->opening_time) {
            unsigned key = p->run_key;
            if (!brake(d,p)) return 0;
            p->run_key = key;
            return 1;
        }
        if (p->opening_time) {
            --p->opening_time;
            if (dir < 0) return ground_attack(d,i,p->run_key,dir,0,0,2);
        }
        return 1;
    }
    if (p->opening_time) {
        --p->opening_time;
        unsigned key = p->opening_key;
        unsigned add = p->pressed & (EHR_HIGH|EHR_LOW|EHR_POWER|EHR_GUARD) & ~key;
        int release = (active || !p->action.slow_turn_end) && p->opening_run && dir < 0 &&
                      (!(key&EHR_GUARD) || (key&(EHR_HIGH|EHR_LOW)) == (EHR_HIGH|EHR_LOW));
        if (key == EHR_POWER && (p->pressed&EHR_LEAP)) return start_jump(d,p,dir);
        if (add || release) {
            p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
            if (!add && (key == EHR_HIGH || key == EHR_LOW)) {
                /* Releasing the direction takes the standing pivot.
                 * This consumes the chord without opening another. */
                p->opening_time = p->buffered = p->buffer_time = 0;
                d->event[i] = EHR_SWING;
                return face_move(d,p,slot(p,key == EHR_HIGH ? EHR_PUNCH : EHR_KICK));
            }
            return ground_attack(d,i,key|add,dir,add && p->opening_run,0,0);
        }
    }
    if (p->drop >= 2 && p->state == EHR_RUNNING && !animal) {
        int depth = p->ground-p->landing;
        unsigned move = slot(p,EHR_DROP + (depth > 1536 ? 2 : depth > 768));
        if (move) {
            p->actor.yaw = (p->actor.yaw + p->action.exit_turn)&4095;
            p->origin = p->pelvis;
            p->lift = -20*64;
            /* Carry the actual step, including any slide along a wall. */
            int yaw = ehr_heading(&d->volumes,p->stride.x,p->stride.z);
            p->flight = turn(0,-64,yaw);
            p->flight.x *= 64;
            p->flight.z *= 64;
            p->ground = p->landing;
            p->drop = p->slide = 0;
            return load(d,p,move,EHR_DESCENDING);
        }
    }
    if (p->state == EHR_DESCENDING && !done) {
        if (p->tick <= p->action.commands.data[11] || (dir < 0 && !p->buffered)) return 1;
        done = 1;
    }
    if (p->state == EHR_FALLING) return fall(d,p,done);
    if (p->state == EHR_STUMBLING) {
        if (p->wall && p->action.kind != 39) return wall_fall(d,p);
        if (!done) return 1;
        if (p->response == EHR_FALLING && (p->action.kind == 40 || floor_slide(&p->action)))
            return load(d,p,slot(p,EHR_FLOOR),EHR_PRONE);
        p->actor.yaw = (p->actor.yaw + p->targets.rotation[1]) & 4095;
        p->stun = 0;
        return load(d,p,DOWN,EHR_PRONE);
    }
    if (p->state == EHR_STRIKING && diving(&p->action) &&
        p->tick >= (p->action.drop_tick ? p->action.drop_tick : p->action.clip.ticks-1u)) {
        p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
        return load(d,p,DOWN,EHR_PRONE);
    }
    if (p->state == EHR_CHARGING) {
        if (sword(p->costume->mesh.character)) {
            /* A fresh strike can be reserved while the blade is still
             * hidden. Held directions wait for their own window. */
            unsigned link = p->chain ? 0 : stance_link(d,p,dir,0);
            if (!link && (p->chain || (p->pressed&(EHR_HIGH|EHR_LOW))))
                link = chain_input(p);
            if (link) return weapon_move(d,i,link);
        }
        return prepare(d,p,done,dir);
    }
    if (p->tick+1 == p->action.loop_end && p->loops < p->action.cycles && p->meter) {
        p->tick = p->action.prepare-1;
        p->loops++;
        done = 0;
    }
    if (p->state == EHR_CASTING && p->power_ticks >= EHR_MAX_POWER_TICKS) {
        unsigned follow = ehr_action_follow(&p->action,p->tick,0x99);
        if (follow) return load(d,p,follow,EHR_CASTING);
    }
    if (p->state == EHR_CASTING && (yoyo_cast(id) ||
        (p->costume->mesh.character == YOKO && id == slot(p,EHR_MAX_CAST))) && done)
        return load(d,p,YOYO_WAIT,EHR_RETRACTING);
    if (p->state == EHR_RETRACTING) {
        if (!d->shot[i][0].duration || (done && !d->shot[i][0].guided))
            return load(d,p,YOYO_END,EHR_CASTING);
        if (done) {
            p->tick = 0;
            p->transition.duration = 1;
        }
        return 1;
    }
    if (p->state == EHR_STUNNED) {
        if (done || p->tick >= 199) {
            if (!load(d,p,p->stance,EHR_STANDING)) return 0;
            p->ready_delay = 1;
            return 1;
        }
        return 1;
    }
    if (p->state == EHR_TETHERED) {
        if (p->tick >= p->action.release && (p->input&EHR_GUARD))
            return load(d,p,slot(p,in_reach(d,i) ? EHR_BLOCK : EHR_FAR_BLOCK),EHR_BLOCKING);
        if (done) return load(d,p,p->stance,EHR_STANDING);
        if (!d->shot[1-i][0].duration && p->tick < 43) p->tick = 43;
        return 1;
    }
    if (p->state == EHR_BEAST || p->state == EHR_BEAST_MOVE || p->state == EHR_BEAST_STOP ||
        (p->state == EHR_STANDING && p->actor.transformed))
        return beast(d,i,dir,done);
    if (p->state == EHR_REVERTING)
        return !done || load(d,p,p->stance,EHR_STANDING);
    if (p->actor.transformed && done && (p->action.change || p->state == EHR_STRIKING || p->state == EHR_JUMPING))
        return load(d,p,BEAST_IDLE,EHR_BEAST);
    if (p->state == EHR_ARMED && p->costume->mesh.character != GODHAND)
        return armed(d,i,dir,done);
    if (blade(p) && (p->state == EHR_STRIKING || p->state == EHR_CASTING)) {
        unsigned key = id == BLADE_CHARGE && !(p->input&EHR_POWER) ? 0x56 : 0x1a;
        unsigned next = ehr_action_follow(&p->action,p->tick,key);
        if (next) return load(d,p,next,EHR_ARMED);
    }
    if (!animal && active && (p->input&EHR_GUARD) && !p->buffered &&
        (p->state == EHR_STANDING || p->state == EHR_BLOCKING || p->state == EHR_SIDESTEPPING) &&
        dir >= 0 && guard_repeat(p)) {
        /* US EZ00 0x80011160. A diagonal uses the neighbouring
         * cardinal roll and steers by an eighth of a turn. */
        unsigned way = ((unsigned)(dir-p->actor.yaw+256)>>9)&7;
        unsigned move = slot(p,EHR_GUARD_ROLL+way);
        if (move) {
            int turn = way&1 ? (way&2 ? -512 : 512) : 0;
            p->turn_yaw = (p->actor.yaw+turn)&4095;
            return load(d,p,move,EHR_EVADING);
        }
    }
    if (p->state == EHR_SIDESTEPPING || p->state == EHR_EVADING) {
        if (p->state == EHR_SIDESTEPPING && active && (p->buffered&(EHR_HIGH|EHR_LOW))) {
            unsigned move = slot(p,p->buffered&EHR_LOW ? EHR_STEP_KICK : EHR_STEP_PUNCH);
            if (move) return guard_strike(d,i,move);
        }
        if (p->state == EHR_EVADING && active) {
            unsigned link = roll_input(p);
            if (link) {
                p->actor.yaw = facing_yaw(p);
                d->event[i] = EHR_SWING;
                return load(d,p,link,EHR_GETTING_UP);
            }
            /* US 0x80039014. Keep pushing forward through the
             * release of Guard to take the roll's running exit. */
            if (dir >= 0 && !(p->input&EHR_GUARD) && ((sector(d,p,dir)+1)&7) <= 2) {
                unsigned run = ehr_action_follow(&p->action,p->tick,0x9c);
                if (run) {
                    p->actor.yaw = facing_yaw(p);
                    if (!load(d,p,run,EHR_RUNNING)) return 0;
                    p->direction = dir;
                    p->run_yaw = (dir-p->action.entry_turn-p->action.exit_turn)&4095;
                    return 1;
                }
            }
        }
        /* US EZ00 0x80038748. Continuing to hold Guard can interrupt
         * a step at 26 or a roll on its authored release. */
        unsigned release = p->state == EHR_EVADING ? p->action.release : 26;
        if (p->tick >= release && (p->input&EHR_GUARD)) {
            if (p->state == EHR_EVADING && p->action.face_from)
                p->actor.yaw = (p->actor.yaw+p->turn_sample)&4095;
            if (dir >= 0) return walk(d,p,dir,done);
            return load(d,p,slot(p,EHR_FAR_BLOCK),EHR_BLOCKING);
        }
        if (!done) return 1;
        if (dir >= 0) return start_run(d,p,dir);
        return load(d,p,p->stance,EHR_STANDING);
    }
    if (p->state == EHR_DODGING) {
        if (animal && (p->input&EHR_GUARD)) {
            int crouch = p->tick >= 30 && dir < 0;
            if (active && (p->buffered&(EHR_HIGH|EHR_LOW))) {
                unsigned base = crouch ? EHR_CROUCH_PUNCH : EHR_STEP_PUNCH;
                unsigned move = slot(p,base+!!(p->buffered&EHR_LOW));
                if (move) {
                    p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
                    return guard_strike(d,i,move);
                }
            }
            if (crouch) {
                p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
                return load(d,p,slot(p,EHR_CROUCH),EHR_BLOCKING);
            }
        }
        if (!done && (p->input&EHR_GUARD)) return 1;
        p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
        if (dir >= 0) return start_run(d,p,dir);
        if (!animal) {
            if (p->input&EHR_GUARD)
                return load(d,p,slot(p,in_reach(d,i) ? EHR_BLOCK : EHR_FAR_BLOCK),EHR_BLOCKING);
            return load(d,p,p->stance,EHR_STANDING);
        }
        return load(d,p,slot(p,EHR_RISE),EHR_RECOVERING);
    }
    if (p->state == EHR_PRONE) return rise(d,i,dir,done);
    if (p->state == EHR_GETTING_UP) {
        /* US EZ00 0x8003a4f4. The automatic wake timer continues
         * through the rolls, including a link back to the same roll. */
        if (p->action.turn_after && ++p->stun < WAKE_TIMEOUT && dir >= 0) {
            int reverse = abs(wrap(p->heading-p->actor.yaw)) > 1024;
            int turn = 0;
            unsigned next = ehr_action_roll(&p->action,p->tick,roll_way(d,p,dir),reverse,&turn);
            if (next) {
                /* 0x80032c70 and 0x8002e938 carry the solved body angle
                 * while bit 17 is active, including fixed-point rounding. */
                if (p->action.face_from && p->tick >= p->action.face_from &&
                    (!p->action.face_after || p->tick < p->action.face_after))
                    turn += p->targets.rotation[53];
                p->actor.yaw = (p->actor.yaw+turn)&4095;
                int repeat = p->action.roll_start != 0;
                if (!load(d,p,next,EHR_GETTING_UP)) return 0;
                /* US EZ00 0x8002eac8. When both commands have option 33,
                 * the new one supplies a one-based re-entry frame. */
                if (repeat && p->action.roll_start) {
                    p->entry_tick = p->tick = p->action.roll_start-1;
                    return ehr_motion_sample(&p->action.clip,p->tick,&p->action.first);
                }
                return 1;
            }
        }
        if (p->action.slow || p->action.damage) {
            int result = floor_link(d,i,dir);
            if (result >= 0) return result;
        }
        int guard = p->tick >= p->action.release && (p->input&EHR_GUARD);
        int run = dir >= 0 && active && (done ||
                  ((p->action.turn_after || (!p->action.damage && (p->action.commands.data[3]&0x10))) &&
                   p->tick >= p->action.release));
        if (!done && !guard && !run) return 1;
        if (p->action.damage) {
            p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
            if (p->action.commands.data[0]&8) return load(d,p,slot(p,EHR_RISE),EHR_RECOVERING);
        } else if (p->action.turn_after || p->wake_power) {
            p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
        } else if (abs(p->targets.rotation[1]) > 1024) p->actor.yaw = (p->actor.yaw+2048)&4095;
        if (guard) return load(d,p,slot(p,EHR_FAR_BLOCK),EHR_BLOCKING);
        if (run) return start_run(d,p,dir);
        return load(d,p,p->stance,EHR_STANDING);
    }
    if (p->state == EHR_STRIKING || p->state == EHR_RECOILING ||
        (p->state == EHR_CASTING && !p->air_attack)) {
        unsigned link = chain_input(p);
        /* A held direction can open a branch without a fresh button
         * edge, as in Jo's 61d7 into 6236. Keep any queued attack. */
        if (!link && !p->chain && dir >= 0) {
            unsigned keys[2];
            unsigned n = direction_keys(d,p,dir,keys);
            link = ehr_action_choose(&p->action,p->tick,keys,n);
        }
        if (link) return start_link(d,i,link);
        /* A timed stance return can come after the last attack link.
         * Han's six-hit string ends in a crouch with its own branches. */
        if (p->state == EHR_RECOILING && p->action.kind == 44 && !p->chain) {
            unsigned next = ehr_action_follow(&p->action,p->tick,0x1a);
            if (next) return weapon_move(d,i,next);
        }
    }
    /* US EZ00 0x8003b4a8. A fresh strike before takeoff replaces
     * jump startup. The takeoff frame itself uses the airborne table. */
    if (p->state == EHR_JUMPING && p->action.air &&
        p->tick+1 < p->action.air[1] && (p->pressed&(EHR_HIGH|EHR_LOW))) {
        unsigned slot_id = p->pressed&EHR_LOW ? EHR_JUMP_KICK : EHR_JUMP_PUNCH;
        unsigned move = form_slot(d,p,slot_id);
        if (move) {
            /* US EZ00.EXE 0x800277c8 reads the first eligible pose
             * from the requested move. Too-early presses expire. */
            ehr_action target;
            if (!ehr_action_load(d->tables,&p->actions,&d->common,move,&target)) return 0;
            p->buffered = p->buffer_time = 0;
            if (p->tick+1 < target.jump_start) return 1;
            d->event[i] = EHR_SWING;
            return start_move(d,p,move);
        }
    }
    if (p->state == EHR_JUMPING && p->tick == 7 && jump_held(p) && (!p->tap_jump || p->charge == 6) &&
        id == form_slot(d,p,EHR_JUMP) && form_slot(d,p,EHR_LONG_JUMP))
        return load(d,p,form_slot(d,p,EHR_LONG_JUMP),EHR_JUMPING);
    if (p->state == EHR_JUMPING && p->action.air) {
        const uint8_t *key = p->action.air;
        /* Retain a landing attack through the remainder of the jump.
         * An airborne strike changes clips but keeps the live velocity. */
        if (p->buffered && (p->tick < key[3] || (p->buffered&(EHR_HIGH|EHR_LOW)))) {
            unsigned move = 0;
            /* US 0x8003b7b8 and 0x8003b800. Predict time to the
             * landing plane before selecting the aerial clip. */
            int target = p->last_ground + ehr_s16(ehr_u16(key+4));
            int remaining = landing_time(d,p,target);
            if ((p->buffered & EHR_HIGH) && remaining >= 8) {
                unsigned tier = remaining >= 41 ? 0 : remaining >= 26 ? 1 : remaining >= 17 ? 2 : 3;
                move = form_slot(d,p,EHR_AIR_PUNCH+tier);
            }
            if ((p->buffered & EHR_POWER) && p->meter >= p->cost) {
                unsigned power = remaining < 18 ? 0 : form_slot(d,p,EHR_AIR_POWER + (remaining < 25));
                ehr_action action;
                if (power && ehr_action_load(d->tables,&p->actions,&d->common,power,&action) &&
                    action.air && !action.air[1] && (!action.slow || animal)) move = power;
            }
            if (move && p->tick >= key[1]) {
                p->buffered = p->buffer_time = 0;
                d->event[i] = EHR_SWING;
                if (!load(d,p,move,EHR_STRIKING)) return 0;
                p->air_attack = 1;
                if (!p->action.damage) p->state = EHR_CASTING;
                return 1;
            }
            /* A fighter without the requested aerial attack can keep
             * the full grab chord for landing. */
            if (!move && (p->buffered & EHR_THROW_INPUT) == EHR_THROW_INPUT)
                p->landing_move = form_slot(d,p,EHR_GRAB);
            else if (p->buffered & EHR_LOW) p->landing_move = form_slot(d,p,EHR_KICK+1);
            else if (!move && (p->buffered & EHR_HIGH)) p->landing_move = form_slot(d,p,EHR_PUNCH);
        }
        if (p->landing_move && p->tick >= key[3]) {
            p->buffered = p->buffer_time = 0;
            d->event[i] = EHR_SWING;
            return face_move(d,p,p->landing_move);
        }
    }
    /* US EZ00 0x80028718 returns directional control eight ticks
     * after the landing marker even if the recovery clip is longer. */
    if (p->state == EHR_JUMPING && !animal && dir >= 0) {
        if (p->action.air && p->tick >= p->action.air[3]+8u)
            done = 1;
    }
    if (p->state == EHR_DEFLECTING && p->stun >= p->action.clip.ticks &&
        p->tick+2 >= p->action.clip.ticks && id != slot(p,EHR_GUARD_HOLD)) {
        p->stun -= p->tick;
        return load(d,p,slot(p,EHR_GUARD_HOLD),EHR_DEFLECTING);
    }
    /* A held low guard can start ducking on the first actionable tick
     * of a standing deflection, before the recoil clip finishes. */
    if (p->state == EHR_DEFLECTING && p->tick > p->stun && (p->input&EHR_GUARD) &&
        !p->buffered && !(p->action.commands.data[0]&8))
        return load(d,p,slot(p,EHR_FAR_BLOCK),EHR_BLOCKING);
    if (p->state == EHR_DEFLECTING && p->stun < 8 && p->tick > p->stun && !p->buffered)
        return load(d,p,p->stance,EHR_STANDING);
    if (p->state == EHR_WALKING && (p->input&EHR_GUARD) && !p->buffered && guard_tap(p))
        return load(d,p,slot(p,EHR_GUARD_STEP+p->walk_way),EHR_SIDESTEPPING);
    /* Doza can finish a low dash after releasing the direction.
     * Releasing Guard as well takes him straight into the rise. */
    if (p->state == EHR_WALKING && (p->action.commands.data[0]&8) && dir < 0 && !p->buffered) {
        if (!(p->input&EHR_GUARD)) return load(d,p,slot(p,EHR_RISE),EHR_RECOVERING);
        if (!done) return 1;
        return load(d,p,slot(p,EHR_CROUCH),EHR_BLOCKING);
    }
    if (active && dir >= 0 && !(p->input&EHR_GUARD) && !p->buffered) {
        unsigned reverse = reverse_run(p,dir);
        if (reverse) {
            p->direction = dir;
            p->run_yaw = (dir+2048)&4095;
            return load(d,p,reverse,EHR_RUNNING);
        }
    }
    /* Guard stops the run before starting a walk if the opening
     * turn is still locked by option c0. */
    if (p->state == EHR_RUNNING && (p->input&EHR_GUARD) && !p->buffered &&
        p->action.stop_tick > p->tick) {
        if (p->tick+1 < p->action.stop_tick) return 1;
        return brake(d,p);
    }
    if ((p->input&EHR_GUARD) && dir >= 0 && !p->buffered && active &&
        (p->state == EHR_STANDING || p->state == EHR_RUNNING ||
         p->state == EHR_BLOCKING || p->state == EHR_WALKING || p->state == EHR_BRAKING))
        return walk(d,p,dir,done);
    if ((p->state == EHR_BLOCKING || (p->state == EHR_DEFLECTING &&
         (p->action.commands.data[0]&8) && p->tick > p->stun)) && !done) {
        /* US 0x8002ce48 advances three extra frames while ducking
         * under an imminent high attack or standing grab. */
        const ehr_combatant *q = &d->player[1-i];
        if (q->state == EHR_STRIKING && !q->action.level && q->action.id != slot(q,EHR_LOW_GRAB) &&
            q->tick+1 < q->action.finish && q->tick+8 > q->action.start &&
            d->stance_distance < 2048) {
            p->tick += 3;
            if (p->tick >= p->action.clip.ticks) p->tick = p->action.clip.ticks-1;
        }
    }
    if (p->state == EHR_BLOCKING) {
        if ((p->buffered & EHR_LEAP) && active) return start_jump(d,p,dir);
        if ((p->buffered & (EHR_HIGH|EHR_LOW)) && active) {
            if (animal && !(p->buffered&EHR_GUARD))
                return ground_attack(d,i,p->buffered,dir,0,0,2);
            unsigned move = slot(p,p->buffered & EHR_LOW ? EHR_CROUCH_KICK : EHR_CROUCH_PUNCH);
            if (move) return guard_strike(d,i,move);
        }
        if (!done) {
            if (id == slot(p,EHR_BLOCK) || id == slot(p,EHR_FAR_BLOCK)) {
                if (p->input&EHR_GUARD) return 1;
                /* US EZ00 0x80027374. Reverse at the same fraction of
                 * the rise, even when its length differs from the duck. */
                unsigned progress = p->tick, length = p->action.clip.ticks;
                if (!load(d,p,slot(p,in_reach(d,i) ? EHR_STAND_UP : EHR_RISE),EHR_RECOVERING))
                    return 0;
                unsigned ticks = p->action.clip.ticks;
                unsigned played = ticks*progress/length;
                p->tick = p->entry_tick = ticks - (played ? played : 1);
                return ehr_motion_sample(&p->action.clip,p->tick,&p->action.first);
            }
        }
        if (p->input&EHR_GUARD) {
            if (id != slot(p,EHR_CROUCH) && id != slot(p,EHR_FAR_CROUCH)) {
                unsigned crouch = in_reach(d,i) ? EHR_CROUCH : EHR_FAR_CROUCH;
                return load(d,p,slot(p,crouch),EHR_BLOCKING);
            }
            if (done) {
                unsigned crouch = slot(p,in_reach(d,i) ? EHR_CROUCH : EHR_FAR_CROUCH);
                if (id != crouch) return load(d,p,crouch,EHR_BLOCKING);
                p->tick = 0;
                p->transition.duration = 1;
            }
            return 1;
        }
        return load(d,p,slot(p,in_reach(d,i) ? EHR_STAND_UP : EHR_RISE),EHR_RECOVERING);
    }
    if (p->state == EHR_RECOVERING && !p->buffered && dir < 0) {
        if (!done) return 1;
        return load(d,p,in_reach(d,i) ? p->ready : p->stance,EHR_STANDING);
    }
    if (p->state == EHR_DEFLECTING && (p->action.commands.data[0]&8) &&
        p->tick > p->stun && !(p->input&EHR_GUARD))
        return load(d,p,slot(p,in_reach(d,i) ? EHR_STAND_UP : EHR_RISE),EHR_RECOVERING);
    if (p->state == EHR_DEFLECTING && (p->action.commands.data[0]&8) &&
        done && (p->input&EHR_GUARD))
        return load(d,p,slot(p,EHR_CROUCH),EHR_BLOCKING);
    if (p->state == EHR_REELING && id == slot(p,EHR_HURT_HOLD)) {
        if (p->tick > p->stun) return load(d,p,p->stance,EHR_STANDING);
        if (done) p->tick = 0;
        return 1;
    }
    if (p->state == EHR_REELING && !(p->action.commands.data[0]&8) && !animal &&
        p->action.release && p->stun+1 >= p->action.release && p->tick+1 >= p->action.release) {
        p->stun -= p->tick;
        return load(d,p,slot(p,EHR_HURT_HOLD),EHR_REELING);
    }
    if (p->state == EHR_REELING && p->action.commands.data[0] == 0x29 &&
        (p->action.commands.data[3]&2) && p->tick+1 >= p->action.release) {
        unsigned time = p->action.release;
        p->stun = p->stun+2 > time ? p->stun+2-time : 1;
        return load(d,p,0x4fe2,EHR_REELING);
    }
    if (p->state == EHR_REELING && p->tick > p->stun && (p->input&EHR_GUARD))
        return load(d,p,slot(p,p->action.commands.data[0]&8 ? EHR_FAR_CROUCH : EHR_FAR_BLOCK),
                    EHR_BLOCKING);
    if (p->state == EHR_RECOILING && p->action.kind == 45 && !p->buffered &&
        (done || p->tick >= p->action.release)) {
        p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
        return load(d,p,slot(p,EHR_RISE),EHR_RECOVERING);
    }
    if ((p->state == EHR_REELING && p->action.commands.data[0] == 0x29 &&
         !(p->action.commands.data[3]&2) && p->tick > p->stun && !p->buffered && dir < 0) ||
        (id == 0x4fe2 && p->tick >= p->stun) ||
        (p->state == EHR_STRIKING && (p->action.commands.data[0]&8) &&
         p->action.recovery && p->tick >= p->action.recovery && !p->buffered && dir < 0)) {
        p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
        return load(d,p,slot(p,EHR_RISE),EHR_RECOVERING);
    }
    if (p->state == EHR_TURNING) {
        if (animal) {
            if (p->tick+2 < p->action.clip.ticks) return 1;
            p->actor.yaw = (p->actor.yaw + 2048)&4095;
            return p->input&EHR_GUARD ? load(d,p,slot(p,EHR_BLOCK),EHR_BLOCKING) :
                                        load(d,p,p->stance,EHR_STANDING);
        }
        ehr_bytes turn = p->action.commands;
        if (turn.length < 16 || turn.data[12] != 0x39 || !turn.data[13]) return 0;
        if (p->tick < turn.data[13] && !done) return 1;
        p->actor.yaw = (p->actor.yaw + p->targets.rotation[1]) & 4095;
        return start_move(d,p,p->recover);
    }
    if (p->state == EHR_RUNNING) {
        if (dir >= 0 && active && double_tap(p)) return tap_jump(d,p,dir);
        int cycling = id == slot(p,EHR_RUN) || id == slot(p,EHR_RUN+1);
        if (!(p->buffered || (p->input&EHR_GUARD))) {
            if (animal && dir < 0) return load(d,p,p->stance,EHR_STANDING);
            if (cycling && dir < 0) {
                if (!done) return 1;
                p->direction = p->actor.yaw;
                if (p->action.commands.length < 32) return 0;
                return load(d,p,ehr_u16(p->action.commands.data+30),EHR_BRAKING);
            }
            /* Option c0 gates the opening turn. A renewed direction
             * steers this clip until it can actually enter a brake.
             * Only a fresh press after a neutral stride restarts a run. */
            int locked = !cycling && p->tick+1 < p->action.stop_tick;
            if (dir >= 0 && (!p->restart || locked)) {
                if (!cycling && dir != p->direction)
                    p->run_yaw = (dir-p->action.exit_turn)&4095;
                p->direction = dir;
                if (!done) return 1;
                if (!cycling && !animal) p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
                return load(d,p,slot(p,EHR_RUN + (id == slot(p,EHR_RUN))),EHR_RUNNING);
            }
            if (locked) return 1;
            if (dir < 0 && p->action.immediate) {
                p->actor.yaw = p->direction;
                return load(d,p,p->stance,EHR_STANDING);
            }
            if (dir < 0) return brake(d,p);
        }
    } else if (p->state != EHR_STANDING && p->state != EHR_WALKING) {
        if (animal && p->state == EHR_STRIKING && p->tick == 1 &&
            abs(wrap(p->heading-p->actor.yaw)) >= 1536) {
            unsigned reverse = ehr_action_follow(&p->action,1,0x75);
            if (reverse) return load(d,p,reverse,EHR_STRIKING);
        }
        if (p->state == EHR_STRIKING) {
            unsigned link = ehr_action_follow(&p->action,p->tick,0x1a);
            /* US EZ00 0x80039150. A grounded opponent can turn an
             * ordinary attack into the fighter's downed follow-up. */
            const ehr_combatant *q = d->player+1-i;
            if (!link && (q->state == EHR_PRONE ||
                (q->state == EHR_FALLING && (q->grounded || q->action.id == DOWN))))
                link = ehr_action_follow(&p->action,p->tick,0x5f);
            if (!link && p->action.range_link && p->tick >= p->action.range_link[4] &&
                p->tick <= p->action.range_link[6]) {
                /* 0x80038e28 compares against the current horizontal gap. */
                int distance = fighter_distance(d);
                int threshold = (int)ehr_u32(p->action.range_link+8);
                if (p->action.range_link[1] == 0x3b ? distance < threshold : distance > threshold)
                    link = ehr_u16(p->action.range_link+2);
            }
            if (!link) {
                unsigned front = ((p->heading-facing_yaw(p)+3072)&2048) != 0;
                unsigned rise = ehr_action_follow(&p->action,p->tick,front ? 0x88 : 0x89);
                if (rise) return load(d,p,rise,EHR_GETTING_UP);
            }
            if (!link && id == slot(p,EHR_GRAB) && p->tick <= 5 && dir >= 0 &&
                abs(wrap(dir-p->actor.yaw)) >= 1536) link = slot(p,EHR_BACK_GRAB);
            if (!link && (p->input&EHR_HIGH) && !(p->pressed&EHR_HIGH)) {
                link = ehr_action_follow(&p->action,p->tick,0xb7);
                if (!link) link = ehr_action_follow(&p->action,p->tick,0x46);
            }
            if (!link && (p->input&EHR_LOW)) link = ehr_action_follow(&p->action,p->tick,0xb8);
            if (link) return start_move(d,p,link);
        }
        /* US EZ00 0x80039094, 0x8003c99c. Condition 54 asks for
         * Guard to be up, even if the initiating High is still down. */
        if (p->state == EHR_STRIKING && !(p->input&EHR_GUARD)) {
            unsigned link = ehr_action_follow(&p->action,p->tick+1,0x54);
            if (link) {
                if (!load(d,p,link,EHR_RECOILING)) return 0;
                if (p->action.damage) p->state = EHR_STRIKING;
                return 1;
            }
        }
        int recovered = p->state == EHR_RECOVERING ||
                        ((p->state == EHR_DEFLECTING || p->state == EHR_REELING) && p->tick > p->stun);
        if (p->state == EHR_STRIKING && p->action.recovery && p->tick >= p->action.recovery)
            recovered = 1;
        if ((p->state == EHR_RECOILING ||
             (p->state == EHR_CASTING && !p->air_attack && p->action.release && !yoyo_cast(id))) &&
            p->tick >= p->action.release) recovered = 1;
        if (!done && recovered && p->state == EHR_STRIKING &&
            (p->action.slow_turn_end || (p->action.face_after && p->tick >= p->action.face_after)) &&
            (p->buffered || dir >= 0 || (p->pressed&EHR_GUARD)))
            p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
        if (done && (p->state == EHR_STRIKING || p->state == EHR_REELING || p->state == EHR_DEFLECTING))
            p->actor.yaw = (p->actor.yaw+p->action.exit_turn)&4095;
        if (p->state == EHR_BRAKING && p->action.commands.length >= 8 &&
            (p->tick >= p->action.commands.data[7] ||
             (dir >= 0 && !(p->input&EHR_GUARD) && (id == STOP_FRONT || id == STOP_SIDE)))) recovered = 1;
        if (!done && !recovered) return 1;
        /* US EZ00.EXE 0x80033a24 and 0x8002d018. A stop never sets
         * the close guard mask, even on its last pose. While casting
         * an early Guard press also takes the far entry. */
        if ((p->state == EHR_BRAKING || (!done && p->state == EHR_CASTING)) &&
            !p->buffered && dir < 0 && (p->pressed&EHR_GUARD))
            return load(d,p,slot(p,EHR_FAR_BLOCK),EHR_BLOCKING);
        if (!done && !p->buffered && dir < 0 && !(p->pressed&EHR_GUARD)) return 1;
        if (done && !p->buffered && dir < 0 && !(p->input&EHR_GUARD))
            return load(d,p,p->stance,EHR_STANDING);
    }
    if (dir >= 0 && active && double_tap(p)) return tap_jump(d,p,dir);
    if (p->buffered && active) {
        /* US EZ00 0x800377f0. The rise command keeps the low attack bank
         * available until the fighter returns to their standing pose. */
        int low = (p->state == EHR_RECOVERING && !p->guard_cancel) ||
                  (p->state == EHR_RECOILING && p->action.kind == 45) ||
                  (p->state == EHR_STRIKING && (p->action.commands.data[0]&8));
        int running = p->state == EHR_RUNNING && dir >= 0;
        return ground_attack(d,i,p->buffered,dir,running,low,2);
    }
    if ((p->input&EHR_GUARD) && active) {
        if (animal && abs(wrap(p->heading-p->actor.yaw)) >= 1536)
            return load(d,p,slot(p,EHR_ABOUT_FACE),EHR_TURNING);
        /* US EZ00 0x80033bb0 and 0x8002d038. A neutral guard
         * faces a flank or rear opponent before crouching. */
        if (!animal && dir < 0) {
            int yaw = run_facing(p);
            int bearing = wrap(p->heading-yaw);
            unsigned side = ((unsigned)(bearing+512)>>10)&3;
            if (side) {
                unsigned turn = side == 2 ? (unsigned)(bearing < 0) : side == 1 ? 3 : 2;
                p->actor.yaw = yaw;
                return load(d,p,slot(p,EHR_GUARD_TURN+turn),EHR_DODGING);
            }
        }
        return load(d,p,slot(p,in_reach(d,i) ? EHR_BLOCK : EHR_FAR_BLOCK),EHR_BLOCKING);
    }
    if (dir >= 0 && active) return start_run(d,p,dir);
    if (p->state == EHR_WALKING) {
        p->origin = minus(p->origin,turn(0,71,p->direction));
        return load(d,p,in_reach(d,i) ? p->ready : p->stance,EHR_STANDING);
    }
    if (p->state != EHR_STANDING) return load(d,p,p->stance,EHR_STANDING);
    if (p->ready_delay && p->tick == 1) {
        p->ready_delay = 0;
        return 1;
    }
    if (p->ready != p->stance) {
        int ready = in_reach(d,i);
        if (id == p->ready && !ready &&
            (p->tick+1 == p->action.clip.ticks || (done && d->stance_distance >= 0xc00)))
            return load(d,p,p->stance,EHR_STANDING);
        if (d->elapsed && id != p->ready && ready)
            return load(d,p,p->ready,EHR_STANDING);
    }
    if (done) {
        p->tick = 0;
        p->transition.duration = 1;
    }
    return 1;
}

/* A clip can change planted feet, for example the second marker on a
 * crouched deflection. The remaining words are offsets and rotations. */
static unsigned plant_count(const ehr_clip *clip) {
    if (!(clip->flags&128)) return 0;
    unsigned tail = !!(clip->flags&32) + !!(clip->flags&64) + 3u*!!(clip->flags&8);
    return clip->auxiliary > tail ? clip->auxiliary-tail : 0;
}

static unsigned planted_foot(const ehr_clip *clip, unsigned tick) {
    unsigned foot = 0, count = plant_count(clip);
    for (unsigned i = 0; i < count; ++i) {
        unsigned mark = (uint16_t)clip->aux[i];
        if ((mark&255) <= tick) foot = mark>>8;
    }
    return foot;
}

static void align_origin(ehr_combatant *p) {
    int yaw = p->actor.yaw;
    const ehr_clip *clip = &p->action.clip;
    const int16_t *q = p->action.first.channel;
    ehr_vec v = minus(p->pelvis, turn(q[0], q[2], yaw));
    if (clip->auxiliary) {
        unsigned i = plant_count(clip);
        if ((clip->flags&64) && i < clip->auxiliary) v = plus(v,turn(clip->aux[i++],0,yaw));
        if ((clip->flags&32) && i < clip->auxiliary) v = plus(v,turn(0,clip->aux[i],yaw));
    }
    p->actor.origin = (ehr_vec){v.x,p->ground,v.z};
}

/* This path rounds down even for negative steps. */
static void settle_target(ehr_combatant *p, const ehr_targets *next, unsigned i, unsigned shift) {
    ehr_transition *tr = &p->transition;
    ehr_vec old = p->targets.point[i], diff = minus(old,next->point[i]);
    tr->step[i] = (ehr_vec){(int)ehr_down(diff.x,shift), (int)ehr_down(diff.y,shift),
                            (int)ehr_down(diff.z,shift)};
    tr->initial[i] = minus(old,tr->step[i]);
}

/* On landing the ankles settle independently. The foot angles already
 * describe the planted orientation. Do not roll them through the floor. */
static void settle(ehr_combatant *p, const ehr_targets *next) {
    ehr_transition *tr = &p->transition;
    /* US EZ00 0x8004ab00. Dampen the struck region in two ticks.
     * The rest of the targets approach the floor over the full blend. */
    unsigned joint = p->hit_joint;
    unsigned region = joint < 2 ? 0 : joint < 6 ? 1 : joint < 10 ? 2 : 3;
    for (unsigned i = 0; i < 6; ++i) {
        unsigned shift = (i < 3 ? i : 3) == region ? 1 : 4;
        settle_target(p,next,i,shift);
        tr->point_time[i] = (unsigned char)(1u<<shift);
    }
}

static int low_clinch(const ehr_duel *d) {
    const ehr_combatant *lead = &d->player[d->grapple.lead];
    return lead->action.id == slot(lead,EHR_LOW_CLINCH);
}

/* US EZ00 0x8002d214. A standing hit can lift the victim without a
 * knockdown. The first pose plays on the ground. Start the arc from
 * that pose's hips and resume the reaction at its landing key. */
static void stagger_lift(const ehr_duel *d, ehr_combatant *p) {
    const uint8_t *key = p->action.air;
    if (p->tick == key[1]) {
        int duration = (int)key[3] - key[1] + 1;
        int speed = duration*GRAVITY*(int)p->elevation/200;
        int height = p->pelvis.y - p->ground - ehr_s16(ehr_u16(key+4));
        if (speed) speed -= (int)((int64_t)height*64*GRAVITY/speed/2);
        int weight = (int)p->weight;
        speed = speed*80/(weight+(80-weight)*100/120);
        p->origin = p->pelvis;
        resistance(d,p,(ehr_vec){0},speed,GRAVITY*3/4);
    } else p->lift -= GRAVITY;
    int step = p->fraction + p->lift;
    p->fraction = step&63;
    int dy = (int)ehr_down(step,6);
    if (p->tick+1 >= key[3] ||
        (dy < 0 && p->origin.y+dy <= p->ground+ehr_s16(ehr_u16(key+4)))) {
        if (p->stun >= p->tick) p->stun += key[3]-1-p->tick;
        p->tick = key[3]-1;
        p->origin.y = p->ground;
    } else p->actor.absolute_y = 1;
    p->origin.y += dy;
}

static int pose(ehr_duel *d, ehr_combatant *p, const ehr_combatant *other,
                unsigned last, unsigned plant, int entering, int old_yaw, int was_low) {
    const ehr_action *a = &p->action;
    const ehr_rig *rig = &p->costume->rig;
    ehr_rig restart;
    if (rig->quadruped && d->subsequent && d->lead < 2) {
        /* 0x8006ae24, 0x80031954 and 0x80026244. The unscaled
         * skeleton lasts one pose. The model height lasts one more. */
        restart = *rig;
        if (!d->lead) memcpy(restart.bind,rig->unscaled,sizeof restart.bind);
        else restart.height = rig->model_height;
        rig = &restart;
    }
    ehr_sample sample;
    p->actor.absolute_y = 0;
    if (p->state == EHR_REELING && a->air && p->tick >= a->air[1] &&
        p->tick < a->air[3]) stagger_lift(d,p);
    /* 0x80044814 preserves hip height on a grounded reaction
     * interrupting take-off. Gravity resumes with the old fraction. */
    else if (p->state == EHR_REELING && !p->drop && p->origin.y > p->ground) {
        if (!p->tick) p->lift = 0;
        p->lift -= GRAVITY;
        int dy = p->fraction + p->lift;
        p->fraction = dy&63;
        if (!p->tick) p->origin.y = p->pelvis.y-a->first.channel[1];
        else p->origin.y += (int)ehr_down(dy,6);
    }
    if (p->drop && p->ground > p->landing) {
        int dy = p->fraction - (int)p->drop*GRAVITY;
        p->fraction = dy&63;
        int step = (int)ehr_down(dy,6);
        if (p->ground+step < p->landing) step = p->landing-p->ground;
        p->origin.y += step;
        p->ground += step;
    }
    ehr_vec sliding = {0};
    if (p->slide) {
        if (p->state == EHR_FALLING || (p->state == EHR_JUMPING && !p->tick)) p->slide = 0;
        else {
            ehr_vec old = p->origin;
            resistance(d,p,p->flight,0,ground_drag(p));
            drift(p);
            sliding = minus(p->origin,old);
            p->origin = old;
            if (!p->flight.x && !p->flight.z) p->slide = 0;
        }
    }
    if (p->state == EHR_DESCENDING && !descend(d,p)) return 0;
    if (p->air_attack && (p->tick || p->state == EHR_STRIKING) && p->action.air &&
        p->tick < p->action.air[3] &&
        (p->state == EHR_CASTING || (p->tick < p->action.finish && !p->contact &&
         /* US EZ00 0x80033c1c. An aerial strike stops following a
          * target that leaves the forward sector during a cross-up. */
         ((p->actor.yaw-p->heading+0x31c)&4095) < 0x638))) {
        p->actor.origin = p->origin;
        steer(p,p->heading,64);
        p->origin = p->actor.origin;
    }
    /* A KO disables the breakfall. The floor still slows the same
     * horizontal velocity over the remaining landing poses. */
    if (p->grounded && (p->flight.x || p->flight.z) &&
        (slides(a) || floor_slide(a) ||
         (p->state == EHR_PRONE && (a->id == DOWN || a->id == slot(p,EHR_FLOOR))))) {
        resistance(d,p,p->flight,0,(GRAVITY*12517) >> 16);
        drift(p);
    }
    if (p->state == EHR_FALLING && !airborne(d,p)) return 0;
    if (last != a->id) {
        entering = 1;
        /* US EZ00 0x80048098 and 0x800482b0. A new motion can start
         * partway in. Looping the same ID retains its original start. */
        p->plant = 0;
        p->motion_start = p->state == EHR_GETTING_UP && a->roll_start ? p->entry_tick : 0;
    }
    if (a->id == DJANGO_FALL && !p->grounded) p->actor.absolute_y = 1;
    if ((p->state == EHR_JUMPING || p->air_attack || jumping_strike(p)) && !leap(d,p,old_yaw)) return 0;
    if (!ehr_motion_sample(&a->clip, p->tick, &sample)) return 0;
    /* EZ00 0x800483e0 and 0x80032c70. A run interrupted during
     * its turn inherits the raw heading curve, before pose blending.
     * Table 0x800e189c selects the last channel of each layout. */
    if ((p->state == EHR_RUNNING || p->state == EHR_EVADING ||
         p->state == EHR_STRIKING) && a->face_from) {
        int turning = p->tick+1 >= a->face_from && (!a->face_after || p->tick+1 < a->face_after);
        p->turn_sample = turning ? sample.channel[62+3*(a->clip.flags&3)] : a->exit_turn;
    }
    int collapse = p->state == EHR_STUMBLING && p->response == EHR_FALLING && a->kind == 40;
    /* A lethal launch still blends toward the floor pose. For
     * example, 4f15 is still in the air when the blend begins. */
    if (!rig->quadruped && (collapse || (p->state == EHR_STUMBLING && floor_slide(a)) ||
                    (p->state == EHR_FALLING && (slides(a) || floor_slide(a)))) &&
        (floor_slide(a) || a->kind == 40 || a->kind == 41) &&
        !p->skip_recovery) {
        ehr_sample idle = p->floor[a->kind == 41];
        int yaw = floor_turn(p);
        if (yaw) for (unsigned n = 0; n < 18; n += 3) {
            ehr_vec v = turn(idle.channel[n],idle.channel[n+2],yaw);
            idle.channel[n] = ehr_s16(v.x);
            idle.channel[n+2] = ehr_s16(v.z);
        }
        ehr_sample raw = sample;
        unsigned blend = floor_slide(a) && a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        ehr_blend_recover(&a->last,&idle,a->clip.ticks-p->tick,blend-p->floor_delay,0,&sample);
        if (yaw) {
            memcpy(sample.channel+27,raw.channel+27,3*sizeof(int16_t));
            memcpy(sample.channel+33,raw.channel+33,3*sizeof(int16_t));
        }
    }
    p->actor.origin = p->origin;
    p->actor.aim = EHR_LOCKED;
    unsigned duration = 4, recovery = 0;
    int anchor = 0;
    switch (p->state) {
    case EHR_STANDING:
    case EHR_BEAST:
    case EHR_RETRACTING:
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        break;
    case EHR_STUNNED:
        duration = 16;
        p->actor.aim = EHR_FREE;
        break;
    case EHR_TETHERED:
        duration = 1;
        if (p->tick < a->release) p->actor.aim = EHR_FREE;
        recovery = 14;
        break;
    case EHR_BLOCKING:
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        break;
    case EHR_RECOVERING:
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        recovery = a->slow ? 0 : (a->clip.ticks+1)/2;
        if (recovery > 16) recovery = 16;
        recovery = recovery > p->entry_tick ? recovery-p->entry_tick : 0;
        break;
    case EHR_DESCENDING:
        duration = recovery = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        if (p->tick < a->commands.data[11] ||
            (p->tick < a->commands.data[6] && direction(p->input) < 0))
            p->actor.aim = EHR_FREE;
        break;
    case EHR_JUMPING:
        if (rig->quadruped) duration = recovery = 16;
        else recovery = 8;
        if (p->skip_recovery) recovery = 0;
        if ((rig->quadruped || (p->actor.transformed && a->id == beast_slot(d,EHR_JUMP))) ?
            p->tick < a->commands.data[6] : p->tick+4 < a->clip.ticks)
            p->actor.aim = EHR_FREE;
        break;
    case EHR_BEAST_MOVE:
        if (a->free_aim && p->tick >= a->free_aim && (!a->aim_lock || p->tick < a->aim_lock))
            p->actor.aim = EHR_FREE;
        if (!entering || !beast_run(d,a->id) || beast_run(d,last))
            steer(p,p->run_yaw-(p->tick ? a->entry_turn+a->exit_turn : 0),p->wall_ticks ? 32 : 80);
        if (entering) p->actor.yaw = (p->actor.yaw+a->entry_turn)&4095;
        /* US EZ00 0x6181 keeps its blend while the run advances by
         * 102 units per tick. Include the last stride on entry to braking. */
        if (beast_run(d,a->id)) {
            duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
            if (!entering) p->actor.origin = minus(p->actor.origin,turn(0,102,old_yaw));
        }
        break;
    case EHR_BEAST_STOP:
        if (entering) p->actor.yaw = (p->actor.yaw+a->entry_turn)&4095;
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        recovery = a->clip.ticks < 32 ? (a->clip.ticks+1)/2 : 16;
        break;
    case EHR_EVADING:
        if (!entering) steer(p,p->turn_yaw,64);
        if (p->tick < a->release) p->actor.aim = EHR_FREE;
        duration = recovery = 16;
        break;
    case EHR_SIDESTEPPING:
        steer(p,p->heading,32);
        duration = recovery = 16;
        break;
    case EHR_DODGING:
        steer(p,p->heading - (entering ? 0 : a->exit_turn),32);
        if (!rig->quadruped && a->free_aim && p->tick >= a->free_aim && (!a->aim_lock || p->tick < a->aim_lock))
            p->actor.aim = EHR_FREE;
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        break;
    case EHR_WALKING:
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        steer(p,p->heading,64);
        if (a->free_aim && p->tick >= a->free_aim && (!a->release || p->tick < a->release))
            p->actor.aim = EHR_FREE;
        if (entering && last == slot(p,EHR_START_RUN) && a->id == slot(p,EHR_WALK)) {
            align_origin(p);
            duration = 1;
        }
        break;
    case EHR_RUNNING:
        if (a->id == slot(p,EHR_RUN) || a->id == slot(p,EHR_RUN+1) || a->id == slot(p,EHR_WALK)) {
            int previous = p->actor.yaw;
            /* An opening turn finishes on the first stride. A straight
             * start can keep steering while it changes clips. */
            if (rig->quadruped && (p->input&EHR_GUARD)) {
                if (!(p->pressed&EHR_GUARD)) steer(p,p->direction,32);
            } else if (rig->quadruped || (direction(p->input) >= 0 &&
                       (!entering || last == slot(p,EHR_START_RUN) ||
                        last == slot(p,EHR_RUN) || last == slot(p,EHR_RUN+1))))
                steer(p,p->direction,p->wall_ticks ? 32 : 80);
            ehr_vec center = {p->pelvis.x,p->ground,p->pelvis.z};
            /* Subtract after the fixed-point rotation. Negating the stride
             * first loses one unit on each diagonal axis, every tick. */
            int speed = rig->quadruped && (p->input&EHR_GUARD) ? 40 : 102;
            if (rig->quadruped && entering && a->id == slot(p,EHR_WALK)) {
                align_origin(p);
                center = p->actor.origin;
            }
            /* US EZ00 0x80029a50. Releasing the stick preserves
             * the previous stride vector until the brake starts. */
            if (entering || direction(p->input) >= 0) p->run_yaw = previous;
            int way = p->run_yaw;
            if (rig->quadruped && (p->input&EHR_GUARD)) {
                way = p->direction;
                if (p->pressed&EHR_GUARD) speed = 0;
            }
            p->actor.origin = minus(center,turn(0,speed,way));
            duration = 1;
        } else {
            int walk = rig->quadruped && a->id == slot(p,EHR_START_WALK);
            if (walk) duration = 16;
            /* A reversal or Django's last dodge turn already spent
             * this tick steering. Resume on the next stride. */
            int turn = wrap(p->actor.yaw-old_yaw);
            int turned = entering && (abs(turn) == 2048 || (rig->quadruped && turn));
            if (!turned && (rig->quadruped || direction(p->input) >= 0))
                steer(p,entering || rig->quadruped ? p->direction : p->run_yaw,
                      walk || (rig->quadruped && (p->input&EHR_GUARD)) || p->wall_ticks ? 32 : 80);
            if (entering && a->immediate) p->actor.yaw = (p->actor.yaw+a->entry_turn)&4095;
        }
        break;
    case EHR_BRAKING:
        if (entering) p->actor.yaw = p->direction;
        duration = recovery = 10;
        if (a->id == 0x50ba || a->id == 0x50bb) {
            duration = a->id == 0x50ba ? 7 : 9;
            recovery = duration;
        }
        break;
    case EHR_TURNING:
        if (rig->quadruped) {
            steer(p,p->heading+(entering ? 0 : 2048),32);
            duration = recovery = a->clip.ticks/2;
            p->actor.aim = EHR_FREE;
            break;
        }
        duration = recovery = 10;
        p->actor.aim = EHR_FREE;
        if (!p->tick && a->clip.auxiliary >= 3)
            for (unsigned n=0; n<3; ++n)
                sample.channel[18+n] = ehr_s16(sample.channel[18+n] + a->clip.aux[n]);
        break;
    case EHR_CHARGING:
    case EHR_CASTING:
    case EHR_ARMED: {
        /* The last pose of a turn contributes its own yaw. Apply
         * the new action's tracking cap to the uncorrected heading. */
        int cap = p->state == EHR_ARMED ||
                  (a->slow && (p->state != EHR_CHARGING || a->track)) ? 32 : 64;
        if (entering && !rig->quadruped && last >= 0x51d3 && last <= 0x51d6)
            p->actor.yaw = (p->actor.yaw + limit(wrap(p->heading-p->turn_yaw),cap))&4095;
        else if (!p->actor.transformed && !(p->state == EHR_ARMED && p->costume->mesh.character == GODHAND) &&
            !p->air_attack &&
            (p->state != EHR_ARMED || (!a->slow && a->id != slot(p,EHR_MAX_CAST))) &&
            a->id != YOYO_END &&
            /* A sidestep carries charge but starts its own turn window. */
            (!a->lock || p->tick + (p->state == EHR_CHARGING ?
             p->loops * (a->loop_end-a->prepare) : 0) < a->lock))
            steer(p,p->heading+(p->tick ? a->exit_turn : 0),cap);
        if (p->tick < a->release && !(p->air_attack && p->loops)) p->actor.aim = EHR_FREE;
        if (a->clip.flags&128) anchor = 2;
        if (p->air_attack) {
            duration = 16;
            recovery = a->change && !a->revert ? 10 : 16;
            if (a->revert && p->skip_recovery) recovery = 0;
        }
        else if (a->id == YOYO_END) duration = recovery = 16;
        else if (p->state == EHR_ARMED) {
            duration = 16;
            if (a->id == slot(p,EHR_MAX_CAST) || p->costume->mesh.character == GODHAND)
                recovery = 16;
        }
        else if (p->state == EHR_CHARGING && !a->loop_end) recovery = 8;
        break;
    }
    case EHR_REVERTING:
        duration = 16;
        if (p->tick < a->release) p->actor.aim = EHR_FREE;
        break;
    case EHR_STRIKING:
        if (p->wake_power && a->change) {
            if (p->tick < a->release) steer(p,p->heading,64);
        } else if (diving(a)) {
            if (entering) steer(p,p->heading+a->exit_turn,64);
            else if (p->tick < (a->lock ? a->lock : a->air[3])) steer(p,p->heading,128);
        } else if (jumping_strike(p) && p->tick+1 >= a->air[1] && p->tick+1 <= a->air[3]) {
            /* US EZ00 0x80032980, 0x80032ac4. Takeoff still uses the
             * ground cap. In flight this path leaves the cap at zero.
             * The negative arc wraps to a full turn in the comparison. */
            int delta = wrap(p->heading-p->actor.yaw);
            if (!a->lock || p->tick < a->lock) {
                if (p->tick+1 == a->air[1]) delta = abs(delta) < 796 ? limit(delta,64) : 0;
                else if (delta > 0) delta = 0;
                p->actor.yaw = (p->actor.yaw+delta)&4095;
            }
        } else if (entering && rig->quadruped && a->exit_turn) steer(p,p->heading + a->exit_turn,32);
        else if (entering && !rig->quadruped && last >= 0x51d3 && last <= 0x51d6)
            p->actor.yaw = (p->actor.yaw + limit(wrap(p->heading-p->turn_yaw),64))&4095;
        /* Wall strikes begin facing the rope, then home back towards
         * the opponent. The exit turn also applies to knockback. */
        else if (a->slow_turn_end && a->exit_turn) {
            int target = p->heading+(entering ? 0 : a->exit_turn);
            int slow = p->tick < a->slow_turn_end;
            if (slow || (p->tick < a->lock && abs(wrap(target-p->actor.yaw)) < 796))
                steer(p,target,slow ? 32 : 64);
        }
        /* A pending catch (2) can still turn for its confirmation tick. */
        else if (!(p->air_attack && p->actor.absolute_y)) {
            int cycling = a->cycles && (p->tick >= a->prepare || p->loops);
            /* US EZ00 0x80033c0c, 0x800329b4. Bit 12 permits
             * tracking within 70 degrees. Timed A5/A6 bit 19 rushes
             * and 1c releases can turn past that limit. */
            int facing = ((unsigned)(facing_yaw(p)-p->heading+796)&4095) < 1592;
            int rush = a->pursue && p->tick >= a->pursue && (!a->lock || p->tick < a->lock);
            int active = a->lock ? p->tick < a->lock :
                         (p->contact != 1 || cycling) && p->tick < a->finish;
            if (a->track || rush || (active && (a->fire || facing))) {
                int slow = (rig->quadruped && a->track) || cycling;
                steer(p,p->heading,rush || reaching(p) ? 128 : slow ? 32 : 64);
            }
        }
        if (reaching(p)) duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        if (p->tick < a->recovery) p->actor.aim = EHR_FREE;
        if (a->clip.flags&128) anchor = 2;
        if (!a->change && !(a->commands.data[0]&8) && !p->skip_recovery)
            recovery = duration == 16 ? 16 : 8;
        break;
    case EHR_GRAPPLING:
        if (a->clip.flags&128) {
            unsigned foot = planted_foot(&a->clip,a->clip.ticks-1);
            if (foot == 1 || foot == 2) anchor = (int)foot;
        }
        if ((p != &d->player[d->grapple.lead] && !d->grapple.floor_catch && !d->grapple.side_strike) ||
            a->kind || !a->release || p->tick < a->release) p->actor.aim = EHR_FREE;
        if (p != &d->player[d->grapple.lead] && d->grapple.victim.toss &&
            p->tick+1 >= d->grapple.victim.toss[2] && !p->grounded) p->actor.absolute_y = 1;
        /* Only the initial standing clinch uses the short blend.
         * The follower can enter another kind-7 clip during a pivot. */
        duration = a->kind == 7 && other->action.id == slot(other,EHR_CLINCH) ?
                   4 : a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        if (!(a->kind >= 6 && a->kind <= 9) &&
            !(p == &d->player[d->grapple.lead] && d->grapple.attack.branch)) recovery = 16;
        /* A free fall has its own recovery. If the lead has already
         * let go, finish the victim's flight clip before blending. */
        if (p != &d->player[d->grapple.lead] &&
            (d->grapple.victim.launch || (d->grapple.victim.toss && other->state != EHR_GRAPPLING)))
            recovery = 0;
        if (p == &d->player[d->grapple.lead]) {
            if (!entering && p->tick <= 8) {
                ehr_vec delta = minus(other->origin,p->actor.origin);
                unsigned shift = p->tick < 8 ? 2 : 0;
                p->actor.origin.x += (int)ehr_down(delta.x,shift);
                p->actor.origin.z += (int)ehr_down(delta.z,shift);
            }
            if (entering) p->actor.yaw = (p->actor.yaw+a->entry_turn)&4095;
            steer(p,d->grapple.yaw,64);
        } else p->actor.yaw = d->grapple.yaw;
        break;
    case EHR_PRONE:
        p->actor.aim = EHR_FREE;
        duration = 16;
        if (entering) p->stun = 0;
        break;
    case EHR_GETTING_UP: {
        p->actor.aim = EHR_FREE;
        if (a->clip.flags&128) {
            unsigned foot = planted_foot(&a->clip,a->clip.ticks-1);
            if (foot == 1 || foot == 2) anchor = (int)foot;
        }
        duration = recovery = 16;
        if (p->breakfall) {
            if (a->pursue && p->tick >= a->pursue && p->tick < a->lock)
                steer(p,p->heading+a->entry_turn,128);
            if (p->tick >= a->release) p->actor.aim = EHR_LOCKED;
            duration = 1;
            break;
        }
        if (p->wake_power) {
            if (p->tick < a->release)
                steer(p,p->heading+(p->tick || a->entry_turn ? a->exit_turn : 0),64);
            else p->actor.aim = EHR_LOCKED;
            break;
        }
        if (a->slow && !a->damage) {
            duration = a->kind == 38 || a->commands.data[0] == 0x27 ? 16 : 4;
            if (a->lock && p->tick < a->lock) steer(p,p->heading,32);
            recovery = 0;
            break;
        }
        if (a->damage && a->slow_turn_end) {
            /* The roll supplies the entry angle. Timed option A6
             * removes the reduced turn cap during the next swing. */
            duration = 4;
            recovery = 8;
            if (p->tick && p->tick < a->finish)
                steer(p,p->heading+a->exit_turn,p->tick < a->slow_turn_end ? 32 : 64);
            break;
        }
        if (a->damage) {
            duration = 4;
            int speed = !p->tick || p->tick >= a->finish-1u ? 32 : p->tick >= a->lock ? 64 : 128;
            int bearing = p->heading+(p->tick ? a->exit_turn : 0);
            if (!rig->quadruped && (a->commands.data[0]&8) &&
                !(a->commands.data[3]&0x10) && a->lock) {
                /* A low sweep from the floor stance keeps tracking
                 * through contact until its explicit turn lock. */
                if (p->tick < a->lock) steer(p,bearing,128);
            } else if (!rig->quadruped && !(a->commands.data[3]&0x10)) {
                if (!p->contact && p->tick < a->finish &&
                    abs(wrap(bearing-p->actor.yaw)) < 1024)
                    steer(p,bearing,64);
            } else if (!rig->quadruped || (!p->contact && p->tick < a->finish-1u))
                steer(p,bearing,speed);
            if (p->tick >= a->release) p->actor.aim = EHR_LOCKED;
            recovery = a->commands.data[0]&8 ? 0 : 8;
            break;
        }
        if (a->turn_after) {
            if (p->tick >= a->turn_after) steer(p,p->heading+a->exit_turn,32);
            break;
        }
        /* Django shares both wake slots, with no reverse turn. */
        int reverse = a->id == slot(p,EHR_WAKE_BACK) ||
                      (p->tick && (a->id == slot(p,EHR_WAKE+1) || a->id == slot(p,EHR_WAKE_BACK+1)));
        steer(p,p->heading+(!rig->quadruped && reverse ? 2048 : 0),32);
        break;
    }
    case EHR_DEFLECTING:
        steer(p,p->heading-(entering ? 0 : a->exit_turn),32);
        if (p->tick < p->stun) p->actor.aim = EHR_FREE;
        if (a->id == slot(p,EHR_GUARD_HOLD)) {
            duration = 16;
            break;
        }
        if (p->align_hit && !p->tick) align_origin(p);
        duration = 1;
        recovery = (a->commands.data[0]&8) ? 0 : a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        if (a->clip.flags&128) {
            unsigned foot = planted_foot(&a->clip,a->clip.ticks-1);
            if (foot == 1 || foot == 2) anchor = (int)foot;
        }
        break;
    case EHR_RECOILING:
        if (a->track) steer(p,p->heading,64);
        if (p->tick < a->release) p->actor.aim = EHR_FREE;
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        if (a->kind != 45) recovery = a->clip.ticks < 32 ? (a->clip.ticks+1)/2 : 16;
        break;
    case EHR_STUMBLING:
        p->actor.aim = EHR_FREE;
        if (!collapse && p->align_hit && !p->tick) align_origin(p);
        duration = collapse ? 16 : 1;
        recovery = collapse || floor_slide(a) ? 0 :
                   a->kind == 39 && a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        break;
    case EHR_REELING:
    case EHR_FALLING:
        p->actor.aim = EHR_FREE;
        if (a->id == BLAST && p->side_hit && p->tick < 4)
            p->actor.yaw = (p->actor.yaw+limit(wrap(p->heading-p->actor.yaw),256))&4095;
        if (a->id == 0x4fe2 || a->id == slot(p,EHR_HURT_HOLD)) {
            duration = recovery = 16;
            break;
        }
        duration = 1;
        if (p->state == EHR_FALLING && p->windup && !p->tick) align_origin(p);
        if (p->state == EHR_REELING && !p->tick && (p->align_hit ||
            ((a->clip.flags&96) == 96 && last != p->stance && last != p->ready) ||
            ((a->clip.flags&32) && (last == a->id ||
             (a->id == 0x4fb4 && last != slot(p,EHR_CROUCH) && last != slot(p,EHR_FAR_CROUCH) &&
              last != slot(p,EHR_BLOCK) && last != slot(p,EHR_FAR_BLOCK)))))) align_origin(p);
        if (a->id == BREAK_HOLD) duration = a->clip.ticks/2;
        else if (rig->quadruped) duration = p->state == EHR_FALLING ? 16 : 4;
        else if (a->id == DOWN || a->id == slot(p,EHR_FLOOR)) duration = 16;
        if (p->state == EHR_REELING && a->commands.data[0] != 0x29)
            recovery = a->clip.ticks < 32 ? (a->clip.ticks+1)/2 : 16;
        if (a->clip.flags&128) {
            unsigned foot = planted_foot(&a->clip,a->clip.ticks-1);
            if (foot == 1 || foot == 2) anchor = (int)foot;
        }
        break;
    default: break;
    }
    int keep = (last == p->stance || last == p->ready) && p->state == EHR_STANDING;
    if (p->state == EHR_BLOCKING &&
        (last == slot(p,EHR_BLOCK) || last == slot(p,EHR_FAR_BLOCK) ||
         last == slot(p,EHR_CROUCH) || last == slot(p,EHR_FAR_CROUCH) ||
         last == p->stance || last == p->ready)) keep = 1;
    if (p->from_walk && (p->state == EHR_BLOCKING || p->state == EHR_STANDING)) keep = 1;
    if (p->state == EHR_WALKING && !(a->commands.data[0]&8) && ((p->from_walk && last == a->id) || last == p->stance || last == p->ready ||
        last == slot(p,EHR_CROUCH) || last == slot(p,EHR_FAR_CROUCH) ||
        last == slot(p,EHR_BLOCK) || last == slot(p,EHR_FAR_BLOCK) || p->entry_tick)) keep = 1;
    if (rig->quadruped && last == slot(p,EHR_WALK) && p->state == EHR_BLOCKING) keep = 1;
    if (entering && !collapse && duration > 1 && a->id != DJANGO_FALL && !p->air_attack && p->state != EHR_DESCENDING &&
        (!keep || (rig->quadruped && p->state == EHR_STANDING)))
        align_origin(p);
    else p->actor.origin = plus(p->actor.origin,sliding);
    if (p->state == EHR_WALKING && !(a->commands.data[0]&8)) {
        /* Doza's dash carries the first walking stride. A braking
         * turn enters the same walk without that displacement. */
        int advance = slot(p,EHR_DASH) && last != STOP_FRONT && last != STOP_SIDE &&
                      (last != slot(p,EHR_START_RUN) || a->id == slot(p,EHR_WALK));
        if (p->tick || advance)
            p->actor.origin = minus(p->actor.origin,turn(0,71,p->direction));
    }
    if (entering && a->immediate && (p->state == EHR_RUNNING || p->state == EHR_STRIKING || p->state == EHR_RECOVERING ||
                                    p->state == EHR_RECOILING ||
                                    (p->state == EHR_GETTING_UP && a->turn_after))) duration = 1;
    if (!p->tick && (p->state != EHR_TURNING || rig->quadruped) &&
        (a->clip.flags&8) && a->clip.auxiliary >= 3)
        for (unsigned n = 0; n < 3; ++n)
            sample.channel[18+n] = ehr_s16(sample.channel[18+n] + a->clip.aux[a->clip.auxiliary-3+n]);
    /* The outgoing run's last stride uses its travel direction,
     * even for a quadruped still steering as it returns to idle. */
    if (entering && (a->id == 0x50ba || a->id == 0x50bb ||
                     (p->state == EHR_BEAST_MOVE && beast_run(d,a->id)) ||
                     (p->state == EHR_BEAST_STOP && beast_run(d,last)) ||
                     (rig->quadruped && (last == slot(p,EHR_RUN) ||
                      (last == slot(p,EHR_WALK) && p->state == EHR_STANDING)))))
        p->actor.origin = minus(p->actor.origin,rig->quadruped && p->guard_stride ?
                                turn(0,40,p->direction) : turn(0,102,
                                p->state == EHR_BEAST_MOVE && beast_run(d,last) ? old_yaw :
                                p->state == EHR_BEAST_MOVE || p->state == EHR_BEAST_STOP ?
                                p->actor.yaw : p->run_yaw));
    if (a->id == BOUNCE && p->low_bounce && p->grounded)
        ehr_blend_recover(&a->last,&p->floor[1],a->clip.ticks-p->tick,
                          a->clip.ticks-a->commands.data[2],0,&sample);
    if (recovery) {
        unsigned left = a->clip.ticks - p->tick;
        if (p->motion_start) recovery = recovery > p->motion_start ? recovery-p->motion_start : 0;
        if (p->air_attack && recovery == 16) recovery -= p->floor_delay;
        if (rig->quadruped) {
            if (p->state == EHR_REELING) recovery = 8;
            const ehr_sample *target = p->state == EHR_GRAPPLING && d->grapple.victim.floor ?
                                       &p->floor[0] : &p->idle;
            ehr_sample raw = sample;
            ehr_recover_quadruped(&a->last,target,left,recovery,&sample);
            if (a->exit_turn && p->state == EHR_GETTING_UP) {
                memcpy(sample.channel+12,raw.channel+12,3*sizeof(int16_t));
                memcpy(sample.channel+18,raw.channel+18,3*sizeof(int16_t));
            }
        } else if ((p->state == EHR_TURNING || p->state == EHR_GRAPPLING ||
                    (p->state == EHR_BEAST_STOP && a->entry_turn) ||
                    ((p->state == EHR_REELING || p->state == EHR_DEFLECTING) && a->exit_turn) || diving(a) || p->state == EHR_STUMBLING || p->state == EHR_GETTING_UP) && left < recovery) {
            /* Recover the limbs around the pelvis in the exit frame. */
            const ehr_pairing *link = p == &d->player[d->grapple.lead] ?
                                      &d->grapple.attack : &d->grapple.victim;
            unsigned down = p->state == EHR_GRAPPLING ? link->floor : 0;
            int yaw = p->state == EHR_REELING || p->state == EHR_DEFLECTING ||
                      (p->state == EHR_GETTING_UP && (a->turn_after || a->damage || p->wake_power)) ? a->exit_turn :
                      p->state == EHR_STUMBLING ? a->last.channel[19] :
                      p->state == EHR_GRAPPLING ? link->turn :
                      p->state == EHR_BEAST_STOP ? a->entry_turn :
                      p->state == EHR_TURNING || abs(a->last.channel[19]) > 1024 ? 2048 : 0;
            ehr_sample idle = (p->state == EHR_STUMBLING || diving(a)) ? p->floor[1] :
                              down ? p->floor[down-EHR_FLOOR] : p->idle;
            ehr_vec origin = {idle.channel[0],0,idle.channel[2]};
            for (unsigned n = 0; n < 18; n += 3) {
                ehr_vec v = turn(idle.channel[n] - origin.x,idle.channel[n+2] - origin.z,yaw);
                idle.channel[n] = ehr_s16(v.x);
                idle.channel[n+2] = ehr_s16(v.z);
            }
            ehr_blend_recover(&a->last,&idle,left,recovery,anchor,&sample);
            if ((yaw || (p->state == EHR_GRAPPLING && link->entry)) && p->state != EHR_TURNING) {
                ehr_sample raw;
                if (!ehr_motion_sample(&a->clip,p->tick,&raw)) return 0;
                memcpy(sample.channel+27,raw.channel+27,3*sizeof(int16_t));
                memcpy(sample.channel+33,raw.channel+33,3*sizeof(int16_t));
            }
        } else if (p->state == EHR_STRIKING && (ehr_u16(a->commands.data)&0x4000)) {
            ehr_blend_recover(&a->last,&p->floor[0],left,recovery,anchor,&sample);
        } else if (p->air_attack && a->change && !a->revert) {
            ehr_action target;
            if (!ehr_action_load(d->tables,&p->actions,&d->common,BEAST_IDLE,&target)) return 0;
            ehr_blend_recover(&a->last,&target.first,left,recovery,anchor,&sample);
        } else ehr_blend_recover(&a->last,&p->idle,left,recovery,anchor,&sample);
    }
    if (p->actor.absolute_y ||
        (p->state == EHR_FALLING && a->id != DOWN && a->id != DJANGO_DOWN && !p->grounded && !p->windup)) {
        int y = sample.channel[1];
        for (unsigned j = 1; j < (rig->quadruped ? 3u : 18u); j += 3)
            sample.channel[j] = ehr_s16(sample.channel[j] - y);
    }
    if (p->state == EHR_GRAPPLING && p == &d->player[d->grapple.lead] &&
        d->grapple.attack.snap) duration = 1;
    ehr_targets q;
    if (!ehr_rig_targets(rig,&sample,&p->actor,&q)) return 0;
    if ((p->actor.absolute_y && (p->state == EHR_GRAPPLING || jumping_strike(p) || (p->air_attack && a->rebound) ||
        (p->air_attack && (a->fire || a->revert) && p->state == EHR_CASTING))) ||
        (p->state == EHR_FALLING && !p->grounded && !p->windup && !rig->quadruped &&
         a->id != DOWN && a->air)) {
        ehr_vec delta = minus(p->actor.origin,q.point[0]);
        delta.y = 0;
        for (unsigned j = 0; j < 6; ++j) q.point[j] = plus(q.point[j],delta);
    }
    if (entering) {
        /* The outgoing clip marks a planted ankle. Different stances
         * can occupy the same action slot without sharing this flag. */
        int foot = !rig->quadruped && duration > 1 && (plant == 1 || plant == 2)
                   ? (int)plant : -1;
        if (!ehr_blend_begin(&p->targets,&q,duration,foot,&p->transition)) return 0;
        if (rig->quadruped) {
            ehr_blend_hinges(&p->targets,&q,&p->transition);
            if (plant && plant <= 4 && p->state == EHR_STANDING) {
                static const unsigned paw[] = {12,20,48,49};
                ehr_vec offset = rig->paw[plant-1];
                ehr_vec to = plus(p->actor.origin,turn(offset.x,offset.z,p->actor.yaw));
                ehr_vec delta = minus(to,p->pose.bone[paw[plant-1]].origin);
                ehr_blend_paw(&p->targets,&q,delta,&p->actor,&p->transition);
            } else if (plant && p->state == EHR_BLOCKING) p->transition.initial[0] = p->targets.point[0];
        }
        if (foot < 0 && (p->state == EHR_GRAPPLING || p->state == EHR_PRONE)) {
            int lead = p == &d->player[d->grapple.lead];
            if (lead ? d->grapple.attack.floor : d->grapple.victim.floor) settle(p,&q);
        }
        if (foot < 0 && p->state == EHR_STRIKING && (ehr_u16(a->commands.data)&0x4000)) {
            p->transition.point_time[0] = 1;
            for (unsigned i = 1; i < 6; ++i) {
                settle_target(p,&q,i,2);
                p->transition.point_time[i] = 4;
            }
        }
        if (foot < 0 && p->state == EHR_GETTING_UP && a->kind == 38) settle(p,&q);
        if (a->id == DJANGO_HURT || a->id == DJANGO_FALL) {
            /* US EZ00.EXE 0x8004ab14..0x8004ab84. Django has one
             * position target. A hit below joint 2 quarters the shift,
             * so his hips move immediately on hurt and in two ticks
             * on a fall. His joint rotations keep their own timing. */
            unsigned shift = a->id == DJANGO_HURT ? 2 : 4;
            if (p->hit_joint < 2) shift >>= 2;
            settle_target(p,&q,0,shift);
            p->transition.point_time[0] = (unsigned char)(1u<<shift);
        }
        if (foot >= 0 && duration > 1) {
            p->actor.origin.x -= (int)duration*p->transition.step[0].x;
            p->actor.origin.z -= (int)duration*p->transition.step[0].z;
        }
    }
    if (entering && (collapse || (p->state == EHR_STRIKING && (ehr_u16(a->commands.data)&0x4000)) ||
        abs(p->actor.yaw - old_yaw) >= 911 ||
        was_low || last == slot(p,EHR_FLOOR) || last == slot(p,EHR_FLOOR+1) ||
        a->id == DOWN || a->id == DJANGO_FALL || p->state == EHR_PRONE ||
        (p->state == EHR_GETTING_UP && !a->slow_turn_end) ||
        (p->state == EHR_GRAPPLING && (p == &d->player[d->grapple.lead] ?
         d->grapple.attack.floor : d->grapple.victim.floor)))) {
        memset(p->transition.rotation+9,0,3*sizeof(int16_t));
        memset(p->transition.rotation+15,0,3*sizeof(int16_t));
    }
    if (entering && (collapse || a->id == DOWN || (p->state == EHR_PRONE && last == DJANGO_FALL) ||
        ((p->state == EHR_PRONE || p->state == EHR_FALLING) &&
         !(plant == 1 || plant == 2) && a->id == slot(p,EHR_FLOOR))))
        settle(p,&q);
    unsigned blend_tick = p->tick - p->entry_tick;
    if (a->change && p->tick >= a->change) {
        blend_tick -= a->change;
        if (!blend_tick) {
            p->actor.transformed = !a->revert && p->state != EHR_REVERTING && p->state != EHR_FALLING;
            if (!p->actor.transformed) {
                ehr_action base;
                if (!ehr_action_load(d->tables,&p->actions,&d->common,p->stance,&base)) return 0;
                p->idle = base.first;
            }
            if (!ehr_blend_begin(&p->targets,&q,duration,-1,&p->transition)) return 0;
            if (p->wake_power) {
                memset(p->transition.rotation+9,0,3*sizeof(int16_t));
                memset(p->transition.rotation+15,0,3*sizeof(int16_t));
            }
        }
    }
    ehr_transition_apply(&p->transition,blend_tick,&q);
    /* The short human stream omits the waist channels. The entry frame
     * keeps the preceding waist, then the bind orientation takes over. */
    if (!rig->quadruped && !(a->clip.flags&1)) {
        memcpy(q.rotation+42,p->targets.rotation+42,3*sizeof(int16_t));
        if (p->tick == p->entry_tick) memcpy(q.rotation+45,p->targets.rotation+45,6*sizeof(int16_t));
        else {
            memset(q.rotation+45,0,6*sizeof(int16_t));
            q.rotation[47] = -2048;
        }
    }
    if (rig->quadruped && p->tick == p->entry_tick) {
        for (unsigned i = 57; i < 62; ++i)
            q.rotation[i] = ehr_s16(p->targets.rotation[i] -
                (entering && duration > 1 ? p->transition.rotation[i] : 0));
    }
    p->targets = q;
    int blending = p->tick - p->entry_tick + 1 < p->transition.duration;
    if (!ehr_rig_face(&d->volumes,rig,&q,&other->pose,&p->tracking,blending,ehr_focus_eye(&d->framing),&p->actor))
        return 0;
    ehr_actor actor = p->actor;
    ehr_grapple *g = &d->grapple;
    int lead = p == &d->player[g->lead];
    if (p->state == EHR_GRAPPLING) {
        /* US EZ00 0x80047d14. In the reverse lift (commands 11/12)
         * the victim's pelvis drives the attacker during the handoff. */
        unsigned time = p->tick+1;
        int height = q.point[0].y - p->ground, offset = 0;
        if (!lead && g->victim.toss && time == g->victim.hit) actor.absolute_y = 1;
        if (!lead && !g->side_strike &&
            ((!g->floor_catch && other->action.kind) || a->kind == 15) &&
            time < g->victim.hit && !p->actor.absolute_y) {
            if (g->victim.lift) {
                actor.absolute_y = time >= g->victim.lift;
            } else {
                offset = g->lift;
                if (height > 1024 && offset > 0)
                    offset += (int)ehr_down((height-1024)*((int)other->costume->rig.height-214),8);
                actor.absolute_y = 1;
            }
        } else if (lead && time <= g->attack.lift) {
            offset = other->pose.bone[2].origin.y - other->targets.point[0].y;
            if (time < 16) {
                int scale = (int)rig->height;
                scale += (int)ehr_down(256-scale,4)*(int)time;
                offset = (int)ehr_down(offset,4)*(int)time +
                         (int)ehr_down(height*scale,8)-height;
            }
            if (height > 880)
                offset -= (int)ehr_down((height-880)*(256-(int)other->costume->rig.height),8);
            actor.absolute_y = 1;
        }
        /* US EZ00 0x80047df0, 0x80047f44. A low body follows
         * a downward shift at the hip while the limb targets stay put. */
        unsigned points = offset < 0 && height < (lead ? 869 : 1024) ? 1 : 6;
        for (unsigned i = 0; i < points; ++i) q.point[i].y += offset;
    }
    int side_grip = p->state == EHR_GRAPPLING && g->hold &&
                    (d->player[g->lead].action.kind == 6 || d->player[g->lead].action.kind == 8 ||
                     g->release_grip);
    actor.neck_hold = side_grip && !lead && g->hold == EHR_NECK_HOLD &&
                      (!g->release_grip || !p->tick);
    if (!ehr_rig_track(rig,&q,&actor,&p->tracking,&p->pose)) return 0;
    if (p->costume->mesh.character == 3) {
        /* US EZ00 0x80011630 maps these six moves to the auxiliary bank. */
        static const unsigned moves[] = {0x570f,0x5719,0x5716,0x575f,0x5763,0x5765};
        for (unsigned i = 0; i < 6; ++i) {
            if (a->id != moves[i]) continue;
            int16_t angles[3];
            if (!ehr_staff_angles(d->staff,i,p->tick,angles)) return 0;
            ehr_rig_staff(&p->pose,p->actor.yaw,angles);
            break;
        }
    }
    if (a->id == BREAK_HOLD) {
        ehr_rig_clinch(rig,&p->targets,&actor,&other->costume->rig,&other->pose,0,
                       p->tick,1,&g->hands[0][1],&p->pose);
    } else if (p->state == EHR_GRAPPLING) {
        const ehr_combatant *attacker = &d->player[g->lead];
        int clinch = attacker->action.id == slot(attacker,EHR_CLINCH) || low_clinch(d);
        int hold = !g->special && d->player[g->lead].action.kind == 8;
        if (!lead && g->special && a->kind == 7) clinch = 1;
        int release = g->release_grip || (g->special && a->kind == 9);
        /* When the throw is itself a catch, the receiver keeps the
         * original wrist target until its own follow-up clip starts. */
        if (!lead && g->release_grip && attacker->action.kind == 6 &&
            a->kind == 7 && a->id == g->attack.partner) {
            hold = 1;
            release = 0;
        }
        if (side_grip)
            ehr_rig_side_grip(rig,&p->targets,&actor,&other->costume->rig,&other->pose,lead,
                              g->hold,hold ? 4 : p->tick,release,g->hands[lead],&p->pose);
        else if (!lead && g->floor_catch && a->kind != 15)
            ehr_rig_floor_grip(rig,&p->targets,&actor,&other->pose,
                               a->kind == 7 && !p->tick,&g->hands[0][0],&p->pose);
        else if (!g->floor_catch && (clinch || hold || release))
            ehr_rig_clinch(rig,&p->targets,&actor,&other->costume->rig,&other->pose,lead,
                           hold ? 4 : p->tick,release,&g->hands[0][1],&p->pose);
    }
    /* Crouching actions can drive a foot below the ring. Lift all the
     * solved joints together without feeding the correction back into the
     * authored targets or the aiming calculation (US EZ00 0x80048b4c). */
    if (!rig->quadruped && p->state != EHR_FALLING && p->state != EHR_TETHERED &&
        p->state != EHR_ARMED && p->state != EHR_SIDESTEPPING && a->kind != 44 &&
        (ehr_u32(a->commands.data)&0x10008) == 8) {
        int y = p->pose.bone[12].origin.y, other_y = p->pose.bone[20].origin.y;
        if (other_y < y) y = other_y;
        if (y < p->ground)
            for (unsigned i = 0; i < EHR_BONES; ++i)
                p->pose.bone[i].origin.y += p->ground-y;
    }
    return 1;
}

/* Command 16 marks a grounded slide on its second-byte tick, even
 * though the displacement is authored by the pose rather than flight. */
static int sliding_stumble(const ehr_combatant *p) {
    return p->state == EHR_STUMBLING && p->action.commands.length >= 2 &&
           p->action.commands.data[0] == 0x16 && p->tick+1 >= p->action.commands.data[1];
}

/* A charge transfers more of the separation to the moving fighter.
 * The same holds during the aiming part of an attack, before contact. */
static int mass(const ehr_combatant *p, const ehr_combatant *other) {
    /* US EZ00 0x8004e22c. The grounded weight also persists during
     * the short relaunch from the ropes. */
    if (p->grounded || p->state == EHR_PRONE || sliding_stumble(p) ||
        (p->state == EHR_FALLING && (p->action.kind == 38 || p->action.kind == 39)) ||
        (p->state == EHR_GETTING_UP && (p->breakfall || p->action.kind == 38 || (p->action.commands.data[3]&0x10)) &&
         (!p->action.lighten || p->tick+1 < p->action.lighten))) return (int)p->weight*32;
    int rush = other->state == EHR_RUNNING || other->state == EHR_WALKING || other->state == EHR_BRAKING ||
               other->state == EHR_BEAST_MOVE || other->state == EHR_BEAST_STOP;
    int aim = (other->state == EHR_STRIKING || other->state == EHR_GETTING_UP) &&
              !other->contact &&
              (!slot(other,EHR_CLINCH) || !reaching(other)) &&
              other->tick+1 < other->action.finish;
    return (int)p->weight * (rush || aim ? 16 : 1);
}

static int separate(ehr_duel *d) {
    ehr_combatant *a = d->player, *b = a+1;
    if (!ehr_collide(&d->volumes,&a->pose,&b->pose,&d->collision)) return 0;
    unsigned mask_a = ehr_action_ignore(&a->action,a->tick+1);
    unsigned mask_b = ehr_action_ignore(&b->action,b->tick+1);
    if (mask_a || mask_b) d->collision.overlap = ehr_contact_depth(&d->collision,mask_a,mask_b);
    int force = (d->collision.overlap - 40)*1433/1024;
    int gap = 512 - ehr_distance(a->pose.bone[2].origin,b->pose.bone[2].origin);
    if (force < gap) force = gap;
    if (force < 0) force = 0;
    if (a->state == EHR_GRAPPLING && b->state == EHR_GRAPPLING) {
        ehr_combatant *lead = &d->player[d->grapple.lead];
        if (lead->action.kind || !lead->action.release || lead->tick+1 < lead->action.release) force = 0;
    }
    int weights[2] = {mass(a,b),mass(b,a)};
    int total = weights[0] + weights[1];
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        /* A stopped pose keeps the origin it was drawn with. Repeated
         * pushes accumulate against that same origin during hitstop. */
        ehr_vec push = turn(0,force * weights[1-i]/total,p->heading);
        p->post = p->frozen ? plus(p->post,push) : push;
        p->origin = plus(p->actor.origin,p->post);
        p->pelvis = plus(p->pose.bone[2].origin,push);
    }
    return 1;
}

/* US EZ00.EXE 0x80033c34. Zero faces the defender head on. */
static unsigned grab_quadrant(const ehr_combatant *p, const ehr_combatant *other) {
    return ((unsigned)(p->heading-facing_yaw(other)+2560)>>10)&3;
}

static int touch(ehr_duel *d, const ehr_collision *before, unsigned i) {
    ehr_combatant *p = &d->player[i];
    ehr_combatant *q = &d->player[1-i];
    q->hit_joint = 0;
    const ehr_action *a = &p->action;
    if (d->grapple.next || d->player[1-i].state == EHR_GRAPPLING || !a->damage) return 0;
    if (q->state == EHR_BLOCKING && a->level == 0 && a->id != slot(p,EHR_LOW_GRAB) &&
        !(ehr_u16(a->commands.data)&0x400))
        return 0;
    /* US EZ00 0x800542a0 excludes the weapon on joint 17 for three
     * action banks. It can still push the fighters apart. */
    unsigned id = q->costume->mesh.character;
    uint32_t ignore = q->weapon && (id == LEE || id == SASUKE || id == CLOUD || id == ZACK)
                      ? 1u << 17 : 0;
    uint32_t mask = ehr_strike_mask(&d->volumes,before,&d->collision,i,a->group,ignore);
    /* US EZ00 0x800546a0 uses the highest joint for the landing pose, but
     * 0x8004eb14 checks the full set to decide if a grab can latch. */
    for (uint32_t bits = mask >> 1; bits; bits >>= 1) ++q->hit_joint;
    /* US EZ00 0x8004e68c checks bit 15 against both prone slots.
     * A low sweep can brush a body without starting a second launch. */
    if (a->skip_prone && (q->action.id == slot(q,EHR_FLOOR) ||
                          q->action.id == slot(q,EHR_FLOOR+1))) return 0;
    int grab = reaching(p);
    if (grab && (ehr_u16(q->action.commands.data)&0x200)) {
        /* US EZ00.EXE 0x8004e940. A frontal grab loses to a live
         * strike up to five ticks before its first active frame.
         * The command bit at +50 allows a catch on any joint and
         * at either height outside that window (0x8004e9f8). */
        unsigned frame = q->tick+1;
        if (!q->contact && frame < q->action.finish && frame+5 >= q->action.start &&
            !grab_quadrant(p,q)) return 0;
    } else if (grab) {
        /* US EZ00.EXE 0x8004e998. Guard entry immediately beats a
         * standing grab. During a rise use the bit sampled before
         * this tick's animation advance. */
        int low = q->was_crouched;
        if ((a->id == slot(p,EHR_LOW_GRAB)) != (q->state == EHR_BLOCKING || low)) return 0;
        mask &= low ? 0x8001bccfu : 0x8001bc47u;
    }
    /* 0x8004ec10, 0x80050070. A contact can still identify a limb
     * during protection, but neither a grab nor a hit can latch. */
    if (ehr_action_protected(&q->action,q->tick+1)) {
        if (mask && !grab) p->contact = 1;
        return 0;
    }
    return mask != 0;
}

/* US EZ00 0x8005138c. The two power coefficients scale flight time and
 * horizontal speed independently. Preserve signed truncation after yaw. */
static void launch_hit(ehr_combatant *q, int yaw, unsigned damage, unsigned elevation,
                       int distance) {
    int speed = ehr_sqrt_q6(2*damage*1638/q->weight) >> 4;
    int horizontal = product(speed,ehr_sine(853+1024));
    ehr_vec v = turn(0,horizontal,yaw);
    q->knockback = (ehr_vec){-v.x*distance/30,product(speed,ehr_sine(853)),
                             -v.z*distance/30};
    q->elevation = elevation;
    q->downward = 0;
    q->impulse_yaw = yaw;
    q->impact = 1;
    q->next = BLAST;
    q->response = EHR_FALLING;
}

static void impact(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i], *other = &d->player[1-i];
    int special = (ehr_u16(p->action.commands.data)&0x400) && slot(p,EHR_CATCH);
    /* US EZ00 0x8004ec78 rechecks the current hit mask. A glancing
     * touch arms the catch, but only a later contact can confirm it. */
    if (special && !p->contact && other->state != EHR_BLOCKING) {
        p->contact = 2;
        return;
    }
    /* 0x8004ebb4. The other fighter's live strike must resolve first. */
    if (special && other->state == EHR_STRIKING && !other->contact &&
        other->tick+1 < other->action.finish) return;
    int tackle = p->action.group == 20 && p->action.pierce && slot(p,EHR_TACKLE) &&
                 !p->costume->rig.quadruped;
    if (tackle || special || (reaching(p) && slot(p,EHR_CLINCH))) {
        if ((other->costume->rig.quadruped && !(special && slot(p,EHR_BEAST_CATCH))) ||
            other->state == EHR_FALLING ||
            /* 0x8004eb80. A Power catch can latch on the tick
             * after landing, before the jump clip has finished. */
            ((other->state == EHR_JUMPING || other->state == EHR_DESCENDING) &&
             (!special || other->was_airborne || other->actor.absolute_y)) ||
            (other->state == EHR_PRONE && !special) ||
            other->state == EHR_GETTING_UP || p->next || other->next) return;
        p->contact = 1;
        /* US EZ00 0x80033c34 and 0x800522b4. Try the fighter's direct
         * throw for this side and held strike, then the shared catch. */
        static const unsigned direct[] = {3,0,2,1};
        static const ehr_hold shared[] = {EHR_FRONT_HOLD,EHR_ELBOW_HOLD,EHR_REAR_HOLD,EHR_NECK_HOLD};
        unsigned quadrant = grab_quadrant(p,other);
        unsigned variant = p->input&EHR_LOW ? 8 : p->input&EHR_HIGH ? 4 : 0;
        unsigned grab = EHR_DIRECT_THROW + direct[quadrant] + variant;
        if (!slot(p,grab)) {
            grab = EHR_CLINCH + shared[quadrant];
            if (!quadrant && p->action.id == slot(p,EHR_LOW_GRAB)) grab = EHR_LOW_CLINCH;
        }
        if (special) {
            /* 0x80052598 uses a common paired throw against Django. */
            grab = other->costume->rig.quadruped ? EHR_BEAST_CATCH :
                   p->power_ticks >= EHR_MAX_POWER_TICKS ? EHR_MAX_CATCH : EHR_CATCH;
            /* US EZ00 0x800524c4..0x80052564. A grounded opponent
             * has a separate bank for each side of the knockdown. */
            if (!other->costume->rig.quadruped && other->state == EHR_PRONE) {
                /* 0x80033c34 and 0x80052504 use the attacker's
                 * heading relative to the victim, in four quadrants. */
                static const unsigned offset[] = {0,3,1,2};
                grab += (other->action.id == slot(other,EHR_FLOOR) ? 4 : 8) + offset[quadrant];
                if (!slot(p,grab)) return;
            }
        }
        if (tackle) {
            grab = EHR_TACKLE;
            other->impact = 1;
            other->impulse_yaw = p->actor.yaw;
            unsigned damage = p->action.damage;
            other->life = other->life > damage ? other->life-damage : 0;
            d->event[i] = other->life ? EHR_HIT : EHR_KO;
        }
        /* 0x8002ea18 and 0x8002a2c0. Reverse the victim's facing
         * first. The lead then turns towards that angle tick by tick. */
        ehr_hold hold = grab >= EHR_CLINCH && grab < EHR_CLINCH+4 ? shared[quadrant] : EHR_FRONT_HOLD;
        d->grapple = (ehr_grapple){.lead=i, .next=slot(p,grab), .hold=hold, .special=special || tackle,
                                   .floor_catch=special && other->state == EHR_PRONE,
                                   .yaw=(other->actor.yaw+2048)&4095};
        return;
    }
    int low = p->action.level == 2;
    int crouch = other->state == EHR_BLOCKING || other->action.id == PARRY_LOW ||
                 (other->state == EHR_DEFLECTING && (other->action.commands.data[0]&8));
    /* US EZ00 0x8004f9d8, 0x80032f9c. An expired guard window
     * starts a new string after the damage of this strike is scaled. */
    int renewed = other->state == EHR_REELING && other->guard_window &&
                  other->tick+other->guard_window > other->stun;
    int vulnerable = other->state == EHR_REELING && other->tick < other->stun && !renewed;
    int guard = low ? crouch :
                other->state == EHR_STANDING || other->state == EHR_WALKING ||
                (other->state == EHR_DEFLECTING && !crouch) ||
                (other->state == EHR_REELING && !vulnerable) || other->state == EHR_RECOVERING ||
                ((other->state == EHR_STRIKING || other->state == EHR_RECOILING) &&
                 other->action.release && other->tick >= other->action.release);
    p->contact = 1;
    other->impact = 1;
    int exiting = p->state == EHR_GETTING_UP ||
                  (p->state == EHR_STRIKING && p->action.slow_turn_end);
    unsigned impact_turn = exiting ? (unsigned)p->action.exit_turn : 0;
    other->impulse_yaw = (p->actor.yaw+p->action.impulse+impact_turn)&4095;
    /* US EZ00 0x80052ce8 reads +dac, the rendered facing, including
     * the root turn while the runner is changing direction. */
    int facing = facing_yaw(other);
    if (other->state == EHR_FALLING) facing = (facing+other->action.exit_turn)&4095;
    guard = guard && abs(wrap(facing - other->heading)) < 1024;
    int counter = other->state == EHR_STRIKING && other->tick < other->action.start;
    const ehr_action *a = &p->action;
    if (a->pierce || (blade(p) && a->response == 47)) guard = 0;
    if (!guard || p->action.id == slot(p,EHR_MAX_CAST)) {
        p->pause_delay = a->pause_delay;
        p->pause_length = a->pause_length;
    }
    unsigned damage = a->damage * (counter ? 5 : 4)/4;
    int air_hit = other->was_airborne && !other->costume->rig.quadruped;
    /* US EZ00 0x8004ff48. Juggles and grounded strings index
     * separate damage tables, both capped at the ninth entry. */
    unsigned hits = air_hit ? p->air_hits : p->combo_hits;
    unsigned rate = (air_hit ? 0xd4088 : 0xd40b0) + 2*(hits < 8 ? hits : 8);
    damage = damage * ehr_u16(d->data.data + (rate-EHR_EZ_DATA_OFFSET))/100;
    /* 0x80051a44 reads the linked recovery when contact changes
     * the attacker's motion, including on a deflection. */
    unsigned follow = guard ? (a->recoil ? a->recoil : a->on_contact) : a->on_hit;
    int delay = (int)a->recovery - (int)p->tick - 1;
    if (follow) {
        ehr_action linked;
        if (ehr_action_load(d->tables,&p->actions,&d->common,follow,&linked))
            delay = (int)linked.release;
    }
    delay = limit(delay,24);
    /* US EZ00 0x80050540 and 0x80051114. Delay includes the contact
     * tick. Restore tracking one tick before the next action can begin. */
    /* Counter impact (0x80050ac4) and life deductions (0x80050ae8)
     * use different scales. Stun is computed before the combo discount. */
    int force_damage = (int)a->damage * (counter ? 3 : 2)/2;
    int stun = 3*force_damage/8 + (guard ? 5 + delay/8 + a->guard_delay :
                                        8 + delay/4 + a->hit_delay);
    if (counter) {
        int more = 4 + force_damage/10 + a->counter_delay;
        if (more > 0) stun += limit(more,15);
    }
    /* 0x80051284 uses the base stun before applying option 25's
     * duration adjustment. A counter has its own window. */
    int window = (stun-a->hit_delay)/10;
    window = counter ? a->counter_window : window+(window >= 2)+a->hit_window;
    /* US EZ00 0x80051314. Option 2f supplies the final stun
     * duration, including the last tick of an authored reaction. */
    if (!guard && a->fixed_stun) stun = (int)a->fixed_stun;
    other->stun = stun > 0 ? (unsigned)stun-1 : 0;
    /* An attack selects a row for a normal hit or a counter. The victim's
     * stance, impulse quadrant and guard select one of the sixteen columns
     * (US EZ00 0x80052ce4). Direction is relative to the victim's facing. */
    unsigned row = counter ? a->counter : a->response;
    unsigned force = counter ? a->force_counter : a->force;
    int power_hit = !a->change && (a->id == slot(p,EHR_CAST) || a->id == slot(p,EHR_MAX_CAST)) &&
                    force && !other->costume->rig.quadruped;
    int down = other->state == EHR_FALLING && other->grounded;
    int ground_hit = (other->state == EHR_PRONE || down) &&
                     a->ground_response;
    /* US EZ00 0x80033c7c, 0x800508c0. A gap of 60 ticks starts a
     * new sequence. Only subsequent blows from behind add damage,
     * before the counter and combo adjustments. */
    if (!guard) {
        if (other->hit_interval >= 60) other->rear_damage = 0;
        else if ((p->heading-facing+3072)&2048) other->rear_damage += a->damage;
        other->hit_interval = 0;
    }
    /* US EZ00 0x80050d80..0x80050e14. A lethal strike or a
     * buildup of 40 damage selects the force row of option 20. */
    int lethal = !guard && damage >= other->life;
    int launcher = (!row || lethal || (!guard && other->rear_damage >= 40)) && force;
    if (launcher) row = force;
    int pounce = p->actor.transformed && a->id == beast_slot(d,EHR_PUNCH);
    if (pounce) guard = 0;
    if (power_hit) {
        if (!row) row = force;
        guard = 0;
    }
    /* US 0x80050ce8 and 0x80052bd8 select a separate floor reaction
     * from option 20. Its angle uses the body axis, before the exit turn. */
    if (ground_hit) {
        row = a->ground_response;
        facing = (other->actor.yaw+(down ? floor_turn(other) : 0))&4095;
        guard = 0;
    }
    unsigned side = ((unsigned)(other->impulse_yaw - facing + 2560) >> 10)&3;
    int ducking = other->was_crouched;
    if (ground_hit) ducking = down ? other->action.kind == 41 : other->action.id == DOWN;
    unsigned column = (ducking ? 8u : 0u) + side*2 + (unsigned)guard;
    /* 0x80052d3c remaps the reaction in Jo's second form. */
    if (other->actor.transformed) {
        row = d->data.data[0xd334c-EHR_EZ_DATA_OFFSET+2*row];
        power_hit = 0;
    }
    other->next = ehr_u16(d->responses + row*32 + column*2);
    /* US 0x80050ba0. An attack can replace the response by facing
     * quadrant before hit recovery (e.g. Inoba's charged High). */
    unsigned quadrant = ((unsigned)(other->heading-facing+512)>>10)&3;
    if (!guard && damage < other->life && a->reaction[quadrant] &&
        !other->actor.absolute_y && !other->costume->rig.quadruped) {
        other->next = a->reaction[quadrant];
        launcher = 0;
    }
    /* US 0x8005078c and 0x800514ec. A blocked diving strike adds
     * lift to the descent. A clean hit replaces the downward speed.
     * Both leave the incoming horizontal momentum in the sum. */
    if (p->air_attack && a->rebound && p->actor.absolute_y) {
        if (p->lift < 0) p->lift = guard ? p->lift + 0x2b80 : 0x1980;
        ehr_vec v = turn(0,40,p->actor.yaw);
        p->flight.x += v.x*64;
        p->flight.z += v.z*64;
    }
    other->response = guard ? EHR_DEFLECTING :
                      power_hit && !a->response ? EHR_STUMBLING : EHR_REELING;
    if (guard) {
        /* US EZ00 0x80052e44. A side reaction can name a mirrored
         * action when the attacker is on the other side. */
        if (((p->heading-facing+2048)&2048) && !other->costume->rig.quadruped) {
            ehr_action reaction;
            if (ehr_action_load(d->tables,&other->actions,&d->common,other->next,&reaction) &&
                reaction.mirror) other->next = reaction.mirror;
        }
        if ((a->recoil || a->on_contact) && !p->next) {
            p->next = a->recoil ? a->recoil : a->on_contact;
            p->response = EHR_RECOILING;
        }
        d->event[i] = EHR_DEFLECT;
        return;
    }
    other->elevation = a->stagger_height;
    other->guard_window = window > 0 ? (unsigned)window : 0;
    if (renewed) p->combo_hits = p->air_hits = 0;
    ++p->combo_hits;
    /* 0x80032ffc counts an air hit only during a flight motion.
     * Raised ankles alone qualify for air damage and reaction. */
    int flying = other->actor.absolute_y ||
                 (other->state == EHR_FALLING && !other->grounded);
    if (air_hit && flying) ++p->air_hits;
    other->life = damage < other->life ? other->life - damage : 0;
    if (a->on_hit && !p->next) {
        ehr_action linked;
        if (other->life && !air_hit && !other->costume->rig.quadruped &&
            ehr_action_load(d->tables,&p->actions,&d->common,a->on_hit,&linked) &&
            linked.kind == 24) {
            d->grapple = (ehr_grapple){.lead=i,.next=a->on_hit,.special=1,.carry_hit=1,
                                       .yaw=(other->actor.yaw+2048)&4095};
            d->event[i] = EHR_HIT;
            return;
        }
        p->next = a->on_hit;
        p->response = EHR_RECOILING;
    }
    if (ground_hit) {
        unsigned id = other->next;
        launch_hit(other,other->impulse_yaw,damage,a->ground_height,a->ground_distance);
        other->juggled = air_hit;
        other->next = id;
        other->side_hit = other->stun = 0;
    } else if (air_hit && other->life) {
        /* 0x800525f8. Air hits use a separate launch profile and
         * select the reaction by struck limb in the victim's bank. */
        unsigned joint = other->hit_joint;
        unsigned region = joint < 19 ? ehr_u16(d->data.data +
            (0xd40d0-EHR_EZ_DATA_OFFSET) + 2*joint) : 0;
        unsigned reaction = region == 1 ? EHR_AIR_LEGS :
                            region == 2 ? EHR_AIR_BODY : EHR_AIR_HIT;
        unsigned profile = a->profile;
        /* 0x80033c34, 0x800528cc. The rear hit flag compares the
         * attacker's bearing with the victim's rendered facing. */
        int reverse = ((unsigned)(p->heading-facing+512)&4095) < 1024;
        if ((profile&255) == 3) {
            reaction = reverse ? EHR_AIR_REVERSE :
                (profile&512) || force_damage >= 30 ? EHR_AIR_FLIP : EHR_AIR_FRONT;
        } else if ((profile&255) == 4)
            reaction = reverse ? EHR_AIR_FLIP : EHR_AIR_REVERSE;
        else if (reverse) reaction = region == 1 ? EHR_AIR_BODY : EHR_AIR_LEGS;
        launch_hit(other,other->impulse_yaw,damage,a->height[2],a->distance[2]);
        other->juggled = 1;
        other->stun = other->side_hit = 0;
        other->next = slot(other,reaction);
        if (flying) {
            other->knockback.x = (int)ehr_down(other->knockback.x,1);
            other->knockback.z = (int)ehr_down(other->knockback.z,1);
        }
    } else if (launcher && (!power_hit || lethal)) {
        unsigned id = other->next;
        launch_hit(other,other->impulse_yaw,damage,a->height[counter],a->distance[counter]);
        other->next = id;
        other->downward = !!(ehr_u16(d->data.data + (0xd334c-EHR_EZ_DATA_OFFSET) + 2*row)&0x4000);
        other->side_hit = 0;
    } else if (pounce && other->life && !other->costume->rig.quadruped) {
        launch_hit(other,other->impulse_yaw,damage,80,45);
    } else if (!other->life) {
        other->next = FALL;
        other->response = EHR_FALLING;
        other->elevation = 65;
        other->knockback = turn(0,other->weight > 80 ? -14 : -16,(other->impulse_yaw+512)&3072);
    }
    d->event[i] = other->life ? EHR_HIT : EHR_KO;
}

/* US 0x80032d44. The guard button starts the transition immediately,
 * but the projectile reaction changes halfway through the duck or rise.
 * The retail animation counter starts at one. */
static int crouched(const ehr_combatant *p) {
    unsigned id = p->action.id;
    int second_half = p->tick+1 >= p->action.clip.ticks/2;
    if (p->state == EHR_BLOCKING)
        return second_half || (id != slot(p,EHR_BLOCK) && id != slot(p,EHR_FAR_BLOCK));
    return p->state == EHR_RECOVERING && !second_half &&
           (id == slot(p,EHR_STAND_UP) || id == slot(p,EHR_RISE));
}

int ehr_duel_crouched(const ehr_combatant *p) {
    if (p->state == EHR_BLOCKING || p->state == EHR_RECOVERING) return crouched(p);
    return p->action.kind != 44 && (p->action.commands.data[0]&8);
}

static void blast(ehr_duel *d, unsigned i, int yaw, unsigned damage) {
    ehr_combatant *q = &d->player[1-i];
    int prone = q->state == EHR_PRONE && !q->costume->rig.quadruped;
    launch_hit(q,yaw,damage,prone ? 66 : 100,prone ? 60 : 90);
    /* US EZ00 0x80052bd8. Compute the direction relative to the
     * victim, using the projectile's travel angle at impact. */
    unsigned side = ((unsigned)(yaw - q->actor.yaw + 2560)>>10)&3;
    q->side_hit = !prone && (side & 1);
    unsigned row = prone ? 54 : 14;
    int low = prone ? q->action.id == DOWN : crouched(q);
    unsigned column = side*2 + (low ? 8 : 0);
    q->next = ehr_u16(d->responses + row*32 + column*2);
    if (q->state == EHR_FALLING && !q->grounded && !q->costume->rig.quadruped) {
        /* 0x800525f8 chooses an aerial reaction from the victim's bank.
         * Command 0d in an existing fall can override the next launch. */
        q->juggled = 1;
        q->next = slot(q,EHR_AIR_HIT);
        ehr_bytes c = flight_config(&q->action);
        if (c.length >= 16 && c.data[8] == 0x0d && ehr_u16(c.data+12))
            q->next = ehr_u16(c.data+12);
        q->knockback.x = (int)ehr_down(q->knockback.x,1);
        q->knockback.z = (int)ehr_down(q->knockback.z,1);
    }
    q->hit_joint = 0;
    q->life = damage >= q->life ? 0 : q->life - damage;
    d->event[i] = q->life ? EHR_HIT : EHR_KO;
}

/* Test the upper torso, pelvis and midpoint of the knees. A grazing
 * shot registers at closest approach, a direct hit on entry. */
static int shot_contact(ehr_vec at, int size, int previous[3], const ehr_combatant *q, int low) {
    unsigned joint = low ? 10 : 8;
    const ehr_joint *bone = q->pose.bone;
    ehr_vec legs = plus(bone[joint].origin,bone[joint+8].origin);
    ehr_vec target[3] = {bone[46].origin,bone[2].origin,
        {(int)ehr_down(legs.x,1),(int)ehr_down(legs.y,1),(int)ehr_down(legs.z,1)}};
    int radius = size + 307;
    int outer = radius*radius/1024;
    for (unsigned k = low ? 2 : 0; k < 3; ++k) {
        ehr_vec v = minus(target[k],at);
        int distance = (int)(((int64_t)v.x*v.x + (int64_t)v.y*v.y + (int64_t)v.z*v.z)/1024);
        if (distance < outer && (distance < 92 || distance > previous[k])) return 1;
        previous[k] = distance;
    }
    /* The second pass (0x8007fe58) reuses the upper distance slot for
     * the pelvis. This changes the closest-approach test on the next tick. */
    previous[0] = previous[1];
    return 0;
}

static int intersects(ehr_projectile *s, const ehr_combatant *q) {
    int star = s->source == YUFFIE || s->source == SASUKE;
    int low = s->aim == EHR_SHOT_LOW && star;
    if (star && !low && s->impacts && !s->velocity.x && !s->velocity.y && !s->velocity.z)
        return 0;
    return shot_contact(s->origin,s->radius,s->previous,q,low);
}

static ehr_vec emission(const ehr_combatant *p) {
    const ehr_joint *bone = p->pose.bone;
    switch (p->costume->mesh.character) {
    case HAN: return bone[16].origin;
    case DOZA: case SASUKE: case YUFFIE:
        return bone[p->action.emitter == 14 ? 38 : 44].origin;
    case DJANGO: {
        /* Undo the neck's display-axis permutation before moving the
         * emitter into world space. It follows head tracking. */
        int v[3];
        for (unsigned k = 0; k < 3; ++k) {
            const int16_t *r = bone[46].axes.row[k];
            v[k] = (int)ehr_down(608*r[1]-320*r[0],12);
        }
        return plus(bone[46].origin,(ehr_vec){v[0],v[1],v[2]});
    }
    default: return bone[44].origin;
    }
}

static ehr_vec trajectory(int yaw, int pitch, int speed) {
    ehr_vec v = turn(0,speed,yaw+2048);
    int scale = ehr_sine(pitch+1024);
    return (ehr_vec){product(v.x,scale),product(-ehr_sine(pitch),speed),product(v.z,scale)};
}

/* US EZ00 0x80070a10..0x80070d98. Tifa's second shot dives
 * along the floor. Django's pair fans out before homing back in.
 * On both, steering starts 40 ticks after the firing pose. */
static void twin(const ehr_duel *d, unsigned i, ehr_projectile *s) {
    int dog = s->source == DJANGO;
    int sign = s->index ? -1 : 1;
    s->origin = plus(s->origin,s->step);
    s->step = s->velocity = s->next;
    if (s->age == 1) {
        if (dog) s->yaw -= sign*455;
        else if (!s->index) {
            s->pitch = -341;
            s->speed /= 3;
        }
    }
    ehr_vec next = plus(s->origin,s->step);
    s->next = turn(0,s->speed,s->yaw+2048);
    s->next.y = product(ehr_sine(s->pitch),s->speed);
    unsigned k = s->age%5;
    ehr_vec diff = minus(s->track[k],next);
    s->track[k] = d->player[1-i].pelvis;
    if (s->age < 40) {
        if (dog) s->yaw += sign*5;
    } else {
        int yaw = ehr_heading(&d->volumes,diff.x,diff.z);
        int rate = dog ? 170 : 113;
        s->yaw += wrap(yaw-s->yaw) < 0 ? -rate : rate;
        if (dog || s->index) {
            int y = diff.y;
            diff.y = 0;
            int range = ehr_distance(diff,(ehr_vec){0});
            int pitch = ehr_heading(&d->volumes,-y,range ? -range : -1);
            s->pitch += wrap(pitch-s->pitch) < 0 ? -56 : 56;
        }
    }
    s->step = minus(ehr_stage_ball(&d->stage,next,307),s->origin);
}

/* US EZ00 0x800730f0. The spinning blades stick on contact.
 * A missile can skim a surface, but expires after three hard hits. */
static void clip_shot(const ehr_duel *d, ehr_projectile *s, ehr_vec advance, int radius, int stick) {
    /* US EZ00.EXE 0x80072df8. A guided launcher round still
     * collides with the upper perimeter. */
    int outside = 0;
    int bounded = (s->guided && (s->source == GODHAND || s->source == VINCENT)) ||
                  (s->mode == EHR_AIR_SHOT && s->source == TIFA);
    ehr_vec clipped = ehr_stage_shot(&d->stage,advance,radius,bounded ? NULL : &outside);
    if (outside && s->duration > s->age+20) s->duration = s->age+20;
    int x = advance.x != clipped.x, z = advance.z != clipped.z;
    int floor = advance.y != clipped.y;
    if (x || z || floor) {
        s->step = minus(clipped,s->origin);
        /* US EZ00 0x80071b50. The airborne fireball reflects the
         * next velocity on either wall and reverses pitch once. */
        if (s->source == TIFA && s->mode == EHR_AIR_SHOT) {
            if (x) s->next.x = -s->next.x;
            if (z) s->next.z = -s->next.z;
            if (floor && !s->impacts++) {
                s->pitch = -s->pitch;
                s->next.y = -s->next.y;
            }
            return;
        }
        int bounce = x ? -s->yaw : s->yaw;
        if (z) bounce = 2048-bounce;
        if (abs(wrap(bounce-s->yaw)) >= 683) ++s->impacts;
        if (floor && s->pitch >= 341) ++s->impacts;
        if (stick && (s->source == YUFFIE || s->source == SASUKE))
            s->impacts = 1;
        else if (stick || s->impacts >= 3) s->duration = 0;
    }
}

/* US EZ00 0x8007255c, 0x80073908, 0x80075ed0. Charged volleys
 * track a five-tick history of the opponent. Movement uses the previous
 * velocity and a turn changes the velocity one tick later. */
static void guide(const ehr_duel *d, unsigned i, ehr_projectile *s) {
    int high = s->source == GODHAND || s->source == VINCENT;
    int forward = s->source == DOZA;
    if (s->age == 1) {
        /* US EZ00 0x800720dc samples the old phase of each emitter
         * before assigning its flight axis. These are the three phases
         * observed on the opening volley in a US Versus round. */
        s->step = trajectory(high ? d->emitter[s->index%3] : s->yaw,s->pitch,s->speed);
        if (high) s->pitch = 682;
    } else {
        s->origin = plus(s->origin,s->step);
        s->step = s->velocity = s->next;
    }
    if (forward) s->next = trajectory(s->yaw,s->pitch,s->speed);
    else {
        s->next = turn(0,s->speed,s->yaw+2048);
        s->next.y = product(ehr_sine(s->pitch),s->speed);
    }
    unsigned k = (s->age-1)%5;
    ehr_vec advance = plus(s->origin,s->step);
    ehr_vec diff = minus(s->track[k],advance);
    s->track[k] = d->player[1-i].pelvis;
    int yaw = ehr_heading(&d->volumes,diff.x,diff.z);
    int y = diff.y;
    diff.y = 0;
    int range = ehr_distance(diff,(ehr_vec){0});
    int pitch = ehr_heading(&d->volumes,forward ? y : -y,range ? -range : -1);
    int turn_y = high ? 136 : 113, turn_p = high ? 91 : 56;
    s->yaw = (s->yaw + (wrap(yaw-s->yaw) < 0 ? -turn_y : turn_y))&4095;
    s->pitch += wrap(pitch-s->pitch) < 0 ? -turn_p : turn_p;
    clip_shot(d,s,advance,high || forward ? 307 : 204,!high && !forward);
}

/* US EZ00 0x8007a5d0..0x8007aae0. The charged sword attack schedules
 * independent descending bolts. Each samples both fighters at launch,
 * then steers horizontally with its original pitch. */
static void rain(const ehr_duel *d, unsigned i, ehr_projectile *s) {
    const ehr_combatant *p = &d->player[i], *q = &d->player[1-i];
    if (!s->age) {
        s->origin = p->pelvis;
        s->origin.y = p->ground + 4096;
        ehr_vec v = minus(q->pelvis,s->origin);
        int64_t squared = (int64_t)v.x*v.x + (int64_t)v.z*v.z;
        int range = ehr_sqrt_q6((unsigned)(squared/1024)*4) >> 2;
        s->yaw = ehr_heading(&d->volumes,v.x,v.z);
        s->pitch = ehr_heading(&d->volumes,v.y,-range);
        s->step = s->velocity = trajectory(s->yaw,s->pitch,s->speed);
    } else {
        s->origin = ehr_stage_ball(&d->stage,plus(s->origin,s->velocity),204);
        s->velocity = s->step;
        s->step = trajectory(s->yaw,s->pitch,s->speed);
    }
    ehr_vec next = plus(s->origin,s->velocity);
    if (s->age && s->age < 35) {
        int yaw = ehr_heading(&d->volumes,q->pelvis.x-next.x,q->pelvis.z-next.z);
        s->yaw = (s->yaw + (wrap(yaw-s->yaw) < 0 ? -170 : 170))&4095;
    }
    /* US EZ00.EXE 0x8007ac00, 0x8007ad28. A bolt can skim the
     * floor or wall. Retire it after the fourth contact. */
    ehr_vec at = ehr_stage_ball(&d->stage,next,204);
    if (at.x != next.x || at.y != next.y || at.z != next.z) ++s->impacts;
    if (s->impacts >= 4) s->duration = s->age+1;
}

/* US EZ00.EXE 0x80075e74, 0x8007610c and 0x80076b48. The low
 * cast scatters three blades. The central one skids after its
 * first landing. The others bounce, preserving their launch pitch. */
static void scatter(const ehr_duel *d, ehr_projectile *s) {
    if (s->age > 1) s->origin = plus(s->origin,s->step);
    s->step = trajectory(s->yaw,s->pitch,s->speed);
    if (s->impacts) s->step.y = s->velocity.y;
    if (s->age > 1) s->velocity = s->step;
    if (s->index || !s->impacts) {
        s->step.y += s->gravity_y;
        s->gravity_y -= 18;
    }
    ehr_vec at = plus(s->origin,s->step);
    int outside;
    ehr_vec hit = ehr_stage_shot(&d->stage,at,204,&outside);
    if (outside && s->duration > s->age+20) s->duration = s->age+20;
    if (hit.x == at.x && hit.y == at.y && hit.z == at.z) return;
    if (at.x != hit.x) s->yaw = -s->yaw;
    if (at.z != hit.z) s->yaw = 2048-s->yaw;
    s->yaw &= 4095;
    if (at.y != hit.y) {
        int vy = s->gravity_y < -180 ? -180 : s->gravity_y;
        s->gravity_y = product(-vy,3686);
        ++s->impacts;
    }
    s->speed = 2*s->speed/5;
    s->step = minus(hit,s->origin);
}

static void advance_shot(const ehr_duel *d, unsigned i, ehr_projectile *s) {
    const ehr_combatant *p = &d->player[i], *q = &d->player[1-i];
    if (sword(s->source)) {
        rain(d,i,s);
        return;
    }
    if (s->source == TIFA || s->source == DJANGO) {
        if (s->guided) {
            twin(d,i,s);
            return;
        }
        /* US EZ00.EXE 0x80071aec. Preserve the hit direction while
         * the leading edge travels along a wall. */
        s->origin = ehr_stage_ball(&d->stage,plus(s->origin,s->step),307);
        /* US EZ00.EXE 0x80070ef0 counts down the steering window. */
        if (s->age > 26 && s->aim != EHR_SHOT_HIGH) return;
        s->velocity = s->step = trajectory(s->yaw,s->pitch,s->speed);
        ehr_vec next = plus(s->origin,s->velocity);
        if (s->aim == EHR_SHOT_HIGH) {
            ehr_vec diff = minus(q->pelvis,next);
            int y = diff.y;
            diff.y = 0;
            int range = ehr_distance(diff,(ehr_vec){0});
            int pitch = ehr_heading(&d->volumes,y,range ? -range : -1);
            s->pitch += wrap(pitch-s->pitch) < 0 ? -30 : 30;
            return;
        }
        int yaw = ehr_heading(&d->volumes,q->pelvis.x-next.x,q->pelvis.z-next.z);
        /* US EZ00 0x8007100c uses the energy of the shot for its turn rate. */
        int rate = s->aim == EHR_SHOT_LOW ? 10 : (int)s->damage;
        s->yaw = (s->yaw + (wrap(yaw-s->yaw) < 0 ? -rate : rate))&4095;
        return;
    }
    if (s->age == 1) {
        /* A hit in the release pose interrupts the still-attached shot. */
        if (p->state == EHR_FALLING) {
            s->duration = 0;
            return;
        }
        /* These effects remain attached through the release pose. Aim
         * vertically from the floor plane at the shooter's pelvis height. */
        s->origin = emission(p);
        s->yaw = p->actor.yaw;
        if (s->aim == EHR_SHOT_LOW && (s->source == YUFFIE || s->source == SASUKE)) {
            static const int yaw[] = {0,113,-79}, pitch[] = {227,114,171};
            s->yaw += yaw[s->index%3];
            s->pitch = pitch[s->index%3];
        }
        ehr_vec v = minus(p->pelvis,q->pelvis);
        int64_t squared = (int64_t)v.x*v.x + (int64_t)v.z*v.z;
        int range = ehr_sqrt_q6((unsigned)(squared/1024)*4) >> 2;
        if (s->aim == EHR_SHOT_LEVEL)
            s->pitch = ehr_heading(&d->volumes,q->ground+819-p->pelvis.y,-range);
        else if (s->source == GODHAND || s->source == VINCENT)
            s->pitch = s->aim == EHR_SHOT_LOW ? 512 : -342;
    }
    int star = s->source == YUFFIE || s->source == SASUKE;
    if (star && s->aim == EHR_SHOT_LOW) {
        scatter(d,s);
        return;
    }
    if (star && s->impacts) {
        s->origin = plus(s->origin,s->step);
        s->step = s->velocity = (ehr_vec){0};
        return;
    }
    if (s->guided) {
        guide(d,i,s);
        return;
    }
    if (s->age == 1) {
        int high = s->source == GODHAND || s->source == VINCENT;
        s->step = trajectory(high ? d->emitter[s->index%3] : s->yaw,s->pitch,s->speed);
    } else {
        s->origin = plus(s->origin,s->step);
        s->velocity = s->step = trajectory(s->yaw,s->pitch,s->speed);
    }
    if (s->source == GODHAND || s->source == DOZA) {
        /* US EZ00 0x8007277c..0x800727dc. Read the live buttons
         * after each step. High wins here even on a low release. */
        s->yaw = (s->yaw + (wrap(p->heading-s->yaw) < 0 ? -45 : 45))&4095;
        if (p->input&EHR_HIGH) s->pitch -= 34;
        else if (p->input&EHR_LOW) s->pitch += 34;
    }
    /* US EZ00.EXE 0x8007610c, 0x80076814 and 0x80076db8. Gravity
     * offsets the leading edge but leaves the hit vector alone.
     * A star embeds at the corrected position until its timer expires. */
    if (star) {
        int t = (int)s->age-1;
        s->step.y += s->aim == EHR_SHOT_HIGH ? 225-14*t : 20-3*t;
    }
    clip_shot(d,s,plus(s->origin,s->step),star ? 204 : 307,star);
}

static void spend(ehr_combatant *p, unsigned cost) {
    p->meter = p->meter > cost ? p->meter-cost : 0;
}

/* The cord attaches 102 units beyond the wrist. On the way back the
 * game measures the initial angles here but shortens the radius around
 * the moving wrist itself (US EZ00 0x80078b08, 0x80077dac). */
static void reel(const ehr_duel *d, unsigned i, ehr_projectile *s, ehr_vec from) {
    const ehr_joint *hand = &d->player[i].pose.bone[44];
    ehr_vec end = hand->origin;
    end.x += product(102,hand->axes.row[0][0]);
    end.y += product(102,hand->axes.row[1][0]);
    end.z += product(102,hand->axes.row[2][0]);
    ehr_vec v = minus(from,end);
    s->next = minus(end,from);
    int height = v.y;
    v.y = 0;
    int range = ehr_distance(v,(ehr_vec){0});
    s->yaw = ehr_heading(&d->volumes,v.x,v.z);
    s->pitch = ehr_heading(&d->volumes,height,-range);
    s->length = ehr_distance((ehr_vec){0,height,range},(ehr_vec){0});
    s->returning = 1;
}

/* US EZ00 0x8002e3b4. The quarter-unit charge belongs to the
 * fighter. Retracting the cord pauses the count until the next cast. */
static void cord_cost(ehr_combatant *p) {
    if (++p->drain >= 4) {
        spend(p,1);
        p->drain = 0;
    }
}

/* US EZ00 0x800776d8, 0x80078600 and 0x80078b08. Yoko's charged
 * yo-yo spirals out around the moving hand. The contact angle comes
 * from the initial throw, independently of the visible rotation. */
static void orbit(ehr_duel *d, unsigned i, ehr_projectile *s) {
    ehr_combatant *p = &d->player[i], *q = &d->player[1-i];
    if (++s->age >= s->duration || (p->action.id != slot(p,EHR_MAX_CAST) &&
        p->action.id != YOYO_WAIT)) {
        s->duration = 0;
        return;
    }
    if (s->age >= 37) cord_cost(p);
    if (s->age == 1) {
        s->origin = emission(p);
        s->yaw = p->actor.yaw+1024;
        s->next = trajectory(s->yaw,0,45);
        s->speed = 170;
    } else {
        if (!s->caught && q->state != EHR_GRAPPLING && intersects(s,q)) {
            s->caught = s->age;
            blast(d,i,ehr_heading(&d->volumes,s->velocity.x,s->velocity.z),s->damage);
        }
        s->velocity = s->next;
        s->origin = s->step;
    }
    s->yaw = (s->yaw+s->speed)&4095;
    if (s->returning) {
        s->step = plus(emission(p),turn(0,s->length,s->yaw+2048));
        s->length -= 150;
        if (s->length <= 0) s->duration = 0;
    } else {
        if (s->length < 2150) s->length += 45;
        s->step = plus(emission(p),turn(0,s->length,s->yaw+2048));
        if (!p->meter || (p->pressed&EHR_POWER)) {
            reel(d,i,s,s->step);
            int len = s->length < 2048 ? 2048 : s->length > 8192 ? 8192 : s->length;
            s->speed = 56+113*(8192-len)/6144;
        }
    }
}

static int tether(ehr_duel *d, unsigned i, ehr_projectile *s) {
    ehr_combatant *p = &d->player[i], *q = &d->player[1-i];
    if (++s->age >= s->duration || (!yoyo_cast(p->action.id) && p->action.id != YOYO_WAIT)) {
        s->duration = 0;
        return 1;
    }
    int low = s->aim == EHR_SHOT_LOW;
    unsigned drain = low ? 14 : s->aim == EHR_SHOT_HIGH ? 6 : 4;
    if (s->age >= drain) cord_cost(p);
    if (s->age == 1 && s->aim != EHR_SHOT_LEVEL) {
        /* The first proximity sample belongs to the firing pose. */
        ehr_vec delta = minus(s->origin,q->pelvis);
        s->previous[0] = (int)(((int64_t)delta.x*delta.x + (int64_t)delta.y*delta.y +
                                (int64_t)delta.z*delta.z)/1024);
    }
    if (low && s->age > 1 && !s->caught && q->state != EHR_GRAPPLING && intersects(s,q)) {
        s->caught = s->age;
        blast(d,i,ehr_heading(&d->volumes,s->velocity.x,s->velocity.z),s->damage);
    }
    if (s->returning) {
        if (s->length <= 0) {
            s->duration = 0;
            return 1;
        }
        if (!low) s->pitch -= s->reel_turn;
        s->origin = s->step;
        /* US 0x80078ce0..0x80078dcc. The pull follows the free
         * end of the cord. The visible tip still clips to the stage. */
        ehr_vec end = plus(emission(p),trajectory(s->yaw,s->pitch,s->length));
        s->step = ehr_stage_ball(&d->stage,end,204);
        if (s->caught || s->pulling) s->origin = end;
        s->length -= s->speed;
    } else if (low) {
        /* 0x80077870 and 0x80078a00. The low throw hangs beneath
         * the release point until the string is long enough to reel. */
        s->origin = s->age == 1 ? emission(p) : s->step;
        ehr_vec check = s->origin;
        check.y -= 13;
        s->step = ehr_stage_ball(&d->stage,minus(check,(ehr_vec){0,30,0}),204);
        if (ehr_distance(check,emission(p)) >= 819 || !p->meter || (p->pressed&EHR_POWER)) {
            reel(d,i,s,s->step);
            s->speed = 90;
        }
    } else {
        if (s->age == 1) {
            s->origin = emission(p);
            s->yaw = p->actor.yaw;
            s->pitch = s->aim == EHR_SHOT_HIGH ? 0 : 512;
            s->velocity = (ehr_vec){0};
        } else if (!s->caught && q->state != EHR_GRAPPLING &&
                   !q->costume->rig.quadruped && intersects(s,q)) {
            s->caught = s->age;
            s->origin = q->pelvis;
            if (q->weapon) {
                q->weapon = 0;
                q->form = 0;
                if (!ehr_contact_equip(d->data,1-i,fighter_bank(q->costume->mesh.character),0,&d->volumes)) return 0;
            }
            /* 0x8002e964 rebases the next action at the victim's hip.
             * The current solved skeleton still uses its own origin. */
            q->origin.x = q->pelvis.x;
            q->origin.z = q->pelvis.z;
            q->next = PULLED;
            q->response = EHR_TETHERED;
            /* US 0x8007f778. A distant catch adds one point per
             * 256 units of reach beyond two tiles, up to twenty. */
            int reach = d->stance_distance;
            if (reach < 2048) reach = 2048;
            if (reach > 6144) reach = 6144;
            unsigned damage = 4 + (reach - 2048)/256;
            q->life = q->life > damage ? q->life-damage : 0;
            d->event[i] = q->life ? EHR_HIT : EHR_KO;
        }
        if (!s->caught && s->age > 1) s->origin = s->step;
        int speed = s->caught && s->caught < s->age ? 2 : s->speed;
        s->pitch -= 56;
        s->velocity = trajectory(s->yaw,s->pitch,speed);
        /* US EZ00 0x80078734, 0x800789c0. The contact sample trails
         * the moving end by one update. A wall sets the string limit
         * to the current reach. A floor touch only clips the height. */
        ehr_vec end = plus(s->origin,s->velocity);
        s->step = ehr_stage_ball(&d->stage,end,204);
        if (s->caught) s->origin = s->step;
        if (s->caught ? s->age == s->caught+5 :
            s->step.x != end.x || s->step.z != end.z || s->age*s->speed >= 8192) {
            /* 0x80078b08 measures from the free end, before the
             * arena clips the visible tip at the wall. */
            reel(d,i,s,end);
            if (s->caught) s->speed = 170;
            else {
                int len = s->length < 2048 ? 2048 : s->length > 8192 ? 8192 : s->length;
                s->reel_turn = (56+113*(8192-len)/6144)/3;
            }
        }
    }
    if (!low && s->caught && s->returning && q->state == EHR_TETHERED) {
        ehr_vec diff = minus(s->origin,q->pelvis);
        /* US EZ00 0x80078ce0..0x80078d50. Tension is tested in the
         * floor plane. The vertical offset only adjusts the pull. */
        int sq = (int)(((int64_t)diff.x*diff.x + (int64_t)diff.z*diff.z)/1024);
        if ((ehr_sqrt_q6(4u*sq) >> 2) < 409) s->pulling = 1;
        else s->caught = 0;
        if (s->length < 512) s->caught = 0;
    }
    if (s->returning && s->length <= 0) s->duration = 0;
    return 1;
}

static int opponent_heading(const ehr_duel *d, unsigned i) {
    ehr_vec v = minus(d->player[1-i].pelvis,d->player[i].pelvis);
    return ehr_heading(&d->volumes,v.x,v.z);
}

/* Han's heel missile steers after 40 ticks, including on the ground.
 * Airborne casts leave at a downward angle. The visible point, hit
 * vector and next velocity all update on different ticks. */
static void flight_shot(const ehr_duel *d, unsigned i, ehr_projectile *s) {
    const ehr_combatant *p = &d->player[i], *q = &d->player[1-i];
    int rocket = s->source == HAN;
    unsigned time = s->age + (s->source == TIFA);
    if (time == 1) {
        s->origin = emission(p);
        s->yaw = p->actor.yaw;
        s->pitch = s->mode == EHR_AIR_SHOT ? 512 : 0;
        /* US EZ00 0x80072004 and 0x800721c8. Aim the first step at
         * the opponent before taking the launcher's orientation. */
        int aim = s->source == VINCENT ? opponent_heading(d,i) : s->yaw;
        s->step = trajectory(aim,s->pitch,s->speed);
    } else {
        s->origin = plus(s->origin,s->step);
        s->step = s->velocity = s->next;
    }
    if (rocket && time <= 10) s->step.y -= 10;
    if (rocket && time >= 11 && s->speed < 250) s->speed += 5;
    if (s->source != TIFA || time == 1)
        s->next = trajectory(s->yaw,s->pitch,s->speed);
    ehr_vec at = plus(s->origin,s->step);
    unsigned k = (time-1)%5;
    ehr_vec diff = minus(s->track[k],at);
    s->track[k] = q->pelvis;
    if (rocket && time >= 41 && time < 90) {
        int yaw = ehr_heading(&d->volumes,diff.x,diff.z);
        int y = diff.y;
        diff.y = 0;
        int range = ehr_distance(diff,(ehr_vec){0});
        int pitch = ehr_heading(&d->volumes,y,range ? -range : -1);
        s->yaw = (s->yaw + (wrap(yaw-s->yaw) < 0 ? -79 : 79))&4095;
        s->pitch += wrap(pitch-s->pitch) < 0 ? -34 : 34;
    } else if ((s->source == TIFA && time > 1 && time <= 26) || s->source == DOZA) {
        int yaw = s->source == TIFA ?
                  ehr_heading(&d->volumes,q->pelvis.x-at.x,q->pelvis.z-at.z) : p->heading;
        int turn_limit = s->source == TIFA ? 54 : 45;
        s->yaw = (s->yaw + (wrap(yaw-s->yaw) < 0 ? -turn_limit : turn_limit))&4095;
        s->next = trajectory(s->yaw,s->pitch,s->speed);
    }
    clip_shot(d,s,at,307,0);
    if (rocket && time == 90) s->next = (ehr_vec){0};
    if (rocket && time == 91) s->radius = 1024;
}

static void detonate(ehr_duel *d, ehr_projectile *s, const ehr_vec *targets);

/* US EZ00 0x80078f88, 0x8007f410. Yoko's bouncing charges arm at
 * ground contact. The hit test uses the last published ball position
 * and can catch either player, including the thrower. */
static int armed_contact(ehr_duel *d, ehr_projectile *s) {
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *q = &d->player[i];
        /* US 0x8007f310, 0x8007f5a4. A grounded charge only tests
         * the lower target and skips stationary guard and idle poses. */
        unsigned id = q->action.id;
        if (!q->life || q->state == EHR_GRAPPLING || q->state == EHR_STUMBLING ||
            id == slot(q,EHR_BASE_STANCE) || id == slot(q,EHR_CROUCH) ||
            id == slot(q,EHR_READY) || id == slot(q,EHR_BLOCK) ||
            id == slot(q,EHR_FAR_CROUCH) || id == slot(q,EHR_FAR_BLOCK) ||
            !shot_contact(s->track[0],s->radius,s->previous,q,1)) continue;
        int yaw = ehr_heading(&d->volumes,-s->velocity.x,-s->velocity.z);
        blast(d,1-i,(yaw+2048)&4095,s->damage);
        if (q->life && !q->costume->rig.quadruped) {
            q->next = ehr_u16(d->responses+63*32);
            q->response = EHR_FALLING;
        }
        s->duration = 0;
        s->flash = 8;
        return 1;
    }
    return 0;
}

/* US EZ00 0x80072e8c, 0x800796ac. A low throw can rebound off
 * the other fighter. Reflect the height around the pelvis and restart
 * gravity independently of the reduced speed for the next bounce. */
static void grenade(ehr_duel *d, unsigned i, ehr_projectile *s) {
    int heavy = s->source == GODHAND;
    if (s->radius && armed_contact(d,s)) return;
    if (s->age == 1) {
        s->origin = emission(&d->player[i]);
        s->yaw = (s->yaw+d->player[i].actor.yaw)&4095;
        s->velocity = trajectory(heavy ? opponent_heading(d,i) : s->yaw,512,s->speed);
    }
    s->track[0] = s->origin;
    ehr_vec at = plus(s->origin,s->velocity);
    int radius = heavy ? 307 : 102;
    ehr_vec clipped = ehr_stage_ball(&d->stage,at,radius);
    int floor = ehr_stage_floor(&d->stage,at.x,at.z,s->origin.y,INT32_MIN);
    int vy = s->age == 1 ? 0 : s->velocity.y;
    if (at.y > floor) vy -= 8;
    ehr_vec v = minus(d->player[1-i].pelvis,clipped);
    int wall = at.x != clipped.x || at.z != clipped.z;
    int ground = at.y != clipped.y || at.y <= floor;
    if ((int64_t)v.x*v.x + (int64_t)v.z*v.z < 512*512 && abs(v.y) < 614) {
        s->speed /= 2;
        s->velocity.x = -s->velocity.x;
        s->velocity.z = -s->velocity.z;
        s->yaw = (s->yaw+2048)&4095;
        clipped.y -= v.y;
        vy = 0;
    } else if (wall || ground) {
        if (heavy) s->speed /= 2;
        else if (wall) {
            s->speed = s->speed > 10 ? s->speed-10 : 0;
            vy += 30;
        }
        if (ground) {
            vy = -(int)ehr_down(vy,heavy ? 2 : 1);
            if (heavy) clipped.y += vy;
            else s->radius = 307;
        }
        if (heavy) {
            /* US EZ00 0x80072f88..0x800730e8. Halving speed affects
             * the next ground bounce. Walls reflect the current step. */
            if (ground) s->velocity = trajectory(s->yaw,512,s->speed);
            if (at.x != clipped.x) s->velocity.x = -s->velocity.x;
            if (at.z != clipped.z) s->velocity.z = -s->velocity.z;
        } else {
            if (at.x != clipped.x) s->yaw = -s->yaw;
            if (at.z != clipped.z) s->yaw = 2048-s->yaw;
            s->yaw &= 4095;
            s->velocity = trajectory(s->yaw,512,s->speed);
        }
    }
    s->origin = clipped;
    s->velocity.y = vy;
}

/* Thrown powers use their own step of 8 per tick. A smoke capsule
 * expands on the floor and can incapacitate without taking health. */
static void bomb(ehr_duel *d, unsigned i, ehr_projectile *s) {
    const ehr_combatant *p = &d->player[i];
    ehr_combatant *q = &d->player[1-i];
    if (++s->age > s->duration) {
        if (s->source == GODHAND) detonate(d,s,NULL);
        else s->duration = 0;
        return;
    }
    if (s->source == GODHAND || s->source == YOKO) {
        grenade(d,i,s);
        return;
    }
    if (s->mode == EHR_SMOKE) {
        int r = s->radius + 409;
        ehr_vec v = minus(q->pelvis,s->origin);
        if (s->radius && q->state != EHR_GRAPPLING &&
            (int64_t)v.x*v.x + (int64_t)v.y*v.y + (int64_t)v.z*v.z < r*r) {
            q->next = 0x5093;
            q->response = EHR_STUNNED;
            s->duration = 0;
            s->flash = 8;
        } else s->radius = s->radius ? s->radius+35 : 102;
        return;
    }
    if (s->age == 1) {
        s->origin = emission(p);
        s->yaw += p->actor.yaw;
        s->velocity = trajectory(s->yaw,512,s->speed);
        s->origin = plus(s->origin,s->velocity);
        return;
    }
    s->velocity.y -= 8;
    ehr_vec at = plus(s->origin,s->velocity);
    int floor = ehr_stage_floor(&d->stage,at.x,at.z,s->origin.y,INT32_MIN);
    /* US EZ00 0x800768ac. A thrown smoke capsule bounces off the
     * opponent's pelvis once before breaking on the ground. */
    if (!s->impacts) {
        ehr_vec v = minus(q->pelvis,at);
        if ((int64_t)v.x*v.x+(int64_t)v.y*v.y+(int64_t)v.z*v.z < 0x170*1024) {
            ++s->impacts;
            s->velocity.x = -s->velocity.x/2;
            s->velocity.z = -s->velocity.z/2;
        }
    }
    int radius = 204;
    if (floor != INT32_MIN && at.y < floor+radius) {
        s->mode = EHR_SMOKE;
        s->velocity = (ehr_vec){0};
        at.y = floor+1125;
        /* US EZ00 0x80076ab4. The break tick counts toward the 30. */
        s->duration = s->age+29;
    }
    ehr_vec clipped = ehr_stage_ball(&d->stage,at,radius);
    if (clipped.x != at.x) s->velocity.x = -s->velocity.x;
    if (clipped.z != at.z) s->velocity.z = -s->velocity.z;
    s->origin = clipped;
}

static void air_power(const ehr_duel *d, const ehr_combatant *p, ehr_projectile *s,
                      unsigned index) {
    unsigned type = p->costume->mesh.character;
    int thrown = type == SASUKE || type == YUFFIE || type == GODHAND || type == YOKO;
    int speed = type == HAN ? 20 : type == TIFA || thrown ? 130 : 182;
    *s = (ehr_projectile){.source=type,.origin=emission(p),.index=index,
                          .mode=thrown ? EHR_BOMB : EHR_AIR_SHOT,
                          .duration=type == HAN ? 92 : type == GODHAND ? 65 :
                                    type == TIFA ? 80 : type == YOKO ? 319 : 96,
                          .damage=type == GODHAND ? 30 : 20,.speed=speed,.radius=thrown ? 0 : 307,
                          .previous={INT32_MAX,INT32_MAX,INT32_MAX}};
    if (type == YOKO) {
        static const int spread[] = {-227,0,170};
        s->speed = index == 1 ? 170 : index == 2 ? 130 : 90;
        s->yaw = spread[index];
    }
    for (unsigned k = 0; k < 5; ++k) s->track[k] = p->aim_point;
    s->velocity = turn(0,4096,p->actor.yaw+2048);
    if (type == TIFA) flight_shot(d,(unsigned)(p-d->player),s);
}

/* The timed blast belongs to the arena once planted. An opponent
 * can move out of its radius, and the owner can be caught by it too. */
static void detonate(ehr_duel *d, ehr_projectile *s, const ehr_vec *targets) {
    s->duration = 0;
    s->flash = 8;
    for (unsigned k = 0; k < 2; ++k) {
        ehr_combatant *q = &d->player[k];
        ehr_vec delta = minus(targets ? targets[k] : q->pelvis,s->origin);
        if (q->state == EHR_GRAPPLING ||
            delta.y <= -409 || (int64_t)delta.x*delta.x+(int64_t)delta.z*delta.z+
            (int64_t)delta.y*delta.y/2 >= 1536*1536) continue;
        int yaw = ehr_heading(&d->volumes,delta.x,delta.z);
        launch_hit(q,yaw,s->damage,100,30);
        unsigned side = ((unsigned)(yaw-q->actor.yaw+2560)>>10)&3;
        q->next = ehr_u16(d->responses + 41*32 + side*4);
        q->side_hit = q->hit_joint = 0;
        q->life = q->life > s->damage ? q->life - s->damage : 0;
        d->event[1-k] = q->life ? EHR_HIT : EHR_KO;
    }
}

/* The yo-yo's moving tip (+0xad8) leads its free contact sample
 * (+0xb60). Use the same point for drawing, inspection and replays. */
ehr_vec ehr_projectile_position(const ehr_projectile *s) {
    if (s->source == YOKO && s->mode == EHR_NORMAL_SHOT && s->age) return s->step;
    return s->origin;
}

int ehr_projectile_launched(const ehr_projectile *s) {
    /* Several casts reserve an emitter one tick before detachment.
     * Its initial position still belongs to the release pose. */
    if (!s->duration) return 0;
    if (s->mode == EHR_MINE) return s->age+1 < s->duration;
    if (s->mode == EHR_BOMB)
        return s->age && (s->source != GODHAND || s->age < s->duration);
    if (s->mode == EHR_AIR_SHOT) return s->age || s->source == TIFA;
    return s->age || s->mode != EHR_NORMAL_SHOT || s->source == TIFA ||
           s->source == DJANGO || sword(s->source);
}

/* US EZ00 0x8008cb5c and 0x8008cd34. The mine pool is shared.
 * Slot order matters when one blast shortens another fuse. */
static void plant_mine(ehr_duel *d, unsigned i) {
    ehr_combatant *p = d->player+i;
    ehr_vec at = emission(p);
    /* 0x800925fc searches up to 512 units above each sample. A
     * hand reaching over a ledge must not leave a floating mine. */
    ehr_vec hip = p->pelvis;
    int floor = ehr_stage_floor(&d->stage,at.x,at.z,at.y+512,INT32_MIN);
    if (planted(d,i) >= 3 || floor == INT32_MIN ||
        floor != ehr_stage_floor(&d->stage,hip.x,hip.z,hip.y+512,INT32_MIN)) return;
    at.y = floor;
    unsigned used = 0;
    for (unsigned k = 0; k < 2; ++k) for (unsigned j = 0; j < EHR_SHOTS; ++j) {
        ehr_projectile *s = &d->shot[k][j];
        if (s->mode == EHR_MINE && ehr_projectile_launched(s)) used |= 1u<<s->index;
    }
    unsigned slot_id = 0;
    while (used & (1u<<slot_id)) ++slot_id;
    for (unsigned j = 0; j < EHR_SHOTS; ++j) {
        ehr_projectile *s = &d->shot[i][j];
        if (s->duration) continue;
        *s = (ehr_projectile){.source=GODHAND,.mode=EHR_MINE,.origin=at,.index=slot_id,
                              .duration=320,.damage=10,.radius=1536};
        return;
    }
}

/* US 0x8008c3b8, 0x8008c468, 0x8008c6d8. Guard picks the owner's
 * shortest fuse. Unlink on expiry and apply the hit one tick later.
 * A chain gives nearby mines ten ticks, including this one for slots
 * the update loop has yet to visit. */
static void mines(ehr_duel *d, const ehr_vec targets[2]) {
    ehr_projectile *pool[2*EHR_SHOTS] = {0};
    for (unsigned i = 0; i < 2; ++i) {
        ehr_projectile *first = NULL;
        for (unsigned j = 0; j < EHR_SHOTS; ++j) {
            ehr_projectile *s = &d->shot[i][j];
            if (s->mode != EHR_MINE || !s->duration) continue;
            if (!ehr_projectile_launched(s)) {
                detonate(d,s,targets);
                continue;
            }
            pool[s->index] = s;
            if (!first || s->duration-s->age < first->duration-first->age ||
                (s->duration-s->age == first->duration-first->age && s->index < first->index))
                first = s;
        }
        if (first && (d->player[i].pressed&EHR_GUARD)) first->duration = first->age+2;
    }
    for (unsigned j = 0; j < 2*EHR_SHOTS; ++j) {
        ehr_projectile *s = pool[j];
        if (!s) continue;
        if (!s->age) s->origin.y += 30;
        ++s->age;
        if (ehr_projectile_launched(s)) continue;
        for (unsigned k = 0; k < 2*EHR_SHOTS; ++k) {
            ehr_projectile *other = pool[k];
            if (!other || other->duration <= other->age+11) continue;
            ehr_vec v = minus(other->origin,s->origin);
            int64_t distance = (int64_t)v.x*v.x + (int64_t)v.y*v.y + (int64_t)v.z*v.z;
            if ((distance>>10) < 0xa3c) other->duration = other->age+11;
        }
    }
}

static int can_clash(const ehr_projectile *s) {
    return ehr_projectile_launched(s) && s->radius > 0 && s->source != YOKO &&
           (s->mode == EHR_NORMAL_SHOT || s->mode == EHR_AIR_SHOT);
}

/* US EZ00 0x8007ec3c tests both shots at their old positions before
 * advancing either one. Each owner's charge protects its own shot. */
static void clash(ehr_duel *d) {
    for (unsigned j = 0; j < EHR_SHOTS; ++j) {
        ehr_projectile *a = &d->shot[0][j];
        if (!can_clash(a)) continue;
        for (unsigned k = 0; k < EHR_SHOTS; ++k) {
            ehr_projectile *b = &d->shot[1][k];
            if (!can_clash(b)) continue;
            ehr_vec v = minus(a->origin,b->origin);
            int64_t distance = (int64_t)v.x*v.x + (int64_t)v.y*v.y + (int64_t)v.z*v.z;
            int radius = a->radius+b->radius;
            if ((distance>>10) >= ((int64_t)radius*radius>>10)) continue;
            if (d->player[1].power_ticks < EHR_MAX_POWER_TICKS) {
                b->flash = 8;
                b->duration = 0;
            }
            if (d->player[0].power_ticks < EHR_MAX_POWER_TICKS) {
                a->flash = 8;
                a->duration = 0;
                break;
            }
        }
    }
}

static int power(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i], *q = &d->player[1-i];
    if (!p->tick) {
        p->aim_point = q->pelvis;
        p->cast_yaw = p->actor.yaw;
    }
    unsigned hits = 0, total = 0;
    int yaw = 0;
    for (unsigned j = 0; j < EHR_SHOTS; ++j) {
        ehr_projectile *s = &d->shot[i][j];
        if (!s->duration) continue;
        if (s->mode == EHR_MINE) continue;
        if (s->mode == EHR_BOMB || s->mode == EHR_SMOKE) {
            bomb(d,i,s);
            continue;
        }
        if (s->source == YOKO) {
            if (s->guided) orbit(d,i,s);
            else if (!tether(d,i,s)) return 0;
        }
        else if (q->state != EHR_GRAPPLING && !(q->state == EHR_FALLING && q->grounded) &&
                 ehr_projectile_launched(s) && !ehr_action_protected(&q->action,q->tick+1) && intersects(s,q)) {
            /* US EZ00 0x8004ff48 applies the attacker's percentages to
             * simultaneous hits separately, including Han's triple shot. */
            unsigned table = q->state == EHR_FALLING ? 0xd4088 : 0xd40b0;
            unsigned rate = ehr_u16(d->data.data + (table-EHR_EZ_DATA_OFFSET) + 2*hits);
            total += s->damage*rate/100;
            ++hits;
            yaw = (ehr_heading(&d->volumes,-s->velocity.x,-s->velocity.z)+2048)&4095;
            s->flash = 8;
            s->duration = 0;
        } else if (++s->age >= s->duration) s->duration = 0;
        else if (s->mode == EHR_AIR_SHOT || s->source == HAN) {
            if (s->age == 1 && s->mode != EHR_AIR_SHOT && p->state == EHR_FALLING)
                s->duration = 0;
            else flight_shot(d,i,s);
        } else advance_shot(d,i,s);
        if (s->mode == EHR_NORMAL_SHOT && s->age &&
            (s->source == DOZA || s->source == GODHAND || s->source == VINCENT)) {
            /* US EZ00 0x8007255c. The effect still steps on contact.
             * Its heading survives recycling by either player's next cast. */
            int phase = s->yaw;
            if (!s->duration && !s->guided && s->source != VINCENT)
                phase += wrap(p->heading-phase) < 0 ? -45 : 45;
            d->emitter[s->index%3] = (phase+2048)&4095;
        }
    }
    if (hits) blast(d,i,yaw,total);
    unsigned type = p->costume->mesh.character;
    if (p->action.debit) spend(p,ehr_action_debit(&p->action,p->tick+1));
    if (p->action.change && p->tick == p->action.change && p->actor.transformed) {
        spend(p,p->cost);
        p->drain = 0;
    }
    if (p->actor.transformed) {
        if (++p->drain >= 3) {
            spend(p,1);
            p->drain = 0;
        }
    } else if (!sword(type) && type != YOKO) p->drain = 0;
    if (p->wake_power) {
        if (p->tick == 2) spend(p,p->cost);
    } else if (p->air_attack && p->action.fire && p->tick == p->action.fire)
        spend(p,d->data.data[0xcedb8 - EHR_EZ_DATA_OFFSET + fighter_bank(type)]);
    /* An explicit d0 debit already pays for the attack (Lee's
     * jumping low has both a debit and a 1c emitter). */
    else if (p->state == EHR_STRIKING && p->action.fire && !p->action.debit && p->tick == p->action.fire)
        spend(p,p->cost);
    if (p->action.drain_tick && p->tick+1 == p->action.drain_tick) {
        spend(p,d->data.data[0xcedb8 - EHR_EZ_DATA_OFFSET + fighter_bank(type)]);
        if (type == GODHAND && p->action.id == slot(p,EHR_MOVE_POWER)) plant_mine(d,i);
    }
    if (sword(type)) {
        unsigned spacing = type == SEPHIROTH ? 10 : 20;
        if (p->action.id == slot(p,EHR_MAX_CAST) && p->tick == (type == SEPHIROTH ? 22u : 26u))
            p->rain = spacing*(type == SEPHIROTH ? 4 : 3);
        else if (p->rain && !(--p->rain % spacing)) {
            for (unsigned k = 0; k < EHR_SHOTS; ++k) {
                ehr_projectile *s = &d->shot[i][k];
                if (s->duration) continue;
                *s = (ehr_projectile){.source=type,.index=p->volley++,.duration=60,
                    .damage=20,.radius=307,.speed=280,.previous={INT32_MAX,INT32_MAX,INT32_MAX}};
                break;
            }
        }
        return 1;
    }
    int grab = p->state == EHR_STRIKING && !p->tick && p->action.id == slot(p,EHR_CAST) &&
               slot(p,EHR_CATCH);
    if (!grab && (p->state != EHR_CASTING || p->tick+1 != p->action.fire)) return 1;
    if (p->air_attack) {
        unsigned count = type == YOKO ? 3 : 1;
        for (unsigned j=0, k=0; j<EHR_SHOTS && k<count; ++j)
            if (!d->shot[i][j].duration) air_power(d,p,&d->shot[i][j],k++);
        return 1;
    }
    unsigned bank = fighter_bank(type);
    int full = p->power_ticks >= EHR_MAX_POWER_TICKS && p->action.id == slot(p,EHR_MAX_CAST);
    unsigned damage = d->data.data[0xced90 - EHR_EZ_DATA_OFFSET + bank] +
                      (p->power_ticks >> 1) + (p->power_ticks >> 2);
    if (p->power_ticks >= EHR_MAX_POWER_TICKS)
        damage = d->data.data[(full ? 0xceda4 : 0xced90) - EHR_EZ_DATA_OFFSET + bank];
    if (!p->air_attack)
        spend(p,full ? d->data.data[0xcede0 - EHR_EZ_DATA_OFFSET + bank] : p->cost);
    int speed;
    switch (type) {
    case YOKO: speed = 350; break;
    case TIFA: case DJANGO: speed = 180; break;
    case HAN: speed = 20; break;
    case GODHAND: case DOZA: case VINCENT: speed = 252; break;
    case YUFFIE: case SASUKE: speed = 360; break;
    default: return 1;
    }
    unsigned j = 0;
    while (j < EHR_SHOTS && d->shot[i][j].duration) ++j;
    if (j == EHR_SHOTS) return 1;
    ehr_projectile *s = &d->shot[i][j];
    int guided = p->power_ticks >= EHR_MAX_POWER_TICKS &&
                 (type == GODHAND || type == VINCENT || type == DOZA ||
                  type == SASUKE || type == YUFFIE);
    /* US EZ00.EXE 0x80070320, 0x800721dc. The first Tifa/Django
     * projectile update runs in the firing pose. Other ground shots
     * begin on the next tick. */
    unsigned duration = type == GODHAND || type == VINCENT ? 81 : 108;
    if (guided || type == HAN) duration *= 2;
    if (type == TIFA || type == DJANGO) duration = 53;
    if (type == YOKO) duration = 50;
    /* The release motion distinguishes aimed shots even when the
     * same slot is also used for an automatic full charge. */
    ehr_shot_aim aim = EHR_SHOT_LEVEL;
    if (!full && p->action.id != slot(p,EHR_CAST)) {
        if (p->action.id == slot(p,EHR_CAST_LOW)) aim = EHR_SHOT_LOW;
        else if (p->action.id == slot(p,EHR_CAST_HIGH)) aim = EHR_SHOT_HIGH;
    }
    if (aim == EHR_SHOT_LOW)
        speed = type == YOKO ? 43 : type == TIFA || type == DJANGO ? 100 : 140;
    int star = type == YUFFIE || type == SASUKE;
    if (star && aim != EHR_SHOT_LEVEL) speed = aim == EHR_SHOT_HIGH ? 270 : 250;
    *s = (ehr_projectile){.source=type,.guided=guided,.index=p->volley++,.aim=aim,
                          .duration=duration,
                          .damage=type == YOKO && aim != EHR_SHOT_LOW ? 4 : damage,
                          .radius=307,.speed=speed,.origin=emission(p),
                          .yaw=p->actor.yaw,.previous={INT32_MAX,INT32_MAX,INT32_MAX}};
    for (unsigned k = 0; k < 5; ++k) s->track[k] = p->aim_point;
    /* The short directional throw carries its original impulse until
     * its first flight step, even while the hand tracks a new heading. */
    int initial = p->action.id == slot(p,EHR_MOVE_POWER) ? p->cast_yaw : s->yaw;
    s->velocity = turn(0,4096,(type == DJANGO || type == TIFA ? p->cast_yaw : initial)+2048);
    if (type == TIFA || type == DJANGO) {
        s->pitch = aim == EHR_SHOT_LOW ? 512 : aim == EHR_SHOT_HIGH ? -342 : 0;
        s->step = trajectory(initial,s->pitch,speed);
    }
    if (type == YOKO && full) {
        s->guided = 1;
        s->damage = damage;
        s->duration = EHR_METER*4+64;
    }
    if ((type == TIFA || type == DJANGO) && full) {
        s->speed = 300;
        s->duration = type == TIFA ? 191 : 89;
        s->guided = 1;
        s->step = turn(0,s->speed,s->yaw);
        s->next = turn(0,s->speed,s->yaw+2048);
        s->velocity = turn(0,4096,s->yaw+2048);
        unsigned k = j+1;
        while (k < EHR_SHOTS && d->shot[i][k].duration) ++k;
        if (k < EHR_SHOTS) {
            d->shot[i][k] = *s;
            d->shot[i][k].index = 1;
            if (type == TIFA) d->shot[i][k].duration = 159;
            if (type == DJANGO) {
                s->yaw += 5;
                d->shot[i][k].yaw -= 5;
            }
        }
    }
    if ((type == HAN && full) || (star && aim == EHR_SHOT_LOW)) {
        unsigned copies = 2;
        for (unsigned k=j+1; k<EHR_SHOTS && copies; ++k) {
            if (d->shot[i][k].duration) continue;
            d->shot[i][k] = *s;
            if (star) d->shot[i][k].index = 3-copies;
            --copies;
        }
    }
    return 1;
}

/* The floor probe follows the hips in X/Z, but the wall probe covers
 * the vertical span of the body (US EZ00 0x80053ea4 and 0x80091aa8).
 * Testing the hips alone lets a runner pass through Computer's low desk. */
static void displace(ehr_duel *d, unsigned side) {
    const ehr_stage *stage = &d->stage;
    ehr_combatant *p = d->player+side;
    const ehr_ball *body = d->collision.body[side];
    int wall;
    int in_air = p->actor.absolute_y || (p->state == EHR_FALLING && !p->grounded && !p->windup);
    int bottom = p->pelvis.y, top = bottom;
    for (unsigned i=0; i<EHR_CONTACTS; ++i) {
        int y = d->collision.center.y + body[i].center.y;
        if (bottom > y-body[i].radius) bottom = y-body[i].radius;
        if (top < y+body[i].radius) top = y+body[i].radius;
    }
    /* 0x80091d94 keeps the last support under a descending body
     * within half a tile of the floor. Its velocity loses energy
     * along the surface (0x80031130) until contact breaks. */
    p->skimming = p->state == EHR_FALLING && in_air && p->lift <= 0 &&
                  (!p->was_airborne || p->skimming) &&
                  bottom > p->ground && bottom <= p->ground+512;
    if (top > p->pelvis.y+1024) top = p->pelvis.y+1024;
    if (!in_air || bottom < p->ground) bottom = p->ground;
    ehr_vec at = ehr_stage_clip(stage,p->pelvis,bottom,top,&wall);
    int support = ehr_stage_floor(stage,at.x,at.z,bottom+EHR_RADIUS,INT32_MIN);
    /* A throw or a high jump can skip both probes of a finite wall.
     * Keep the tangential step where possible and never invent a floor
     * outside the course. */
    if (support == INT32_MIN) {
        int sx = ehr_stage_floor(stage,at.x,p->footing.z,bottom+EHR_RADIUS,INT32_MIN);
        int sz = ehr_stage_floor(stage,p->footing.x,at.z,bottom+EHR_RADIUS,INT32_MIN);
        if (sx != INT32_MIN) {
            at.z = p->footing.z;
            support = sx;
        } else if (sz != INT32_MIN) {
            at.x = p->footing.x;
            support = sz;
        } else {
            at.x = p->footing.x;
            at.z = p->footing.z;
            support = p->ground;
        }
    }
    p->last_ground = p->ground;
    p->stride = minus(at,p->footing);
    p->footing = at;
    ehr_vec offset = minus(at,p->pelvis);
    if (!in_air && support < p->ground && p->state != EHR_DESCENDING) {
        p->landing = support;
        ++p->drop;
    } else {
        p->ground = support;
        p->drop = 0;
    }
    int jumping = p->state == EHR_JUMPING || p->air_attack || jumping_strike(p);
    p->touchdown = jumping && in_air && bottom < p->ground;
    if (p->touchdown || p->skimming)
        offset.y = p->ground-bottom;
    else if ((jumping || p->state == EHR_DESCENDING) &&
             p->origin.y < p->ground)
        offset.y = p->ground-p->origin.y;
    if ((p->state == EHR_REELING || (p->state == EHR_GETTING_UP && p->breakfall)) && p->origin.y < p->ground)
        offset.y = p->ground-p->origin.y;
    /* US EZ00 0x80091568. During the release window of a shove the
     * victim can hit the ropes before the paired motion finishes. */
    int shoved = p->state == EHR_GRAPPLING && d->grapple.lead != side &&
                 p->action.wall_start && p->tick+1 >= p->action.wall_start &&
                 (!p->action.wall_end || p->tick+1 < p->action.wall_end);
    int falling = (p->state == EHR_FALLING && p->windup != THROW_WINDUP) ||
                  p->state == EHR_STUMBLING || shoved;
    if (p->grounded && p->origin.y < p->ground && (falling ||
        (p->state == EHR_GRAPPLING && d->grapple.lead != side && d->grapple.victim.toss))) {
        p->pelvis.y += p->ground-p->origin.y;
        p->origin.y = p->ground;
    }
    if (falling) {
        if (wall) p->wall = wall;
        if (p->wall && !p->bounced) {
            /* US EZ00 0x800915ac, 0x80091918. A hard sliding
             * collision can relaunch a fighter from the ground. */
            /* +36e0/+36e8 measure hip travel before wall correction.
             * The landing pose can move farther than the air velocity. */
            int x = p->stride.x-offset.x, z = p->stride.z-offset.z;
            int sliding = sliding_stumble(p);
            int hard = (p->grounded || sliding) && (p->action.kind == 40 || p->action.kind == 41) &&
                       (int64_t)x*x + (int64_t)z*z >= 0x1800;
            if (hard) {
                p->elevation = 70;
                p->knockback = (ehr_vec){0};
                p->next = ehr_u16(d->responses + 54*32 + (p->action.kind == 41 ? 16 : 0));
                p->response = EHR_FALLING;
            }
            if (p->life && (hard || !p->grounded)) p->life = p->life > 5 ? p->life-5 : 1;
        }
    }
    /* US EZ00 0x80031be8, 0x80032784. A correction against a rope
     * slows steering for the first four ticks after contact. */
    if (offset.x || offset.z) p->wall_ticks = 4;
    else if (p->wall_ticks) --p->wall_ticks;
    /* 0x8004d924 saves the clipped root before the impact or cord
     * advances it. It can differ from the root of the visible pose. */
    p->anchor = p->origin = plus(p->origin,offset);
    p->pelvis = plus(p->pelvis,offset);
    p->post = plus(p->post,offset);
    /* US EZ00 0x80091f28 moves the nearby partner horizontally as
     * well. Option 8b bit 5 frees the recipient from this correction. */
    ehr_combatant *q = &d->player[1-side];
    const ehr_combatant *lead = d->player+d->grapple.lead;
    if (p->state == EHR_GRAPPLING && q->state == EHR_GRAPPLING &&
        (!d->grapple.side_strike || lead->tick+1 < lead->action.release) &&
        d->stance_distance < 0x666 && (!q->action.split_tick || q->tick+1 < q->action.split_tick)) {
        offset.y = 0;
        q->origin = plus(q->origin,offset);
        q->pelvis = plus(q->pelvis,offset);
    }
    if (p->impact) {
        static const int impulse[] = {0,256,40,20};
        ehr_vec v = turn(0,impulse[p->impact],p->impulse_yaw);
        p->origin = minus(p->origin,v);
        p->pelvis = minus(p->pelvis,v);
        if (++p->impact == 4) p->impact = 0;
    }
}

static void focus(ehr_duel *d) {
    for (unsigned j = 0; j < 2; ++j) d->player[j].heading = opponent_heading(d,j);
}

/* A visible countdown and a quick start go through identical stance
 * and neck tracking steps. Never consume gameplay input in the lead-in. */
static int idle_step(ehr_duel *d) {
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        p->tick = d->lead % p->action.clip.ticks;
        if (!d->lead) p->origin.y = d->stage.spawn_y[i];
        if (!pose(d,p,&d->player[1-i],p->stance,0,0,p->actor.yaw,0)) return 0;
        p->pelvis = p->pose.bone[2].origin;
        if (!d->lead) {
            p->pelvis.y += p->ground-p->origin.y;
            p->origin.y = p->ground;
        }
    }
    if (!d->lead) {
        /* The stance and the angle to the other fighter can differ
         * even before either player moves, as on Train and Hong Kong. */
        ehr_focus_start(&d->framing,&d->stage,d->player[0].pelvis,d->player[1].pelvis);
    }
    /* Ready freezes the pad. Idle poses still move both hips. */
    focus(d);
    ++d->lead;
    return 1;
}

/* A vertical blank can occur during the first draw of a new round.
 * This repeats the pose without decrementing 0x800f6c9c. Use observed
 * US timings for the recorded Dome outfits and the arena sweep. */
static int repeat_ready(unsigned stage, unsigned one, unsigned two) {
    if (stage == EHR_DOME) {
        static const unsigned pairs[][2] = {
            {186,126}, {162,132}, {180,198}, {138,168}, {210,174},
            {216,156}, {222,234}, {192,204}, {204,192}
        };
        for (size_t i = 0; i < sizeof pairs / sizeof pairs[0]; ++i)
            if (one == pairs[i][0] && two == pairs[i][1]) return 1;
    }
    return stage == EHR_AIRSHIP || stage == EHR_HONG_KONG ||
           stage == EHR_TRAIN || stage == EHR_ELEVATOR;
}

int ehr_duel_prepare(ehr_duel *d, const ehr_catalog *assets, ehr_bytes data,
                     const ehr_motion_tables *tables, const ehr_costume *one, const ehr_costume *two,
                     unsigned stage, const ehr_duel *previous) {
    if (!d || !assets || !tables || !one || !two) return 0;
    /* The first look target is the other player's last pose. Django
     * resets the root at the origin and rebuilds the neck from the old
     * spine rotation. Save his jaw and limb channels before clearing
     * the duel, which can also be the preceding round. */
    ehr_vec hip = {0}, neck = {0};
    int16_t saved[2][5] = {{0}};
    if (previous) {
        const ehr_combatant *opponent = &previous->player[1];
        if (two->rig.quadruped)
            neck = ehr_rig_reset_neck(&two->rig,&opponent->targets);
        else {
            hip = opponent->pose.bone[2].origin;
            neck = opponent->pose.bone[46].origin;
        }
        for (unsigned i = 0; i < 2; ++i)
            memcpy(saved[i],previous->player[i].targets.rotation+57,sizeof saved[i]);
    }
    memset(d,0,sizeof *d);
    d->subsequent = previous != NULL;
    if (!ehr_stage_read(assets,data,stage,&d->stage)) return 0;
    d->tables = tables;
    d->data = data;
    d->clock = EHR_ROUND_TICKS;
    d->winner = -1;
    d->ready_hold = previous && repeat_ready(stage,one->mesh.record,two->mesh.record);
    d->framing.eye.z = 4096;
    if (!ehr_contact_read(data,&one->rig,&two->rig,&d->volumes) ||
        !ehr_actions_open(assets,293,&d->common)) return 0;
    d->responses = data.data + (0xd2874 - EHR_EZ_DATA_OFFSET);
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        p->costume = i ? two : one;
        if (p->costume->rig.quadruped)
            memcpy(p->targets.rotation+57,saved[i],sizeof saved[i]);
        unsigned id = p->costume->mesh.character;
        unsigned bank = fighter_bank(id);
        if (bank == 3 && !d->staff.data) {
            ehr_asset animation;
            if (!ehr_catalog_read(assets,454,&animation)) return 0;
            d->staff = animation.bytes;
        }
        if (!bank || bank > 17 || bank == 5 || !ehr_actions_open(assets,294+bank,&p->actions))
            return 0;
        p->life = p->trail = EHR_LIFE;
        p->hit_interval = 60;
        /* US EZ00 0x80034acc selects the base or charged cost by fighter. */
        p->meter = EHR_METER;
        p->cost = data.data[0xcedcc - EHR_EZ_DATA_OFFSET + bank];
        p->weight = ehr_u16(data.data + (0xd856c - EHR_EZ_DATA_OFFSET) + 2*bank);
        p->weapon_mode = 1;
        if (!p->weight || p->weight > 512) return 0;
        p->ready = slot(p,EHR_READY);
        p->stance = slot(p,EHR_BASE_STANCE);
        for (unsigned n = 0; n < (p->costume->rig.quadruped ? 1u : 2u); ++n) {
            if (!load(d,p,slot(p,EHR_FLOOR+n),EHR_PRONE)) return 0;
            p->floor[n] = p->action.first;
        }
        if (!load(d,p,p->stance,EHR_STANDING)) return 0;
        p->tracking = (ehr_tracking){4095,0};
        p->actor.yaw = d->stage.yaw[i];
        p->heading = p->actor.yaw&4095;
        p->in_front = 1;
        p->footing = p->anchor = p->origin = d->stage.spawn[i];
        p->last_ground = p->ground = p->origin.y;
    }
    d->player[1].pose.bone[2].origin = hip;
    d->player[1].pose.bone[46].origin = neck;
    /* Initial emitter phases in a fresh US Versus round. */
    d->emitter[0] = -89;
    d->emitter[1] = -82;
    d->emitter[2] = 455;
    d->phase = (EHR_LEAD_IN+1)&1;
    return idle_step(d);
}

int ehr_duel_start(ehr_duel *d, const ehr_catalog *assets, ehr_bytes data,
                   const ehr_motion_tables *tables, const ehr_costume *one, const ehr_costume *two,
                   unsigned stage) {
    if (!ehr_duel_prepare(d,assets,data,tables,one,two,stage,NULL)) return 0;
    while (d->lead < EHR_LEAD_IN) if (!idle_step(d)) return 0;
    return 1;
}

int ehr_duel_match_step(ehr_duel *d, unsigned pad1, unsigned pad2, unsigned points[2], unsigned target) {
    if (!ehr_duel_step(d,pad1,pad2)) return 0;
    /* US EZ00 0x800199d8, 0x80019d54. Score the verdict on the
     * following tick. A late hit cannot change the point. */
    if (d->finish == 2) {
        if (d->winner != 1) ++points[0];
        if (d->winner != 0) ++points[1];
        d->final_round = points[0] >= target || points[1] >= target;
    }
    return 1;
}

int ehr_duel_step(ehr_duel *d, unsigned pad1, unsigned pad2) {
    if (!d || !d->tables) return 0;
    d->event[0] = d->event[1] = EHR_NO_EVENT;
    if (d->lead < EHR_LEAD_IN) {
        /* A held button on the first live tick is not a new press.
         * Directions and Guard can still be held through Ready. */
        d->player[0].input = pad1;
        d->player[1].input = pad2;
        if (d->ready_hold) {
            d->ready_hold = 0;
            return 1;
        }
        return idle_step(d);
    }
    if (d->finish >= EHR_MATCH_HOLD) return 1;
    /* US EZ00 0x80019688 and 0x8001b048. Inspect the last contact
     * before decrementing the clock. A KO on zero still wins by KO.
     * The first live pose has the full clock, as does the lead-in. */
    if (d->winner < 0 && d->elapsed) {
        unsigned a = d->player[0].life, b = d->player[1].life;
        if (!a || !b || !d->clock) {
            d->winner = a > b ? 0 : b > a ? 1 : 2;
            d->timed_out = a && b;
        }
        if (d->clock) --d->clock;
    }
    int coupled[2];
    unsigned last[2], plant[2];
    /* 0x8008c9b8 samples the pelvis before the next animation step. */
    const ehr_vec targets[2] = {d->player[0].pelvis,d->player[1].pelvis};
    int old_yaw[2], was_low[2], relative[2];
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        /* 0x80033308 latches the air flag after contacts. A hit on
         * the first tick off the ground still uses a standing reaction. */
        int dive = p->state == EHR_STRIKING && diving(&p->action) &&
                   p->tick+1 >= p->action.air[1] && p->tick+1 <= p->action.air[3];
        /* US EZ00 0x80032d44 and 0x80052d04. The reaction table
         * uses the preceding pose's half-duck bit, including on the
         * first tick of a crouching attack. */
        p->was_crouched = ehr_duel_crouched(p);
        /* 0x80032044 tests world slots +30c and +38c. Even a reel
         * without vertical velocity can lift both ankles off the floor.
         * 0x80033308 latches that result for the next contact pass. */
        int aloft = !p->costume->rig.quadruped &&
                    p->pose.bone[10].origin.y >= p->ground+491 &&
                    p->pose.bone[18].origin.y >= p->ground+491;
        p->was_airborne = p->actor.absolute_y || dive || aloft ||
            (p->state == EHR_FALLING && !p->grounded && !p->windup);
        if (p->floor_lock) --p->floor_lock;
        coupled[i] = d->grapple.next || p->state == EHR_GRAPPLING;
        last[i] = p->action.id;
        relative[i] = p->action.commands.data[0] & 0x20;
        const ehr_clip *clip = &p->action.clip;
        /* US EZ00 0x8004a144 returns no new ankle past the final
         * marker. An accelerated duck can skip that marker entirely.
         * Keep the most recently sampled plant until the clip changes. */
        unsigned marks = plant_count(clip);
        if (marks && p->tick <= (clip->aux[marks-1]&255u))
            p->plant = planted_foot(clip,p->tick);
        plant[i] = p->plant;
        old_yaw[i] = p->actor.yaw;
        /* 0x8004adf0 tests the flag on both sides of a transition
         * before blending the ankles. Save it before loading a pair. */
        was_low[i] = (p->state == EHR_STRIKING && (ehr_u16(p->action.commands.data)&0x4000)) ||
                     (p->state == EHR_GETTING_UP && p->action.kind == 38);
        unsigned pad = live_pad(d,p) ? (i ? pad2 : pad1) : 0;
        /* The four-button arcade layout has no dedicated jump key. */
        if (!blade(p) && (!(p->input&EHR_POWER) || (p->opening_time && p->opening_key == EHR_POWER)) &&
            (pad & (EHR_GUARD|EHR_POWER)) == (EHR_GUARD|EHR_POWER))
            pad = (pad & ~(EHR_GUARD|EHR_POWER)) | EHR_LEAP;
        p->guard_stride = p->state == EHR_RUNNING && (p->input&EHR_GUARD);
        p->restart = p->state == EHR_RUNNING && direction(p->input) < 0 &&
                     direction(pad) >= 0;
        p->high_history = ((p->high_history<<1) | !!(p->input&EHR_HIGH)) & 4095;
        p->low_history = ((p->low_history<<1) | !!(p->input&EHR_LOW)) & 4095;
        p->power_history = ((p->power_history<<1) | !!(p->input&EHR_POWER)) & 4095;
        p->pressed = pad & ~p->input;
        p->step_index = direction(p->input) >= 0 && direction(pad) >= 0 ?
                        (p->step_index+1)&15 : 0;
        memmove(p->pad_history+1,p->pad_history,sizeof p->pad_history-1);
        p->pad_history[0] = pad & (EHR_LEFT|EHR_RIGHT|EHR_UP|EHR_DOWN);
        p->input = pad;
        if (p->buffer_time && !--p->buffer_time) p->buffered = 0;
        unsigned moves = p->pressed & (EHR_HIGH|EHR_LOW|EHR_LEAP|EHR_POWER);
        if (p->state == EHR_JUMPING && p->action.air && p->tick+2 < p->action.air[1])
            moves &= ~EHR_POWER;
        if (moves &&
            (p->state != EHR_REELING || p->tick >= p->stun)) {
            p->buffered = moves | (pad & EHR_GUARD);
            p->buffer_time = p->state == EHR_DEFLECTING || p->state == EHR_RECOILING ? 12 :
                             p->state == EHR_CASTING ? 12 : p->state == EHR_STRIKING ? 11 : 6;
        }
    }
    /* The attacker's input window can open before the victim's clip ends. */
    unsigned lead = d->grapple.lead;
    ehr_combatant *attacker = d->player+lead;
    if (attacker->state == EHR_GRAPPLING && attacker->action.kind == 24 &&
        attacker->buffered && attacker->action.release && attacker->tick+1 >= attacker->action.release) {
        if (!release_actor(d,attacker,&d->grapple.attack)) return 0;
        coupled[lead] = 0;
    }
    if ((coupled[0] || coupled[1]) && !advance_grapple(d)) return 0;
    for (unsigned n = 0; n < 2; ++n) {
        unsigned i = d->grapple.attack.partner && !d->grapple.lead ? 1-n : n;
        ehr_combatant *p = &d->player[i];
        p->frozen = !coupled[i] && !p->next && !p->pause_delay && p->pause_length;
        if (p->frozen) {
            if ((d->elapsed&1) == d->phase && p->trail > p->life) --p->trail;
            --p->pause_length;
            continue;
        }
        if (p->hit_interval < 60) ++p->hit_interval;
        if (p->pause_delay) --p->pause_delay;
        int front = ((p->heading-facing_yaw(p)+3072)&2048) != 0;
        int moving = p->state == EHR_WALKING || p->state == EHR_RUNNING;
        if (!coupled[i] && !decide(d,i)) return 0;
        /* 0x80033454 counts the last two wall samples together. */
        if (p->wall_ticks < 3) p->wall_pressure = 0;
        else if (p->wall_pressure < 5) ++p->wall_pressure;
        if (p->run_window) --p->run_window;
        if ((p->state == EHR_WALKING || p->state == EHR_RUNNING) && direction(p->input) >= 0) {
            p->step_history[p->step_index] = p->direction;
            unsigned bit = 1u << p->step_index;
            p->step_moving = (p->step_moving & ~bit) | (moving ? bit : 0);
            if (p->state == EHR_RUNNING) p->run_window = 4;
        }
        /* US EZ00 0x800339fc and 0x80033be0 use the previous
         * relative mask to choose the stance on the following tick. */
        p->in_front = front;
        /* US 0x80037218 starts a queued pivot before either pose
         * is solved. The pivot and the run out of a roll both clear
         * the old root in X/Z at 0x8002e95c, changing the gaze target. */
        if (relative[i] && !p->tick && ((p->state == EHR_TURNING && p->recover) ||
            (p->state == EHR_RUNNING && p->action.immediate)))
            p->pose.bone[2].origin.x = p->pose.bone[2].origin.z = 0;
    }
    for (unsigned n = 0; n < 2; ++n) {
        unsigned i = d->grapple.attack.partner && !d->grapple.lead ? 1-n : n;
        ehr_combatant *p = &d->player[i];
        if (p->frozen) continue;
        int entering = last[i] != p->action.id ||
                       /* Chaining a roll can select the same clip again. */
                       (p->state == EHR_GETTING_UP && p->action.turn_after && p->tick == p->entry_tick) ||
                       (!p->tick && (p->state == EHR_ARMED || p->state == EHR_STRIKING ||
                        (p->state == EHR_PRONE && p->floor_lock == 1) ||
                        p->state == EHR_BEAST_MOVE ||
                        p->state == EHR_CHARGING ||
                        (p->state == EHR_WALKING && p->action.id == slot(p,EHR_START_WALK+p->walk_way)) ||
                        (p->state == EHR_GETTING_UP && p->action.kind == 38) ||
                        p->action.id == DJANGO_HURT || p->action.id == DJANGO_FALL));
        if (!pose(d,p,&d->player[1-i],last[i],plant[i],entering,old_yaw[i],was_low[i])) return 0;
        if (p->contact && ehr_action_rearm(&p->action,p->tick+1)) p->contact = 0;
        if ((d->elapsed&1) == d->phase && p->trail > p->life) --p->trail;
        unsigned previous = p->weapon ? p->weapon_mode : 0;
        /* An interruption skips the old action's put-away command. Drop
         * the mesh and its contact volumes on the first reaction tick. */
        int caught = p->state == EHR_GRAPPLING && p->action.kind == 7 &&
                     p->costume->mesh.character == VINCENT;
        if ((caught && p->tick == 1) || (!caught && !p->tick &&
            (p->state == EHR_REELING || p->state == EHR_FALLING ||
             p->state == EHR_STUMBLING || p->state == EHR_TETHERED ||
             p->state == EHR_GRAPPLING || p->state == EHR_STANDING))) {
            p->weapon = 0;
            p->weapon_mode = 1;
        }
        /* US EZ00.EXE 0x8002e360. A hit interrupts the weapon
         * before the six-tick charge. An ordinary sheathe runs
         * after it. The phase survives a return to empty hands. */
        if (blade(p) && ++p->drain >= 6) {
            p->drain = 0;
            spend(p,1);
        }
        /* US EZ00 0x8002e8f8, 0x8002ef40. The C3 contact mode
         * resets on entry even when the weapon remains visible. */
        if (entering) p->weapon_mode = 1;
        ehr_action_weapon(&p->action,p->tick+1,&p->weapon,&p->weapon_mode);
        unsigned id = p->costume->mesh.character;
        if (p->actor.transformed) p->form = 1;
        else if (p->weapon) p->form = id == SEPHIROTH && p->weapon_mode == 2 ? 2 : 1;
        else if (id == GODHAND && p->form) p->form = 2;
        else p->form = 0;
        if (p->form >= p->costume->mesh.parts) p->form = 0;
        unsigned weapon = p->weapon ? p->weapon_mode : 0;
        if (weapon != previous) {
            if (!ehr_contact_equip(d->data,i,fighter_bank(id),weapon,&d->volumes)) return 0;
        }
    }
    /* US EZ00 0x80033a74. Select next tick's stance using the distance
     * from the start of this tick, before separating the new poses. */
    d->stance_distance = fighter_distance(d);
    ehr_collision before = d->collision;
    if (!separate(d)) return 0;
    /* US EZ00 0x80019688. A verdict uses the previous poses.
     * Attacks and throws can still connect during the countdown,
     * without changing which player won the point. */
    if (d->winner >= 0) {
        ++d->finish;
        if (d->finish == 1 && d->timed_out) d->event[0] = EHR_TIME;
    }
    if (d->winner < 0 || d->timed_out) {
        ehr_combatant *q = &d->player[1-d->grapple.lead];
        if (q->state == EHR_GRAPPLING) {
            unsigned damage = ehr_action_damage(&q->action,q->tick+1);
            if (damage) {
                q->life = q->life > damage ? q->life - damage : 0;
                d->event[d->grapple.lead] = q->life ? EHR_HIT : EHR_KO;
            }
        }
        for (unsigned i = 0; i < 2; ++i) for (unsigned j = 0; j < EHR_SHOTS; ++j)
            if (d->shot[i][j].flash) --d->shot[i][j].flash;
        mines(d,targets);
        clash(d);
        for (unsigned i = 0; i < 2; ++i) {
            if (d->player[i].frozen) continue;
            if (!power(d,i)) return 0;
            ehr_combatant *attacker = d->player+i;
            if (attacker->action.cycles && attacker->tick+1 == attacker->action.prepare)
                attacker->contact = 0;
        }
    } else {
        /* After a knockout, release the cords and finish any
         * projectile flashes. Physical attacks can still connect. */
        for (unsigned i = 0; i < 2; ++i) for (unsigned j = 0; j < EHR_SHOTS; ++j) {
            ehr_projectile *s = &d->shot[i][j];
            s->duration = 0;
            if (s->flash) --s->flash;
        }
    }
    /* The two contact masks are captured before applying priority.
     * Keep the previous joint through startup. The defender may
     * still need it to settle onto the floor after the last hit. */
    int hit[2] = {0,0};
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *a = d->player+i;
        if (!a->frozen && (a->state == EHR_STRIKING || a->state == EHR_GETTING_UP) &&
            a->contact != 1 &&
            a->tick+1 >= a->action.start && a->tick+1 < a->action.finish) {
            hit[i] = touch(d,&before,i);
        }
    }
    if (hit[0] && hit[1]) {
        int priority = ehr_action_priority(&d->player[0].action,&d->player[1].action);
        if (priority > 0) hit[1] = 0;
        if (priority < 0) hit[0] = 0;
    }
    for (unsigned i = 0; i < 2 && !d->grapple.next; ++i) {
        if (hit[i]) impact(d,i);
    }
    /* US EZ00 0x80033160. Clear after resolving contact. A hit on
     * the last stun tick still receives the discount. An unfinished
     * knockdown or a delayed rise keeps the combo alive. */
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = d->player+i;
        const ehr_combatant *v = d->player+1-i;
        if (hit[i] && (d->event[i] == EHR_HIT || d->event[i] == EHR_KO)) continue;
        if (v->state == EHR_FALLING || v->state == EHR_STUMBLING ||
            (v->state == EHR_REELING && v->action.id != BREAK_HOLD &&
             (v->tick < v->stun || (v->action.commands.data[0] == 0x29 &&
                                    (v->action.commands.data[3]&2))))) continue;
        p->combo_hits = p->air_hits = 0;
    }
    for (unsigned i=0; i<2; ++i) displace(d,i);
    /* A newly spawned bolt targets the displaced pelvis. A hit from
     * the previous bolt can move it even on the same tick. */
    for (unsigned i=0; i<2; ++i) for (unsigned j=0; j<EHR_SHOTS; ++j) {
        ehr_projectile *s = &d->shot[i][j];
        if (s->duration && !s->age && sword(s->source)) rain(d,i,s);
    }
    ehr_focus_step(&d->framing,d->player[0].pelvis,d->player[1].pelvis,d->player[0].origin.y);
    focus(d);
    /* Aim uses the solved skeleton. A pull moves the origin for the next
     * tick without changing this tick's joint transforms or separation. */
    for (unsigned i = 0; i < 2; ++i) {
        ehr_projectile *s = &d->shot[i][0];
        ehr_combatant *q = &d->player[1-i];
        if (s->pulling) {
            q->origin = plus(q->origin,minus(s->origin,q->pelvis));
            q->pelvis = s->origin;
            s->pulling = 0;
        } else if (q->state == EHR_TETHERED && q->origin.y != q->ground) {
            q->pelvis.y += q->ground-q->origin.y;
            q->origin.y = q->ground;
        }
    }
    ++d->elapsed;
    return 1;
}
