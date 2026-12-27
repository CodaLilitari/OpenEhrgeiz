/* Real time is an input to the presentation loop only. Offline and SDL
 * runs use the same 60 Hz simulation. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "controls.h"
#include "sound.h"
#include <stdio.h>

static int advance(match *g, controls *c, sound *s) {
    unsigned pad[2];
    control_sample(c,g,pad);
    play_screen old=g->screen;
    if (!match_tick(g,pad[0],pad[1])) return 0;
    if (old==PLAYING) {
        control_feedback(c,g);
        for (unsigned i=0; i<2; ++i)
            if (g->duel.event[i]!=EHR_NO_EVENT) sound_cue(s,g->duel.event[i]);
    }
    if (old==READY && g->screen==PLAYING) sound_cue(s,EHR_DEFLECT);
    return 1;
}

int match_window(match *g) {
    const match_options *op=&g->options;
    video v={0};
    controls c={0};
    sound s={0};
    int ok=0;
    if (!SDL_Init(SDL_INIT_VIDEO|(op->input ? 0 : SDL_INIT_GAMEPAD)) || !video_init(&v,op)) goto done;
    /* The hidden replay already reached its final tick. Never sample the
     * user's controls or send rumble during a scripted capture. */
    if (op->input) {
        ok=video_present(&v,g,op->shot);
        goto report;
    }
    c.focused=!!(SDL_GetWindowFlags(v.window)&SDL_WINDOW_INPUT_FOCUS);
    if (!op->frames) sound_begin(&s);
    control_scan(&c,g);
    Uint64 then=SDL_GetTicksNS(), credit=0;
    unsigned frame=0;
    while (!g->quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            play_screen before=g->screen;
            unsigned row=g->selection;
            if (!control_event(&c,&v,g,&e)) goto done;
            if (g->quit) break;
            if (row!=g->selection || before!=g->screen) sound_cue(&s,EHR_NO_EVENT);
        }
        if (g->quit) break;
        Uint64 now=SDL_GetTicksNS(), elapsed=now-then;
        then=now;
        /* Don't enqueue an unbounded amount of simulation after a window
         * drag or suspend. Always sample inputs before the next tick. */
        credit+=op->frames ? 1000000000 : (elapsed>100000000 ? 100000000 : elapsed)*EHR_TICKS_PER_SECOND;
        if (credit<1000000000) {
            SDL_DelayPrecise((1000000000-credit)/EHR_TICKS_PER_SECOND);
            continue;
        }
        while (credit>=1000000000) {
            if (!advance(g,&c,&s)) goto done;
            credit-=1000000000;
        }
        sound_fill(&s,op->audio && c.focused);
        int last=op->frames && ++frame>=op->frames;
        if (!video_present(&v,g,last ? op->shot : NULL)) goto done;
        if (last) break;
    }
    ok=!op->frames || frame==op->frames;
report:
    if (ok && op->report) ok=match_report(g,op->report,v.gl ? "opengl" : "software");
done:
    if (!ok) fprintf(stderr,"Cannot run the native match. %s\n",SDL_GetError());
    control_end(&c);
    sound_end(&s);
    video_end(&v);
    SDL_Quit();
    return ok;
}
