// main/race_ui.h —— 极速躲避游戏的界面构建与绘制(重新设计,不复用 demo 外壳)。
#pragma once

#include "lvgl.h"
#include "race_model.h"
#include <stdbool.h>
#include <stdint.h>

#define RACE_CAR_SPORT   0
#define RACE_CAR_OFFROAD 1
#define RACE_CAR_COUNT   2

// 难度 = 游戏滚动速度(慢/中/快)
#define RACE_SPEED_SLOW    0
#define RACE_SPEED_MEDIUM  1
#define RACE_SPEED_FAST    2
#define RACE_SPEED_COUNT   3

// 由 assets/fonts 生成的子集字体(声明即可,编译由 main/CMakeLists.txt 链接)。
LV_FONT_DECLARE(app_font_16);
LV_FONT_DECLARE(app_font_28);

// 赛道画布 I4 调色板索引(与绘制辅助函数中的数字一一对应)。
enum {
    RACE_PX_ROAD = 0,
    RACE_PX_EDGE,
    RACE_PX_LINE,
    RACE_PX_OB_BODY,
    RACE_PX_OB_DARK,
    RACE_PX_CAR_BODY,
    RACE_PX_CAR_DARK,
    RACE_PX_CAR_GLOW,
};

// ---- 标题 / 车型·难度选择页 ----
typedef struct {
    lv_obj_t *scr;
    lv_obj_t *preview;              // 选中车型的像素预览画布
    lv_obj_t *car_labels[RACE_CAR_COUNT];
    lv_obj_t *speed_labels[RACE_SPEED_COUNT];
    lv_obj_t *car_row_label;        // "车型"
    lv_obj_t *speed_row_label;      // "难度"
    lv_obj_t *best_label;           // 最佳纪录
    lv_obj_t *battery_label;
} race_title_view_t;

void race_title_build(race_title_view_t *view, uint8_t selected_car,
                      uint8_t selected_speed, uint32_t best_m);
// 更新车型/难度选中项与焦点(focus_speed=true 表示当前编辑难度行)。
void race_title_set_selection(race_title_view_t *view, uint8_t selected_car,
                              uint8_t selected_speed, bool focus_speed);
void race_title_best(race_title_view_t *view, uint32_t best_m);
void race_title_battery(race_title_view_t *view, int soc);

// ---- 游戏页 ----
typedef struct {
    lv_obj_t *scr;
    lv_obj_t *road;                 // 赛道 I4 画布
    lv_obj_t *score_label;          // 顶部里程
    lv_obj_t *battery_label;        // 顶部电量
    lv_obj_t *status_label;         // 暂停/结算遮罩
} race_game_view_t;

void race_game_build(race_game_view_t *view, uint8_t car_kind);
void race_game_render(race_game_view_t *view, const race_model_t *model,
                      uint8_t car_kind);
void race_game_score(race_game_view_t *view, uint32_t distance_m);
void race_game_battery(race_game_view_t *view, int soc);
void race_game_status(race_game_view_t *view, const char *text); // NULL=隐藏

// ---- 结算页 ----
typedef struct {
    lv_obj_t *scr;
    lv_obj_t *result_label;
    lv_obj_t *best_label;
    lv_obj_t *record_label;         // "新纪录!" 提示,NULL 时由 build 决定显隐
    lv_obj_t *battery_label;
} race_over_view_t;

void race_over_build(race_over_view_t *view, uint32_t distance_m,
                     uint32_t best_m, bool new_record);
void race_over_battery(race_over_view_t *view, int soc);
