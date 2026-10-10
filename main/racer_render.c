#include "racer.h"

#define RGB(r,g,b) ((uint16_t)((((r)>>3)<<11)|(((g)>>2)<<5)|((b)>>3)))
static void rect(uint16_t *p, int x, int y, int w, int h, uint16_t c) {
    int x1 = x + w, y1 = y + h;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x1 > RACER_W) x1 = RACER_W;
    if (y1 > RACER_H) y1 = RACER_H;
    for (int j = y; j < y1; ++j)
        for (int i = x; i < x1; ++i) p[j * RACER_W + i] = c;
}
static void car(uint16_t *p, int x, int y, unsigned kind) {
    uint16_t dark = RGB(13,23,29), body = kind ? RGB(222,156,55) : RGB(222,55,68);
    uint16_t light = kind ? RGB(255,208,112) : RGB(255,121,114);
    rect(p,x-11,y+3,23,29,RGB(24,30,31)); /* cast shadow */
    rect(p,x-11,y+4,4,7,dark); rect(p,x+7,y+4,4,7,dark);
    rect(p,x-11,y+23,4,7,dark); rect(p,x+7,y+23,4,7,dark);
    rect(p,x-8,y,16,30,dark);
    rect(p,x-7,y+1,14,28,body);
    rect(p,x-5,y,10,2,light); rect(p,x-6,y+2,2,24,light);
    rect(p,x+5,y+3,2,25,kind ? RGB(161,103,37) : RGB(153,27,45));
    rect(p,x-5,y+8,10,7,dark); rect(p,x-4,y+9,8,4,RGB(87,162,190));
    rect(p,x-4,y+9,3,2,RGB(186,231,235));
    rect(p,x-4,y+16,8,6,light); rect(p,x-3,y+17,6,4,body);
    rect(p,x-5,y+23,10,4,dark); rect(p,x-4,y+23,8,2,RGB(53,103,131));
    rect(p,x-6,y+2,3,2,RGB(255,244,185)); rect(p,x+3,y+2,3,2,RGB(255,244,185));
    rect(p,x-6,y+28,3,1,RGB(255,78,54)); rect(p,x+3,y+28,3,1,RGB(255,78,54));
    if (kind) {
        rect(p,x-5,y+15,1,8,dark); rect(p,x+4,y+15,1,8,dark); /* roof rails */
        rect(p,x-3,y+26,6,5,dark); rect(p,x-2,y+27,4,3,RGB(93,99,94));
        rect(p,x-6,y+5,12,1,RGB(247,224,179));
    } else {
        rect(p,x-1,y+2,2,6,RGB(255,225,198)); /* racing stripe */
        rect(p,x-1,y+16,2,6,RGB(255,225,198));
        rect(p,x-9,y+27,18,2,dark); /* rear wing */
    }
}
static void obstacle(uint16_t *p, int x, int y, unsigned kind) {
    uint16_t ink = RGB(33,35,35);
    rect(p,x-9,y+14,20,5,RGB(23,30,30));
    if (kind == 0) {
        rect(p,x-8,y+14,16,3,ink);
        for (int j=0; j<14; ++j) {
            int half = 2+j/3;
            rect(p,x-half,y+j,half*2,1, j==5 || j==6 || j==10 || j==11 ? RGB(255,236,185) : RGB(240,122,41));
        }
        rect(p,x-1,y+1,1,3,RGB(255,187,93));
    } else if (kind == 1) {
        rect(p,x-8,y,16,15,ink); rect(p,x-7,y+1,14,13,RGB(225,177,67));
        for (int j=1; j<14; ++j) for (int i=-7; i<7; ++i)
            if (((i+j+24)/4)%2) rect(p,x+i,y+j,1,1,RGB(57,63,65));
        rect(p,x-7,y+1,14,2,RGB(255,219,138));
        rect(p,x-7,y+15,3,3,ink); rect(p,x+4,y+15,3,3,ink);
    } else {
        rect(p,x-5,y,9,2,RGB(143,154,152)); rect(p,x-8,y+2,15,12,RGB(85,99,99));
        rect(p,x-6,y+1,11,14,RGB(112,126,125)); rect(p,x-8,y+13,16,4,RGB(58,71,73));
        rect(p,x-5,y+3,6,5,RGB(175,183,168)); rect(p,x+3,y+8,3,5,RGB(63,80,85));
        rect(p,x-3,y+10,5,3,RGB(91,109,108));
    }
}
void racer_render(const racer_t *g, uint16_t p[RACER_W * RACER_H]) {
    rect(p,0,0,120,160,RGB(41,65,54));
    int offset = (int)(g->distance_mm / 400) % 22;
    for (int y=-22;y<160;y+=22) {
        rect(p,2,y+offset,10,2,RGB(68,89,65));
        rect(p,109,y+offset+9,7,2,RGB(78,101,70));
    }
    rect(p,14,0,92,160,RGB(58,67,76));
    rect(p,16,0,88,160,RGB(47,56,66));
    for(int y=0;y<160;y+=4) {
        rect(p,18+(y*7)%83,y,1,1,RGB(61,71,79));
        rect(p,14,y,2,4, ((y+offset)/8)%2 ? RGB(228,210,170) : RGB(194,75,58));
        rect(p,104,y,2,4, ((y+offset)/8)%2 ? RGB(228,210,170) : RGB(194,75,58));
    }
    for(int y=-22;y<160;y+=22) {
        rect(p,45,y+offset,1,11,RGB(218,217,185));
        rect(p,74,y+offset,1,11,RGB(218,217,185));
    }
    if(g->phase==RACER_SELECT) {
        car(p,39,75,0); car(p,81,75,1);
        rect(p,g->car ? 68:26,110,26,2,RGB(105,239,183));
    } else {
        for(unsigned i=0;i<RACER_OBSTACLES;++i)
            if(g->obstacles[i].active)
                obstacle(p,31+g->obstacles[i].lane*29,g->obstacles[i].y/1000,g->obstacles[i].kind);
        car(p,31+g->lane*29,112,g->car);
        if(g->phase==RACER_CRASHED) {
            int x=31+g->lane*29;
            rect(p,x-12,109,24,2,RGB(255,227,131));
            rect(p,x-14,107,2,5,RGB(255,106,62)); rect(p,x+12,107,2,5,RGB(255,106,62));
        }
    }
}
