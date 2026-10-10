#include "racer.h"
#include <string.h>
#include <limits.h>

static uint32_t random_next(racer_t *g) {
    uint32_t x = g->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return g->rng = x;
}

void racer_init(racer_t *g, uint32_t seed) {
    memset(g, 0, sizeof(*g));
    g->rng = seed ? seed : 0x51a7u;
    g->lane = 1;
}

void racer_input(racer_t *g, racer_input_t key) {
    if (key == RACER_BACK) { g->phase = RACER_SELECT; return; }
    if (g->phase == RACER_SELECT) {
        if (key == RACER_LEFT || key == RACER_RIGHT) g->car ^= 1;
    } else if (g->phase == RACER_RUNNING) {
        if (key == RACER_LEFT && g->lane > 0) --g->lane;
        if (key == RACER_RIGHT && g->lane < 2) ++g->lane;
    }
    if (key != RACER_OK) return;
    if (g->phase == RACER_RUNNING) { g->phase = RACER_PAUSED; return; }
    if (g->phase == RACER_PAUSED) { g->phase = RACER_RUNNING; return; }
    uint8_t car = g->car;
    uint32_t best = g->best_mm, seed = g->rng;
    racer_init(g, seed);
    g->car = car; g->best_mm = best;
    g->phase = RACER_RUNNING;
}

static void spawn(racer_t *g) {
    unsigned safe = random_next(g) % 3;
    unsigned mask = 7u ^ (1u << safe);
    /* Early traffic contains one obstacle; later rows still leave a safe lane. */
    if (g->distance_mm < 150000 || random_next(g) % 3 == 0)
        mask = 1u << ((safe + 1 + random_next(g) % 2) % 3);
    for (unsigned lane = 0; lane < 3; ++lane) {
        if (!(mask & (1u << lane))) continue;
        for (unsigned i = 0; i < RACER_OBSTACLES; ++i) {
            racer_obstacle_t *o = &g->obstacles[i];
            if (!o->active) {
                *o = (racer_obstacle_t){ .y = -20000, .lane = lane,
                    .kind = random_next(g) % 3, .active = true };
                break;
            }
        }
    }
}

static void step(racer_t *g) {
    uint32_t level = g->distance_mm / 150000;
    if (level > 8) level = 8;
    uint32_t speed = 42000 + level * 6000;
    uint32_t distance = (15000 + level * 2000) / 50;
    if (UINT32_MAX - g->distance_mm < distance) g->distance_mm = UINT32_MAX;
    else g->distance_mm += distance;
    if (g->distance_mm > g->best_mm) g->best_mm = g->distance_mm;
    g->spawn_ms += 20;
    if (g->spawn_ms >= 1150) { g->spawn_ms = 0; spawn(g); }
    for (unsigned i = 0; i < RACER_OBSTACLES; ++i) {
        racer_obstacle_t *o = &g->obstacles[i];
        if (!o->active) continue;
        o->y += (int32_t)(speed / 50);
        /* Sprite body [y,y+18), player body [112,142). Swept step <=1.8px. */
        if (o->lane == g->lane && o->y + 18000 > 112000 && o->y < 142000) {
            g->phase = RACER_CRASHED;
            return;
        }
        if (o->y >= 160000) { o->active = false; ++g->avoided; }
    }
}

void racer_tick(racer_t *g, uint32_t elapsed_ms) {
    if (g->phase != RACER_RUNNING) return;
    /* A blocked render/task never advances seconds in one unplayable frame. */
    if (elapsed_ms > 100) elapsed_ms = 100;
    g->accumulator_ms += elapsed_ms;
    while (g->accumulator_ms >= 20 && g->phase == RACER_RUNNING) {
        g->accumulator_ms -= 20;
        step(g);
    }
}
