/* Optional, offline Native Versus test controls. Copyright 2026 Andrei Kiralv.
 * Same fixed ticks, state and CPU renderer as the finite run. See NOTICE. */
#include "play.h"
#include <string.h>

/* A paused sample before applying post or the presentation camera. Only
 * include bones actually bound to this outfit's visible mesh. */
static void pose(const match *g) {
    printf("{\"ticks\":%u,\"players\":[",g->time);
    for (unsigned i=0; i<2; ++i) {
        const ehr_combatant *p=g->duel.player+i;
        const ehr_part *part=p->costume->mesh.part+p->form;
        unsigned char bound[EHR_BONES]={0};
        for (unsigned j=0; j<part->vertices; ++j) bound[part->vertex[j].bone]=1;
        printf("%s{\"record\":%u,\"bones\":[",i ? "," : "",g->options.record[i]);
        int first=1;
        for (unsigned n=0; n<EHR_BONES; ++n) {
            if (!bound[n]) continue;
            const ehr_joint *bone=p->pose.bone+n;
            ehr_vec v=bone->origin;
            printf("%s{\"id\":%u,\"origin\":[%d,%d,%d],\"axes\":[",first ? "" : ",",n,v.x,v.y,v.z);
            for (unsigned r=0; r<3; ++r) {
                const int16_t *row=bone->axes.row[r];
                printf("%s[%d,%d,%d]",r ? "," : "",row[0],row[1],row[2]);
            }
            fputs("]}",stdout);
            first=0;
        }
        fputs("]}",stdout);
    }
    puts("]}");
}

/* The normal match report keeps its one-shot summary. This inspector
 * also shows emitters still attached to the hand and coincident shots.
 * Slot order matters even when their world positions are identical. */
static const char *boolean_text(int value) {
    return value ? "true" : "false";
}

static const char *shot_mode(ehr_shot_mode mode) {
    switch (mode) {
        case EHR_NORMAL_SHOT: return "normal";
        case EHR_MINE: return "mine";
        case EHR_AIR_SHOT: return "air";
        case EHR_BOMB: return "bomb";
        case EHR_SMOKE: return "smoke";
    }
    return "unknown";
}

static const char *shot_aim(ehr_shot_aim aim) {
    switch (aim) {
        case EHR_SHOT_LEVEL: return "level";
        case EHR_SHOT_HIGH: return "high";
        case EHR_SHOT_LOW: return "low";
    }
    return "unknown";
}

/* Use the live resolver so the inspector sees the same action IDs,
 * including repeated choices and shoves relative to the arena. */
static void throw_options(const ehr_duel *d) {
    unsigned neutral=ehr_duel_throw(d,0);
    if (!neutral) {
        fputs("null",stdout);
        return;
    }
    printf("{\"lead\":%u,\"neutral\":%u,\"high\":%u,\"low\":%u,"
           "\"left\":%u,\"right\":%u,\"up\":%u,\"down\":%u}",
           d->grapple.lead+1,neutral,ehr_duel_throw(d,EHR_HIGH),ehr_duel_throw(d,EHR_LOW),
           ehr_duel_throw(d,EHR_LEFT),ehr_duel_throw(d,EHR_RIGHT),
           ehr_duel_throw(d,EHR_UP),ehr_duel_throw(d,EHR_DOWN));
}

static void combat(const match *g) {
    /* Both fighters use this eye on the next tracking pass. The
     * presentation camera can be elsewhere, including in a headless run. */
    const ehr_focus *f=&g->duel.framing;
    printf("{\"ticks\":%u,\"round\":%u,\"power_limit\":%u,"
           "\"focus\":{\"eye\":[%d,%d,%d],\"pitch\":%d,\"yaw\":%d},\"throw_options\":",
           g->time,g->round,(unsigned)EHR_MAX_POWER_TICKS,
           f->eye.x,f->eye.y,f->eye.z,f->pitch,f->yaw);
    throw_options(&g->duel);
    fputs(",\"players\":[",stdout);
    for (unsigned i=0; i<2; ++i) {
        const ehr_combatant *p=g->duel.player+i;
        const ehr_action *a=&p->action;
        unsigned wait = 0;
        if (p->run_key)
            wait = a->run_release > p->tick ? a->run_release - p->tick : 1;
        printf("%s{\"record\":%u,\"action\":%u,\"tick\":%u,\"hp\":%u,\"meter\":%u,"
               "\"heading\":%d,\"yaw\":%d,\"look_z\":%d,\"look_y\":%d,\"twist\":%d,"
               "\"input\":%u,\"pressed\":%u,\"buffered\":%u,\"buffer_time\":%u,"
               "\"crouched\":%s,\"was_crouched\":%s,"
               "\"opening_key\":%u,\"opening_time\":%u,\"opening_run\":%s,\"damage\":%u,"
               "\"run_key\":%u,\"run_wait\":%u,\"wall_move\":%u,\"wall_pressure\":%u,"
               "\"combo_hits\":%u,\"air_hits\":%u,\"hit_joint\":%u,"
               "\"hit_interval\":%u,\"rear_damage\":%u,"
               "\"chain\":%u,\"chain_time\":%u,\"cast_pending\":%u,\"next\":%u,\"hit_protected\":%s,"
               "\"charging\":%s,\"power_ticks\":%u,\"drain_phase\":%u,\"floor_lock\":%u,"
               "\"weapon\":%s,\"weapon_mode\":%u,"
               "\"start\":%u,\"finish\":%u,\"fire\":%u,\"contact\":%u,"
               "\"frozen\":%s,\"pause_delay\":%u,\"pause_length\":%u,\"projectiles\":[",
               i ? "," : "",g->options.record[i],a->id,p->tick,p->life,p->meter,
               p->heading,p->actor.yaw,p->actor.look_z,p->actor.look_y,p->actor.twist,
               p->input,p->pressed,p->buffered,p->buffered ? p->buffer_time : 0,
               boolean_text(ehr_duel_crouched(p)),boolean_text(p->was_crouched),
               p->opening_time ? p->opening_key : 0,p->opening_time,
               boolean_text(p->opening_time && p->opening_run),a->damage,
               p->run_key,wait,p->run_key && p->state==EHR_RUNNING ? p->run_wall : 0,p->wall_pressure,
               p->combo_hits,p->air_hits,p->hit_joint,
               p->hit_interval,p->rear_damage,
               p->chain,p->chain_time,p->cast_pending,p->next,
               boolean_text(ehr_action_protected(a,p->tick+1)),
               boolean_text(p->state==EHR_CHARGING),p->power_ticks,p->drain,
               p->floor_lock ? p->floor_lock-1 : 0,
               boolean_text(p->weapon),p->weapon ? p->weapon_mode : 0,
               a->start,a->finish,a->fire,p->contact,
               boolean_text(p->frozen),p->pause_delay,p->pause_length);
        int first=1;
        for (unsigned j=0; j<EHR_SHOTS; ++j) {
            const ehr_projectile *s=&g->duel.shot[i][j];
            if (!s->duration) continue;
            ehr_vec at=ehr_projectile_position(s);
            printf("%s{\"slot\":%u,\"source\":%u,\"mode\":\"%s\",\"aim\":\"%s\",\"launched\":%s,"
                   "\"age\":%u,\"duration\":%u,\"position\":[%d,%d,%d],"
                   "\"velocity\":[%d,%d,%d],\"step\":[%d,%d,%d],"
                   "\"impacts\":%u,\"damage\":%u,\"guided\":%s,\"returning\":%s,\"caught\":%s}",
                   first ? "" : ",",j,s->source,shot_mode(s->mode),shot_aim(s->aim),
                   boolean_text(ehr_projectile_launched(s)),
                   s->age,s->duration,at.x,at.y,at.z,
                   s->velocity.x,s->velocity.y,s->velocity.z,s->step.x,s->step.y,s->step.z,
                   s->impacts,s->damage,boolean_text(s->guided),boolean_text(s->returning),boolean_text(s->caught));
            first=0;
        }
        printf("],\"run_window\":%u,\"directions\":[",p->run_window);
        for (unsigned k=0; k<sizeof p->pad_history/sizeof p->pad_history[0]; ++k)
            printf("%s%u",k ? "," : "",(unsigned)p->pad_history[k]);
        fputs("]}",stdout);
    }
    puts("]}");
}

static int take(const char **line, unsigned max, unsigned *out) {
    const char *s=*line;
    if (*s!=' ') return 0;
    while (*s==' ') ++s;
    if (*s<'0' || *s>'9') return 0;
    unsigned value=0;
    do {
        value=10*value+(unsigned)(*s-'0');
        if (value>max) return 0;
        ++s;
    } while (*s>='0' && *s<='9');
    *line=s;
    *out=value;
    return 1;
}

/* Conditional steps use the same tick as STEP. Stop after resolving the
 * event so a pose or combat request sees that frame, even at the very
 * end of a hold. A round reset is never counted as damage. */
enum until { UNTIL_ALL_TICKS, UNTIL_DAMAGE, UNTIL_BLOCK, UNTIL_ACTION, UNTIL_VERDICT, UNTIL_LIVE, UNTIL_THROW };

static enum until trigger(const char **s) {
    static const char *const words[] = {"", "damage", "block", "action", "verdict", "live", "throw"};
    for (unsigned i=1; i<sizeof words/sizeof *words; ++i) {
        size_t n=strlen(words[i]);
        if (!strncmp(*s,words[i],n) && (*s)[n]==' ') {
            *s+=n;
            return (enum until)i;
        }
    }
    return UNTIL_ALL_TICKS;
}

static int advance(match *g, unsigned ticks, unsigned one, unsigned two, enum until stop) {
    const ehr_duel *d=&g->duel;
    for (unsigned i=0; i<ticks && g->screen!=RESULT; ++i) {
        play_screen before=g->screen;
        unsigned hp[2]={d->player[0].life,d->player[1].life};
        unsigned action[2]={d->player[0].action.id,d->player[1].action.id};
        if (!match_tick(g,one,two)) return 0;
        if ((stop==UNTIL_DAMAGE && (d->player[0].life<hp[0] || d->player[1].life<hp[1])) ||
            (stop==UNTIL_BLOCK && (d->event[0]==EHR_DEFLECT || d->event[1]==EHR_DEFLECT)) ||
            (stop==UNTIL_ACTION && (d->player[0].action.id!=action[0] || d->player[1].action.id!=action[1])) ||
            (stop==UNTIL_THROW && ehr_duel_throw(d,0)) ||
            (stop==UNTIL_VERDICT && before==PLAYING && g->screen==FINISHED) ||
            (stop==UNTIL_LIVE && before==READY && g->screen==PLAYING)) {
            fputs("BREAK ",stdout);
            break;
        }
    }
    return match_write_state(g,stdout,"cpu");
}

int match_agent(match *g) {
    if (!match_write_state(g,stdout,"cpu")) return 0;
    char line[96];
    for (;;) {
        if (fflush(stdout)) return 0;
        if (!fgets(line,sizeof line,stdin)) return feof(stdin);
        if (!strchr(line,'\n')) return 0;
        line[strcspn(line,"\r\n")]=0;
        if (!strcmp(line,"STOP")) return 1;
        if (!strcmp(line,"SHOT")) {
            puts(match_cpu_shot(g,"agent.ppm") ? "SHOT" : "ERROR");
        } else if (!strcmp(line,"POSE")) {
            pose(g);
        } else if (!strcmp(line,"COMBAT")) {
            combat(g);
        } else if (!strcmp(line,"REMATCH")) {
            if (g->screen!=RESULT) { puts("ERROR"); continue; }
            if (!match_key(g,ACCEPT) || !match_write_state(g,stdout,"cpu")) return 0;
        } else if (!strcmp(line,"STATE")) {
            if (!match_write_state(g,stdout,"cpu")) return 0;
        } else if (!strncmp(line,"STEP ",5) || !strncmp(line,"UNTIL ",6)) {
            int conditional=line[0]=='U';
            const char *s=conditional ? line+6 : line+4;
            enum until stop=conditional ? trigger(&s) : UNTIL_ALL_TICKS;
            unsigned ticks,one,two;
            if ((conditional && !stop) || !take(&s,7200,&ticks) || !ticks || !take(&s,EHR_PAD_MASK,&one) ||
                !take(&s,EHR_PAD_MASK,&two) || *s) {
                puts("ERROR");
                continue;
            }
            if (!advance(g,ticks,one,two,stop)) return 0;
        } else puts("ERROR");
    }
}
