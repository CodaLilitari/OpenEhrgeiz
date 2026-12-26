/* Read-only US disc adapter for the native fighter viewer. See NOTICE. */
#ifndef EHR_VIEWER_DISC_H
#define EHR_VIEWER_DISC_H

#include "engine/combat.h"
#include "engine/contact.h"
#include <stdio.h>

typedef struct viewer_disc {
    uint8_t data[EHR_MATCH_DATA_BYTES], allbin[9848*2048];
    ehr_catalog assets;
    ehr_motion_tables tables;
} viewer_disc;

/* The returned object owns the borrowed views and is released with free(). */
FILE *viewer_path(const char *path, int write);
viewer_disc *viewer_open_image(const char *path);
viewer_disc *viewer_read_disc(FILE *file);
int viewer_costume(const viewer_disc *disc, unsigned number, ehr_costume *out);

#endif
