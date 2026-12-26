/* Share the Enhanced texture-pack format without the translated player.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "hd.h"
#include <SDL3/SDL.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#if SDL_VERSION_ATLEAST(3,4,0)
typedef struct candidates {
    match_body *body;
    char key[EHR_TILES][17];
    unsigned area[EHR_TILES];
} candidates;

static unsigned dimension(const char **name) {
    unsigned n = 0;
    while (**name >= '0' && **name <= '9') {
        n = n*10 + (unsigned)(*(*name)++ - '0');
        if (n > 4096) return 0;
    }
    return n;
}

static unsigned big(const uint8_t *p) {
    return (unsigned)p[0]<<24 | (unsigned)p[1]<<16 | (unsigned)p[2]<<8 | p[3];
}

static SDL_Surface *tile(const char *directory, const char *file, unsigned w, unsigned h) {
    char *path = NULL;
    if (SDL_asprintf(&path,"%s%s",directory,file) < 0) return NULL;
    SDL_IOStream *stream = SDL_IOFromFile(path,"rb");
    SDL_free(path);
    if (!stream) return NULL;
    uint8_t header[24];
    if (SDL_GetIOSize(stream) > 32*1024*1024 ||
        SDL_ReadIO(stream,header,sizeof header) != sizeof header ||
        memcmp(header,"\x89PNG\r\n\x1a\n\0\0\0\rIHDR",16) ||
        big(header+16) != w || big(header+20) != h || SDL_SeekIO(stream,0,SDL_IO_SEEK_SET) != 0) {
        SDL_CloseIO(stream);
        return NULL;
    }
    SDL_Surface *png = SDL_LoadPNG_IO(stream,true);
    if (!png) return NULL;
    SDL_Surface *surface = NULL;
    if (png->w == (int)w && png->h == (int)h)
        surface = SDL_ConvertSurface(png,SDL_PIXELFORMAT_ARGB8888);
    SDL_DestroySurface(png);
    return surface;
}

static SDL_EnumerationResult SDLCALL accept(void *user, const char *directory, const char *file) {
    candidates *list = user;
    if (strlen(file) < 24 || file[16] != '_') return SDL_ENUM_CONTINUE;
    const char *p = file+17;
    unsigned w = dimension(&p);
    if (!w || *p++ != 'x') return SDL_ENUM_CONTINUE;
    unsigned h = dimension(&p);
    if (!h || SDL_strcasecmp(p,".png")) return SDL_ENUM_CONTINUE;
    match_body *body = list->body;
    for (unsigned i = 0; i < body->suit.mesh.tiles; ++i) {
        if (w*h <= list->area[i] || SDL_strncasecmp(file,list->key[i],16)) continue;
        SDL_Surface *s = tile(directory,file,w,h);
        if (!s) continue;
        if (s->pitch == (int)w*4 && match_replace(body,i,s->pixels,w,h)) {
            if (list->area[i]) --body->hd.replacements;
            list->area[i] = w*h;
        }
        SDL_DestroySurface(s);
    }
    return SDL_ENUM_CONTINUE;
}
#endif

unsigned match_hd(match_body *body, const char *folder) {
    if (!body || !body->original.pixels || body->suit.mesh.tiles > EHR_TILES || !folder || !*folder)
        return 0;
#if SDL_VERSION_ATLEAST(3,4,0)
    if (!body->hd.pixels) {
        candidates list = {0};
        list.body = body;
        for (unsigned i = 0; i < body->suit.mesh.tiles; ++i)
            snprintf(list.key[i],17,"%016" PRIx64,match_tile_id(body,i));
        SDL_EnumerateDirectory(folder,accept,&list);
    }
#endif
    return body->hd.replacements;
}
