/* Original bitmap readout and camera controls for the native viewer. */
#ifndef EHR_VIEWER_OVERLAY_H
#define EHR_VIEWER_OVERLAY_H
#include "player.h"

enum { START_WIDTH = 960, START_HEIGHT = 540 };
void start_screen(uint32_t *pixels, const char *error, int hover, int versus);
void overlay(uint32_t *pixels, unsigned w, unsigned h, const viewer *v);
void joint_line(ehr_target target, ehr_xy a, ehr_xy b, unsigned color, int tip);

#endif
