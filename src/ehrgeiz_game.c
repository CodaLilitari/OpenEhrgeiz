/* OpenEhrgeiz: native code linked into the recompiled game. */
#include "runtime.h"
#include "net.h"
#include "arcade_assets.h"

void ehr_archive_init(void);
void ehr_fighter_init(int us_fighter);

void psx_game_init(psx_cpu *c) {
    ehr_archive_init();
    /* Bump when simulation or timing changes. Local sound packs do not enter this stamp. */
    psx_net_extension(0x4548525000040001ull, 0);
    /* EZ00.EXE's shot effect (80085770) writes 20-byte faces, but its loop over them at 80085AB0 steps
     * 8 bytes. It takes texture coordinates for vertex numbers, and for shots from some places the vector it
     * hands to VectorNormalS (800B17F8) is too long to square: the add at 800B1890 overflows, and an overflow
     * hangs a console. Only a lighting normal of that effect depends on the sum. */
    psx_overflow_wraps = 1;
    /* Identify the US fighter before optional arcade records change its catalog. */
    ehr_fighter_init(is_us_ez00_loaded());
    ez_arcade_assets_init(c);
}
