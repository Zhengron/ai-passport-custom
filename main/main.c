// main/main.c —— 极速躲避游戏:启动入口 + 全局状态机 + 游戏循环。
// 界面为全新设计(标题选车 / 赛道 / 结算),不复用 demo 测试菜单。
#include "bsp_i2c.h"
#include "bsp_display.h"
#include "bsp_button.h"
#include "bsp_battery.h"
#include "bsp_pins.h"
#include "race_model.h"
#include "race_ui.h"
#include "lvgl.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "race";

#define BATTERY_INTERVAL_MS  2000
#define TIMER_PERIOD_MS      20
#define INPUT_QUEUE_DEPTH    8

typedef enum {
    APP_SCREEN_TITLE = 0,
    APP_SCREEN_GAME,
    APP_SCREEN_OVER,
} app_screen_t;

typedef struct {
    bsp_btn_t btn;
    bsp_btn_ev_t ev;
} input_event_t;

typedef enum {
    TITLE_FOCUS_CAR = 0,
    TITLE_FOCUS_SPEED,
} title_focus_t;

// 难度档位 → 每步间隔(毫秒),间隔越大滚动越慢。
static uint32_t step_interval_ms(uint8_t speed) {
    switch (speed) {
        case RACE_SPEED_SLOW: return 170;
        case RACE_SPEED_FAST: return 90;
        default: return 125; // 中
    }
}

static app_screen_t s_screen = APP_SCREEN_TITLE;
static race_model_t s_model;
static uint8_t s_car_kind = RACE_CAR_SPORT;
static uint8_t s_speed = RACE_SPEED_MEDIUM;
static title_focus_t s_title_focus = TITLE_FOCUS_CAR;
static uint32_t s_best_m = 0;
static bool s_battery_ok = false;
static int s_last_soc = -1;

static race_title_view_t s_title_view;
static race_game_view_t s_game_view;
static race_over_view_t s_over_view;

static QueueHandle_t s_input_queue;
static lv_timer_t *s_timer;
static uint64_t s_last_step_ms;
static uint64_t s_last_battery_ms;
static uint64_t s_last_press_ms[3];
static bool s_press_seen[3];

static nvs_handle_t s_nvs;
static bool s_nvs_ready;

static uint64_t now_ms(void) {
    return (uint64_t)esp_timer_get_time() / 1000ULL;
}

// ---------------------------------------------------------------------------
// 成绩与车型持久化(NVS 不可用时静默降级为仅内存,不擦除 NVS)
// ---------------------------------------------------------------------------
static void storage_init(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_OK) {
        s_nvs_ready = true;
    } else {
        ESP_LOGW(TAG, "NVS 不可用,成绩与车型不持久化: %s", esp_err_to_name(err));
        s_nvs_ready = false;
        return;
    }
    if (nvs_open("race", NVS_READWRITE, &s_nvs) != ESP_OK) {
        s_nvs_ready = false;
    }
}

static const char *const BEST_KEYS[RACE_SPEED_COUNT] = { "best0", "best1", "best2" };

static uint32_t storage_load_best(uint8_t speed) {
    if (!s_nvs_ready) return 0;
    uint32_t value = 0;
    (void)nvs_get_u32(s_nvs, BEST_KEYS[speed % RACE_SPEED_COUNT], &value);
    return value;
}

static uint8_t storage_load_car(void) {
    if (!s_nvs_ready) return RACE_CAR_SPORT;
    uint8_t value = RACE_CAR_SPORT;
    (void)nvs_get_u8(s_nvs, "car", &value);
    return value < RACE_CAR_COUNT ? value : RACE_CAR_SPORT;
}

static uint8_t storage_load_speed(void) {
    if (!s_nvs_ready) return RACE_SPEED_MEDIUM;
    uint8_t value = RACE_SPEED_MEDIUM;
    (void)nvs_get_u8(s_nvs, "speed", &value);
    return value < RACE_SPEED_COUNT ? value : RACE_SPEED_MEDIUM;
}

static void storage_save_best(uint8_t speed, uint32_t value) {
    if (!s_nvs_ready) return;
    if (nvs_set_u32(s_nvs, BEST_KEYS[speed % RACE_SPEED_COUNT], value) == ESP_OK) {
        (void)nvs_commit(s_nvs);
    }
}

static void storage_save_car(uint8_t value) {
    if (!s_nvs_ready) return;
    if (nvs_set_u8(s_nvs, "car", value) == ESP_OK) {
        (void)nvs_commit(s_nvs);
    }
}

static void storage_save_speed(uint8_t value) {
    if (!s_nvs_ready) return;
    if (nvs_set_u8(s_nvs, "speed", value) == ESP_OK) {
        (void)nvs_commit(s_nvs);
    }
}

// ---------------------------------------------------------------------------
// 页面切换
// ---------------------------------------------------------------------------
static void delete_current_screen(void) {
    lv_obj_t *old = NULL;
    switch (s_screen) {
        case APP_SCREEN_TITLE: old = s_title_view.scr; break;
        case APP_SCREEN_GAME:  old = s_game_view.scr;  break;
        case APP_SCREEN_OVER:  old = s_over_view.scr;  break;
    }
    if (old) {
        lv_obj_delete(old);
    }
    s_title_view.scr = NULL;
    s_game_view.scr = NULL;
    s_over_view.scr = NULL;
}

static void load_title(void) {
    delete_current_screen();
    s_screen = APP_SCREEN_TITLE;
    s_title_focus = TITLE_FOCUS_CAR;
    s_best_m = storage_load_best(s_speed);
    race_title_build(&s_title_view, s_car_kind, s_speed, s_best_m);
    race_title_battery(&s_title_view, s_last_soc);
}

static void load_game(void) {
    delete_current_screen();
    s_screen = APP_SCREEN_GAME;
    race_model_init(&s_model, (uint32_t)esp_timer_get_time());
    s_last_step_ms = now_ms();
    for (int i = 0; i < 3; i++) {
        s_press_seen[i] = false;
        s_last_press_ms[i] = 0;
    }
    race_game_build(&s_game_view, s_car_kind);
    race_game_score(&s_game_view, s_model.distance_m);
    race_game_battery(&s_game_view, s_last_soc);
    race_game_render(&s_game_view, &s_model, s_car_kind);
}

static void load_over(void) {
    bool new_record = s_model.distance_m > s_best_m;
    if (new_record) {
        s_best_m = s_model.distance_m;
        storage_save_best(s_speed, s_best_m);
    }
    delete_current_screen();
    s_screen = APP_SCREEN_OVER;
    race_over_build(&s_over_view, s_model.distance_m, s_best_m, new_record);
    race_over_battery(&s_over_view, s_last_soc);
}

// ---------------------------------------------------------------------------
// 输入处理(在 LVGL 定时器上下文执行)
// ---------------------------------------------------------------------------
// 移动采用 PRESS 即时响应;CLICK 与近期 PRESS 去重,保证一次按下只换一道。
static bool primary_key_event(bsp_btn_t btn, bsp_btn_ev_t ev, uint64_t now) {
    if ((unsigned)btn >= 3U) return false;
    if (ev == BSP_BTN_PRESS) {
        s_press_seen[btn] = true;
        s_last_press_ms[btn] = now;
        return true;
    }
    return ev == BSP_BTN_CLICK &&
           (!s_press_seen[btn] || now - s_last_press_ms[btn] > 1500U);
}

static void handle_title_input(bsp_btn_t btn, bsp_btn_ev_t ev) {
    if (ev == BSP_BTN_LONG && btn == BSP_BTN_OK) {
        storage_save_car(s_car_kind);
        storage_save_speed(s_speed);
        load_game();
        return;
    }
    if (ev != BSP_BTN_CLICK) return;

    if (btn == BSP_BTN_UP || btn == BSP_BTN_DOWN) {
        if (s_title_focus == TITLE_FOCUS_CAR) {
            s_car_kind = (uint8_t)(1 - s_car_kind); // 两款车型,上下均切换
        } else {
            // 难度三档循环:上=变慢,下=变快
            if (btn == BSP_BTN_UP) {
                s_speed = (uint8_t)((s_speed + RACE_SPEED_COUNT - 1) % RACE_SPEED_COUNT);
            } else {
                s_speed = (uint8_t)((s_speed + 1) % RACE_SPEED_COUNT);
            }
            s_best_m = storage_load_best(s_speed);
            race_title_best(&s_title_view, s_best_m);
        }
        race_title_set_selection(&s_title_view, s_car_kind, s_speed,
                                 s_title_focus == TITLE_FOCUS_SPEED);
    } else if (btn == BSP_BTN_OK) {
        s_title_focus = (s_title_focus == TITLE_FOCUS_CAR)
                      ? TITLE_FOCUS_SPEED : TITLE_FOCUS_CAR;
        race_title_set_selection(&s_title_view, s_car_kind, s_speed,
                                 s_title_focus == TITLE_FOCUS_SPEED);
    }
}

static void handle_game_input(bsp_btn_t btn, bsp_btn_ev_t ev) {
    uint64_t now = now_ms();

    if (ev == BSP_BTN_LONG && btn == BSP_BTN_OK) {
        load_title();
        return;
    }
    if (btn == BSP_BTN_OK && ev == BSP_BTN_CLICK) {
        if (race_model_toggle_pause(&s_model)) {
            if (s_model.state == RACE_STATE_PAUSED) {
                race_game_status(&s_game_view,
                    "\u6682\u505C\n\n\u6309\u786E\u5B9A\u7EE7\u7EED");
            } else {
                race_game_status(&s_game_view, NULL);
                s_last_step_ms = now; // 恢复后立即重新计时,避免瞬间跳步
            }
        }
        return;
    }

    if (!primary_key_event(btn, ev, now)) return;
    if (s_model.state != RACE_STATE_RUNNING) return;

    if (btn == BSP_BTN_UP) {
        if (race_model_move(&s_model, -1)) {
            if (s_model.state == RACE_STATE_GAME_OVER) {
                load_over();
            } else {
                race_game_render(&s_game_view, &s_model, s_car_kind);
            }
        }
    } else if (btn == BSP_BTN_DOWN) {
        if (race_model_move(&s_model, 1)) {
            if (s_model.state == RACE_STATE_GAME_OVER) {
                load_over();
            } else {
                race_game_render(&s_game_view, &s_model, s_car_kind);
            }
        }
    }
}

static void handle_over_input(bsp_btn_t btn, bsp_btn_ev_t ev) {
    if (ev == BSP_BTN_LONG && btn == BSP_BTN_OK) {
        load_title();
    } else if (ev == BSP_BTN_CLICK && btn == BSP_BTN_OK) {
        load_game();
    }
}

// ---------------------------------------------------------------------------
// 游戏循环(LVGL 定时器)
// ---------------------------------------------------------------------------
static void timer_cb(lv_timer_t *timer) {
    (void)timer;

    input_event_t input;
    while (s_input_queue && xQueueReceive(s_input_queue, &input, 0) == pdTRUE) {
        switch (s_screen) {
            case APP_SCREEN_TITLE: handle_title_input(input.btn, input.ev); break;
            case APP_SCREEN_GAME:  handle_game_input(input.btn, input.ev);  break;
            case APP_SCREEN_OVER:  handle_over_input(input.btn, input.ev);  break;
        }
    }

    uint64_t now = now_ms();
    if (now - s_last_battery_ms >= BATTERY_INTERVAL_MS) {
        s_last_battery_ms = now;
        if (s_battery_ok) {
            s_last_soc = bsp_battery_soc();
        }
        switch (s_screen) {
            case APP_SCREEN_TITLE: race_title_battery(&s_title_view, s_last_soc); break;
            case APP_SCREEN_GAME:  race_game_battery(&s_game_view, s_last_soc);  break;
            case APP_SCREEN_OVER:  race_over_battery(&s_over_view, s_last_soc);  break;
        }
    }

    if (s_screen == APP_SCREEN_GAME && s_model.state == RACE_STATE_RUNNING) {
        if (now - s_last_step_ms >= step_interval_ms(s_speed)) {
            s_last_step_ms = now;
            race_event_t event = race_model_step(&s_model);
            if (event == RACE_EVENT_GAME_OVER) {
                load_over();
            } else {
                race_game_render(&s_game_view, &s_model, s_car_kind);
                race_game_score(&s_game_view, s_model.distance_m);
            }
        }
    }
}

// button 回调运行在 esp_timer 任务里,只入队,不阻塞、不碰 LVGL。
static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    if (!s_input_queue) return;
    const input_event_t input = { .btn = btn, .ev = ev };
    (void)xQueueSend(s_input_queue, &input, 0);
}

// ---------------------------------------------------------------------------
// 入口
// ---------------------------------------------------------------------------
void app_main(void) {
    ESP_LOGI(TAG, "极速躲避 启动");

    storage_init();
    s_car_kind = storage_load_car();
    s_speed = storage_load_speed();

    bsp_i2c_init();
    bsp_i2c_scan();

    if (bsp_display_init() != ESP_OK || !bsp_lvgl_init()) {
        ESP_LOGE(TAG, "显示/LVGL 初始化失败,无法启动游戏。"
                      "检查 SPI 接线(MOSI=%d SCLK=%d CS=%d DC=%d BL=%d)",
                 BSP_LCD_MOSI, BSP_LCD_SCLK, BSP_LCD_CS, BSP_LCD_DC, BSP_LCD_BL);
        return;
    }
    bsp_display_backlight(100);

    s_battery_ok = (bsp_battery_init() == ESP_OK);
    if (s_battery_ok) {
        s_last_soc = bsp_battery_soc();
    }

    if (bsp_lvgl_lock(1000)) {
        load_title();
        bsp_lvgl_unlock();
    }

    s_input_queue = xQueueCreate(INPUT_QUEUE_DEPTH, sizeof(input_event_t));
    if (!s_input_queue) {
        ESP_LOGE(TAG, "输入队列创建失败");
    } else if (bsp_button_init(on_key, NULL) != ESP_OK) {
        ESP_LOGW(TAG, "按键初始化失败,游戏无法操作");
    }

    s_last_step_ms = now_ms();
    s_last_battery_ms = now_ms();
    s_timer = lv_timer_create(timer_cb, TIMER_PERIOD_MS, NULL);

    ESP_LOGI(TAG, "就绪:电池=%d 车型=%u 难度=%u 最佳=%lu 米",
             s_battery_ok, (unsigned)s_car_kind, (unsigned)s_speed,
             (unsigned long)s_best_m);
}
