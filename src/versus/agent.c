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
        } else if (!strcmp(line,"STATE")) {
            if (!match_write_state(g,stdout,"cpu")) return 0;
        } else if (!strncmp(line,"STEP ",5)) {
            const char *s=line+4;
            unsigned ticks,one,two;
            if (!take(&s,7200,&ticks) || !ticks || !take(&s,EHR_PAD_MASK,&one) ||
                !take(&s,EHR_PAD_MASK,&two) || *s) {
                puts("ERROR");
                continue;
            }
            for (unsigned i=0; i<ticks && g->screen!=RESULT; ++i)
                if (!match_tick(g,one,two)) return 0;
            if (!match_write_state(g,stdout,"cpu")) return 0;
        } else puts("ERROR");
    }
}
