/* Native two-player combat. See docs/native-versus.md for the supported rules.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "duel.h"
#include "numeric.h"
#include <string.h>
#include <stdlib.h>
#include <math.h>

enum {
    STOP_FRONT = 0x5142, STOP_SIDE = 0x520a, PARRY = 0x4ff5,
    HURT_HIGH = 0x4fa7, HURT_LOW = 0x4fb1, HURT_SIDE = 0x4fa9,
    INTERRUPT = 0x4faa, STAGGER = 0x4fc7, FALL = 0x4f12,
    BOUNCE = 0x4fa3, DOWN = 0x4f01, PARRY_LOW = 0x4ff2, PARRY_STRONG = 0x4ff8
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

static int load(const ehr_duel *d, ehr_combatant *p, unsigned id, ehr_state state) {
    if (!id || !ehr_action_load(d->tables, &p->actions, &d->common, id, &p->action)) return 0;
    p->tick = p->contact = 0;
    p->state = state;
    return 1;
}

enum { GRAVITY = 677, WALL = 3720, RAIL = 2901 };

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

/* Free jumps hold the airborne pose until the remaining animation can
 * reach its landing key in time. Vertical motion keeps the 1/64 residual. */
static int leap(ehr_combatant *p) {
    ehr_bytes c = p->action.commands;
    if (c.length < 16 || !c.data[13] || c.data[13] >= c.data[14] ||
        c.data[14] >= c.data[15] || c.data[15] > p->action.clip.ticks) return 0;
    unsigned start = c.data[13]-1, hold = c.data[14]-1, land = c.data[15]-1;
    if (p->tick < start || p->tick > land) return 1;
    if (p->tick == start) {
        int ticks = (int)(land-start+1);
        int speed = (1034-p->pelvis.y)/ticks + 5*(ticks+1);
        int gain = p->costume->mesh.character == 4 ? 1290 : 1556;
        speed = speed*gain/1024;
        p->origin = p->pelvis;
        p->origin.y += speed;
        ehr_vec v = p->direction < 0 ? (ehr_vec){0} : turn(0,-64*60,p->direction);
        launch_velocity(p,v,speed*64,GRAVITY*3/4);
    } else {
        steer(p,p->heading,64);
        if (p->tick == hold+1) {
            int n = (int)(land-hold);
            int h = (p->origin.y-1034)*64 + p->fraction + p->lift*n - GRAVITY*n*(n+1)/2;
            if (h > 0) --p->tick;
        }
        p->lift -= GRAVITY;
    }
    int dy = p->lift + p->fraction;
    p->fraction = dy & 63;
    p->origin.y += (int)ehr_down(dy,6);
    p->origin.x += (int)ehr_down(p->flight.x,6);
    p->origin.z += (int)ehr_down(p->flight.z,6);
    if (p->tick == land || (p->origin.y <= 1034 && p->lift <= 0)) {
        p->tick = land;
        p->origin.y = p->costume->mesh.character == 4 ? -10 : -11;
        p->lift = 0;
    }
    return 1;
}

static int fall(const ehr_duel *d, ehr_combatant *p, int done) {
    if (p->action.id == DOWN) {
        if (done) --p->tick;
        return 1;
    }
    if (done) return load(d,p,DOWN,EHR_FALLING);
    if (p->grounded) return 1;
    if (p->wall && p->action.id != BOUNCE) {
        p->actor.yaw = p->wall & 4095;
        if (!load(d,p,BOUNCE,EHR_FALLING)) return 0;
        p->lift = (int)ehr_down(p->lift,6)*64;
        p->origin.y += (int)ehr_down(p->lift,7);
        p->flight = (ehr_vec){0};
    }
    p->lift -= GRAVITY;
    return 1;
}

static int airborne(ehr_combatant *p) {
    if (p->action.id == DOWN || p->grounded) return 1;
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

/* Select a new action or continue the old one. A contact affects the
 * health bars immediately and changes the target's motion on the next tick. */
static int decide(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i];
    unsigned id = p->action.id;
    int dir = direction(p->input), done = ++p->tick >= p->action.clip.ticks;
    if (p->next) {
        id = p->next;
        p->next = p->buffered = p->buffer_time = 0;
        if (id == FALL)
            return load(d,p,id,EHR_FALLING) && launch(p);
        if (p->state != EHR_STANDING && p->state != EHR_BLOCKING)
            p->origin = (ehr_vec){p->pelvis.x,0,p->pelvis.z};
        int deflected = id == PARRY || id == PARRY_LOW || id == PARRY_STRONG;
        p->repeat = deflected && p->state == EHR_DEFLECTING;
        p->stun = p->repeat ? 7 : id == PARRY_LOW ? 11 : id == PARRY_STRONG ? 12 : 14;
        return load(d,p,id,deflected ? EHR_DEFLECTING : EHR_REELING);
    }
    if (p->state == EHR_FALLING) return fall(d,p,done);
    if (p->state == EHR_DEFLECTING && p->repeat && p->tick > p->stun)
        return load(d,p,p->stance,EHR_STANDING);
    if (p->state == EHR_BLOCKING) {
        if (id == slot(p,EHR_BLOCK) && !done) return 1;
        if (p->input&EHR_GUARD) {
            if (id != slot(p,EHR_CROUCH)) return load(d,p,slot(p,EHR_CROUCH),EHR_BLOCKING);
            if (done) {
                p->tick = 0;
                p->transition.duration = 1;
            }
            return 1;
        }
        return load(d,p,slot(p,EHR_STAND_UP),EHR_RECOVERING);
    }
    if (p->state == EHR_RECOVERING) {
        if (!done) return 1;
        return load(d,p,p->ready,EHR_STANDING);
    }
    if (id == PARRY_LOW && done && (p->input&EHR_GUARD))
        return load(d,p,slot(p,EHR_CROUCH),EHR_BLOCKING);
    if ((id == INTERRUPT && p->tick >= 21) || (id == 0x5928 && p->tick >= p->action.recovery))
        return load(d,p,slot(p,EHR_RISE),EHR_RECOVERING);
    if (p->state == EHR_TURNING) {
        if (p->tick < 5 && !done) return 1;
        p->actor.yaw = (p->actor.yaw + p->targets.rotation[1]) & 4095;
        return load(d,p,p->recover,EHR_STRIKING);
    }
    if (p->state == EHR_RUNNING) {
        int cycling = id == slot(p,EHR_RUN) || id == slot(p,EHR_RUN+1);
        if (!(p->buffered || (p->input&EHR_GUARD))) {
            if (cycling && dir < 0) {
                if (!done) return 1;
                if (p->action.commands.length < 32) return 0;
                return load(d,p,ehr_u16(p->action.commands.data+30),EHR_BRAKING);
            }
            if (dir == p->direction || (cycling && dir >= 0)) {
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
        if (p->state == EHR_STRIKING && p->contact && (p->buffered & (EHR_LOW|EHR_HIGH))) {
            unsigned link = ehr_action_follow(&p->action,p->tick+1,p->buffered & EHR_LOW ? 2 : 0);
            if (link) {
                p->buffered = p->buffer_time = 0;
                d->event[i] = EHR_SWING;
                return load(d,p,link,EHR_STRIKING);
            }
        }
        if (!done && (p->state != EHR_BRAKING || p->tick < 10)) return 1;
        if (!done && !p->buffered && dir < 0) return 1;
        if (done && !p->buffered && dir < 0 && !(p->input&EHR_GUARD))
            return load(d,p,p->stance,EHR_STANDING);
    }
    if (p->buffered && d->winner < 0) {
        unsigned key = p->buffered;
        unsigned act = key&EHR_LOW ? EHR_KICK : EHR_PUNCH;
        p->buffered = p->buffer_time = 0;
        if (key&EHR_LEAP) {
            p->direction = dir;
            return load(d,p,slot(p,EHR_JUMP),EHR_JUMPING);
        }
        d->event[i] = EHR_SWING;
        int bearing = wrap(p->heading - p->actor.yaw);
        if (abs(bearing) > 512) {
            p->turn_yaw = (p->actor.yaw + (bearing < 0 ? -1024 : 1024))&4095;
            p->recover = slot(p,act);
            return load(d,p,slot(p,bearing < 0 ? 62 : 63),EHR_TURNING);
        }
        return load(d,p,slot(p,act),EHR_STRIKING);
    }
    if ((p->input&EHR_GUARD) && d->winner < 0)
        return load(d,p,slot(p,EHR_BLOCK),EHR_BLOCKING);
    if (dir >= 0 && d->winner < 0) {
        unsigned way = ((unsigned)(dir - p->actor.yaw + 256) >> 9) & 7;
        p->direction = dir;
        p->run_yaw = (dir - (int)way*512)&4095;
        return load(d,p,slot(p,EHR_START_RUN + way),EHR_RUNNING);
    }
    if (p->state != EHR_STANDING) return load(d,p,p->stance,EHR_STANDING);
    if (p->ready != p->stance) {
        int bearing = abs(wrap(p->actor.yaw - p->heading));
        ehr_vec v = minus(d->player[1-i].pelvis,p->pelvis);
        v.y = 0;
        int ready = (bearing < 1024 || (bearing == 1024 && id == p->ready)) &&
                    ehr_distance(v,(ehr_vec){0}) < 3000;
        if (id == p->ready && p->tick+1 >= p->action.clip.ticks && !ready)
            return load(d,p,p->stance,EHR_STANDING);
        if (d->elapsed >= i && id != p->ready && ready)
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
        int n = clip->aux[clip->auxiliary - 1];
        if (clip->flags&32) v = plus(v,turn(0,n,yaw));
        if (clip->flags&64) v = plus(v,turn(n,0,yaw));
    }
    p->actor.origin = (ehr_vec){v.x,0,v.z};
}

/* On landing the ankles settle independently. The foot angles already
 * describe the planted orientation. Do not roll them through the floor. */
static void settle(ehr_combatant *p, const ehr_targets *next) {
    ehr_transition *tr = &p->transition;
    for (unsigned i = 1; i <= 2; ++i) {
        ehr_vec old = p->targets.point[i], diff = minus(old,next->point[i]);
        unsigned shift = i == 2 && p->costume->mesh.character == 4 ? 1 : 4;
        tr->step[i] = (ehr_vec){(int)ehr_down(diff.x,shift), (int)ehr_down(diff.y,shift),
                                (int)ehr_down(diff.z,shift)};
        tr->initial[i] = minus(old,tr->step[i]);
        memset(tr->rotation + 3*(i*2+1),0,3*sizeof(int16_t));
    }
}

static int pose(const ehr_duel *d, ehr_combatant *p, const ehr_combatant *other,
                unsigned last, int entering, int old_yaw) {
    const ehr_action *a = &p->action;
    ehr_sample sample;
    if (p->state == EHR_FALLING && !airborne(p)) return 0;
    if (p->state == EHR_JUMPING && !leap(p)) return 0;
    if (!ehr_motion_sample(&a->clip, p->tick, &sample)) return 0;
    if (p->state == EHR_FALLING && a->id != DOWN && !p->grounded) {
        int y = sample.channel[1];
        for (unsigned j = 1; j < 18; j += 3)
            sample.channel[j] = ehr_s16(sample.channel[j] - y);
    }
    p->actor.origin = p->origin;
    p->actor.aim = EHR_LOCKED;
    unsigned duration = 4, recovery = 0;
    int anchor = 0;
    switch (p->state) {
    case EHR_STANDING:
        duration = a->id == 0x6b81 ? 16 : 15;
        break;
    case EHR_BLOCKING:
        duration = a->id == slot(p,EHR_BLOCK) ? 7 : 15;
        break;
    case EHR_RECOVERING:
        duration = 7;
        recovery = 8;
        break;
    case EHR_JUMPING:
        if (p->tick+4 < a->clip.ticks) p->actor.aim = EHR_FREE;
        recovery = 8;
        break;
    case EHR_RUNNING:
        if (a->id == slot(p,EHR_RUN) || a->id == slot(p,EHR_RUN+1)) {
            if (entering && last != slot(p,EHR_RUN) && last != slot(p,EHR_RUN+1))
                p->actor.yaw = p->direction;
            else steer(p,p->direction,80);
            p->actor.origin = plus((ehr_vec){p->pelvis.x,0,p->pelvis.z},turn(0,-102,p->actor.yaw));
            duration = 1;
        } else steer(p,entering ? p->direction : p->run_yaw,80);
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
        duration = 10;
        p->actor.aim = EHR_FREE;
        if (!p->tick && a->clip.auxiliary >= 3)
            for (unsigned n=0; n<3; ++n)
                sample.channel[18+n] = ehr_s16(sample.channel[18+n] + a->clip.aux[n]);
        break;
    case EHR_STRIKING:
        if (entering && (last == 0x51d3 || last == 0x51d4))
            p->actor.yaw = (p->actor.yaw + limit(wrap(p->heading-p->turn_yaw),64))&4095;
        else if (!p->contact && p->tick < a->finish) steer(p,p->heading,64);
        if (p->tick < a->recovery) p->actor.aim = EHR_FREE;
        recovery = 8;
        break;
    case EHR_DEFLECTING:
        steer(p,p->heading,32);
        if (p->tick < p->stun) p->actor.aim = EHR_FREE;
        if (p->repeat && !p->tick) align_origin(p);
        duration = 1;
        recovery = a->id == PARRY_LOW ? 0 : a->id == PARRY_STRONG ? 16 : 15;
        anchor = 2;
        break;
    case EHR_REELING:
    case EHR_FALLING:
        p->actor.aim = EHR_FREE;
        duration = 1;
        if (a->id == DOWN) duration = 16;
        if (p->state == EHR_REELING && a->id != INTERRUPT) recovery = a->id == STAGGER ? 16 : 15;
        if (a->clip.flags&128) anchor = 2;
        break;
    default: break;
    }
    int keep = (last == p->stance || last == p->ready) && p->state == EHR_STANDING;
    if (p->state == EHR_BLOCKING &&
        (last == slot(p,EHR_BLOCK) || last == p->stance || last == p->ready)) keep = 1;
    if (entering && duration > 1 && !keep)
        align_origin(p);
    if (entering && (a->id == 0x50ba || a->id == 0x50bb))
        p->actor.origin = plus(p->actor.origin,turn(0,-102,p->actor.yaw));
    if (recovery) ehr_blend_recover(&a->last,&p->idle,a->clip.ticks - p->tick,
                                     recovery,anchor,&sample);
    ehr_targets q;
    if (!ehr_rig_place(&sample,&p->actor,&q)) return 0;
    if (entering) {
        int foot = p->transition.duration && (last == PARRY || last == HURT_HIGH ||
                   last == PARRY_LOW || last == PARRY_STRONG || last == INTERRUPT ||
                   (last == p->ready && last != p->stance)) ? 2 : -1;
        if (!ehr_blend_begin(&p->targets,&q,duration,foot,&p->transition)) return 0;
        if (foot >= 0 && duration > 1) {
            p->actor.origin.x -= (int)duration*p->transition.step[0].x;
            p->actor.origin.z -= (int)duration*p->transition.step[0].z;
        }
    }
    if (entering && abs(p->actor.yaw - old_yaw) >= 911) {
        memset(p->transition.rotation+9,0,3*sizeof(int16_t));
        memset(p->transition.rotation+15,0,3*sizeof(int16_t));
    }
    if (entering && a->id == DOWN) settle(p,&q);
    ehr_vec planted = q.point[2];
    ehr_transition_apply(&p->transition,p->tick,&q);
    if (a->id == DOWN && p->tick && p->costume->mesh.character == 4) q.point[2] = planted;
    p->targets = q;
    const ehr_rig *rig = &p->costume->rig;
    int blending = p->tick + 1 < p->transition.duration;
    return ehr_rig_face(&d->volumes,rig,&q,&other->pose,&p->tracking,blending,d->framing.eye,&p->actor) &&
           ehr_rig_track(rig,&q,&p->actor,&p->tracking,&p->pose);
}

/* A charge transfers more of the separation to the moving fighter.
 * The same holds during the aiming part of an attack, before contact. */
static int mass(const ehr_combatant *p, const ehr_combatant *other) {
    if (p->grounded) return (int)p->weight*32;
    int rush = other->state == EHR_RUNNING || other->state == EHR_BRAKING;
    int aim = other->state == EHR_STRIKING && !other->contact &&
              other->tick < other->action.finish;
    return (int)p->weight * (rush || aim || p->state == EHR_BLOCKING ? 16 : 1);
}

static int separate(ehr_duel *d) {
    ehr_combatant *a = d->player, *b = a+1;
    if (!ehr_collide(&d->volumes,&a->pose,&b->pose,&d->collision)) return 0;
    unsigned mask_a = ehr_action_ignore(&a->action,a->tick+1);
    unsigned mask_b = ehr_action_ignore(&b->action,b->tick+1);
    if (mask_a || mask_b) {
        d->collision.overlap = 0;
        for (unsigned i = 0; i < EHR_CONTACTS; ++i)
            for (unsigned j = 0; j < EHR_CONTACTS; ++j) {
                if ((mask_a & (1u << i)) || (mask_b & (1u << j))) continue;
                int depth = ehr_overlap(d->collision.body[0][i],d->collision.body[1][j]);
                if (depth > d->collision.overlap) d->collision.overlap = depth;
            }
    }
    int force = (d->collision.overlap - 40)*1433/1024;
    int gap = 512 - ehr_distance(a->pose.bone[2].origin,b->pose.bone[2].origin);
    if (force < gap) force = gap;
    if (force < 0) force = 0;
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

static int touch(const ehr_duel *d, unsigned i) {
    const ehr_combatant *p = &d->player[i];
    const ehr_action *a = &p->action;
    if (p->contact || p->state != EHR_STRIKING || !a->damage ||
        p->tick+1 < a->start || p->tick+1 > a->finish) return 0;
    unsigned limb = a->group == 1 ? EHR_LEFT_HAND :
                    a->group == 5 || a->group == 20 ? EHR_LEFT_FOOT :
                    a->group == 6 ? EHR_RIGHT_FOOT : EHR_RIGHT_HAND;
    const ehr_ball *attacker = d->collision.body[i], *target = d->collision.body[1-i];
    if (d->player[1-i].state == EHR_BLOCKING && a->level == 0) return 0;
    unsigned count = a->group == 5 ? 4 : 2;
    for (unsigned j = 0; j < EHR_CONTACTS; ++j)
        for (unsigned k = 0; k < count; ++k)
            if (ehr_overlap(attacker[limb-k],target[j]) > 16) return 1;
    return 0;
}

static void impact(ehr_duel *d, unsigned i) {
    ehr_combatant *p = &d->player[i], *other = &d->player[1-i];
    int low = p->action.level == 2;
    int crouch = other->state == EHR_BLOCKING || other->action.id == PARRY_LOW;
    int guard = low ? crouch : (other->state == EHR_STANDING || other->state == EHR_DEFLECTING);
    p->contact = 1;
    other->impact = 1;
    int angle = ehr_u16(p->action.commands.data+12);
    other->impulse_yaw = (p->actor.yaw+angle)&4095;
    if (guard && abs(wrap(other->actor.yaw - other->heading)) < 1024) {
        other->next = low ? PARRY_LOW : p->action.level ? PARRY_STRONG : PARRY;
        d->event[i] = EHR_DEFLECT;
        return;
    }
    int counter = other->state == EHR_STRIKING && other->tick < other->action.start;
    unsigned damage = p->action.damage * (counter ? 5 : 4)/4;
    other->life = damage < other->life ? other->life - damage : 0;
    int side = wrap((angle ? other->impulse_yaw+2048 : other->heading) - other->actor.yaw);
    unsigned low_hit = side < -512 ? HURT_SIDE : side > 512 ? 0x4fa8 : HURT_LOW;
    other->next = !other->life ? FALL :
                  low ? (counter ? STAGGER : low_hit) :
                  counter && other->action.level == 2 ? INTERRUPT : HURT_HIGH;
    d->event[i] = other->life ? EHR_HIT : EHR_KO;
}

static void displace(ehr_combatant *p) {
    /* The post and the turnbuckle are different widths along X and Z. */
    int x = abs(p->pelvis.x), z = abs(p->pelvis.z);
    int xlimit = z > 3413 && x < z ? 3037 : WALL;
    int zlimit = x > 3413 && z <= x ? RAIL : WALL;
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
    if (!ehr_contact_read(data,&d->volumes) || !ehr_actions_open(assets,293,&d->common)) return 0;
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        p->costume = i ? two : one;
        unsigned id = p->costume->mesh.character;
        if ((id != 4 && id != 14) || !ehr_actions_open(assets,294+id,&p->actions)) return 0;
        p->life = p->trail = EHR_LIFE;
        p->weight = id == 4 ? 99 : 80;
        p->ready = slot(p,EHR_READY);
        p->stance = slot(p,EHR_BASE_STANCE);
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
    unsigned warmup = one->mesh.character == 4 ? 130 : two->mesh.character == 14 ? 140 : 129;
    d->phase = (warmup+1)&1;
    for (unsigned tick = 0; tick < warmup; ++tick) {
        for (unsigned i = 0; i < 2; ++i) {
            ehr_combatant *p = &d->player[i];
            p->tick = tick % p->action.clip.ticks;
            if (!pose(d,p,&d->player[1-i],p->stance,0,p->actor.yaw)) return 0;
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
    for (unsigned i = 0; i < 2; ++i) {
        ehr_combatant *p = &d->player[i];
        unsigned pad = d->winner >= 0 ? 0 : i ? pad2 : pad1;
        p->pressed = pad & ~p->input;
        p->input = pad;
        if (p->buffer_time && !--p->buffer_time) p->buffered = 0;
        if (p->pressed & (EHR_HIGH|EHR_LOW|EHR_LEAP)) {
            p->buffered = p->pressed & (EHR_HIGH|EHR_LOW|EHR_LEAP);
            p->buffer_time = 6;
        }
        unsigned last = p->action.id;
        int old_yaw = p->actor.yaw;
        if (!decide(d,i) || !pose(d,p,&d->player[1-i],last,last != p->action.id,old_yaw)) return 0;
        if ((d->elapsed&1) == d->phase && p->trail > p->life) --p->trail;
    }
    if (!separate(d)) return 0;
    if (d->winner < 0) {
        for (unsigned i = 0; i < 2; ++i)
            if (touch(d,i)) impact(d,i);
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
