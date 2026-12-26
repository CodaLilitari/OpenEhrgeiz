/* Input regression test. No game data, display or physical pads needed.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "versus/controls.h"
#include "versus/sound.h"
#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(test) do { if (!(test)) { \
    fprintf(stderr,"Line %d: %s. SDL %s\n",__LINE__,#test,SDL_GetError()); \
    exit(1); } } while (0)

static match g;
static controls c;
static video v;

static void key(SDL_Scancode k, bool down) {
    SDL_Event e={0};
    e.type=down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.down=down;
    e.key.scancode=k;
    REQUIRE(control_event(&c,&v,&g,&e));
}

static SDL_JoystickID attach(void) {
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type=SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes=SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons=SDL_GAMEPAD_BUTTON_COUNT;
    desc.name="OpenEhrgeiz test pad";
    SDL_JoystickID id=SDL_AttachVirtualJoystick(&desc);
    REQUIRE(id && SDL_IsGamepad(id));
    return id;
}

static void pump(void) {
    SDL_UpdateJoysticks();
    SDL_Event e;
    while (SDL_PollEvent(&e)) REQUIRE(control_event(&c,&v,&g,&e));
}

static void check(unsigned a, unsigned b) {
    unsigned m[2];
    control_sample(&c,&g,m);
    if (m[0]!=a || m[1]!=b) fprintf(stderr,"got %u %u, expected %u %u\n",m[0],m[1],a,b);
    REQUIRE(m[0]==a && m[1]==b);
}

int main(void) {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER,"dummy");
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER,"dummy");
    REQUIRE(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMEPAD));
    c.focused=true;
    g.options.mode=LOCAL;
    g.screen=PLAYING;
    key(SDL_SCANCODE_RIGHT,true);
    key(SDL_SCANCODE_U,true);
    key(SDL_SCANCODE_U,false);
    check(EHR_RIGHT,EHR_HIGH);
    check(EHR_RIGHT,0);
    key(SDL_SCANCODE_RIGHT,false);
    key(SDL_SCANCODE_F4,true);
    key(SDL_SCANCODE_W,true);
    key(SDL_SCANCODE_E,true);
    key(SDL_SCANCODE_P,true);
    check(EHR_UP|EHR_LOW,EHR_GUARD);
    SDL_Event lost={.type=SDL_EVENT_WINDOW_FOCUS_LOST};
    REQUIRE(control_event(&c,&v,&g,&lost));
    REQUIRE(g.screen==PAUSE && !c.focused);
    check(0,0);
    c.focused=true;
    key(SDL_SCANCODE_ESCAPE,true);
    REQUIRE(g.screen==PLAYING);
    check(0,0);
    key(SDL_SCANCODE_F1,true);
    REQUIRE(g.screen==HELP);
    key(SDL_SCANCODE_RETURN,true);
    REQUIRE(g.screen==PLAYING);

    int n=0;
    SDL_JoystickID *pads=SDL_GetGamepads(&n);
    SDL_free(pads);
    if (n) {
        SDL_Quit();
        puts("Disconnect physical gamepads for the two virtual slots.");
        return 77;
    }
    SDL_JoystickID first=attach(), second=attach();
    pump();
    REQUIRE(g.pads==2 && SDL_GetGamepadID(c.pad[0])==first && SDL_GetGamepadID(c.pad[1])==second);
    SDL_Joystick *one=SDL_GetGamepadJoystick(c.pad[0]), *two=SDL_GetGamepadJoystick(c.pad[1]);
    REQUIRE(SDL_SetJoystickVirtualAxis(one,SDL_GAMEPAD_AXIS_LEFTX,30000));
    REQUIRE(SDL_SetJoystickVirtualButton(two,SDL_GAMEPAD_BUTTON_SOUTH,true));
    pump();
    check(EHR_RIGHT,EHR_LOW);
    g.options.single_pad=1;
    check(EHR_LOW,EHR_RIGHT);
    g.options.single_pad=0;
    REQUIRE(SDL_SetJoystickVirtualAxis(one,SDL_GAMEPAD_AXIS_LEFTX,3500));
    REQUIRE(SDL_SetJoystickVirtualAxis(one,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,32767));
    REQUIRE(SDL_SetJoystickVirtualButton(two,SDL_GAMEPAD_BUTTON_SOUTH,false));
    REQUIRE(SDL_SetJoystickVirtualButton(two,SDL_GAMEPAD_BUTTON_DPAD_UP,true));
    pump();
    check(EHR_LEAP,EHR_UP);
    REQUIRE(SDL_DetachVirtualJoystick(first));
    pump();
    REQUIRE(g.pads==1 && !c.pad[0] && SDL_GetGamepadID(c.pad[1])==second && g.screen==PAUSE);
    SDL_JoystickID third=attach();
    pump();
    REQUIRE(c.pad[0] && SDL_GetGamepadID(c.pad[0])==third && SDL_GetGamepadID(c.pad[1])==second);
    REQUIRE(SDL_SetJoystickVirtualButton(two,SDL_GAMEPAD_BUTTON_START,true));
    pump();
    REQUIRE(g.screen==PLAYING);
    check(0,EHR_UP);
    control_end(&c);
    REQUIRE(SDL_DetachVirtualJoystick(third) && SDL_DetachVirtualJoystick(second));

    sound s={0};
    sound_begin(&s);
    REQUIRE(s.output);
    sound_cue(&s,EHR_HIT);
    sound_fill(&s,1);
    REQUIRE(s.voice[0].age>0 && s.enabled);
    sound_fill(&s,0);
    REQUIRE(!s.enabled && !s.voice[0].length);
    sound_end(&s);
    SDL_Quit();
    puts("Both layouts, held keys, tap, focus, pause, two controllers, swap, dead zone, "
         "trigger, D-pad, disconnect, port retention, reconnect and sound passed.");
    return 0;
}
