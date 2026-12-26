/* What the Linux launcher (psyq-recomp/tools/linux/launcher.c) shows for this game. The same texts and colours as
 * Launcher.cs. banner.png and icon.png are drawn by Launcher.cs and MakeIcon.cs, without disc data: see Artwork.cs. */
#define GAME_NAME "OpenEhrgeiz"
#define GAME_SERIAL "SLUS-00809"
#define GAME_NEED "Drop your original US BIN or CUE below, or browse for it. Setup copies and builds the game once."
#define GAME_DROP "Drop your BIN or CUE here, or paste its path"
#define GAME_FILTER_NAME "US raw image"
#define GAME_FILTER "bin;cue;iso"
#define GAME_JOIN "P2 presses Start at Character Select to join the fight."

#define GAME_BODY 0x181315u
#define GAME_FIELD 0x100d0eu
#define GAME_EDGE 0x4f3833u
#define GAME_SURFACE 0x241c1cu
#define GAME_TEXT 0xfff5e9u
#define GAME_SOFT 0xc7b7afu
#define GAME_ACCENT 0xffac65u
#define GAME_GOLD 0xffac5au

#define GAME_EDITIONS 1
#define GAME_ARCHIVE "--arcade-zip"
#define GAME_VARIANT "--clone-zip"
#define GAME_TOGGLE_1 "--no-textures"
#define GAME_TOGGLE_2 "--no-geometry"
#define GAME_TOGGLE_3 "--no-sfx"
#define GAME_OPT_IN_1 "--fighter-detail"
#define GAME_OPT_IN_2 "--smooth-fighters"
#define GAME_ARCHIVE_LABEL "System 12 ZIP"
#define GAME_ARCHIVE_FILTER "zip"
#define GAME_EDITION_HELP \
    "  --edition psx|enhanced|arcade|arcade-us\n" \
    "  --arcade-zip ehrgeiz.zip [--clone-zip ehrgeizua.zip]\n" \
    "  --music psx|mixed|arcade [--no-textures] [--no-geometry] [--no-sfx]\n" \
    "  --edition enhanced [--fighter-detail] [--smooth-fighters]   Local GPU effects"

static const char *const edition_ids[] = {"psx", "enhanced", "arcade", "arcade-us"};
static const char *const music_ids[] = {"psx", "mixed", "arcade"};
static int game_edition(const char *id) {
    for (int i = 0; id && i < 4; ++i) if (!strcmp(id, edition_ids[i])) return i + 1;
    return 0;
}
static int game_music(const char *id) {
    for (int i = 0; id && i < 3; ++i) if (!strcmp(id, music_ids[i])) return i + 1;
    return 0;
}

#define GAME_MEDIA_OPTIONS 1
static const char *game_media_options(const char **id, const char *disc, const char *world, const char *usa) {
    if (!*id) {
        if (usa) *id = "arcade-us";
        else if (world) *id = disc ? "enhanced" : "arcade";
        else if (disc) *id = "psx";
    }
    int n = game_edition(*id);
    if ((disc && n > 2) || (world && n == 1) || (usa && n != 4))
        return "Choose matching files for one edition. See --help.";
    return NULL;
}
