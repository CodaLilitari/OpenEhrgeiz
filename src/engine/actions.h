/* Combat actions and timing, read from ALLBIN. See docs/native-versus.md.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_ACTIONS_H
#define EHR_ACTIONS_H

#include "motion.h"

enum {
    EHR_BASE_STANCE = 0, EHR_RISE = 2, EHR_STAND_UP = 5, EHR_CROUCH = 14,
    EHR_GUARD_HOLD = 17, EHR_HURT_HOLD = 19,
    EHR_SIDESTEP = 29, EHR_GUARD_STEP = 37, EHR_JUMP = 45, EHR_LONG_JUMP = 46, EHR_READY = 49,
    EHR_BLOCK = 51, EHR_FAR_CROUCH = 52, EHR_FAR_BLOCK = 53, EHR_DASH = 54,
    EHR_FLOOR = 58, EHR_WAKE = 97, EHR_WAKE_BACK = 120,
    EHR_ABOUT_FACE = 60, EHR_TURN = 63, EHR_GUARD_TURN = 64, EHR_GUARD_ROLL = 68, EHR_DROP = 84,
    EHR_START_RUN = 147, EHR_RUN = 155, EHR_START_WALK = 161, EHR_WALK = 169,
    EHR_REVERSE_RUN = 179, EHR_AIR_PUNCH = 189, EHR_AIR_POWER = 197,
    EHR_AIR_FLIP = 212, EHR_AIR_REVERSE = 213,
    EHR_AIR_BODY = 222, EHR_AIR_LEGS = 223, EHR_AIR_FRONT = 224,
    EHR_AIR_HIT = 225, EHR_PUNCH = 226, EHR_KICK = 228, EHR_HEAVY = 230,
    EHR_HIGH_POWER = 231, EHR_LOW_POWER = 232,
    EHR_CROUCH_PUNCH = 247, EHR_CROUCH_KICK = 248, EHR_STEP_PUNCH = 249, EHR_STEP_KICK = 250,
    EHR_RUN_PUNCH = 280, EHR_RUN_KICK = 282, EHR_RUN_HEAVY = 284,
    EHR_RUN_DUCK_HIGH = 288, EHR_RUN_DUCK_LOW = 289,
    EHR_CAST_HIGH = 323, EHR_CAST_LOW = 324, EHR_POWER_STEP = 325,
    EHR_CANCEL_POWER = 349, EHR_MOVE_POWER = 350, EHR_RUN_GRAB = 364,
    EHR_BACK_GRAB = 312, EHR_JUMP_PUNCH = 314, EHR_JUMP_KICK = 315,
    EHR_CHARGE = 320, EHR_CAST = 321, EHR_MAX_CAST = 322, EHR_GRAB = 352,
    EHR_LOW_GRAB = 357, EHR_CLINCH = 365, EHR_TACKLE = 369, EHR_LOW_CLINCH = 373,
    EHR_BEAST_CATCH = 414, EHR_CATCH = 415, EHR_MAX_CATCH = 427,
    EHR_PUSH = 439, EHR_THROW_HIGH = 452, EHR_THROW_LOW = 453,
    EHR_THROW = 454, EHR_DIRECT_THROW = 455,
    EHR_CLINCH_HIGH = 467, EHR_CLINCH_LOW = 468,
    EHR_SLAM = 493
};

typedef struct ehr_actions {
    ehr_motion_bank motion;
    ehr_bytes slots, commands;
} ehr_actions;

typedef struct ehr_action {
    unsigned id;
    ehr_clip clip;
    ehr_sample first, last;
    ehr_bytes commands;
    const uint8_t *option_words;
    const uint8_t *air; /* validated eight-byte flight command */
    unsigned start, finish, recovery, level, damage, group, impulse, profile;
    unsigned recoil, release, response, counter, kind;
    unsigned stop, early_stop, stop_tick, run_release;
    unsigned prepare, moving_charge, loop_end, cycles, fire, emitter, lock, pursue, free_aim, aim_lock, roll_start, turn_after, lighten, face_from, face_after;
    unsigned slow_turn_end; /* Timed flag 4 on the rising strikes. */
    unsigned force, force_counter, height[3], on_hit, on_contact;
    int distance[3];
    unsigned ground_response, ground_height, stagger_height;
    int ground_distance;
    unsigned pause_delay, pause_length;
    unsigned debit, change, revert, drain_tick;
    int entry_turn, exit_turn, track, pierce, tumble;
    const uint8_t *range_link, *range_damage;
    const uint32_t *ignore_masks;
    unsigned drop_tick, mirror, fixed_stun, wall_start, wall_end, split_tick;
    unsigned protect, expose, stun_tick, stun_time;
    unsigned reaction[4];
    int guard_delay, hit_delay, counter_delay, hit_window, counter_window;
    int immediate, slow, rebound, air_mode, skip_prone;
    unsigned jump_start;  /* One-based startup pose from option 0c, or zero when absent. */
} ehr_action;

/* A coupled action names the other actor's clip in the same bank. */
typedef struct ehr_pairing {
    unsigned partner, next, damage, hit, branch, branch_tick, floor, lift;
    unsigned loop_from, loop_to, loops, timer;
    int turn, entry, snap;
    const uint8_t *toss, *launch, *high, *low, *guard;
} ehr_pairing;
int ehr_action_pair(const ehr_action *action, int lead, ehr_pairing *out);
unsigned ehr_action_breakfall(const ehr_action *action, unsigned time, int *height);
unsigned ehr_action_tumble(const ehr_action *action, unsigned time, int landing);
unsigned ehr_action_debit(const ehr_action *action, unsigned tick);
unsigned ehr_action_damage(const ehr_action *action, unsigned tick);
/* One-based action time for the hit protection window. */
int ehr_action_protected(const ehr_action *action, unsigned time);
/* Two simultaneous strikes. Positive favors a, negative b, zero hits both. */
int ehr_action_priority(const ehr_action *a, const ehr_action *b);

/* The table views borrow the catalog. The per-fighter bank and the shared
 * bank use the same command format. The latter has no character slots. */
int ehr_actions_open(const ehr_catalog *assets, unsigned record, ehr_actions *out);
unsigned ehr_action_slot(const ehr_actions *bank, unsigned index);
/* Check the button branch records in an attack's command list. */
unsigned ehr_action_follow(const ehr_action *action, unsigned time, unsigned button);
/* For simultaneous inputs, command order selects the first eligible link. */
unsigned ehr_action_choose(const ehr_action *action, unsigned time, const unsigned *keys,
                           unsigned count);
/* If delay is non-null, also accept early presses and return the wait in ticks. */
unsigned ehr_action_branch(const ehr_action *action, unsigned time, unsigned button,
                           unsigned *delay);
unsigned ehr_action_chain(const ehr_action *action, unsigned time, unsigned button,
                          unsigned single, unsigned *delay);
/* Action-specific mask for physical separation. Attack volumes are independent. */
unsigned ehr_action_roll(const ehr_action *action, unsigned time, unsigned way,
                         int reverse, int *turn);
int ehr_action_rearm(const ehr_action *action, unsigned time);
unsigned ehr_action_ignore(const ehr_action *action, unsigned time);
void ehr_action_weapon(const ehr_action *action, unsigned time, unsigned *visible, unsigned *mode);
int ehr_action_load(const ehr_motion_tables *tables, const ehr_actions *character,
                    const ehr_actions *shared, unsigned id, ehr_action *out);
#endif
