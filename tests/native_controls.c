/* Input regression test. No display or physical pads needed. The optional
 * EHR_FIGHTER_DISC exercise also drives the real selector into a fight.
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

static void tap(SDL_Scancode k) {
    key(k,true);
    key(k,false);
}

static void press(SDL_Joystick *pad, SDL_GamepadButton b) {
    REQUIRE(SDL_SetJoystickVirtualButton(pad,b,true));
    pump();
    REQUIRE(SDL_SetJoystickVirtualButton(pad,b,false));
    pump();
}

/* Start the fighters on separate levels using only ordinary inputs.
 * Hand P2 to the sparring CPU and wait for a return to the same floor
 * and a successful attack. Test the two lower walkways in both directions. */
static void crossing(const viewer_disc *disc, unsigned stage, unsigned runner) {
    match_options options={.record={204,144},.mode=LOCAL,.wins=1,.quick=1,.stage=stage,.seed=71};
    REQUIRE(match_init(&g,disc,&options));
    int climb=stage==EHR_COMPUTER || stage==EHR_ROOF;
    unsigned route=climb ? EHR_UP : EHR_LEFT|EHR_DOWN;
    unsigned start=stage==EHR_COMPUTER ? 18 : 27;
    if (stage==EHR_COMPUTER) route |= EHR_LEFT;
    for (unsigned t=0; t<70+(climb ? 135u : 120u); ++t) {
        unsigned pad=t<70 ? 0 : route;
        if (climb && t>=70+start && t<70+start+14) pad |= EHR_LEAP;
        REQUIRE(match_tick(&g,runner ? 0 : pad,runner ? pad : 0));
    }
    int level=g.duel.player[0].ground;
    REQUIRE(level!=g.duel.player[1].ground);
    REQUIRE(climb ? level>0 : g.duel.player[runner].ground<0);
    g.options.mode=SOLO;
    unsigned t=0;
    while (t++<500 && !g.stats[1].hits) REQUIRE(match_tick(&g,0,0));
    REQUIRE(g.stats[1].hits && g.duel.player[1].ground==level);
    match_release(&g);
}

static void approach(SDL_Joystick *pad, unsigned t) {
    if (t==1500 || t==1510) key(SDL_SCANCODE_RIGHT,t==1500);
    if (t==1500 || t==1508)
        REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_DPAD_LEFT,t==1500));
}

/* Replay claspgrip-11 from the keyboard and clasplow-8 from a
 * virtual controller. The throw choice lasts only one sampled tick.
 * Use the real event path, including the Grab shortcut and its release. */
static void front_throw(const viewer_disc *disc, SDL_Joystick *pad, unsigned lead) {
    match_options options={.record={lead ? 138 : 186,lead ? 168 : 126},
                           .mode=LOCAL,.single_pad=1,.wins=1,.quick=1};
    REQUIRE(match_init(&g,disc,&options));
    control_scan(&c,&g);
    REQUIRE(g.pads==1);
    unsigned hit=lead ? 1657 : 1671;
    for (unsigned t=lead ? 1414 : 1400; t<hit; ++t) {
        approach(pad,t);
        if (!lead && (t==1560 || t==1622)) key(SDL_SCANCODE_F,t==1560);
        if (lead && (t==1560 || t==1565))
            REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_EAST,t==1560));
        if (lead && (t==1601 || t==1607))
            REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_SOUTH,t==1601));
        pump();
        unsigned held[2];
        control_sample(&c,&g,held);
        if (t==1601) {
            REQUIRE(held[lead]==(lead ? EHR_LOW : EHR_THROW_INPUT));
            REQUIRE(ehr_duel_throw(&g.duel,held[lead])==(lead ? 0x5fb9u : 0x65cdu));
        }
        REQUIRE(g.duel.player[1-lead].life==184);
        REQUIRE(match_tick(&g,held[0],held[1]));
        if (t==1601) REQUIRE(g.duel.player[lead].action.id==(lead ? 0x5fb9u : 0x65cdu));
    }
    REQUIRE(g.duel.player[1-lead].life==144);
    match_release(&g);
}

/* Tifa guards on the keyboard. Han presses Grab on the pad.
 * One tick on Guard can decide which grab starts and whether it connects. */
static void guard_throw(const viewer_disc *disc, SDL_Joystick *pad,
                        unsigned start, unsigned end, unsigned grab, unsigned hp) {
    match_options options={.record={186,126},.mode=LOCAL,.single_pad=1,.wins=1,.quick=1};
    REQUIRE(match_init(&g,disc,&options));
    control_scan(&c,&g);
    REQUIRE(g.pads==1);
    for (unsigned t=1400; t<1690; ++t) {
        approach(pad,t);
        if (t==start || t==end) key(SDL_SCANCODE_3,t==start);
        if (t==1560 || t==1565)
            REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_EAST,t==1560));
        pump();
        unsigned held[2];
        control_sample(&c,&g,held);
        if (t==1560) REQUIRE(held[1]==EHR_THROW_INPUT);
        if (t>=start && t<end) REQUIRE(held[0]==EHR_GUARD);
        REQUIRE(match_tick(&g,held[0],held[1]));
        /* The last pose of the stop still selects the far guard. */
        if (t==start && start==1530) REQUIRE(g.duel.player[0].action.id==0x659b);
        if (t==start && start==1531) REQUIRE(g.duel.player[0].action.id==0x659d);
        if (t==1560) REQUIRE(g.duel.player[1].action.id==grab);
    }
    REQUIRE(g.duel.player[0].life==hp && g.duel.player[1].life==184);
    match_release(&g);
}

/* Tifa grabs on the keyboard. Han tries a High or Low on the pad. */
static void counter_throw(const viewer_disc *disc, SDL_Joystick *pad,
                          SDL_GamepadButton button, unsigned start, unsigned impact) {
    match_options options={.record={186,126},.mode=LOCAL,.single_pad=1,.wins=1,.quick=1};
    REQUIRE(match_init(&g,disc,&options));
    control_scan(&c,&g);
    unsigned response=button==SDL_GAMEPAD_BUTTON_SOUTH ? EHR_LOW : EHR_HIGH;
    for (unsigned t=1400; t<impact; ++t) {
        approach(pad,t);
        if (t==1560 || t==1565) key(SDL_SCANCODE_F,t==1560);
        if (t==start || t==start+5)
            REQUIRE(SDL_SetJoystickVirtualButton(pad,button,t==start));
        pump();
        unsigned held[2];
        control_sample(&c,&g,held);
        if (t==1560) REQUIRE(held[0]==EHR_THROW_INPUT);
        if (t==start) REQUIRE(held[1]==response);
        REQUIRE(g.duel.player[0].life==184 && g.duel.player[1].life==184);
        REQUIRE(match_tick(&g,held[0],held[1]));
    }
    if (impact==1686) {
        REQUIRE(g.duel.player[0].life==184 && g.duel.player[1].life==144);
    } else {
        REQUIRE(g.duel.player[0].life==(response==EHR_LOW ? 173 : 174));
        REQUIRE(g.duel.player[1].life==184);
    }
    match_release(&g);
}

static void selector(const char *path) {
    viewer_disc *disc=viewer_open_image(path);
    match_options options={.record={204,204},.mode=LOCAL,.single_pad=1,.wins=1};
    REQUIRE(disc && match_init(&g,disc,&options));
    c.focused=true;
    SDL_JoystickID id=attach();
    pump();
    REQUIRE(g.pads==1 && SDL_GetGamepadID(c.pad[0])==id);
    SDL_Joystick *pad=SDL_GetGamepadJoystick(c.pad[0]);

    /* Start on Koji and wrap back to him. Use the keyboard on the
     * first row and the single controller assigned to P2 on the second. */
    tap(SDL_SCANCODE_DOWN);
    tap(SDL_SCANCODE_DOWN);
    for (unsigned side=0; side<2; ++side) {
        if (side) press(pad,SDL_GAMEPAD_BUTTON_DPAD_DOWN);
        REQUIRE(g.selection==ONE+side);
        for (unsigned i=1; i<=44; ++i) {
            const ehr_outfit *next=ehr_outfit_at(i%44);
            REQUIRE(next);
            if (side) press(pad,next->variant ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
            else tap(next->variant ? SDL_SCANCODE_RETURN : SDL_SCANCODE_RIGHT);
            REQUIRE(g.screen==SETUP && g.options.record[side]==next->record);
            REQUIRE(g.duel.player[side].costume->mesh.record==next->record);
            REQUIRE(match_tick(&g,0,0));
        }
    }
    /* The US mirror match gives P2 the second Koji costume. */
    press(pad,SDL_GAMEPAD_BUTTON_SOUTH);
    REQUIRE(g.options.record[0]==204 && g.options.record[1]==207);
    press(pad,SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    REQUIRE(g.selection==ARENA);
    for (unsigned i=0; i<EHR_STAGES; ++i) {
        unsigned previous=g.revision;
        if (i&1) tap(SDL_SCANCODE_RIGHT);
        else press(pad,SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
        REQUIRE(g.options.stage==(i+1)%EHR_STAGES && g.duel.stage.index==g.options.stage);
        REQUIRE(g.screen==SETUP && g.revision>previous);
        REQUIRE(g.models.ring.record==g.duel.stage.record && match_tick(&g,0,0));
    }
    tap(SDL_SCANCODE_LEFT);
    REQUIRE(g.duel.stage.index==EHR_COMPUTER);
    for (unsigned i=ARENA; i<BEGIN; ++i) press(pad,SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    REQUIRE(g.selection==BEGIN);
    press(pad,SDL_GAMEPAD_BUTTON_SOUTH);
    REQUIRE(g.screen==READY);
    /* Hold both buttons from the last Ready pose into the fight.
     * A fresh pair of presses one tick later in a restart must attack. */
    unsigned held[2];
    for (unsigned pass=0; pass<2; ++pass) {
        REQUIRE(g.screen==READY && g.duel.lead==1);
        for (unsigned i=1; i<EHR_LEAD_IN-1; ++i) REQUIRE(match_tick(&g,0,0));
        REQUIRE(g.screen==READY);
        if (pass) REQUIRE(match_tick(&g,0,0));
        key(SDL_SCANCODE_A,true);
        REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_SOUTH,true));
        pump();
        for (unsigned j=pass; j<2; ++j) {
            control_sample(&c,&g,held);
            REQUIRE(held[0]==EHR_HIGH && held[1]==EHR_LOW);
            REQUIRE(match_tick(&g,held[0],held[1]));
        }
        REQUIRE(g.screen==PLAYING);
        key(SDL_SCANCODE_A,false);
        REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_SOUTH,false));
        pump();
        check(0,0);
        if (!pass) {
            REQUIRE(!g.duel.player[0].pressed && !g.duel.player[1].pressed);
            REQUIRE(!g.stats[0].swings && !g.stats[1].swings);
            REQUIRE(match_key(&g,RESTART));
        }
    }
    REQUIRE(g.duel.player[0].pressed==EHR_HIGH && g.duel.player[1].pressed==EHR_LOW);
    REQUIRE(g.stats[0].swings==1 && g.stats[1].swings==1);
    /* Both players hold Guard, tap Up for four ticks, relax for
     * two and press Up again. Exercise the actual SDL edge latches. */
    REQUIRE(match_key(&g,RESTART));
    for (unsigned i=1; i<EHR_LEAD_IN; ++i) REQUIRE(match_tick(&g,0,0));
    REQUIRE(g.screen==READY);
    key(SDL_SCANCODE_R,true);
    REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,true));
    for (unsigned i=0; i<9; ++i) {
        if (i==1 || i==5 || i==7) {
            key(SDL_SCANCODE_UP,i!=5);
            REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_DPAD_UP,i!=5));
        }
        pump();
        control_sample(&c,&g,held);
        unsigned expected=EHR_GUARD | ((i>=1 && i<5) || i>=7 ? EHR_UP : 0);
        REQUIRE(held[0]==expected && held[1]==expected);
        REQUIRE(match_tick(&g,held[0],held[1]));
        if (!i) {
            REQUIRE(g.screen==PLAYING);
            REQUIRE(g.duel.player[0].action.id==0x4f0f && g.duel.player[1].action.id==0x4f0f);
        }
        if (i==6 || i==8) {
            ehr_state state=i==6 ? EHR_SIDESTEPPING : EHR_EVADING;
            REQUIRE(g.duel.player[0].state==state && g.duel.player[1].state==state);
        }
    }
    /* A single tap during a roll must survive releasing the physical
     * button. P1 and P2 can reach their attack windows a tick apart. */
    key(SDL_SCANCODE_A,true);
    REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_SOUTH,true));
    pump();
    control_sample(&c,&g,held);
    REQUIRE(held[0]==(EHR_UP|EHR_GUARD|EHR_HIGH) && held[1]==(EHR_UP|EHR_GUARD|EHR_LOW));
    REQUIRE(match_tick(&g,held[0],held[1]));
    REQUIRE(g.duel.player[0].chain && g.duel.player[1].chain);
    REQUIRE(!g.stats[0].swings && !g.stats[1].swings);
    key(SDL_SCANCODE_A,false);
    REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_SOUTH,false));
    key(SDL_SCANCODE_UP,false);
    key(SDL_SCANCODE_R,false);
    REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_DPAD_UP,false));
    REQUIRE(SDL_SetJoystickVirtualButton(pad,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,false));
    pump();
    check(0,0);
    for (unsigned i=0; i<32; ++i) {
        control_sample(&c,&g,held);
        REQUIRE(!held[0] && !held[1] && match_tick(&g,held[0],held[1]));
        /* US ticks 1401-1404. P1 switches facing twice during a
         * single punch as the players cross. */
        if (i==24) REQUIRE(!g.stats[0].swings && g.stats[1].swings==1);
        if (i>=25 && i<=27) {
            REQUIRE(g.duel.player[0].action.id==(i==26 ? 0x514c : 0x514b));
            REQUIRE(g.duel.player[0].tick==0 && g.duel.player[0].actor.yaw==495);
        }
    }
    REQUIRE(g.stats[0].swings==1 && g.stats[1].swings==1);
    REQUIRE(g.duel.player[0].action.id==0x514b && g.duel.player[0].tick==4);
    REQUIRE(g.duel.player[1].action.id==0x5149 && g.duel.player[1].tick==7);
    press(pad,SDL_GAMEPAD_BUTTON_START);
    REQUIRE(g.screen==PAUSE);
    press(pad,SDL_GAMEPAD_BUTTON_EAST);
    REQUIRE(g.screen==SETUP && g.duel.stage.index==EHR_COMPUTER);
    match_release(&g);
    front_throw(disc,pad,0);
    front_throw(disc,pad,1);
    guard_throw(disc,pad,1530,1588,0x5077,144);
    guard_throw(disc,pad,1531,1588,0x5077,144);
    guard_throw(disc,pad,1554,1588,0x5077,144);
    guard_throw(disc,pad,1555,1588,0x50ad,184);
    guard_throw(disc,pad,1560,1588,0x50ad,184);
    guard_throw(disc,pad,1525,1554,0x50ad,144);
    guard_throw(disc,pad,1525,1555,0x5077,184);
    guard_throw(disc,pad,1525,1565,0x5077,184);
    guard_throw(disc,pad,1525,1566,0x5077,144);
    puts("Keyboard guard and virtual pad grab timing passed.");
    counter_throw(disc,pad,SDL_GAMEPAD_BUTTON_WEST,1564,1575);
    counter_throw(disc,pad,SDL_GAMEPAD_BUTTON_WEST,1565,1686);
    counter_throw(disc,pad,SDL_GAMEPAD_BUTTON_SOUTH,1561,1686);
    counter_throw(disc,pad,SDL_GAMEPAD_BUTTON_SOUTH,1562,1578);
    counter_throw(disc,pad,SDL_GAMEPAD_BUTTON_SOUTH,1563,1686);
    puts("Keyboard grab and virtual pad counter strikes passed.");
    control_end(&c);
    REQUIRE(SDL_DetachVirtualJoystick(id));
    puts("Keyboard and virtual pad throw choices and impact ticks passed.");
    for (unsigned runner=0; runner<2; ++runner) {
        crossing(disc,EHR_COLOSSEUM,runner);
        crossing(disc,EHR_ELEVATOR,runner);
    }
    crossing(disc,EHR_ROOF,0);
    crossing(disc,EHR_COMPUTER,0);
    free(disc);
    puts("Six CPU pursuits across ledges passed.");
    puts("44 outfits per player, 11 arenas, mixed keyboard and pad attacks, strikes from guard rolls, pause and return to setup passed.");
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
    tap(SDL_SCANCODE_F);
    tap(SDL_SCANCODE_H);
    check(EHR_THROW_INPUT,EHR_THROW_INPUT);
    check(0,0);
    tap(SDL_SCANCODE_X);
    tap(SDL_SCANCODE_M);
    check(EHR_POWER,EHR_POWER);
    key(SDL_SCANCODE_F4,true);
    tap(SDL_SCANCODE_F);
    tap(SDL_SCANCODE_KP_4);
    check(EHR_THROW_INPUT,EHR_THROW_INPUT);
    tap(SDL_SCANCODE_X);
    tap(SDL_SCANCODE_KP_6);
    check(EHR_POWER,EHR_POWER);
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
    press(one,SDL_GAMEPAD_BUTTON_EAST);
    press(two,SDL_GAMEPAD_BUTTON_EAST);
    check(EHR_THROW_INPUT,EHR_THROW_INPUT);
    press(one,SDL_GAMEPAD_BUTTON_RIGHT_STICK);
    press(two,SDL_GAMEPAD_BUTTON_RIGHT_STICK);
    check(EHR_POWER,EHR_POWER);
    check(0,0);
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

    const char *disc=SDL_getenv("EHR_FIGHTER_DISC");
    if (disc && *disc) selector(disc);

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
