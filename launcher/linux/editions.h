/* OpenEhrgeiz pages for the Linux launcher. No game files are embedded.
 * Copyright 2026 Andrei Kiralv. See LICENSE, LICENSE-ADDENDUM.md and NOTICE. */

static const char *const edition_names[] = {"PlayStation", "Enhanced", "Arcade · World", "Arcade · US"};
static const char *const mix_names[] = {"PSX soundtrack", "Keep PSX arrangements", "Arcade mixes"};
static const char *const features[] = {"HD textures", "Restored geometry", "Voices and effects",
                                       "Fighter detail", "Smooth fighters"};
static const char *const feature_help[] = {
    "Use textures built from your files. F6 switches textures during play.",
    "Use shared fighters and stages from the World archive in local play.",
    "Use voices and sound effects from the World archive.",
    "Light selected outfits in local play. Enable HD textures for the matching materials.",
    "Steady selected fighters and round Koji's elbows and knees in local play."
};
static const char *const sources[] = {"US disc    ·    SLUS-00809", "US disc + optional ehrgeiz.zip",
                                      "ehrgeiz.zip    ·    EG2", "ehrgeiz.zip   +   ehrgeizua.zip    ·    EG3"};
static const char *const local_paths[] = {"game/disc.bin", "media/ehrgeiz.zip", "media/ehrgeizua.zip"};
static const char *const placeholders[] = {"SLUS-00809   ·   .cue or .bin", "ehrgeiz.zip", "ehrgeizua.zip"};
static const char *const instructions[] = {
    "Select your US CUE or raw BIN. Your original stays unchanged.",
    "The disc works on its own. Add the optional World ZIP to enable geometry and arcade sound.",
    "Choose the World archive. Keep the ZIP intact. Setup verifies and installs the game locally.",
    "The US revision uses both the World archive and the smaller US archive. Keep both zipped."
};
static field world, usa;
static field *const inputs[] = {&disc, &world, &usa};
static int edition, music = 1;
static bool effects[] = {true, true, true, false, false};
static const char *media_error;

static bool uses_file(int i) { return i == 0 ? edition < 2 : i == 1 ? edition != 0 : edition == 3; }
static bool cached_file(int i) { return previewing ? installed : exists(in(home, local_paths[i])); }
static bool has_selection(void) {
    for (int i = 0; i < 3; i++) if (uses_file(i) && *inputs[i]->text) return true;
    return false;
}

static void save_edition(FILE *f) {
    fprintf(f, "%s\n%s\n", edition_ids[edition], music_ids[music]);
    for (int i = 0; i < 5; i++) fprintf(f, "%d\n", effects[i]);
}

static void load_edition(options *o, char lines[][40]) {
    if (o->edition || !game_edition(lines[3])) return;
    o->edition = edition_ids[game_edition(lines[3]) - 1];
    if (!o->music && game_music(lines[4])) o->music = music_ids[game_music(lines[4]) - 1];
    for (int i = 0; i < 3; i++) if (!strcmp(lines[5 + i], "0")) o->disabled[i] = true;
    for (int i = 0; i < 2; i++) if (!strcmp(lines[8 + i], "1")) o->enabled[i] = true;
}

static void selected_edition(options *o) {
    o->edition = edition_ids[edition];
    o->music = music_ids[music];
    for (int i = 0; i < 3; i++) o->disabled[i] = !effects[i];
    for (int i = 0; i < 2; i++) o->enabled[i] = edition == 1 && effects[3 + i];
}

static bool edition_status(void) {
    if (online) say_status("Use matching builds and editions. Online PSX fights use original geometry.", false);
    else if (edition >= 2) say_status(wasd ? "Tab or Select inserts a coin. Press Enter or Start to play." :
                                          "Right Shift or Select inserts a coin. Press Enter or Start to play.", false);
    else return false;
    return true;
}

/* Check presence for the label. The setup helper verifies the hashes before launch. */
static bool edition_installed(void) {
    static const char *const targets[] = {"ehrgeiz-play-boot", "ehrgeiz-play-top00", "ehrgeiz-play-ez00",
                                          "ehrgeiz-play-rpg00", "ehrgeiz-play-batflg00", "ehrgeiz-play-batpnl00"};
    static const char *const board[] = {"arcade_main.exe", "ehrgeiz-play-arcade", "roms/mainrom.bin",
                                        "roms/bankedroms_raw.bin", "roms/sub_h83002.bin", "roms/c352_wave0.bin"};
    char root[PATH + 256];
    snprintf(root, sizeof root, "%s/%s", home, edition == 3 ? "arcade-eg3" : edition == 2 ? "arcade-eg2" : "game");
    if (!exists(in(root, "ready.json")) || !exists(in(root, "libSDL3.so.0"))) return false;
    if (edition >= 2) {
        for (size_t i = 0; i < SDL_arraysize(board); ++i) if (!exists(in(root, board[i]))) return false;
        return cached_file(1) && (edition != 3 || cached_file(2));
    }
    for (size_t i = 0; i < SDL_arraysize(targets); ++i) if (!exists(in(root, targets[i]))) return false;
    return cached_file(0) && (!edition ||
        (exists(in(home, "packs/ready.json")) && exists(in(home, "packs/textures/ready.json")) &&
         (!cached_file(1) || (exists(in(home, "packs/geometry/ready.json")) && exists(in(home, "packs/audio/ready.json"))))));
}

static void select_edition(int i) {
    edition = i;
    if (!previewing) installed = edition_installed();
    choosing = !installed || has_selection();
    const char *play = edition < 2 ? "Play (recompiled)" : "Play";
    snprintf(setup_label, sizeof setup_label, "%s", !choosing ? play : has_selection() ? "Set up and play" : "Choose files…");
    usual_status();
}

static void open_media(void) {
    media_error = NULL;
    show(MEDIA);
}

static void prepare_edition(const options *o) {
    if (o->archive) set_field(&world, o->archive);
    if (o->variant) set_field(&usa, o->variant);
    music = game_music(o->music) ? game_music(o->music) - 1 : 1;
    for (int i = 0; i < 3; i++) effects[i] = !o->disabled[i];
    for (int i = 0; i < 2; i++) effects[3 + i] = o->enabled[i];
    select_edition(SDL_max(0, game_edition(o->edition) - 1));
    if (o->setup) open_media(); else show(MAIN);
}

static void accept_file(int i, const char *text) {
    if (i < 0 || i > 2 || !uses_file(i)) return;
    open_media();
    if (!text) media_error = "No file chooser is installed. Drop the file here or paste its path.";
    else if (strlen(text) >= sizeof disc.text) media_error = "Path too long. Choose a shorter file path.";
    else set_field(inputs[i], text);
}

static void drop_file(const char *text) {
    const char *ext = strrchr(text, '.');
    if (!ext || strcasecmp(ext, ".zip")) {
        if (edition >= 2) select_edition(0);
        accept_file(0, text);
        return;
    }
    const char *file = strrchr(text, '/');
    bool clone = !strcasecmp(file ? file + 1 : text, "ehrgeizua.zip");
    if (clone) select_edition(3);
    else if (edition == 0) select_edition(disc.text[0] ? 1 : 2);
    accept_file(clone ? 2 : 1, text);
}

/* An image dropped on the launcher can be opened directly in Native fighter. */
static void media_path(int i, char path[sizeof disc.text]) {
    const char *start = inputs[i]->text;
    start += strspn(start, " \t");
    size_t n = strlen(start);
    while (n && strchr(" \t", start[n - 1])) n--;
    if (n > 1 && (start[0] == '"' || start[0] == '\'') && start[n - 1] == start[0]) { start++; n -= 2; }
    memcpy(path, start, n);
    path[n] = 0;
}

static bool prepare_media(options *o) {
    if (shown == MAIN && choosing && !has_selection()) { open_media(); return false; }
    static char paths[3][PATH];
    const char **out[] = {&o->disc, &o->archive, &o->variant};
    for (int i = 0; i < 3; i++) {
        if (!uses_file(i)) continue;
        char path[sizeof disc.text];
        media_path(i, path);
        if (!*path && (cached_file(i) || (i == 1 && edition == 1))) continue;
        if (!*path || !realpath(path, paths[i])) {
            open_media();
            media_error = !i ? "Choose the US disc (CUE or raw BIN) to continue." :
                            i == 1 ? "Choose ehrgeiz.zip (World) to continue." : "Choose ehrgeizua.zip (US) to continue.";
            ui.focus = 2 + 2 * (i - (edition >= 2));
            return false;
        }
        *out[i] = paths[i];
    }
    select_edition(edition);
    return true;
}

static bool edition_panel(float top, int flags) {
    rows(edition_names, 4, top + 43, edition, !busy, select_edition);
    const char *intro = edition == 0 ? "The original PlayStation game with all fighters, Practice, Brand New Quest and minigames." :
                        edition == 1 ? "Keep the full PlayStation roster. Add higher-detail fighters, restored stages and arcade sound." :
                        "Play the original System 12 arcade game. Select inserts a coin. No PlayStation disc required.";
    write_text(intro, 40, top + 110, 768, 15, 0, GAME_SOFT);
    char source[150];
    snprintf(source, sizeof source, "%s     /     %s", !choosing ? "Installed" : has_selection() ? "Files selected" : "SOURCE", sources[edition]);
    write_text(source, 40, top + 144, edition < 2 ? 390 : 560, 15, 1, GAME_ACCENT);
    bool match = edition < 2 && button("Native Versus", 310, top + 306, 191, 47, flags);
    if (match || (edition < 2 && button("Native fighter", 438, top + 123, 164, 41, flags))) {
        if (busy || installing || previewing) return true;
        if (match && online) {
            say_status("Native Versus is local. Select Solo, Two players or Keyboard + pad.", true);
            return true;
        }
        static char viewer[PATH + 256];
        snprintf(viewer, sizeof viewer, "%s/app/engine/ehrgeiz-fighter", base);
        if (access(viewer, X_OK)) {
            say_status("Native player missing. Extract the complete release archive.", true);
            return true;
        }
        static char image[sizeof disc.text];
        media_path(0, image);
        if (*image && access(image, R_OK)) {
            say_status("Disc image missing. Check Files and options.", true);
            return true;
        }
        int n = 0;
        next_program[n++] = viewer;
        if (match) {
            next_program[n++] = "--versus";
            if (mode == 1 || mode == 2) next_program[n++] = "--local";
            if (mode == 2) next_program[n++] = "--pad2";
            if (wasd) next_program[n++] = "--wasd";
            if (!effects[0]) next_program[n++] = "--no-textures";
            else if (effects[3]) next_program[n++] = "--fighter-detail";
        }
        if (*image || (match && cached_file(0))) {
            static char cache[PATH + 64];
            if (!*image) snprintf(cache, sizeof cache, "%s/%s", home, local_paths[0]);
            next_program[n++] = "--disc";
            next_program[n++] = *image ? image : cache;
        }
        next_program[n] = NULL;
        quit = true;
        return true;
    }
    if (button("Files and options", 611, top + 123, 197, 41, flags)) { open_media(); return true; }
    return false;
}

static void select_music(int i) { music = i; }

static void media_page(void) {
    const float top = BANNER;
    char title[96];
    snprintf(title, sizeof title, "%s    /    %s", edition_names[edition], installed ? "Files and options" : "One-time setup");
    write_text(title, 40, top + 18, 768, 24, 1, GAME_TEXT);
    const char *hint = instructions[edition];
    int row = 0;
    for (int i = 0; i < 3; i++) {
        if (!uses_file(i)) continue;
        float y = top + 69 + 55 * row++;
        const char *name = !i ? "US DISC" : i == 2 ? "US PROGRAM" : edition == 1 ? "WORLD  /  OPT." : "WORLD ROM";
        write_text(name, 40, y + 23, 118, 13, 1, GAME_ACCENT);
        text_field(inputs[i], cached_file(i) ? "Installed locally · browse to replace" : placeholders[i], 164, y, 485, true);
        if (button("Browse…", 659, y, 149, 46, 0)) browse_for(i);
    }
    if (edition == 1) {
        for (int i = 0; i < 5; ++i) {
            float x = 40 + (i % 3) * 258, y = top + 175 + (i / 3) * 34;
            bool focus = ui.marked && ui.focus == ui.count;
            if (check_box(features[i], x, y, 251, 34, effects[i], true)) effects[i] = !effects[i];
            if (focus || (!ui.marked && ui.x >= x && ui.x < x+251 && ui.y >= y && ui.y < y+34))
                hint = feature_help[i];
        }
        write_text("F7    /    Disc music in battle", 556, top + 226, 252, 14, 1, GAME_ACCENT);
        rows(mix_names, 3, top + 248, music, true, select_music);
        if (button("Apply options", 181, top + 309, 166, 46, 0)) {
            select_edition(edition);
            show(MAIN);
            if (!save_settings()) say_status("Could not save preferences.", true);
            return;
        }
    } else {
        write_text(edition ? "INSERT COIN    /    Select on a gamepad, Right Shift on Classic or Tab on WASD." :
                   "DISC FORMAT    /    Single-track Mode 2, 2352 bytes per sector. Keep the BIN beside the CUE.",
                   40, top + 230, 768, 14, 1, GAME_ACCENT);
    }
    write_text(media_error ? media_error : hint, 40, top + 50, 768, 15, 0, media_error ? GAME_GOLD : GAME_SOFT);
    if (button("Back", 40, top + 309, 129, 46, 0)) { select_edition(edition); show(MAIN); return; }
    if (button(installed ? "Apply and play" : "Set up and play", 500, top + 304, 308, 53, PRIMARY)) begin_play();
}
