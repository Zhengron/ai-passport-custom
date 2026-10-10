/* Application-owned screens; the hardware test menu is not linked. */
#include "bsp_display.h"
#include "bsp_button.h"
#include "bsp_battery.h"
#include "bsp_pins.h"
#include "racer.h"
#include "lvgl.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdio.h>
LV_FONT_DECLARE(racer_font_16);
static racer_t game;
static uint16_t pixels[RACER_W * RACER_H];
static lv_image_dsc_t image;
static lv_obj_t *scene, *hud, *battery, *panel, *title, *details, *footer, *choices;
static QueueHandle_t inputs;
static atomic_int battery_soc = -1;
static int64_t last_us;
static const char *TAG = "pixel-highway";
static lv_obj_t *label(lv_obj_t *parent, int x, int y, int width, uint32_t color) {
    lv_obj_t *o = lv_label_create(parent);
    lv_obj_set_pos(o,x,y); lv_obj_set_width(o,width);
    lv_obj_set_style_text_font(o,&racer_font_16,0);
    lv_obj_set_style_text_color(o,lv_color_hex(color),0);
    lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);
    return o;
}
static lv_obj_t *bar(lv_obj_t *screen,int y,int height) {
    lv_obj_t *o=lv_obj_create(screen);
    lv_obj_set_pos(o,0,y); lv_obj_set_size(o,BSP_LCD_W,height);
    lv_obj_set_style_bg_color(o,lv_color_hex(0x15252c),0);
    lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(o,0,0); lv_obj_set_style_radius(o,0,0);
    lv_obj_set_style_pad_all(o,0,0); lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);
    return o;
}
static void refresh(void) {
    racer_render(&game,pixels); lv_obj_invalidate(scene);
    lv_label_set_text_fmt(hud,"%lu 米  /  %lu 分",(unsigned long)(game.distance_mm/1000),(unsigned long)game.avoided);
    int soc = atomic_load(&battery_soc);
    if (soc < 0) lv_label_set_text(battery,"--%");
    else lv_label_set_text_fmt(battery,"%d%%",soc);
    if (game.phase==RACER_SELECT) lv_obj_remove_flag(choices,LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(choices,LV_OBJ_FLAG_HIDDEN);
    if (game.phase == RACER_RUNNING) {
        lv_obj_add_flag(panel,LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(footer,"上键左移 下键右移 OK暂停");
    } else {
        lv_obj_remove_flag(panel,LV_OBJ_FLAG_HIDDEN);
        char text[180];
        if (game.phase == RACER_SELECT) {
            lv_obj_set_pos(panel,20,54); lv_obj_set_size(panel,200,84);
            lv_label_set_text(title,"像素公路");
            snprintf(text,sizeof(text),"%s\n上/下键选车 OK出发",game.car ? "越野车 / 硬派探索" : "跑车 / 极速巡航");
            lv_label_set_text(footer,"三条跑道 躲避障碍 挑战距离");
            lv_label_set_text_fmt(hud,"最佳 %lu 米",(unsigned long)(game.best_mm/1000));
        } else {
            lv_obj_set_pos(panel,20,76); lv_obj_set_size(panel,200,136);
            lv_label_set_text(title,game.phase == RACER_PAUSED ? "已暂停" : "碰撞！挑战结束");
            snprintf(text,sizeof(text),"距离 %lu 米\n躲避 %lu 分\n最佳 %lu 米",(unsigned long)(game.distance_mm/1000),(unsigned long)game.avoided,(unsigned long)(game.best_mm/1000));
            lv_label_set_text(footer,game.phase == RACER_PAUSED ? "OK继续 长按OK选车" : "OK再来 长按OK选车");
        }
        lv_label_set_text(details,text);
    }
}
static void frame(lv_timer_t *timer) {
    (void)timer;
    int64_t now=esp_timer_get_time();
    uint32_t elapsed=(uint32_t)((now-last_us)/1000); last_us=now;
    racer_phase_t previous=game.phase;
    racer_input_t key;
    for (unsigned i=0;i<8 && xQueueReceive(inputs,&key,0)==pdTRUE;++i) racer_input(&game,key);
    /* Apply queued steering before collision; resume/retry never adds old time. */
    if (game.phase!=previous) elapsed=0;
    racer_tick(&game,elapsed);
    refresh();
}
static void on_key(bsp_btn_t btn, bsp_btn_ev_t event, void *user) {
    (void)user;
    racer_input_t key;
    if (event==BSP_BTN_LONG && btn==BSP_BTN_OK) key=RACER_BACK;
    else if (event==BSP_BTN_PRESS) key=btn==BSP_BTN_UP ? RACER_LEFT : btn==BSP_BTN_DOWN ? RACER_RIGHT : RACER_OK;
    else return;
    (void)xQueueSend(inputs,&key,0);
}
static void poll_battery(void *arg) {
    (void)arg;
    if (bsp_battery_init()!=ESP_OK) { vTaskDelete(NULL); return; }
    for (;;) { atomic_store(&battery_soc,bsp_battery_soc()); vTaskDelay(pdMS_TO_TICKS(5000)); }
}
void app_main(void) {
    inputs=xQueueCreate(8,sizeof(racer_input_t));
    if (!inputs) { ESP_LOGE(TAG,"Input queue allocation failed"); return; }
    ESP_ERROR_CHECK(bsp_display_init());
    if (!bsp_lvgl_init()) { ESP_LOGE(TAG,"LVGL initialization failed"); return; }
    racer_init(&game,esp_random());
    if (!bsp_lvgl_lock(1000)) { ESP_LOGE(TAG,"LVGL lock timed out"); return; }
    lv_obj_t *screen=lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen,lv_color_hex(0x15252c),0);
    lv_obj_set_style_pad_all(screen,0,0); lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    image.header.magic=LV_IMAGE_HEADER_MAGIC; image.header.cf=LV_COLOR_FORMAT_RGB565;
    image.header.w=RACER_W; image.header.h=RACER_H; image.header.stride=RACER_W*2;
    image.data_size=sizeof(pixels); image.data=(const uint8_t *)pixels;
    scene=lv_image_create(screen); lv_image_set_src(scene,&image);
    lv_image_set_pivot(scene,0,0); lv_image_set_scale(scene,512); lv_image_set_antialias(scene,false);
    lv_obj_t *status=bar(screen,0,62);
    hud=label(status,18,34,204,0xffffff); battery=label(status,BSP_LCD_W-64,12,42,0xa1eac9);
    choices=label(screen,18,226,204,0xffffff); lv_label_set_text(choices,"跑车       越野车");
    panel=lv_obj_create(screen);
    lv_obj_set_style_bg_color(panel,lv_color_hex(0x15252c),0); lv_obj_set_style_bg_opa(panel,LV_OPA_90,0);
    lv_obj_set_style_border_color(panel,lv_color_hex(0x89e8bb),0); lv_obj_set_style_border_width(panel,2,0);
    lv_obj_set_style_radius(panel,4,0); lv_obj_set_style_pad_all(panel,0,0); lv_obj_remove_flag(panel,LV_OBJ_FLAG_SCROLLABLE);
    title=label(panel,4,10,188,0x95efc3); details=label(panel,4,36,188,0xffffff);
    lv_obj_set_style_text_line_space(details,7,0);
    footer=label(bar(screen,BSP_LCD_H-34,34),18,4,204,0xffe3a0);
    last_us=esp_timer_get_time(); refresh(); lv_screen_load(screen);
    lv_timer_t *timer=lv_timer_create(frame,20,NULL); bsp_lvgl_unlock();
    if (!timer) { ESP_LOGE(TAG,"Frame timer allocation failed"); return; }
    /* One lifetime screen and timer: no page deletion or dangling callbacks. */
    ESP_ERROR_CHECK(bsp_button_init(on_key,NULL));
    if (xTaskCreate(poll_battery,"racer-battery",3072,NULL,2,NULL)!=pdPASS) ESP_LOGW(TAG,"Battery task unavailable");
}
