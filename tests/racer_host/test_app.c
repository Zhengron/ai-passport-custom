#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "lvgl.h"
#include "stubs/host_stubs.h"
static bool queue_fail,display_fail,lock_fail,timer_fail,task_fail,battery_fail;
static int64_t now_us;
static unsigned qhead,qtail;
static int q[32];
static jmp_buf battery_park;
static lv_display_t *display;
static uint16_t frame_pixels[240*320], draw_pixels[240*320];
static lv_timer_t *test_timer(lv_timer_cb_t cb,uint32_t period,void *user);
#define lv_timer_create test_timer
#include "../../main/racer_app.c"
#undef lv_timer_create
unsigned test_logs;
static lv_timer_t *test_timer(lv_timer_cb_t cb,uint32_t period,void *user) {
    return timer_fail ? NULL : lv_timer_create(cb,period,user);
}
esp_err_t bsp_display_init(void) { return ESP_OK; }
lv_display_t *bsp_lvgl_init(void) { return display_fail ? NULL : display; }
bool bsp_lvgl_lock(int timeout) { (void)timeout;return !lock_fail; }
void bsp_lvgl_unlock(void) {}
esp_err_t bsp_button_init(bsp_btn_cb_t cb,void *user) { assert(cb==on_key && !user);return ESP_OK; }
esp_err_t bsp_battery_init(void) { return battery_fail ? -1 : ESP_OK; }
int bsp_battery_soc(void) { return 75; }
QueueHandle_t xQueueCreate(unsigned depth,unsigned size) { assert(depth==8 && size==sizeof(racer_input_t));return queue_fail ? NULL : &q; }
int xQueueSend(QueueHandle_t h,const void *key,unsigned wait) { assert(h && !wait);q[qtail++%32]=*(const racer_input_t *)key;return pdTRUE; }
int xQueueReceive(QueueHandle_t h,void *key,unsigned wait) { assert(h && !wait);if(qhead==qtail)return 0;*(racer_input_t *)key=q[qhead++%32];return pdTRUE; }
int xTaskCreate(void (*task)(void *),const char *name,unsigned stack,void *arg,unsigned priority,TaskHandle_t *handle) {
    assert(task==poll_battery && name && stack==3072 && !arg && priority==2 && !handle);return task_fail ? 0 : pdPASS;
}
void vTaskDelete(TaskHandle_t handle) { assert(!handle); }
void vTaskDelay(unsigned delay) { assert(delay==5000);longjmp(battery_park,1); }
int64_t esp_timer_get_time(void) { return now_us; }
uint32_t esp_random(void) { return 42; }
static void flush(lv_display_t *d,const lv_area_t *a,uint8_t *px) {
    const uint16_t *in=(const uint16_t *)px;
    for(int y=a->y1;y<=a->y2;y++) for(int x=a->x1;x<=a->x2;x++) frame_pixels[y*240+x]=*in++;
    lv_display_flush_ready(d);
}
static void snapshot(const char *path) {
    lv_refr_now(display);
    FILE *f=fopen(path,"wb");assert(f);
    fprintf(f,"P6\n240 320\n255\n");
    for(unsigned i=0;i<240*320;i++) {
        uint16_t p=frame_pixels[i];unsigned char rgb[3]={(p>>11)*255/31,((p>>5)&63)*255/63,(p&31)*255/31};fwrite(rgb,1,3,f);
    } fclose(f);
}
int main(void) {
    lv_init();display=lv_display_create(240,320);assert(display);
    lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display,draw_pixels,NULL,sizeof draw_pixels,LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display,flush);
    queue_fail=true;app_main();queue_fail=false;
    display_fail=true;app_main();display_fail=false;
    lock_fail=true;app_main();lock_fail=false;
    timer_fail=true;app_main();timer_fail=false;
    task_fail=true;app_main();task_fail=false;
    app_main();assert(scene && game.phase==RACER_SELECT);
    /* Decode every required UTF-8 codepoint using the real LVGL font callbacks. */
    FILE *inventory=fopen("assets/fonts/racer/glyphs.txt","rb");assert(inventory);
    char text[2048]={0};fread(text,1,sizeof text-1,inventory);fclose(inventory);
    unsigned n=0;
    for(const unsigned char *s=(unsigned char *)text;*s;) {
        uint32_t cp=*s++;
        if(cp>=0xe0) {cp=((cp&15)<<12)|((s[0]&63)<<6)|(s[1]&63);s+=2;}
        else if(cp>=0xc0) {cp=((cp&31)<<6)|(s[0]&63);s++;}
        lv_font_glyph_dsc_t glyph={0};assert(lv_font_get_glyph_dsc(&racer_font_16,&glyph,cp,0) && !glyph.is_placeholder);n++;
    }
    lv_font_glyph_dsc_t missing={0};assert(!lv_font_get_glyph_dsc(&racer_font_16,&missing,0x10ffff,0) || missing.is_placeholder);
    assert(lv_obj_get_style_text_font(title,0)==&racer_font_16);
    snapshot("build/host/select.ppm");
    on_key(BSP_BTN_DOWN,BSP_BTN_PRESS,NULL);now_us+=20000;frame(NULL);assert(game.car==1);
    snapshot("build/host/select-offroad.ppm");
    on_key(BSP_BTN_OK,BSP_BTN_PRESS,NULL);now_us+=20000;frame(NULL);assert(game.phase==RACER_RUNNING);
    on_key(BSP_BTN_UP,BSP_BTN_CLICK,NULL);on_key(BSP_BTN_DOWN,BSP_BTN_RELEASE,NULL);
    on_key(BSP_BTN_UP,BSP_BTN_LONG,NULL);on_key(BSP_BTN_UP,BSP_BTN_DOUBLE,NULL);
    on_key(BSP_BTN_UP,BSP_BTN_PRESS,NULL);now_us+=20000;frame(NULL);assert(game.lane==0);
    /* Regression: a queued steering press must be applied before collision. */
    game.obstacles[0]=(racer_obstacle_t){95000,0,0,true};
    on_key(BSP_BTN_DOWN,BSP_BTN_PRESS,NULL);now_us+=20000;frame(NULL);assert(game.lane==1);
    assert(game.phase==RACER_RUNNING);
    for(int i=0;i<3;i++) game.obstacles[i]=(racer_obstacle_t){i*28000+18000,i,i,true};
    game.distance_mm=235000;game.best_mm=235000;game.avoided=18;
    atomic_store(&battery_soc,75);refresh();snapshot("build/host/driving.ppm");
    on_key(BSP_BTN_OK,BSP_BTN_PRESS,NULL);now_us+=20000;frame(NULL);assert(game.phase==RACER_PAUSED);
    uint32_t distance=game.distance_mm;now_us+=30000000;frame(NULL);assert(game.distance_mm==distance);
    snapshot("build/host/paused.ppm");
    on_key(BSP_BTN_OK,BSP_BTN_PRESS,NULL);frame(NULL);assert(game.phase==RACER_RUNNING && game.distance_mm==distance);
    game.obstacles[0]=(racer_obstacle_t){119000,1,0,true};now_us+=20000;frame(NULL);assert(game.phase==RACER_CRASHED);
    snapshot("build/host/crashed.ppm");
    game.distance_mm=UINT32_MAX;game.best_mm=UINT32_MAX;refresh();snapshot("build/host/long-result.ppm");
    on_key(BSP_BTN_OK,BSP_BTN_PRESS,NULL);frame(NULL);assert(game.phase==RACER_RUNNING);
    on_key(BSP_BTN_OK,BSP_BTN_LONG,NULL);frame(NULL);assert(game.phase==RACER_SELECT);
    for(int i=0;i<9;i++) { on_key(BSP_BTN_UP,BSP_BTN_PRESS,NULL); }
    frame(NULL);assert(qtail-qhead==1);frame(NULL);
    battery_fail=true;poll_battery(NULL);battery_fail=false;
    if(!setjmp(battery_park)) { poll_battery(NULL); }
    assert(atomic_load(&battery_soc)==75);
    printf("Actual LVGL UI/font/input/battery: PASS (%u glyphs, negative case, five screens)\n",n);
    return 0;
}
