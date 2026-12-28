/* Compare one entire actor against a separate observation, by vertex before
 * projection. Never use the expected points as pose inputs. See NOTICE. */
#include "fighter_trial.h"
#include "viewer/disc.h"
#include "engine/blend.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static trial_vertex observed[TRIAL_CAPACITY];

static const trial_vertex *locate(const ehr_part *part, unsigned count) {
    if (part->samples > count) return NULL;
    for (unsigned start = 0; start <= count - part->samples; ++start) {
        unsigned i = 0;
        for (; i < part->vertices; ++i) {
            const ehr_vertex *v = &part->vertex[i];
            const int32_t *local = observed[start + v->sample].local;
            if (local[0] != v->x || local[1] != v->y || local[2] != v->z) break;
        }
        if (i == part->vertices) return observed + start;
    }
    return NULL;
}

static ehr_vec vector(const int32_t v[3]) { return (ehr_vec){v[0], v[1], v[2]}; }

static int compare(const viewer_disc *disc, const ehr_costume *costume, FILE *in, FILE *out) {
    const ehr_part *part = costume->mesh.part;
    ehr_motion_bank bank;
    ehr_clip clip;
    ehr_sample idle;
    if (part->vertices != 347 || !ehr_motion_open(&disc->assets, 308, &bank) ||
        !ehr_motion_decode(&disc->tables, &bank, 0, &clip) || !ehr_motion_sample(&clip, 0, &idle))
        return 0;
    ehr_targets prior = {0};
    ehr_transition change = {0};
    for (int frame = FIRST_FRAME; frame <= LAST_FRAME; ++frame) {
        trial_frame f;
        int move = frame < 1560 ? 0 : frame < 1600 ? 1 : 4;
        int tick = frame == FIRST_FRAME ? 29 : frame - (move == 1 ? 1560 : 1600);
        if (fread(&f, sizeof f, 1, in) != 1 || f.frame != frame || f.clip != move || f.tick != tick ||
            f.count > TRIAL_CAPACITY || fread(observed, sizeof *observed, f.count, in) != f.count) {
            fprintf(stderr, "Unexpected reference at frame %d\n", frame);
            return 0;
        }
        if (!tick && !ehr_motion_decode(&disc->tables, &bank, (unsigned)move, &clip)) return 0;
        ehr_sample sample, end;
        if (!ehr_motion_sample(&clip, (unsigned)tick, &sample) ||
            !ehr_motion_sample(&clip, clip.ticks - 1, &end)) return 0;
        if (move) ehr_recover(&end, &idle, clip.ticks - (unsigned)tick, &sample);
        ehr_actor actor = {vector(f.before), f.yaw, f.look_z, f.look_y, f.twist,
                           f.locked ? EHR_LOCKED : EHR_FREE, 0, 0, 0};
        ehr_targets targets;
        if (!ehr_rig_place(&sample, &actor, &targets) ||
            (!tick && !ehr_transition_begin(&prior, &targets, &change))) return 0;
        ehr_transition_apply(&change, (unsigned)tick, &targets);
        prior = targets;
        ehr_skeleton pose;
        ehr_joint camera = {.origin = vector(f.offset)};
        for (int i = 0; i < 9; ++i) camera.axes.row[i/3][i%3] = (int16_t)f.camera[i];
        ehr_vec push = {f.after[0] - f.before[0], f.after[1] - f.before[1], f.after[2] - f.before[2]};
        float points[EHR_VERTICES][3];
        if (!ehr_rig_solve(&costume->rig, &targets, &actor, &pose) ||
            !ehr_rig_vertices(&costume->rig, &pose, part, &camera, push, points, EHR_VERTICES)) return 0;
        const trial_vertex *match = locate(part, f.count);
        if (!match) {
            fprintf(stderr, "Missing body at frame %d\n", frame);
            return 0;
        }
        for (unsigned i = 0; i < part->vertices; ++i) {
            const float *expected = match[part->vertex[i].sample].camera;
            if (memcmp(expected, points[i], sizeof points[i])) {
                fprintf(stderr, "Mismatch at frame %d, vertex %u, bone %u\n", frame, i, part->vertex[i].bone);
                return 0;
            }
            int32_t q[3];
            for (unsigned j = 0; j < 3; ++j) q[j] = (int32_t)lroundf(points[i][j]*4096);
            if (fwrite(q, sizeof q, 1, out) != 1) return 0;
        }
    }
    return fgetc(in) == EOF && feof(in);
}

int viewer_command(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[2], "1") && strcmp(argv[2], "2"))) return 2;
    FILE *image = viewer_path(argv[1], 0);
    if (!image) return 1;
    viewer_disc *disc = viewer_read_disc(image);
    fclose(image);
    ehr_costume *body = malloc(sizeof *body);
    FILE *in = fopen("reference.bin", "rb"), *out = fopen("matched.bin", "wbx");
    int ok = disc && body && in && out &&
             viewer_costume(disc, (unsigned)atoi(argv[2]), body) && compare(disc, body, in, out);
    if (in) fclose(in);
    if (out && fclose(out)) ok = 0;
    free(body);
    free(disc);
    return ok ? 0 : 1;
}
