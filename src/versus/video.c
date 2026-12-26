/* SDL3 display fallback with a separate full-resolution UI plane.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "video.h"
#include <stdlib.h>

void video_area(int w, int h, int *width, int *height) {
    *width=w*9<=h*16 ? w : h*16/9;
    *height=w*9<=h*16 ? w*9/16 : h;
}

int video_pointer(const video *v, float *x, float *y) {
    if (v->renderer) return SDL_RenderCoordinatesFromWindow(v->renderer,*x,*y,x,y);
    int ww,wh,w,h;
    if (!SDL_GetWindowSize(v->window,&ww,&wh)) return 0;
    video_area(ww,wh,&w,&h);
    if (!w || !h) return 0;
    *x=(*x-(ww-w)/2)*UI_WIDTH/w;
    *y=(*y-(wh-h)/2)*UI_HEIGHT/h;
    return *x>=0 && *x<UI_WIDTH && *y>=0 && *y<UI_HEIGHT;
}

static int software_init(video *v, const match_options *op, SDL_WindowFlags flags) {
    unsigned w=op->frames || op->width<768 ? op->width : 768, h=w*9/16;
    v->software=(ehr_target){w,h,calloc(w*h,sizeof(uint32_t)),calloc(w*h,sizeof(float))};
    if (!v->software.color || !v->software.depth ||
        !SDL_CreateWindowAndRenderer("OpenEhrgeiz  /  Native Versus",(int)op->width,(int)op->width*9/16,
                                     flags,&v->window,&v->renderer)) return 0;
    v->synced=SDL_SetRenderVSync(v->renderer,op->frames ? 0 : 1);
    v->texture=SDL_CreateTexture(v->renderer,SDL_PIXELFORMAT_ARGB8888,
                                 SDL_TEXTUREACCESS_STREAMING,(int)w,(int)h);
    v->overlay=SDL_CreateTexture(v->renderer,SDL_PIXELFORMAT_ARGB8888,
                                 SDL_TEXTUREACCESS_STREAMING,UI_WIDTH,UI_HEIGHT);
    return v->texture && v->overlay && SDL_SetTextureBlendMode(v->overlay,SDL_BLENDMODE_BLEND) &&
           SDL_SetRenderLogicalPresentation(v->renderer,UI_WIDTH,UI_HEIGHT,
                                            SDL_LOGICAL_PRESENTATION_LETTERBOX);
}

int video_init(video *v, const match_options *op) {
    SDL_WindowFlags flags=SDL_WINDOW_RESIZABLE|SDL_WINDOW_HIGH_PIXEL_DENSITY|SDL_WINDOW_HIDDEN;
    v->ui=calloc(UI_WIDTH*UI_HEIGHT,sizeof *v->ui);
    if (!v->ui) return 0;
    if ((op->software || (!graphics_init(v,op,flags,4) && !graphics_init(v,op,flags,0))) &&
        !software_init(v,op,flags)) return 0;
    SDL_SetWindowMinimumSize(v->window,640,360);
    if (op->fullscreen) SDL_SetWindowFullscreen(v->window,true);
    if (!op->hidden && !SDL_ShowWindow(v->window)) return 0;
    return 1;
}

void video_end(video *v) {
    graphics_end(v);
    if (v->texture) SDL_DestroyTexture(v->texture);
    if (v->overlay) SDL_DestroyTexture(v->overlay);
    if (v->renderer) SDL_DestroyRenderer(v->renderer);
    if (v->window) SDL_DestroyWindow(v->window);
    free(v->software.color);
    free(v->software.depth);
    free(v->ui);
}

int video_present(video *v, match *g, const char *shot) {
    match_overlay(g,v->ui);
    if (v->gl) return graphics_present(v,g,shot);
    ehr_target t=v->software;
    if (!match_prepare(g,t.width,t.height) || !match_draw(&g->frame,t) ||
        !SDL_UpdateTexture(v->texture,NULL,t.color,(int)t.width*4) ||
        !SDL_UpdateTexture(v->overlay,NULL,v->ui,UI_WIDTH*4) ||
        !SDL_RenderClear(v->renderer) || !SDL_RenderTexture(v->renderer,v->texture,NULL,NULL) ||
        !SDL_RenderTexture(v->renderer,v->overlay,NULL,NULL) || !SDL_RenderPresent(v->renderer)) return 0;
    if (!shot) return 1;
    match_composite(t,v->ui);
    return match_snapshot(g,shot,t.color,t.width,t.height);
}
