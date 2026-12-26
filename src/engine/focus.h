/* Camera used by fighter tracking, independent of the presentation camera.
 * Copyright 2026 Andrei Kiralv. See NOTICE and docs/native-versus.md. */
#ifndef EHR_FOCUS_H
#define EHR_FOCUS_H

#include "rig.h"

enum { EHR_HISTORY = 15 };
typedef struct ehr_focus {
    ehr_vec eye, history[EHR_HISTORY][2];
    int pitch;
    unsigned oldest, moving;
} ehr_focus;

void ehr_focus_start(ehr_focus *f, ehr_vec a, ehr_vec b);
void ehr_focus_step(ehr_focus *f, ehr_vec a, ehr_vec b);
#endif
