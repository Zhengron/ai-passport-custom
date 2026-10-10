#include "racer.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
static void start(racer_t *g) { racer_init(g,1); racer_input(g,RACER_OK); }
int main(void) {
    racer_t g, a, b;
    racer_init(&g,0); assert(g.rng && g.phase==RACER_SELECT && g.lane==1);
    racer_tick(&g,UINT32_MAX); assert(g.distance_mm==0);
    racer_input(&g,RACER_LEFT); assert(g.car==1);
    racer_input(&g,RACER_RIGHT); assert(g.car==0);
    racer_input(&g,(racer_input_t)99); assert(g.phase==RACER_SELECT);
    racer_input(&g,RACER_OK); assert(g.phase==RACER_RUNNING);
    racer_input(&g,RACER_LEFT); racer_input(&g,RACER_LEFT); assert(g.lane==0);
    racer_input(&g,RACER_RIGHT); racer_input(&g,RACER_RIGHT); racer_input(&g,RACER_RIGHT); assert(g.lane==2);
    racer_tick(&g,0); assert(g.distance_mm==0);
    racer_tick(&g,19); assert(g.distance_mm==0);
    racer_tick(&g,1); assert(g.distance_mm==300);
    racer_input(&g,RACER_OK); assert(g.phase==RACER_PAUSED);
    a=g; racer_tick(&g,UINT32_MAX); racer_input(&g,RACER_LEFT); assert(memcmp(&g,&a,sizeof g)==0);
    racer_input(&g,RACER_OK); assert(g.phase==RACER_RUNNING);
    racer_input(&g,RACER_BACK); assert(g.phase==RACER_SELECT);
    racer_input(&g,RACER_OK); assert(g.best_mm==300 && !g.distance_mm);
    start(&a); start(&b);
    racer_tick(&a,100); for(int i=0;i<5;i++) racer_tick(&b,20);
    assert(memcmp(&a,&b,sizeof a)==0);
    start(&a); racer_tick(&a,UINT32_MAX); assert(a.distance_mm==1500);
    start(&g); g.obstacles[0]=(racer_obstacle_t){93160,1,0,true};
    racer_tick(&g,20); assert(g.phase==RACER_RUNNING); /* exact edge does not collide */
    racer_tick(&g,20); assert(g.phase==RACER_CRASHED); /* regression: inclusive overlap */
    a=g; racer_tick(&g,100); assert(memcmp(&g,&a,sizeof g)==0);
    racer_input(&g,RACER_RIGHT); assert(g.phase==RACER_CRASHED);
    racer_input(&g,RACER_OK); assert(g.phase==RACER_RUNNING && g.best_mm==a.best_mm);
    start(&g); g.obstacles[0]=(racer_obstacle_t){159500,0,2,true};
    racer_tick(&g,20); assert(!g.obstacles[0].active && g.avoided==1);
    start(&g); g.distance_mm=UINT32_MAX-10; racer_tick(&g,20); assert(g.distance_mm==UINT32_MAX);
    /* All lanes and kinds; every row leaves a safe lane, across 256 seeds. */
    unsigned lanes=0,kinds=0;
    for(unsigned seed=1;seed<=256;seed++) {
        racer_init(&g,seed); racer_input(&g,RACER_OK);
        g.distance_mm=seed%2 ? 0 : 1500000;
        for(int row=0;row<30;row++) {
            memset(g.obstacles,0,sizeof g.obstacles); g.spawn_ms=1140;
            racer_tick(&g,20);
            unsigned mask=0;
            for(int i=0;i<RACER_OBSTACLES;i++) if(g.obstacles[i].active) {
                mask|=1u<<g.obstacles[i].lane; lanes|=1u<<g.obstacles[i].lane; kinds|=1u<<g.obstacles[i].kind;
            }
            assert(mask && mask!=7 && g.phase==RACER_RUNNING);
        }
    }
    assert(lanes==7 && kinds==7);
    /* Full obstacle pool cannot overflow or replace a live obstacle. */
    start(&g); g.spawn_ms=1140;
    for(int i=0;i<RACER_OBSTACLES;i++) g.obstacles[i]=(racer_obstacle_t){-10000,0,1,true};
    racer_tick(&g,20); for(int i=0;i<RACER_OBSTACLES;i++) assert(g.obstacles[i].y==-9160);
    static struct { uint16_t before, pixels[RACER_W*RACER_H], after; } guarded;
    guarded.before=0xcafe; guarded.after=0xbeef;
    for(int phase=0;phase<4;phase++) for(int car=0;car<2;car++) for(int lane=0;lane<3;lane++) {
        start(&g); g.phase=phase;g.car=car;g.lane=lane;g.distance_mm=UINT32_MAX;
        for(int i=0;i<RACER_OBSTACLES;i++) g.obstacles[i]=(racer_obstacle_t){(i*20000)-40000,i%3,i%3,true};
        racer_render(&g,guarded.pixels);
        assert(guarded.before==0xcafe && guarded.after==0xbeef);
    }
    puts("Racer: PASS (states, boundaries, timing, collision, 7680 safe rows, clipped sprites)");
    return 0;
}
