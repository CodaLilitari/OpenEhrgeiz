/* Fixed-tick, two-player fight. No UI, disc I/O or translated game logic.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_DUEL_H
#define EHR_DUEL_H

#include "actions.h"
#include "blend.h"
#include "contact.h"
#include "combat.h"
#include "focus.h"
#include "stage.h"

enum {
    EHR_LEFT = 1, EHR_RIGHT = 2, EHR_UP = 4, EHR_DOWN = 8,
    EHR_HIGH = 16, EHR_LOW = 32, EHR_GUARD = 64, EHR_LEAP = 128,
    EHR_THROW_INPUT = EHR_GUARD | EHR_HIGH | EHR_LOW,
    EHR_SHOTS = 4, EHR_MAX_POWER_TICKS = 75,
    EHR_POWER = 256, EHR_PAD_MASK = 2*EHR_POWER-1,
    EHR_TICKS_PER_SECOND = 60, EHR_LEAD_IN = 129, EHR_LIFE = 184, EHR_METER = 208,
    /* The US HUD shifts the time counter right by six (0x800980ac). */
    EHR_CLOCK_UNIT = 64, EHR_ROUND_TICKS = 60 * EHR_CLOCK_UNIT,
    EHR_ROUND_COUNT = 128, EHR_MATCH_COUNT = 192,
    EHR_ROUND_HOLD = EHR_ROUND_COUNT+4, EHR_MATCH_HOLD = EHR_MATCH_COUNT+3
};
typedef enum ehr_state {
    EHR_STANDING, EHR_RUNNING, EHR_BRAKING, EHR_STRIKING, EHR_BLOCKING,
    EHR_DEFLECTING, EHR_REELING, EHR_RECOVERING, EHR_JUMPING,
    EHR_FALLING, EHR_TURNING, EHR_RECOILING, EHR_GRAPPLING, EHR_PRONE, EHR_GETTING_UP,
    EHR_CHARGING, EHR_CASTING, EHR_ARMED, EHR_STUMBLING, EHR_BEAST, EHR_REVERTING,
    EHR_RETRACTING, EHR_TETHERED, EHR_BEAST_MOVE, EHR_BEAST_STOP, EHR_DESCENDING, EHR_STUNNED, EHR_WALKING,
    EHR_DODGING, EHR_SIDESTEPPING, EHR_EVADING
} ehr_state;

typedef enum ehr_event {
    EHR_NO_EVENT, EHR_SWING, EHR_DEFLECT, EHR_HIT, EHR_KO, EHR_TIME
} ehr_event;

typedef struct ehr_combatant {
    const ehr_costume *costume;
    ehr_actions actions;
    ehr_action action;
    ehr_sample idle, floor[2];
    ehr_actor actor;
    ehr_tracking tracking;
    ehr_targets targets;
    ehr_skeleton pose;
    ehr_transition transition;
    ehr_vec post;      /* displacement applied for this presentation */
    ehr_vec anchor;    /* stage-clipped simulation root before knockback or a pull */
    ehr_vec origin;    /* next tick starts here, after hit displacement */
    ehr_vec pelvis;
    ehr_vec footing, stride; /* last supported X/Z and actual ground travel */
    unsigned stance, ready, weight, life, trail, meter, cost, weapon, weapon_mode;
    unsigned drain, form, pause_delay, pause_length, frozen;
    unsigned power_ticks, cast_pending, combo_charge, loops, volley, rain; /* independent of the looping charge clip */
    unsigned air_attack, landing_move, ready_delay, in_front, guard_cancel, wake_power;
    unsigned tick, entry_tick, motion_start, plant, input, pressed, buffered, buffer_time, restart;
    unsigned opening_key, opening_time, opening_run;
    unsigned chain, chain_time, high_history, low_history, power_history;
    unsigned combo_hits, air_hits, guard_window;
    unsigned hit_interval, rear_damage;
    unsigned next, recover, contact, hit_joint, impact, stun, floor_lock, align_hit, charge, wall_ticks;
    int ground, last_ground, landing;   /* current and previous footing, surface below */
    unsigned drop, slide, running_jump, touchdown;  /* unsupported ticks and landing inertia */
    int lift, fraction, wall, bounced, grounded, jump_ticks, jump_yaw, skip_recovery, floor_delay, low_bounce;
    ehr_vec flight, remainder, knockback, aim_point;
    unsigned elevation, landing_damage, breakfall, juggled, was_airborne, was_crouched, skimming, side_hit, windup, downward;
    unsigned walk_way, from_walk, step_index, guard_stride;
    int16_t step_history[16];
    unsigned step_moving, run_window, run_key, run_wall, wall_pressure;
    uint8_t pad_history[22], tap_jump;
    int direction, cast_yaw, impulse_yaw, heading, run_yaw, turn_yaw, turn_sample;
    ehr_state state, response;
} ehr_combatant;

typedef struct ehr_grapple {
    ehr_pairing attack, victim;
    ehr_hold hold;
    ehr_grip hands[2][2]; /* [follower/lead][left/right] */
    unsigned lead, next;
    int yaw, lift, release_grip, special, carry_hit, floor_catch, side_strike;
    unsigned rewind;
} ehr_grapple;

typedef enum ehr_shot_mode {
    EHR_NORMAL_SHOT, EHR_MINE, EHR_AIR_SHOT, EHR_BOMB, EHR_SMOKE
} ehr_shot_mode;

typedef enum ehr_shot_aim {
    EHR_SHOT_LEVEL, EHR_SHOT_HIGH, EHR_SHOT_LOW
} ehr_shot_aim;

typedef struct ehr_projectile {
    ehr_shot_aim aim;
    ehr_shot_mode mode;
    ehr_vec origin, velocity, step, next, track[5];
    int guided;
    unsigned index, impacts;
    int yaw, pitch, speed, radius, gravity_y;
    int previous[3];
    unsigned age, duration, damage, source, flash;
    int length, reel_turn;
    unsigned caught, returning, pulling;
} ehr_projectile;

ehr_vec ehr_projectile_position(const ehr_projectile *shot);
int ehr_projectile_launched(const ehr_projectile *shot);

typedef struct ehr_duel {
    const ehr_motion_tables *tables;
    ehr_bytes data;
    ehr_bytes staff;
    ehr_actions common;
    const uint8_t *responses; /* borrowed directional reaction table */
    ehr_contact_table volumes;
    ehr_collision collision;
    ehr_combatant player[2];
    ehr_grapple grapple;
    ehr_projectile shot[2][EHR_SHOTS];
    int emitter[3]; /* shared flight angles carried between power volleys */
    ehr_focus framing;
    ehr_stage stage;
    unsigned clock, lead, ready_hold, subsequent, elapsed, finish, phase, timed_out, final_round;
    int stance_distance;
    int winner; /* -1 while playing, 0 or 1 for winner, 2 for a draw */
    ehr_event event[2];
} ehr_duel;

/* Allocate on the heap. The catalog's data, tables and costumes must stay
 * valid. Prepare presents the first countdown pose. Start advances all
 * lead-in poses before returning, for quick play and recorded input.
 * Pass the previous duel (may be the same object) or NULL for a new match. */
int ehr_duel_prepare(ehr_duel *duel, const ehr_catalog *assets, ehr_bytes data,
                     const ehr_motion_tables *tables, const ehr_costume *one, const ehr_costume *two,
                     unsigned stage, const ehr_duel *previous);
int ehr_duel_start(ehr_duel *duel, const ehr_catalog *assets, ehr_bytes data,
                   const ehr_motion_tables *tables, const ehr_costume *one, const ehr_costume *two,
                   unsigned stage);
int ehr_duel_step(ehr_duel *duel, unsigned pad1, unsigned pad2);
/* Crouch state sampled from this pose for the next decision. */
int ehr_duel_crouched(const ehr_combatant *p);
/* Action selected by the lead's next pad. Zero outside a shared throw choice. */
unsigned ehr_duel_throw(const ehr_duel *duel, unsigned pad);
/* Also track match points. Keep points across calls to prepare. */
int ehr_duel_match_step(ehr_duel *duel, unsigned pad1, unsigned pad2,
                        unsigned points[2], unsigned target);
#endif
