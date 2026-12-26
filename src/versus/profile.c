/* The standalone match can reuse a US installation, or remember a
 * separately selected image. Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "play.h"
#include "viewer/viewer.h"
#include <SDL3/SDL.h>
#include <string.h>

static char *profile(const char *file) {
    char *name=NULL;
#ifdef _WIN32
    const char *base=SDL_getenv("LOCALAPPDATA");
    const char *extra="";
#else
    const char *base=SDL_getenv("XDG_DATA_HOME"), *extra="";
    if (!base || base[0]!='/') {
        base=SDL_getenv("HOME");
        extra="/.local/share";
    }
#endif
    if (base && *base && SDL_asprintf(&name,"%s%s/OpenEhrgeiz/%s",base,extra,file)>=0)
        return name;
    return NULL;
}

/* The optional detail directory includes the ordinary Enhanced tiles.
 * Old profiles without detail keep their original texture directory. */
static char *installed_pack(int detail) {
    char *name=profile("us/launcher.ini");
    FILE *f=name ? viewer_path(name,0) : NULL;
    SDL_free(name);
    char line[128];
    int enabled=1;
    if (f && !detail) {
        for (int n=0; n<9 && fgets(line,sizeof line,f); ++n) {
            if (n==5 && line[0]=='0') enabled=0;
            if (n==8 && line[0]=='1') detail=1;
        }
    }
    if (f) fclose(f);
    if (!enabled) return NULL;
    if (detail) {
        char *marker=profile("us/packs/detail/fighters.json");
        int ready=marker && SDL_GetPathInfo(marker,NULL);
        SDL_free(marker);
        if (ready) return profile("us/packs/detail");
    }
    return profile("us/packs/textures");
}

static viewer_disc *remembered(void) {
    char *name=profile("native/disc.txt");
    if (!name) return NULL;
    SDL_IOStream *s=SDL_IOFromFile(name,"rb");
    SDL_free(name);
    if (!s) return NULL;
    Sint64 size=SDL_GetIOSize(s);
    char *p=size>0 && size<131072 ? SDL_malloc((size_t)size+1) : NULL;
    viewer_disc *d=NULL;
    if (p && SDL_ReadIO(s,p,(size_t)size)==(size_t)size) {
        p[size]=0;
        if (strlen(p)==(size_t)size) d=viewer_open_image(p);
    }
    SDL_free(p);
    SDL_CloseIO(s);
    return d;
}

static void remember(const char *path) {
    char *dir=profile("native");
    char *name=profile("native/disc.txt");
    if (!dir || !name || !SDL_CreateDirectory(dir) || !SDL_SaveFile(name,path,strlen(path)))
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_WARNING,"OpenEhrgeiz",
                                "Cannot save the disc path. Select your image again next time.",NULL);
    SDL_free(dir);
    SDL_free(name);
}

int match_open(match_options *o, viewer_disc **d, char **textures) {
    if (!o->no_textures && !o->textures) {
        *textures=installed_pack(o->fighter_detail);
        o->textures=*textures;
    }
    if (!o->pick) {
        if (!o->disc) *d=remembered();
        if (!*d) *d=viewer_open_image(o->disc);
    }
    if (!*d && !o->disc && o->window && !o->frames) {
        char *picked=NULL;
        int ok=viewer_choose(d,&picked);
        if (ok && *d && picked) remember(picked);
        SDL_free(picked);
        if (!ok) return -1;
        if (!*d) return 0;
    }
    return 1;
}
