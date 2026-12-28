/* DreamFactory combat motion streams. See docs/native-fighter.md and NOTICE.
 * Copyright 2026 Andrei Kiralv. */
#ifndef EHR_MOTION_H
#define EHR_MOTION_H

#include "catalog.h"

enum {
    EHR_CHANNELS = 72, EHR_KEYS = 2048, EHR_AUX = 32,
    EHR_EZ_DATA_OFFSET = 0xce800, EHR_EZ_DATA_BYTES = 0xdb800 - EHR_EZ_DATA_OFFSET
};

typedef struct ehr_code {
    uint8_t prefix, bits;
    int16_t bias;
} ehr_code;

enum { EHR_MASKS = 12 };

typedef struct ehr_motion_tables {
    uint32_t ignore_masks[EHR_MASKS];
    uint8_t split[4], selector[EHR_CHANNELS], choices[EHR_CHANNELS][4];
    ehr_code codes[7][64];
    uint8_t option_words[0xd5];
} ehr_motion_tables;

typedef struct ehr_motion_bank {
    ehr_bytes clips, offsets, deltas;
    unsigned count, first_id;
} ehr_motion_bank;

typedef struct ehr_key {
    int16_t value, tangent;
    uint8_t tick;
} ehr_key;

typedef struct ehr_curve {
    uint16_t start, count;
    uint8_t kind;
} ehr_curve;

typedef struct ehr_clip {
    unsigned ticks, flags, keys, external, auxiliary;
    int16_t aux[EHR_AUX];
    ehr_curve curve[EHR_CHANNELS];
    ehr_key key[EHR_KEYS];
} ehr_clip;

typedef struct ehr_sample {
    int16_t channel[EHR_CHANNELS];
} ehr_sample;

/* The tables come from the US EZ00.EXE data slice starting at EHR_EZ_DATA_OFFSET.
 * A bank borrows ALLBIN views. A decoded clip and its samples stand on their own.
 * Use zero-based clip and tick indices. Discard the output on failure. */
int ehr_motion_read_tables(ehr_bytes data, ehr_motion_tables *out);
int ehr_motion_open(const ehr_catalog *assets, unsigned record, ehr_motion_bank *out);
int ehr_motion_decode(const ehr_motion_tables *tables, const ehr_motion_bank *bank,
                      unsigned index, ehr_clip *out);
int ehr_motion_sample(const ehr_clip *clip, unsigned tick, ehr_sample *out);
/* Separate rotation curves for Lee's right hand during staff attacks. */
int ehr_staff_angles(ehr_bytes data, unsigned track, unsigned tick, int16_t angles[3]);

#endif
