/* A native local match and its screens. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_VERSUS_PLAY_H
#define EHR_VERSUS_PLAY_H

#include "viewer/disc.h"
#include "picture.h"

enum { UI_WIDTH = 1280, UI_HEIGHT = 720 };
typedef enum play_mode { SOLO, LOCAL, DEMO, MODES } play_mode;
typedef enum play_screen { SETUP, READY, PLAYING, FINISHED, PAUSE, HELP, RESULT } play_screen;
typedef enum play_key { PREV, NEXT, LESS, MORE, ACCEPT, BACK, CONTROLS, HOME_SCREEN, RESTART } play_key;
typedef enum menu_row {
    MODE, ONE, TWO, ARENA, ROUNDS, IMAGE, SOUND, PAD, BEGIN, MENU_ROWS
} menu_row;

typedef struct match_options {
    const char *disc, *textures, *shot, *report, *input;
    unsigned record[2], stage, wins, frames, width, seed;
    play_mode mode;
    int quick, software, hud, audio, enhanced, fullscreen, single_pad, check, window;
    int pick, no_textures, hidden, wasd, fighter_detail, agent;
} match_options;

typedef struct opponent {
    unsigned seed, next, held, next_power, jump_until;
} opponent;

typedef struct match_stats {
    unsigned swings, hits, deflects, damage;
} match_stats;

/* Data owned by the caller, including the disc and all paths, must
 * outlive the session. Window resources are deliberately kept out. */
typedef struct match {
    const viewer_disc *disc;
    match_options options;
    match_assets models;
    match_frame frame;
    match_view view;
    ehr_duel duel;
    opponent cpu[2];
    match_stats stats[2];
    unsigned time, age, round, victories[2], selection;
    unsigned flash[2], streak[2], since_hit[2], revision, pads;
    play_screen screen, saved, before_help;
    int quit;
} match;

const char *match_screen(const match *g);
int match_winner(const match *g); /* -1 in progress, 0/1 winner, 2 tied */
int match_init(match *g, const viewer_disc *disc, const match_options *options);
int match_key(match *g, play_key key);
int match_tick(match *g, unsigned a, unsigned b);
int match_prepare(match *g, unsigned width, unsigned height);
void match_release(match *g);
void match_overlay(const match *g, uint32_t *pixels);
void match_composite(ehr_target target, const uint32_t *ui);
int match_snapshot(const match *g, const char *file, const uint32_t *pixels, unsigned w, unsigned h);
int match_report(const match *g, const char *file, const char *renderer);
int match_window(match *g);
int match_agent(match *g);
int match_cpu_shot(match *g, const char *path);
int match_write_state(const match *g, FILE *out, const char *renderer);
int match_open(match_options *o, viewer_disc **d, char **textures);
int versus_command(int argc, char **argv);

#endif
