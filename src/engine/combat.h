/* Native combat assets. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_COMBAT_H
#define EHR_COMBAT_H

#include "rig.h"

enum { EHR_ATLAS_WIDTH = 128, EHR_ATLAS_HEIGHT = 256, EHR_FORMS = 3 };

typedef struct ehr_outfit {
    unsigned record, character, variant;
    const char *name, *costume;
} ehr_outfit;

/* Contiguous, ordered by fighter and then costume. Variant is zero-based. */
const ehr_outfit *ehr_outfit_at(unsigned index);
const ehr_outfit *ehr_outfit_find(unsigned record);

typedef struct ehr_costume {
    /* Each entry is a complete drawable form, in order of equipment
     * state. The first one is always the normal unarmed costume. */
    ehr_fighter mesh;
    ehr_rig rig;
    uint16_t atlas[EHR_ATLAS_HEIGHT][EHR_ATLAS_WIDTH]; /* BGR555 with mask bit */
} ehr_costume;

/* Borrow the table slice and ALLBIN for as long as the catalog is in use.
 * Costumes own their data. Allocate them on the heap and discard on failure. */
int ehr_combat_catalog(ehr_bytes data, ehr_bytes allbin, ehr_catalog *catalog);
int ehr_costume_load(const ehr_catalog *assets, ehr_bytes data, unsigned record, ehr_costume *out);

#endif
