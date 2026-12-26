/* Common wire-format and fixed-point helpers. See NOTICE.
 * Copyright 2026 Andrei Kiralv. */
#ifndef EHR_NUMERIC_H
#define EHR_NUMERIC_H

#include <stdint.h>

static inline unsigned ehr_u16(const uint8_t *p) {
    return (unsigned)p[0] | (unsigned)p[1] << 8;
}

static inline uint32_t ehr_u32(const uint8_t *p) {
    return ehr_u16(p) | (uint32_t)ehr_u16(p + 2) << 16;
}

static inline int16_t ehr_s16(int64_t value) {
    return (int16_t)((int)((uint16_t)value ^ 32768u) - 32768);
}

static inline int32_t ehr_s32(int64_t value) {
    return (int32_t)((int64_t)((uint32_t)value ^ UINT32_C(0x80000000)) - INT64_C(2147483648));
}

/* Fixed-point products round down. C signed division truncates toward zero. */
static inline int64_t ehr_down(int64_t value, unsigned bits) {
    return value >= 0 ? value >> bits : -1 - (-(value + 1) >> bits);
}

#endif
