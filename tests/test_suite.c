#include "suite.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void enter(suite_t *s,suite_page_t page){s->page=page;}
static void tick(suite_t *s,unsigned ms){suite_tick(s,ms);}
static unsigned nonempty(const tiles_t *t){unsigned n=0;for(int i=0;i<16;i++)n+=t->cells[i]!=0;return n;}
static void fill_no_five(gomoku_t *g){memset(g,0,sizeof *g);for(int i=0;i<225;i++)g->board[i]=((i%15+2*(i/15))%4)<2 ? 1 : 2;}
int main(void){
    suite_t s; suite_init(&s,0);assert(s.page==SUITE_HOME && s.rng && nonempty(&s.tiles)==2);
    suite_saved_t saved;suite_save(&s,&saved);assert(suite_load(&s,&saved));
    suite_t snapshot=s;saved.magic=0;assert(!suite_load(&s,&saved) && !memcmp(&s,&snapshot,sizeof s));
    suite_save(&s,&saved);saved.coins=SUITE_COIN_CAP+1;assert(!suite_load(&s,&saved));
    suite_save(&s,&saved);saved.theme=4;assert(!suite_load(&s,&saved));
    suite_save(&s,&saved);saved.boxes[23]=5;assert(!suite_load(&s,&saved));
    suite_save(&s,&saved);saved.coins=0;saved.race_best=123000;saved.tile_best=99;saved.pomo_completed=3;saved.reviews=5;saved.boxes[2]=4;assert(suite_load(&s,&saved));
    assert(!s.slots.coins && s.racer.best_mm==123000 && s.tiles.best==99 && s.flash.box[2]==4);
    suite_init(&s,42);suite_key(&s,SUITE_PREV);assert(s.theme==3);suite_key(&s,SUITE_NEXT);assert(!s.theme);
    suite_key(&s,SUITE_OK);assert(s.page==SUITE_MENU);
    suite_key(&s,SUITE_PREV);assert(s.selected==SUITE_MENU_COUNT-1);suite_key(&s,SUITE_NEXT);assert(!s.selected);
    for(int i=0;i<SUITE_MENU_COUNT;i++){s.selected=i;suite_key(&s,SUITE_OK);assert(s.page==(suite_page_t)(i<7?SUITE_RACER+i:SUITE_WEATHER+i-7));suite_key(&s,SUITE_BACK);assert(s.page==SUITE_MENU);}
    suite_key(&s,SUITE_BACK);assert(s.page==SUITE_HOME);
    enter(&s,SUITE_RACER);suite_key(&s,SUITE_PREV);suite_key(&s,SUITE_NEXT);suite_key(&s,SUITE_OK);assert(s.racer.phase==RACER_RUNNING);
    tick(&s,20);assert(s.racer.distance_mm==300);suite_key(&s,SUITE_BACK);assert(s.racer.phase==RACER_PAUSED);
    tick(&s,10000);assert(s.racer.distance_mm==300);enter(&s,SUITE_RACER);suite_key(&s,SUITE_DOUBLE);assert(s.racer.phase==RACER_SELECT);
    /* Fruit stakes cannot overdraft; outcomes settle once even off-page. */
    enter(&s,SUITE_SLOTS);suite_key(&s,SUITE_PREV);assert(!s.slots.bet_index);suite_key(&s,SUITE_NEXT);assert(s.slots.bet_index==1);
    s.slots.coins=0;suite_key(&s,SUITE_OK);assert(!s.slots.spinning);suite_key(&s,SUITE_DOUBLE);assert(s.slots.coins==100);
    suite_key(&s,SUITE_DOUBLE);assert(s.slots.coins==100);suite_key(&s,SUITE_OK);assert(s.slots.coins==95 && s.slots.spinning);
    suite_key(&s,SUITE_PREV);suite_key(&s,SUITE_NEXT);suite_key(&s,SUITE_OK);suite_key(&s,SUITE_DOUBLE);assert(s.slots.coins==95 && s.slots.bet_index==1);
    suite_key(&s,SUITE_BACK);s.slots.result[0]=s.slots.result[1]=s.slots.result[2]=3;tick(&s,999);assert(s.slots.spinning);tick(&s,1);assert(s.slots.coins==195 && s.slots.payout==100);
    tick(&s,UINT32_MAX);assert(s.slots.coins==195);
    for(int a=0;a<4;a++)for(int b=0;b<4;b++)for(int c=0;c<4;c++){
        s.slots.spinning=true;s.slots.elapsed=0;s.slots.result[0]=a;s.slots.result[1]=b;s.slots.result[2]=c;tick(&s,1000);assert(!s.slots.spinning);
    }
    s.slots.coins=SUITE_COIN_CAP;s.slots.spinning=true;s.slots.result[0]=s.slots.result[1]=s.slots.result[2]=3;tick(&s,1000);assert(s.slots.coins==SUITE_COIN_CAP);
    /* Four directions, no-op moves, one merge per tile, no score overflow. */
    uint32_t rng=42;tiles_t t={0};t.cells[0]=t.cells[1]=t.cells[2]=t.cells[3]=2;assert(tiles_move(&t,0,&rng));assert(t.cells[0]==4 && t.cells[1]==4 && t.score==8 && nonempty(&t)==3);
    for(unsigned direction=0;direction<4;direction++){memset(&t,0,sizeof t);t.cells[5]=2;t.cells[6]=2;assert(tiles_move(&t,direction,&rng));}
    memset(&t,0,sizeof t);t.cells[0]=2;uint32_t before=rng;assert(!tiles_move(&t,0,&rng) && rng==before);assert(!tiles_move(&t,4,&rng));
    memset(&t,0,sizeof t);for(int i=0;i<16;i++)t.cells[i]=((i%4+i/4)%2) ? 2 : 4;assert(!tiles_move(&t,0,&rng) && t.over);assert(!tiles_move(&t,0,&rng));
    memset(&t,0,sizeof t);t.cells[0]=t.cells[1]=1024;t.score=UINT32_MAX-10;assert(tiles_move(&t,0,&rng) && t.won && t.score==UINT32_MAX && t.best==UINT32_MAX);
    memset(&t,0,sizeof t);for(int i=0;i<16;i++)t.cells[i]=0x40000000u;assert(!tiles_move(&t,0,&rng) && t.over);
    enter(&s,SUITE_2048);s.tiles.best=99;suite_key(&s,SUITE_PREV);assert(s.tiles.direction==3);suite_key(&s,SUITE_NEXT);assert(!s.tiles.direction);suite_key(&s,SUITE_OK);suite_key(&s,SUITE_DOUBLE);assert(nonempty(&s.tiles)==2 && s.tiles.best==99);
    /* Gomoku human win, computer win/block, occupied squares and draws. */
    gomoku_t g={.cursor=112};gomoku_play(&g);assert(g.moves==2 && g.board[112]==1);gomoku_play(&g);assert(g.moves==2);
    g.winner=2;gomoku_play(&g);assert(g.moves==2);
    for(int d=0;d<4;d++){memset(&g,0,sizeof g);static const int steps[4]={1,15,16,14};for(int i=0;i<4;i++)g.board[50+i*steps[d]]=1;g.cursor=(uint8_t)(50+4*steps[d]);gomoku_play(&g);assert(g.winner==1);}
    memset(&g,0,sizeof g);for(int i=0;i<4;i++)g.board[105+i]=2;g.cursor=0;gomoku_play(&g);assert(g.winner==2);
    memset(&g,0,sizeof g);for(int i=0;i<4;i++)g.board[105+i]=1;g.cursor=200;gomoku_play(&g);assert(g.board[109]==2);
    fill_no_five(&g);g.cursor=224;g.board[224]=0;g.moves=224;gomoku_play(&g);assert(g.winner==3);
    fill_no_five(&g);g.cursor=224;g.board[224]=g.board[223]=0;g.moves=223;gomoku_play(&g);assert(g.winner==3);
    enter(&s,SUITE_GOMOKU);suite_key(&s,SUITE_PREV);assert(s.gomoku.cursor==111);suite_key(&s,SUITE_NEXT);assert(s.gomoku.cursor==112);suite_key(&s,SUITE_DOUBLE);assert(s.gomoku.axis);
    suite_key(&s,SUITE_PREV);assert(s.gomoku.cursor==97);suite_key(&s,SUITE_NEXT);assert(s.gomoku.cursor==112);suite_key(&s,SUITE_OK);s.gomoku.winner=1;suite_key(&s,SUITE_OK);assert(!s.gomoku.moves);
    s.gomoku.cursor=0;suite_key(&s,SUITE_PREV);assert(!s.gomoku.cursor);s.gomoku.cursor=224;suite_key(&s,SUITE_NEXT);assert(s.gomoku.cursor==224);
    /* Dice ranges/quantity and deterministic settling. */
    enter(&s,SUITE_DICE);suite_key(&s,SUITE_PREV);assert(s.dice.count==3);suite_key(&s,SUITE_NEXT);assert(s.dice.count==1);
    unsigned faces=0;for(int roll=0;roll<200;roll++){suite_key(&s,SUITE_OK);suite_key(&s,SUITE_NEXT);suite_key(&s,SUITE_OK);assert(s.dice.count==1);tick(&s,899);assert(s.dice.rolling);tick(&s,1);assert(!s.dice.rolling);for(int i=0;i<3;i++){assert(s.dice.faces[i]>=1 && s.dice.faces[i]<=6);faces|=1u<<s.dice.faces[i];}}assert(faces==126);
    /* Spaced review honors flip/grade, cap, earliest-card fallback and skip. */
    enter(&s,SUITE_FLASH);suite_key(&s,SUITE_NEXT);assert(!s.flash.reviews);suite_key(&s,SUITE_OK);suite_key(&s,SUITE_NEXT);assert(s.flash.reviews==1 && s.flash.box[0]==1);
    suite_key(&s,SUITE_OK);suite_key(&s,SUITE_PREV);assert(s.flash.reviews==2 && !s.flash.box[1]);suite_key(&s,SUITE_DOUBLE);assert(s.flash.index==3);
    for(int i=0;i<24;i++){s.flash.due[i]=100;s.flash.box[i]=4;}s.flash.index=0;s.flash.flipped=true;suite_key(&s,SUITE_NEXT);assert(s.flash.box[0]==4 && s.flash.index==0);
    s.flash.reviews=UINT32_MAX;s.flash.flipped=true;suite_key(&s,SUITE_NEXT);assert(s.flash.reviews==UINT32_MAX);
    /* Focus timer runs in menu, pauses, completes and carries elapsed across cycles. */
    enter(&s,SUITE_POMO);suite_key(&s,SUITE_PREV);assert(s.pomo.remaining==900000);suite_key(&s,SUITE_NEXT);assert(s.pomo.remaining==1500000);
    suite_key(&s,SUITE_OK);suite_key(&s,SUITE_PREV);assert(s.pomo.preset==1);suite_key(&s,SUITE_BACK);tick(&s,1499999);assert(s.pomo.remaining==1 && !s.pomo.alarms);tick(&s,1);assert(s.pomo.rest && s.pomo.completed==1 && s.pomo.alarms==1);
    enter(&s,SUITE_POMO);suite_key(&s,SUITE_OK);uint32_t remain=s.pomo.remaining;tick(&s,5000);assert(s.pomo.remaining==remain);suite_key(&s,SUITE_NEXT);assert(s.pomo.rest);
    suite_key(&s,SUITE_OK);tick(&s,300001);assert(!s.pomo.rest && s.pomo.remaining==1499999);suite_key(&s,SUITE_DOUBLE);assert(!s.pomo.running && !s.pomo.rest && s.pomo.remaining==1500000);
    s.pomo.running=true;s.pomo.completed=UINT32_MAX;s.pomo.alarms=UINT32_MAX;tick(&s,1500000);assert(s.pomo.completed==UINT32_MAX && s.pomo.alarms==UINT32_MAX);s.pomo.running=false;
    /* Offline clock cancel/edit, leap day, month/year roll, and date clamping. */
    enter(&s,SUITE_HOME);suite_key(&s,SUITE_DOUBLE);assert(s.page==SUITE_CLOCK);suite_key(&s,SUITE_PREV);assert(s.clock_draft.year==2099);suite_key(&s,SUITE_NEXT);assert(s.clock_draft.year==2026);
    s.clock_draft.year=2028;s.clock_draft.month=3;s.clock_draft.day=31;s.clock_draft.field=1;suite_key(&s,SUITE_PREV);assert(s.clock_draft.month==2 && s.clock_draft.day==29);
    s.clock_draft.field=2;suite_key(&s,SUITE_NEXT);assert(s.clock_draft.day==1);suite_key(&s,SUITE_PREV);assert(s.clock_draft.day==29);
    s.clock_draft.field=3;s.clock_draft.hour=0;suite_key(&s,SUITE_PREV);assert(s.clock_draft.hour==23);suite_key(&s,SUITE_NEXT);assert(!s.clock_draft.hour);
    s.clock_draft.field=4;s.clock_draft.minute=0;suite_key(&s,SUITE_PREV);assert(s.clock_draft.minute==59);suite_key(&s,SUITE_NEXT);assert(!s.clock_draft.minute);suite_key(&s,SUITE_OK);assert(s.clock.calibrated && s.page==SUITE_HOME);
    s.clock.hour=23;s.clock.minute=59;tick(&s,60000);assert(s.clock.month==3 && s.clock.day==1 && !s.clock.hour);
    s.clock.year=2099;s.clock.month=12;s.clock.day=31;s.clock.hour=23;s.clock.minute=59;tick(&s,60000);assert(s.clock.year==2026 && s.clock.month==1 && s.clock.day==1);
    suite_key(&s,SUITE_DOUBLE);suite_key(&s,SUITE_NEXT);suite_key(&s,SUITE_OK);suite_key(&s,SUITE_OK);suite_key(&s,SUITE_OK);suite_key(&s,SUITE_OK);suite_key(&s,SUITE_BACK);assert(s.clock.year==2026);
    suite_key(&s,(suite_key_t)99);s.page=(suite_page_t)99;suite_key(&s,SUITE_OK);
    /* Renderer canaries and every page/state/theme/outcome/sprite variant. */
    static struct {uint16_t before,pixels[19200],after;} canvas={.before=0xcafe,.after=0xbeef};
    for(int page=0;page<=SUITE_NETWORK;page++)for(int variant=0;variant<64;variant++){
        suite_init(&s,variant+1);s.page=(suite_page_t)page;s.theme=variant%4;s.visual_ms=variant*90;s.weather_code=(uint8_t[]){0,1,45,51,71,80,85,95}[variant%8];
        s.slots.spinning=variant%2;s.slots.elapsed=variant*15;s.slots.result[0]=variant%4;s.slots.result[1]=(variant+1)%4;s.slots.result[2]=(variant+2)%4;
        s.dice.count=variant%3+1;s.dice.rolling=variant%2;s.dice.elapsed=variant*40;for(int i=0;i<3;i++)s.dice.faces[i]=(variant+i)%6+1;
        for(int i=0;i<225;i++){s.gomoku.board[i]=(i+variant)%3;}
        s.gomoku.cursor=variant*3;s.selected=variant%SUITE_MENU_COUNT;
        for(int i=0;i<16;i++)s.tiles.cells[i]=(i+variant)%4 ? 2u<<((i+variant)%29) : 0;
        s.pomo.rest=variant%2;s.pomo.preset=variant%3;s.pomo.remaining=1000;s.clock_draft.field=variant%5;
        suite_render(&s,canvas.pixels);assert(canvas.before==0xcafe && canvas.after==0xbeef);
    }
    puts("Suite core: PASS (seven apps, AI, all merge directions, timing, persistence, calendar, sprites)");return 0;
}
