/* Render the two outfits with the standalone camera and rasterizer.
 * Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "viewer/scene.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct coverage {
    unsigned draws, min_pixels;
    float min_x, min_y;
} coverage;

static int draw(scene *s, viewer *v, coverage *stats) {
    if (!scene_draw(s, v)) return 0;
    /* The stage, shadow and labels do not write the fighter's depth buffer. */
    unsigned visible = 0;
    for (unsigned i = 0; i < s->target.width*s->target.height; ++i)
        visible += s->target.depth[i] > 0;
    if (!visible) return 0;
    if (!stats->draws || visible < stats->min_pixels) stats->min_pixels = visible;
    for (unsigned i = 0; i < v->costume.mesh.part->vertices; ++i) {
        ehr_xy q = v->pose.screen[i];
        if (!(q.x >= 0 && q.x < s->target.width && q.y >= 0 && q.y < s->target.height)) {
            fprintf(stderr, "Vertex %u outside the image at %.3f, %.3f\n", i, q.x, q.y);
            return 0;
        }
        float x = fminf(q.x, s->target.width - q.x), y = fminf(q.y, s->target.height - q.y);
        if ((!stats->draws && !i) || x < stats->min_x) stats->min_x = x;
        if ((!stats->draws && !i) || y < stats->min_y) stats->min_y = y;
    }
    ++stats->draws;
    return 1;
}

static int angles(scene *s, viewer *v, coverage *stats) {
    /* Offset the six azimuths from the default. Also sample both stops of
     * the tilt control. User zoom can deliberately crop the image. */
    if (!viewer_act(v, ACT_RESET)) return 0;
    for (unsigned i = 0; i < 6; ++i) {
        viewer_move(v, i ? 60 : 30, 0, 1);
        if (!draw(s, v, stats)) return 0;
    }
    if (!viewer_act(v, ACT_RESET)) return 0;
    viewer_move(v, 0, -90, 1);
    if (!draw(s, v, stats)) return 0;
    viewer_move(v, 0, 90, 1);
    return draw(s, v, stats);
}

static void report(const char *name, const coverage *stats) {
    printf("  %s  %u draws  min %u pixels  margins %.3f %.3f\n",
           name, stats->draws, stats->min_pixels, stats->min_x, stats->min_y);
}

static int sweep(scene *s, viewer *v) {
    coverage poses = {0}, views = {0}, preview = {0};
    unsigned counts[2] = {0}, skipped = 0;
    v->hud = 0;
    if (v->costume.mesh.part->vertices != 347 || !viewer_act(v, ACT_BIND) ||
        !draw(s, v, &preview) || !angles(s, v, &preview) || !viewer_act(v, ACT_BIND) ||
        !viewer_act(v, ACT_SEQUENCE) || !viewer_act(v, ACT_RESET)) return 0;
    for (unsigned i = 0; i < SEQUENCE_TICKS; ++i) {
        v->tick = i;
        if (!draw(s, v, &preview)) return 0;
    }
    for (unsigned group = 0; group < 2; ++group) {
        unsigned id = group ? SHARED : KOJI;
        ehr_motion_bank bank;
        if (!ehr_motion_open(&v->disc->assets, id, &bank)) return 0;
        for (unsigned i = 0; i < bank.count; ++i) {
            if (!viewer_select(v, id, i)) {
                /* A decode failure must not masquerade as an incompatible layout. */
                ehr_clip clip;
                if (id != SHARED || !ehr_motion_decode(&v->disc->tables, &bank, i, &clip) ||
                    (clip.flags & 7) == 3) {
                    fprintf(stderr, "Cannot load bank %u clip %u\n", id, i);
                    return 0;
                }
                ++skipped;
                continue;
            }
            if (!viewer_act(v, ACT_RESET)) return 0;
            ++counts[group];
            for (unsigned t = 0; t < viewer_length(v); ++t) {
                v->tick = t;
                if (!draw(s, v, &poses)) return 0;
            }
            v->tick = viewer_length(v)/2;
            if (!angles(s, v, &views)) return 0;
        }
    }
    printf("Costume %u  %u Koji  %u shared  %u skipped\n", v->outfit, counts[0], counts[1], skipped);
    report("clips", &poses);
    report("angles", &views);
    report("bind and sequence", &preview);
    fflush(stdout);
    return counts[0] == 245 && counts[1] == 918 && skipped == 30 &&
           poses.draws == 77742 && views.draws == 9304 && preview.draws == 129;
}

/* Reuse the viewer's UTF-8 Windows entry point and disc adapter. */
int viewer_command(int argc, char **argv) {
    if (argc != 2) return 2;
    viewer_disc *disc = viewer_open_image(argv[1]);
    viewer *v = malloc(sizeof *v);
    scene s = {0};
    int ok = disc && v && scene_create(&s, 480, 270, 1);
    for (unsigned outfit = 1; ok && outfit <= 2; ++outfit) {
        ok = viewer_init(v, disc, outfit, KOJI, 0) && sweep(&s, v);
        if (!ok)
            fprintf(stderr, "Costume %u bank %u clip %u tick %u yaw %.1f pitch %.1f\n",
                    outfit, v->record, v->index, v->tick, v->yaw, v->pitch);
    }
    if (!ok) fprintf(stderr, "Framing check failed. Use the US SLUS-00809 disc image.\n");
    scene_free(&s);
    free(v);
    free(disc);
    return ok ? 0 : 1;
}
