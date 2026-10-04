// main/race_ui.c —— 极速躲避游戏界面。
// 视觉:深色公路 + 三条车道 + 像素风障碍与赛车。全部用 LVGL 画布绘制,不依赖 demo 外壳。
#include "race_ui.h"

#include <string.h>

// ---------------------------------------------------------------------------
// 布局常量(240x320 竖屏)
// ---------------------------------------------------------------------------
#define ROAD_X        24
#define ROAD_W        192
#define LANE_W        (ROAD_W / RACE_LANE_COUNT)   // 64
#define ROAD_TOP      36
#define ROW_H         22
#define ROAD_H        (RACE_TRACK_ROWS * ROW_H)    // 264
#define PIXEL_SCALE   4

// ---------------------------------------------------------------------------
// 配色(RGB565)
// ---------------------------------------------------------------------------
#define COLOR_BG       0x0B0E14
#define COLOR_PANEL    0x161B24
#define COLOR_TEXT     0xEAF3FF
#define COLOR_DIM      0x8A94A6
#define COLOR_ACCENT   0xFFD84A
#define COLOR_DANGER   0xFF5A36

#define COLOR_ROAD     0x1B2028
#define COLOR_EDGE     0x2A3140
#define COLOR_LINE     0xE8EAF0
#define COLOR_OB_BODY  0xFF5A36
#define COLOR_OB_DARK  0x7A1F0A
#define COLOR_CAR_DARK 0x15181E
#define COLOR_CAR_GLOW 0xFFE66D
#define COLOR_CAR_SPORT    0xFF3B30
#define COLOR_CAR_OFFROAD  0x3ECF5A

// ---------------------------------------------------------------------------
// 像素精灵(数字=画布调色板索引;'0'=透明)
// ---------------------------------------------------------------------------
static const char *const SPRITE_CAR_SPORT[] = {
    "..55555555..",
    ".5777777775.",
    ".5777777775.",
    ".5555555555.",
    "555555555555",
    "555555555555",
    ".57......75.",
    ".66......66.",
    NULL,
};

static const char *const SPRITE_CAR_OFFROAD[] = {
    ".6666666666.",
    ".5555555555.",
    ".5777777775.",
    ".5777777775.",
    ".5555555555.",
    "555555555555",
    "555555555555",
    ".57......75.",
    ".66......66.",
    NULL,
};

static const char *const SPRITE_OB_BARRIER[] = {
    "333333333333",
    "333333333333",
    "444444444444",
    "333333333333",
    "444444444444",
    "333333333333",
    NULL,
};

static const char *const SPRITE_OB_CONE[] = {
    "....33....",
    "...3333...",
    "..333333..",
    ".33333333.",
    "..444444..",
    "..444444..",
    NULL,
};

// ---------------------------------------------------------------------------
// 画布辅助(I4 索引格式,避免逐像素 invalidate)
// ---------------------------------------------------------------------------
static void canvas_px(lv_obj_t *canvas, int x, int y, uint8_t color) {
    lv_draw_buf_t *db = lv_canvas_get_draw_buf(canvas);
    uint8_t *data = lv_draw_buf_goto_xy(db, x, y);
    if (!data) {
        return;
    }
    uint8_t shift = (uint8_t)(4 - 4 * (x & 1));
    *data = (uint8_t)((*data & ~(0x0FU << shift)) | ((color & 0x0FU) << shift));
}

static void canvas_fill(lv_obj_t *canvas, uint8_t color_index) {
    lv_draw_buf_t *db = lv_canvas_get_draw_buf(canvas);
    if (!db || !db->data) {
        return;
    }
    uint32_t stride = db->header.stride;
    // I4 画布缓冲布局为 [调色板][像素],必须先跳过调色板,否则会把调色板清成黑。
    uint8_t *pixels = db->data + LV_COLOR_INDEXED_PALETTE_SIZE(db->header.cf) * sizeof(lv_color32_t);
    uint8_t byte = (uint8_t)((color_index & 0x0F) * 0x11);
    for (uint32_t y = 0; y < db->header.h; y++) {
        memset(pixels + y * stride, byte, stride);
    }
}

static int sprite_width(const char *const *sprite) {
    return sprite[0] ? (int)strlen(sprite[0]) : 0;
}

static int sprite_height(const char *const *sprite) {
    int h = 0;
    while (sprite[h]) {
        h++;
    }
    return h;
}

static void draw_sprite(lv_obj_t *canvas, int origin_x, int origin_y,
                        const char *const *sprite, int scale) {
    for (int row = 0; sprite[row]; row++) {
        for (int col = 0; sprite[row][col]; col++) {
            uint8_t color = (uint8_t)(sprite[row][col] - '0');
            if (color == 0) {
                continue;
            }
            for (int dy = 0; dy < scale; dy++) {
                for (int dx = 0; dx < scale; dx++) {
                    canvas_px(canvas, origin_x + col * scale + dx,
                              origin_y + row * scale + dy, color);
                }
            }
        }
    }
}

static const char *const *car_sprite(uint8_t car_kind) {
    return car_kind == RACE_CAR_OFFROAD ? SPRITE_CAR_OFFROAD : SPRITE_CAR_SPORT;
}

static uint32_t car_body_color(uint8_t car_kind) {
    return car_kind == RACE_CAR_OFFROAD ? COLOR_CAR_OFFROAD : COLOR_CAR_SPORT;
}

static const char *const *obstacle_sprite(race_obstacle_kind_t kind) {
    return kind == RACE_OBSTACLE_CONE ? SPRITE_OB_CONE : SPRITE_OB_BARRIER;
}

// ---------------------------------------------------------------------------
// 通用控件
// ---------------------------------------------------------------------------
static lv_obj_t *label_make(lv_obj_t *parent, const char *text,
                            const lv_font_t *font, uint32_t color,
                            lv_coord_t x, lv_coord_t y) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_pos(label, x, y);
    if (text) {
        lv_label_set_text(label, text);
    }
    return label;
}

static lv_obj_t *screen_create(void) {
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(scr, lv_color_hex(COLOR_BG), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(scr, 0, 0);
    lv_obj_set_style_pad_all(scr, 0, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    return scr;
}

static void battery_label_set(lv_obj_t *label, int soc) {
    if (soc < 0 || soc > 100) {
        lv_label_set_text(label, "--");
        return;
    }
    lv_label_set_text_fmt(label, "%d%%", soc);
}

// ---------------------------------------------------------------------------
// 标题 / 车型·难度选择页
// ---------------------------------------------------------------------------
LV_DRAW_BUF_DEFINE_STATIC(preview_buf, 64, 48, LV_COLOR_FORMAT_I4);

void race_title_build(race_title_view_t *view, uint8_t selected_car,
                      uint8_t selected_speed, uint32_t best_m) {
    memset(view, 0, sizeof(*view));

    view->scr = screen_create();

    lv_obj_t *title = label_make(view->scr, "\u6781\u901F\u8EB2\u907F",
                                 &app_font_28, COLOR_ACCENT, 0, 6);
    lv_obj_set_width(title, 240);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);

    LV_DRAW_BUF_INIT_STATIC(preview_buf);
    view->preview = lv_canvas_create(view->scr);
    lv_canvas_set_draw_buf(view->preview, &preview_buf);
    lv_obj_set_pos(view->preview, (240 - 64) / 2, 40);

    view->car_row_label = label_make(view->scr, "\u8F66\u578B",
                                     &app_font_16, COLOR_DIM, 8, 110);
    view->speed_row_label = label_make(view->scr, "\u96BE\u5EA6",
                                       &app_font_16, COLOR_DIM, 8, 154);

    const char *car_names[RACE_CAR_COUNT] = {
        "\u8DD1\u8F66",       // 跑车
        "\u8D8A\u91CE\u8F66", // 越野车
    };
    for (int i = 0; i < RACE_CAR_COUNT; i++) {
        view->car_labels[i] = label_make(view->scr, car_names[i], &app_font_16,
                                         COLOR_DIM, 0, 0);
        lv_obj_set_style_pad_all(view->car_labels[i], 10, 0);
        lv_obj_set_width(view->car_labels[i], 88);
        lv_obj_set_style_text_align(view->car_labels[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(view->car_labels[i], 48 + i * 96, 100);
    }

    const char *speed_names[RACE_SPEED_COUNT] = {
        "\u6162", // 慢
        "\u4E2D", // 中
        "\u5FEB", // 快
    };
    for (int i = 0; i < RACE_SPEED_COUNT; i++) {
        view->speed_labels[i] = label_make(view->scr, speed_names[i], &app_font_16,
                                           COLOR_DIM, 0, 0);
        lv_obj_set_style_pad_all(view->speed_labels[i], 10, 0);
        lv_obj_set_width(view->speed_labels[i], 52);
        lv_obj_set_style_text_align(view->speed_labels[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(view->speed_labels[i], 48 + i * 60, 144);
    }

    view->best_label = label_make(view->scr, NULL, &app_font_16, COLOR_TEXT, 0, 192);
    lv_obj_set_width(view->best_label, 240);
    lv_obj_set_style_text_align(view->best_label, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *hint = label_make(view->scr,
        "\u4E0A/\u4E0B \u8C03\u6574   \u786E\u5B9A \u5207\u6362\n\u957F\u6309 \u5F00\u59CB",
        &app_font_16, COLOR_DIM, 0, 266);
    lv_obj_set_width(hint, 240);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);

    view->battery_label = label_make(view->scr, "--", &app_font_16, COLOR_DIM, 0, 8);
    lv_obj_set_width(view->battery_label, 60);
    lv_obj_set_style_text_align(view->battery_label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(view->battery_label, LV_ALIGN_TOP_RIGHT, -8, 8);

    race_title_set_selection(view, selected_car, selected_speed, false);
    race_title_best(view, best_m);
    lv_screen_load(view->scr);
}

void race_title_set_selection(race_title_view_t *view, uint8_t selected_car,
                              uint8_t selected_speed, bool focus_speed) {
    for (int i = 0; i < RACE_CAR_COUNT; i++) {
        bool selected = ((int)selected_car == i);
        lv_obj_set_style_bg_color(view->car_labels[i],
            lv_color_hex(selected ? COLOR_ACCENT : COLOR_PANEL), 0);
        lv_obj_set_style_bg_opa(view->car_labels[i], LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(view->car_labels[i],
            lv_color_hex(selected ? 0x17120A : COLOR_DIM), 0);
    }
    for (int i = 0; i < RACE_SPEED_COUNT; i++) {
        bool selected = ((int)selected_speed == i);
        lv_obj_set_style_bg_color(view->speed_labels[i],
            lv_color_hex(selected ? COLOR_ACCENT : COLOR_PANEL), 0);
        lv_obj_set_style_bg_opa(view->speed_labels[i], LV_OPA_COVER, 0);
        lv_obj_set_style_text_color(view->speed_labels[i],
            lv_color_hex(selected ? 0x17120A : COLOR_DIM), 0);
    }
    if (view->car_row_label) {
        lv_obj_set_style_text_color(view->car_row_label,
            lv_color_hex(focus_speed ? COLOR_DIM : COLOR_ACCENT), 0);
    }
    if (view->speed_row_label) {
        lv_obj_set_style_text_color(view->speed_row_label,
            lv_color_hex(focus_speed ? COLOR_ACCENT : COLOR_DIM), 0);
    }

    if (view->preview) {
        lv_canvas_set_palette(view->preview, RACE_PX_ROAD,
            lv_color_to_32(lv_color_hex(COLOR_ROAD), LV_OPA_COVER));
        lv_canvas_set_palette(view->preview, RACE_PX_CAR_BODY,
            lv_color_to_32(lv_color_hex(car_body_color(selected_car)), LV_OPA_COVER));
        lv_canvas_set_palette(view->preview, RACE_PX_CAR_DARK,
            lv_color_to_32(lv_color_hex(COLOR_CAR_DARK), LV_OPA_COVER));
        lv_canvas_set_palette(view->preview, RACE_PX_CAR_GLOW,
            lv_color_to_32(lv_color_hex(COLOR_CAR_GLOW), LV_OPA_COVER));
        canvas_fill(view->preview, RACE_PX_ROAD);

        const char *const *sprite = car_sprite(selected_car);
        int w = sprite_width(sprite) * PIXEL_SCALE;
        int h = sprite_height(sprite) * PIXEL_SCALE;
        draw_sprite(view->preview, (64 - w) / 2, (48 - h) / 2, sprite, PIXEL_SCALE);
        lv_obj_invalidate(view->preview);
    }
}

void race_title_best(race_title_view_t *view, uint32_t best_m) {
    if (!view->best_label) {
        return;
    }
    lv_label_set_text_fmt(view->best_label,
                          "\u6700\u4F73\u7EAA\u5F55 %lu \u7C73",
                          (unsigned long)best_m);
}

void race_title_battery(race_title_view_t *view, int soc) {
    if (view->battery_label) {
        battery_label_set(view->battery_label, soc);
    }
}

// ---------------------------------------------------------------------------
// 游戏页
// ---------------------------------------------------------------------------
LV_DRAW_BUF_DEFINE_STATIC(road_buf, ROAD_W, ROAD_H, LV_COLOR_FORMAT_I4);

static int lane_center_x(int lane) {
    return lane * LANE_W + LANE_W / 2;
}

static void draw_road_base(lv_obj_t *road) {
    canvas_fill(road, RACE_PX_ROAD);

    // 路缘(左右各 2px)
    for (int y = 0; y < ROAD_H; y++) {
        canvas_px(road, 0, y, RACE_PX_EDGE);
        canvas_px(road, 1, y, RACE_PX_EDGE);
        canvas_px(road, ROAD_W - 2, y, RACE_PX_EDGE);
        canvas_px(road, ROAD_W - 1, y, RACE_PX_EDGE);
    }

    // 车道分隔虚线(两处边界)
    for (int lane = 1; lane < RACE_LANE_COUNT; lane++) {
        int x = lane * LANE_W;
        for (int y = 0; y < ROAD_H; y++) {
            bool on = ((y / 8) % 2) == 0;
            if (on) {
                canvas_px(road, x - 1, y, RACE_PX_LINE);
                canvas_px(road, x, y, RACE_PX_LINE);
            }
        }
    }
}

static void draw_obstacle(lv_obj_t *road, const race_obstacle_t *ob) {
    const char *const *sprite = obstacle_sprite(ob->kind);
    int w = sprite_width(sprite) * PIXEL_SCALE;
    int h = sprite_height(sprite) * PIXEL_SCALE;
    int x = lane_center_x(ob->lane) - w / 2;
    int y = (int)ob->row * ROW_H + (ROW_H - h) / 2;
    draw_sprite(road, x, y, sprite, PIXEL_SCALE);
}

static void draw_player(lv_obj_t *road, const race_model_t *model,
                        uint8_t car_kind) {
    const char *const *sprite = car_sprite(car_kind);
    int w = sprite_width(sprite) * PIXEL_SCALE;
    int h = sprite_height(sprite) * PIXEL_SCALE;
    int x = lane_center_x(model->player_lane) - w / 2;
    int y = ROAD_H - h - 4;
    draw_sprite(road, x, y, sprite, PIXEL_SCALE);
}

void race_game_build(race_game_view_t *view, uint8_t car_kind) {
    memset(view, 0, sizeof(*view));

    view->scr = screen_create();

    view->score_label = label_make(view->scr, "0 \u7C73", &app_font_28,
                                   COLOR_TEXT, 8, 4);
    view->battery_label = label_make(view->scr, "--", &app_font_16, COLOR_DIM, 0, 6);
    lv_obj_set_width(view->battery_label, 60);
    lv_obj_set_style_text_align(view->battery_label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(view->battery_label, LV_ALIGN_TOP_RIGHT, -8, 6);

    LV_DRAW_BUF_INIT_STATIC(road_buf);
    view->road = lv_canvas_create(view->scr);
    lv_canvas_set_draw_buf(view->road, &road_buf);

    lv_canvas_set_palette(view->road, RACE_PX_ROAD,
        lv_color_to_32(lv_color_hex(COLOR_ROAD), LV_OPA_COVER));
    lv_canvas_set_palette(view->road, RACE_PX_EDGE,
        lv_color_to_32(lv_color_hex(COLOR_EDGE), LV_OPA_COVER));
    lv_canvas_set_palette(view->road, RACE_PX_LINE,
        lv_color_to_32(lv_color_hex(COLOR_LINE), LV_OPA_COVER));
    lv_canvas_set_palette(view->road, RACE_PX_OB_BODY,
        lv_color_to_32(lv_color_hex(COLOR_OB_BODY), LV_OPA_COVER));
    lv_canvas_set_palette(view->road, RACE_PX_OB_DARK,
        lv_color_to_32(lv_color_hex(COLOR_OB_DARK), LV_OPA_COVER));
    lv_canvas_set_palette(view->road, RACE_PX_CAR_BODY,
        lv_color_to_32(lv_color_hex(car_body_color(car_kind)), LV_OPA_COVER));
    lv_canvas_set_palette(view->road, RACE_PX_CAR_DARK,
        lv_color_to_32(lv_color_hex(COLOR_CAR_DARK), LV_OPA_COVER));
    lv_canvas_set_palette(view->road, RACE_PX_CAR_GLOW,
        lv_color_to_32(lv_color_hex(COLOR_CAR_GLOW), LV_OPA_COVER));

    lv_obj_set_pos(view->road, ROAD_X, ROAD_TOP);

    lv_obj_t *hint = label_make(view->scr,
        "\u4E0A\u4E0B\u79FB\u52A8", &app_font_16, COLOR_DIM, 0, 302);
    lv_obj_set_width(hint, 240);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);

    view->status_label = lv_label_create(view->scr);
    lv_obj_set_style_text_font(view->status_label, &app_font_16, 0);
    lv_obj_set_style_text_color(view->status_label, lv_color_hex(COLOR_TEXT), 0);
    lv_obj_set_style_text_align(view->status_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_bg_color(view->status_label, lv_color_hex(0x0B111C), 0);
    lv_obj_set_style_bg_opa(view->status_label, LV_OPA_90, 0);
    lv_obj_set_style_border_color(view->status_label, lv_color_hex(COLOR_ACCENT), 0);
    lv_obj_set_style_border_width(view->status_label, 2, 0);
    lv_obj_set_style_pad_all(view->status_label, 12, 0);
    lv_obj_center(view->status_label);
    lv_obj_add_flag(view->status_label, LV_OBJ_FLAG_HIDDEN);

    lv_screen_load(view->scr);
}

void race_game_render(race_game_view_t *view, const race_model_t *model,
                      uint8_t car_kind) {
    if (!view->road) {
        return;
    }
    draw_road_base(view->road);
    for (uint8_t i = 0; i < model->obstacle_count; i++) {
        draw_obstacle(view->road, &model->obstacles[i]);
    }
    draw_player(view->road, model, car_kind);
    lv_obj_invalidate(view->road);
}

void race_game_score(race_game_view_t *view, uint32_t distance_m) {
    if (!view->score_label) {
        return;
    }
    lv_label_set_text_fmt(view->score_label, "%lu \u7C73",
                          (unsigned long)distance_m);
}

void race_game_battery(race_game_view_t *view, int soc) {
    if (view->battery_label) {
        battery_label_set(view->battery_label, soc);
    }
}

void race_game_status(race_game_view_t *view, const char *text) {
    if (!view->status_label) {
        return;
    }
    if (!text) {
        lv_obj_add_flag(view->status_label, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    lv_label_set_text(view->status_label, text);
    lv_obj_remove_flag(view->status_label, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(view->status_label);
}

// ---------------------------------------------------------------------------
// 结算页
// ---------------------------------------------------------------------------
void race_over_build(race_over_view_t *view, uint32_t distance_m,
                     uint32_t best_m, bool new_record) {
    memset(view, 0, sizeof(*view));

    view->scr = screen_create();

    lv_obj_t *title = label_make(view->scr, "\u6E38\u620F\u7ED3\u675F",
                                 &app_font_28, COLOR_DANGER, 0, 40);
    lv_obj_set_width(title, 240);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);

    view->result_label = label_make(view->scr, NULL, &app_font_16, COLOR_TEXT, 0, 120);
    lv_obj_set_width(view->result_label, 240);
    lv_obj_set_style_text_align(view->result_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text_fmt(view->result_label,
                          "\u672C\u5C40\u8DDD\u79BB %lu \u7C73",
                          (unsigned long)distance_m);

    view->best_label = label_make(view->scr, NULL, &app_font_16, COLOR_DIM, 0, 154);
    lv_obj_set_width(view->best_label, 240);
    lv_obj_set_style_text_align(view->best_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text_fmt(view->best_label,
                          "\u6700\u4F73\u7EAA\u5F55 %lu \u7C73",
                          (unsigned long)best_m);

    view->record_label = label_make(view->scr,
        "\u65B0\u7EAA\u5F55!", &app_font_16, COLOR_ACCENT, 0, 188);
    lv_obj_set_width(view->record_label, 240);
    lv_obj_set_style_text_align(view->record_label, LV_TEXT_ALIGN_CENTER, 0);
    if (!new_record) {
        lv_obj_add_flag(view->record_label, LV_OBJ_FLAG_HIDDEN);
    }

    lv_obj_t *hint = label_make(view->scr,
        "\u6309\u786E\u5B9A\u518D\u6765\u4E00\u5C40\n\u957F\u6309\u8FD4\u56DE\u4E3B\u83DC\u5355",
        &app_font_16, COLOR_DIM, 0, 252);
    lv_obj_set_width(hint, 240);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);

    view->battery_label = label_make(view->scr, "--", &app_font_16, COLOR_DIM, 0, 8);
    lv_obj_set_width(view->battery_label, 60);
    lv_obj_set_style_text_align(view->battery_label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_align(view->battery_label, LV_ALIGN_TOP_RIGHT, -8, 8);

    lv_screen_load(view->scr);
}

void race_over_battery(race_over_view_t *view, int soc) {
    if (view->battery_label) {
        battery_label_set(view->battery_label, soc);
    }
}
