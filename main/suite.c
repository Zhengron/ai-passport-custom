#include "suite.h"
#include <string.h>
static uint32_t next_random(uint32_t *state) {
    uint32_t x=*state;x^=x<<13;x^=x>>17;x^=x<<5;return *state=x;
}
static uint32_t add_cap(uint32_t a,uint32_t b,uint32_t cap) {return b>cap-a ? cap : a+b;}
static unsigned line_index(unsigned direction,unsigned row,unsigned col) {
    if(direction==0)return row*4+col;
    if(direction==1)return row*4+3-col;
    if(direction==2)return col*4+row;
    return (3-col)*4+row;
}
static void tile_spawn(tiles_t *t,uint32_t *rng) {
    unsigned empty[16],count=0;
    for(unsigned i=0;i<16;i++)if(!t->cells[i])empty[count++]=i;
    if(count)t->cells[empty[next_random(rng)%count]]=next_random(rng)%10 ? 2 : 4;
}
static bool tile_available(const tiles_t *t) {
    for(unsigned i=0;i<16;i++) {
        uint32_t v=t->cells[i];if(!v)return true;
        if(v<0x40000000u && ((i%4<3 && v==t->cells[i+1]) || (i<12 && v==t->cells[i+4])))return true;
    }return false;
}
bool tiles_move(tiles_t *t,unsigned direction,uint32_t *rng) {
    if(direction>3 || t->over)return false;
    uint32_t old[16];memcpy(old,t->cells,sizeof old);
    for(unsigned row=0;row<4;row++) {
        uint32_t packed[4]={0},merged[4]={0};unsigned n=0,out=0;
        for(unsigned col=0;col<4;col++) {uint32_t v=t->cells[line_index(direction,row,col)];if(v)packed[n++]=v;}
        for(unsigned col=0;col<n;col++) {
            uint32_t v=packed[col];
            if(col+1<n && v==packed[col+1] && v<0x40000000u) {
                v*=2;col++;t->score=add_cap(t->score,v,UINT32_MAX);
                if(v>=2048)t->won=true;
            }merged[out++]=v;
        }
        for(unsigned col=0;col<4;col++)t->cells[line_index(direction,row,col)]=merged[col];
    }
    bool changed=memcmp(old,t->cells,sizeof old)!=0;
    if(changed)tile_spawn(t,rng);
    t->over=!tile_available(t);
    if(t->score>t->best)t->best=t->score;
    return changed;
}
static int gomoku_strength(const gomoku_t *g,unsigned cell,unsigned player) {
    static const int dx[4]={1,0,1,1},dy[4]={0,1,1,-1},weight[6]={0,4,24,180,3000,100000};
    int x=(int)(cell%15),y=(int)(cell/15),total=0;
    for(int d=0;d<4;d++) {
        int count=1,open=0;
        for(int sign=-1;sign<=1;sign+=2) {
            int cx=x+dx[d]*sign,cy=y+dy[d]*sign;
            while(cx>=0 && cx<15 && cy>=0 && cy<15 && g->board[cy*15+cx]==player) {
                count++;cx+=dx[d]*sign;cy+=dy[d]*sign;
            }
            if(cx>=0 && cx<15 && cy>=0 && cy<15 && !g->board[cy*15+cx])open++;
        }
        if(count>=5)return 100000;
        total+=weight[count]*(open+1);
    }return total;
}
void gomoku_play(gomoku_t *g) {
    if(g->winner || g->board[g->cursor])return;
    unsigned cell=g->cursor;g->board[cell]=1;g->moves++;
    if(gomoku_strength(g,cell,1)==100000) {g->winner=1;return;}
    if(g->moves==225) {g->winner=3;return;}
    int best=-1;unsigned choice=0;
    for(unsigned i=0;i<225;i++)if(!g->board[i]) {
        int own=gomoku_strength(g,i,2),other=gomoku_strength(g,i,1);
        int center=14-((int)(i%15)>7 ? (int)(i%15)-7 : 7-(int)(i%15))-
            ((int)(i/15)>7 ? (int)(i/15)-7 : 7-(int)(i/15));
        int score=own==100000 ? 1000000 : other==100000 ? 500000 : own*2+other+center;
        if(score>best){best=score;choice=i;}
    }
    g->board[choice]=2;g->moves++;
    if(gomoku_strength(g,choice,2)==100000)g->winner=2;
    else if(g->moves==225)g->winner=3;
}
static uint32_t focus_duration(const pomo_t *p) {static const uint32_t minutes[3]={15,25,45};return minutes[p->preset]*60000u;}
static unsigned month_days(unsigned year,unsigned month) {
    static const uint8_t days[12]={31,28,31,30,31,30,31,31,30,31,30,31};
    return month==2 && year%4==0 && (year%100!=0 || year%400==0) ? 29 : days[month-1];
}
static void clock_advance(suite_clock_t *c,uint32_t elapsed) {
    uint64_t total=(uint64_t)c->fraction+elapsed;c->fraction=(uint32_t)(total%60000);
    unsigned minutes=(unsigned)(total/60000)+c->minute+60u*c->hour;
    c->minute=minutes%60;c->hour=(minutes/60)%24;
    for(unsigned days=minutes/1440;days;days--) {
        if(++c->day>month_days(c->year,c->month)) {c->day=1;if(++c->month>12){c->month=1;c->year=c->year<2099 ? c->year+1 : 2026;}}
    }
}
static void clock_edit(suite_clock_t *c,bool next) {
    int delta=next ? 1 : -1;
    if(c->field==0)c->year=(uint16_t)(c->year==2026 && !next ? 2099 : c->year==2099 && next ? 2026 : (int)c->year+delta);
    else if(c->field==1)c->month=(uint8_t)((c->month-1+delta+12)%12+1);
    else if(c->field==2)c->day=(uint8_t)((c->day-1+delta+(int)month_days(c->year,c->month))%(int)month_days(c->year,c->month)+1);
    else if(c->field==3)c->hour=(uint8_t)((c->hour+delta+24)%24);
    else c->minute=(uint8_t)((c->minute+delta+60)%60);
    if(c->day>month_days(c->year,c->month))c->day=(uint8_t)month_days(c->year,c->month);
}
void suite_init(suite_t *s,uint32_t seed) {
    memset(s,0,sizeof *s);s->rng=seed ? seed : 0xade123;s->dice.count=1;
    for(int i=0;i<3;i++)s->dice.faces[i]=1;
    s->slots.coins=100;s->slots.bet_index=1;s->gomoku.cursor=112;
    s->pomo.preset=1;s->pomo.remaining=focus_duration(&s->pomo);
    s->clock=(suite_clock_t){.year=2026,.month=10,.day=12,.hour=8};
    racer_init(&s->racer,next_random(&s->rng));
    tile_spawn(&s->tiles,&s->rng);tile_spawn(&s->tiles,&s->rng);
}
static void flash_grade(suite_t *s,bool remembered) {
    flash_t *f=&s->flash;
    if(!f->flipped)return;
    uint8_t *box=&f->box[f->index];
    if(!remembered)*box=0;else if(*box<4)(*box)++;
    if(f->reviews<UINT32_MAX)f->reviews++;
    f->due[f->index]=add_cap(f->reviews,(1u<<(*box+1))-1u,UINT32_MAX);
    uint32_t earliest=UINT32_MAX;unsigned chosen=(f->index+1)%SUITE_CARDS;
    for(unsigned j=1;j<=SUITE_CARDS;j++) {
        unsigned i=(f->index+j)%SUITE_CARDS;
        if(f->due[i]<=f->reviews){chosen=i;break;}
        if(f->due[i]<earliest){earliest=f->due[i];chosen=i;}
    }f->index=chosen;f->flipped=false;
}
void suite_key(suite_t *s,suite_key_t key) {
    if(key==SUITE_BACK) {
        if(s->page==SUITE_RACER && s->racer.phase==RACER_RUNNING)racer_input(&s->racer,RACER_OK);
        s->page=s->page==SUITE_MENU || s->page==SUITE_CLOCK ? SUITE_HOME : SUITE_MENU;return;
    }
    bool next=key==SUITE_NEXT,nav=key==SUITE_NEXT || key==SUITE_PREV;
    if(s->page==SUITE_HOME) {
        if(nav)s->theme=(s->theme+(next ? 1 : 3))%4;
        if(key==SUITE_OK)s->page=SUITE_MENU;
        if(key==SUITE_DOUBLE){s->page=SUITE_CLOCK;s->clock_draft=s->clock;s->clock_draft.field=0;}
    }else if(s->page==SUITE_MENU) {
        if(nav)s->selected=(s->selected+(next ? 1 : SUITE_MENU_COUNT-1))%SUITE_MENU_COUNT;
        if(key==SUITE_OK)s->page=(suite_page_t)(s->selected<7 ? SUITE_RACER+s->selected : SUITE_WEATHER+s->selected-7);
    }else if(s->page==SUITE_RACER) {
        if(nav)racer_input(&s->racer,next ? RACER_RIGHT : RACER_LEFT);
        if(key==SUITE_OK)racer_input(&s->racer,RACER_OK);
        if(key==SUITE_DOUBLE)racer_input(&s->racer,RACER_BACK);
    }else if(s->page==SUITE_SLOTS) {
        static const uint32_t bets[3]={1,5,10};slots_t *p=&s->slots;
        if(nav && !p->spinning)p->bet_index=(p->bet_index+(next ? 1 : 2))%3;
        if(key==SUITE_DOUBLE && !p->spinning && p->coins<bets[p->bet_index])p->coins=100;
        if(key==SUITE_OK && !p->spinning && p->coins>=bets[p->bet_index]) {
            p->coins-=bets[p->bet_index];p->elapsed=0;p->payout=0;p->spinning=true;
            for(int i=0;i<3;i++)p->result[i]=next_random(&s->rng)%4;
        }
    }else if(s->page==SUITE_GOMOKU) {
        gomoku_t *g=&s->gomoku;
        if(nav){int step=g->axis ? 15 : 1;int pos=g->axis ? g->cursor/15 : g->cursor%15;
            if((next && pos<14)||(!next && pos>0))g->cursor=(uint8_t)((int)g->cursor+(next ? step : -step));}
        if(key==SUITE_DOUBLE)g->axis^=1;
        if(key==SUITE_OK){if(g->winner){memset(g,0,sizeof *g);g->cursor=112;}else gomoku_play(g);}
    }else if(s->page==SUITE_2048) {
        if(nav)s->tiles.direction=(s->tiles.direction+(next ? 1 : 3))%4;
        if(key==SUITE_OK)tiles_move(&s->tiles,s->tiles.direction,&s->rng);
        if(key==SUITE_DOUBLE){uint32_t best=s->tiles.best;memset(&s->tiles,0,sizeof s->tiles);s->tiles.best=best;tile_spawn(&s->tiles,&s->rng);tile_spawn(&s->tiles,&s->rng);}
    }else if(s->page==SUITE_DICE) {
        if(nav && !s->dice.rolling)s->dice.count=(s->dice.count-1+(next ? 1 : 2))%3+1;
        if(key==SUITE_OK && !s->dice.rolling){s->dice.elapsed=0;s->dice.rolling=true;
            for(int i=0;i<3;i++)s->dice.faces[i]=next_random(&s->rng)%6+1;}
    }else if(s->page==SUITE_FLASH) {
        if(key==SUITE_OK)s->flash.flipped=!s->flash.flipped;
        if(nav)flash_grade(s,next);
        if(key==SUITE_DOUBLE){s->flash.index=(s->flash.index+1)%SUITE_CARDS;s->flash.flipped=false;}
    }else if(s->page==SUITE_POMO) {
        pomo_t *p=&s->pomo;
        if(nav && !p->running && !p->rest){p->preset=(p->preset+(next ? 1 : 2))%3;p->remaining=focus_duration(p);}
        if(key==SUITE_OK)p->running=!p->running;
        if(key==SUITE_DOUBLE){p->running=false;p->rest=false;p->remaining=focus_duration(p);}
    }else if(s->page==SUITE_CLOCK) {
        if(nav)clock_edit(&s->clock_draft,next);
        if(key==SUITE_OK){if(++s->clock_draft.field==5){s->clock=s->clock_draft;s->clock.calibrated=true;s->clock.fraction=0;s->page=SUITE_HOME;}}
    }
}
void suite_tick(suite_t *s,uint32_t elapsed) {
    s->visual_ms+=elapsed;
    if(s->clock.calibrated && s->page!=SUITE_CLOCK)clock_advance(&s->clock,elapsed);
    if(s->page==SUITE_RACER)racer_tick(&s->racer,elapsed);
    if(s->slots.spinning) {
        slots_t *p=&s->slots;p->elapsed=add_cap(p->elapsed,elapsed,1000);
        if(p->elapsed==1000){static const unsigned payouts[4]={5,4,8,20},bets[3]={1,5,10};
            unsigned a=p->result[0],b=p->result[1],c=p->result[2];
            unsigned mult=a==b && b==c ? payouts[a] : a==b || a==c || b==c ? 2 : 0;
            p->payout=bets[p->bet_index]*mult;p->coins=add_cap(p->coins,p->payout,SUITE_COIN_CAP);p->spinning=false;
        }
    }
    if(s->dice.rolling){s->dice.elapsed=add_cap(s->dice.elapsed,elapsed,900);if(s->dice.elapsed==900)s->dice.rolling=false;}
    pomo_t *p=&s->pomo;
    if(p->running) {
        uint32_t left=elapsed;
        while(left>=p->remaining){left-=p->remaining;p->rest=!p->rest;
            if(p->rest)p->completed=add_cap(p->completed,1,UINT32_MAX);
            p->alarms=add_cap(p->alarms,1,UINT32_MAX);p->remaining=p->rest ? 300000u : focus_duration(p);
        }p->remaining-=left;
    }
}
void suite_save(const suite_t *s,suite_saved_t *out) {
    memset(out,0,sizeof *out);out->magic=0x50535331;out->coins=s->slots.coins;
    out->race_best=s->racer.best_mm;out->tile_best=s->tiles.best;out->pomo_completed=s->pomo.completed;
    out->reviews=s->flash.reviews;out->theme=s->theme;
    memcpy(out->due,s->flash.due,sizeof out->due);memcpy(out->boxes,s->flash.box,sizeof out->boxes);
}
bool suite_load(suite_t *s,const suite_saved_t *in) {
    if(in->magic!=0x50535331 || in->coins>SUITE_COIN_CAP || in->theme>3)return false;
    for(int i=0;i<SUITE_CARDS;i++)if(in->boxes[i]>4)return false;
    s->slots.coins=in->coins;s->racer.best_mm=in->race_best;s->tiles.best=in->tile_best;
    s->pomo.completed=in->pomo_completed;s->flash.reviews=in->reviews;s->theme=(uint8_t)in->theme;
    memcpy(s->flash.due,in->due,sizeof in->due);memcpy(s->flash.box,in->boxes,sizeof in->boxes);return true;
}
