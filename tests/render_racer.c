#include "racer.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv) {
    if(argc!=3) return 1;
    racer_t g; racer_init(&g,42); g.car=(uint8_t)atoi(argv[2]);
    if(g.car>=2) {
        g.car-=2; racer_input(&g,RACER_OK); g.distance_mm=235000;
        for(int i=0;i<3;i++) g.obstacles[i]=(racer_obstacle_t){(i*28000)+22000,i,i,true};
    }
    uint16_t pixels[RACER_W*RACER_H]; racer_render(&g,pixels);
    FILE *f=fopen(argv[1],"wb"); if(!f) return 2;
    fprintf(f,"P6\n120 160\n255\n");
    for(int i=0;i<RACER_W*RACER_H;i++) {
        unsigned char rgb[3]={(unsigned char)((pixels[i]>>11)*255/31),(unsigned char)(((pixels[i]>>5)&63)*255/63),(unsigned char)((pixels[i]&31)*255/31)};
        fwrite(rgb,1,3,f);
    }
    fclose(f);return 0;
}
