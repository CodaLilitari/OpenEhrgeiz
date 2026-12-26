/* Short original noise bursts and damped impacts. The mixer runs
 * on the display thread and sends bounded blocks to the SDL stream.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "sound.h"
#include <math.h>
#include <string.h>

void sound_begin(sound *s) {
    const SDL_AudioSpec format={.format=SDL_AUDIO_F32,.channels=1,.freq=48000};
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    s->output=SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,&format,NULL,NULL);
    if (s->output) SDL_ResumeAudioStreamDevice(s->output);
}

void sound_end(sound *s) {
    if (s->output) SDL_DestroyAudioStream(s->output);
}

void sound_cue(sound *s, ehr_event event) {
    if (!s->output) return;
    sound_voice v={0};
    switch (event) {
        case EHR_SWING:
            v.length=6800; v.amplitude=.27f; v.snap=.055f; v.drag=.022f; break;
        case EHR_DEFLECT:
            v.length=5100; v.amplitude=.38f; v.snap=.76f; v.drag=.15f;
            v.rate=.051f; v.body=.12f; break;
        case EHR_HIT: case EHR_KO:
            v.length=event==EHR_KO ? 14200 : 8900;
            v.amplitude=.51f; v.snap=.40f; v.drag=.03f;
            v.rate=event==EHR_KO ? .009f : .014f; v.body=.41f; break;
        default:
            v.length=1900; v.amplitude=.20f; v.snap=.82f; v.drag=.27f;
            v.rate=.14f; v.body=.056f; break;
    }
    s->voice[s->cursor++%8]=v;
}

static float mix(sound *s) {
    float value=0;
    for (unsigned i=0; i<8; ++i) {
        sound_voice *v=s->voice+i;
        if (v->age>=v->length) continue;
        float x=(float)v->age++/v->length;
        float env=(1-x)*(1-x);
        s->noise=s->noise*1664525u+1013904223u;
        float n=(int)(s->noise>>8)*(1.f/8388608.f)-1;
        v->high+=(n-v->high)*v->snap;
        v->low+=(v->high-v->low)*v->drag;
        v->phase+=v->rate*(1+3*env*env*env);
        float burst=(v->high-v->low)*v->amplitude;
        if (!v->body) value+=burst*4*x*(1-x);
        else value+=env*(env*burst+v->body*sinf(v->phase));
    }
    return value/(1+fabsf(value));
}

void sound_fill(sound *s, int enabled) {
    if (!s->output) return;
    if (!enabled) {
        if (s->enabled) SDL_ClearAudioStream(s->output);
        s->enabled=0;
        memset(s->voice,0,sizeof s->voice);
        return;
    }
    s->enabled=1;
    int queued=SDL_GetAudioStreamQueued(s->output);
    if (queued<0 || queued>=1600*4) return;
    float out[1600];
    int count=1600-queued/4;
    for (int j=0; j<count; ++j) out[j]=mix(s);
    SDL_PutAudioStreamData(s->output,out,(int)sizeof(float)*count);
}
