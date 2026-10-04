// main/race_model.c —— 极速躲避游戏纯逻辑实现。
// 确定性 xorshift 伪随机 + 顶部不封路规则,保证游戏可躲且宿主可复现。
#include "race_model.h"

#include <string.h>

#define RACE_DEFAULT_SEED 0xC001D00DU

static uint32_t rng_next(race_model_t *model) {
    uint32_t x = model->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    model->rng = x ? x : RACE_DEFAULT_SEED;
    return model->rng;
}

// 障碍生成在顶部(第 0 行)。为避免出现不可躲避的"三车道全封"墙面,
// 只在顶部两行中至少留一条空车道;若顶部已封死则本步跳过生成。
static bool lane_clear_near_top(const race_model_t *model, uint8_t lane) {
    for (uint8_t i = 0; i < model->obstacle_count; i++) {
        const race_obstacle_t *ob = &model->obstacles[i];
        if (ob->lane == lane && ob->row <= 1) {
            return false;
        }
    }
    return true;
}

static void spawn_obstacle(race_model_t *model) {
    if (model->obstacle_count >= RACE_MAX_OBSTACLES) {
        return;
    }

    uint8_t candidates[RACE_LANE_COUNT];
    uint8_t candidate_count = 0;
    for (uint8_t lane = 0; lane < RACE_LANE_COUNT; lane++) {
        if (lane_clear_near_top(model, lane)) {
            candidates[candidate_count++] = lane;
        }
    }
    if (candidate_count == 0) {
        return; // 顶部两行全封,本步不生成,下一步再试
    }

    uint8_t lane = candidates[rng_next(model) % candidate_count];
    race_obstacle_t *ob = &model->obstacles[model->obstacle_count++];
    ob->lane = lane;
    ob->row = 0;
    ob->kind = (race_obstacle_kind_t)(rng_next(model) & 1U);
}

void race_model_init(race_model_t *model, uint32_t seed) {
    memset(model, 0, sizeof(*model));
    model->rng = seed ? seed : RACE_DEFAULT_SEED;
    model->player_lane = 1; // 中间车道起步
    model->spawn_countdown = 3; // 前三步让玩家就位
    model->state = RACE_STATE_RUNNING;
}

bool race_model_move(race_model_t *model, int direction) {
    if (model->state != RACE_STATE_RUNNING) {
        return false;
    }
    uint8_t next = model->player_lane;
    if (direction < 0) {
        if (next == 0) {
            return false;
        }
        next--;
    } else if (direction > 0) {
        if (next >= RACE_LANE_COUNT - 1) {
            return false;
        }
        next++;
    } else {
        return false;
    }

    model->player_lane = next;

    // 换道后若底部(玩家所在行)本车道已有障碍,立即判负。
    for (uint8_t i = 0; i < model->obstacle_count; i++) {
        const race_obstacle_t *ob = &model->obstacles[i];
        if (ob->row == RACE_TRACK_ROWS - 1 && ob->lane == next) {
            model->state = RACE_STATE_GAME_OVER;
            break;
        }
    }
    return true;
}

uint8_t race_model_spawn_interval(const race_model_t *model) {
    if (model->distance_m < 30) return 5;
    if (model->distance_m < 80) return 4;
    if (model->distance_m < 150) return 3;
    return 2;
}

race_event_t race_model_step(race_model_t *model) {
    if (model->state != RACE_STATE_RUNNING) {
        return RACE_EVENT_NONE;
    }

    model->distance_m++;

    // 1) 所有障碍下移一行,移出底部的丢弃。
    uint8_t write = 0;
    for (uint8_t i = 0; i < model->obstacle_count; i++) {
        race_obstacle_t *ob = &model->obstacles[i];
        ob->row++;
        if (ob->row >= RACE_TRACK_ROWS) {
            continue;
        }
        model->obstacles[write++] = *ob;
    }
    model->obstacle_count = write;

    // 2) 按里程自适应生成节奏。
    race_event_t result = RACE_EVENT_ADVANCED;
    if (model->spawn_countdown == 0) {
        spawn_obstacle(model);
        model->spawn_countdown = race_model_spawn_interval(model);
        result = RACE_EVENT_SPAWNED;
    } else {
        model->spawn_countdown--;
    }

    // 3) 碰撞判定:障碍到达底部(玩家所在行)且同车道。
    for (uint8_t i = 0; i < model->obstacle_count; i++) {
        const race_obstacle_t *ob = &model->obstacles[i];
        if (ob->row == RACE_TRACK_ROWS - 1 && ob->lane == model->player_lane) {
            model->state = RACE_STATE_GAME_OVER;
            return RACE_EVENT_GAME_OVER;
        }
    }

    return result;
}

bool race_model_toggle_pause(race_model_t *model) {
    if (model->state == RACE_STATE_RUNNING) {
        model->state = RACE_STATE_PAUSED;
        return true;
    }
    if (model->state == RACE_STATE_PAUSED) {
        model->state = RACE_STATE_RUNNING;
        return true;
    }
    return false;
}

bool race_model_obstacle_at(const race_model_t *model, uint8_t row, uint8_t lane) {
    for (uint8_t i = 0; i < model->obstacle_count; i++) {
        const race_obstacle_t *ob = &model->obstacles[i];
        if (ob->row == row && ob->lane == lane) {
            return true;
        }
    }
    return false;
}
