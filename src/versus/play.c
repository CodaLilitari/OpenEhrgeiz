/* One fixed tick for both the interactive game and offline replays.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "play.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef EHR_WINDOW
#include "hd.h"
#endif

static const match_choice roster[] = {
    {204,"KOJI MASUDA","KOJI  /  01"}, {207,"KOJI MASUDA","KOJI  /  02"},
    {144,"INOBA","INOBA  /  01"}, {147,"INOBA","INOBA  /  02"}
};
enum { CHOICES = sizeof roster / sizeof roster[0] };

const match_choice *match_at(unsigned index) { return index < CHOICES ? roster+index : NULL; }

const match_choice *match_find(unsigned record) {
    for (unsigned i = 0; i < CHOICES; ++i)
        if (roster[i].record == record) return roster+i;
    return NULL;
}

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
            if (!match_find(r) || !match_body_load(&d->assets,data,r,b)) return 0;
#ifdef EHR_WINDOW
            match_hd(b,g->options.textures);
#endif
            ++g->revision;
        }
        g->cpu[i] = (opponent){.seed = g->options.seed + 2203*i + 197*g->round};
        g->flash[i] = g->streak[i] = g->since_hit[i] = 0;
    }
    if (!ehr_duel_start(&g->duel,&d->assets,data,&d->tables,
                        &g->models.fighter[0].suit,&g->models.fighter[1].suit)) return 0;
    match_camera(&g->view,&g->duel,1);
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
    return match_ring_load(&disc->assets,&g->models) && reset(g,options->quick ? PLAYING : SETUP);
}

void match_release(match *g) {
    if (g) match_assets_free(&g->models);
}

static int change(match *g, int up) {
    match_options *op = &g->options;
    switch (g->selection) {
        case MODE: op->mode = (play_mode)offset(op->mode,MODES,up); break;
        case ONE: case TWO: {
            unsigned *r = &op->record[g->selection-ONE];
            unsigned i = (unsigned)(match_find(*r)-roster);
            *r = roster[offset(i,CHOICES,up)].record;
            return begin(g,SETUP);
        }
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
        if (key == LESS || key == MORE || key == ACCEPT) return change(g,key != LESS);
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
        return ai->held & (EHR_LEFT|EHR_RIGHT|EHR_UP|EHR_DOWN|EHR_GUARD);
    const ehr_combatant *a = g->duel.player+i, *b = g->duel.player+(1-i);
    unsigned r = (ai->seed = ai->seed*1664525u+1013904223u) >> 8;
    ai->next = now + 7+(r&7);
    int x = b->pelvis.x - a->pelvis.x, z = b->pelvis.z - a->pelvis.z;
    int dist = ehr_distance((ehr_vec){x,0,z},(ehr_vec){0});
    int forward = x > 0 ? EHR_RIGHT : EHR_LEFT;
    int side = z > 0 ? EHR_DOWN : EHR_UP;
    unsigned pad = 0, decision = (r>>8)%100;
    if (dist > 1430 || (dist > 1010 && decision < 42)) {
        if (abs(x)*2 > abs(z)) pad |= forward;
        if (abs(z)*2 > abs(x)) pad |= side;
    } else if (b->state == EHR_STRIKING && !b->contact && decision < (i ? 36u : 26u)) {
        if (b->action.level == 2) pad = EHR_GUARD;
        ai->next += 6;
    } else if (decision < 5) pad = EHR_LEAP | forward;
    else if (decision < 12) pad = side;
    else if (decision < 23) pad = 0;
    else if (decision < 63) pad = EHR_LOW;
    else pad = EHR_HIGH;
    ai->held = pad;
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

int match_tick(match *g, unsigned a, unsigned b) {
    if (g->screen == PAUSE || g->screen == HELP || g->screen == RESULT) return 1;
    ++g->time;
    ++g->age;
    ehr_duel *d = &g->duel;
    if (g->screen == READY) {
        if (g->age >= 88) enter(g,PLAYING);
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
    unsigned old[2] = {d->player[0].life,d->player[1].life};
    if (!ehr_duel_step(d,a,b)) return 0;
    count_events(g,old);
    match_camera(&g->view,d,0);
    if (d->winner >= 0 && g->screen == PLAYING) {
        if (d->winner != 2) ++g->victories[d->winner];
        enter(g,FINISHED);
    } else if (d->finish >= 132) {
        if (g->victories[0] >= g->options.wins || g->victories[1] >= g->options.wins)
            enter(g,RESULT);
        else {
            ++g->round;
            return begin(g,READY);
        }
    }
    return 1;
}

int match_prepare(match *g, unsigned width, unsigned height) {
    int enhancement = g->options.enhanced;
    match_style style = {enhancement,enhancement,enhancement,enhancement};
    match_view view = g->view;
    int setup = g->screen == SETUP || (g->screen == HELP && g->before_help == SETUP);
    if (setup) {
        view = (match_view){0,980,0,.177f,.065f*sinf(g->age*.009f),3350,1.22f};
        g->duel.player[0].post.x -= 490;
        g->duel.player[1].post.x += 490;
    }
    int ok = match_submit(&g->frame,&view,&g->models,&g->duel,width,height,style);
    if (setup) {
        g->duel.player[0].post.x += 490;
        g->duel.player[1].post.x -= 490;
    }
    return ok;
}
