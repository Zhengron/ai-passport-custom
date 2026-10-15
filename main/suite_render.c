#include "suite.h"
#define C(r,g,b) ((uint16_t)((((r)>>3)<<11)|(((g)>>2)<<5)|((b)>>3)))
#define INK C(18,31,45)
#define MINT C(116,238,194)
#define GOLD C(255,201,104)
static void box(uint16_t *p,int x,int y,int w,int h,uint16_t c) {
    int right=x+w,bottom=y+h;if(x<0)x=0;if(y<0)y=0;
    if(right>120)right=120;
    if(bottom>160)bottom=160;
    for(int j=y;j<bottom;j++)for(int i=x;i<right;i++)p[j*120+i]=c;
}
static void disc(uint16_t *p,int x,int y,int r,uint16_t c) {
    for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++)if(i*i+j*j<=r*r)box(p,x+i,y+j,1,1,c);
}
static void outline(uint16_t *p,int x,int y,int w,int h,uint16_t c) {
    box(p,x,y,w,1,c);box(p,x,y+h-1,w,1,c);box(p,x,y,1,h,c);box(p,x+w-1,y,1,h,c);
}
static void rocket(uint16_t *p,int x,int y,unsigned fire) {
    box(p,x-5,y+28,10,10,fire ? GOLD : C(245,103,65));box(p,x-3,y+36,6,6,C(255,231,146));
    box(p,x-9,y+3,18,28,C(205,220,221));box(p,x-7,y,14,30,C(236,243,231));
    for(int j=0;j<10;j++)box(p,x-j/2,y-10+j,j+1,1,C(227,87,92));
    box(p,x+6,y+3,3,24,C(129,163,178));disc(p,x,y+10,6,INK);disc(p,x,y+10,4,C(81,182,222));
    box(p,x-2,y+7,3,2,C(191,241,252));box(p,x-13,y+20,5,13,C(227,87,92));box(p,x+9,y+20,5,13,C(178,53,78));
    box(p,x-6,y+29,12,3,INK);
}
static void home(uint16_t *p,const suite_t *s) {
    unsigned pulse=(s->visual_ms/250)%2;
    for(int i=0;i<26;i++){int x=(i*37+11)%120,y=48+(i*29)%73;box(p,x,y,1,1,i%3 ? C(101,140,162) : GOLD);}
    if(s->theme==0)rocket(p,60,76+(int)pulse,pulse);
    else if(s->theme==1) {
        for(int i=0;i<65;i++)box(p,28+i,88+(i%5)/2,1,2,C(157,120,92));
        disc(p,60,83,20,C(129,93,151));disc(p,55,78,16,C(211,160,191));
        box(p,42,77,28,3,C(239,189,173));box(p,44,87,31,3,C(171,112,157));
        for(int i=0;i<65;i++)box(p,28+i,94-(i%5)/2,1,2,GOLD);
    }else if(s->theme==2) {
        disc(p,60,82,12,C(92,168,199));disc(p,58,79,9,C(175,239,235));
        box(p,34,87,52,8,C(124,152,166));box(p,39,85,42,4,C(210,227,219));box(p,42,95,36,4,C(70,94,120));
        for(int x=42;x<80;x+=9)box(p,x,90,4,3,pulse ? GOLD : MINT);
        for(int y=100;y<121;y+=3)box(p,50-(y-100)/3,y,20+(y-100)*2/3,1,C(42,77,88));
    }else {
        box(p,40,70,9,17,GOLD);box(p,71,70,9,17,GOLD);box(p,43,75,4,7,C(232,125,127));box(p,73,75,4,7,C(232,125,127));
        box(p,39,82,42,30,C(233,185,115));box(p,42,80,36,33,GOLD);box(p,43,110,34,4,C(148,111,76));
        box(p,48,90,4,pulse ? 2 : 5,INK);box(p,68,90,4,pulse ? 2 : 5,INK);
        box(p,58,97,5,3,C(211,102,112));box(p,60,100,1,4,INK);box(p,55,104,11,1,INK);
        box(p,32,98,17,1,C(210,225,212));box(p,73,98,17,1,C(210,225,212));
    }
}
static void fruit(uint16_t *p,int x,int y,unsigned kind) {
    if(kind==0){box(p,x-1,y-9,9,2,MINT);box(p,x+4,y-7,1,7,MINT);disc(p,x-5,y+5,6,C(227,70,101));disc(p,x+5,y+5,6,C(177,47,78));box(p,x-7,y+2,3,2,C(255,180,171));}
    else if(kind==1){disc(p,x,y,10,GOLD);box(p,x-10,y-2,21,5,C(244,215,105));box(p,x-5,y-5,6,2,C(255,244,173));box(p,x+4,y-10,6,2,MINT);}
    else if(kind==2){box(p,x-2,y-10,4,4,GOLD);box(p,x-6,y-7,12,13,GOLD);box(p,x-9,y+6,18,3,C(237,172,53));disc(p,x,y+11,2,GOLD);box(p,x-4,y-4,3,8,C(255,238,151));}
    else {box(p,x-10,y-10,20,5,C(246,102,117));for(int j=0;j<21;j++)box(p,x+5-j/3,y-7+j,5,1,C(246,102,117));box(p,x-9,y-9,14,2,C(255,207,172));}
}
static void die(uint16_t *p,int x,int y,unsigned n) {
    box(p,x-13,y-13,29,29,C(8,18,31));box(p,x-15,y-15,28,28,C(242,233,210));
    box(p,x-13,y-13,24,24,C(255,249,228));box(p,x+10,y-12,3,25,C(174,174,166));
    if(n%2)disc(p,x-1,y-1,2,C(202,59,76));
    if(n>1){disc(p,x-8,y-8,2,INK);disc(p,x+6,y+6,2,INK);}
    if(n>3){disc(p,x+6,y-8,2,INK);disc(p,x-8,y+6,2,INK);}
    if(n==6){disc(p,x-8,y-1,2,INK);disc(p,x+6,y-1,2,INK);}
}
void suite_render(const suite_t *s,uint16_t p[RACER_W*RACER_H]) {
    if(s->page==SUITE_RACER){racer_render(&s->racer,p);return;}
    box(p,0,0,120,160,INK);
    for(int y=0;y<160;y+=8)box(p,0,y,120,1,C(21,36,49));
    if(s->page==SUITE_HOME)home(p,s);
    else if(s->page==SUITE_MENU) {
        for(int i=0;i<7 && i+(s->selected/7)*7<SUITE_MENU_COUNT;i++){int y=35+i*14;bool active=i==s->selected%7;box(p,8,y,104,12,active ? C(40,80,84) : C(27,44,59));
            outline(p,8,y,104,12,active ? MINT : C(48,70,86));box(p,12,y+4,4,4,active ? GOLD : C(80,117,133));}
    }else if(s->page==SUITE_WEATHER){
        int code=s->weather_code;
        disc(p,60,66,13,GOLD);disc(p,57,63,10,C(255,222,113));
        box(p,59,48,2,4,GOLD);box(p,59,81,2,4,GOLD);box(p,42,65,4,2,GOLD);box(p,75,65,4,2,GOLD);
        if(code>0){disc(p,51,68,12,C(133,160,182));disc(p,65,65,14,C(208,224,230));box(p,39,70,40,10,C(208,224,230));box(p,42,77,34,3,C(151,177,195));}
        if(code==45 || code==48){box(p,39,82,42,2,C(151,177,195));box(p,45,87,32,2,C(151,177,195));}
        if((code>=51 && code<=67) || (code>=80 && code<=82)){for(int i=0;i<3;i++)box(p,47+i*12,82+(int)(s->visual_ms/250%3),3,5,MINT);}
        if((code>=71 && code<=77) || (code>=85 && code<=86)){for(int i=0;i<3;i++){box(p,46+i*12,85,5,1,C(232,241,248));box(p,48+i*12,83,1,5,C(232,241,248));}}
        if(code>=95){box(p,59,79,7,5,GOLD);box(p,55,84,8,3,GOLD);box(p,60,87,3,4,GOLD);}
    }else if(s->page==SUITE_SLOTS) {
        box(p,8,47,104,56,C(56,74,85));outline(p,8,47,104,56,GOLD);
        for(int i=0;i<3;i++){box(p,12+i*33,51,29,47,C(232,225,205));
            unsigned symbol=s->slots.spinning && s->slots.elapsed<(unsigned)(450+i*250) ? (s->slots.elapsed/80+i)%4 : s->slots.result[i];
            fruit(p,26+i*33,73,symbol);}
    }else if(s->page==SUITE_GOMOKU) {
        box(p,7,31,106,106,C(223,181,117));
        for(int i=0;i<15;i++){box(p,11+i*7,35,1,99,C(110,84,58));box(p,11,35+i*7,99,1,C(110,84,58));}
        for(int y=3;y<=11;y+=4)for(int x=3;x<=11;x+=4)disc(p,11+x*7,35+y*7,1,C(90,68,45));
        for(int i=0;i<225;i++)if(s->gomoku.board[i]){int x=11+(i%15)*7,y=35+(i/15)*7;
            disc(p,x+1,y+1,3,C(127,98,62));disc(p,x,y,3,s->gomoku.board[i]==1 ? C(19,31,37) : C(247,241,215));
            box(p,x-1,y-2,2,1,s->gomoku.board[i]==1 ? C(73,88,91) : C(255,255,246));}
        int x=11+(s->gomoku.cursor%15)*7,y=35+(s->gomoku.cursor/15)*7;outline(p,x-3,y-3,7,7,C(236,69,85));
    }else if(s->page==SUITE_2048) {
        for(int i=0;i<16;i++){uint32_t v=s->tiles.cells[i];unsigned level=0;while(v>2){v>>=1;level++;}
            uint16_t color=level>6 ? C(180,113,70) : C(49+level*17,79+level*13,92+level*7);
            box(p,10+(i%4)*25,37+(i/4)*25,23,23,s->tiles.cells[i] ? color : C(31,49,64));
            outline(p,10+(i%4)*25,37+(i/4)*25,23,23,C(83,103,110));}
    }else if(s->page==SUITE_DICE) {
        for(unsigned i=0;i<s->dice.count;i++){int x=s->dice.count==1 ? 60 : s->dice.count==2 ? 40+(int)i*40 : 23+(int)i*37;
            die(p,x,76,s->dice.rolling ? (s->dice.elapsed/90+i)%6+1 : s->dice.faces[i]);}
    }else if(s->page==SUITE_FLASH) {
        box(p,10,34,100,97,C(35,58,75));outline(p,10,34,100,97,MINT);
        unsigned progress=s->flash.box[s->flash.index];for(unsigned i=0;i<5;i++)box(p,41+(int)i*8,120,5,3,i<=progress ? MINT : C(66,85,103));
    }else if(s->page==SUITE_POMO) {
        unsigned minutes=s->pomo.rest ? 5 : s->pomo.preset==0 ? 15 : s->pomo.preset==1 ? 25 : 45;
        unsigned total=minutes*60000u,done=(total-s->pomo.remaining)*96u/total;
        box(p,12,105,96,5,C(49,72,86));box(p,12,105,(int)done,5,s->pomo.rest ? MINT : GOLD);
        disc(p,60,74,28,C(34,57,73));outline(p,30,44,60,60,s->pomo.rest ? MINT : GOLD);
    }else if(s->page==SUITE_CLOCK) {
        for(int i=0;i<5;i++){box(p,14,38+i*18,92,15,i==s->clock.field ? C(42,83,86) : C(27,44,59));
            outline(p,14,38+i*18,92,15,i==s->clock_draft.field ? MINT : C(53,74,90));}
    }
}
