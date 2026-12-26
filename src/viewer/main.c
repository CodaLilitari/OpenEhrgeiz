/* Standalone native fighter viewer. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "viewer.h"
#include "versus/play.h"
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
#ifdef EHR_WINDOW
#include <SDL3/SDL.h>
#endif

static void usage(void) {
    puts("OpenEhrgeiz native fighter viewer\n"
         "       ehrgeiz-fighter --versus [--help]  Native local matches and controls\n"
         "Usage: ehrgeiz-fighter [--disc] US-disc.bin [options]\n"
         "Use a US BIN, single-track CUE or data ISO. Omit for the installed US disc.\n"
         "  --sequence       Loop idle, punch and kick (default unless --clip or --bank)\n"
         "  --bind           Inspect the rig in a constructed T-pose\n"
         "  --costume 1|2     --bank koji|shared   --clip N   --tick N\n"
         "  --yaw DEGREES    --pitch -18..70      --zoom .5..3   --speed .125..2\n"
         "  --paused         --bones              --no-hud       --orbit\n"
         "  --width 1280     --scale 1|2          --frames N\n"
         "  --check          Read and sample the US motion banks, check both outfits\n"
         "  --shot FILE      Write one new PPM image\n"
         "  --stream         Stream --frames N raw RGB24 frames to stdout at 60 fps\n"
         "Use F1 or Start in the window for controls. Clip and tick indices start at zero.");
}

static int integer(const char *s, unsigned *dst) {
    char *end;
    errno = 0;
    unsigned long n = strtoul(s, &end, 10);
    if (!*s || *s == '-' || *end || errno || n > 100000) return 0;
    *dst = (unsigned)n;
    return 1;
}

static int real(const char *s, float *dst) {
    char *end;
    errno = 0;
    float n = strtof(s, &end);
    if (!*s || *end || errno || !isfinite(n)) return 0;
    *dst = n;
    return 1;
}

static int parse(int argc, char **argv, options *op) {
    *op = (options){.outfit = 1, .record = KOJI, .clip = 1, .width = 1280,
                    .yaw = 24, .pitch = 9, .zoom = 1, .speed = 1, .hud = 1};
    int single = 0, yaw_set = 0;
    for (int i = 1; i < argc; ++i) {
        const char *key = argv[i];
        if (!strcmp(key, "--help") || !strcmp(key, "-h")) return -1;
        if (!strcmp(key, "--check")) op->check = 1;
        else if (!strcmp(key, "--bind")) op->binding = 1;
        else if (!strcmp(key, "--sequence")) op->sequence = 1;
        else if (!strcmp(key, "--stream")) op->stream = 1;
        else if (!strcmp(key, "--no-hud")) op->hud = 0;
        else if (!strcmp(key, "--bones")) op->bones = 1;
        else if (!strcmp(key, "--paused")) op->paused = 1;
        else if (!strcmp(key, "--orbit")) op->orbit = 1;
        else if (*key != '-' && !op->disc) op->disc = key;
        else {
            if (++i == argc) return 0;
            const char *arg = argv[i];
            if (!strcmp(key, "--disc") && !op->disc) op->disc = arg;
            else if (!strcmp(key, "--shot") && !op->shot) op->shot = arg;
            else if (!strcmp(key, "--bank")) {
                single = 1;
                if (!strcmp(arg, "koji")) op->record = KOJI;
                else if (!strcmp(arg, "shared")) op->record = SHARED;
                else return 0;
            } else if (!strcmp(key, "--costume")) {
                if (!integer(arg, &op->outfit) || !op->outfit || op->outfit > 2) return 0;
            } else if (!strcmp(key, "--clip")) {
                single = 1;
                if (!integer(arg, &op->clip)) return 0;
            } else if (!strcmp(key, "--tick")) {
                if (!integer(arg, &op->tick)) return 0;
            } else if (!strcmp(key, "--width")) {
                if (!integer(arg, &op->width) || op->width < 480 || op->width > 2048 || op->width % 16) return 0;
            } else if (!strcmp(key, "--scale")) {
                if (!integer(arg, &op->scale) || !op->scale || op->scale > 2) return 0;
            } else if (!strcmp(key, "--frames")) {
                if (!integer(arg, &op->frames) || !op->frames || op->frames > 36000) return 0;
            } else if (!strcmp(key, "--yaw")) {
                if (!real(arg, &op->yaw)) return 0;
                yaw_set = 1;
                op->yaw = fmodf(op->yaw, 360.f);
            } else if (!strcmp(key, "--pitch")) {
                if (!real(arg, &op->pitch) || op->pitch < -18 || op->pitch > 70) return 0;
            } else if (!strcmp(key, "--zoom")) {
                if (!real(arg, &op->zoom) || op->zoom < .5f || op->zoom > 3) return 0;
            } else if (!strcmp(key, "--speed")) {
                if (!real(arg, &op->speed) || op->speed < .125f || op->speed > 2) return 0;
            } else return 0;
        }
    }
    if (single && op->sequence) return 0;
    if (op->binding && (op->sequence || single || op->tick || op->check)) return 0;
    if (op->binding && !yaw_set) op->yaw = 90;
    op->sequence = !single && !op->check && !op->binding;
    if (op->stream && (!op->frames || op->shot || op->check)) return 0;
    if (op->check && (op->shot || op->frames)) return 0;
    if (op->shot && op->frames) return 0;
    if (!op->scale) op->scale = op->shot || op->stream ? 2 : 1;
    return 1;
}

static int check_body(viewer *v, unsigned outfit) {
    unsigned ticks = 0, unique = 0, shared = 0;
    if (!viewer_init(v, v->disc, outfit, KOJI, 1)) return 0;
    for (unsigned j = 0; j < 2; ++j) {
        ehr_motion_bank bank;
        if (!ehr_motion_open(&v->disc->assets, j ? SHARED : KOJI, &bank)) return 0;
        for (unsigned i = 0; i < bank.count; ++i) {
            if (!ehr_motion_decode(&v->disc->tables, &bank, i, &v->clip)) return 0;
            if ((v->clip.flags & 7) != 3) continue;
            if (j) ++shared;
            else ++unique;
            for (v->tick = 0; v->tick < v->clip.ticks; ++v->tick) {
                if (!viewer_pose(v)) return 0;
                ++ticks;
            }
        }
    }
    if (unique != 245 || shared != 918 || ticks != 77742 || !viewer_select(v, KOJI, 1)) return 0;
    const ehr_part *part = v->costume.mesh.part;
    scene s;
    if (!scene_create(&s, 640, 360, 1)) return 0;
    v->tick = 8;
    int ok = scene_draw(&s, v);
    unsigned visible = 0;
    for (unsigned k = 0; ok && k < s.width*s.height; ++k) visible += s.target.depth[k] > 0;
    ok = ok && viewer_act(v, ACT_BIND) && scene_draw(&s, v) && viewer_act(v, ACT_SEQUENCE);
    for (v->tick = 0; ok && v->tick < SEQUENCE_TICKS; ++v->tick) ok = scene_draw(&s, v);
    scene_free(&s);
    printf("Outfit %u  record %u  %u vertices  %u triangles  %u visible pixels\n"
           "%u Koji and %u shared clips  %u posed ticks  bind view and %u sequence frames\n",
           outfit, v->costume.mesh.record, part->vertices, part->triangles, visible,
           unique, shared, ticks, (unsigned)SEQUENCE_TICKS);
    return ok && part->vertices == 347 && part->triangles == 634 && visible >= 1000;
}

static int check(viewer *v) {
    unsigned clips = 0, ticks = 0, keys = 0, external = 0;
    for (unsigned j = 293; j <= 330; ++j) {
        if (j == 294 || j == 299 || j == 317 || j == 322 || j == 324) continue;
        ehr_motion_bank bank;
        if (!ehr_motion_open(&v->disc->assets, j, &bank)) return 0;
        for (unsigned i = 0; i < bank.count; ++i) {
            if (!ehr_motion_decode(&v->disc->tables, &bank, i, &v->clip)) {
                fprintf(stderr, "Cannot decode record %u, clip %u.\n", j, i);
                return 0;
            }
            clips++;
            ticks += v->clip.ticks;
            keys += v->clip.keys;
            external += v->clip.external;
            for (unsigned tick = 0; tick < v->clip.ticks; ++tick) {
                ehr_sample sample;
                if (!ehr_motion_sample(&v->clip, tick, &sample)) return 0;
            }
        }
    }
    printf("%u clips, %u ticks, %u keys, %u external streams\n", clips, ticks, keys, external);
    return clips == 3797 && ticks == 287031 && keys == 914580 && external == 757 &&
           check_body(v, 1) && check_body(v, 2);
}

static int pictures(viewer *v, const options *op) {
    scene s;
    if (!scene_create(&s, op->width, op->width*9/16, op->scale)) return 0;
    unsigned count = s.width*s.height, frames = op->shot ? 1 : op->frames;
    uint8_t *rgb = malloc(count*3);
    FILE *file = op->shot ? viewer_path(op->shot, 1) : stdout;
    int ok = file && rgb;
#ifdef _WIN32
    if (file == stdout && _setmode(_fileno(stdout), _O_BINARY) == -1) ok = 0;
#endif
    if (ok && op->shot) ok = fprintf(file, "P6\n%u %u\n255\n", s.width, s.height) > 0;
    for (unsigned i = 0; ok && i < frames; ++i) {
        if (!scene_draw(&s, v)) {
            ok = 0;
            break;
        }
        for (unsigned j = 0; j < count; ++j) {
            uint32_t color = s.pixels[j];
            rgb[3*j] = (uint8_t)(color >> 16);
            rgb[3*j+1] = (uint8_t)(color >> 8);
            rgb[3*j+2] = (uint8_t)color;
        }
        ok = fwrite(rgb, 3, count, file) == count;
        viewer_advance(v, 1./60);
    }
    if (file && (op->shot ? fclose(file) : fflush(file))) ok = 0;
    free(rgb);
    scene_free(&s);
    return ok;
}

int viewer_command(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1],"--versus")) return versus_command(argc-1,argv+1);
    options op;
    int result = parse(argc, argv, &op);
    if (result <= 0) {
        usage();
        return result == -1 ? 0 : 2;
    }
    viewer_disc *d = viewer_open_image(op.disc);
#ifdef EHR_WINDOW
    if (!d && !op.disc && !op.check && !op.shot && !op.stream && !op.frames) {
        if (!viewer_choose(&d,NULL)) return 1;
        if (!d) return 0; /* cancelled */
    }
#endif
    if (!d) {
        const char *error = "OpenEhrgeiz needs the original US PlayStation BIN, CUE or data ISO (SLUS-00809).\n"
                            "Use one-time setup or drop the image onto ehrgeiz-fighter.";
        fprintf(stderr, "%s\n", error);
#ifdef EHR_WINDOW
        if (!op.check && !op.shot && !op.stream && !op.frames)
            SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenEhrgeiz", error, NULL);
#endif
        return 1;
    }
    viewer *v = malloc(sizeof *v);
    int ok = v && viewer_init(v, d, op.outfit, op.record, op.clip) &&
             (!op.sequence || viewer_act(v, ACT_SEQUENCE)) &&
             (!op.binding || viewer_act(v, ACT_BIND)) && op.tick < viewer_length(v);
    if (!ok) {
        fprintf(stderr, "Cannot load this US costume, motion or tick. Use a supported human clip.\n");
    } else {
        v->tick = op.tick;
        v->yaw = op.yaw;
        viewer_move(v, 0, op.pitch - v->pitch, 1);
        v->zoom = op.zoom;
        v->speed = op.speed;
        v->paused = op.paused;
        v->orbit = op.orbit;
        v->hud = op.hud;
        v->bones = op.bones;
        if (op.check) ok = check(v);
        else if (op.shot || op.stream) ok = pictures(v, &op);
#ifdef EHR_WINDOW
        else ok = viewer_window(v, &op);
#else
        else {
            fprintf(stderr, "Use --shot, --stream or --check with the headless build.\n");
            ok = 0;
        }
#endif
        if (!ok) fprintf(stderr, "Viewer failed. Check input data and use a new output filename.\n");
    }
    free(v);
    free(d);
    return ok ? 0 : 1;
}
