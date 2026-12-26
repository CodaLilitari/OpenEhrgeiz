/* OpenEhrgeiz: clean-room runtime hook for local Arcade ALLBIN.BIN enhancements.
 *
 * Strictly opt-in via `--option arcade_assets=DIR`. When unset, does nothing and leaves
 * stock PlayStation execution 100% bit-identical.
 *
 * When set and the loaded executable is US EZ00.EXE:
 *  - Loads DIR/arcade-allbin.toc ("EZAT" v1) and DIR/arcade-allbin.bin
 *  - Registers a Mode 2 Form 1 virtual CD-ROM sector hook serving only appended data after disc end
 *  - Patches EZ00.EXE's ALLBIN TOC entries in guest RAM (0x800e5b98) before first access
 *  - Auto-enables 2 MB VRAM (1024x1024) and raises EZ00's Y<512 upload guards to Y<1024
 */
#ifndef OPENEHRGEIZ_ARCADE_ASSETS_H
#define OPENEHRGEIZ_ARCADE_ASSETS_H

#include <stdint.h>
#include "runtime.h"

void ez_arcade_assets_init(psx_cpu *c);
int is_us_ez00_loaded(void);
int ez_arcade_assets_active(void);
uint32_t ez_arcade_assets_vram_y_limit(void);
void ez_arcade_assets_note_2mb_upload(void);
uint64_t ez_arcade_assets_2mb_uploads(void);
uint64_t ez_arcade_assets_sectors_served(void);

#endif
