#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define NET_CARDS 16
#define NET_HISTORY 4
typedef struct { char word[48],meaning[128],example[160],phonetic[64]; } net_card_t;
typedef struct { uint32_t magic; unsigned count; char title[48]; net_card_t cards[NET_CARDS]; } net_pack_t;
typedef struct { int temperature10,code; int low10[3],high10[3],rain[3]; char date[3][11]; int64_t fetched; bool valid; } net_weather_t;
typedef struct { char text[384],source[96]; } net_quote_t;
typedef struct { uint32_t magic; unsigned count; net_quote_t items[NET_HISTORY]; } net_quotes_t;
bool net_text_valid(const char *text,size_t capacity);
bool net_url_valid(const char *url);
bool net_weather_parse(const char *json,net_weather_t *out);
bool net_weather_valid(const net_weather_t *weather);
bool net_quote_parse(const char *json,net_quote_t *out);
bool net_pack_parse(const char *json,net_pack_t *out);
bool net_upload_parse(const char *json,const char *pin,net_pack_t *out);
bool net_settings_parse(const char *json,const char *pin,unsigned *city,char url[256]);
bool net_dictionary_parse(const char *json,const char *word,const char *meaning,net_card_t *out);
bool net_pack_valid(const net_pack_t *pack);
bool net_quotes_valid(const net_quotes_t *quotes);
void net_quote_push(net_quotes_t *quotes,const net_quote_t *quote);
const char *net_weather_name(int code);
/* Punctuation-led ci/verse; infer unpunctuated five/seven-character verse.
   Six display lines per page, at most twelve full-width glyphs per line. */
unsigned net_poetry_page(const char *source,unsigned page,char out[512]);
bool net_pack_restore(const void *blob,size_t size,net_pack_t *out);
