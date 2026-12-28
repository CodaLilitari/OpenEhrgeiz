/* The same title screen, score and pause menus for window and replay.
 * Copyright 2026 Andrei Kiralv. See NOTICE. */
#include "play.h"
#include "viewer/font.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef uint32_t *surface;
enum { W = UI_WIDTH, H = UI_HEIGHT, CX = W/2 };
static const uint32_t cream = 0xfffff2d8, steel = 0xffaebccb, gold = 0xffffae53,
                      mint = 0xff66f9df, ink = 0xff090c16, frost = 0xffeafbff;

static uint32_t tint(uint32_t a, uint32_t b, unsigned k) {
    unsigned r = ((a&0xff00ff)*(256-k)+(b&0xff00ff)*k)&0xff00ff00;
    unsigned g = ((a&0xff00)*(256-k)+(b&0xff00)*k)&0xff0000;
    return 0xff000000u | ((r|g)>>8);
}

static void line(surface p, int x, int y, int w, unsigned rgb) {
    if (y<0 || y>=H || x>=W || x+w<=0) return;
    if (x<0) { w+=x; x=0; }
    if (x+w>W) w=W-x;
    p += y*W + x;
    for (int j=0; j<w; ++j) p[j]=rgb;
}

static void box(surface p, int x, int y, int w, int h, unsigned rgb) {
    for (int j=0; j<h; ++j) line(p,x,y+j,w,rgb);
}

static void plate(surface p, int x, int y, int w, int h, int chamfer, unsigned rgb) {
    for (int j=0; j<h; ++j) {
        int d = j < h-1-j ? j : h-1-j;
        int side = d<chamfer ? chamfer-d : 0;
        line(p,x+side,y+j,w-2*side,rgb);
    }
}

static void glyph(surface p, int x, int y, int size, const char *text, unsigned color, int italic) {
    for (; *text; ++text,x+=6*size) {
        const char *c = strchr(chars,*text >= 'a' && *text <= 'z' ? *text-'a'+'A' : *text);
        if (!c) continue;
        const uint8_t *rows = glyphs[c-chars];
        for (int j=0; j<7*size; ++j) {
            int dx = italic ? (7*size-1-j)/5 : 0;
            unsigned rgb = italic ? tint(color,ink,j*57/(7*size)) : color;
            for (int i=0; i<5; ++i)
                if (rows[j/size] & (16>>i))
                    line(p,x+i*size+dx,y+j,size+(italic ? (size+2)/4 : 0),rgb);
        }
    }
}

static void title(surface p, int x, int y, int size, const char *s, unsigned rgb) {
    int n = size >= 6 ? size/2 : 2;
    glyph(p,x+1,y+n,size,s,ink,1);
    glyph(p,x,y,size,s,rgb,1);
}

static void center(surface p, int x, int y, int size, const char *s, unsigned rgb) {
    glyph(p,x-(int)strlen(s)*3*size+size/2,y,size,s,rgb,0);
}

static void rtext(surface p, int x, int y, int size, const char *s, unsigned rgb) {
    glyph(p,x-(int)strlen(s)*6*size+size,y,size,s,rgb,0);
}

static void rivet(surface p, int x, int y, unsigned color) {
    for (int i=-7; i<=7; ++i) {
        int n=7-abs(i);
        line(p,x-n,y+i,2*n+1,i<0 ? frost : steel);
        if (n>1) line(p,x-n+2,y+i,2*n-3,color);
    }
}

static void signboard(surface p, int y, int w, int h) {
    int x = CX-w/2;
    plate(p,x-4,y+5,w+8,h+2,19,0xaa050711);
    plate(p,x-2,y-2,w+4,h+4,16,ink);
    plate(p,x,y,w,h,14,0xff8596a8);
    plate(p,x+1,y+1,w-2,h-2,14,0xf5070d19);
    line(p,x+17,y+1,w-34,0xffe0e4e1);
    line(p,x+17,y+4,w-34,0xff4b586e);
    line(p,x+24,y+h-5,w-48,0xff303f57);
    rivet(p,x+19,y+18,gold);
    rivet(p,x+w-19,y+18,gold);
}

static void setup(const match *g, surface p) {
    const match_options *o=&g->options;
    const char *labels[]={"MATCH","PLAYER 1","PLAYER 2","ARENA","FIRST TO","VIDEO","SOUND FX","ONE PAD"};
    const char *modes[]={"VS CPU","VS PLAYER","CPU VS CPU"};
    const char *wins[]={"1 WIN","2 WINS","3 WINS"};
    const char *values[]={modes[o->mode],ehr_outfit_find(o->record[0])->costume,
                          ehr_outfit_find(o->record[1])->costume,ehr_stage_name(o->stage),wins[o->wins-1],
                          o->enhanced ? "ENHANCED" : "ORIGINAL",o->audio ? "ON" : "OFF",
                          o->mode == DEMO ? "SPECTATE" : o->mode != LOCAL ? "PLAYER 1" : o->single_pad ? "PLAYER 2" : "PLAYER 1"};
    signboard(p,67,438,572);
    center(p,CX,92,2,"OPEN EHRGEIZ",gold);
    title(p,476,124,9,"VERSUS",cream);
    char course[48];
    snprintf(course,sizeof course,"NATIVE   /   ARENA %02u OF %02u",o->stage+1,EHR_STAGES);
    center(p,CX,204,2,course,mint);
    line(p,454,236,372,0xff43536a);
    for (int i=0; i<BEGIN; ++i) {
        int y=242+38*i, sel=g->selection==(unsigned)i;
        if (sel) {
            plate(p,446,y,388,36,5,0xff18404a);
            box(p,446,y+3,4,30,mint);
            glyph(p,613,y+11,2,"<",mint,0);
            glyph(p,812,y+11,2,">",mint,0);
        } else line(p,456,y+36,368,0xff232c3b);
        glyph(p,464,y+11,2,labels[i],sel ? mint : steel,0);
        center(p,718,y+11,2,values[i],sel ? frost : cream);
    }
    int sel=g->selection==BEGIN;
    plate(p,451,554,378,58,8,sel ? cream : 0xff394250);
    plate(p,453,556,374,54,7,sel ? gold : 0xff222838);
    center(p,CX,573,3,"START MATCH",sel ? ink : cream);
    box(p,0,662,W,58,0xed070b15);
    line(p,0,662,W,0xff526075);
    glyph(p,39,685,2,"ARROWS  /  CHANGE",cream,0);
    center(p,CX,685,2,g->selection==ONE || g->selection==TWO ?
           "ENTER OR A  /  COSTUME     F1  /  CONTROLS" :
           "ENTER  /  ACCEPT     F1  /  CONTROLS",mint);
    rtext(p,W-39,685,2,"ESC  /  QUIT",cream);
    const char *badge[]={"P1","P2"};
    unsigned replacements=0;
    for (unsigned i=0; i<2; ++i) {
        int x=i ? 1075 : 205;
        plate(p,x-150,580,300,67,10,0xdc090d19);
        center(p,x,591,2,o->mode==DEMO || (o->mode==SOLO && i) ? "CPU" : badge[i],i ? gold : mint);
        const char *name=ehr_outfit_find(o->record[i])->name;
        int small=strlen(name)>15;
        center(p,x,small ? 616 : 613,small ? 2 : 3,name,cream);
        replacements+=g->models.fighter[i].hd.replacements;
    }
    plate(p,28,26,240,36,6,0xe0090c16);
    char info[48];
    snprintf(info,sizeof info,"%u GAMEPAD%s",g->pads,g->pads==1 ? "" : "S");
    center(p,148,37,2,info,steel);
    plate(p,W-268,26,240,36,6,0xe0090c16);
    snprintf(info,sizeof info,"%u HD TILES",replacements);
    center(p,W-148,37,2,o->enhanced && replacements ? info : "DISC TEXTURES",steel);
}

static void controls(surface p, int wasd) {
    box(p,0,0,W,H,0x70030710);
    signboard(p,94,832,536);
    title(p,492,134,6,"CONTROLS",mint);
    static const char *rows[][4]={
        {"ACTION","P1","P2","GAMEPAD"},
        {"MOVE","ARROWS","IJKL","STICK / D-PAD"},
        {"HIGH","A / S","U / O","WEST / NORTH"},
        {"LOW","Z / SPACE","N","SOUTH"},
        {"CROUCH","3 / E","9 / P","RT / RB"},
        {"JUMP","1 / Q","7 / Y","LT / LB"},
        {"GRAB","F","H / KP4","EAST"},
        {"POWER","X","M / KP6","R STICK CLICK"},
        {"PAUSE","ESC","ESC","START"}
    };
    int xs[]={275,455,615,827};
    for (unsigned i=0; i<sizeof rows/sizeof rows[0]; ++i) {
        int y=193+32*i;
        static const char *alt[]={"P1 WASD","WASD","C / V","E / SPACE","R / CTRL","Q / SHIFT","F","X","ESC"};
        for (unsigned j=0; j<4; ++j)
            glyph(p,xs[j],y,2,wasd && j==1 ? alt[i] : rows[i][j],!i ? gold : j ? cream : steel,0);
        line(p,272,y+26,736,0xff344154);
    }
    center(p,CX,489,2,"STAND TO GUARD HIGH. CROUCH TO GUARD LOW.",mint);
    center(p,CX,512,2,"IN A FRONT HOLD TRY HIGH OR LOW. MOVE TO SHOVE.",cream);
    center(p,CX,540,2,"F11 FULL SCREEN   F2 VIDEO   F3 SOUND   F4 LAYOUT",steel);
    center(p,CX,573,2,"ENTER OR SOUTH  /  BACK",gold);
}

static void meter(const match *g, surface p, int i) {
    const ehr_combatant *a=g->duel.player+i;
    const unsigned accent=i ? gold : mint;
    const char *name=ehr_outfit_find(g->options.record[i])->name;
    int x=i ? 693 : 49;
    unsigned life=a->life*532/EHR_LIFE, trail=a->trail*532/EHR_LIFE;
    plate(p,x-8,35,554,44,9,ink);
    plate(p,x-6,37,550,40,8,steel);
    plate(p,x-4,39,546,36,7,0xff283048);
    unsigned bar=life<125 ? 0xffff6442 : accent;
    for (int j=0; j<24; ++j) {
        int offset=(i ? j : 23-j)/3;
        int bx=x+3+offset;
        line(p,bx,45+j,532,0xff120e1a);
        line(p,bx+(i ? 0 : 532-trail),45+j,trail,0xffa12942);
        unsigned rgb=j<4 ? tint(frost,bar,j*48) : tint(bar,ink,(j-4)*6);
        line(p,bx+(i ? 0 : 532-life),45+j,life,rgb);
        for (int k=1; k<4; ++k) line(p,bx+k*133,45+j,2,0xff263647);
    }
    plate(p,i ? 925 : 54,76,300,40,8,0xe00a0e1c);
    const char *tag = g->options.mode==DEMO || (g->options.mode==SOLO && i) ? "CPU" : i ? "P2" : "P1";
    center(p,i ? 1187 : 93,89,2,tag,accent);
    int letters = (int)strlen(name);
    int size = letters > 12 ? 2 : 3;
    title(p,i ? 1147-letters*6*size : 132,85+(3-size)*4,size,name,cream);
    /* The thin bar drains toward the clock, like the life gauge. */
    int px = i ? 720 : 360;
    int fill = (int)(a->meter*200/EHR_METER);
    unsigned charge = a->meter < a->cost ? 0xffd17c55 : accent;
    plate(p,px-6,79,212,39,6,0xe00a0e1c);
    center(p,i ? px+155 : px+45,86,2,"POWER",charge);
    box(p,px,105,200,8,0xff303344);
    if (fill) {
        int left = px + (i ? 0 : 200-fill);
        box(p,left,105,fill,8,tint(charge,ink,80));
        box(p,left,105,fill,3,charge);
    }
    for (int k=1; k<8; ++k) box(p,px+25*k,105,1,8,ink);
    for (unsigned k=0; k<g->options.wins; ++k) {
        int cx=i ? 735+24*(int)k : 545-24*(int)k;
        plate(p,cx-12,78,24,27,4,ink);
        rivet(p,cx,91,g->victories[i]>k ? accent : 0xff293340);
    }
    if (g->flash[i]) {
        int strength=g->flash[i]*14;
        box(p,i ? 50 : W-55,40,6,32,((unsigned)strength<<24)|0x00fffcf8);
    }
    if (g->streak[i]>=2 && g->since_hit[i]<38) {
        char combo[32];
        snprintf(combo,sizeof combo,"%u HITS",g->streak[i]);
        title(p,i ? W-212 : 63,145,4,combo,accent);
    }
}

static void score(const match *g, surface p) {
    for (int j=0; j<130; ++j)
        line(p,0,j,W,((unsigned)(130-j)<<24)|0x00060b13u);
    meter(g,p,0);
    meter(g,p,1);
    plate(p,573,17,134,98,24,ink);
    plate(p,575,19,130,94,23,steel);
    plate(p,577,21,126,90,21,0xff191f2b);
    plate(p,581,25,118,82,18,ink);
    char clock[16], round[32];
    unsigned seconds=g->duel.clock/EHR_CLOCK_UNIT;
    snprintf(clock,sizeof clock,"%02u",seconds);
    snprintf(round,sizeof round,"R%u",g->round);
    center(p,CX,34,6,clock,seconds<=10 ? 0xffff6e49 : cream);
    center(p,CX,85,2,round,gold);
    if (g->screen==PLAYING && g->age<90 && !g->options.quick) {
        plate(p,CX-114,624,228,44,9,0xe3070e19);
        center(p,CX,636,3,"FIGHT",gold);
    }
}

static void banner(surface p, int y, const char *name, const char *line1, const char *line2) {
    signboard(p,y,636,217);
    int size=strlen(name)>13 ? 5 : 7;
    title(p,CX-(int)strlen(name)*size*3,y+50,size,name,cream);
    center(p,CX,y+129,2,line1,mint);
    center(p,CX,y+168,2,line2,gold);
}

void match_overlay(const match *g, surface p) {
    memset(p,0,W*H*sizeof *p);
    if (g->screen==SETUP) setup(g,p);
    else if (g->screen==HELP) controls(p,g->options.wasd);
    else if (g->screen==PAUSE) {
        box(p,0,0,W,H,0x6a020514);
        banner(p,255,"PAUSED","ENTER  RESUME     R  RESTART     F1  CONTROLS","M  /  MATCH SETUP");
    } else if (g->screen==RESULT) {
        char name[48], detail[64];
        int w=match_winner(g);
        if (w==2) {
            snprintf(name,sizeof name,"DRAW");
            snprintf(detail,sizeof detail,"%u - %u",g->victories[0],g->victories[1]);
        } else {
            snprintf(name,sizeof name,"%s WINS",ehr_outfit_find(g->options.record[w])->name);
            snprintf(detail,sizeof detail,"%u - %u    /    %u HITS    /    %u DAMAGE",
                     g->victories[0],g->victories[1],g->stats[w].hits,g->stats[w].damage);
        }
        banner(p,20,name,detail,"ENTER  REMATCH      ESC  MATCH SETUP");
    } else if (g->options.hud) {
        score(g,p);
        if (g->screen==READY || g->screen==FINISHED) {
            char msg[32];
            if (g->screen==READY) snprintf(msg,sizeof msg,"ROUND %u",g->round);
            else snprintf(msg,sizeof msg,"%s",g->duel.winner==2 ? "DRAW" : g->duel.timed_out ? "TIME" : "K.O.");
            plate(p,435,523,410,85,14,0xea070d19);
            title(p,CX-(int)strlen(msg)*24,538,8,msg,g->screen==READY ? mint : gold);
        }
    }
}

/* Downsample the transparent overlay into the CPU framebuffer. */
void match_composite(ehr_target dst, const uint32_t *ui) {
    for (unsigned y=0; y<dst.height; ++y) {
        unsigned sy=(2*y+1)*H/(2*dst.height);
        uint32_t *p=dst.color+y*dst.width;
        for (unsigned x=0; x<dst.width; ++x) {
            unsigned sx=(2*x+1)*W/(2*dst.width);
            uint32_t color=ui[sy*W+sx];
            if (color>>24) p[x]=tint(p[x],color,(color>>24)+1);
        }
    }
}
