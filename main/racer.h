#pragma once
#include <stdbool.h>
#include <stdint.h>

#define RACER_W 120
#define RACER_H 160
#define RACER_OBSTACLES 12
typedef enum { RACER_SELECT, RACER_RUNNING, RACER_PAUSED, RACER_CRASHED } racer_phase_t;
typedef enum { RACER_LEFT, RACER_RIGHT, RACER_OK, RACER_BACK } racer_input_t;
typedef struct { int32_t y; uint8_t lane, kind; bool active; } racer_obstacle_t;
typedef struct {
    racer_phase_t phase;
    uint8_t car, lane;
    uint32_t distance_mm, best_mm, avoided, rng, accumulator_ms, spawn_ms;
    racer_obstacle_t obstacles[RACER_OBSTACLES];
} racer_t;
void racer_init(racer_t *g, uint32_t seed);
void racer_input(racer_t *g, racer_input_t key);
void racer_tick(racer_t *g, uint32_t elapsed_ms);
void racer_render(const racer_t *g, uint16_t pixels[RACER_W * RACER_H]);
