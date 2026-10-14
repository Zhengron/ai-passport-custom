#include "network_model.h"
#include <stdio.h>
#include <string.h>
int main(int argc,char **argv){
    if(argc!=3)return 2;
    FILE *f=fopen(argv[2],"rb");if(!f)return 2;
    char data[8193];size_t n=fread(data,1,8192,f);int extra=fgetc(f);fclose(f);data[n]=0;
    if(extra!=EOF)return 2;
    net_weather_t weather;net_quote_t quote;
    bool valid=!strcmp(argv[1],"weather")?net_weather_parse(data,&weather):net_quote_parse(data,&quote);
    printf("Actual %s response schema: %s\n",argv[1],valid?"PASS":"FAIL");return valid?0:1;
}
