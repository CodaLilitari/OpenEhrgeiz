/* Native Versus entry. A disc, engine data and standard C are sufficient
 * to drive the complete match offline. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "play.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#ifdef EHR_WINDOW
#include <SDL3/SDL.h>
#endif

static void usage(void) {
    puts("OpenEhrgeiz  /  Native Versus\n"
         "Usage: ehrgeiz-fighter --versus [--disc US.cue] [options]\n"
         "  --pick                Choose another original US BIN, CUE or data ISO\n"
         "  --quick               Skip selection and countdown\n"
         "  --local | --demo      Two players or CPU exhibition (default vs CPU)\n"
         "  --p1 204   --p2 144   Costume records. See --roster for every choice\n"
         "  --stage NAME          Arena name or number (1..11, default Dome)\n"
         "  --stages              List the arenas without loading a disc\n"
         "  --wins 1..3           First to this many round wins (default 2)\n"
         "  --wasd                P1 uses the alternative WASD layout. F4 toggles\n"
         "  --pad2                Give a single gamepad to P2 in local play\n"
         "  --original            Original textures, geometry and point sampling\n"
         "  --textures DIR        Read matching Enhanced PNG tiles (SDL 3.4+)\n"
         "  --fighter-detail      Prefer the installed Fighter detail pack\n"
         "  --no-textures         Ignore installed replacement packs\n"
         "  --fullscreen          Start full screen. F11 toggles\n"
         "  --software            Force the CPU renderer\n"
         "  --mute   --no-hud     Disable sound effects or score overlay\n"
         "  --width N             640..3840 in steps of 16, default 1280\n"
         "  --seed N              CPU decision seed for repeatable tests\n"
         "  --frames N            Run N ticks (0..72000), then exit\n"
         "  --input FILE          Held buttons by tick, implies --quick --local\n"
         "  --shot FILE           New RGB PPM file after these ticks\n"
         "  --report FILE         New JSON file with results and match state\n"
         "  --agent               Paused local test match over standard input/output\n"
         "  --window              Play this finite run in SDL instead of offline\n"
         "  --window --hidden     With --input, render just the final replay frame in SDL\n"
         "  --check               Exercise moves and rounds with every costume pair\n"
         "Use X / M or click the right stick for Power. Grab with F / H or the east face button.\n"
         "F1 shows controls, Esc pauses or goes back. Press M while paused for setup.");
}

static int number(const char *s, unsigned lo, unsigned hi, unsigned *v) {
    char *end;
    errno = 0;
    unsigned long n = strtoul(s,&end,10);
    if (errno || *s<'0' || *s>'9' || *end || n<lo || n>hi) return 0;
    *v=(unsigned)n;
    return 1;
}

static int stage_name(const char *s, const char *name) {
    for (; *s && *name; ++s,++name) {
        int c=*s, n=*name;
        if (c=='-' || c=='_') c=' ';
        if (c>='A' && c<='Z') c+='a'-'A';
        if (n>='A' && n<='Z') n+='a'-'A';
        if (c!=n) return 0;
    }
    return !*s && !*name;
}

static int stage_index(const char *s, unsigned *index) {
    unsigned number_on_menu;
    if (number(s,1,EHR_STAGES,&number_on_menu)) {
        *index=number_on_menu-1;
        return 1;
    }
    if (stage_name(s,"ring") || stage_name(s,"the ring")) s="Dome";
    for (unsigned i=0; i<EHR_STAGES; ++i)
        if (stage_name(s,ehr_stage_name(i))) {
            *index=i;
            return 1;
        }
    return 0;
}

static int parse(int argc, char **argv, match_options *o) {
    *o=(match_options){.record={204,144},.seed=71,.wins=2,.hud=1,.audio=1,.enhanced=1,.width=1280};
    int finite=0;
    for (int i=1; i<argc; ++i) {
        const char *s=argv[i];
        if (!strcmp(s,"-h") || !strcmp(s,"--help")) return -1;
        if (!strcmp(s,"--pick")) o->pick=1;
        else if (!strcmp(s,"--agent")) o->agent=1;
        else if (!strcmp(s,"--check")) o->check=1;
        else if (!strcmp(s,"--quick")) o->quick=1;
        else if (!strcmp(s,"--local")) o->mode=LOCAL;
        else if (!strcmp(s,"--demo")) o->mode=DEMO;
        else if (!strcmp(s,"--wasd")) o->wasd=1;
        else if (!strcmp(s,"--pad2")) o->single_pad=1;
        else if (!strcmp(s,"--software")) o->software=1;
        else if (!strcmp(s,"--window")) o->window=1;
        else if (!strcmp(s,"--hidden")) o->hidden=1;
        else if (!strcmp(s,"--fullscreen")) o->fullscreen=1;
        else if (!strcmp(s,"--no-hud")) o->hud=0;
        else if (!strcmp(s,"--mute")) o->audio=0;
        else if (!strcmp(s,"--original")) o->enhanced=0;
        else if (!strcmp(s,"--no-textures")) o->no_textures=1;
        else if (!strcmp(s,"--fighter-detail")) o->fighter_detail=1;
        else if (*s!='-' && !o->disc) o->disc=s;
        else {
            if (++i>=argc || !*argv[i]) return 0;
            const char *v=argv[i];
            if (!strcmp(s,"--disc") && !o->disc) o->disc=v;
            else if (!strcmp(s,"--textures") && !o->textures) o->textures=v;
            else if (!strcmp(s,"--input") && !o->input) o->input=v;
            else if (!strcmp(s,"--shot") && !o->shot) o->shot=v;
            else if (!strcmp(s,"--report") && !o->report) o->report=v;
            else if (!strcmp(s,"--frames")) {
                if (!number(v,0,72000,&o->frames)) return 0;
                finite=1;
            } else if (!strcmp(s,"--p1") || !strcmp(s,"--p2")) {
                unsigned *r=&o->record[s[3]-'1'];
                if (!number(v,1,999,r) || !ehr_outfit_find(*r)) return 0;
            } else if (!strcmp(s,"--width")) {
                if (!number(v,640,3840,&o->width) || o->width%16) return 0;
            } else if (!strcmp(s,"--stage")) {
                if (!stage_index(v,&o->stage)) return 0;
            } else if (!strcmp(s,"--wins")) {
                if (!number(v,1,3,&o->wins)) return 0;
            } else if (!strcmp(s,"--seed")) {
                if (!number(v,0,999999999,&o->seed)) return 0;
            } else return 0;
        }
    }
    if (o->input) {
        if (!finite || o->mode==DEMO || (o->window && !o->hidden) || !o->frames) return 0;
        o->mode=LOCAL;
        o->quick=1;
    }
    if (o->shot && o->report && !strcmp(o->shot,o->report)) return 0;
    if (!!o->textures + o->no_textures + o->fighter_detail > 1) return 0;
    if (o->check && (o->window || o->quick || o->shot || o->input || finite || o->report)) return 0;
    if (o->agent) {
        if (finite || o->window || o->check || o->input || o->shot || o->report ||
            o->mode==DEMO || o->textures || o->fighter_detail || !o->disc) return 0;
        o->mode=LOCAL;
        o->quick=o->no_textures=1;
        o->audio=0;
    } else if (!finite && !o->shot && !o->check && !o->report) o->window=1;
    if (o->pick && (!o->window || o->disc || o->hidden || finite)) return 0;
    if (o->hidden && (!o->window || !o->frames || o->fullscreen)) return 0;
    if (o->window && !o->frames && (finite || o->shot)) return 0;
#ifndef EHR_WINDOW
    if (o->window || o->textures) return 0;
#endif
    return 1;
}

int match_snapshot(const match *g, const char *file, const uint32_t *pixels, unsigned w, unsigned h) {
    (void)g;
    uint8_t *row=malloc(w*3);
    if (!row) return 0;
    FILE *f=viewer_path(file,1);
    int ok=f && fprintf(f,"P6\n%u %u\n255\n",w,h)>0;
    for (unsigned y=0; ok && y<h; ++y) {
        for (unsigned x=0; x<w; ++x) {
            uint32_t color=pixels[y*w+x];
            row[3*x]=(uint8_t)(color>>16);
            row[3*x+1]=(uint8_t)(color>>8);
            row[3*x+2]=(uint8_t)color;
        }
        ok=fwrite(row,3,w,f)==w;
    }
    free(row);
    if (f && fclose(f)) ok=0;
    return ok;
}

int match_write_state(const match *g, FILE *f, const char *renderer) {
    const ehr_duel *d=&g->duel;
    fprintf(f,"{\"engine\":\"native\",\"renderer\":\"%s\",\"screen\":\"%s\","
              "\"ticks\":%u,\"round\":%u,\"clock\":%u,\"seconds\":%u,\"winner\":%d,"
              "\"match_winner\":%d,\"timed_out\":%s,\"finish_ticks\":%u,\"lead_ticks\":%u,"
              "\"stage\":\"%s\",\"stage_number\":%u,\"stage_record\":%u,"
              "\"enhanced\":%s,\"pads\":%u,\"players\":[",renderer,match_screen(g),g->time,
              g->round,d->clock,d->clock/EHR_CLOCK_UNIT,d->winner+1,match_winner(g)+1,
              d->timed_out ? "true" : "false",d->finish,d->lead,
              ehr_stage_name(d->stage.index),d->stage.index+1,
              d->stage.record,g->options.enhanced ? "true" : "false",g->pads);
    for (unsigned i=0;i<2;++i) {
        const ehr_combatant *p=d->player+i;
        const ehr_projectile *shot=d->shot[i];
        for (unsigned k=1;k<EHR_SHOTS && !shot->duration;++k) shot=d->shot[i]+k;
        const match_stats *s=g->stats+i;
        const match_body *b=g->models.fighter+i;
        fprintf(f,"%s{\"record\":%u,\"hp\":%u,\"wins\":%u,\"action\":%u,\"tick\":%u,"
                  "\"position\":[%d,%d,%d],\"yaw\":%d,\"floor\":%d,\"swings\":%u,\"hits\":%u,"
                  "\"blocked\":%u,\"damage\":%u,\"hd\":%u,\"tiles\":%u,\"smooth\":%s,"
                  "\"look_z\":%d,\"look_y\":%d,\"twist\":%d,\"aim\":%d,"
                  "\"input\":%u,\"pressed\":%u,\"state\":%d,\"event\":%d,\"meter\":%u,"
                  "\"power_cost\":%u,\"form\":%u,\"equipped\":%s,\"transformed\":%s,"
                  "\"post\":[%d,%d,%d],\"projectile\":",
                  i ? "," : "",g->options.record[i],p->life,g->victories[i],p->action.id,p->tick,
                  p->pelvis.x,p->pelvis.y,p->pelvis.z,p->actor.yaw,p->ground,s->swings,s->hits,s->deflects,
                  s->damage,g->options.enhanced ? b->hd.replacements : 0,b->suit.mesh.tiles,
                  g->options.enhanced && b->smooth[p->form] ? "true" : "false",
                  p->actor.look_z,p->actor.look_y,p->actor.twist,(int)p->actor.aim,
                  p->input,p->pressed,(int)p->state,(int)d->event[i],p->meter,
                  p->cost,p->form,p->weapon ? "true" : "false",p->actor.transformed ? "true" : "false",
                  p->post.x,p->post.y,p->post.z);
        if (shot->duration) {
            ehr_vec at=ehr_projectile_position(shot);
            fprintf(f,"{\"age\":%u,\"position\":[%d,%d,%d],\"returning\":%s,\"caught\":%s}",
                    shot->age,at.x,at.y,at.z,
                    shot->returning ? "true" : "false",shot->caught ? "true" : "false");
        } else fputs("null",f);
        fputc('}',f);
    }
    return fputs("]}\n",f)>=0 && !ferror(f);
}

int match_report(const match *g, const char *file, const char *renderer) {
    FILE *f=viewer_path(file,1);
    if (!f) return 0;
    int ok=match_write_state(g,f,renderer);
    return fclose(f)==0 && ok;
}

/* Each line changes both held masks at the given zero-based tick.
 * Refuse unordered, truncated and trailing input. */
static int next(FILE *f, unsigned lo, unsigned limit, unsigned *tick, unsigned *a, unsigned *b) {
    char buf[128];
    if (!f || !fgets(buf,sizeof buf,f)) {
        *tick=limit;
        return !f || feof(f);
    }
    if ((!strchr(buf,'\n') && !feof(f)) || lo>=limit) return 0;
    const char *sep=" \r\n\t";
    char *t=strtok(buf,sep), *p=strtok(NULL,sep), *q=strtok(NULL,sep);
    return t && p && q && !strtok(NULL,sep) &&
           number(t,lo,limit-1,tick) && number(p,0,EHR_PAD_MASK,a) && number(q,0,EHR_PAD_MASK,b);
}

static int simulate(match *g, FILE *stream) {
    const match_options *op=&g->options;
    unsigned tick,a=0,b=0,pa=0,pb=0;
    int ok=next(stream,0,op->frames,&tick,&a,&b) && (!stream || tick!=op->frames);
    for (unsigned n=0; ok && n<op->frames; ++n) {
        if (n==tick) {
            pa=a;
            pb=b;
            if (!next(stream,n+1,op->frames,&tick,&a,&b)) return 0;
        }
        ok=match_tick(g,pa,pb);
    }
    return ok;
}

static int match_run(match *g) {
    const match_options *op=&g->options;
    /* Scripted captures share the exact same tick loop and reject bad
     * input before opening a window or writing either output file. */
    if (!op->window || op->input) {
        FILE *f=op->input ? viewer_path(op->input,0) : NULL;
        int ok=(!op->input || f) && simulate(g,f);
        if (f) fclose(f);
        if (!ok) return 0;
    }
#ifdef EHR_WINDOW
    if (op->window) return match_window(g);
#endif
    return (!op->shot || match_cpu_shot(g,op->shot)) &&
           (!op->report || match_report(g,op->report,"cpu"));
}

int match_cpu_shot(match *g, const char *path) {
    unsigned w=g->options.width, h=w*9/16;
    ehr_target t={w,h,calloc(w*h,sizeof(uint32_t)),calloc(w*h,sizeof(float))};
    uint32_t *ui=malloc(UI_WIDTH*UI_HEIGHT*sizeof *ui);
    int ok=ui && t.color && t.depth && match_prepare(g,w,h) && match_draw(&g->frame,t);
    if (ok) {
        match_overlay(g,ui);
        match_composite(t,ui);
        ok=match_snapshot(g,path,t.color,w,h);
    }
    free(ui);
    free(t.color);
    free(t.depth);
    return ok;
}

static int visible(match *g) {
    const match_frame *f=&g->frame;
    if (!match_prepare(g,UI_WIDTH,UI_HEIGHT)) return 0;
    for (unsigned i=0; i<2; ++i) {
        unsigned a=f->start[MAT_P1+i], b=f->start[MAT_P1+i+1];
        if (a>=b) return 0;
        for (unsigned k=a; k<b; ++k) {
            float x=f->point[k].x, y=f->point[k].y;
            if (g->screen==SETUP) {
                if (!(x>=(i ? 870 : 8) && x<=(i ? 1272 : 410) && y>=66 && y<=576)) return 0;
            } else if (!(x>=8 && x<=UI_WIDTH-8 && y>=118 && y<=UI_HEIGHT-8)) return 0;
        }
    }
    return 1;
}

/* Test both portraits, then send the pair to opposite walls and charge
 * a leap on each side. Include the tips of weapons and Django's tail. */
static int check_camera(match *g) {
    for (unsigned n=0; n<=360; ++n) {
        if (n && !match_tick(g,0,0)) return 0;
        if (!(n%6) && !visible(g)) return 0;
    }
    g->selection=BEGIN;
    g->options.mode=LOCAL;
    if (!match_key(g,ACCEPT)) return 0;
    for (unsigned n=0; n<EHR_LEAD_IN && g->screen==READY; ++n)
        if (!match_tick(g,0,0)) return 0;
    if (g->screen!=PLAYING) return 0;
    for (unsigned n=0; n<300; ++n) {
        unsigned one=n<85 ? EHR_UP : n>=125 && n<155 ? EHR_LEAP : 0;
        unsigned two=n<85 ? EHR_DOWN : n>=210 && n<240 ? EHR_LEAP : 0;
        if (!match_tick(g,one,two) || (!(n%3) && !visible(g))) return 0;
    }
    g->options.mode=DEMO;
    return match_key(g,HOME_SCREEN);
}

static int check(match *g) {
    unsigned rounds=0, ticks=0, hits=0, powers=0;
    g->options.mode=DEMO;
    g->options.wins=1;
    for (unsigned i=0; ehr_outfit_at(i); ++i)
        for (unsigned j=0; ehr_outfit_at(j); ++j) {
            for (unsigned side=0; side<2; ++side) {
                const ehr_outfit *next=ehr_outfit_at(side ? j : i);
                g->selection=side ? TWO : ONE;
                for (unsigned step=0; g->options.record[side]!=next->record; ++step) {
                    const ehr_outfit *current=ehr_outfit_find(g->options.record[side]);
                    if (!current || !ehr_outfit_at(step) ||
                        !match_key(g,current->character==next->character ? ACCEPT : MORE)) return 0;
                }
            }
            if (i==j && !check_camera(g)) return 0;
            g->selection=BEGIN;
            if (!match_key(g,ACCEPT) || g->screen!=READY ||
                !match_key(g,BACK) || !match_tick(g,0,0) || g->age ||
                !match_key(g,ACCEPT)) return 0;
            unsigned limit=EHR_LEAD_IN+EHR_ROUND_TICKS+EHR_MATCH_HOLD+1;
            for (unsigned k=0; g->screen!=RESULT && k<limit; ++k) {
                if (!match_tick(g,0,0) || (!(k%96) && !visible(g))) return 0;
                for (int side=0; side<2; ++side) {
                    const ehr_combatant *p=g->duel.player+side;
                    for (unsigned j=0;j<EHR_SHOTS;++j) {
                        const ehr_projectile *shot=g->duel.shot[side]+j;
                        if (g->duel.finish>=8 && (shot->duration || shot->flash)) return 0;
                    }
                    if (p->state==EHR_CHARGING && !p->tick) ++powers;
                    /* Impact can aim the next step past a ledge after this
                     * tick's floor clip. Check both the current support and
                     * the hip used by ehr_rig_vertices, including hitstop. */
                    ehr_vec hip=p->pose.bone[2].origin;
                    hip.x+=p->post.x;
                    hip.y+=p->post.y;
                    hip.z+=p->post.z;
                    if (p->tick>=p->action.clip.ticks || p->life>EHR_LIFE || p->meter>EHR_METER ||
                        (p->weapon && p->state==EHR_STANDING) ||
                        p->form>=p->costume->mesh.parts ||
                        abs(p->pelvis.y)>10000 || abs(hip.y)>10000 ||
                        ehr_stage_floor(&g->duel.stage,hip.x,hip.z,INT32_MAX,INT32_MIN)==INT32_MIN ||
                        ehr_stage_floor(&g->duel.stage,p->footing.x,p->footing.z,
                                        INT32_MAX,INT32_MIN)==INT32_MIN) {
                        fprintf(stderr,"P%d action %04x frame %u hip (%d,%d,%d) support (%d,%d) floor %d\n",
                                side+1,p->action.id,p->tick,hip.x,hip.y,hip.z,
                                p->footing.x,p->footing.z,p->ground);
                        return 0;
                    }
                }
                ++ticks;
            }
            if (g->screen!=RESULT || g->duel.winner<0 || g->duel.winner>2 ||
                match_winner(g)!=g->duel.winner ||
                g->victories[0]!=(unsigned)(g->duel.winner!=1) ||
                g->victories[1]!=(unsigned)(g->duel.winner!=0)) return 0;
            hits+=g->stats[0].hits+g->stats[1].hits;
            if (!match_key(g,ACCEPT) || g->victories[0] || g->victories[1] ||
                !match_key(g,HOME_SCREEN) || g->screen!=SETUP) return 0;
            ++rounds;
        }
    printf("%u costume pairings, %u ticks, %u hits, %u power starts, pause, score and rematch\n",
           rounds,ticks,hits,powers);
    return rounds && hits && powers;
}

int versus_command(int argc, char **argv) {
    if (argc==2 && !strcmp(argv[1],"--stages")) {
        for (unsigned i=0; i<EHR_STAGES; ++i)
            printf("%2u  %s\n",i+1,ehr_stage_name(i));
        return 0;
    }
    if (argc==2 && !strcmp(argv[1],"--roster")) {
        for (unsigned i=0; ehr_outfit_at(i); ++i) {
            const ehr_outfit *p=ehr_outfit_at(i);
            printf("%3u  %-18s  %02u\n",p->record,p->name,p->variant+1);
        }
        return 0;
    }
    match_options o;
    int status=parse(argc,argv,&o);
    if (status<=0) {
        usage();
        return status<0 ? 0 : 2;
    }
    viewer_disc *d=NULL;
#ifdef EHR_WINDOW
    char *textures=NULL;
    int result=match_open(&o,&d,&textures);
    if (result<=0) {
        SDL_free(textures);
        return result<0;
    }
#else
    d=viewer_open_image(o.disc);
#endif
    match *g=d ? calloc(1,sizeof *g) : NULL;
    int ok=g && match_init(g,d,&o);
    if (ok) {
        if (o.agent) ok=match_agent(g);
        else if (o.check) {
            ok=check(g);
            if (!ok) fprintf(stderr,"Check failed in %s for %u v %u at round %u tick %u\n",
                             ehr_stage_name(g->duel.stage.index),g->options.record[0],g->options.record[1],g->round,g->duel.elapsed);
        }
        else ok=match_run(g);
    }
    if (!ok) {
        const char *error=d ? "Native Versus failed. Check the US disc, buttons and new output paths." :
                             "Native Versus needs a US disc image (SLUS-00809).";
        fprintf(stderr,"%s\n",error);
#ifdef EHR_WINDOW
        if (o.window && !o.frames) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"OpenEhrgeiz",error,NULL);
#endif
    }
    match_release(g);
    free(g);
    free(d);
#ifdef EHR_WINDOW
    SDL_free(textures);
#endif
    return ok ? 0 : 1;
}
