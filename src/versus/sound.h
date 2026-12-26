/* Non-musical match feedback. */
#ifndef EHR_SOUND_H
#define EHR_SOUND_H
#include "play.h"
#include <SDL3/SDL.h>

typedef struct sound_voice {
    int age, length;
    float high, low, amplitude, snap, drag, body, phase, rate;
} sound_voice;

typedef struct sound {
    SDL_AudioStream *output;
    sound_voice voice[8];
    unsigned cursor, noise;
    int enabled;
} sound;
void sound_begin(sound *s);
void sound_end(sound *s);
void sound_cue(sound *s, ehr_event event);
void sound_fill(sound *s, int enabled);
#endif
