/* SDL is confined to input, the clock and presentation of finished frames.
 * Copyright 2026 Andrei Kiralv. See docs/native-fighter.md and NOTICE. */
#include "viewer.h"
#include "overlay.h"
#include <SDL3/SDL.h>
#include <math.h>

typedef struct controls {
    SDL_Gamepad *pad;
    SDL_Window *window;
    SDL_Renderer *renderer;
    int quit, speed_direction, scrub, drag;
    unsigned width, height;
} controls;

static viewer_action key_action(SDL_Scancode key) {
    switch (key) {
    case SDL_SCANCODE_SPACE: return ACT_PAUSE;
    case SDL_SCANCODE_LEFT: return ACT_PREV;
    case SDL_SCANCODE_RIGHT: return ACT_NEXT;
    case SDL_SCANCODE_PAGEUP: return ACT_PREV10;
    case SDL_SCANCODE_PAGEDOWN: return ACT_NEXT10;
    case SDL_SCANCODE_HOME: return ACT_START;
    case SDL_SCANCODE_COMMA: return ACT_BACK;
    case SDL_SCANCODE_PERIOD: return ACT_FORWARD;
    case SDL_SCANCODE_0: return ACT_IDLE;
    case SDL_SCANCODE_1: return ACT_PUNCH;
    case SDL_SCANCODE_4: return ACT_KICK;
    case SDL_SCANCODE_V: return ACT_BIND;
    case SDL_SCANCODE_T: return ACT_SEQUENCE;
    case SDL_SCANCODE_B: return ACT_BANK;
    case SDL_SCANCODE_C: return ACT_COSTUME;
    case SDL_SCANCODE_J: return ACT_BONES;
    case SDL_SCANCODE_H: return ACT_HUD;
    case SDL_SCANCODE_F1: return ACT_HELP;
    case SDL_SCANCODE_O: return ACT_ORBIT;
    case SDL_SCANCODE_R: return ACT_RESET;
    case SDL_SCANCODE_KP_MINUS: case SDL_SCANCODE_MINUS: return ACT_SLOWER;
    case SDL_SCANCODE_KP_PLUS: case SDL_SCANCODE_EQUALS: return ACT_FASTER;
    default: return ACT_NONE;
    }
}

static viewer_action button_action(Uint8 button) {
    switch (button) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return ACT_PAUSE;
    case SDL_GAMEPAD_BUTTON_EAST: return ACT_HUD;
    case SDL_GAMEPAD_BUTTON_WEST: return ACT_BONES;
    case SDL_GAMEPAD_BUTTON_NORTH: return ACT_COSTUME;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return ACT_PREV;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return ACT_NEXT;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return ACT_SEQUENCE;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return ACT_BIND;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return ACT_BACK;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return ACT_FORWARD;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return ACT_RESET;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return ACT_ORBIT;
    case SDL_GAMEPAD_BUTTON_START: return ACT_HELP;
    case SDL_GAMEPAD_BUTTON_BACK: return ACT_BANK;
    default: return ACT_NONE;
    }
}

static SDL_Gamepad *available(void) {
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    SDL_Gamepad *pad = NULL;
    for (int i = 0; ids && i < count && !pad; ++i) pad = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
    return pad;
}

static void point(controls *c, viewer *v, float x, float y, int down) {
    float u, p;
    if (v->help || !SDL_RenderCoordinatesFromWindow(c->renderer, x, y, &u, &p)) return;
    float margin = (float)(c->width/27), bar = (float)(c->height - c->height/12);
    if (down) {
        c->scrub = !v->binding && v->hud && fabsf(p - bar) < c->height*.026f &&
                   u >= margin && u <= c->width - margin;
        c->drag = !c->scrub;
    }
    if (c->scrub) {
        float fraction = (u - margin)/(c->width - 2*margin);
        v->paused = 1;
        v->fraction = 0;
        v->tick = (unsigned)lroundf(fmaxf(0, fminf(1, fraction))*(viewer_length(v) - 1));
    }
}

static int event(controls *c, viewer *v, SDL_Event e) {
    viewer_action action = ACT_NONE;
    switch (e.type) {
    case SDL_EVENT_QUIT: case SDL_EVENT_WINDOW_CLOSE_REQUESTED: c->quit = 1; break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: c->scrub = c->drag = 0; break;
    case SDL_EVENT_GAMEPAD_ADDED:
        if (!c->pad) c->pad = SDL_OpenGamepad(e.gdevice.which);
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (c->pad && e.gdevice.which == SDL_GetGamepadID(c->pad)) {
            SDL_CloseGamepad(c->pad);
            c->pad = available();
            c->speed_direction = 0;
            v->pad = 0;
        }
        break;
    case SDL_EVENT_KEY_DOWN:
        v->pad = 0;
        action = key_action(e.key.scancode);
        if (e.key.repeat && action != ACT_PREV && action != ACT_NEXT &&
            action != ACT_BACK && action != ACT_FORWARD) return 1;
        if (e.key.scancode == SDL_SCANCODE_ESCAPE) {
            if (v->help) action = ACT_HELP;
            else c->quit = 1;
        }
        if (e.key.scancode == SDL_SCANCODE_F11)
            SDL_SetWindowFullscreen(c->window, !(SDL_GetWindowFlags(c->window) & SDL_WINDOW_FULLSCREEN));
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (c->pad && SDL_GetGamepadID(c->pad) == e.gbutton.which) {
            v->pad = 1;
            action = button_action(e.gbutton.button);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e.button.button == SDL_BUTTON_LEFT) {
            v->pad = 0;
            point(c, v, e.button.x, e.button.y, 1);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e.button.button == SDL_BUTTON_LEFT) c->scrub = c->drag = 0;
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (c->scrub) point(c, v, e.motion.x, e.motion.y, 0);
        else if (!v->help && c->drag) viewer_move(v, -e.motion.xrel*.34f, e.motion.yrel*.23f, 1);
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        if (!v->help) viewer_move(v, 0, 0, powf(1.1f, e.wheel.y*(e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1)));
        break;
    }
    return viewer_act(v, action);
}

static float axis(SDL_Gamepad *pad, SDL_GamepadAxis id) {
    if (!pad) return 0;
    float value = SDL_GetGamepadAxis(pad, id)/32768.f;
    return copysignf(fmaxf(0, fabsf(value) - .18f)/.82f, value);
}

static int held(controls *c, viewer *v, float dt) {
    if (v->help) return 1;
    const bool *keys = SDL_GetKeyboardState(NULL);
    float u = axis(c->pad, SDL_GAMEPAD_AXIS_LEFTX);
    float t = -axis(c->pad, SDL_GAMEPAD_AXIS_LEFTY);
    float z = axis(c->pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) - axis(c->pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    float speed = -axis(c->pad, SDL_GAMEPAD_AXIS_RIGHTY);
    if (u || t || z || speed) v->pad = 1;
    u += keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A];
    t += keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S];
    z += keys[SDL_SCANCODE_UP] - keys[SDL_SCANCODE_DOWN];
    if (u || t || z) viewer_move(v, u*dt*95, t*dt*52, expf(z*dt));
    int dir = speed > .62f ? 1 : speed < -.62f ? -1 : 0;
    if (fabsf(speed) < .3f) c->speed_direction = 0;
    if (dir && dir != c->speed_direction) {
        c->speed_direction = dir;
        return viewer_act(v, dir > 0 ? ACT_FASTER : ACT_SLOWER);
    }
    return 1;
}

int viewer_window(viewer *v, const options *op) {
    controls c = {.width = op->width, .height = op->width*9/16};
    scene s = {0};
    SDL_Texture *texture = NULL;
    int ok = 0;
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) goto done;
    if (!scene_create(&s, c.width, c.height, op->scale)) goto done;
    if (!SDL_CreateWindowAndRenderer("OpenEhrgeiz  /  Native Fighter", (int)c.width, (int)c.height,
                                     SDL_WINDOW_RESIZABLE, &c.window, &c.renderer)) goto done;
    if (!SDL_SetRenderLogicalPresentation(c.renderer, (int)c.width, (int)c.height,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX)) goto done;
    texture = SDL_CreateTexture(c.renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                                (int)c.width, (int)c.height);
    if (!texture) goto done;
    c.pad = available();
    Uint64 previous = SDL_GetTicksNS();
    for (unsigned frame = 0; !c.quit && (!op->frames || frame < op->frames); ++frame) {
        Uint64 start = SDL_GetTicksNS();
        double delta = fmin(.125, (start - previous)/1e9);
        previous = start;
        viewer_advance(v, delta);
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (!event(&c, v, e)) goto done;
        if (c.quit) break;
        if ((SDL_GetWindowFlags(c.window) & SDL_WINDOW_INPUT_FOCUS) && !held(&c, v, (float)delta)) goto done;
        if (!scene_draw(&s, v)) goto done;
        if (!SDL_UpdateTexture(texture, NULL, s.pixels, (int)c.width*4) || !SDL_RenderClear(c.renderer) ||
            !SDL_RenderTexture(c.renderer, texture, NULL, NULL) || !SDL_RenderPresent(c.renderer)) goto done;
        Uint64 elapsed = SDL_GetTicksNS() - start;
        if (elapsed < 16666667) SDL_DelayPrecise(16666667 - elapsed);
    }
    ok = 1;
done:
    if (!ok) fprintf(stderr, "Cannot present the fighter. %s\n", SDL_GetError());
    if (c.pad) SDL_CloseGamepad(c.pad);
    if (texture) SDL_DestroyTexture(texture);
    if (c.renderer) SDL_DestroyRenderer(c.renderer);
    if (c.window) SDL_DestroyWindow(c.window);
    SDL_Quit();
    scene_free(&s);
    return ok;
}

/* SDL can call the picker callback on a different thread. Transfer only an
 * owned copy of the path and open the disc on the window thread. */
static void SDLCALL chosen(void *opaque, const char *const *files, int filter) {
    (void)filter;
    SDL_Event e = {0};
    e.type = (Uint32)(uintptr_t)opaque;
    e.user.code = !files;
    if (files && files[0]) e.user.data1 = SDL_strdup(files[0]);
    if (!SDL_PushEvent(&e)) SDL_free(e.user.data1);
}

static int over_button(SDL_Renderer *r, float x, float y) {
    float u, v;
    return SDL_RenderCoordinatesFromWindow(r, x, y, &u, &v) &&
           u >= 312 && u < 648 && v >= 306 && v < 364;
}

int viewer_choose(viewer_disc **result, char **picked_path) {
    static const SDL_DialogFileFilter filters[] = {{"US disc image", "bin;cue;iso"}, {"All files", "*"}};
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *texture = NULL;
    SDL_Gamepad *pad = NULL;
    uint32_t *pixels = SDL_malloc(START_WIDTH*START_HEIGHT*sizeof *pixels);
    const char *error = NULL;
    int ok = 0, pending = 0, hover = 0, redraw = 1;
    *result = NULL;
    if (!pixels || !SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) goto done;
    Uint32 picked = SDL_RegisterEvents(1);
    const char *title = picked_path ? "OpenEhrgeiz  /  Native Versus" : "OpenEhrgeiz  /  Native Fighter";
    if (!picked || !SDL_CreateWindowAndRenderer(title, START_WIDTH,
                                                 START_HEIGHT, SDL_WINDOW_RESIZABLE, &window, &renderer))
        goto done;
    if (!SDL_SetRenderLogicalPresentation(renderer, START_WIDTH, START_HEIGHT,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX)) goto done;
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC,
                                START_WIDTH, START_HEIGHT);
    if (!texture) goto done;
    pad = available();
    while (!*result) {
        if (redraw) {
            start_screen(pixels, error, hover, picked_path != NULL);
            if (!SDL_UpdateTexture(texture, NULL, pixels, START_WIDTH*4) || !SDL_RenderClear(renderer) ||
                !SDL_RenderTexture(renderer, texture, NULL, NULL) || !SDL_RenderPresent(renderer)) goto done;
            redraw = 0;
        }
        SDL_Event e;
        if (!SDL_WaitEvent(&e)) goto done;
        if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
            (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE)) break;
        if (e.type == SDL_EVENT_WINDOW_EXPOSED || e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED)
            redraw = 1;
        if (e.type == SDL_EVENT_GAMEPAD_ADDED && !pad) pad = available();
        if (e.type == SDL_EVENT_GAMEPAD_REMOVED && pad && e.gdevice.which == SDL_GetGamepadID(pad)) {
            SDL_CloseGamepad(pad);
            pad = available();
        }
        if (e.type == SDL_EVENT_MOUSE_MOTION) {
            int on = over_button(renderer, e.motion.x, e.motion.y);
            if (hover != on) redraw = 1;
            hover = on;
        }
        if (e.type == picked || (!pending && e.type == SDL_EVENT_DROP_FILE)) {
            const char *path = e.type == picked ? e.user.data1 : e.drop.data;
            pending = 0;
            if (path) {
                *result = viewer_open_image(path);
                if (*result && picked_path) *picked_path = SDL_strdup(path);
                if (!*result) error = "CANNOT READ SLUS-00809. CHECK YOUR BIN, CUE OR ISO.";
            } else if (e.type == picked && e.user.code) {
                error = "NO FILE PICKER. DROP A DISC IMAGE ON THIS WINDOW.";
            }
            if (e.type == picked) SDL_free(e.user.data1);
            redraw = 1;
        }
        if (!pending && ((e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat &&
                          (e.key.scancode == SDL_SCANCODE_RETURN || e.key.scancode == SDL_SCANCODE_SPACE)) ||
                         (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT &&
                          over_button(renderer, e.button.x, e.button.y)) ||
                         (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_SOUTH))) {
            pending = 1;
            SDL_ShowOpenFileDialog(chosen, (void *)(uintptr_t)picked, window, filters, 2, NULL, false);
        }
    }
    ok = 1;
done:
    if (!ok) fprintf(stderr, "Cannot open the native disc selector. %s\n", SDL_GetError());
    if (pad) SDL_CloseGamepad(pad);
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_free(pixels);
    SDL_Quit();
    return ok;
}
