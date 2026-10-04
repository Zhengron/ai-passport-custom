// tests/test_race_model.c —— 极速躲避游戏纯逻辑单元测试(宿主机可运行)。
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "race_model.h"

static int obstacles_in_row(const race_model_t *model, uint8_t row) {
    int count = 0;
    for (uint8_t lane = 0; lane < RACE_LANE_COUNT; lane++) {
        if (race_model_obstacle_at(model, row, lane)) {
            count++;
        }
    }
    return count;
}

static void test_initial_state(void) {
    race_model_t model;
    race_model_init(&model, 1234);
    assert(model.state == RACE_STATE_RUNNING);
    assert(model.player_lane == 1);
    assert(model.distance_m == 0);
    assert(model.obstacle_count == 0);
    assert(model.spawn_countdown == 3);
}

static void test_move_clamps_to_three_lanes(void) {
    race_model_t model;
    race_model_init(&model, 42);
    assert(model.player_lane == 1);

    assert(race_model_move(&model, -1)); // 1 -> 0
    assert(model.player_lane == 0);
    assert(!race_model_move(&model, -1)); // 已在最左,不能再左

    assert(race_model_move(&model, 1)); // 0 -> 1
    assert(race_model_move(&model, 1)); // 1 -> 2
    assert(model.player_lane == 2);
    assert(!race_model_move(&model, 1)); // 已在最右
}

static void test_step_advances_and_spawns(void) {
    race_model_t model;
    race_model_init(&model, 7);
    for (int i = 0; i < 12; i++) {
        race_event_t event = race_model_step(&model);
        assert(event != RACE_EVENT_GAME_OVER); // 前几步不会撞车
    }
    assert(model.distance_m == 12);
    assert(model.obstacle_count > 0);
}

static void test_no_two_obstacles_share_a_row(void) {
    // 障碍匀速下移且生成间隔 >= 2,因此任意时刻同一行最多一个障碍,
    // 玩家永远有至少两条车道可躲 —— 这是"可躲性"的关键不变量。
    // 白盒测试:每步直接站到底部两行都空的车道上,保证不死并校验不变量。
    race_model_t model;
    race_model_init(&model, 2026);
    for (int step = 0; step < 5000; step++) {
        bool need_move =
            race_model_obstacle_at(&model, RACE_TRACK_ROWS - 1, model.player_lane) ||
            race_model_obstacle_at(&model, RACE_TRACK_ROWS - 2, model.player_lane);
        if (need_move) {
            for (uint8_t target = 0; target < RACE_LANE_COUNT; target++) {
                if (!race_model_obstacle_at(&model, RACE_TRACK_ROWS - 1, target) &&
                    !race_model_obstacle_at(&model, RACE_TRACK_ROWS - 2, target)) {
                    model.player_lane = target;
                    break;
                }
            }
        }
        race_event_t event = race_model_step(&model);
        assert(event != RACE_EVENT_GAME_OVER); // 只要不变量成立就永远有活路
        for (uint8_t row = 0; row < RACE_TRACK_ROWS; row++) {
            assert(obstacles_in_row(&model, row) <= 1);
        }
    }
    assert(model.distance_m == 5000);
}

static void test_collision_ends_game(void) {
    race_model_t model;
    race_model_init(&model, 99);
    // 在玩家车道倒数第二行放一个障碍,下一步它移到玩家所在行 → 撞车。
    model.obstacle_count = 1;
    model.obstacles[0].lane = model.player_lane;
    model.obstacles[0].row = RACE_TRACK_ROWS - 2;
    model.obstacles[0].kind = RACE_OBSTACLE_BARRIER;

    race_event_t event = race_model_step(&model);
    assert(event == RACE_EVENT_GAME_OVER);
    assert(model.state == RACE_STATE_GAME_OVER);
    assert(model.distance_m == 1); // 撞车那一步仍计里程
}

static void test_move_into_obstacle_crashes(void) {
    race_model_t model;
    race_model_init(&model, 11);
    // 玩家在最左车道,最右车道底部有障碍;向右换到最右应立即撞车。
    model.obstacle_count = 1;
    model.obstacles[0].lane = 2;
    model.obstacles[0].row = RACE_TRACK_ROWS - 1;
    model.obstacles[0].kind = RACE_OBSTACLE_CONE;

    model.player_lane = 0;
    assert(race_model_move(&model, 1)); // 0 -> 1
    assert(model.state == RACE_STATE_RUNNING);
    assert(race_model_move(&model, 1)); // 1 -> 2,撞上底部障碍
    assert(model.state == RACE_STATE_GAME_OVER);
}

static void test_pause_and_speed_ramp(void) {
    race_model_t model;
    race_model_init(&model, 88);
    assert(race_model_spawn_interval(&model) == 5);

    assert(race_model_toggle_pause(&model));
    assert(model.state == RACE_STATE_PAUSED);
    assert(race_model_step(&model) == RACE_EVENT_NONE);
    assert(!race_model_move(&model, -1));
    assert(race_model_toggle_pause(&model));

    model.distance_m = 200;
    assert(race_model_spawn_interval(&model) == 2);
}

static void test_full_run_eventually_ends(void) {
    // 玩家呆在中间车道不动,随机障碍迟早进入该车道底部 → 撞车。
    race_model_t model;
    race_model_init(&model, 555);
    race_event_t event = RACE_EVENT_NONE;
    int steps = 0;
    while (event != RACE_EVENT_GAME_OVER && steps < 10000) {
        event = race_model_step(&model);
        steps++;
    }
    assert(event == RACE_EVENT_GAME_OVER);
    assert(model.state == RACE_STATE_GAME_OVER);
    assert(model.distance_m > 0);
}

int main(void) {
    test_initial_state();
    test_move_clamps_to_three_lanes();
    test_move_into_obstacle_crashes();
    test_step_advances_and_spawns();
    test_no_two_obstacles_share_a_row();
    test_collision_ends_game();
    test_pause_and_speed_ramp();
    test_full_run_eventually_ends();
    puts("race_model: all tests passed");
    return 0;
}
