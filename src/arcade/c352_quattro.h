/* OpenEhrgeiz: clean-room Namco C352 PCM synthesizer and Quattro sequencer (C11).
 *
 * Written strictly from public Namco C352 hardware register documentation and
 * independent binary analysis of Ehrgeiz System 12's H8/3002 sound program
 * (Ver 2.05). Zero third-party or copyleft emulator source code is used.
 *
 * Provides:
 *   1. 32-voice C352 8-bit linear/mu-law PCM mixer clocked at 88,200 Hz
 *      (25,401,600 Hz / 288) with 2:1 decimation to 44,100 Hz stereo S16.
 *   2. 32-track / 256-subchannel Quattro bytecode sequencer clocked at
 *      120.0 Hz (H8/3002 ITU Timer 0/1: 16.9344 MHz / 8 / 17,640), supporting
 *      all volume/pitch/pan envelopes, portamento, LFO vibrato, key-split
 *      drum presets, child-track spawning, and live command/variable updates.
 *   3. Optional standalone CLI (#ifdef C352_STANDALONE_MAIN) for offline WAV
 *      rendering of Arcade BGM and SFX sequences.
 */
#ifndef OPENEHRGEIZ_C352_QUATTRO_H
#define OPENEHRGEIZ_C352_QUATTRO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define C352_NUM_VOICES      32
#define C352_CHIP_RATE_HZ    88200
#define C352_OUT_RATE_HZ     44100
#define QUATTRO_TICK_RATE_HZ 120
#define QUATTRO_TICKS_PER_CHIP (C352_CHIP_RATE_HZ / QUATTRO_TICK_RATE_HZ) /* 735 exact */

#define QUATTRO_MAX_SLOTS    32
#define QUATTRO_SUB_CHANNELS 8
#define QUATTRO_MAX_VARS     256
#define QUATTRO_MAX_PRESETS  256
#define QUATTRO_RING_SIZE    8

/* C352 voice flag bits (verified from System 12 H8/3002 voice-write paths). */
enum {
    C352_FLG_REVERSE  = 0x0001u,
    C352_FLG_LOOP     = 0x0002u,
    C352_FLG_NOISE    = 0x0004u,
    C352_FLG_MULAW    = 0x0008u,
    C352_FLG_FILTER   = 0x0010u,
    C352_FLG_LINK     = 0x0020u,
    C352_FLG_LOOPHIST = 0x0800u,
    C352_FLG_KEYOFF   = 0x2000u,
    C352_FLG_KEYON    = 0x4000u,
    C352_FLG_BUSY     = 0x8000u,
};

typedef struct {
    uint16_t vol_front;  /* hi = front L (0..255), lo = front R (0..255) */
    uint16_t vol_rear;   /* hi = rear  L (0..255), lo = rear  R (0..255) */
    uint16_t freq;       /* 16-bit phase increment per 88,200 Hz chip sample */
    uint16_t flags;      /* C352_FLG_* */
    uint16_t wave_bank;  /* bank index (bits 0..7 -> << 16 in wave ROM) */
    uint16_t wave_start; /* 16-bit start offset inside bank */
    uint16_t wave_end;   /* 16-bit end offset (triggers stop/loop/link) */
    uint16_t wave_loop;  /* 16-bit loop restart offset inside bank */

    /* Internal synthesizer playback state */
    uint32_t pos;        /* current 24-bit byte address in wave ROM */
    uint32_t frac;       /* 0..65535 fractional sample phase */
    int16_t  cur_sample; /* current decoded 16-bit sample */
    int16_t  prev_sample;/* previous decoded 16-bit sample (for interpolation) */
    int      moved;      /* non-zero once voice has advanced >= 1 sample */

    /* Linked multi-segment pointer inside sub_rom (0 if not linked) */
    uint16_t link_rec_ptr;
    uint8_t  link_active;
} c352_voice;

typedef struct {
    const uint8_t *wave_rom;
    size_t         wave_size;
    uint32_t       wave_mask;
    uint32_t       lfsr;
    c352_voice     v[C352_NUM_VOICES];
} c352_chip;

typedef struct {
    uint16_t time;
    uint8_t  param;
    uint8_t  kind;       /* bits 0..6: 0=note, 1=vel, 2=delay, 3=pan; bit 7: legato */
    int16_t  ch_slot;    /* owning track slot (0..31) */
    int16_t  ch_idx;     /* owning sub-channel (0..7) or preset (-1 - preset_id) */
    uint8_t  use_var_vol;
    uint8_t  var_vol_idx;
} quattro_event;

typedef struct {
    uint8_t  reg[32];    /* exact 0x20-byte sub-channel register bank */
    int8_t   active_preset; /* -1 = use this sub-channel's own regs, >=0 = preset[id] */
    uint8_t  last_mask_bit; /* mirrors +(0x1b) bit 7 for echo links */
    uint8_t  last_note;     /* mirrors +(0x1a) */
} quattro_subch;

typedef struct {
    uint16_t ret_pc;
    uint8_t  ret_bank;
} quattro_call_frame;

typedef struct {
    uint8_t  count;
    uint8_t  bank;
    uint16_t pc;
} quattro_loop_frame;

typedef struct {
    uint16_t cmd;          /* active command word (mirrors 0x080100[slot]) */
    int      parent_slot;  /* slot index of parent (self for root tracks) */
    uint16_t next_tick;    /* scheduled 16-bit Quattro tick */
    uint16_t pc;
    uint8_t  bank;
    uint8_t  rest_ticks;
    uint8_t  skip_wait;
    uint8_t  flags;        /* +0x17: bit 7 mute, non-zero no-wait */

    uint8_t  atten_base;   /* +0x06 */
    uint8_t  atten_eff;    /* +0x20 */
    int      atten_var;    /* -1 = use atten_base, >=0 = var[idx] low byte */
    uint16_t fade_accum;   /* +0x18 */

    uint8_t  step_scale;   /* +0x07 */
    uint8_t  tempo_frac;   /* +0x08 */
    uint8_t  tempo_int;    /* +0x09 */
    uint8_t  tempo_mult;   /* +0x0c */
    uint8_t  tempo_mode;   /* +0x0d */
    uint16_t tempo_tbl_start; /* +0x02 */
    uint16_t tempo_tbl_ptr;   /* +0x04 */
    uint8_t  ext_tempo_mode;  /* +0x1b */
    uint8_t  ext_tempo_var;   /* +0x1c var index */

    uint8_t            call_sp;
    quattro_call_frame call_stack[8];
    uint8_t            loop_sp;
    quattro_loop_frame loop_stack[6];
    uint8_t            brk_sp;
    quattro_loop_frame brk_stack[6];

    /* Loop telemetry for clean offline BGM WAV rendering */
    int      backward_jumps;
    uint64_t first_loop_frame;
    uint64_t last_loop_frame;

    quattro_subch ch[QUATTRO_SUB_CHANNELS];
} quattro_track;

typedef struct {
    uint8_t  active;         /* +0x38 */
    uint16_t wave_id;        /* +0x00 (0xffff = none) */
    uint16_t wave_rec_ptr;   /* +0x10 */
    uint8_t  atten;          /* +0x02 */
    uint8_t  pan_val;        /* +0x03 */
    uint8_t  fine_pitch;     /* +0x04 */
    uint8_t  note;           /* +0x05 */
    uint16_t vol_env_id;     /* (+0x3a << 8) | +0x06 */
    uint16_t pitch_env_id;   /* (+0x3b << 8) | +0x07 */
    uint8_t  delay_val;      /* +0x08 */
    uint8_t  gate_val;       /* +0x09 */
    uint8_t  start_ofs;      /* +0x0a */
    uint8_t  transpose;      /* +0x0b */
    uint8_t  lfo_id;         /* +0x0c */
    uint8_t  porta_speed;    /* +0x0d */
    uint8_t  pan_mode;       /* +0x0e */
    uint8_t  pitch_var;      /* +0x0f */

    int16_t  owner_slot;
    int16_t  owner_ch;
    int      owner_var_vol;  /* -1 = use track.atten_eff, >=0 = var[idx] low byte */

    /* Pitch state (8.8 fixed point semitones) */
    uint16_t wave_pitch_ofs; /* +0x46 (from wave record b0/b1 -> (b1<<8)|b0) */
    uint16_t cur_pitch;      /* +0x42 (portamento target/current) */
    int16_t  penv_ofs;       /* +0x40 */
    int16_t  lfo_ofs;        /* +0x44 */

    /* Volume envelope state */
    uint16_t venv_table_ptr; /* +0x1c */
    uint16_t venv_ptr;       /* +0x20 */
    uint16_t venv_level;     /* +0x1e (hi byte = atten 0..255, lo = frac) */
    uint16_t venv_step;      /* +0x18 */
    uint8_t  venv_target;    /* +0x1a */
    uint8_t  venv_gate;      /* +0x2e */
    uint8_t  venv_state;     /* 0=idle, 1=inc(fade down), 2=dec(fade up), 3=hold */

    /* Pitch envelope state */
    uint16_t penv_loop_ptr;  /* +0x28 */
    uint16_t penv_ptr;       /* +0x24 */
    uint8_t  penv_speed;     /* +0x2f */
    uint8_t  penv_depth;     /* +0x30 */
    uint8_t  penv_phase;     /* +0x26 */
    uint8_t  penv_cur;       /* +0x27 */

    /* LFO state */
    uint8_t  lfo_active;
    uint8_t  lfo_wave;       /* +0x4c */
    uint8_t  lfo_delay;      /* +0x4e */
    uint8_t  lfo_rate_tgt;   /* +0x4d */
    uint8_t  lfo_depth_tgt;  /* +0x4f */
    uint16_t lfo_rate_step;  /* +0x50 */
    uint16_t lfo_depth_step; /* +0x52 */
    uint16_t lfo_rate;       /* +0x54 (hi = current rate) */
    uint16_t lfo_depth;      /* +0x56 (hi = current depth) */
    uint16_t lfo_phase;      /* +0x58 */

    /* Pan state (4-channel attenuation: FL, FR, RL, RR) */
    uint8_t  pan_atten[4];   /* +0x70..+0x73 */
    uint8_t  pan_dyn_mode;   /* 0=static, 1=var2d, 2=var1d, 3=env1d, 4=env2d */
    uint8_t  pan_var_idx;
    uint8_t  pan_env_delay;  /* +0x31 */
    uint16_t pan_env_loop;   /* +0x3e */
    uint16_t pan_env_ptr;    /* +0x6a */
    uint16_t pan_pos_x;      /* +0x66 */
    uint16_t pan_pos_y;      /* +0x68 */
    int16_t  pan_step_x;     /* +0x62 */
    int16_t  pan_step_y;     /* +0x64 */
    uint8_t  pan_tgt_x;      /* +0x6c */
    uint8_t  pan_tgt_y;      /* +0x6d */
    uint8_t  pan_env_dir;    /* 0=wait, 1=dec, 2=inc, 3=2d */
    uint8_t  pan_2d_axis;    /* +0x76 */

    /* Scheduled event ring (8 slots, matching voice+0x80) */
    uint8_t       ring_wr;
    uint8_t       ring_rd;
    quattro_event ring[QUATTRO_RING_SIZE];
} quattro_vstate;

typedef struct {
    const uint8_t *sub_rom;
    size_t         sub_size;
    c352_chip      chip;

    /* Quattro ROM table offsets read from sub_rom[0x8000..0x800d] */
    uint16_t tbl_seq;
    uint16_t tbl_wave;
    uint16_t tbl_penv;
    uint16_t tbl_venv;
    uint16_t tbl_panenv;
    uint16_t tbl_lfo;
    uint16_t tbl_keysplit;

    /* Driver runtime state */
    uint16_t global_tick;      /* mirrors 0x080594 (+0x40 per 120 Hz tick) */
    uint16_t cmd_words[QUATTRO_MAX_SLOTS];
    uint16_t vars[QUATTRO_MAX_VARS]; /* mirrors 0x080200 (256 u16 vars) */
    uint8_t  presets[QUATTRO_MAX_PRESETS][16]; /* mirrors 0x08e000 */
    uint8_t  pan_custom_tbl[64]; /* mirrors 0x080180 */
    int      use_custom_pan_tbl;
    int      pan_curve_mode;   /* 0=linear(0x5ef2), 1=curved(0x5e24) */
    uint8_t  pan_mask;         /* mirrors 0xfe04 (default 0xff) */
    int16_t  master_pitch;     /* mirrors 0xfdec */
    uint8_t  fade_rate;        /* mirrors 0xfdf6 (default 0x86) */
    uint8_t  mute_atten;       /* mirrors 0xfdf7 (default 0x1c) */
    uint8_t  ccr_flags;        /* mirrors 0xfdd4 for op 0x1e/0x1f */
    uint16_t rng_seq;          /* mirrors 0xfdf8 */
    uint16_t rng_lfo;          /* mirrors 0xfe02 */

    /* Voice priority ownership tables (mirrors 0x08d800 / 0x08dc00 / 0x089f00) */
    uint8_t  vprio[C352_NUM_VOICES][QUATTRO_MAX_SLOTS];
    uint8_t  vsub[C352_NUM_VOICES][QUATTRO_MAX_SLOTS];
    int16_t  vowner_slot[C352_NUM_VOICES];
    int16_t  vowner_ch[C352_NUM_VOICES];

    quattro_track  tracks[QUATTRO_MAX_SLOTS];
    quattro_vstate vstate[C352_NUM_VOICES];

    /* Sample clock accumulator (exact 735 chip ticks per 120 Hz update) */
    uint32_t chip_tick_accum;
    uint64_t rendered_frames;
} c352_quattro;

/* Initialize engine with pointers to reconstructed sub_h83002 (512 KB) and c352_wave0 (8 MB). */
void c352_quattro_init(c352_quattro *q,
                       const uint8_t *sub_rom, size_t sub_size,
                       const uint8_t *wave_rom, size_t wave_size);

/* Reset all tracks, voices, envelopes, and C352 chip state (runs seq[0] init state). */
void c352_quattro_reset(c352_quattro *q);

/* Write a raw 16-bit Quattro slot command (0x080100 + slot*2). Bit 14 (0x4000) starts seq_id. */
void c352_quattro_write_cmd(c352_quattro *q, int slot, uint16_t cmd);

/* Convenience helpers for triggering/stopping sequences. */
void c352_quattro_start_seq(c352_quattro *q, int slot, uint16_t seq_id);
void c352_quattro_stop_slot(c352_quattro *q, int slot);
void c352_quattro_stop_all(c352_quattro *q);

/* Shared Quattro variable read/write (0x080200 + idx*2). */
void     c352_quattro_write_var(c352_quattro *q, uint8_t idx, uint16_t val);
uint16_t c352_quattro_read_var(const c352_quattro *q, uint8_t idx);

/* Status queries. */
int      c352_quattro_is_active(const c352_quattro *q);
int      c352_quattro_slot_loops(const c352_quattro *q, int slot);
uint64_t c352_quattro_slot_first_loop_frame(const c352_quattro *q, int slot);
uint64_t c352_quattro_slot_last_loop_frame(const c352_quattro *q, int slot);

/* Advance sequencer and mix `frame_count` stereo 44,100 Hz S16 frames (2*frame_count int16s). */
void c352_quattro_render(c352_quattro *q, int16_t *stereo_out, size_t frame_count);

/* Low-level C352 mixer access (for direct register/sample synthesis tests). */
void c352_chip_init(c352_chip *chip, const uint8_t *wave_rom, size_t wave_size);
void c352_chip_keyon_flush(c352_chip *chip);
void c352_chip_step_stereo(c352_chip *chip, const uint8_t *sub_rom, size_t sub_size,
                           int32_t *out_l, int32_t *out_r);

#ifdef __cplusplus
}
#endif

#endif /* OPENEHRGEIZ_C352_QUATTRO_H */
