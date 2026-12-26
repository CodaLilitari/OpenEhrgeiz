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

/* Honours the one-time setup's HD texture switch. A directory explicitly
 * requested on the command line takes priority. */
static int installed_hd(void) {
    char *name=profile("us/launcher.ini");
    FILE *f=name ? viewer_path(name,0) : NULL;
    SDL_free(name);
    if (!f) return 1;
    char line[128];
    int enabled=1;
    for (int n=0; n<6; ++n) {
        if (!fgets(line,sizeof line,f)) break;
        if (n==5 && line[0]=='0') enabled=0;
    }
    fclose(f);
    return enabled;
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
    if (!o->no_textures && !o->textures && installed_hd()) {
        *textures=profile("us/packs/textures");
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
