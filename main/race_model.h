// main/race_model.h
// 极速躲避游戏的纯逻辑模型：三车道、障碍从顶部下移、左右换道、按里程计分。
// 本文件不依赖 ESP-IDF / LVGL，可在宿主机上直接做单元测试。
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define RACE_LANE_COUNT    3
#define RACE_TRACK_ROWS    12
#define RACE_MAX_OBSTACLES 24

// 障碍类型(仅影响绘制,逻辑上一视同仁)
typedef enum {
    RACE_OBSTACLE_BARRIER = 0,
    RACE_OBSTACLE_CONE,
} race_obstacle_kind_t;

typedef enum {
    RACE_STATE_RUNNING = 0,
    RACE_STATE_PAUSED,
    RACE_STATE_GAME_OVER,
} race_state_t;

typedef enum {
    RACE_EVENT_NONE = 0,
    RACE_EVENT_ADVANCED,   // 普通前进一格
    RACE_EVENT_SPAWNED,    // 本步生成了新障碍
    RACE_EVENT_GAME_OVER,  // 撞车,游戏结束
} race_event_t;

typedef struct {
    uint8_t lane;                 // 0..RACE_LANE_COUNT-1
    uint8_t row;                  // 0..RACE_TRACK_ROWS-1,0=顶部
    race_obstacle_kind_t kind;    // 视觉类型
} race_obstacle_t;

typedef struct {
    uint8_t player_lane;          // 玩家当前车道 0..2
    uint32_t distance_m;          // 行驶里程(米),即本局得分
    uint32_t rng;                 // 确定性伪随机种子(宿主测试可固定)
    uint8_t spawn_countdown;      // 距离下一次生成的步数
    uint8_t obstacle_count;
    race_obstacle_t obstacles[RACE_MAX_OBSTACLES];
    race_state_t state;
} race_model_t;

// 初始化为 RUNNING 状态、空赛道。seed 为 0 时使用固定默认种子。
void race_model_init(race_model_t *model, uint32_t seed);

// 向左(-1)或向右(+1)换道;越界或非 RUNNING 返回 false。
bool race_model_move(race_model_t *model, int direction);

// 前进一格:里程+1、障碍下移、按需生成、判定碰撞。
race_event_t race_model_step(race_model_t *model);

// RUNNING <-> PAUSED 切换,返回是否发生切换。
bool race_model_toggle_pause(race_model_t *model);

// 查询某行某车道是否被障碍占据(供渲染使用)。
bool race_model_obstacle_at(const race_model_t *model, uint8_t row, uint8_t lane);

// 当前生成间隔(步数),随里程缩短,用于难度爬坡。
uint8_t race_model_spawn_interval(const race_model_t *model);
