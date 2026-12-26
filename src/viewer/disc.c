/* Copyright 2026 Andrei Kiralv. See data/disc-files-us.tsv and NOTICE. */
#include "disc.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>
#endif

enum { RAW = 2352, SECTOR = 2048 };

static int sectors(FILE *f, unsigned stride, unsigned lba, unsigned count, uint8_t *dst) {
    if (fseek(f, (long)lba*stride, SEEK_SET)) return 0;
    if (stride == SECTOR) return fread(dst, SECTOR, count, f) == count;
    for (unsigned i = 0; i < count; ++i) {
        uint8_t raw[RAW];
        if (fread(raw, 1, RAW, f) != RAW || raw[15] != 2 || (raw[18] & 32)) return 0;
        memcpy(dst + i*SECTOR, raw + 24, SECTOR);
    }
    return 1;
}

static int identify(FILE *f, unsigned stride) {
    uint8_t cnf[SECTOR];
    static const char id[] = "SLUS_008.09";
    return sectors(f, stride, 23, 1, cnf) && !memcmp(cnf + 14, id, sizeof id - 1);
}

viewer_disc *viewer_read_disc(FILE *f) {
    if (!f) return NULL;
    unsigned stride = identify(f, RAW) ? RAW : identify(f, SECTOR) ? SECTOR : 0;
    if (!stride) return NULL;
    viewer_disc *d = malloc(sizeof *d);
    if (!d) return NULL;
    ehr_bytes data = {d->data, sizeof d->data};
    if (!sectors(f, stride, 753 + EHR_EZ_DATA_OFFSET/SECTOR, sizeof d->data/SECTOR, d->data) ||
        !sectors(f, stride, 1212, sizeof d->allbin/SECTOR, d->allbin) ||
        !ehr_combat_catalog(data, (ehr_bytes){d->allbin, sizeof d->allbin}, &d->assets) ||
        !ehr_motion_read_tables(data, &d->tables)) {
        free(d);
        return NULL;
    }
    return d;
}

int viewer_costume(const viewer_disc *d, unsigned number, ehr_costume *out) {
    if (!d || (number != 1 && number != 2)) return 0;
    return ehr_costume_load(&d->assets, (ehr_bytes){d->data, sizeof d->data},
                            number == 1 ? 204 : 207, out);
}

FILE *viewer_path(const char *path, int write) {
#ifdef _WIN32
    wchar_t wide[32768];
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, 32768)) return NULL;
    return _wfopen(wide, write ? L"wbx" : L"rb");
#else
    return fopen(path, write ? "wbx" : "rb");
#endif
}

static FILE *installed(void) {
#ifdef _WIN32
    wchar_t path[32768];
    const wchar_t *base = _wgetenv(L"LOCALAPPDATA");
    if (!base || !*base || wcslen(base) + 64 >= 32768) return NULL;
    swprintf(path, 32768, L"%ls\\OpenEhrgeiz\\us\\game\\disc.bin", base);
    return _wfopen(path, L"rb");
#else
    const char *base = getenv("XDG_DATA_HOME");
    int use_xdg = base && *base == '/';
    if (!use_xdg) base = getenv("HOME");
    char path[4096];
    if (!base || !*base || strlen(base) + 64 >= sizeof path) return NULL;
    snprintf(path, sizeof path, "%s%s/OpenEhrgeiz/us/game/disc.bin", base, use_xdg ? "" : "/.local/share");
    return fopen(path, "rb");
#endif
}

static int same(const char *s, const char *upper) {
    if (!s) return 0;
    while (*s && toupper((unsigned char)*s) == *upper) { ++s; ++upper; }
    return !*s && !*upper;
}

static char *field(char **line) {
    char *p = *line + strspn(*line, " \t");
    if (!*p) return NULL;
    if (*p == '"') {
        *line = strchr(++p, '"');
        if (!*line) { *line = p + strlen(p); return NULL; }
    } else {
        *line = p + strcspn(p, " \t");
    }
    if (**line) *(*line)++ = 0;
    return p;
}

/* Only a single raw track at zero in a sibling BIN. The disc reader needs
 * the original LBAs, so an offset track cannot be silently reinterpreted. */
static FILE *open_cue(const char *path) {
    FILE *cue = viewer_path(path, 0);
    if (!cue) return NULL;
    char bytes[16384];
    size_t n = fread(bytes, 1, sizeof bytes, cue);
    int ok = feof(cue) && !ferror(cue) && n < sizeof bytes && !memchr(bytes, 0, n);
    fclose(cue);
    if (!ok) return NULL;
    bytes[n] = 0;
    char *p = bytes, *name = NULL;
    if (n >= 3 && !memcmp(p, "\xef\xbb\xbf", 3)) p += 3;
    int track = 0, index = 0;
    while (*p) {
        char *line = p;
        p += strcspn(p, "\r\n");
        if (*p) *p++ = 0;
        char *key = field(&line);
        if (!key || same(key, "REM")) continue;
        if (same(key, "FILE")) {
            if (name || !(name = field(&line)) || strpbrk(name, "/\\:") ||
                !same(strrchr(name, '.'), ".BIN") || !same(field(&line), "BINARY")) return NULL;
        } else if (same(key, "TRACK")) {
            if (!name || track || !same(field(&line), "01") || !same(field(&line), "MODE2/2352"))
                return NULL;
            track = 1;
        } else if (same(key, "INDEX")) {
            if (!track || index || !same(field(&line), "01") || !same(field(&line), "00:00:00"))
                return NULL;
            index = 1;
        } else if (same(key, "PREGAP") || same(key, "POSTGAP")) return NULL;
    }
    if (!index || !name || strlen(path) > 32767) return NULL;
    const char *base = path;
    for (const char *q = path; *q; ++q) if (*q == '/' || *q == '\\') base = q + 1;
    size_t len = (size_t)(base - path);
    char *image = malloc(len + strlen(name) + 1);
    if (!image) return NULL;
    memcpy(image, path, len);
    memcpy(image + len, name, strlen(name) + 1);
    FILE *f = viewer_path(image, 0);
    free(image);
    if (f && !identify(f, RAW)) { fclose(f); return NULL; }
    return f;
}

viewer_disc *viewer_open_image(const char *path) {
    FILE *f = !path ? installed() : same(strrchr(path, '.'), ".CUE") ? open_cue(path) : viewer_path(path, 0);
    if (!f) return NULL;
    viewer_disc *d = viewer_read_disc(f);
    fclose(f);
    return d;
}
