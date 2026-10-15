#include "network_model.h"
#include "cJSON.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const char *weather_json="{\"current\":{\"temperature_2m\":-12.3,\"weather_code\":95},\"daily\":{\"time\":[\"2026-10-15\",\"2026-10-16\",\"2026-10-17\"],\"temperature_2m_min\":[-15,0,1],\"temperature_2m_max\":[1,3,4],\"precipitation_probability_max\":[0,50,100]}}";
static char *dump(cJSON *root){char *s=cJSON_PrintUnformatted(root);assert(s);return s;}
static void bad_weather(cJSON *r){char *s=dump(r);net_weather_t w={.temperature10=321},before=w;assert(!net_weather_parse(s,&w));assert(!memcmp(&w,&before,sizeof w));free(s);cJSON_Delete(r);}
static void bad_pack(cJSON *r){char *s=dump(r);net_pack_t p={.count=9},before=p;assert(!net_pack_parse(s,&p));assert(!memcmp(&p,&before,sizeof p));free(s);cJSON_Delete(r);}
int main(void){
    char poem[512];assert(net_poetry_page("",0,poem)==1 && !*poem);
    assert(net_poetry_page("春风又绿江南岸明月何时照我还",0,poem)==1 && !strcmp(poem,"春风又绿江南岸\n明月何时照我还"));
    assert(net_poetry_page("春风又绿江南岸，明月何时照我还。",0,poem)==1 && !strcmp(poem,"春风又绿江南岸，\n明月何时照我还。"));
    assert(net_poetry_page("一二三四五六七八",0,poem)==1 && !strcmp(poem,"一二三四五六七\n八"));
    assert(net_poetry_page("\nA\nB\nC\nD\nE\nF\nɪ",1,poem)==2 && !strcmp(poem,"ɪ"));
    assert(net_poetry_page("床前明月光疑是地上霜",0,poem)==1 && !strcmp(poem,"床前明月光\n疑是地上霜"));
    assert(net_poetry_page("床前明月光，疑是地上霜。",0,poem)==1 && !strcmp(poem,"床前明月光，\n疑是地上霜。"));
    assert(net_poetry_page("大江东去，浪淘尽，千古风流人物。",0,poem)==1 && !strcmp(poem,"大江东去，\n浪淘尽，\n千古风流人物。"));
    assert(net_poetry_page("但愿人长久，千里共婵娟。人有悲欢离合，月有阴晴圆缺，此事古难全。",0,poem)==1 && !strcmp(poem,"但愿人长久，\n千里共婵娟。\n人有悲欢离合，\n月有阴晴圆缺，\n此事古难全。"));
    assert(net_poetry_page("人间如梦一尊还酹江月，",0,poem)==1 && !strcmp(poem,"人间如梦一尊还酹江月，"));
    assert(net_poetry_page("一二三四五六七八九十一二三四，",0,poem)==1 && !strcmp(poem,"一二三四五六七八九十一\n二三四，"));
    net_poetry_page("天、地：人,山.水!月?风;花:",0,poem);assert(!strcmp(poem,"天、\n地：\n人,\n山.\n水!\n月?"));
    assert(net_poetry_page("床前明月光疑是地上霜\n来源：静夜思",0,poem)==1 && !strcmp(poem,"床前明月光\n疑是地上霜\n来源：\n静夜思"));
    net_poetry_page("天！地？人；",0,poem);assert(!strcmp(poem,"天！\n地？\n人；"));
    char long_poem[384];memset(long_poem,'A',383);long_poem[383]=0;
    assert(net_poetry_page(long_poem,0,poem)==10 && strlen(poem)==47);
    assert(net_poetry_page(long_poem,99,poem)==10 && !*poem);
    assert(net_text_valid("/ˈdʒɜːni/ /ˌfəʊkəs/ /ˈweðə/ /θɪŋ/",128));
    assert(!net_text_valid(NULL,10) && !net_text_valid("x",0));
    assert(net_text_valid("晴天，朋友！ café — 月亮",128));
    assert(!net_text_valid("a\nb",8) && !net_text_valid("\x7f",2));
    const char *bad[]={"\xc0\x80","\xc1","\xf0\x9f\x98\x80","\xe0\x80\x80","\xed\xa0\x80","\xe4","\xc2""A","\xe4\xb8""A","\xd0\x90"};
    for(unsigned i=0;i<sizeof bad/sizeof bad[0];i++)assert(!net_text_valid(bad[i],16));
    assert(!net_text_valid("abc",3) && !net_text_valid("\xe4\xb8\xad",2));
    assert(net_text_valid("\xc2\xa0",3) && net_text_valid("\xc4\x80",3) && net_text_valid("。",8) && net_text_valid("Ａ",8));
    assert(!net_text_valid("\xe2\x80\xa8",8) && !net_text_valid("\xe2\x80\xa9",8) && !net_text_valid("\xe2\x80\x8b",8));
    assert(!net_url_valid(NULL) && !net_url_valid("http://example.com") && !net_url_valid("https://") && !net_url_valid("https:///x") && !net_url_valid("https://.x"));
    const char *urls[]={"https://a@b/x","https://a/#x","https://a/\\x","https://a/\"x","https://a/<x","https://a/>x","https://a/ x","https://a/中","https://a/\x7f"};
    for(unsigned i=0;i<sizeof urls/sizeof urls[0];i++)assert(!net_url_valid(urls[i]));
    assert(net_url_valid("https://example.com/cards.json?version=1"));char huge[9000];memset(huge,'a',sizeof huge);huge[sizeof huge-1]=0;assert(!net_url_valid(huge));
    net_weather_t w;assert(net_weather_parse(weather_json,&w) && w.temperature10==-123 && w.valid && net_weather_valid(&w));
    assert(!net_weather_valid(NULL));
    for(int k=0;k<12;k++){net_weather_t t=w;switch(k){case 0:t.valid=false;break;case 1:t.temperature10=-1001;break;case 2:t.temperature10=701;break;case 3:t.code=-1;break;case 4:t.code=100;break;case 5:t.low10[0]=-1001;break;case 6:t.high10[0]=701;break;case 7:t.low10[0]=t.high10[0]+1;break;case 8:t.rain[0]=-1;break;case 9:t.rain[0]=101;break;case 10:t.date[0][10]='x';break;case 11:t.date[0][0]=0;break;}assert(!net_weather_valid(&t));}
    const char *dates[]={"1969-01-01","2100-01-01","2026-00-01","2026-13-01","2026-01-00","2026-02-29","2026-04-31","2026-02-xx"};
    for(unsigned i=0;i<sizeof dates/sizeof dates[0];i++){net_weather_t t=w;snprintf(t.date[0],11,"%s",dates[i]);assert(!net_weather_valid(&t));}
    snprintf(w.date[0],11,"2028-02-29");assert(net_weather_valid(&w));snprintf(w.date[0],11,"2000-02-29");assert(net_weather_valid(&w));
    const char *json_bad[]={NULL,"","{","[]","{}","null","true","{\"current\":null}","{} trailing","}","[\\]","\"a\\\"b\""};
    for(unsigned i=0;i<sizeof json_bad/sizeof json_bad[0];i++)assert(!net_weather_parse(json_bad[i],&w));
    memset(huge,' ',sizeof huge-1);huge[sizeof huge-1]=0;assert(!net_weather_parse(huge,&w));
    for(int depth=16;depth<19;depth++){for(int i=0;i<depth;i++)huge[i]='[';for(int i=0;i<depth;i++)huge[depth+i]=']';huge[depth*2]=0;assert(!net_weather_parse(huge,&w));}
    for(int field=0;field<2;field++)for(int mode=0;mode<4;mode++){
        cJSON *r=cJSON_Parse(weather_json),*c=cJSON_GetObjectItem(r,"current");const char *key=field?"weather_code":"temperature_2m";
        cJSON_DeleteItemFromObject(c,key);
        if(mode==1)cJSON_AddStringToObject(c,key,"oops");
        if(mode==2)cJSON_AddNumberToObject(c,key,-101);
        if(mode==3)cJSON_AddNumberToObject(c,key,999);
        bad_weather(r);
    }
    const char *daily_keys[]={"time","temperature_2m_min","temperature_2m_max","precipitation_probability_max"};
    for(int k=0;k<4;k++)for(int mode=0;mode<5;mode++){
        cJSON *r=cJSON_Parse(weather_json),*a=cJSON_GetObjectItem(cJSON_GetObjectItem(r,"daily"),daily_keys[k]);
        cJSON *v=mode==0?cJSON_CreateNull():mode==1?cJSON_CreateString(k?"bad":"bad-date"):mode==2?cJSON_CreateNumber(-101):mode==3?cJSON_CreateNumber(999):cJSON_CreateString("202x/02/01");cJSON_ReplaceItemInArray(a,1,v);
        bad_weather(r);
    }
    cJSON *r=cJSON_Parse(weather_json);cJSON_ReplaceItemInArray(cJSON_GetObjectItem(cJSON_GetObjectItem(r,"daily"),"temperature_2m_min"),0,cJSON_CreateNumber(50));
        bad_weather(r);
    r=cJSON_Parse(weather_json);cJSON_ReplaceItemInArray(cJSON_GetObjectItem(cJSON_GetObjectItem(r,"daily"),"time"),0,cJSON_CreateString("2026-02-30"));
        bad_weather(r);
    net_quote_t q={0};assert(net_quote_parse("{\"hitokoto\":\"明月照山河\",\"from\":\"原创\"}",&q));
    assert(!net_quote_parse("{\"hitokoto\":\"x\"}",&q) && !net_quote_parse("{\"hitokoto\":\"\",\"from\":\"x\"}",&q));
    net_quotes_t qs={0};assert(!net_quotes_valid(NULL) && !net_quotes_valid(&qs));for(int i=0;i<8;i++)net_quote_push(&qs,&q);assert(qs.count==4 && net_quotes_valid(&qs));
    net_quotes_t qbad=qs;qbad.count=0;assert(!net_quotes_valid(&qbad));qbad=qs;qbad.count=5;assert(!net_quotes_valid(&qbad));qbad=qs;qbad.items[0].text[0]=0;assert(!net_quotes_valid(&qbad));qbad=qs;qbad.items[0].source[0]=0;assert(!net_quotes_valid(&qbad));qbad=qs;qbad.items[0].source[0]='\n';assert(!net_quotes_valid(&qbad));qbad=qs;qbad.items[0].text[0]='\n';assert(!net_quotes_valid(&qbad));
    net_pack_t p={0};assert(!net_pack_valid(NULL) && !net_pack_valid(&p));
    const char *good_pack="{\"title\":\"自然\",\"cards\":[{\"word\":\"sun\",\"meaning\":\"太阳\",\"example\":\"The sun shines.\"},{\"word\":\"moon\",\"meaning\":\"月亮\"}]}";
    assert(net_pack_parse(good_pack,&p) && p.count==2 && !p.cards[1].example[0]);
    net_pack_t restored;assert(net_pack_restore(&p,sizeof p,&restored));
    assert(!net_pack_restore(&p,1,&restored));p.magic=0;assert(!net_pack_restore(&p,sizeof p,&restored));
    typedef struct {char word[48],meaning[128],example[160];} legacy_card_t;
    struct {uint32_t magic;unsigned count;char title[48];legacy_card_t cards[NET_CARDS];} legacy={.magic=0x504b3031,.count=1,.title="Legacy",.cards={{"forest","森林","Trees."}}};
    assert(net_pack_restore(&legacy,sizeof legacy,&restored) && !restored.cards[0].phonetic[0] && !strcmp(restored.cards[0].word,"forest"));
    legacy.count=17;assert(!net_pack_restore(&legacy,sizeof legacy,&restored));
    const char *ipa_pack="{\"title\":\"IPA\",\"cards\":[{\"word\":\"journey\",\"meaning\":\"旅程\",\"phonetic\":\"/ˈdʒɜːni/\"}]}";
    assert(net_pack_parse(ipa_pack,&p) && !strcmp(p.cards[0].phonetic,"/ˈdʒɜːni/"));
    p.cards[0].phonetic[0]='\n';assert(!net_pack_valid(&p));
    for(int mode=0;mode<4;mode++){
        cJSON *root=cJSON_Parse(ipa_pack),*entry=cJSON_GetArrayItem(cJSON_GetObjectItem(root,"cards"),0);
        char too_long[65];memset(too_long,'a',64);too_long[64]=0;
        cJSON_ReplaceItemInObject(entry,"phonetic",mode==0?cJSON_CreateNumber(3):cJSON_CreateString(mode==1?"\n":mode==2?too_long:"😀"));bad_pack(root);
    }
    assert(net_upload_parse("{\"pin\":\"123456\",\"title\":\"自然\",\"cards\":[{\"word\":\"sun\",\"meaning\":\"太阳\"}]}","123456",&p));
    assert(!net_upload_parse(good_pack,"123456",&p) && !net_upload_parse("{\"pin\":\"x\"}",NULL,&p) && !net_upload_parse("{\"pin\":\"x\"}","y",&p));
    unsigned city=0;char url[256];assert(net_settings_parse("{\"pin\":\"123456\",\"city\":7,\"url\":\"https://example.com/pack.json\"}","123456",&city,url) && city==7);
    assert(net_settings_parse("{\"pin\":\"123456\",\"city\":0,\"url\":\"\"}","123456",&city,url) && !url[0]);
    const char *settings_bad[]={"{}","{\"pin\":1}","{\"pin\":\"x\"}","{\"pin\":\"123456\",\"city\":0.5,\"url\":\"\"}","{\"pin\":\"123456\",\"city\":-1,\"url\":\"\"}","{\"pin\":\"123456\",\"city\":8,\"url\":\"\"}","{\"pin\":\"123456\",\"city\":0,\"url\":9}","{\"pin\":\"123456\",\"city\":0,\"url\":\"http://x\"}"};
    for(unsigned i=0;i<sizeof settings_bad/sizeof settings_bad[0];i++)assert(!net_settings_parse(settings_bad[i],"123456",&city,url));
    assert(!net_settings_parse("{}",NULL,&city,url));
    assert(net_pack_parse(good_pack,&p));
    for(int k=0;k<10;k++){net_pack_t t=p;switch(k){case 0:t.magic=0;break;case 1:t.count=0;break;case 2:t.count=17;break;case 3:t.title[0]=0;break;case 4:t.title[0]='\n';break;case 5:t.cards[0].word[0]=0;break;case 6:t.cards[0].meaning[0]=0;break;case 7:t.cards[0].word[0]='\n';break;case 8:t.cards[0].meaning[0]='\n';break;case 9:t.cards[0].example[0]='\n';break;}assert(!net_pack_valid(&t));}
    for(int mode=0;mode<10;mode++){
        r=cJSON_Parse(good_pack);cJSON *cards=cJSON_GetObjectItem(r,"cards"),*card=cJSON_GetArrayItem(cards,0);
        if(mode==0)cJSON_DeleteItemFromObject(r,"title");
        if(mode==1)cJSON_ReplaceItemInObject(r,"cards",cJSON_CreateString("bad"));
        if(mode==2){cJSON_DeleteItemFromArray(cards,1);cJSON_DeleteItemFromArray(cards,0);}if(mode==3){for(int i=0;i<16;i++)cJSON_AddItemToArray(cards,cJSON_CreateObject());}
        if(mode==4)cJSON_DeleteItemFromObject(card,"word");
        if(mode==5)cJSON_ReplaceItemInObject(card,"meaning",cJSON_CreateNumber(1));
        if(mode==6)cJSON_ReplaceItemInObject(card,"example",cJSON_CreateNumber(1));
        if(mode==7)cJSON_ReplaceItemInObject(card,"example",cJSON_CreateString("\n"));
        if(mode==8)cJSON_ReplaceItemInObject(card,"word",cJSON_CreateString("\n"));
        if(mode==9)cJSON_ReplaceItemInObject(card,"meaning",cJSON_CreateString(""));
        bad_pack(r);
    }
    net_card_t card;assert(net_dictionary_parse("[{\"meanings\":[{\"definitions\":[{\"definition\":\"A bright star.\"}]}]}]","sun","太阳",&card));
    assert(!net_dictionary_parse("[]","sun","太阳",&card));assert(!net_dictionary_parse("[]",NULL,"太阳",&card));assert(!net_dictionary_parse("[]","sun",NULL,&card));assert(!net_dictionary_parse("[]","\n","x",&card));assert(!net_dictionary_parse("[]","sun","\n",&card));
    int codes[]={0,1,45,61,71,80,85,95};for(unsigned i=0;i<8;i++)assert(net_weather_name(codes[i])[0]);
    /* Deterministic malformed byte corpus: no accepted text contains controls. */
    uint32_t rng=123;for(unsigned n=0;n<10000;n++){char text[32];for(unsigned i=0;i<31;i++){rng=rng*1664525u+1013904223u;text[i]=(char)(rng>>24);}text[31]=0;(void)net_text_valid(text,sizeof text);}
    puts("Network model: PASS (transactional schemas, bounds, Unicode, cache integrity, depth and malformed inputs)");return 0;
}
