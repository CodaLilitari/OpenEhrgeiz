/* Native two-player combat. See docs/native-versus.md for the supported rules.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "duel.h"
#include "numeric.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>

enum {
    STOP_FRONT = 0x5142, STOP_SIDE = 0x520a, INTERRUPT = 0x4faa, FALL = 0x4f12,
    BOUNCE = 0x4fa3, DOWN = 0x4f01, PARRY_LOW = 0x4ff2,
    DJANGO_HURT = 0x67b7, DJANGO_FALL = 0x67b3, DJANGO_DOWN = 0x6786
};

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
    p->tick = p->contact = p->skip_recovery = 0;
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
    g->release_grip = p->action.kind == 8 && p->action.id != id;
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
    if (lead && p->action.kind == 8) return paired(d,slot(p,EHR_THROW));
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

enum { GRAVITY = 677, WALL = 3720 };

/* The launch velocity is in 1/64 units. The contact time and landing
 * height are fields of the reaction, so a wall can replace the flight
 * without cutting off its landing frames. */
static void launch_velocity(ehr_combatant *p, ehr_vec v, int speed, int drag) {
    int64_t length = (int64_t)v.x*v.x + (int64_t)v.z*v.z + (int64_t)speed*speed;
    int loss = length ? (int)((int64_t)drag*drag*4096/length) : 4096;
    int part = loss < 4096 ? (int)sqrt((double)loss*4096) : 4096;
    p->lift = product(4096-part,speed);
    p->flight = (ehr_vec){product(4096-part,v.x),0,product(4096-part,v.z)};
    p->grounded = p->fraction = p->wall = 0;
}

static int launch(ehr_combatant *p) {
    ehr_bytes config = p->action.commands;
    if (config.length < 8 || !config.data[3]) return 0;
    int duration = config.data[3], target = ehr_s16(ehr_u16(config.data+4));
    int speed = duration*GRAVITY*65/200;
    int height = p->pelvis.y - target;
    speed -= (int)((int64_t)height*64*GRAVITY/speed/2);
    speed = speed*80/((int)p->weight/13 + 73);
    p->origin = p->pelvis;
    p->origin.y += (int)ehr_down(speed,7);
    int travel = p->weight > 80 ? 14 : 16;
    int yaw = (p->impulse_yaw + 512)&3072;
    ehr_vec v = turn(0,-travel*64,yaw);
    int drag = (GRAVITY*12517) >> 16;
    launch_velocity(p,v,speed,drag);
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

/* Free jumps hold the airborne pose until the remaining animation can
 * reach its landing key in time. Vertical motion keeps the 1/64 residual. */
static int leap(ehr_combatant *p) {
    ehr_bytes c = p->action.commands;
    int extended = p->action.id == slot(p,EHR_LONG_JUMP);
    unsigned offset = extended ? 20 : 12;
    if (c.length < offset+6) return 0;
    const uint8_t *key = c.data+offset;
    if (key[0] != 0x0b || !key[1] || key[1] >= key[2] || key[2] >= key[3] ||
        key[3] > p->action.clip.ticks) return 0;
    unsigned start = key[1]-1, hold = key[2]-1, land = key[3]-1;
    int target = ehr_s16(ehr_u16(key+4));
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
        ehr_vec v = p->direction < 0 ? (ehr_vec){0} : turn(0,-64*60,p->direction);
        int fraction = p->fraction;
        launch_velocity(p,v,speed*64,GRAVITY*3/4);
        p->fraction = fraction;
    } else {
        steer(p,p->heading,64);
        int remaining = (int)(land+1 - p->tick);
        int ticks = landing_time(p,target);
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
    p->fraction = dy & 63;
    p->origin.y += (int)ehr_down(dy,6);
    p->origin.x += (int)ehr_down(p->flight.x,6);
    p->origin.z += (int)ehr_down(p->flight.z,6);
    if (p->tick == land || (p->origin.y <= target && p->lift <= 0)) {
        p->tick = land;
        /* Remove the integral part of the old lift, then apply gravity
         * with the carried fraction (US EZ00 0x800286b0, 0x80031370). */
        p->origin.y = (int)(ehr_down(dy,6) - ehr_down(p->lift+GRAVITY,6));
        p->lift = 0;
    } else p->actor.absolute_y = 1;
    return 1;
}

static int fall(const ehr_duel *d, ehr_combatant *p, int done) {
    unsigned down = p->costume->rig.quadruped ? DJANGO_DOWN : DOWN;
    if (p->action.id == down) {
        if (done) --p->tick;
        return 1;
    }
    if (done) return load(d,p,down,EHR_FALLING);
    if (p->grounded) return 1;
    if (p->wall && p->action.id != BOUNCE) {
        p->actor.yaw = p->wall & 4095;
        if (!load(d,p,p->costume->rig.quadruped ? DJANGO_FALL : BOUNCE,EHR_FALLING)) return 0;
        p->wall = 0;
        p->lift = (int)ehr_down(p->lift,6)*64;
        p->origin.y += (int)ehr_down(p->lift,7);
        p->flight = (ehr_vec){0};
    }
    p->lift -= GRAVITY;
    return 1;
}

static int airborne(ehr_combatant *p) {
    if (p->action.id == DOWN || p->action.id == DJANGO_DOWN || p->grounded) return 1;
    ehr_bytes config = p->action.commands;
    if (config.length < 8) return 0;
    int step = p->lift + p->fraction;
    p->fraction = step & 63;
    int dy = (int)ehr_down(step,6);
    if (p->origin.y + dy <= ehr_s16(ehr_u16(config.data+4)) && dy < 0) {
        p->tick = config.data[2];
        p->origin.y = dy;
        p->grounded = 1;
    } else {
        p->origin.y += dy;
        p->origin.x += (int)ehr_down(p->flight.x,6);
        p->origin.z += (int)ehr_down(p->flight.z,6);
    }
    return p->tick < p->action.clip.ticks;
}

static int in_reach(const ehr_duel *d, unsigned i) {
    const ehr_combatant *p = d->player+i;
    int bearing = abs(wrap(p->actor.yaw - p->heading));
    return (bearing < 1024 || (bearing == 1024 && p->action.id == p->ready)) &&
           d->stance_distance < 3072;
}

/* Select a new action or continue the old one. A contact affects the
 * health bars immediately and changes the target's motion on the next tick. */
static int decide(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i];
    unsigned id = p->action.id;
    int dir = direction(p->input), done = ++p->tick >= p->action.clip.ticks;
    int animal = p->costume->rig.quadruped;
    if (p->next) {
        id = p->next;
        p->next = p->buffered = p->buffer_time = 0;
        if (p->response == EHR_FALLING)
            return load(d,p,animal ? DJANGO_FALL : FALL,EHR_FALLING) && launch(p);
        if (p->response == EHR_RECOILING) return load(d,p,id,EHR_RECOILING);
        if (p->state != EHR_STANDING && p->state != EHR_BLOCKING)
            p->origin = (ehr_vec){p->pelvis.x,0,p->pelvis.z};
        p->repeat = p->response == EHR_DEFLECTING && p->state == EHR_DEFLECTING;
        return load(d,p,animal ? DJANGO_HURT : id,p->response);
    }
    if (p->state == EHR_FALLING) return fall(d,p,done);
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
    if ((id == INTERRUPT && p->tick >= 21) ||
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
        return load(d,p,p->recover,EHR_STRIKING);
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
            if (dir == p->direction || ((cycling || animal) && dir >= 0)) {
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
        if (!done && !recovered && (p->state != EHR_BRAKING || p->tick < 10)) return 1;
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
        p->buffered = p->buffer_time = 0;
        if (key&EHR_LEAP) {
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
        return load(d,p,slot(p,act),EHR_STRIKING);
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
    p->actor.origin = (ehr_vec){v.x,0,v.z};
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
    for (unsigned i = 1; i <= 2; ++i) {
        unsigned shift = i == 2 && p->costume->mesh.character == 4 ? 1 : 4;
        settle_target(p,next,i,shift);
        memset(tr->rotation + 3*(i*2+1),0,3*sizeof(int16_t));
    }
}

static int pose(ehr_duel *d, ehr_combatant *p, const ehr_combatant *other,
                unsigned last, unsigned last_flags, int entering, int old_yaw) {
    const ehr_action *a = &p->action;
    const ehr_rig *rig = &p->costume->rig;
    ehr_sample sample;
    p->actor.absolute_y = 0;
    if (p->state == EHR_FALLING && !airborne(p)) return 0;
    if (p->state == EHR_JUMPING && !leap(p)) return 0;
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
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        break;
    case EHR_BLOCKING:
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        break;
    case EHR_RECOVERING:
        duration = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        recovery = 8;
        break;
    case EHR_JUMPING:
        if (rig->quadruped) duration = recovery = 16;
        else recovery = 8;
        if (p->skip_recovery) recovery = 0;
        if (rig->quadruped ? p->tick < a->commands.data[6] : p->tick+4 < a->clip.ticks)
            p->actor.aim = EHR_FREE;
        break;
    case EHR_RUNNING:
        if (a->id == slot(p,EHR_RUN) || a->id == slot(p,EHR_RUN+1)) {
            int previous = p->actor.yaw;
            if (!rig->quadruped && entering && last != slot(p,EHR_RUN) && last != slot(p,EHR_RUN+1))
                p->actor.yaw = p->direction;
            else steer(p,p->direction,p->wall_ticks ? 32 : 80);
            ehr_vec center = {p->pelvis.x,0,p->pelvis.z};
            p->actor.origin = rig->quadruped ? minus(center,turn(0,102,previous)) :
                                              plus(center,turn(0,-102,p->actor.yaw));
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
    case EHR_STRIKING:
        if (entering && !rig->quadruped && last >= 0x51d3 && last <= 0x51d6)
            p->actor.yaw = (p->actor.yaw + limit(wrap(p->heading-p->turn_yaw),64))&4095;
        else if (!p->contact && p->tick < a->finish &&
                 !(rig->quadruped && abs(wrap(p->heading-p->actor.yaw)) >= 1024))
            steer(p,p->heading,a->id == slot(p,EHR_GRAB) && !rig->quadruped ? 128 : 64);
        if (!rig->quadruped && a->id == slot(p,EHR_GRAB)) duration = 16;
        if (p->tick < a->recovery) p->actor.aim = EHR_FREE;
        if (a->clip.flags&128) anchor = 2;
        recovery = duration == 16 ? 16 : 8;
        break;
    case EHR_GRAPPLING:
        p->actor.aim = EHR_FREE;
        duration = a->kind == 7 ? 4 : a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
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
    case EHR_GETTING_UP:
        p->actor.aim = EHR_FREE;
        if (a->clip.flags&128) anchor = 2;
        duration = recovery = 16;
        steer(p,p->heading+((a->id == slot(p,EHR_WAKE_BACK) ||
              (p->tick && (a->id == slot(p,EHR_WAKE+1) || a->id == slot(p,EHR_WAKE_BACK+1)))) ? 2048 : 0),32);
        break;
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
    case EHR_REELING:
    case EHR_FALLING:
        p->actor.aim = EHR_FREE;
        duration = 1;
        if (p->state == EHR_REELING && entering && (a->clip.flags&96) == 96) align_origin(p);
        if (rig->quadruped) duration = p->state == EHR_FALLING ? 16 : 4;
        else if (a->id == DOWN) duration = 16;
        if (p->state == EHR_REELING && a->id != INTERRUPT)
            recovery = a->clip.ticks < 32 ? a->clip.ticks/2 : 16;
        if (a->clip.flags&128) anchor = 2;
        break;
    default: break;
    }
    int keep = (last == p->stance || last == p->ready) && p->state == EHR_STANDING;
    if (p->state == EHR_BLOCKING &&
        (last == slot(p,EHR_BLOCK) || last == slot(p,EHR_FAR_BLOCK) ||
         last == p->stance || last == p->ready)) keep = 1;
    if (entering && duration > 1 && (!keep || (rig->quadruped && p->state == EHR_STANDING)))
        align_origin(p);
    if (entering && a->immediate && (p->state == EHR_STRIKING || p->state == EHR_RECOVERING ||
                                    p->state == EHR_RECOILING)) duration = 1;
    if (!p->tick && (p->state != EHR_TURNING || rig->quadruped) &&
        (a->clip.flags&8) && a->clip.auxiliary >= 3)
        for (unsigned n = 0; n < 3; ++n)
            sample.channel[18+n] = ehr_s16(sample.channel[18+n] + a->clip.aux[a->clip.auxiliary-3+n]);
    if (entering && (a->id == 0x50ba || a->id == 0x50bb ||
                     (rig->quadruped && last == slot(p,EHR_RUN))))
        p->actor.origin = plus(p->actor.origin,turn(0,-102,p->actor.yaw));
    if (recovery) {
        unsigned left = a->clip.ticks - p->tick;
        if (rig->quadruped) {
            if (p->state == EHR_REELING) recovery = 8;
            ehr_recover_quadruped(&a->last,&p->idle,left,recovery,&sample);
        } else if ((p->state == EHR_TURNING || p->state == EHR_GRAPPLING ||
                    p->state == EHR_GETTING_UP) && left < recovery) {
            /* Recover the limbs around the pelvis in the exit frame. */
            const ehr_pairing *link = p == &d->player[d->grapple.lead] ?
                                      &d->grapple.attack : &d->grapple.victim;
            unsigned down = p->state == EHR_GRAPPLING ? link->floor : 0;
            int yaw = p->state == EHR_GRAPPLING ? link->turn :
                      p->state == EHR_TURNING || abs(a->last.channel[19]) > 1024 ? 2048 : 0;
            ehr_sample idle = down ? p->floor[down-EHR_FLOOR] : p->idle;
            for (unsigned n = 0; n < 18; n += 3) {
                ehr_vec v = turn(idle.channel[n],idle.channel[n+2],yaw);
                idle.channel[n] = ehr_s16(v.x);
                idle.channel[n+2] = ehr_s16(v.z);
            }
            ehr_blend_recover(&a->last,&idle,left,recovery,anchor,&sample);
            if (down || (p->state == EHR_GRAPPLING && (yaw&4095)) ||
                (p->state == EHR_GETTING_UP && yaw)) {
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
            if (lead ? d->grapple.attack.floor : d->grapple.victim.floor) {
                for (unsigned n = 0; n < 6; ++n) {
                    unsigned shift = (lead ? n == 0 : n >= 3) ? 1 : 4;
                    settle_target(p,&q,n,shift);
                    p->transition.point_time[n] = (unsigned char)(1u<<shift);
                }
            }
        }
        if (a->id == DJANGO_HURT) settle_target(p,&q,0,2);
        if (foot >= 0 && duration > 1) {
            p->actor.origin.x -= (int)duration*p->transition.step[0].x;
            p->actor.origin.z -= (int)duration*p->transition.step[0].z;
        }
    }
    if (entering && (abs(p->actor.yaw - old_yaw) >= 911 ||
        p->state == EHR_PRONE || p->state == EHR_GETTING_UP ||
        (p->state == EHR_GRAPPLING && (p == &d->player[d->grapple.lead] ?
         d->grapple.attack.floor : d->grapple.victim.floor)))) {
        memset(p->transition.rotation+9,0,3*sizeof(int16_t));
        memset(p->transition.rotation+15,0,3*sizeof(int16_t));
    }
    if (entering && a->id == DOWN) settle(p,&q);
    ehr_vec planted = q.point[2];
    ehr_transition_apply(&p->transition,p->tick,&q);
    if (rig->quadruped && !p->tick) {
        for (unsigned i = 57; i < 62; ++i)
            q.rotation[i] = ehr_s16(p->targets.rotation[i] -
                (entering && duration > 1 ? p->transition.rotation[i] : 0));
    }
    if (a->id == DOWN && p->tick && p->costume->mesh.character == 4) q.point[2] = planted;
    p->targets = q;
    int blending = p->tick + 1 < p->transition.duration;
    if (!ehr_rig_face(&d->volumes,rig,&q,&other->pose,&p->tracking,blending,d->framing.eye,&p->actor))
        return 0;
    ehr_actor actor = p->actor;
    ehr_grapple *g = &d->grapple;
    int lead = p == &d->player[g->lead];
    if (p->state == EHR_GRAPPLING && !lead && p->tick+1 < g->victim.hit) {
        int height = q.point[0].y, offset = g->lift;
        if (height > 1024 && offset > 0)
            offset += (int)ehr_down((height-1024)*((int)other->costume->rig.height-214),8);
        actor.absolute_y = 1;
        q.point[0].y += offset;
        for (unsigned i = 1; i < 6; ++i) q.point[i].y += offset;
    }
    if (!ehr_rig_track(rig,&q,&actor,&p->tracking,&p->pose)) return 0;
    if (p->state == EHR_GRAPPLING) {
        int clinch = d->player[g->lead].action.id == slot(&d->player[g->lead],EHR_CLINCH);
        int hold = d->player[g->lead].action.kind == 8;
        int release = g->release_grip;
        if (clinch || hold || release)
            ehr_rig_clinch(rig,&p->targets,&actor,&other->costume->rig,&other->pose,lead,
                           hold ? 4 : p->tick,release,&g->hands,&p->pose);
    }
    /* Crouching actions can drive a foot below the ring. Lift all the
     * solved joints together without feeding the correction back into the
     * authored targets or the aiming calculation (US EZ00 0x80048b4c). */
    if (!rig->quadruped && p->state != EHR_FALLING && (ehr_u32(a->commands.data)&0x10008) == 8) {
        int y = p->pose.bone[12].origin.y, other_y = p->pose.bone[20].origin.y;
        if (other_y < y) y = other_y;
        if (y < 0)
            for (unsigned i = 0; i < EHR_BONES; ++i)
                p->pose.bone[i].origin.y -= y;
    }
    return 1;
}

/* A charge transfers more of the separation to the moving fighter.
 * The same holds during the aiming part of an attack, before contact. */
static int mass(const ehr_combatant *p, const ehr_combatant *other) {
    if (p->grounded || p->state == EHR_PRONE ||
        (p->state == EHR_GETTING_UP && p->tick < 8)) return (int)p->weight*32;
    int rush = other->state == EHR_RUNNING || other->state == EHR_BRAKING;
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
        p->post = turn(0,force * weights[1-i]/total,p->heading);
        p->origin = plus(p->actor.origin,p->post);
        p->pelvis = plus(p->pose.bone[2].origin,p->post);
    }
    return 1;
}

static int touch(const ehr_duel *d, const ehr_collision *before, unsigned i) {
    const ehr_combatant *p = &d->player[i];
    const ehr_action *a = &p->action;
    if (d->grapple.next || d->player[1-i].state == EHR_GRAPPLING ||
        p->contact || p->state != EHR_STRIKING || !a->damage ||
        p->tick+1 < a->start || p->tick+1 >= a->finish) return 0;
    if (d->player[1-i].state == EHR_BLOCKING && a->level == 0) return 0;
    return ehr_strike(&d->volumes,before,&d->collision,i,a->group);
}

static void impact(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i], *other = &d->player[1-i];
    if (p->action.id == slot(p,EHR_GRAB) && slot(p,EHR_CLINCH)) {
        if (other->costume->rig.quadruped || other->state == EHR_FALLING ||
            other->state == EHR_JUMPING || other->state == EHR_PRONE ||
            other->state == EHR_GETTING_UP || p->next || other->next) return;
        p->contact = 1;
        /* Lee skips the shared clinch on a successful standing grab. */
        unsigned grab = p->costume->mesh.character == 3 ? EHR_THROW : EHR_CLINCH;
        d->grapple = (ehr_grapple){.lead=i, .next=slot(p,grab),
                                   .yaw=(p->actor.yaw+512)&3072};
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
    unsigned side = ((unsigned)(other->impulse_yaw - other->actor.yaw + 2560) >> 10)&3;
    int ducking = (other->action.commands.data[0]&8) != 0;
    unsigned column = (ducking ? 8u : 0u) + side*2 + (unsigned)guard;
    other->next = ehr_u16(d->responses + row*32 + column*2);
    other->response = guard ? EHR_DEFLECTING : EHR_REELING;
    if (guard) {
        if (a->recoil && !p->next) {
            p->next = a->recoil;
            p->response = EHR_RECOILING;
        }
        d->event[i] = EHR_DEFLECT;
        return;
    }
    other->life = damage < other->life ? other->life - damage : 0;
    if (!other->life) {
        other->next = FALL;
        other->response = EHR_FALLING;
    }
    d->event[i] = other->life ? EHR_HIT : EHR_KO;
}

static void displace(ehr_combatant *p) {
    /* The Ring's corner planes are at -3549 and +3413 along Z.
     * The actor extends another 512 units from the pelvis. */
    int x = abs(p->pelvis.x), z = abs(p->pelvis.z);
    int end = p->pelvis.z < 0 ? 3549 : 3413;
    int xlimit = z > end && x < z ? 3549-512 : WALL;
    int zlimit = x > 3549 && z <= x ? end-512 : WALL;
    if (p->state == EHR_JUMPING && p->origin.y < 0) {
        p->pelvis.y -= p->origin.y;
        p->post.y -= p->origin.y;
        p->origin.y = 0;
    }
    if (p->state == EHR_FALLING) {
        if (p->grounded && p->origin.y < 0) {
            p->pelvis.y -= p->origin.y;
            p->origin.y = 0;
        } else if (z > zlimit)
            p->wall = p->pelvis.z > 0 ? 2048 : 4096;
        else if (x > xlimit) p->wall = p->pelvis.x > 0 ? 3072 : 1024;
    }
    ehr_vec offset = {limit(p->pelvis.x,xlimit) - p->pelvis.x,0,
                      limit(p->pelvis.z,zlimit) - p->pelvis.z};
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
                   const ehr_motion_tables *tables, const ehr_costume *one, const ehr_costume *two) {
    if (!d || !assets || !tables || !one || !two) return 0;
    memset(d,0,sizeof *d);
    d->tables = tables;
    d->clock = 60*EHR_TICKS_PER_SECOND;
    d->winner = -1;
    ehr_focus_start(&d->framing,(ehr_vec){0},(ehr_vec){0});
    if (!ehr_contact_read(data,&one->rig,&two->rig,&d->volumes) ||
        !ehr_actions_open(assets,293,&d->common)) return 0;
    d->responses = data.data + (0xd2874 - EHR_EZ_DATA_OFFSET);
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        p->costume = i ? two : one;
        unsigned id = p->costume->mesh.character;
        /* Zack shares Cloud's action bank and physical constants. */
        unsigned bank = id == 19 ? 10 : id;
        if (!bank || bank > 17 || bank == 5 || !ehr_actions_open(assets,294+bank,&p->actions))
            return 0;
        p->life = p->trail = EHR_LIFE;
        p->weight = ehr_u16(data.data + (0xd856c - EHR_EZ_DATA_OFFSET) + 2*bank);
        if (!p->weight || p->weight > 512) return 0;
        p->ready = slot(p,EHR_READY);
        p->stance = slot(p,EHR_BASE_STANCE);
        if (!p->costume->rig.quadruped)
            for (unsigned n = 0; n < 2; ++n) {
                if (!load(d,p,slot(p,EHR_FLOOR+n),EHR_PRONE)) return 0;
                p->floor[n] = p->action.first;
            }
        if (!load(d,p,p->stance,EHR_STANDING)) return 0;
        p->idle = p->action.first;
        p->tracking = (ehr_tracking){4095,0};
        p->heading = p->actor.yaw = i ? 1024 : 3072;
        p->origin.x = i ? 1160 : -1160;
        p->pose.bone[2].origin = p->pose.bone[46].origin = p->origin;
        p->pose.bone[46].origin.y = 1900;
    }
    /* Advance both stances through the pre-fight idle, including the
     * dependent neck tracking. No snapshots or precomputed poses. */
    const unsigned warmup = 129;
    d->phase = (warmup+1)&1;
    for (unsigned tick = 0; tick < warmup; ++tick) {
        for (unsigned i = 0; i < 2; ++i) {
            ehr_combatant *p = &d->player[i];
            p->tick = tick % p->action.clip.ticks;
            if (!pose(d,p,&d->player[1-i],p->stance,0,0,p->actor.yaw)) return 0;
            p->pelvis = p->pose.bone[2].origin;
        }
    }
    ehr_focus_start(&d->framing,d->player[0].pelvis,d->player[1].pelvis);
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
        p->pressed = pad & ~p->input;
        p->input = pad;
        if (p->buffer_time && !--p->buffer_time) p->buffered = 0;
        unsigned moves = p->pressed & (EHR_HIGH|EHR_LOW|EHR_LEAP);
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
        if ((!coupled[i] && !decide(d,i)) ||
            !pose(d,p,&d->player[1-i],last[i],flags[i],last[i] != p->action.id,old_yaw[i])) return 0;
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
        for (unsigned i = 0; i < 2; ++i)
            if (touch(d,&before,i)) impact(d,i);
        unsigned a = d->player[0].life, b = d->player[1].life;
        if (!a || !b || !--d->clock) {
            d->winner = a > b ? 0 : b > a ? 1 : 2;
            if (a && b) d->event[0] = EHR_TIME;
        }
    } else ++d->finish;
    displace(d->player);
    displace(d->player+1);
    ehr_focus_step(&d->framing,d->player[0].pelvis,d->player[1].pelvis);
    focus(d);
    ++d->elapsed;
    return 1;
}
