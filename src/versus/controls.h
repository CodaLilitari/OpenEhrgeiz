/* Event and pad handling shared with the SDL virtual pad test. */
#ifndef EHR_VERSUS_CONTROLS_H
#define EHR_VERSUS_CONTROLS_H

#include "video.h"
typedef struct controls {
    SDL_Gamepad *pad[2];
    unsigned tap[2], menu;
    bool keys[SDL_SCANCODE_COUNT];
    bool focused;
} controls;

void control_scan(controls *c, match *g);
void control_end(controls *c);
int control_event(controls *c, video *v, match *g, const SDL_Event *e);
void control_sample(controls *c, const match *g, unsigned buttons[2]);
void control_feedback(controls *c, const match *g);

#endif
