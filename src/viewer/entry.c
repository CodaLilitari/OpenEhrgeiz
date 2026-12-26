/* Process entry for the viewer and its command-line checks.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include <stdlib.h>

int viewer_command(int argc, char **argv);

#if defined(_WIN32) && !defined(EHR_WINDOW)
/* SDL_main supplies UTF-8 for the windowed executable. Use wide arguments
 * in a Windows console build to preserve file names in every locale. */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

int wmain(int argc, wchar_t **wide) {
    char **argv = calloc((size_t)argc + 1, sizeof *argv);
    if (!argv) return 1;
    int result = 1;
    for (int i = 0; i < argc; ++i) {
        int n = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1, NULL, 0, NULL, NULL);
        if (!n || !(argv[i] = malloc((size_t)n)) ||
            !WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, wide[i], -1, argv[i], n, NULL, NULL))
            goto done;
    }
    result = viewer_command(argc, argv);
done:
    for (int i = 0; i < argc; ++i) free(argv[i]);
    free(argv);
    return result;
}

#else
#ifdef EHR_WINDOW
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#endif

int main(int argc, char **argv) {
    return viewer_command(argc, argv);
}
#endif
