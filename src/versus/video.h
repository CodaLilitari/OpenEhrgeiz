/* SDL presentation of a native frame. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_VIDEO_H
#define EHR_VIDEO_H

#include "play.h"
#include <SDL3/SDL.h>

typedef struct graphics graphics;
typedef struct video {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture, *overlay;
    graphics *gl;
    uint32_t *ui;
    ehr_target software;
    int synced;
} video;

int graphics_init(video *v, const match_options *op, SDL_WindowFlags flags, int samples);
void graphics_end(video *v);
int graphics_present(video *v, match *g, const char *shot);

int video_init(video *v, const match_options *op);
void video_end(video *v);
int video_present(video *v, match *g, const char *shot);
int video_pointer(const video *v, float *x, float *y);
void video_area(int w, int h, int *width, int *height);

#endif
