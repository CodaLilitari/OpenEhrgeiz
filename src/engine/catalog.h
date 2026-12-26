/* Native DreamFactory file catalog. Copyright 2026 Andrei Kiralv. See NOTICE. */
#ifndef EHR_CATALOG_H
#define EHR_CATALOG_H

#include <stddef.h>
#include <stdint.h>

typedef struct ehr_bytes {
    const uint8_t *data;
    size_t length;
} ehr_bytes;

typedef struct ehr_catalog {
    ehr_bytes directory, source;
    size_t base;
    unsigned count;
    int arcade;
} ehr_catalog;

typedef struct ehr_asset {
    ehr_bytes bytes;
    unsigned flags;
    uint32_t sector;
} ehr_asset;

typedef struct ehr_pack {
    ehr_bytes bytes;
    unsigned count;
} ehr_pack;

/* No file I/O or allocation. The caller owns the buffers for the lifetime of the views.
 * The source must already be in logical byte order (CD user data or deinterleaved ROM). */
int ehr_catalog_read(const ehr_catalog *catalog, unsigned index, ehr_asset *out);
int ehr_pack_open(ehr_bytes data, ehr_pack *out);
int ehr_pack_at(const ehr_pack *pack, unsigned index, ehr_bytes *out);

#endif
