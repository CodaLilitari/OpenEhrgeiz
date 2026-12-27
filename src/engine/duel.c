/* Native two-player combat. See docs/native-versus.md for the supported rules.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "duel.h"
#include "numeric.h"
#include <string.h>
#include <stdlib.h>

enum {
    STOP_FRONT = 0x5142, STOP_SIDE = 0x520a, INTERRUPT = 0x4faa, FALL = 0x4f12,
    BLAST = 0x4f17, BOUNCE = 0x4fa3, DOWN = 0x4f01, PARRY_LOW = 0x4ff2,
    DJANGO_HURT = 0x67b7, DJANGO_FALL = 0x67b3, DJANGO_DOWN = 0x6786,
    BEAST_IDLE = 0x6190, REVERT = 0x618d, BLADE_CHARGE = 0x63d0,
    YOYO_CAST = 0x5fb6, YOYO_WAIT = 0x5faf, YOYO_END = 0x5fb8, PULLED = 0x5275
};

enum { HAN = 1, GODHAND = 2, LEE = 3, SASUKE = 6, DOZA = 7, YOKO = 8,
       CLOUD = 10, TIFA = 11, DJANGO = 12, SEPHIROTH = 13, YUFFIE = 16, VINCENT = 17, ZACK = 19 };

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

static unsigned slot(const ehr_combatant *p, unsigned i) {
    return ehr_action_slot(&p->actions, i);
}

static int load_from(const ehr_duel *d, ehr_combatant *p, const ehr_actions *bank,
                     unsigned id, ehr_state state) {
    if (!id || !ehr_action_load(d->tables, bank, &d->common, id, &p->action)) return 0;
    p->tick = p->contact = p->skip_recovery = p->low_bounce = 0;
    if (state != EHR_FALLING && state != EHR_PRONE) p->grounded = p->bounced = p->wall = 0;
    p->pause_delay = p->pause_length = 0;
    if (id == BEAST_IDLE || id == p->stance) p->idle = p->action.first;
    p->state = state;
    return 1;
}

static int load(const ehr_duel *d, ehr_combatant *p, unsigned id, ehr_state state) {
    return load_from(d,p,&p->actions,id,state);
}

static int paired(ehr_duel *d, unsigned id) {
    /* Both clips belong to the attacking bank, even when the victim
     * has no corresponding action. Keep each fighter's own rig. */
    ehr_grapple *g = &d->grapple;
    ehr_combatant *p = &d->player[g->lead], *q = &d->player[1-g->lead];
    g->release_grip = !g->special && p->action.kind == 8 && p->action.id != id;
    if (!load(d,p,id,EHR_GRAPPLING) || !ehr_action_pair(&p->action,1,&g->attack) ||
        !load_from(d,q,&p->actions,g->attack.partner,EHR_GRAPPLING) ||
        !ehr_action_pair(&q->action,0,&g->victim)) return 0;
    p->next = q->next = p->buffered = q->buffered = p->impact = q->impact = 0;
    g->next = 0;
    return 1;
}

static int release_actor(const ehr_duel *d, ehr_combatant *p, const ehr_pairing *move) {
    p->actor.yaw = (p->actor.yaw + move->turn)&4095;
    if (move->floor) return load(d,p,slot(p,move->floor),EHR_PRONE);
    return load(d,p,p->stance,EHR_STANDING);
}

static int advance_grapple(ehr_duel *d) {
    ehr_grapple *g = &d->grapple;
    ehr_combatant *p = &d->player[g->lead], *q = &d->player[1-g->lead];
    g->lift = p->pose.bone[2].origin.y - p->targets.point[0].y;
    if (g->next) {
        g->hands.start = q->pose.bone[44].origin;
        return paired(d,g->next);
    }
    /* The shared hold lasts one tick before the character-specific
     * release. A branch can take the pair directly into a second throw. */
    int lead = p->state == EHR_GRAPPLING;
    if (lead && p->action.kind == 8) return paired(d,slot(p,g->special ? EHR_SLAM : EHR_THROW));
    if (lead && g->attack.branch && p->tick+1 == g->attack.branch_tick) {
        g->yaw = (g->yaw+g->attack.turn)&4095;
        p->actor.yaw = g->yaw;
        return paired(d,g->attack.branch);
    }
    if (lead && ++p->tick >= p->action.clip.ticks) {
        if (g->attack.next) return paired(d,g->attack.next);
        if (!release_actor(d,p,&g->attack)) return 0;
    }
    if (q->state != EHR_GRAPPLING) return 1;
    if (++q->tick >= q->action.clip.ticks) return release_actor(d,q,&g->victim);
    unsigned damage = q->tick+1 == g->victim.hit ? g->attack.damage : 0;
    if (damage && d->winner < 0) {
        q->life = q->life > damage ? q->life - damage : 0;
        d->event[g->lead] = q->life ? EHR_HIT : EHR_KO;
    }
    return 1;
}

enum { GRAVITY = 677 };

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

static void launch_velocity(const ehr_duel *d, ehr_combatant *p, ehr_vec v, int speed, int drag) {
    resistance(d,p,v,speed,drag);
    p->grounded = p->fraction = p->wall = p->bounced = 0;
}

static void drift(ehr_combatant *p) {
    p->remainder = plus(p->remainder,p->flight);
    p->origin.x += (int)ehr_down(p->remainder.x,6);
    p->origin.z += (int)ehr_down(p->remainder.z,6);
    p->remainder.x &= 63;
    p->remainder.z &= 63;
}

static int launch(const ehr_duel *d, ehr_combatant *p) {
    ehr_bytes config = p->action.commands;
    if (config.length < 8 || !config.data[3]) return 0;
    int duration = config.data[3], target = p->ground + ehr_s16(ehr_u16(config.data+4));
    int speed = duration*GRAVITY*(int)p->elevation/200;
    if (!speed) return 0;
    int height = p->pelvis.y - target;
    speed -= (int)((int64_t)height*64*GRAVITY/speed/2);
    speed = speed*80/((int)p->weight/13 + 73);
    p->origin = p->pelvis;
    p->origin.y += (int)ehr_down(speed,7);
    ehr_vec v = {p->knockback.x*64,0,p->knockback.z*64};
    int drag = (GRAVITY*12517) >> 16;
    launch_velocity(d,p,v,speed,drag);
    return 1;
}

/* US EZ00 0x80033fd4. The flight clock uses the preceding solved pelvis,
 * with the same quantized square root as the skeleton. */
static int landing_time(const ehr_combatant *p, int target) {
    int64_t s = GRAVITY/2 - p->lift;
    int64_t h = p->pelvis.y - target;
    int64_t n = ehr_down(s*s + h*128*GRAVITY,20);
    int root = n > 0 ? ehr_sqrt_q6((unsigned)n) : 0;
    return (int)ehr_down(((int64_t)root*16 - s)*4096/GRAVITY + 4095,12);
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
        v.x -= (int)ehr_down(v.x,4);
        v.z -= (int)ehr_down(v.z,4);
        return v;
    }
    int yaw = p->actor.yaw;
    /* The pad reader widens each side sector with a bias when facing
     * across the screen (US EZ00 0x80036cfc). */
    int side = (d->stage.angle-yaw)&2047;
    int bias = side >= 524 && side <= 772 ? -250 :
               side >= 1275 && side <= 1523 ? 250 : 0;
    int snapped = yaw + ((dir+d->stage.angle-yaw-bias+256)&3584);
    ehr_vec next = minus(v,turn(0,9*64,snapped));
    int speed = air_speed(next);
    return speed <= (81*81 >> 10) || speed <= air_speed(v) ? next : v;
}

/* Free jumps hold the airborne pose until the remaining animation can
 * reach its landing key in time. Vertical motion keeps the 1/64 residual. */
static int leap(const ehr_duel *d, ehr_combatant *p) {
    ehr_bytes c = p->action.commands;
    int extended = p->action.id == slot(p,EHR_LONG_JUMP);
    unsigned offset = extended ? 20 : 12;
    if (c.length < offset+6) return 0;
    const uint8_t *key = c.data+offset;
    if (key[0] != 0x0b || !key[1] || key[1] >= key[2] || key[2] >= key[3] ||
        key[3] > p->action.clip.ticks) return 0;
    unsigned start = key[1]-1, hold = key[2]-1, land = key[3]-1;
    /* The jump clock uses the previous solved floor sample. This gives
     * a fighter one final pose as they sail past a platform edge. */
    int target = p->last_ground + ehr_s16(ehr_u16(key+4));
    /* Switching clips retains the launch timing and charge from slot 45. */
    if (!extended && !p->tick) {
        p->jump_ticks = (int)(land-start+1);
        p->charge = 0;
    } else if (p->tick < start && (p->input&EHR_LEAP)) ++p->charge;
    if (p->tick < start || p->tick > land) return 1;
    if (p->tick == start) {
        int ticks = p->jump_ticks;
        if (!ticks) return 0;
        int speed = (target-p->pelvis.y)/ticks + 5*(ticks+1);
        int gain = 1024 + 133*((int)p->charge > 2 ? (int)p->charge-2 : 0);
        speed = speed*gain/1024;
        p->origin = p->pelvis;
        p->origin.y += speed;
        /* US EZ00 0x80026d88. A running take-off uses the faster
         * stride. A direction pressed together with jump starts at rest. */
        int stride = p->running_jump ? 81 : 54;
        ehr_vec v = p->direction < 0 ? (ehr_vec){0} : turn(0,-64*stride,p->direction);
        int fraction = p->fraction;
        launch_velocity(d,p,air_control(d,p,v),speed*64,GRAVITY*3/4);
        p->fraction = fraction;
    } else {
        p->flight = air_control(d,p,p->flight);
        steer(p,p->heading,64);
        int remaining = (int)(land+1 - p->tick);
        int ticks = p->touchdown ? 0 : landing_time(p,target);
        if (ticks > remaining && p->tick > hold) --p->tick;
        else if (ticks < remaining && ticks < 2) {
            /* A jump to a landing key over four frames ahead cancels
             * the automatic blend to idle (US EZ00 0x80031098). */
            p->skip_recovery = remaining > 4;
            p->tick = land;
        }
        p->lift -= GRAVITY;
    }
    int dy = p->lift + p->fraction;
    if (!p->touchdown) {
        p->fraction = dy & 63;
        p->origin.y += (int)ehr_down(dy,6);
    }
    if (p->tick == land || (p->origin.y <= target && p->lift <= 0)) {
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
            resistance(d,p,p->flight,0,GRAVITY*3/4);
        } else p->origin.y = p->ground + (int)(ehr_down(dy,6) - ehr_down(p->lift+GRAVITY,6));
        p->lift = 0;
    } else p->actor.absolute_y = 1;
    drift(p);
    return 1;
}

/* Running over a ledge starts a short airborne clip after the first
 * unsupported step. Its command gives the last floating pose and the
 * landing pose. A long drop holds the former while gravity catches up. */
static int descend(ehr_combatant *p) {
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
    if (landing_time(p,target) <= 1) p->tick = land;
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

static unsigned floor_damage(const ehr_combatant *p) {
    if (!p->life || p->action.commands.length < 8) return 0;
    int time = landing_time(p,p->ground + ehr_s16(ehr_u16(p->action.commands.data+4)));
    return time < 0 || time > 50 ? 15u : (unsigned)time*3/10;
}

static int fall(const ehr_duel *d, ehr_combatant *p, int done) {
    unsigned down = p->costume->rig.quadruped ? DJANGO_DOWN : DOWN;
    if (p->action.id == BLAST && p->grounded) down = slot(p,EHR_FLOOR);
    if (p->action.id == down) {
        if (done) --p->tick;
        return 1;
    }
    if (done) return load(d,p,down,p->life ? EHR_PRONE : EHR_FALLING);
    if (p->grounded) return 1;
    if (p->wall && !p->bounced) {
        p->actor.yaw = p->wall & 4095;
        if (!load(d,p,p->costume->rig.quadruped ? DJANGO_FALL : BOUNCE,EHR_FALLING)) return 0;
        p->wall = 0;
        /* Django reuses the fall clip for the rebound. The action ID
         * alone cannot tell us whether this flight already hit a rope. */
        p->bounced = 1;
        p->lift = (int)ehr_down(p->lift,6)*64;
        p->origin.y += (int)ehr_down(p->lift,7);
        p->flight = (ehr_vec){0};
        p->landing_damage = floor_damage(p);
    }
    p->lift -= GRAVITY;
    return 1;
}

static int airborne(ehr_combatant *p) {
    if (p->action.id == DOWN || p->action.id == DJANGO_DOWN || p->grounded) return 1;
    ehr_bytes config = p->action.commands;
    if (config.length < 8) return 0;
    int target = p->ground + ehr_s16(ehr_u16(config.data+4));
    int step = p->lift + p->fraction;
    p->fraction = step & 63;
    int dy = (int)ehr_down(step,6);
    /* The entry tick of a wall collision still plays in full even if
     * the new landing plane is already above the fighter's pelvis. */
    if (p->tick && p->origin.y + dy <= target && dy < 0) {
        p->skip_recovery = config.data[2] > p->tick+4;
        p->tick = config.data[2];
        p->origin.y = p->ground + (p->origin.y < target ? 0 : dy);
        p->grounded = 1;
        p->life = p->landing_damage >= p->life ? 0 : p->life - p->landing_damage;
        p->landing_damage = 0;
    } else {
        if (p->tick >= config.data[2] && config.data[2]) p->tick = config.data[2]-1;
        p->origin.y += dy;
    }
    if (!p->grounded || p->action.id == BLAST || p->action.id == DJANGO_FALL) drift(p);
    return p->tick < p->action.clip.ticks;
}

static int in_reach(const ehr_duel *d, unsigned i) {
    const ehr_combatant *p = d->player+i;
    int bearing = abs(wrap(p->actor.yaw - p->heading));
    return (bearing < 1024 || (bearing == 1024 && p->action.id == p->ready)) &&
           d->stance_distance < 3072;
}

static int start_move(ehr_duel *d, ehr_combatant *p, unsigned id) {
    return load(d,p,id,id == slot(p,EHR_CHARGE) ? EHR_CHARGING : EHR_STRIKING);
}

static int prepare(ehr_duel *d, ehr_combatant *p, int done) {
    unsigned time = p->tick;
    unsigned id = ehr_action_follow(&p->action,time,0x1a);
    if (!id) id = ehr_action_follow(&p->action,time,0x56);
    if (!id) {
        if (!done && time+1 < p->action.prepare) return 1;
        id = slot(p,EHR_CAST);
        if (!id) return done ? load(d,p,p->stance,EHR_STANDING) : 1;
        /* A self-contained attack begins on the following tick. Commands
         * with their own firing frame start on the final preparation tick. */
        if (!done && time < p->action.prepare) {
            ehr_action release;
            if (!ehr_action_load(d->tables,&p->actions,&d->common,id,&release)) return 0;
            if (!release.fire) return 1;
        }
    }
    if (!load(d,p,id,EHR_CASTING)) return 0;
    if (p->action.damage) p->state = EHR_STRIKING;
    if (p->action.kind == 44) p->state = EHR_ARMED;
    return 1;
}

static int blade(const ehr_combatant *p) {
    unsigned id = p->costume->mesh.character;
    return p->weapon && (id == CLOUD || id == SEPHIROTH || id == ZACK);
}

/* Sword stances have their own button links, including a forced
 * sheathe at zero power and a timed return from each slash or step. */
static int armed(ehr_duel *d, unsigned i, int dir, int done) {
    ehr_combatant *p = d->player+i;
    unsigned key = 0x1a;
    if (!p->meter) key = 0xb5;
    else if (p->input&EHR_GUARD) key = 0x37;
    else if (p->buffered&EHR_POWER) key = p->costume->mesh.character == SEPHIROTH ? 1 : 0x47;
    else if (p->buffered&(EHR_LOW|EHR_HIGH)) key = p->buffered&EHR_LOW ? 2 : 0;
    else if (dir >= 0) key = 0x50 + (((unsigned)(dir - p->actor.yaw + 512) >> 10)&3);
    unsigned link = ehr_action_follow(&p->action,p->tick,key);
    if (!link && key != 0x1a) link = ehr_action_follow(&p->action,p->tick,0x1a);
    if (!link || link == p->action.id) {
        if (done || link) p->tick = 0;
        return 1;
    }
    p->buffered = p->buffer_time = 0;
    if (!load(d,p,link,EHR_ARMED)) return 0;
    if (p->action.damage) {
        p->state = EHR_STRIKING;
        d->event[i] = EHR_SWING;
    } else if (p->action.kind != 44) p->state = EHR_CASTING;
    else if (link == 0x638a || link == 0x69f7 || link == 0x6a05 || link == 0x6a19)
        p->state = EHR_RECOILING;
    return 1;
}

/* While transformed, Jo keeps the same motion bank but uses a second
 * action map embedded in the US executable. */
static unsigned beast_slot(const ehr_duel *d, unsigned index) {
    size_t base = 0xd3488 - EHR_EZ_DATA_OFFSET;
    if (index >= 528 || d->data.length < base+1056) return 0;
    return ehr_u16(d->data.data+base+2*index);
}

static int beast(ehr_duel *d, unsigned i, int dir, int done) {
    ehr_combatant *p = d->player+i;
    if (!p->meter || (p->buffered&EHR_POWER)) {
        p->buffered = p->buffer_time = 0;
        return load(d,p,REVERT,EHR_REVERTING);
    }
    if (p->buffered&(EHR_HIGH|EHR_LOW)) {
        unsigned key = p->buffered&EHR_LOW ? EHR_KICK : EHR_PUNCH;
        p->buffered = p->buffer_time = 0;
        d->event[i] = EHR_SWING;
        return load(d,p,beast_slot(d,key),EHR_STRIKING);
    }
    if (p->state == EHR_BEAST_MOVE) {
        if (dir < 0) return load(d,p,0x61b0,EHR_BEAST_STOP);
        if (done) return load(d,p,beast_slot(d,EHR_RUN),EHR_BEAST_MOVE);
        return 1;
    }
    if (dir >= 0) {
        unsigned way = ((unsigned)(dir-p->actor.yaw+256)>>9)&7;
        p->run_yaw = (dir-(int)way*512)&4095;
        return load(d,p,beast_slot(d,EHR_START_RUN+way),EHR_BEAST_MOVE);
    }
    if (done) {
        if (p->state != EHR_BEAST) return load(d,p,BEAST_IDLE,EHR_BEAST);
        p->tick = 0;
        p->transition.duration = 1;
    }
    return 1;
}

/* Select a new action or continue the old one. A contact affects the
 * health bars immediately and changes the target's motion on the next tick. */
static int decide(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i];
    unsigned id = p->action.id;
    int dir = direction(p->input), done = ++p->tick >= p->action.clip.ticks;
    if (dir >= 0) dir = (dir + d->stage.angle)&4095;
    int animal = p->costume->rig.quadruped;
    if (p->next) {
        id = p->next;
        p->next = p->buffered = p->buffer_time = 0;
        if (p->response == EHR_FALLING) {
            if (!load(d,p,animal ? DJANGO_FALL : id,EHR_FALLING) || !launch(d,p)) return 0;
            p->landing_damage = floor_damage(p);
            return 1;
        }
        if (p->response == EHR_RECOILING) return load(d,p,id,EHR_RECOILING);
        if (p->response == EHR_TETHERED) return load(d,p,id,EHR_TETHERED);
        if (p->response == EHR_STUMBLING ||
            (p->state != EHR_STANDING && p->state != EHR_BLOCKING))
            p->origin = (ehr_vec){p->pelvis.x,p->ground,p->pelvis.z};
        p->repeat = p->response == EHR_DEFLECTING && p->state == EHR_DEFLECTING;
        return load(d,p,animal ? DJANGO_HURT : id,p->response);
    }
    if (p->drop >= 2 && p->state == EHR_RUNNING && !animal) {
        int depth = p->ground-p->landing;
        unsigned move = slot(p,EHR_DROP + (depth > 1536 ? 2 : depth > 768));
        if (move) {
            p->actor.yaw = p->direction;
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
        if (p->wall) {
            p->origin = p->pelvis;
            p->lift = p->fraction = p->grounded = 0;
            if (!fall(d,p,0)) return 0;
            /* A grounded launch can reach the rope below the landing
             * plane. Start the bounce at the point of contact. */
            p->lift = 0;
            p->landing_damage = 15;
            p->low_bounce = 1;
            return 1;
        }
        if (!done) return 1;
        p->actor.yaw = (p->actor.yaw + p->targets.rotation[1]) & 4095;
        p->stun = 0;
        return load(d,p,DOWN,EHR_PRONE);
    }
    if (p->state == EHR_CHARGING) return prepare(d,p,done);
    if (p->state == EHR_CASTING && id == YOYO_CAST && done)
        return load(d,p,YOYO_WAIT,EHR_RETRACTING);
    if (p->state == EHR_RETRACTING) {
        if (!d->shot[i].duration || done) return load(d,p,YOYO_END,EHR_CASTING);
        return 1;
    }
    if (p->state == EHR_TETHERED) {
        if (done) return load(d,p,p->stance,EHR_STANDING);
        if (!d->shot[1-i].duration && p->tick < 43) p->tick = 43;
        return 1;
    }
    if (p->state == EHR_BEAST || p->state == EHR_BEAST_MOVE || p->state == EHR_BEAST_STOP ||
        (p->state == EHR_STANDING && p->actor.transformed))
        return beast(d,i,dir,done);
    if (p->state == EHR_REVERTING)
        return !done || load(d,p,p->stance,EHR_STANDING);
    if (p->actor.transformed && done && (p->action.change || p->state == EHR_STRIKING))
        return load(d,p,BEAST_IDLE,EHR_BEAST);
    if (p->state == EHR_ARMED) return armed(d,i,dir,done);
    if (blade(p) && (p->state == EHR_STRIKING || p->state == EHR_CASTING)) {
        unsigned key = id == BLADE_CHARGE && !(p->input&EHR_POWER) ? 0x56 : 0x1a;
        unsigned next = ehr_action_follow(&p->action,p->tick,key);
        if (next) return load(d,p,next,EHR_ARMED);
    }
    if (p->state == EHR_PRONE) {
        if (++p->stun >= 195 && p->life) {
            int reverse = abs(wrap(p->heading-p->actor.yaw)) > 1024;
            unsigned stand = id == slot(p,EHR_FLOOR) ? EHR_WAKE : EHR_WAKE_BACK;
            if (stand == EHR_WAKE_BACK && !reverse) p->actor.yaw = (p->actor.yaw+2048)&4095;
            return load(d,p,slot(p,stand+reverse),EHR_GETTING_UP);
        }
        if (done) {
            p->tick = 0;
            p->transition.duration = 1;
        }
        return 1;
    }
    if (p->state == EHR_GETTING_UP) {
        if (!done) return 1;
        if (abs(p->targets.rotation[1]) > 1024) p->actor.yaw = (p->actor.yaw+2048)&4095;
        return load(d,p,p->stance,EHR_STANDING);
    }
    if (p->state == EHR_JUMPING && p->tick == 7 && (p->input&EHR_LEAP) &&
        id == slot(p,EHR_JUMP) && slot(p,EHR_LONG_JUMP))
        return load(d,p,slot(p,EHR_LONG_JUMP),EHR_JUMPING);
    /* US EZ00 0x80028718 returns directional control eight ticks
     * after the landing marker even if the recovery clip is longer. */
    if (p->state == EHR_JUMPING && !animal && dir >= 0) {
        size_t at = id == slot(p,EHR_LONG_JUMP) ? 23 : 15;
        if (p->action.commands.length > at && p->tick >= p->action.commands.data[at]+8u)
            done = 1;
    }
    if (p->state == EHR_DEFLECTING && p->stun < 8 && p->tick > p->stun)
        return load(d,p,p->stance,EHR_STANDING);
    if (p->state == EHR_BLOCKING) {
        if ((id == slot(p,EHR_BLOCK) || id == slot(p,EHR_FAR_BLOCK)) && !done) return 1;
        if (p->input&EHR_GUARD) {
            if (id != slot(p,EHR_CROUCH) && id != slot(p,EHR_FAR_CROUCH)) {
                unsigned crouch = in_reach(d,i) ? EHR_CROUCH : EHR_FAR_CROUCH;
                return load(d,p,slot(p,crouch),EHR_BLOCKING);
            }
            if (done) {
                p->tick = 0;
                p->transition.duration = 1;
            }
            return 1;
        }
        return load(d,p,slot(p,in_reach(d,i) ? EHR_STAND_UP : EHR_RISE),EHR_RECOVERING);
    }
    if (p->state == EHR_RECOVERING) {
        if (!done) return 1;
        return load(d,p,in_reach(d,i) ? p->ready : p->stance,EHR_STANDING);
    }
    if (id == PARRY_LOW && done && (p->input&EHR_GUARD))
        return load(d,p,slot(p,EHR_CROUCH),EHR_BLOCKING);
    if (id == 0x4f9e && p->tick+1 >= p->action.release)
        return load(d,p,0x4fe2,EHR_REELING);
    if (((id == INTERRUPT || id == 0x4f4a) && p->tick >= 21) ||
        (id == 0x4fe2 && p->tick) ||
        (p->state == EHR_STRIKING && (p->action.commands.data[0]&8) &&
         p->action.recovery && p->tick >= p->action.recovery))
        return load(d,p,slot(p,EHR_RISE),EHR_RECOVERING);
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
        int cycling = id == slot(p,EHR_RUN) || id == slot(p,EHR_RUN+1);
        if (!(p->buffered || (p->input&EHR_GUARD))) {
            if (animal && dir < 0) return load(d,p,p->stance,EHR_STANDING);
            if (cycling && dir < 0) {
                if (!done) return 1;
                if (p->action.commands.length < 32) return 0;
                return load(d,p,ehr_u16(p->action.commands.data+30),EHR_BRAKING);
            }
            if (!p->restart && (dir == p->direction || ((cycling || animal) && dir >= 0))) {
                p->direction = dir;
                if (!done) return 1;
                return load(d,p,slot(p,EHR_RUN + (id == slot(p,EHR_RUN))),EHR_RUNNING);
            }
            int way = (int)id - (int)slot(p,EHR_START_RUN);
            unsigned minimum = way == 0 ? 0 : way == 1 || way == 7 ? 10 :
                               way == 2 || way == 6 ? 12 : way == 4 ? 14 : 13;
            if (dir < 0 && p->tick < minimum) return 1;
            if (dir < 0)
                return load(d,p,way == 0 || way == 1 || way == 7 ? STOP_FRONT : STOP_SIDE,EHR_BRAKING);
        }
    } else if (p->state != EHR_STANDING) {
        if (animal && p->state == EHR_STRIKING && p->tick == 1 &&
            abs(wrap(p->heading-p->actor.yaw)) >= 1536) {
            unsigned reverse = ehr_action_follow(&p->action,1,0x75);
            if (reverse) return load(d,p,reverse,EHR_STRIKING);
        }
        if (((p->state == EHR_STRIKING && p->contact) || p->state == EHR_RECOILING) &&
            (p->buffered & (EHR_LOW|EHR_HIGH))) {
            unsigned link = ehr_action_follow(&p->action,p->tick+1,p->buffered & EHR_LOW ? 2 : 0);
            if (link) {
                p->buffered = p->buffer_time = 0;
                d->event[i] = EHR_SWING;
                return load(d,p,link,EHR_STRIKING);
            }
        }
        int recovered = (p->state == EHR_DEFLECTING || p->state == EHR_REELING) && p->tick > p->stun;
        if (p->state == EHR_STRIKING && p->action.recovery && p->tick >= p->action.recovery)
            recovered = 1;
        if (p->state == EHR_RECOILING && p->tick >= p->action.release) recovered = 1;
        if (p->state == EHR_BRAKING && p->action.commands.length >= 8 &&
            p->tick >= p->action.commands.data[7]) recovered = 1;
        if (!done && !recovered) return 1;
        if (!done && !p->buffered && dir < 0) return 1;
        if (done && !p->buffered && dir < 0 && !(p->input&EHR_GUARD))
            return load(d,p,p->stance,EHR_STANDING);
    }
    if (p->buffered && d->winner < 0) {
        unsigned key = p->buffered;
        unsigned act = key&EHR_LOW ? EHR_KICK : EHR_PUNCH;
        if ((key & (EHR_HIGH|EHR_LOW)) == (EHR_HIGH|EHR_LOW))
            act = key & EHR_GUARD ? EHR_GRAB : EHR_HEAVY;
        else if (key & EHR_GUARD) ++act;
        if (!slot(p,act)) act = key&EHR_LOW ? EHR_KICK : EHR_PUNCH;
        if (key&EHR_POWER) {
            if (p->meter >= p->cost && slot(p,EHR_CHARGE)) act = EHR_CHARGE;
            else {
                p->buffered = p->buffer_time = 0;
                return load(d,p,p->stance,EHR_STANDING);
            }
        }
        p->buffered = p->buffer_time = 0;
        if (key&EHR_LEAP) {
            p->running_jump = p->state == EHR_RUNNING && dir >= 0;
            if (p->running_jump) p->actor.yaw = dir;
            p->direction = dir;
            return load(d,p,slot(p,EHR_JUMP),EHR_JUMPING);
        }
        d->event[i] = EHR_SWING;
        int bearing = wrap(p->heading - p->actor.yaw);
        if (!animal && abs(bearing) > 512) {
            int reverse = abs(bearing) >= 1536;
            p->turn_yaw = (p->actor.yaw + (reverse ? 2048 : bearing < 0 ? -1024 : 1024))&4095;
            p->recover = slot(p,act);
            unsigned pivot = reverse ? EHR_ABOUT_FACE + (bearing < 0) : EHR_TURN - (bearing < 0);
            return load(d,p,slot(p,pivot),EHR_TURNING);
        }
        return start_move(d,p,slot(p,act));
    }
    if ((p->input&EHR_GUARD) && d->winner < 0) {
        if (animal && abs(wrap(p->heading-p->actor.yaw)) >= 1536)
            return load(d,p,slot(p,EHR_ABOUT_FACE),EHR_TURNING);
        return load(d,p,slot(p,in_reach(d,i) ? EHR_BLOCK : EHR_FAR_BLOCK),EHR_BLOCKING);
    }
    if (dir >= 0 && d->winner < 0) {
        unsigned way = ((unsigned)(dir - p->actor.yaw + 256) >> 9) & 7;
        p->direction = dir;
        p->run_yaw = (dir - (int)way*512)&4095;
        return load(d,p,slot(p,EHR_START_RUN + way),EHR_RUNNING);
    }
    if (p->state != EHR_STANDING) return load(d,p,p->stance,EHR_STANDING);
    if (p->ready != p->stance) {
        int ready = in_reach(d,i);
        if (id == p->ready && p->tick+1 == p->action.clip.ticks && !ready)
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

static void align_origin(ehr_combatant *p) {
    int yaw = p->actor.yaw;
    const ehr_clip *clip = &p->action.clip;
    const int16_t *q = p->action.first.channel;
    ehr_vec v = minus(p->pelvis, turn(q[0], q[2], yaw));
    if (clip->auxiliary) {
        unsigned i = !!(clip->flags&128);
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

static int pose(ehr_duel *d, ehr_combatant *p, const ehr_combatant *other,
                unsigned last, unsigned last_flags, int entering, int old_yaw) {
    const ehr_action *a = &p->action;
    const ehr_rig *rig = &p->costume->rig;
    ehr_sample sample;
    p->actor.absolute_y = 0;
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
            resistance(d,p,p->flight,0,GRAVITY*3/4);
            drift(p);
            sliding = minus(p->origin,old);
            p->origin = old;
            if (!p->flight.x && !p->flight.z) p->slide = 0;
        }
    }
    if (p->state == EHR_DESCENDING && !descend(p)) return 0;
    if (p->grounded && (p->flight.x || p->flight.z) &&
        (a->id == BLAST || a->id == DJANGO_FALL ||
         (p->state == EHR_PRONE && a->id == slot(p,EHR_FLOOR)))) {
        resistance(d,p,p->flight,0,(GRAVITY*12517) >> 16);
        drift(p);
    }
    if (p->state == EHR_FALLING && !airborne(p)) return 0;
    if (a->id == DJANGO_FALL && !p->grounded) p->actor.absolute_y = 1;
    if (p->state == EHR_JUMPING && !leap(d,p)) return 0;
    if (!ehr_motion_sample(&a->clip, p->tick, &sample)) return 0;
    if (p->actor.absolute_y ||
        (p->state == EHR_FALLING && a->id != DOWN && a->id != DJANGO_DOWN && !p->grounded)) {
        int y = sample.channel[1];
        for (unsigned j = 1; j < (rig->quadruped ? 3u : 18u); j += 3)
            sample.channel[j] = ehr_s16(sample.channel[j] - y);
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
        recovery = 8;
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
        if (rig->quadruped ? p->tick < a->commands.data[6] : p->tick+4 < a->clip.ticks)
            p->actor.aim = EHR_FREE;
        break;
    case EHR_BEAST_MOVE:
        steer(p,p->run_yaw,64);
        recovery = 8;
        break;
    case EHR_BEAST_STOP:
        duration = recovery = a->clip.ticks/2;
        break;
    case EHR_RUNNING:
        if (a->id == slot(p,EHR_RUN) || a->id == slot(p,EHR_RUN+1)) {
            int previous = p->actor.yaw;
            if (!rig->quadruped && entering && last != slot(p,EHR_RUN) && last != slot(p,EHR_RUN+1))
                p->actor.yaw = p->direction;
            else steer(p,p->direction,p->wall_ticks ? 32 : 80);
            ehr_vec center = {p->pelvis.x,p->ground,p->pelvis.z};
            /* Subtract after the fixed-point rotation. Negating the stride
             * first loses one unit on each diagonal axis, every tick. */
            p->actor.origin = minus(center,turn(0,102,rig->quadruped ? previous : p->actor.yaw));
            duration = 1;
        } else steer(p,entering || rig->quadruped ? p->direction : p->run_yaw,p->wall_ticks ? 32 : 80);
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
    case EHR_ARMED:
        if ((p->state != EHR_ARMED || !a->slow) &&
            a->id != YOYO_END && (!a->lock || p->tick < a->lock))
            steer(p,p->heading,a->slow ? 32 : 64);
        if (p->tick < a->release) p->actor.aim = EHR_FREE;
        if (a->clip.flags&128) anchor = 2;
        if (a->id == YOYO_END) duration = recovery = 16;
        else if (p->state == EHR_ARMED) duration = 16;
        else if (p->state == EHR_CHARGING) recovery = 8;
        break;
    case EHR_REVERTING:
        duration = 16;
        if (p->tick < a->release) p->actor.aim = EHR_FREE;
        break;
    case EHR_STRIKING:
        if (entering && !rig->quadruped && last >= 0x51d3 && last <= 0x51d6)
            p->actor.yaw = (p->actor.yaw + limit(wrap(p->heading-p->turn_yaw),64))&4095;
        /* A pending catch (2) can still turn for its confirmation tick. */
        else if ((a->lock ? p->tick < a->lock : p->contact != 1 && p->tick < a->finish) &&
                 !(rig->quadruped && abs(wrap(p->heading-p->actor.yaw)) >= 1024))
            steer(p,p->heading,a->id == slot(p,EHR_GRAB) && !rig->quadruped ? 128 : 64);
        if (!rig->quadruped && a->id == slot(p,EHR_GRAB)) duration = 16;
        if (p->tick < a->recovery) p->actor.aim = EHR_FREE;
        if (a->clip.flags&128) anchor = 2;
        if (!a->change) recovery = duration == 16 ? 16 : 8;
        break;
    case EHR_GRAPPLING:
        p->actor.aim = EHR_FREE;
        duration = a->kind == 7 && !d->grapple.special ? 4 : a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        if (!(a->kind >= 6 && a->kind <= 9) &&
            !(p == &d->player[d->grapple.lead] && d->grapple.attack.branch)) recovery = 16;
        if (p == &d->player[d->grapple.lead]) {
            if (!entering && p->tick <= 8) {
                ehr_vec delta = minus(other->origin,p->actor.origin);
                unsigned shift = p->tick < 8 ? 2 : 0;
                p->actor.origin.x += (int)ehr_down(delta.x,shift);
                p->actor.origin.z += (int)ehr_down(delta.z,shift);
            }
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
        if (a->clip.flags&128) anchor = 2;
        duration = recovery = 16;
        /* Django shares both wake slots, with no reverse turn. */
        int reverse = a->id == slot(p,EHR_WAKE_BACK) ||
                      (p->tick && (a->id == slot(p,EHR_WAKE+1) || a->id == slot(p,EHR_WAKE_BACK+1)));
        steer(p,p->heading+(!rig->quadruped && reverse ? 2048 : 0),32);
        break;
    }
    case EHR_DEFLECTING:
        steer(p,p->heading,32);
        if (p->tick < p->stun) p->actor.aim = EHR_FREE;
        if (p->repeat && !p->tick) align_origin(p);
        duration = 1;
        recovery = a->id == PARRY_LOW ? 0 : a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        anchor = 2;
        break;
    case EHR_RECOILING:
        if (p->tick < a->release) p->actor.aim = EHR_FREE;
        duration = recovery = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        break;
    case EHR_STUMBLING:
        p->actor.aim = EHR_FREE;
        duration = 1;
        recovery = 16;
        break;
    case EHR_REELING:
    case EHR_FALLING:
        p->actor.aim = EHR_FREE;
        if (a->id == 0x4fe2) {
            duration = recovery = 16;
            break;
        }
        duration = 1;
        if (p->state == EHR_REELING && entering && (a->clip.flags&96) == 96) align_origin(p);
        if (rig->quadruped) duration = p->state == EHR_FALLING ? 16 : 4;
        else if (a->id == DOWN) duration = 16;
        if (p->state == EHR_REELING && a->id != INTERRUPT && a->id != 0x4f9e)
            recovery = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        if (a->clip.flags&128) anchor = 2;
        break;
    default: break;
    }
    int keep = (last == p->stance || last == p->ready) && p->state == EHR_STANDING;
    if (p->state == EHR_BLOCKING &&
        (last == slot(p,EHR_BLOCK) || last == slot(p,EHR_FAR_BLOCK) ||
         last == p->stance || last == p->ready)) keep = 1;
    if (entering && duration > 1 && a->id != DJANGO_FALL && p->state != EHR_DESCENDING &&
        (!keep || (rig->quadruped && p->state == EHR_STANDING)))
        align_origin(p);
    else p->actor.origin = plus(p->actor.origin,sliding);
    if (entering && a->immediate && (p->state == EHR_STRIKING || p->state == EHR_RECOVERING ||
                                    p->state == EHR_RECOILING)) duration = 1;
    if (!p->tick && (p->state != EHR_TURNING || rig->quadruped) &&
        (a->clip.flags&8) && a->clip.auxiliary >= 3)
        for (unsigned n = 0; n < 3; ++n)
            sample.channel[18+n] = ehr_s16(sample.channel[18+n] + a->clip.aux[a->clip.auxiliary-3+n]);
    if (entering && (a->id == 0x50ba || a->id == 0x50bb ||
                     (rig->quadruped && last == slot(p,EHR_RUN))))
        p->actor.origin = minus(p->actor.origin,turn(0,102,p->actor.yaw));
    if (p->state == EHR_FALLING && a->id == BLAST && !p->skip_recovery)
        ehr_blend_recover(&a->last,&p->floor[0],a->clip.ticks-p->tick,16,0,&sample);
    if (a->id == BOUNCE && p->low_bounce && p->grounded)
        ehr_blend_recover(&a->last,&p->floor[1],a->clip.ticks-p->tick,
                          a->clip.ticks-a->commands.data[2],0,&sample);
    if (recovery) {
        unsigned left = a->clip.ticks - p->tick;
        if (rig->quadruped) {
            if (p->state == EHR_REELING) recovery = 8;
            ehr_recover_quadruped(&a->last,&p->idle,left,recovery,&sample);
        } else if ((p->state == EHR_TURNING || p->state == EHR_GRAPPLING ||
                    p->state == EHR_STUMBLING || p->state == EHR_GETTING_UP) && left < recovery) {
            /* Recover the limbs around the pelvis in the exit frame. */
            const ehr_pairing *link = p == &d->player[d->grapple.lead] ?
                                      &d->grapple.attack : &d->grapple.victim;
            unsigned down = p->state == EHR_GRAPPLING ? link->floor : 0;
            int yaw = p->state == EHR_STUMBLING ? a->last.channel[19] :
                      p->state == EHR_GRAPPLING ? link->turn :
                      p->state == EHR_TURNING || abs(a->last.channel[19]) > 1024 ? 2048 : 0;
            ehr_sample idle = p->state == EHR_STUMBLING ? p->floor[1] :
                              down ? p->floor[down-EHR_FLOOR] : p->idle;
            for (unsigned n = 0; n < 18; n += 3) {
                ehr_vec v = turn(idle.channel[n],idle.channel[n+2],yaw);
                idle.channel[n] = ehr_s16(v.x);
                idle.channel[n+2] = ehr_s16(v.z);
            }
            ehr_blend_recover(&a->last,&idle,left,recovery,anchor,&sample);
            if (yaw && p->state != EHR_TURNING) {
                ehr_sample raw;
                if (!ehr_motion_sample(&a->clip,p->tick,&raw)) return 0;
                memcpy(sample.channel+27,raw.channel+27,3*sizeof(int16_t));
                memcpy(sample.channel+33,raw.channel+33,3*sizeof(int16_t));
            }
        } else ehr_blend_recover(&a->last,&p->idle,left,recovery,anchor,&sample);
    }
    ehr_targets q;
    if (!ehr_rig_targets(rig,&sample,&p->actor,&q)) return 0;
    if (entering) {
        /* The outgoing clip marks a planted ankle. Different stances
         * can occupy the same action slot without sharing this flag. */
        int foot = !rig->quadruped && duration > 1 && (last_flags&128) ? 2 : -1;
        if (!ehr_blend_begin(&p->targets,&q,duration,foot,&p->transition)) return 0;
        if (rig->quadruped) ehr_blend_hinges(&p->targets,&q,&p->transition);
        if (foot < 0 && (p->state == EHR_GRAPPLING || p->state == EHR_PRONE)) {
            int lead = p == &d->player[d->grapple.lead];
            if (lead ? d->grapple.attack.floor : d->grapple.victim.floor) settle(p,&q);
        }
        if (a->id == DJANGO_HURT) settle_target(p,&q,0,2);
        if (a->id == DJANGO_FALL) {
            settle_target(p,&q,0,1);
            p->transition.point_time[0] = 2;
        }
        if (foot >= 0 && duration > 1) {
            p->actor.origin.x -= (int)duration*p->transition.step[0].x;
            p->actor.origin.z -= (int)duration*p->transition.step[0].z;
        }
    }
    if (entering && (abs(p->actor.yaw - old_yaw) >= 911 ||
        a->id == DOWN || a->id == DJANGO_FALL || p->state == EHR_PRONE || p->state == EHR_GETTING_UP ||
        (p->state == EHR_GRAPPLING && (p == &d->player[d->grapple.lead] ?
         d->grapple.attack.floor : d->grapple.victim.floor)))) {
        memset(p->transition.rotation+9,0,3*sizeof(int16_t));
        memset(p->transition.rotation+15,0,3*sizeof(int16_t));
    }
    if (entering && (a->id == DOWN || (last == BLAST && p->state == EHR_PRONE)))
        settle(p,&q);
    unsigned blend_tick = p->tick;
    if (a->change && p->tick >= a->change) {
        blend_tick -= a->change;
        if (!blend_tick) {
            p->actor.transformed = p->state != EHR_REVERTING;
            if (!ehr_blend_begin(&p->targets,&q,duration,-1,&p->transition)) return 0;
        }
    }
    ehr_transition_apply(&p->transition,blend_tick,&q);
    /* The short human stream omits the waist channels. The entry frame
     * keeps the preceding waist, then the bind orientation takes over. */
    if (!rig->quadruped && !(a->clip.flags&7)) {
        if (!p->tick) memcpy(q.rotation+45,p->targets.rotation+45,6*sizeof(int16_t));
        else {
            memset(q.rotation+45,0,6*sizeof(int16_t));
            q.rotation[47] = -2048;
        }
    }
    if (rig->quadruped && !p->tick) {
        for (unsigned i = 57; i < 62; ++i)
            q.rotation[i] = ehr_s16(p->targets.rotation[i] -
                (entering && duration > 1 ? p->transition.rotation[i] : 0));
    }
    p->targets = q;
    int blending = p->tick + 1 < p->transition.duration;
    if (!ehr_rig_face(&d->volumes,rig,&q,&other->pose,&p->tracking,blending,ehr_focus_eye(&d->framing),&p->actor))
        return 0;
    ehr_actor actor = p->actor;
    ehr_grapple *g = &d->grapple;
    int lead = p == &d->player[g->lead];
    if (p->state == EHR_GRAPPLING && !lead && p->tick+1 < g->victim.hit) {
        /* The lift curve is measured from the floor. World height
         * would lift the victim twice on elevated platforms. */
        int height = q.point[0].y - p->ground, offset = g->lift;
        if (height > 1024 && offset > 0)
            offset += (int)ehr_down((height-1024)*((int)other->costume->rig.height-214),8);
        actor.absolute_y = 1;
        q.point[0].y += offset;
        for (unsigned i = 1; i < 6; ++i) q.point[i].y += offset;
    }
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
    if (p->state == EHR_GRAPPLING) {
        int clinch = d->player[g->lead].action.id == slot(&d->player[g->lead],EHR_CLINCH);
        int hold = !g->special && d->player[g->lead].action.kind == 8;
        if (!lead && g->special && a->kind == 7) clinch = 1;
        int release = g->release_grip || (g->special && a->kind == 9);
        if (clinch || hold || release)
            ehr_rig_clinch(rig,&p->targets,&actor,&other->costume->rig,&other->pose,lead,
                           hold ? 4 : p->tick,release,&g->hands,&p->pose);
    }
    /* Crouching actions can drive a foot below the ring. Lift all the
     * solved joints together without feeding the correction back into the
     * authored targets or the aiming calculation (US EZ00 0x80048b4c). */
    if (!rig->quadruped && p->state != EHR_FALLING && p->state != EHR_TETHERED &&
        p->state != EHR_ARMED &&
        (ehr_u32(a->commands.data)&0x10008) == 8) {
        int y = p->pose.bone[12].origin.y, other_y = p->pose.bone[20].origin.y;
        if (other_y < y) y = other_y;
        if (y < p->ground)
            for (unsigned i = 0; i < EHR_BONES; ++i)
                p->pose.bone[i].origin.y += p->ground-y;
    }
    return 1;
}

/* A charge transfers more of the separation to the moving fighter.
 * The same holds during the aiming part of an attack, before contact. */
static int mass(const ehr_combatant *p, const ehr_combatant *other) {
    if (p->grounded || p->state == EHR_PRONE ||
        (p->state == EHR_GETTING_UP && p->tick < 8)) return (int)p->weight*32;
    int rush = other->state == EHR_RUNNING || other->state == EHR_BRAKING ||
               other->state == EHR_BEAST_MOVE || other->state == EHR_BEAST_STOP;
    int aim = other->state == EHR_STRIKING && !other->contact &&
              (!slot(other,EHR_CLINCH) || other->action.id != slot(other,EHR_GRAB)) &&
              other->tick+1 < other->action.finish;
    int braced = p->state == EHR_BLOCKING && !p->costume->rig.quadruped;
    return (int)p->weight * (rush || aim || braced ? 16 : 1);
}

static int separate(ehr_duel *d) {
    ehr_combatant *a = d->player, *b = a+1;
    if (!ehr_collide(&d->volumes,&a->pose,&b->pose,&d->collision)) return 0;
    unsigned mask_a = ehr_action_ignore(&a->action,a->tick+1);
    unsigned mask_b = ehr_action_ignore(&b->action,b->tick+1);
    if (mask_a || mask_b) {
        d->collision.overlap = 0;
        for (unsigned i = 0; i < d->volumes.count[0]; ++i)
            for (unsigned j = 0; j < d->volumes.count[1]; ++j) {
                if ((mask_a & (1u << i)) || (mask_b & (1u << j))) continue;
                int depth = ehr_overlap(d->collision.body[0][i],d->collision.body[1][j]);
                if (depth > d->collision.overlap) d->collision.overlap = depth;
            }
    }
    int force = (d->collision.overlap - 40)*1433/1024;
    int gap = 512 - ehr_distance(a->pose.bone[2].origin,b->pose.bone[2].origin);
    if (force < gap) force = gap;
    if (force < 0) force = 0;
    if (a->state == EHR_GRAPPLING && b->state == EHR_GRAPPLING) force = 0;
    int weights[2] = {mass(a,b),mass(b,a)};
    int total = weights[0] + weights[1];
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        if (p->frozen) {
            p->pelvis = p->pose.bone[2].origin;
            continue;
        }
        p->post = turn(0,force * weights[1-i]/total,p->heading);
        p->origin = plus(p->actor.origin,p->post);
        p->pelvis = plus(p->pose.bone[2].origin,p->post);
    }
    return 1;
}

static int touch(const ehr_duel *d, const ehr_collision *before, unsigned i) {
    const ehr_combatant *p = &d->player[i];
    const ehr_action *a = &p->action;
    if (p->contact == 2 && !d->grapple.next) return 1 + (int)d->player[1-i].hit_joint;
    if (d->grapple.next || d->player[1-i].state == EHR_GRAPPLING ||
        p->contact || p->state != EHR_STRIKING || !a->damage ||
        p->tick+1 < a->start || p->tick+1 >= a->finish) return 0;
    const ehr_combatant *q = &d->player[1-i];
    if (q->state == EHR_BLOCKING && a->level == 0) return 0;
    /* US EZ00 0x800542a0 excludes the weapon on joint 17 for three
     * action banks. It can still push the fighters apart. */
    unsigned id = q->costume->mesh.character;
    uint32_t ignore = q->weapon && (id == LEE || id == SASUKE || id == CLOUD || id == ZACK)
                      ? 1u << 17 : 0;
    return ehr_strike(&d->volumes,before,&d->collision,i,a->group,ignore);
}

/* US EZ00 0x8005138c. The two power coefficients scale flight time and
 * horizontal speed independently. Preserve signed truncation after yaw. */
static void launch_hit(ehr_combatant *q, int yaw, unsigned damage, unsigned elevation,
                       unsigned distance) {
    int speed = ehr_sqrt_q6(2*damage*1638/q->weight) >> 4;
    int horizontal = product(speed,ehr_sine(853+1024));
    ehr_vec v = turn(0,horizontal,yaw);
    q->knockback = (ehr_vec){-v.x*(int)distance/30,product(speed,ehr_sine(853)),
                             -v.z*(int)distance/30};
    q->elevation = elevation;
    q->impulse_yaw = yaw;
    q->impact = 1;
    q->next = BLAST;
    q->response = EHR_FALLING;
}

static void impact(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i], *other = &d->player[1-i];
    int special = (ehr_u16(p->action.commands.data)&0x400) && slot(p,EHR_CATCH);
    if (special && !p->contact) {
        p->contact = 2;
        return;
    }
    if (special || (p->action.id == slot(p,EHR_GRAB) && slot(p,EHR_CLINCH))) {
        if (other->costume->rig.quadruped || other->state == EHR_FALLING ||
            other->state == EHR_JUMPING || other->state == EHR_DESCENDING ||
            other->state == EHR_PRONE ||
            other->state == EHR_GETTING_UP || p->next || other->next) return;
        p->contact = 1;
        /* Lee skips the shared clinch on a successful standing grab. */
        unsigned grab = p->costume->mesh.character == LEE ? EHR_THROW : EHR_CLINCH;
        if (special) grab = EHR_CATCH;
        /* Align the paired clips to the nearest screen axis. The
         * diagonal and moving courses do not use world zero. */
        int axis = (p->actor.yaw-d->stage.angle+512)&3072;
        d->grapple = (ehr_grapple){.lead=i, .next=slot(p,grab), .special=special,
                                   .yaw=(axis+d->stage.angle)&4095};
        return;
    }
    int low = p->action.level == 2;
    int crouch = other->state == EHR_BLOCKING || other->action.id == PARRY_LOW;
    int guard = low ? crouch : (other->state == EHR_STANDING || other->state == EHR_DEFLECTING);
    p->contact = 1;
    other->impact = 1;
    int angle = ehr_u16(p->action.commands.data+12);
    other->impulse_yaw = (p->actor.yaw+angle)&4095;
    guard = guard && abs(wrap(other->actor.yaw - other->heading)) < 1024;
    int counter = other->state == EHR_STRIKING && other->tick < other->action.start;
    const ehr_action *a = &p->action;
    if (blade(p) && a->response == 47) guard = 0;
    if (blade(p) && !guard) {
        p->pause_delay = a->pause_delay;
        p->pause_length = a->pause_length;
    }
    unsigned damage = a->damage * (counter ? 5 : 4)/4;
    int delay = limit((int)a->recovery - (int)p->tick - 1,24);
    /* US EZ00 0x80050540 and 0x80051114. Delay includes the contact
     * tick. Restore tracking one tick before the next action can begin. */
    int stun = 3*(int)damage/8 + (guard ? 5 + delay/8 + a->guard_delay :
                                        8 + delay/4 + a->hit_delay);
    if (counter) {
        int more = 4 + (int)damage/10 + a->counter_delay;
        stun += more > 0 ? limit(more,15) : 0;
    }
    other->stun = stun > 0 ? (unsigned)stun-1 : 0;
    /* An attack selects a row for a normal hit or a counter. The victim's
     * stance, impulse quadrant and guard select one of the sixteen columns
     * (US EZ00 0x80052ce4). Direction is relative to the victim's facing. */
    unsigned row = counter ? a->counter : a->response;
    unsigned force = counter ? a->force_counter : a->force;
    int power_hit = a->id == slot(p,EHR_CAST) && force && !other->costume->rig.quadruped;
    if (blade(p) && !row && force) row = force;
    int pounce = p->actor.transformed && a->id == beast_slot(d,EHR_PUNCH);
    if (pounce) guard = 0;
    if (power_hit) {
        row = force;
        guard = 0;
    }
    unsigned side = ((unsigned)(other->impulse_yaw - other->actor.yaw + 2560) >> 10)&3;
    int ducking = (other->action.commands.data[0]&8) != 0;
    unsigned column = (ducking ? 8u : 0u) + side*2 + (unsigned)guard;
    other->next = ehr_u16(d->responses + row*32 + column*2);
    other->response = guard ? EHR_DEFLECTING : power_hit ? EHR_STUMBLING : EHR_REELING;
    if (guard) {
        if (a->recoil && !p->next) {
            p->next = a->recoil;
            p->response = EHR_RECOILING;
        }
        d->event[i] = EHR_DEFLECT;
        return;
    }
    other->life = damage < other->life ? other->life - damage : 0;
    if (pounce && other->life && !other->costume->rig.quadruped) {
        launch_hit(other,other->impulse_yaw,damage,80,45);
    } else if (!other->life) {
        other->next = FALL;
        other->response = EHR_FALLING;
        other->elevation = 65;
        other->knockback = turn(0,other->weight > 80 ? -14 : -16,(other->impulse_yaw+512)&3072);
    }
    d->event[i] = other->life ? EHR_HIT : EHR_KO;
}

static void blast(ehr_duel *d, unsigned i, int yaw, unsigned damage) {
    ehr_combatant *q = &d->player[1-i];
    launch_hit(q,yaw,damage,100,90);
    q->hit_joint = 0;
    q->life = damage >= q->life ? 0 : q->life - damage;
    d->event[i] = q->life ? EHR_HIT : EHR_KO;
}

/* Test the upper torso, pelvis and midpoint of the knees. A grazing
 * shot registers at closest approach, a direct hit on entry. */
static int intersects(ehr_projectile *s, const ehr_combatant *q) {
    const ehr_joint *bone = q->pose.bone;
    ehr_vec legs = plus(bone[8].origin,bone[16].origin);
    ehr_vec target[3] = {bone[46].origin,bone[2].origin,
        {(int)ehr_down(legs.x,1),(int)ehr_down(legs.y,1),(int)ehr_down(legs.z,1)}};
    int radius = s->radius + 307;
    int outer = radius*radius/1024;
    for (unsigned k = 0; k < 3; ++k) {
        ehr_vec v = minus(target[k],s->origin);
        int distance = (int)(((int64_t)v.x*v.x + (int64_t)v.y*v.y + (int64_t)v.z*v.z)/1024);
        if (distance < outer && (distance < 92 || distance > s->previous[k])) return 1;
        s->previous[k] = distance;
    }
    /* The second pass (0x8007fe58) reuses the upper distance slot for
     * the pelvis. This changes the closest-approach test on the next tick. */
    s->previous[0] = s->previous[1];
    return 0;
}

static ehr_vec emission(const ehr_combatant *p) {
    const ehr_joint *bone = p->pose.bone;
    switch (p->costume->mesh.character) {
    case HAN: return bone[16].origin;
    case SASUKE: case YUFFIE: return bone[38].origin;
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

static void advance_shot(const ehr_duel *d, unsigned i, ehr_projectile *s) {
    const ehr_combatant *p = &d->player[i], *q = &d->player[1-i];
    if (s->source == TIFA || s->source == DJANGO) {
        s->origin = plus(s->origin,s->velocity);
        ehr_vec next = plus(s->origin,s->velocity);
        int yaw = ehr_heading(&d->volumes,q->pelvis.x-next.x,q->pelvis.z-next.z);
        s->velocity = turn(0,s->speed,s->yaw+2048);
        s->yaw = (s->yaw + (wrap(yaw-s->yaw) < 0 ? -20 : 20))&4095;
        return;
    }
    if (s->age == 1) {
        /* These effects remain attached through the release pose. Aim
         * vertically from the floor plane at the shooter's pelvis height. */
        s->origin = emission(p);
        s->yaw = p->actor.yaw;
        if (s->source != HAN) {
            ehr_vec v = minus(p->pelvis,q->pelvis);
            int64_t squared = (int64_t)v.x*v.x + (int64_t)v.z*v.z;
            int range = ehr_sqrt_q6((unsigned)(squared/1024)*4) >> 2;
            s->pitch = ehr_heading(&d->volumes,q->ground+819-p->pelvis.y,-range);
        }
        return;
    }
    if (s->source == HAN) {
        if (s->age <= 11) s->origin.y -= 10;
        else if (s->age > 12 && s->speed < 250) s->speed += 5;
        s->velocity = trajectory(s->yaw,0,s->speed);
        s->origin = plus(s->origin,s->velocity);
        return;
    }
    if (s->age == 2) {
        /* US EZ00 0x800720dc samples the emitter phase before switching
         * the missile onto its forward flight axis. */
        int initial = s->source == GODHAND || s->source == VINCENT ? -89 : s->yaw;
        s->velocity = trajectory(initial,s->pitch,s->speed);
    }
    s->origin = plus(s->origin,s->velocity);
    if (s->source == GODHAND || s->source == DOZA)
        s->yaw = (s->yaw + (wrap(p->heading-s->yaw) < 0 ? -45 : 45))&4095;
    s->velocity = trajectory(s->yaw,s->pitch,s->speed);
    if (s->source == YUFFIE || s->source == SASUKE) s->origin.y += 20;
}

static void spend(ehr_combatant *p, unsigned cost) {
    p->meter = p->meter > cost ? p->meter-cost : 0;
}

/* The cord attaches 102 units beyond the wrist. On the way back the
 * game measures the initial angles here but shortens the radius around
 * the moving wrist itself (US EZ00 0x80078b08, 0x80077dac). */
static void reel(const ehr_duel *d, unsigned i, ehr_projectile *s) {
    const ehr_joint *hand = &d->player[i].pose.bone[44];
    ehr_vec end = hand->origin;
    end.x += product(102,hand->axes.row[0][0]);
    end.y += product(102,hand->axes.row[1][0]);
    end.z += product(102,hand->axes.row[2][0]);
    ehr_vec v = minus(s->origin,end);
    int height = v.y;
    v.y = 0;
    int range = ehr_distance(v,(ehr_vec){0});
    s->yaw = ehr_heading(&d->volumes,v.x,v.z);
    s->pitch = ehr_heading(&d->volumes,height,-range);
    s->length = ehr_distance((ehr_vec){0,height,range},(ehr_vec){0});
    s->returning = 1;
}

static void tether(ehr_duel *d, unsigned i, ehr_projectile *s) {
    ehr_combatant *p = &d->player[i], *q = &d->player[1-i];
    if (++s->age >= s->duration || (p->action.id != YOYO_CAST && p->action.id != YOYO_WAIT)) {
        s->duration = 0;
        return;
    }
    if (s->age >= 7 && s->age%4 == 3) spend(p,1);
    if (s->returning) {
        if (s->length <= 0) {
            s->duration = 0;
            return;
        }
        s->origin = plus(emission(p),trajectory(s->yaw,s->pitch,s->length));
        s->length -= 170;
    } else {
        if (s->age == 1) {
            s->origin = emission(p);
            s->yaw = p->actor.yaw;
            s->pitch = 512;
            s->velocity = (ehr_vec){0};
        } else if (!s->caught && q->state != EHR_GRAPPLING && q->state != EHR_PRONE &&
                   !q->costume->rig.quadruped && intersects(s,q)) {
            s->caught = s->age;
            s->origin = q->pelvis;
            q->next = PULLED;
            q->response = EHR_TETHERED;
            q->life = q->life > s->damage ? q->life-s->damage : 0;
            d->event[i] = q->life ? EHR_HIT : EHR_KO;
        }
        if (!s->caught) s->origin = plus(s->origin,s->velocity);
        int speed = s->caught && s->caught < s->age ? 2 : s->speed;
        s->pitch -= 56;
        s->velocity = trajectory(s->yaw,s->pitch,speed);
        if (s->caught) s->origin = plus(s->origin,s->velocity);
        if (s->origin.y < p->ground+204) s->origin.y = p->ground+204;
        if (s->caught ? s->age == s->caught+5 : s->age >= 15)
            reel(d,i,s);
    }
    if (s->caught && s->returning && q->state == EHR_TETHERED) {
        ehr_vec diff = minus(s->origin,q->pelvis);
        int sq = (int)(((int64_t)diff.x*diff.x + (int64_t)diff.y*diff.y +
                        (int64_t)diff.z*diff.z)/1024);
        if ((ehr_sqrt_q6(4u*sq) >> 2) < 409) s->pulling = 1;
        else s->caught = 0;
        if (s->length < 512) s->caught = 0;
    }
    if (s->returning && s->length <= 0) s->duration = 0;
}

static void power(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i], *q = &d->player[1-i];
    ehr_projectile *s = &d->shot[i];
    if (s->flash) --s->flash;
    if (s->duration && s->source == YOKO) tether(d,i,s);
    else if (s->duration) {
        if (q->state != EHR_GRAPPLING && q->state != EHR_PRONE && intersects(s,q)) {
            blast(d,i,ehr_heading(&d->volumes,s->velocity.x,s->velocity.z),s->damage);
            s->flash = 8;
            s->duration = 0;
        } else if (++s->age >= s->duration) s->duration = 0;
        else advance_shot(d,i,s);
    }
    unsigned type = p->costume->mesh.character;
    if (p->action.debit && p->tick+1 == p->action.debit_time) spend(p,p->action.debit);
    if (p->action.change && p->tick == p->action.change && p->actor.transformed) {
        spend(p,p->cost);
        p->drain = 0;
    }
    if (p->actor.transformed) {
        if (++p->drain >= 3) {
            spend(p,1);
            p->drain = 0;
        }
    } else if (blade(p)) {
        if (p->drain == 6) {
            spend(p,1);
            p->drain = 0;
        }
        ++p->drain;
    } else p->drain = 0;
    if (p->action.id == BLADE_CHARGE && p->tick%4 == 3) spend(p,1);
    if (p->state == EHR_STRIKING && p->action.fire && p->tick == p->action.fire)
        spend(p,p->cost);
    int grab = p->state == EHR_STRIKING && !p->tick && p->action.id == slot(p,EHR_CAST) &&
               slot(p,EHR_CATCH);
    if (!grab && (p->state != EHR_CASTING || p->tick+1 != p->action.fire)) return;
    spend(p,p->cost);
    int speed;
    switch (type) {
    case YOKO: speed = 350; break;
    case TIFA: case DJANGO: speed = 180; break;
    case HAN: speed = 20; break;
    case GODHAND: case DOZA: case VINCENT: speed = 252; break;
    case YUFFIE: case SASUKE: speed = 360; break;
    default: return;
    }
    *s = (ehr_projectile){.source=type,.duration=type == HAN || type == YOKO ? 50 : 25,
                          .damage=type == YOKO ? 4 : 20,.radius=307,.speed=speed,.origin=emission(p),
                          .yaw=p->actor.yaw,.previous={INT32_MAX,INT32_MAX,INT32_MAX}};
    s->velocity = turn(0,type == TIFA || type == DJANGO ? speed : 4096,s->yaw+2048);
}

/* The floor probe follows the hips in X/Z, but the wall probe covers
 * the vertical span of the body (US EZ00 0x80053ea4 and 0x80091aa8).
 * Testing the hips alone lets a runner pass through Computer's low desk. */
static void displace(ehr_duel *d, unsigned side) {
    const ehr_stage *stage = &d->stage;
    ehr_combatant *p = d->player+side;
    const ehr_ball *body = d->collision.body[side];
    int wall;
    int in_air = p->actor.absolute_y || (p->state == EHR_FALLING && !p->grounded);
    int bottom = p->pelvis.y, top = bottom;
    for (unsigned i=0; i<EHR_CONTACTS; ++i) {
        int y = d->collision.center.y + body[i].center.y;
        if (bottom > y-body[i].radius) bottom = y-body[i].radius;
        if (top < y+body[i].radius) top = y+body[i].radius;
    }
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
    p->touchdown = p->state == EHR_JUMPING && in_air && bottom < p->ground;
    if (p->touchdown)
        offset.y = p->ground-bottom;
    else if ((p->state == EHR_JUMPING || p->state == EHR_DESCENDING) &&
             p->origin.y < p->ground)
        offset.y = p->ground-p->origin.y;
    if (p->state == EHR_FALLING || p->state == EHR_STUMBLING) {
        if (p->grounded && p->origin.y < p->ground) {
            p->pelvis.y += p->ground-p->origin.y;
            p->origin.y = p->ground;
        } else if (wall) p->wall = wall;
        if (p->wall && !p->grounded && !p->bounced)
            p->life = p->life > 5 ? p->life-5 : 0;
    }
    /* US EZ00 0x80031be8, 0x80032784. A correction against a rope
     * slows steering for the first four ticks after contact. */
    if (offset.x || offset.z) p->wall_ticks = 4;
    else if (p->wall_ticks) --p->wall_ticks;
    p->origin = plus(p->origin,offset);
    p->pelvis = plus(p->pelvis,offset);
    p->post = plus(p->post,offset);
    if (p->impact) {
        static const int impulse[] = {0,256,40,20};
        ehr_vec v = turn(0,impulse[p->impact],p->impulse_yaw);
        p->origin = minus(p->origin,v);
        p->pelvis = minus(p->pelvis,v);
        if (++p->impact == 4) p->impact = 0;
    }
}

static void focus(ehr_duel *d) {
    for (unsigned j = 0; j < 2; ++j) {
        ehr_combatant *p = &d->player[j];
        ehr_vec v = minus(d->player[1-j].pelvis,p->pelvis);
        p->heading = ehr_heading(&d->volumes,v.x,v.z);
    }
}

int ehr_duel_start(ehr_duel *d, const ehr_catalog *assets, ehr_bytes data,
                   const ehr_motion_tables *tables, const ehr_costume *one, const ehr_costume *two,
                   unsigned stage) {
    if (!d || !assets || !tables || !one || !two) return 0;
    memset(d,0,sizeof *d);
    if (!ehr_stage_read(assets,data,stage,&d->stage)) return 0;
    d->tables = tables;
    d->data = data;
    d->clock = 60*EHR_TICKS_PER_SECOND;
    d->winner = -1;
    ehr_focus_start(&d->framing,&d->stage,(ehr_vec){0},(ehr_vec){0});
    if (!ehr_contact_read(data,&one->rig,&two->rig,&d->volumes) ||
        !ehr_actions_open(assets,293,&d->common)) return 0;
    d->responses = data.data + (0xd2874 - EHR_EZ_DATA_OFFSET);
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        p->costume = i ? two : one;
        unsigned id = p->costume->mesh.character;
        /* Zack shares Cloud's action bank and physical constants. */
        unsigned bank = id == 19 ? 10 : id;
        if (bank == 3 && !d->staff.data) {
            ehr_asset animation;
            if (!ehr_catalog_read(assets,454,&animation)) return 0;
            d->staff = animation.bytes;
        }
        if (!bank || bank > 17 || bank == 5 || !ehr_actions_open(assets,294+bank,&p->actions))
            return 0;
        p->life = p->trail = EHR_LIFE;
        /* US EZ00 0x80034acc selects the base or charged cost by fighter. */
        p->meter = EHR_METER;
        p->cost = data.data[0xcedcc - EHR_EZ_DATA_OFFSET + bank];
        p->weight = ehr_u16(data.data + (0xd856c - EHR_EZ_DATA_OFFSET) + 2*bank);
        p->weapon_mode = 1;
        if (!p->weight || p->weight > 512) return 0;
        p->ready = slot(p,EHR_READY);
        p->stance = slot(p,EHR_BASE_STANCE);
        if (!p->costume->rig.quadruped)
            for (unsigned n = 0; n < 2; ++n) {
                if (!load(d,p,slot(p,EHR_FLOOR+n),EHR_PRONE)) return 0;
                p->floor[n] = p->action.first;
            }
        if (!load(d,p,p->stance,EHR_STANDING)) return 0;
        p->tracking = (ehr_tracking){4095,0};
        p->actor.yaw = d->stage.yaw[i];
        p->heading = p->actor.yaw&4095;
        p->footing = p->origin = d->stage.spawn[i];
        p->last_ground = p->ground = p->origin.y;
        p->pose.bone[2].origin = p->pose.bone[46].origin = p->origin;
        p->pose.bone[46].origin.y += 1900;
    }
    /* Advance both stances through the pre-fight idle, including the
     * dependent neck tracking. No snapshots or precomputed poses. */
    const unsigned warmup = EHR_LEAD_IN;
    d->phase = (warmup+1)&1;
    for (unsigned tick = 0; tick < warmup; ++tick) {
        for (unsigned i = 0; i < 2; ++i) {
            ehr_combatant *p = &d->player[i];
            p->tick = tick % p->action.clip.ticks;
            if (!pose(d,p,&d->player[1-i],p->stance,0,0,p->actor.yaw)) return 0;
            p->pelvis = p->pose.bone[2].origin;
        }
    }
    ehr_focus_start(&d->framing,&d->stage,d->player[0].pelvis,d->player[1].pelvis);
    focus(d);
    return 1;
}

int ehr_duel_step(ehr_duel *d, unsigned pad1, unsigned pad2) {
    if (!d || !d->tables) return 0;
    d->event[0] = d->event[1] = EHR_NO_EVENT;
    if (d->finish >= 132) return 1;
    int coupled[2];
    unsigned last[2], flags[2];
    int old_yaw[2];
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        coupled[i] = d->grapple.next || p->state == EHR_GRAPPLING;
        last[i] = p->action.id;
        flags[i] = p->action.clip.flags;
        old_yaw[i] = p->actor.yaw;
        unsigned pad = d->winner >= 0 ? 0 : i ? pad2 : pad1;
        p->restart = p->state == EHR_RUNNING && direction(p->input) < 0 &&
                     direction(pad) >= 0;
        p->pressed = pad & ~p->input;
        p->input = pad;
        if (p->buffer_time && !--p->buffer_time) p->buffered = 0;
        unsigned moves = p->pressed & (EHR_HIGH|EHR_LOW|EHR_LEAP|EHR_POWER);
        if (moves &&
            (p->state != EHR_REELING || p->tick >= p->stun)) {
            p->buffered = moves | (pad & EHR_GUARD);
            p->buffer_time = p->state == EHR_DEFLECTING ? 8 :
                             p->state == EHR_STRIKING && p->costume->rig.quadruped ? 12 : 6;
        }
    }
    if ((coupled[0] || coupled[1]) && !advance_grapple(d)) return 0;
    for (unsigned n = 0; n < 2; ++n) {
        unsigned i = d->grapple.attack.partner && !d->grapple.lead ? 1-n : n;
        ehr_combatant *p = &d->player[i];
        if ((d->elapsed&1) == d->phase && p->trail > p->life) --p->trail;
        p->frozen = !coupled[i] && !p->next && !p->pause_delay && p->pause_length;
        if (p->frozen) {
            --p->pause_length;
            continue;
        }
        if (p->pause_delay) --p->pause_delay;
        if (!coupled[i] && !decide(d,i)) return 0;
        int entering = last[i] != p->action.id ||
                       (!p->tick && (p->state == EHR_ARMED || p->action.id == DJANGO_FALL));
        if (!pose(d,p,&d->player[1-i],last[i],flags[i],entering,old_yaw[i])) return 0;
        unsigned previous = p->weapon ? p->weapon_mode : 0;
        /* An interruption skips the old action's put-away command. Drop
         * the mesh and its contact volumes on the first reaction tick. */
        if (!p->tick && (p->state == EHR_REELING || p->state == EHR_FALLING ||
            p->state == EHR_STUMBLING || p->state == EHR_TETHERED ||
            p->state == EHR_GRAPPLING || p->state == EHR_STANDING)) {
            p->weapon = 0;
            p->weapon_mode = 1;
        }
        ehr_action_weapon(&p->action,p->tick+1,&p->weapon,&p->weapon_mode);
        unsigned id = p->costume->mesh.character;
        if (p->actor.transformed) p->form = 1;
        else if (p->weapon) p->form = id == SEPHIROTH && p->weapon_mode == 2 ? 2 : 1;
        else if (id == GODHAND && p->form) p->form = 2;
        else p->form = 0;
        if (p->form >= p->costume->mesh.parts) p->form = 0;
        unsigned weapon = p->weapon ? p->weapon_mode : 0;
        if (weapon != previous) {
            if (!ehr_contact_equip(d->data,i,id == ZACK ? CLOUD : id,weapon,&d->volumes)) return 0;
        }
    }
    /* US EZ00 0x80033a74. Select next tick's stance using the distance
     * from the start of this tick, before separating the new poses. */
    ehr_vec gap = minus(d->player[0].pelvis,d->player[1].pelvis);
    gap.y = 0;
    d->stance_distance = ehr_distance(gap,(ehr_vec){0});
    ehr_collision before = d->collision;
    if (!separate(d)) return 0;
    if (d->winner < 0) {
        ehr_combatant *q = &d->player[1-d->grapple.lead];
        if (q->state == EHR_GRAPPLING) {
            unsigned damage = ehr_action_damage(&q->action,q->tick+1);
            if (damage) {
                q->life = q->life > damage ? q->life - damage : 0;
                d->event[d->grapple.lead] = q->life ? EHR_HIT : EHR_KO;
            }
        }
        for (unsigned i = 0; i < 2; ++i) {
            if (d->player[i].frozen) continue;
            power(d,i);
            int hit = touch(d,&before,i);
            if (hit) {
                d->player[1-i].hit_joint = (unsigned)(hit-1);
                impact(d,i);
            }
        }
        unsigned a = d->player[0].life, b = d->player[1].life;
        if (!a || !b || !--d->clock) {
            d->winner = a > b ? 0 : b > a ? 1 : 2;
            if (a && b) d->event[0] = EHR_TIME;
        }
    } else {
        ++d->finish;
        /* No new contacts after the bell. Finish the impact flash and
         * release any cord instead of freezing it through the result. */
        for (unsigned i = 0; i < 2; ++i) {
            ehr_projectile *s = d->shot+i;
            s->duration = 0;
            if (s->flash) --s->flash;
        }
    }
    for (unsigned i=0; i<2; ++i) displace(d,i);
    ehr_focus_step(&d->framing,d->player[0].pelvis,d->player[1].pelvis,d->player[0].origin.y);
    focus(d);
    /* Aim uses the solved skeleton. A pull moves the origin for the next
     * tick without changing this tick's joint transforms or separation. */
    for (unsigned i = 0; i < 2; ++i) {
        ehr_projectile *s = &d->shot[i];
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
