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
         "  --p1 204   --p2 144   Koji 204/207, Inoba 144/147\n"
         "  --wins 1..3           First to this many round wins (default 2)\n"
         "  --wasd                P1 uses the alternative WASD layout. F4 toggles\n"
         "  --pad2                Give a single gamepad to P2 in local play\n"
         "  --original            Original textures, geometry and point sampling\n"
         "  --textures DIR        Read matching Enhanced PNG tiles (SDL 3.4+)\n"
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
         "  --window              Play this finite run in SDL instead of offline\n"
         "  --check               Exercise moves and rounds with every costume pair\n"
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

static int parse(int argc, char **argv, match_options *o) {
    *o=(match_options){.record={204,144},.seed=71,.wins=2,.hud=1,.audio=1,.enhanced=1,.width=1280};
    int finite=0;
    for (int i=1; i<argc; ++i) {
        const char *s=argv[i];
        if (!strcmp(s,"-h") || !strcmp(s,"--help")) return -1;
        if (!strcmp(s,"--pick")) o->pick=1;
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
                if (!number(v,1,999,r) || !match_find(*r)) return 0;
            } else if (!strcmp(s,"--width")) {
                if (!number(v,640,3840,&o->width) || o->width%16) return 0;
            } else if (!strcmp(s,"--wins")) {
                if (!number(v,1,3,&o->wins)) return 0;
            } else if (!strcmp(s,"--seed")) {
                if (!number(v,0,999999999,&o->seed)) return 0;
            } else return 0;
        }
    }
    if (o->input) {
        if (!finite || o->mode==DEMO || o->window || !o->frames) return 0;
        o->mode=LOCAL;
        o->quick=1;
    }
    if (o->shot && o->report && !strcmp(o->shot,o->report)) return 0;
    if (o->textures && o->no_textures) return 0;
    if (o->check && (o->window || o->shot || o->input || finite || o->report)) return 0;
    if (!finite && !o->shot && !o->check && !o->report) o->window=1;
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

int match_report(const match *g, const char *file, const char *renderer) {
    FILE *f=viewer_path(file,1);
    if (!f) return 0;
    const ehr_duel *d=&g->duel;
    fprintf(f,"{\"engine\":\"native\",\"renderer\":\"%s\",\"screen\":\"%s\","
              "\"ticks\":%u,\"round\":%u,\"clock\":%u,\"winner\":%d,"
              "\"enhanced\":%s,\"pads\":%u,\"players\":[",renderer,match_screen(g),g->time,
              g->round,d->clock,d->winner+1,g->options.enhanced ? "true" : "false",g->pads);
    for (unsigned i=0;i<2;++i) {
        const ehr_combatant *p=d->player+i;
        const match_stats *s=g->stats+i;
        const match_body *b=g->models.fighter+i;
        fprintf(f,"%s{\"record\":%u,\"hp\":%u,\"wins\":%u,\"action\":%u,\"tick\":%u,"
                  "\"position\":[%d,%d,%d],\"yaw\":%d,\"swings\":%u,\"hits\":%u,"
                  "\"blocked\":%u,\"damage\":%u,\"hd\":%u,\"tiles\":%u,\"smooth\":%s}",
                  i ? "," : "",g->options.record[i],p->life,g->victories[i],p->action.id,p->tick,
                  p->pelvis.x,p->pelvis.y,p->pelvis.z,p->actor.yaw,s->swings,s->hits,s->deflects,
                  s->damage,g->options.enhanced ? b->hd.replacements : 0,b->suit.mesh.tiles,
                  g->options.enhanced && b->smooth ? "true" : "false");
    }
    int ok=fputs("]}\n",f)>=0 && !ferror(f);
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
           number(t,lo,limit-1,tick) && number(p,0,255,a) && number(q,0,255,b);
}

int match_run(match *g, FILE *stream) {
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
    if (ok && op->shot) {
        unsigned w=op->width, h=w*9/16;
        ehr_target t={w,h,calloc(w*h,sizeof(uint32_t)),calloc(w*h,sizeof(float))};
        uint32_t *ui=malloc(UI_WIDTH*UI_HEIGHT*sizeof *ui);
        ok=ui && t.color && t.depth && match_prepare(g,w,h) && match_draw(&g->frame,t);
        if (ok) {
            match_overlay(g,ui);
            match_composite(t,ui);
            ok=match_snapshot(g,op->shot,t.color,w,h);
        }
        free(ui);
        free(t.color);
        free(t.depth);
    }
    return ok && (!op->report || match_report(g,op->report,"cpu"));
}

static int check(match *g) {
    unsigned rounds=0, ticks=0, hits=0;
    g->options.mode=DEMO;
    g->options.wins=1;
    for (unsigned i=0; match_at(i); ++i)
        for (unsigned j=0; match_at(j); ++j) {
            g->selection=BEGIN;
            for (unsigned side=0; side<2; ++side) {
                unsigned r=match_at(side ? j : i)->record;
                g->selection=side ? TWO : ONE;
                while (g->options.record[side]!=r)
                    if (!match_key(g,MORE)) return 0;
            }
            g->selection=BEGIN;
            if (!match_key(g,ACCEPT) || g->screen!=READY ||
                !match_key(g,BACK) || !match_tick(g,0,0) || g->age ||
                !match_key(g,ACCEPT)) return 0;
            for (unsigned k=0; g->screen!=RESULT && k<4000; ++k) {
                if (!match_tick(g,0,0) || (!(k%96) && !match_prepare(g,960,540))) return 0;
                for (int side=0; side<2; ++side) {
                    const ehr_combatant *p=g->duel.player+side;
                    if (p->tick>=p->action.clip.ticks || p->life>EHR_LIFE ||
                        abs(p->pelvis.x)>4400 || abs(p->pelvis.z)>4400 ||
                        abs(p->pelvis.y)>10000) return 0;
                }
                ++ticks;
            }
            if (g->screen!=RESULT || g->duel.winner<0 || g->duel.winner>1 ||
                !g->victories[g->duel.winner]) return 0;
            hits+=g->stats[0].hits+g->stats[1].hits;
            if (!match_key(g,ACCEPT) || g->victories[0] || g->victories[1] ||
                !match_key(g,HOME_SCREEN) || g->screen!=SETUP) return 0;
            ++rounds;
        }
    printf("%u costume pairings, %u ticks, %u hits, pause, score and rematch\n",rounds,ticks,hits);
    return rounds && hits;
}

int versus_command(int argc, char **argv) {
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
        if (o.check) ok=check(g);
#ifdef EHR_WINDOW
        else if (o.window) ok=match_window(g);
#endif
        else {
            FILE *f=o.input ? viewer_path(o.input,0) : NULL;
            ok=(!o.input || f) && match_run(g,f);
            if (f) fclose(f);
        }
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
