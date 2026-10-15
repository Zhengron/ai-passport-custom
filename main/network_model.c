#include "network_model.h"
#include "cJSON.h"
#include "network_glyphs.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#define PACK_MAGIC 0x504b3031u
#define QUOTE_MAGIC 0x51543031u
bool net_text_valid(const char *text,size_t capacity) {
    if(!text || !capacity)return false;
    size_t i=0;
    while(i<capacity && text[i]){
        uint32_t c=(unsigned char)text[i++];
        if(c<128){if(c<32 || c==127)return false;continue;}
        unsigned n;if(c>=0xc2 && c<=0xdf){c&=31;n=1;}else if(c>=0xe0 && c<=0xef){c&=15;n=2;}else return false;
        unsigned original=n;
        while(n--){if(i>=capacity || ((unsigned char)text[i]&0xc0)!=0x80)return false;c=(c<<6)|((unsigned char)text[i++]&63);}
        if((original==2 && c<0x800) || (c>=0xd800 && c<=0xdfff))return false;
        if(!((c>=0x4e00 && c<=0x9fff)||(c>=0x3000 && c<=0x303f)||(c>=0x2000 && c<=0x206f)||(c>=0xff00 && c<=0xffef)||(c>=0xa0 && c<=0x36f)||c==0x3b8))return false;
        if(c==0x2028 || c==0x2029 || !(network_glyph_bits[c/8]&(1u<<(c%8))))return false;
    }
    return i<capacity;
}
bool net_url_valid(const char *url){
    if(!url || strncmp(url,"https://",8) || strlen(url)>255)return false;
    const char *p=url+8;if(!*p || *p=='/' || *p=='.')return false;
    for(;*p;p++)if((unsigned char)*p<=32 || (unsigned char)*p>=127 || strchr("@#\\\"<>",*p))return false;
    return true;
}
static bool string_field(const cJSON *obj,const char *key,char *out,size_t cap){
    cJSON *v=cJSON_GetObjectItemCaseSensitive(obj,key);
    if(!cJSON_IsString(v) || !v->valuestring[0] || !net_text_valid(v->valuestring,cap))return false;
    snprintf(out,cap,"%s",v->valuestring);return true;
}
static bool number(const cJSON *v,int min,int max,int *out,int scale){
    if(!cJSON_IsNumber(v) || !isfinite(v->valuedouble) || v->valuedouble<min || v->valuedouble>max)return false;
    *out=(int)round(v->valuedouble*scale);return true;
}
static cJSON *parse(const char *json){
    if(!json)return NULL;
    unsigned depth=0;bool quoted=false,escaped=false;size_t bytes=0;
    for(const char *p=json;*p;p++){
        if(++bytes>8192)return NULL;
        if(quoted){if(escaped)escaped=false;else if(*p=='\\')escaped=true;else if(*p=='"')quoted=false;}
        else if(*p=='"')quoted=true;
        else if(*p=='{' || *p=='['){if(++depth>16)return NULL;}
        else if(*p=='}' || *p==']'){if(!depth)return NULL;depth--;}
    }
    return cJSON_ParseWithOpts(json,NULL,true);
}
bool net_weather_valid(const net_weather_t *w){
    if(!w || !w->valid || w->temperature10<-1000 || w->temperature10>700 || w->code<0 || w->code>99)return false;
    for(unsigned i=0;i<3;i++){
        if(w->low10[i]<-1000 || w->high10[i]>700 || w->low10[i]>w->high10[i] || w->rain[i]<0 || w->rain[i]>100 || w->date[i][10]!=0)return false;
        unsigned y,m,d;char extra;
        if(sscanf(w->date[i],"%4u-%2u-%2u%c",&y,&m,&d,&extra)!=3 || y<1970 || y>2099 || m<1 || m>12 || d<1)return false;
        static const unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};unsigned max=days[m-1]+(m==2 && y%4==0 && (y%100!=0 || y%400==0));if(d>max)return false;
    }
    return true;
}
bool net_weather_parse(const char *json,net_weather_t *out){
    cJSON *root=parse(json);net_weather_t t={0};bool ok=false;
    cJSON *current=cJSON_GetObjectItemCaseSensitive(root,"current"),*daily=cJSON_GetObjectItemCaseSensitive(root,"daily");
    if(!number(cJSON_GetObjectItemCaseSensitive(current,"temperature_2m"),-100,70,&t.temperature10,10) ||
       !number(cJSON_GetObjectItemCaseSensitive(current,"weather_code"),0,99,&t.code,1))goto done;
    const char *keys[]={"time","temperature_2m_min","temperature_2m_max","precipitation_probability_max"};
    for(unsigned i=0;i<3;i++)for(unsigned k=0;k<4;k++){
        cJSON *v=cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(daily,keys[k]),(int)i);
        if(k==0){if(!cJSON_IsString(v) || strlen(v->valuestring)!=10)goto done;for(unsigned j=0;j<10;j++)if(j==4 || j==7 ? v->valuestring[j]!='-' : v->valuestring[j]<'0' || v->valuestring[j]>'9')goto done;memcpy(t.date[i],v->valuestring,11);}
        else if(!number(v,k==3?0:-100,k==3?100:70,k==1?&t.low10[i]:k==2?&t.high10[i]:&t.rain[i],k==3?1:10))goto done;
    }
    for(unsigned i=0;i<3;i++)if(t.low10[i]>t.high10[i])goto done;
    t.valid=true;ok=net_weather_valid(&t);if(ok)*out=t;
done:cJSON_Delete(root);return ok;
}
bool net_quote_parse(const char *json,net_quote_t *out){
    cJSON *r=parse(json);net_quote_t q={0};bool ok=string_field(r,"hitokoto",q.text,sizeof q.text)&&string_field(r,"from",q.source,sizeof q.source);
    if(ok)*out=q;
    cJSON_Delete(r);return ok;
}
bool net_pack_valid(const net_pack_t *p){
    if(!p || p->magic!=PACK_MAGIC || p->count==0 || p->count>NET_CARDS || !p->title[0] || !net_text_valid(p->title,sizeof p->title))return false;
    for(unsigned i=0;i<p->count;i++)if(!p->cards[i].word[0] || !p->cards[i].meaning[0] || !net_text_valid(p->cards[i].word,sizeof p->cards[i].word) || !net_text_valid(p->cards[i].meaning,sizeof p->cards[i].meaning) || !net_text_valid(p->cards[i].example,sizeof p->cards[i].example) || !net_text_valid(p->cards[i].phonetic,sizeof p->cards[i].phonetic))return false;
    return true;
}
bool net_pack_parse(const char *json,net_pack_t *out){
    cJSON *r=parse(json);net_pack_t *p=calloc(1,sizeof *p);bool ok=false;
    if(!p){cJSON_Delete(r);return false;}p->magic=PACK_MAGIC;
    cJSON *cards=cJSON_GetObjectItemCaseSensitive(r,"cards");int count=cJSON_GetArraySize(cards);
    if(!string_field(r,"title",p->title,sizeof p->title) || !cJSON_IsArray(cards) || count<1 || count>NET_CARDS)goto done;
    p->count=(unsigned)count;
    for(unsigned i=0;i<p->count;i++){
        cJSON *card=cJSON_GetArrayItem(cards,(int)i);
        if(!string_field(card,"word",p->cards[i].word,sizeof p->cards[i].word) || !string_field(card,"meaning",p->cards[i].meaning,sizeof p->cards[i].meaning))goto done;
        cJSON *example=cJSON_GetObjectItemCaseSensitive(card,"example");
        if(example && (!cJSON_IsString(example) || !net_text_valid(example->valuestring,sizeof p->cards[i].example)))goto done;
        if(example)snprintf(p->cards[i].example,sizeof p->cards[i].example,"%s",example->valuestring);
        cJSON *phonetic=cJSON_GetObjectItemCaseSensitive(card,"phonetic");
        if(phonetic && (!cJSON_IsString(phonetic) || !net_text_valid(phonetic->valuestring,sizeof p->cards[i].phonetic)))goto done;
        if(phonetic)snprintf(p->cards[i].phonetic,sizeof p->cards[i].phonetic,"%s",phonetic->valuestring);
    }
    ok=net_pack_valid(p);if(ok)*out=*p;
done:free(p);cJSON_Delete(r);return ok;
}
bool net_dictionary_parse(const char *json,const char *word,const char *meaning,net_card_t *out){
    cJSON *r=parse(json);net_card_t card={0};bool ok=false;
    if(!word || !meaning || !net_text_valid(word,sizeof card.word) || !net_text_valid(meaning,sizeof card.meaning))goto done;
    cJSON *entry=cJSON_GetArrayItem(r,0),*m=cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(entry,"meanings"),0);
    cJSON *def=cJSON_GetArrayItem(cJSON_GetObjectItemCaseSensitive(m,"definitions"),0);
    if(!string_field(def,"definition",card.example,sizeof card.example))goto done;
    snprintf(card.word,sizeof card.word,"%s",word);snprintf(card.meaning,sizeof card.meaning,"%s",meaning);*out=card;ok=true;
done:cJSON_Delete(r);return ok;
}
bool net_upload_parse(const char *json,const char *pin,net_pack_t *out){
    cJSON *root=parse(json);cJSON *code=cJSON_GetObjectItemCaseSensitive(root,"pin");
    bool ok=cJSON_IsString(code) && pin && !strcmp(code->valuestring,pin);cJSON_Delete(root);
    return ok && net_pack_parse(json,out);
}
bool net_settings_parse(const char *json,const char *expected,unsigned *city_out,char url_out[256]){
    cJSON *root=parse(json),*pin=cJSON_GetObjectItemCaseSensitive(root,"pin"),*city=cJSON_GetObjectItemCaseSensitive(root,"city"),*url=cJSON_GetObjectItemCaseSensitive(root,"url");
    bool ok=expected && cJSON_IsString(pin) && !strcmp(pin->valuestring,expected) && cJSON_IsNumber(city) && city->valuedouble==city->valueint && city->valueint>=0 && city->valueint<8 && cJSON_IsString(url) && (!url->valuestring[0] || net_url_valid(url->valuestring));
    if(ok){*city_out=(unsigned)city->valueint;snprintf(url_out,256,"%s",url->valuestring);}
    cJSON_Delete(root);return ok;
}
bool net_quotes_valid(const net_quotes_t *q){
    if(!q || q->magic!=QUOTE_MAGIC || !q->count || q->count>NET_HISTORY)return false;
    for(unsigned i=0;i<q->count;i++)if(!q->items[i].text[0] || !q->items[i].source[0] || !net_text_valid(q->items[i].text,sizeof q->items[i].text) || !net_text_valid(q->items[i].source,sizeof q->items[i].source))return false;
    return true;
}
void net_quote_push(net_quotes_t *q,const net_quote_t *quote){
    if(!net_quotes_valid(q)){memset(q,0,sizeof *q);q->magic=QUOTE_MAGIC;}
    unsigned n=q->count<NET_HISTORY?q->count:NET_HISTORY-1;
    memmove(q->items+1,q->items,n*sizeof *quote);q->items[0]=*quote;if(q->count<NET_HISTORY)q->count++;
}
const char *net_weather_name(int code){
    if(code==0)return "晴";
    if(code<=3)return "多云";
    if(code<=48)return "雾";
    if(code<=67)return "雨";
    if(code<=77)return "雪";
    if(code<=82)return "阵雨";
    if(code<=86)return "阵雪";
    return "雷雨";
}
static unsigned poetry_code(const unsigned char *p,unsigned *n){
    *n=*p<128?1:(*p&0xe0)==0xc0?2:3;
    if(*n==2)return ((p[0]&31)<<6)|(p[1]&63);
    if(*n==3)return ((p[0]&15)<<12)|((p[1]&63)<<6)|(p[2]&63);
    return *p;
}
static bool poetry_stop(unsigned c){
    return c==0xff0c || c==0x3002 || c==0xff01 || c==0xff1f || c==0xff1b || c==0x3001 || c==0xff1a ||
           c==',' || c=='.' || c=='!' || c=='?' || c==';' || c==':';
}
unsigned net_poetry_page(const char *source,unsigned page,char out[512]){
    /* Punctuation is authoritative: do not force ci into seven-character lines.
       Without punctuation, infer five-character Chinese verse where unambiguous.
       The attribution follows a newline and does not influence that inference. */
    unsigned count=0;bool marked=false,han=true;
    for(const unsigned char *q=(const unsigned char *)source;*q && *q!='\n';){
        unsigned n,c=poetry_code(q,&n);marked|=poetry_stop(c);han&=c>=0x4e00 && c<=0x9fff;count++;q+=n;
    }
    unsigned limit=marked?11:(han && count && count%5==0 && count%7!=0)?5:7;
    const unsigned char *p=(const unsigned char *)source;unsigned line=0,column=0,written=0;bool active=false;
    while(*p){
        if(*p=='\n'){if(column)line++;column=0;active=false;limit=11;p++;continue;}
        unsigned n,c=poetry_code(p,&n);bool stop=poetry_stop(c);
        if(column==limit && !stop){line++;column=0;active=false;}
        if(line/6==page){if(!active && written)out[written++]='\n';memcpy(out+written,p,n);written+=n;}
        active=true;column++;p+=n;
        if(stop){line++;column=0;active=false;}
    }
    unsigned total=line+(column>0);out[written]=0;return total?(total+5)/6:1;
}
bool net_pack_restore(const void *blob,size_t size,net_pack_t *out){
    typedef struct {char word[48],meaning[128],example[160];} old_card_t;
    typedef struct {uint32_t magic;unsigned count;char title[48];old_card_t cards[NET_CARDS];} old_pack_t;
    if(size==sizeof *out){memcpy(out,blob,size);return net_pack_valid(out);}
    if(size!=sizeof(old_pack_t))return false;
    const old_pack_t *old=blob;memset(out,0,sizeof *out);out->magic=old->magic;out->count=old->count;
    memcpy(out->title,old->title,sizeof out->title);
    for(unsigned i=0;i<NET_CARDS;i++)memcpy(&out->cards[i],&old->cards[i],sizeof(old_card_t));
    return net_pack_valid(out);
}
