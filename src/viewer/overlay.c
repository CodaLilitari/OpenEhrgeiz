/* Hand-drawn 5 by 7 lettering, transport controls and a joint overlay.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "overlay.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789/.+-:<>[]";
static const uint8_t glyphs[][7] = {
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
    {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{30,1,1,14,16,16,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14},{1,1,2,4,8,16,16},{0,0,0,0,0,12,12},
    {0,4,4,31,4,4,0},{0,0,0,31,0,0,0},{0,12,12,0,12,12,0},
    {2,4,8,16,8,4,2},{8,4,2,1,2,4,8},{14,8,8,8,8,8,14},{14,2,2,2,2,2,14}
};
_Static_assert(sizeof glyphs / sizeof glyphs[0] == sizeof chars - 1, "font mismatch");

typedef struct canvas { uint32_t *data; int width, height; } canvas;
static const uint32_t ivory = 0xfffff4e3, amber = 0xffffa254, muted = 0xffb8c2d2;
static const uint32_t aqua = 0xff6cf2e8, ink = 0xff090914;

static void box(canvas a, int x, int y, int w, int h, uint32_t rgb) {
    int right = x + w < a.width ? x + w : a.width;
    int end = y + h < a.height ? y + h : a.height;
    for (int j = y < 0 ? 0 : y; j < end; ++j)
        for (int i = x < 0 ? 0 : x; i < right; ++i) a.data[j*a.width + i] = rgb;
}

static void dot(canvas a, int x, int y, int radius, uint32_t color) {
    for (int i = -radius; i <= radius; ++i) {
        int w = (int)sqrtf((float)(radius*radius - i*i));
        box(a, x - w, y + i, 2*w + 1, 1, color);
    }
}

void joint_line(ehr_target dst, ehr_xy a, ehr_xy b, unsigned color, int tip) {
    canvas s = {dst.color, (int)dst.width, (int)dst.height};
    float x = b.x - a.x, y = b.y - a.y;
    int n = (int)fmaxf(fabsf(x), fabsf(y)) + 1, size = 1 + s.height/650;
    for (int i = 1; i >= 0; --i)
        for (int j = 0; j <= n; ++j)
            dot(s, (int)(a.x + x*j/n), (int)(a.y + y*j/n), size + i, i ? ink : color);
    if (tip) {
        dot(s, (int)a.x, (int)a.y, size*3, ink);
        dot(s, (int)a.x, (int)a.y, size*2, ivory);
        dot(s, (int)b.x, (int)b.y, size*3, ink);
        dot(s, (int)b.x, (int)b.y, size*2, ivory);
    }
}

static void print(canvas a, int x, int y, int size, const char *text, uint32_t color, int big) {
    int bold = big ? (size + 1)/3 : 0;
    for (; *text; ++text, x += 6*size) {
        const char *p = strchr(chars, *text);
        if (!p) continue;
        const uint8_t *rows = glyphs[p - chars];
        for (int row = 0; row < 7; ++row) {
            int skew = big ? (6 - row)*size/4 : 0;
            for (int i = 0; i < 5; ++i)
                if (rows[row] & (16 >> i))
                    box(a, x + i*size + skew, y + row*size, size + bold, size, color);
        }
    }
}

static void label(canvas a, int x, int y, int size, const char *text, uint32_t color) {
    print(a, x + 1, y + size, size, text, ink, 0);
    print(a, x, y, size, text, color, 0);
}

static void right(canvas a, int x, int y, int size, const char *text, uint32_t color) {
    label(a, x - ((int)strlen(text)*6 - 1)*size, y, size, text, color);
}

static void guide(canvas a, int size, int pad) {
    static const char *const keys[][3] = {
        {"PLAY OR PAUSE","SPACE","SOUTH"},
        {"STEP ONE TICK","COMMA / PERIOD","LB / RB"},
        {"CHANGE MOTION","LEFT / RIGHT","DPAD LEFT / RIGHT"},
        {"BIND VIEW","V","DPAD DOWN"},
        {"LOOP SEQUENCE","T","DPAD UP"},
        {"MOTION BANK","B","BACK"},
        {"COSTUME","C","NORTH"},
        {"SHOW JOINTS","J","WEST"},
        {"ORBIT AND TILT","W A S D OR DRAG","LEFT STICK"},
        {"ZOOM","MOUSE WHEEL","LT / RT"},
        {"AUTO ORBIT","O","RIGHT STICK CLICK"},
        {"RESET CAMERA","R","LEFT STICK CLICK"},
        {"SLOWER / FASTER","- / +","RIGHT STICK Y"},
        {"HIDE READOUT","H","EAST"},
        {"CLOSE HELP","F1 OR ESC","START"}
    };
    for (int i = 0; i < a.width*a.height; ++i)
        a.data[i] = 0xff000000u | ((a.data[i] >> 3) & 0x001f1f1fu);
    int x = a.width/2 - 134*size, y = a.height/2 - 105*size;
    box(a, x, y, 268*size, size, amber);
    label(a, x, y + 9*size, 2*size, "CONTROLS", ivory);
    right(a, x + 268*size, y + 15*size, size, pad ? "GAMEPAD" : "KEYBOARD", amber);
    y += 30*size;
    for (unsigned i = 0; i < sizeof keys/sizeof keys[0]; ++i) {
        label(a, x, y, size, keys[i][0], muted);
        right(a, x + 268*size, y, size, keys[i][pad ? 2 : 1], ivory);
        y += 12*size;
    }
    box(a, x, y, 268*size, size, amber);
}

void overlay(uint32_t *pixels, unsigned w, unsigned h, const viewer *v) {
    canvas a = {pixels, (int)w, (int)h};
    int n = (int)((h + 45)/285);
    if (n < 1) n = 1;
    while (n > 1 && (w < (unsigned)(350*n) || h < (unsigned)(215*n))) --n;
    if (v->help) {
        guide(a, (int)(h/235), v->pad);
        return;
    }
    int x = a.width/27, y = a.height/19, end = a.width - x;
    char buf[80];
    box(a, x, y, n*3, n*7, amber);
    label(a, x + n*8, y, n, "OPEN EHRGEIZ", amber);
    label(a, x + n*86, y, n, "/  NATIVE FIGHTER", muted);
    int big = n*3;
    print(a, x + n, y + n*16, big, "KOJI MASUDA", ink, 1);
    print(a, x, y + n*14, big, "KOJI", ivory, 1);
    print(a, x + 30*big, y + n*14, big, "MASUDA", amber, 1);
    snprintf(buf, sizeof buf, "COSTUME  0%u", v->outfit);
    right(a, end, y, n, buf, ivory);
    if (v->binding)
        snprintf(buf, sizeof buf, "BIND VIEW");
    else if (v->sequence)
        snprintf(buf, sizeof buf, "LOOP / %s", v->tick < 30 ? "IDLE" : v->tick < 70 ? "PUNCH" : "KICK");
    else snprintf(buf, sizeof buf, "%s  %03u", v->record == KOJI ? "KOJI" : "SHARED", v->index);
    right(a, end, y + 14*n, 2*n, buf, aqua);
    int bar = a.height - a.height/12, length = end - x;
    if (v->binding) {
        label(a, x, bar - 13*n, n, "REFERENCE T-POSE", aqua);
        right(a, end, bar - 13*n, n, "25 BONE INDICES", muted);
        box(a, x, bar, length, n, amber);
        label(a, x, bar + 8*n, n, v->pad ? "DPAD DOWN  RETURN    WEST  JOINTS" :
                                            "V  RETURN    J  JOINTS", muted);
        right(a, end, bar + 8*n, n, v->pad ? "START  HELP" : "F1  HELP", ivory);
        return;
    }
    box(a, x, bar - n, length, 4*n, ink);
    box(a, x, bar, length, n, 0xff67697a);
    int now = (int)(v->tick*(unsigned)(length - n)/(viewer_length(v) - 1));
    box(a, x, bar, now, n, amber);
    box(a, x + now - n, bar - 2*n, 3*n, 5*n, ivory);
    snprintf(buf, sizeof buf, "%s   %gX", v->paused ? "PAUSED" : "PLAYING", (double)v->speed);
    label(a, x, bar - 13*n, n, buf, v->paused ? amber : aqua);
    snprintf(buf, sizeof buf, "TICK %03u / %03u", v->tick, viewer_length(v) - 1);
    right(a, end, bar - 13*n, n, buf, ivory);
    label(a, x, bar + 8*n, n, v->pad ? "DPAD  MOTION    SOUTH  PLAY / PAUSE" :
                                        "< >  MOTION    SPACE  PLAY / PAUSE", muted);
    right(a, end, bar + 8*n, n, v->pad ? "START  HELP" : "F1  HELP", ivory);
}

static void centered(canvas a, int y, int size, const char *s, uint32_t color) {
    label(a, (a.width - ((int)strlen(s)*6 - 1)*size)/2, y, size, s, color);
}

/* First use on a machine without the US install. The floor rings and type
 * use the same palette as the playback view. */
void start_screen(uint32_t *pixels, const char *error, int hover) {
    canvas a = {pixels, START_WIDTH, START_HEIGHT};
    for (int y = 0; y < a.height; ++y) {
        for (int x = 0; x < a.width; ++x) {
            float u = (x - 480.f)/540, v = y/540.f;
            float r = sqrtf(u*u + (v - .5f)*(v - .5f));
            unsigned l = (unsigned)(34*fmaxf(0, 1 - r*1.45f)) + (unsigned)((x*41 ^ y*71) % 3);
            uint32_t rgb = 0xff080b15u + l*0x010102u;
            if (fabsf(r - .744f) < .0014f || fabsf(r - .757f) < .0014f) rgb = 0xff533c34;
            if (fabsf(r - .687f) < .001f) rgb = 0xff383746;
            pixels[y*a.width + x] = rgb;
        }
    }
    box(a, 48, 38, 6, 14, amber);
    label(a, 64, 38, 2, "OPEN EHRGEIZ  /  NATIVE FIGHTER", ivory);
    right(a, 912, 38, 2, "SLUS-00809", aqua);
    print(a, 217, 112, 8, "KOJI MASUDA", ink, 1);
    print(a, 215, 106, 8, "KOJI", ivory, 1);
    print(a, 455, 106, 8, "MASUDA", amber, 1);
    centered(a, 214, 3, "DROP YOUR US PLAYSTATION IMAGE HERE", ivory);
    centered(a, 254, 2, "RAW BIN OR DATA ISO     /     FOR A CUE USE THE BIN BESIDE IT", muted);
    box(a, 312, 306, 336, 58, hover ? ivory : amber);
    print(a, 347, 328, 2, "CHOOSE IMAGE   [ENTER]", ink, 0);
    if (error) centered(a, 392, 2, error, amber);
    else centered(a, 392, 2, "THE VIEWER READS YOUR IMAGE IN PLACE", aqua);
    label(a, 48, 488, 2, "PRESS F1 DURING PLAYBACK FOR CONTROLS", muted);
    right(a, 912, 488, 2, "ESC  CLOSE", ivory);
}
