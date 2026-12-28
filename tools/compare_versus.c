/* Independent US disc simulation. The only inputs are the player's disc,
 * costume numbers and buttons. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "engine/duel.h"
#include "versus/play.h"
#include "versus_trial.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

static ehr_duel fight;
static ehr_costume fighter[2];
static unsigned char bound[2][EHR_FORMS][TRIAL_BONES];
_Static_assert((int)TRIAL_BONES == (int)EHR_BONES, "update the reference map");

static versus_trial sample(const ehr_combatant *p, unsigned side) {
    versus_trial f = {
        .clip = (int)p->action.id, .time = (int)p->tick,
        .origin = {p->actor.origin.x,p->actor.origin.y,p->actor.origin.z},
        .yaw = p->actor.yaw&4095, .aim = p->actor.aim, .next = {p->origin.x,p->origin.z},
        .pelvis = {p->pelvis.x,p->pelvis.y,p->pelvis.z}, .heading = p->heading,
        .life = (int)p->life, .trail = (int)p->trail,
        .separation = {p->anchor.x-p->actor.origin.x,p->anchor.z-p->actor.origin.z},
        .look_z = p->actor.look_z, .look_y = p->actor.look_y, .twist = p->actor.twist,
        .meter = (int)p->meter, .equipped = !!p->weapon, .transformed = !!p->actor.transformed
    };
    for (unsigned n = 0; n < 6; ++n) {
        ehr_vec v = p->targets.point[n];
        f.target[n*3] = v.x;
        f.target[n*3+1] = v.y;
        f.target[n*3+2] = v.z;
    }
    for (unsigned n = 0; n < 51; ++n) f.angles[n] = p->targets.rotation[n];
    if (p->costume->rig.quadruped) {
        for (unsigned n = 0; n < 11; ++n) f.target[n+3] = p->targets.rotation[n+51];
        for (unsigned n = 0; n < 4; ++n) f.target[n+14] = p->targets.rotation[n+63];
    }
    for (unsigned n = 0; n < TRIAL_BONES; ++n) {
        if (!bound[side][p->form][n]) continue;
        const ehr_joint *joint = p->pose.bone+n;
        trial_joint *out = f.bone+n;
        out->present = 1;
        memcpy(out->axes,joint->axes.row,sizeof out->axes);
        out->origin[0] = joint->origin.x;
        out->origin[1] = joint->origin.y;
        out->origin[2] = joint->origin.z;
    }
    return f;
}

static match replay;

static int record(FILE *file, unsigned side, size_t tick) {
    versus_trial f = sample(fight.player+side,side);
    if (replay.disc) {
        const ehr_combatant *p = replay.duel.player+side;
        versus_trial second = sample(p,side);
        if (p->costume->mesh.record != fighter[side].mesh.record ||
            p->form != fight.player[side].form || memcmp(&f,&second,sizeof f)) {
            fprintf(stderr,"P%u pose differs on rematch tick %zu (round %u, game tick %u)\n",
                    side+1,tick,replay.round,replay.time);
            return 0;
        }
    }
    return fwrite(&f,sizeof f,1,file) == 1;
}

static int record_shots(FILE *out) {
    _Static_assert(2*EHR_SHOTS <= TRIAL_SHOTS, "update projectile comparison capacity");
    trial_shots f = {0};
    for (unsigned i = 0; i < 2; ++i) for (unsigned j = 0; j < EHR_SHOTS; ++j) {
        const ehr_projectile *s = &fight.shot[i][j];
        if (!ehr_projectile_launched(s)) continue;
        ehr_vec at = ehr_projectile_position(s);
        f.position[f.count][0] = at.x;
        f.position[f.count][1] = at.y;
        f.position[f.count][2] = at.z;
        ++f.count;
    }
    return fwrite(&f,sizeof f,1,out) == 1;
}

/* Score trials are complete first-to-two matches. Play the inputs
 * once through the actual game, press Accept and stop just before
 * the first live tick. Only the two pads need to be kept for replay. */
static uint16_t pads[3*(EHR_LEAD_IN+EHR_ROUND_TICKS+EHR_MATCH_HOLD+1)][2];

static size_t start_rematch(FILE *in, const viewer_disc *d) {
    size_t bytes = fread(pads,1,sizeof pads,in);
    if (!bytes || bytes%sizeof pads[0] || !feof(in) || ferror(in)) return 0;
    size_t count = bytes/sizeof pads[0];
    match_options options = {
        .record={fighter[0].mesh.record,fighter[1].mesh.record},
        .stage=fight.stage.index,.mode=LOCAL,.wins=2,.quick=1
    };
    if (!match_init(&replay,d,&options)) return 0;
    for (size_t i=0; i<count; ++i) {
        if (replay.screen == RESULT || !match_tick(&replay,pads[i][0],pads[i][1])) return 0;
    }
    if (replay.screen != RESULT || !match_key(&replay,ACCEPT)) return 0;
    for (unsigned i=1; i<EHR_LEAD_IN; ++i)
        if (!match_tick(&replay,0,0)) return 0;
    return replay.screen == READY && replay.round == 1 && !replay.victories[0] &&
           !replay.victories[1] && replay.duel.lead == EHR_LEAD_IN ? count : 0;
}

int viewer_command(int argc, char **argv) {
    int stream = argc > 1 && !strcmp(argv[argc-1],"--pipe");
    if (stream) --argc;
    if (argc != 4 && argc != 5) return 1;
    viewer_disc *d = viewer_open_image(argv[1]);
    if (!d) return 2;
    ehr_bytes data = {d->data,sizeof d->data};
    for (unsigned i = 0; i < 2; ++i) {
        if (!ehr_costume_load(&d->assets,data,(unsigned)atoi(argv[2+i]),fighter+i)) return 3;
        for (unsigned form = 0; form < fighter[i].mesh.parts; ++form) {
            const ehr_part *mesh = fighter[i].mesh.part+form;
            for (unsigned j = 0; j < mesh->vertices; ++j)
                bound[i][form][mesh->vertex[j].bone] = 1;
        }
    }
    if (!ehr_duel_start(&fight,&d->assets,data,&d->tables,fighter,fighter+1,
                        argc == 5 ? (unsigned)atoi(argv[4]) : EHR_DOME)) return 4;
    /* A whole suite sends gigabytes of poses. Pipe one match at a
     * time so checksum checks need no temporary button or pose files. */
#ifdef _WIN32
    if (stream && (_setmode(_fileno(stdin),_O_BINARY) < 0 ||
                   _setmode(_fileno(stdout),_O_BINARY) < 0)) return 5;
#endif
    FILE *in = stream ? stdin : fopen("buttons.bin","rb");
    FILE *out = stream ? stdout : fopen("native.bin","wbx");
    FILE *shots = NULL, *score = NULL;
    if (!in || !out || (getenv("EHR_TRIAL_SHOTS") &&
        !(shots = fopen("native-shots.bin","wbx")))) return 5;
    if (getenv("EHR_TRIAL_SCORE") && !(score = fopen("native-score.bin","wbx"))) return 5;
    size_t count = score ? start_rematch(in,d) : 0;
    if (score && !count) {
        fputs("Expected a complete first-to-two match followed by Ready\n",stderr);
        return 6;
    }
    unsigned points[2] = {0};
    for (size_t i=0; ; ++i) {
        uint16_t input[2];
        if (score) {
            if (i == count) break;
            memcpy(input,pads[i],sizeof input);
            if (!match_tick(&replay,input[0],input[1])) return 6;
        } else if (fread(input,sizeof input,1,in) != 1) break;
        /* Default two-point match. Restart on the first pose of Ready
         * and keep the previous tracking target, as the player does. */
        if (fight.finish+1 == EHR_ROUND_HOLD && !fight.final_round) {
            if (!ehr_duel_prepare(&fight,&d->assets,data,&d->tables,fighter,fighter+1,
                                  fight.stage.index,&fight)) return 6;
        } else if (!ehr_duel_match_step(&fight,input[0],input[1],points,2)) return 6;
        if (score) {
            trial_score s = {
                fight.clock, {points[0],points[1]}, fight.finish == 1 ? fight.winner+1 : 0,
                /* The last idle pose still belongs to Ready, as in match_tick. */
                !fight.elapsed, fight.finish >= EHR_MATCH_HOLD
            };
            trial_score second = {
                replay.duel.clock, {replay.victories[0],replay.victories[1]},
                replay.duel.finish == 1 ? replay.duel.winner+1 : 0,
                replay.screen == READY, replay.screen == RESULT
            };
            if (memcmp(&s,&second,sizeof s)) {
                fprintf(stderr,"Score differs on rematch tick %zu (round %u, game tick %u)\n",
                        i+1,replay.round,replay.time);
                return 6;
            }
            if (fwrite(&s,sizeof s,1,score) != 1) return 6;
        }
        if (!record(out,0,i+1) || !record(out,1,i+1) || (shots && !record_shots(shots))) return 6;
    }
    if (score) match_release(&replay);
    free(d);
    return !feof(in) || ferror(in) || fclose(in) || fclose(out) ||
           (shots && fclose(shots)) || (score && fclose(score)) ? 7 : 0;
}
