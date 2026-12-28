/* Native Versus controls. Use SDL's physical positions on keyboard
 * and controller. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "controls.h"
#include <string.h>

static unsigned port(const match *g, unsigned slot) {
    if (g->options.mode!=LOCAL) return slot;
    return slot ^ !!g->options.single_pad;
}

void control_scan(controls *c, match *g) {
    int n=0;
    SDL_JoystickID *ids=SDL_GetGamepads(&n);
    for (int i=0; i<n; ++i) {
        if ((c->pad[0] && SDL_GetGamepadID(c->pad[0])==ids[i]) ||
            (c->pad[1] && SDL_GetGamepadID(c->pad[1])==ids[i])) continue;
        int slot=c->pad[0]!=NULL;
        if (!c->pad[slot]) c->pad[slot]=SDL_OpenGamepad(ids[i]);
    }
    SDL_free(ids);
    g->pads=!!c->pad[0]+!!c->pad[1];
}

void control_end(controls *c) {
    for (unsigned i=0; i<2; ++i) if (c->pad[i]) SDL_CloseGamepad(c->pad[i]);
    memset(c,0,sizeof *c);
}

static unsigned key_mask(SDL_Scancode key, int wasd, unsigned *player) {
    *player=0;
    switch (key) {
        case SDL_SCANCODE_UP: return EHR_UP;
        case SDL_SCANCODE_DOWN: return EHR_DOWN;
        case SDL_SCANCODE_LEFT: return EHR_LEFT;
        case SDL_SCANCODE_RIGHT: return EHR_RIGHT;
        case SDL_SCANCODE_A: return wasd ? EHR_LEFT : EHR_HIGH;
        case SDL_SCANCODE_S: return wasd ? EHR_DOWN : EHR_HIGH;
        case SDL_SCANCODE_W: return wasd ? EHR_UP : 0;
        case SDL_SCANCODE_D: return wasd ? EHR_RIGHT : 0;
        case SDL_SCANCODE_V: case SDL_SCANCODE_C: return wasd ? EHR_HIGH : 0;
        case SDL_SCANCODE_SPACE: case SDL_SCANCODE_Z: return EHR_LOW;
        case SDL_SCANCODE_E: return wasd ? EHR_LOW : EHR_GUARD;
        case SDL_SCANCODE_R: case SDL_SCANCODE_3: case SDL_SCANCODE_LCTRL: return EHR_GUARD;
        case SDL_SCANCODE_Q: case SDL_SCANCODE_1: case SDL_SCANCODE_LSHIFT: return EHR_LEAP;
        case SDL_SCANCODE_F: return EHR_THROW_INPUT;
        case SDL_SCANCODE_X: return EHR_POWER;
        default: break;
    }
    *player=1;
    switch (key) {
        case SDL_SCANCODE_I: return EHR_UP;
        case SDL_SCANCODE_K: return EHR_DOWN;
        case SDL_SCANCODE_J: return EHR_LEFT;
        case SDL_SCANCODE_L: return EHR_RIGHT;
        case SDL_SCANCODE_U: case SDL_SCANCODE_O: case SDL_SCANCODE_KP_1: return EHR_HIGH;
        case SDL_SCANCODE_N: case SDL_SCANCODE_KP_2: return EHR_LOW;
        case SDL_SCANCODE_P: case SDL_SCANCODE_9: case SDL_SCANCODE_KP_3: return EHR_GUARD;
        case SDL_SCANCODE_Y: case SDL_SCANCODE_7: case SDL_SCANCODE_KP_5: return EHR_LEAP;
        case SDL_SCANCODE_H: case SDL_SCANCODE_KP_4: return EHR_THROW_INPUT;
        case SDL_SCANCODE_M: case SDL_SCANCODE_KP_6: return EHR_POWER;
        default: return 0;
    }
}

static unsigned pad_mask(SDL_GamepadButton b) {
    switch (b) {
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return EHR_LEFT;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return EHR_RIGHT;
        case SDL_GAMEPAD_BUTTON_DPAD_UP: return EHR_UP;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return EHR_DOWN;
        case SDL_GAMEPAD_BUTTON_NORTH: case SDL_GAMEPAD_BUTTON_WEST: return EHR_HIGH;
        case SDL_GAMEPAD_BUTTON_SOUTH: return EHR_LOW;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return EHR_GUARD;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return EHR_LEAP;
        case SDL_GAMEPAD_BUTTON_EAST: return EHR_THROW_INPUT;
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return EHR_POWER;
        default: return 0;
    }
}

static unsigned stick(SDL_Gamepad *p) {
    int x=SDL_GetGamepadAxis(p,SDL_GAMEPAD_AXIS_LEFTX);
    int y=SDL_GetGamepadAxis(p,SDL_GAMEPAD_AXIS_LEFTY);
    return (x>14000 ? EHR_RIGHT : x< -14000 ? EHR_LEFT : 0) |
           (y>14000 ? EHR_DOWN : y< -14000 ? EHR_UP : 0);
}

/* Let the duel apply the US input cutoff. Sampling only while the
 * HUD clock runs would turn a held attack into a new press. */
static int in_fight(const match *g) {
    return g->screen==READY || g->screen==PLAYING || g->screen==FINISHED;
}

void control_sample(controls *c, const match *g, unsigned buttons[2]) {
    buttons[0]=buttons[1]=0;
    if (!c->focused || !in_fight(g)) {
        c->tap[0]=c->tap[1]=0;
        return;
    }
    for (unsigned i=0; i<2; ++i) {
        buttons[i]|=c->tap[i];
        c->tap[i]=0;
        SDL_Gamepad *p=c->pad[i];
        if (!p) continue;
        unsigned m=stick(p);
        if (SDL_GetGamepadAxis(p,SDL_GAMEPAD_AXIS_LEFT_TRIGGER)>12000) m|=EHR_LEAP;
        if (SDL_GetGamepadAxis(p,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>12000) m|=EHR_GUARD;
        for (int b=0; b<SDL_GAMEPAD_BUTTON_COUNT; ++b)
            if (SDL_GetGamepadButton(p,(SDL_GamepadButton)b)) m|=pad_mask((SDL_GamepadButton)b);
        buttons[port(g,i)]|=m;
    }
    for (int k=0;k<SDL_SCANCODE_COUNT;++k) if (c->keys[k]) {
        unsigned player;
        unsigned m=key_mask((SDL_Scancode)k,g->options.wasd,&player);
        buttons[player]|=m;
    }
}

void control_feedback(controls *c, const match *g) {
    if (!c->focused || g->options.frames || g->options.mode==DEMO ||
        (g->screen!=PLAYING && g->screen!=FINISHED)) return;
    for (unsigned i=0; i<2; ++i) {
        unsigned j=port(g,i);
        if (!c->pad[i] || (j && g->options.mode==SOLO)) continue;
        ehr_event hit=g->duel.event[1-j];
        if (hit==EHR_HIT || hit==EHR_KO) SDL_RumbleGamepad(c->pad[i],29000,46000,hit==EHR_KO ? 240 : 74);
        else if (hit==EHR_DEFLECT) SDL_RumbleGamepad(c->pad[i],6000,15000,44);
    }
}

static int navigate(match *g, unsigned dir) {
    if (dir&EHR_UP) return match_key(g,PREV);
    if (dir&EHR_DOWN) return match_key(g,NEXT);
    if (dir&EHR_RIGHT) return match_key(g,MORE);
    if (dir&EHR_LEFT) return match_key(g,LESS);
    return 1;
}

static int keyboard(controls *c, video *v, match *g, SDL_Scancode k) {
    if (k==SDL_SCANCODE_ESCAPE) return match_key(g,BACK);
    if (k==SDL_SCANCODE_RETURN || k==SDL_SCANCODE_KP_ENTER) return match_key(g,ACCEPT);
    if (k==SDL_SCANCODE_F1) return match_key(g,CONTROLS);
    if (k==SDL_SCANCODE_F2) g->options.enhanced=!g->options.enhanced;
    if (k==SDL_SCANCODE_F3) g->options.audio=!g->options.audio;
    if (k==SDL_SCANCODE_F4) g->options.wasd=!g->options.wasd;
    if (k==SDL_SCANCODE_F11 && v->window)
        SDL_SetWindowFullscreen(v->window,!(SDL_GetWindowFlags(v->window)&SDL_WINDOW_FULLSCREEN));
    if (g->screen==PAUSE && k==SDL_SCANCODE_M) return match_key(g,HOME_SCREEN);
    if (g->screen==PAUSE && k==SDL_SCANCODE_R) return match_key(g,RESTART);
    unsigned player;
    unsigned m=key_mask(k,g->options.wasd,&player);
    if (g->screen==SETUP && !player) return navigate(g,m);
    if (in_fight(g)) c->tap[player]|=m;
    return 1;
}

static int button(controls *c, match *g, unsigned slot, SDL_GamepadButton b) {
    if (b==SDL_GAMEPAD_BUTTON_START)
        return match_key(g,in_fight(g) ? BACK : ACCEPT);
    if (b==SDL_GAMEPAD_BUTTON_BACK) return match_key(g,CONTROLS);
    if (g->screen==PAUSE && b==SDL_GAMEPAD_BUTTON_EAST) return match_key(g,HOME_SCREEN);
    if (g->screen==PAUSE && b==SDL_GAMEPAD_BUTTON_NORTH) return match_key(g,RESTART);
    if (in_fight(g)) c->tap[port(g,slot)]|=pad_mask(b);
    else if (b==SDL_GAMEPAD_BUTTON_SOUTH) return match_key(g,ACCEPT);
    else if (b==SDL_GAMEPAD_BUTTON_EAST) return match_key(g,BACK);
    else if (g->screen==SETUP) return navigate(g,pad_mask(b));
    return 1;
}

static int pause_play(controls *c, match *g) {
    memset(c->keys,0,sizeof c->keys);
    c->tap[0]=c->tap[1]=0;
    if (in_fight(g)) return match_key(g,BACK);
    return 1;
}

static int pointer(video *v, match *g, float x, float y, int click) {
    if (!video_pointer(v,&x,&y)) return 1;
    if (click && g->screen==HELP) return match_key(g,ACCEPT);
    if (click && g->screen==RESULT && y>=150 && y<=220) return match_key(g,x<640 ? ACCEPT : BACK);
    if (click && g->screen==PAUSE && y>=370 && y<=451) {
        if (y>=409) return match_key(g,HOME_SCREEN);
        return match_key(g,x<557 ? ACCEPT : x<720 ? RESTART : CONTROLS);
    }
    if (g->screen!=SETUP) return 1;
    if (click && y>=662 && x>640 && x<900) return match_key(g,CONTROLS);
    if (x<445 || x>835 || y<247 || y>612) return 1;
    unsigned n=(unsigned)(y-247)/42;
    g->selection=n>=BEGIN ? BEGIN : n;
    if (click && (n==ONE || n==TWO) && x>=631 && x<806) return match_key(g,ACCEPT);
    return !click || match_key(g,n>=BEGIN ? ACCEPT : x<718 ? LESS : MORE);
}

int control_event(controls *c, video *v, match *g, const SDL_Event *e) {
    switch (e->type) {
        case SDL_EVENT_QUIT: case SDL_EVENT_WINDOW_CLOSE_REQUESTED: g->quit=1; break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            c->focused=false;
            if (!g->options.frames) return pause_play(c,g);
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: c->focused=true; break;
        case SDL_EVENT_GAMEPAD_ADDED: control_scan(c,g); break;
        case SDL_EVENT_GAMEPAD_REMOVED:
            for (unsigned j=0;j<2;++j) {
                if (!c->pad[j] || SDL_GetGamepadID(c->pad[j])!=e->gdevice.which) continue;
                SDL_CloseGamepad(c->pad[j]);
                c->pad[j]=NULL;
                c->menu=0;
                if (g->options.mode!=DEMO && (g->options.mode==LOCAL || !j)) pause_play(c,g);
            }
            control_scan(c,g);
            break;
        case SDL_EVENT_KEY_UP: case SDL_EVENT_KEY_DOWN:
            if (!c->focused || (unsigned)e->key.scancode>=SDL_SCANCODE_COUNT || e->key.repeat) break;
            c->keys[e->key.scancode]=e->key.down;
            if (e->key.down) return keyboard(c,v,g,e->key.scancode);
            break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
            if (!c->focused) break;
            for (unsigned j=0; j<2; ++j)
                if (c->pad[j] && SDL_GetGamepadID(c->pad[j])==e->gbutton.which)
                    return button(c,g,j,(SDL_GamepadButton)e->gbutton.button);
            break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
            if (!c->focused || g->screen!=SETUP) break;
            for (unsigned j=0; j<2; ++j) {
                if (!c->pad[j] || SDL_GetGamepadID(c->pad[j])!=e->gaxis.which) continue;
                unsigned current=stick(c->pad[j]), old=c->menu;
                c->menu=current;
                if (!old) return navigate(g,current);
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if (c->focused) return pointer(v,g,e->motion.x,e->motion.y,0);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (c->focused && e->button.button==SDL_BUTTON_LEFT)
                return pointer(v,g,e->button.x,e->button.y,1);
            break;
    }
    return 1;
}
