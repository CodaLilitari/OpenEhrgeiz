/* One fixed tick for both the interactive game and offline replays.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "play.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef EHR_WINDOW
#include "hd.h"
#endif

const char *match_screen(const match *g) {
    static const char *names[] = {"setup","ready","playing","finished","pause","help","result"};
    return names[g->screen];
}

static unsigned offset(unsigned selected, unsigned count, int up) {
    return (selected+(up ? 1 : count-1))%count;
}

static void enter(match *g, play_screen screen) {
    g->age = 0;
    g->screen = screen;
}

static int begin(match *g, play_screen screen) {
    const viewer_disc *d = g->disc;
    ehr_bytes data = {d->data,sizeof d->data};
    for (unsigned i = 0; i < 2; ++i) {
        match_body *b = g->models.fighter+i;
        unsigned r = g->options.record[i];
        if (!b->original.pixels || b->suit.mesh.record != r) {
            if (!ehr_outfit_find(r) || !match_body_load(&d->assets,data,r,b)) return 0;
#ifdef EHR_WINDOW
            match_hd(b,g->options.textures);
#endif
            ++g->revision;
        }
        g->cpu[i] = (opponent){.seed = g->options.seed + 2203*i + 197*g->round, .next_power = 120};
        g->flash[i] = g->streak[i] = g->since_hit[i] = 0;
    }
    const ehr_costume *one = &g->models.fighter[0].suit, *two = &g->models.fighter[1].suit;
    if (screen == READY) {
        const ehr_skeleton *previous = g->round > 1 ? &g->duel.player[1].pose : NULL;
        if (!ehr_duel_prepare(&g->duel,&d->assets,data,&d->tables,one,two,g->options.stage,previous)) return 0;
    } else if (!ehr_duel_start(&g->duel,&d->assets,data,&d->tables,one,two,g->options.stage)) return 0;
    if (g->models.ring.record != g->duel.stage.record) {
        if (!match_ring_load(&d->assets,&g->duel.stage,&g->models)) return 0;
        ++g->revision;
    }
    if (screen == SETUP && !match_preview(&g->frame,&g->models,&g->duel)) return 0;
    if (!match_camera(&g->view,&g->duel,1)) return 0;
    enter(g,screen);
    return 1;
}

static int reset(match *g, play_screen screen) {
    g->round = 1;
    for (int k = 0; k < 2; ++k) {
        g->victories[k] = 0;
        g->stats[k] = (match_stats){0};
    }
    return begin(g,screen);
}

int match_init(match *g, const viewer_disc *disc, const match_options *options) {
    if (!g || !disc || !options || !options->wins || options->wins > 3) return 0;
    memset(g,0,sizeof *g);
    g->disc = disc;
    g->options = *options;
    g->selection = BEGIN;
    return reset(g,options->quick ? PLAYING : SETUP);
}

void match_release(match *g) {
    if (g) match_assets_free(&g->models);
}

/* Left/right skip over the other costumes. Accept cycles within one
 * fighter, so a rematch with a different look only takes one press. */
static unsigned choose(unsigned record, play_key key) {
    const ehr_outfit *start = ehr_outfit_at(0), *p = ehr_outfit_find(record);
    if (!p) return 0;
    unsigned first = (unsigned)(p-start)-p->variant, index = (unsigned)(p-start);
    if (key == ACCEPT) {
        const ehr_outfit *next = ehr_outfit_at(index+1);
        return next && next->variant ? next->record : start[first].record;
    }
    if (key == LESS) {
        if (!first) while (ehr_outfit_at(first)) ++first;
        index = first-1;
        return start[index-start[index].variant].record;
    }
    do { p = ehr_outfit_at(++index); } while (p && p->variant);
    return (p ? p : start)->record;
}

static int change(match *g, play_key key) {
    match_options *op = &g->options;
    int up = key != LESS;
    switch (g->selection) {
        case MODE: op->mode = (play_mode)offset(op->mode,MODES,up); break;
        case ONE: case TWO: {
            unsigned *r = &op->record[g->selection-ONE];
            *r = choose(*r,key);
            return begin(g,SETUP);
        }
        case ARENA:
            op->stage = offset(op->stage,EHR_STAGES,up);
            return begin(g,SETUP);
        case ROUNDS: op->wins = 1 + offset(op->wins-1,3,up); break;
        case IMAGE: op->enhanced = !op->enhanced; break;
        case SOUND: op->audio = !op->audio; break;
        case PAD: op->single_pad = !op->single_pad; break;
    }
    return 1;
}

int match_key(match *g, play_key key) {
    if (g->screen == HELP) {
        if (key == CONTROLS || key == BACK || key == ACCEPT) g->screen = g->before_help;
        return 1;
    }
    if (key == CONTROLS) {
        g->before_help = g->screen;
        g->screen = HELP;
    } else if (key == HOME_SCREEN && g->screen != SETUP) {
        g->selection = BEGIN;
        return reset(g,SETUP);
    } else if (key == RESTART && g->screen != SETUP) {
        return reset(g,READY);
    } else if (g->screen == SETUP) {
        if (key == BACK) g->quit = 1;
        if (key == NEXT || key == PREV) g->selection = offset(g->selection,MENU_ROWS,key == NEXT);
        if (key == ACCEPT && g->selection == BEGIN) return reset(g,READY);
        if (key == LESS || key == MORE || key == ACCEPT) return change(g,key);
    } else if (g->screen == RESULT) {
        if (key == ACCEPT) return reset(g,READY);
        if (key == BACK) return reset(g,SETUP);
    } else if (g->screen == PAUSE) {
        if (key == ACCEPT || key == BACK) g->screen = g->saved;
    } else if (key == BACK) {
        g->saved = g->screen;
        g->screen = PAUSE;
    }
    return 1;
}

/* A local sparring partner. It observes the same pose and attack windows
 * as a player, then holds ordinary buttons until its next decision. */
static unsigned think(match *g, unsigned i) {
    opponent *ai = g->cpu+i;
    unsigned now = g->duel.elapsed;
    if (now < ai->next)
        return (ai->held & (EHR_LEFT|EHR_RIGHT|EHR_UP|EHR_DOWN|EHR_GUARD)) |
               (now < ai->jump_until ? EHR_LEAP : 0);
    const ehr_combatant *a = g->duel.player+i, *b = g->duel.player+(1-i);
    unsigned r = (ai->seed = ai->seed*1664525u+1013904223u) >> 8;
    ai->next = now + 7+(r&7);
    int x = b->pelvis.x - a->pelvis.x, z = b->pelvis.z - a->pelvis.z;
    /* Resolve world-space approach into the same screen axes the
     * player's pad uses. Otherwise the CPU runs past a diagonal target. */
    int yaw = g->duel.stage.angle;
    int s = ehr_sine(yaw), c = ehr_sine(yaw+1024);
    int horizontal = (x*c-z*s)/4096;
    z = (z*c+x*s)/4096;
    x = horizontal;
    /* A quadruped's pelvis trails its striking range. Two Djangos can
     * already be nose to nose while their hips are a full run apart. */
    ehr_vec from = a->costume->rig.quadruped ? a->pose.bone[47].origin : a->pelvis;
    ehr_vec to = b->costume->rig.quadruped ? b->pose.bone[47].origin : b->pelvis;
    from.y = to.y = 0;
    int dist = ehr_distance(from,to);
    int forward = x > 0 ? EHR_RIGHT : EHR_LEFT;
    int side = z > 0 ? EHR_DOWN : EHR_UP;
    unsigned pad = 0, decision = (r>>8)%100;
    /* Let the opening exchange play out. Mix powers into ordinary play
     * without spending the entire gauge on consecutive attempts. */
    unsigned id = a->costume->mesh.character;
    int close = id == 4 || id == 14 || id == 15;
    int ready = a->state == EHR_STANDING || a->state == EHR_RUNNING;
    if (abs(a->ground-b->ground)>EHR_RADIUS && !a->drop) {
        /* Close the height gap before attacking. Commit to a charged
         * jump from below and keep steering past the lip. A grounded
         * run suffices in the other direction. */
        if (abs(x)*2 > abs(z)) pad |= forward;
        if (abs(z)*2 > abs(x)) pad |= side;
        if (ready && a->ground < b->ground && !(a->input&EHR_LEAP)) {
            pad |= EHR_LEAP;
            ai->jump_until = now+12;
            ai->next = now+20;
        }
    } else if (ready && now >= ai->next_power && decision >= 80 && a->meter >= a->cost &&
        dist <= (close ? 1060 : 3350) && !a->weapon && !a->actor.transformed &&
        b->state != EHR_PRONE && b->state != EHR_FALLING) {
        pad = EHR_POWER;
        ai->next_power = now + 180 + (r & 63);
    } else if (dist > 1430 || (dist > 1010 && decision < 42)) {
        if (abs(x)*2 > abs(z)) pad |= forward;
        if (abs(z)*2 > abs(x)) pad |= side;
    } else if (b->state == EHR_STRIKING && !b->contact && decision < (i ? 36u : 26u)) {
        if (b->action.level == 2) pad = EHR_GUARD;
        ai->next += 6;
    } else if (decision < 5) pad = EHR_LEAP | forward;
    else if (decision < 12) pad = side;
    else if (decision < 23) {
        if (ready && dist < 900 && !a->costume->rig.quadruped && !b->costume->rig.quadruped)
            pad = EHR_THROW_INPUT;
    }
    else if (decision < 63) pad = EHR_LOW;
    else pad = EHR_HIGH;
    ai->held = pad == EHR_THROW_INPUT ? 0 : pad;
    return pad;
}

static void count_events(match *g, unsigned old[2]) {
    for (int i = 0; i < 2; ++i) {
        match_stats *s = g->stats+i;
        if (g->flash[i]) --g->flash[i];
        if (++g->since_hit[i] > 46) g->streak[i] = 0;
        switch (g->duel.event[i]) {
            case EHR_SWING: ++s->swings; break;
            case EHR_DEFLECT: ++s->deflects; g->flash[i] = 6; break;
            case EHR_HIT: case EHR_KO:
                ++s->hits;
                s->damage += old[1-i] - g->duel.player[1-i].life;
                ++g->streak[i];
                g->since_hit[i] = 0;
                g->streak[1-i] = 0;
                g->flash[i] = 9;
                break;
            default: break;
        }
    }
}

/* A tied round gives both players a point. If only one has reached the
 * target, the match still has a winner. */
int match_winner(const match *g) {
    if (g->screen != RESULT) return -1;
    unsigned one = g->victories[0], two = g->victories[1];
    return one > two ? 0 : two > one ? 1 : 2;
}

int match_tick(match *g, unsigned a, unsigned b) {
    if (g->screen == PAUSE || g->screen == HELP || g->screen == RESULT) return 1;
    ++g->time;
    ++g->age;
    ehr_duel *d = &g->duel;
    /* Keep the digital pads sampled through Ready and the result
     * countdown. Only the local seats belong to human players. */
    if (g->screen == READY || g->screen == FINISHED) {
        if (g->options.mode == DEMO) a = 0;
        if (g->options.mode != LOCAL) b = 0;
    }
    if (g->screen == READY) {
        unsigned old[2] = {d->player[0].life,d->player[1].life};
        if (!ehr_duel_step(d,a,b) || !match_camera(&g->view,d,0)) return 0;
        if (d->elapsed) {
            count_events(g,old);
            enter(g,PLAYING);
        }
        return 1;
    }
    if (g->screen == SETUP) {
        if (d->elapsed >= 3300) return begin(g,SETUP);
        return ehr_duel_step(d,0,0);
    }
    if (g->screen == PLAYING) {
        if (g->options.mode == DEMO) a = think(g,0);
        if (g->options.mode != LOCAL) b = think(g,1);
    }
    if (d->finish+1 == EHR_ROUND_HOLD && !d->final_round) {
        ++g->round;
        return begin(g,READY);
    }
    unsigned old[2] = {d->player[0].life,d->player[1].life};
    if (!ehr_duel_match_step(d,a,b,g->victories,g->options.wins)) return 0;
    count_events(g,old);
    if (!match_camera(&g->view,d,0)) return 0;
    if (d->finish == 1) enter(g,FINISHED);
    if (d->finish >= EHR_MATCH_HOLD) enter(g,RESULT);
    return 1;
}

int match_prepare(match *g, unsigned width, unsigned height) {
    int enhancement = g->options.enhanced;
    int setup = g->screen == SETUP || (g->screen == HELP && g->before_help == SETUP);
    match_style style = {enhancement,enhancement,enhancement,enhancement,setup};
    match_view view = g->view;
    if (setup) {
        const ehr_stage *stage = &g->duel.stage;
        ehr_vec a = stage->spawn[0], b = stage->spawn[1];
        view = (match_view){.5f*(a.x+b.x),745.f+.5f*(a.y+b.y),.5f*(a.z+b.z),.165f,
                            stage->angle*(6.2831853f/4096)+.035f*sinf(g->age*.009f),3800,1.22f};
    }
    return match_submit(&g->frame,&view,&g->models,&g->duel,width,height,style);
}
