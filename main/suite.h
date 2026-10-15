#pragma once
#include "racer.h"
#include <stdbool.h>
#include <stdint.h>
#define SUITE_CARDS 24
#define SUITE_COIN_CAP 1000000000u
#define SUITE_MENU_COUNT 12
typedef enum { SUITE_HOME, SUITE_MENU, SUITE_RACER, SUITE_SLOTS, SUITE_GOMOKU,
    SUITE_2048, SUITE_DICE, SUITE_FLASH, SUITE_POMO, SUITE_CLOCK,
    SUITE_WEATHER,SUITE_QUOTE,SUITE_PACK,SUITE_WORLD,SUITE_NETWORK } suite_page_t;
typedef enum { SUITE_PREV, SUITE_NEXT, SUITE_OK, SUITE_DOUBLE, SUITE_BACK } suite_key_t;
typedef struct { const char *word,*meaning,*example,*phonetic; } flashcard_t;
extern const flashcard_t suite_cards[SUITE_CARDS];
typedef struct { uint8_t board[225],cursor,axis,winner; uint16_t moves; } gomoku_t;
typedef struct { uint32_t cells[16],score,best; bool over,won; uint8_t direction; } tiles_t;
typedef struct { uint8_t result[3],bet_index; uint32_t elapsed,coins,payout; bool spinning; } slots_t;
typedef struct { uint8_t faces[3],count; uint32_t elapsed; bool rolling; } dice_t;
typedef struct { uint8_t box[SUITE_CARDS],index; uint32_t due[SUITE_CARDS],reviews; bool flipped; } flash_t;
typedef struct { uint32_t remaining,completed,alarms; uint8_t preset; bool running,rest; } pomo_t;
typedef struct { uint16_t year; uint8_t month,day,hour,minute,field; uint32_t fraction; bool calibrated; } suite_clock_t;
typedef struct {
    suite_page_t page;
    uint8_t selected,theme;
    uint8_t weather_code;
    uint32_t rng,visual_ms;
    racer_t racer;
    gomoku_t gomoku;
    tiles_t tiles;
    slots_t slots;
    dice_t dice;
    flash_t flash;
    pomo_t pomo;
    suite_clock_t clock;
    suite_clock_t clock_draft;
} suite_t;
typedef struct {
    uint32_t magic,coins,race_best,tile_best,pomo_completed,reviews,theme;
    uint32_t due[SUITE_CARDS];
    uint8_t boxes[SUITE_CARDS];
} suite_saved_t;
void suite_init(suite_t *s,uint32_t seed);
void suite_key(suite_t *s,suite_key_t key);
void suite_tick(suite_t *s,uint32_t elapsed);
void suite_save(const suite_t *s,suite_saved_t *out);
bool suite_load(suite_t *s,const suite_saved_t *in);
bool tiles_move(tiles_t *t,unsigned direction,uint32_t *rng);
void gomoku_play(gomoku_t *g);
void suite_render(const suite_t *s,uint16_t pixels[RACER_W*RACER_H]);
