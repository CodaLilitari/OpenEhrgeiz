/* Independent US disc simulation. The only inputs are the player's disc,
 * costume numbers and buttons. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "engine/duel.h"
#include "viewer/disc.h"
#include "versus_trial.h"
#include <stdio.h>
#include <stdlib.h>

static ehr_duel fight;
static ehr_costume fighter[2];

static int record(FILE *file, const ehr_combatant *p) {
    versus_trial f = {
        .clip = (int)p->action.id, .time = (int)p->tick,
        .origin = {p->actor.origin.x,p->actor.origin.y,p->actor.origin.z},
        .yaw = p->actor.yaw, .aim = p->actor.aim, .next = {p->origin.x,p->origin.z},
        .pelvis = {p->pelvis.x,p->pelvis.y,p->pelvis.z}, .heading = p->heading,
        .life = (int)p->life, .trail = (int)p->trail, .separation = {p->post.x,p->post.z},
        .look_z = p->actor.look_z, .look_y = p->actor.look_y, .twist = p->actor.twist
    };
    for (unsigned n = 0; n < 6; ++n) {
        ehr_vec v = p->targets.point[n];
        f.target[n*3] = v.x;
        f.target[n*3+1] = v.y;
        f.target[n*3+2] = v.z;
    }
    for (unsigned n = 0; n < 51; ++n) f.angles[n] = p->targets.rotation[n];
    return fwrite(&f,sizeof f,1,file) == 1;
}

int viewer_command(int argc, char **argv) {
    if (argc != 4) return 1;
    viewer_disc *d = viewer_open_image(argv[1]);
    if (!d) return 2;
    ehr_bytes data = {d->data,sizeof d->data};
    for (unsigned i = 0; i < 2; ++i)
        if (!ehr_costume_load(&d->assets,data,(unsigned)atoi(argv[2+i]),fighter+i)) return 3;
    if (!ehr_duel_start(&fight,&d->assets,data,&d->tables,fighter,fighter+1)) return 4;
    FILE *in = fopen("buttons.bin","rb"), *out = fopen("native.bin","wbx");
    if (!in || !out) return 5;
    uint16_t input[2];
    while (fread(input,sizeof input,1,in) == 1)
        if (!ehr_duel_step(&fight,input[0],input[1]) ||
            !record(out,fight.player) || !record(out,fight.player+1)) return 6;
    free(d);
    return !feof(in) || ferror(in) || fclose(in) || fclose(out) ? 7 : 0;
}
