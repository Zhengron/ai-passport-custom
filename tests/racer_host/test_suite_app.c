#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <setjmp.h>
#include "lvgl.h"
#include "stubs/host_stubs.h"
#include "../../main/suite.h"
#include "../../main/network_app.h"
static bool display_fail,lock_fail,timer_fail,task_fail,battery_fail;
static unsigned backlight_percent,backlight_calls;
static int nvs_init_error,nvs_open_error,nvs_get_error=1,nvs_set_error,nvs_commit_error;
static bool nvs_bad_size,audio_init_fail,audio_format_fail,audio_write_fail,audio_sleep_fail;
static bool audio_wake_fail,codec_sleeping;
static int64_t now_us;
static unsigned queue_calls,queue_fail_at,storage_writes,audio_writes;
static suite_saved_t profile;
static jmp_buf worker_park;
static bool worker_mode;
static unsigned worker_calls;
static unsigned adc_reads;
static net_snapshot_t fake_net;
static net_quote_t fake_quote;
static net_card_t fake_card;
static bool fake_quote_available,fake_card_available;
static unsigned net_commands;
static lv_display_t *display;
static uint16_t frame_pixels[240*320],draw_pixels[240*40];
typedef struct {unsigned size,depth,head,tail;unsigned char data[16][sizeof(suite_saved_t)];} queue_t;
static queue_t queues[64];
static lv_timer_t *test_timer(lv_timer_cb_t,uint32_t,void *);
#define lv_timer_create test_timer
#include "../../main/suite_app.c"
#undef lv_timer_create
unsigned test_logs;
void network_start(void){}
void network_command(net_command_t command){assert(command>=NET_REFRESH_WEATHER && command<=NET_CITY_PREV);net_commands++;}
void network_snapshot(net_snapshot_t *out){*out=fake_net;}
bool network_quote(unsigned index,net_quote_t *out){(void)index;if(fake_quote_available)*out=fake_quote;return fake_quote_available;}
bool network_card(unsigned index,net_card_t *out){(void)index;if(fake_card_available)*out=fake_card;return fake_card_available;}
static lv_timer_t *test_timer(lv_timer_cb_t cb,uint32_t period,void *arg){return timer_fail ? NULL : lv_timer_create(cb,period,arg);}
esp_err_t bsp_display_init(void){backlight_percent=0;return ESP_OK;}
void bsp_display_backlight(uint8_t percent){assert(screen && lv_screen_active()==screen && !timer_fail);backlight_percent=percent;backlight_calls++;}
lv_display_t *bsp_lvgl_init(void){return display_fail ? NULL : display;}
bool bsp_lvgl_lock(int timeout){assert(timeout==1000);return !lock_fail;}
void bsp_lvgl_unlock(void){}
esp_err_t bsp_button_init(bsp_btn_cb_t callback,void *arg){assert(callback==on_button && !arg);return ESP_OK;}
int bsp_button_read_mv(void){adc_reads++;return 3300;}
esp_err_t bsp_battery_init(void){return battery_fail ? -1 : ESP_OK;}
int bsp_battery_soc(void){return 76;}
QueueHandle_t xQueueCreate(unsigned depth,unsigned size){
    unsigned i=++queue_calls;assert(i<64 && depth<=16 && size<=sizeof(suite_saved_t));
    if(i==queue_fail_at)return NULL;
    queues[i]=(queue_t){.size=size,.depth=depth};return &queues[i];
}
int xQueueSend(QueueHandle_t handle,const void *item,unsigned wait){queue_t *q=handle;assert(q && !wait);if(q->tail-q->head==q->depth)return 0;memcpy(q->data[q->tail++%q->depth],item,q->size);return pdTRUE;}
int xQueueOverwrite(QueueHandle_t handle,const void *item){queue_t *q=handle;assert(q && q->depth==1);q->head=0;q->tail=1;memcpy(q->data[0],item,q->size);return pdTRUE;}
int xQueueReceive(QueueHandle_t handle,void *item,unsigned wait){
    queue_t *q=handle;assert(q);
    if(wait){assert(worker_mode && wait==100);if(++worker_calls>1)longjmp(worker_park,1);}
    if(q->head==q->tail)return 0;
    memcpy(item,q->data[q->head++%q->depth],q->size);return pdTRUE;
}
int xTaskCreate(void (*task)(void *),const char *name,unsigned stack,void *arg,unsigned priority,TaskHandle_t *handle){assert(task==services && name && stack==4096 && !arg && priority==2 && !handle);return task_fail ? 0 : pdPASS;}
void vTaskDelete(TaskHandle_t handle){(void)handle;}
void vTaskDelay(unsigned ticks){(void)ticks;}
int64_t esp_timer_get_time(void){return now_us;}
uint32_t esp_random(void){return 42;}
esp_err_t nvs_flash_init(void){return nvs_init_error;}
esp_err_t nvs_open(const char *name,int mode,nvs_handle_t *h){assert(!strcmp(name,"pocket_suite") && mode==NVS_READWRITE);*h=1;return nvs_open_error;}
esp_err_t nvs_get_blob(nvs_handle_t h,const char *key,void *out,size_t *size){assert(h==1 && !strcmp(key,"profile") && *size==sizeof(profile));memcpy(out,&profile,sizeof(profile));if(nvs_bad_size)(*size)--;return nvs_get_error;}
esp_err_t nvs_set_blob(nvs_handle_t h,const char *key,const void *in,size_t size){assert(h==1 && !strcmp(key,"profile") && size==sizeof(profile));storage_writes++;memcpy(&profile,in,size);return nvs_set_error;}
esp_err_t nvs_commit(nvs_handle_t h){assert(h==1);return nvs_commit_error;}
esp_err_t bsp_audio_init(void){return audio_init_fail ? -1 : ESP_OK;}
esp_err_t bsp_audio_wake(void){if(audio_wake_fail)return -1;codec_sleeping=false;return ESP_OK;}
esp_err_t bsp_audio_set_format(uint32_t rate,uint8_t bits,uint8_t channels){assert(!codec_sleeping && rate==16000 && bits==16 && channels==1);return audio_format_fail ? -1 : ESP_OK;}
void bsp_audio_set_volume(uint8_t volume){assert(volume==35);}
esp_err_t bsp_audio_write(const void *data,size_t bytes){assert(data && bytes==1280);audio_writes++;return audio_write_fail ? -1 : ESP_OK;}
esp_err_t bsp_audio_sleep(void){codec_sleeping=true;return audio_sleep_fail ? -1 : ESP_OK;}
static void flush(lv_display_t *d,const lv_area_t *area,uint8_t *pixels){
    uint16_t *in=(uint16_t *)pixels;for(int y=area->y1;y<=area->y2;y++)for(int x=area->x1;x<=area->x2;x++)frame_pixels[y*240+x]=*in++;
    lv_display_flush_ready(d);
}
static void snapshot(const char *name){
    refresh_ui();lv_refr_now(display);char path[128];snprintf(path,sizeof path,"build/host/suite-%s.ppm",name);
    FILE *f=fopen(path,"wb");assert(f);fprintf(f,"P6\n240 320\n255\n");
    for(unsigned i=0;i<240*320;i++){uint16_t p=frame_pixels[i];unsigned char rgb[3]={(p>>11)*255/31,((p>>5)&63)*255/63,(p&31)*255/31};fwrite(rgb,1,3,f);}fclose(f);
}
static void press(bsp_btn_t button,bsp_btn_ev_t event){on_button(button,event,NULL);now_us+=20000;frame(NULL);}
static void worker_once(bool pending_save){
    if(pending_save){suite_saved_t saved;suite_save(&state,&saved);xQueueOverwrite(save_queue,&saved);}
    worker_mode=true;worker_calls=0;if(!setjmp(worker_park))services(NULL);worker_mode=false;
}
static void assert_labels_fit(void){
    lv_obj_update_layout(screen);
    for(unsigned i=0;i<20;i++)if(visible[i]){
        assert(lv_obj_get_x(text[i])>=0 && lv_obj_get_x(text[i])+lv_obj_get_width(text[i])<=240);
        assert(lv_obj_get_y(text[i])+lv_obj_get_height(text[i])<=286);
    }
}
int main(void){
    lv_init();display=lv_display_create(240,320);assert(display);lv_display_set_color_format(display,LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display,draw_pixels,NULL,sizeof draw_pixels,LV_DISPLAY_RENDER_MODE_PARTIAL);lv_display_set_flush_cb(display,flush);
#ifndef SUITE_POOL_TEST
    nvs_init_error=1;queue_fail_at=1;app_main();nvs_init_error=0;
    nvs_open_error=1;queue_fail_at=queue_calls+2;app_main();nvs_open_error=0;queue_fail_at=0;
    display_fail=true;app_main();assert(!backlight_percent && !backlight_calls);display_fail=false;
    lock_fail=true;app_main();assert(!backlight_percent && !backlight_calls);lock_fail=false;
    timer_fail=true;app_main();assert(!backlight_percent && !backlight_calls);timer_fail=false;
    task_fail=true;app_main();assert(backlight_percent==100);task_fail=false;
    nvs_get_error=0;nvs_bad_size=true;app_main();nvs_bad_size=false;
#endif
    nvs_get_error=0;
    suite_t initial;suite_init(&initial,99);initial.slots.coins=321;initial.theme=2;suite_save(&initial,&profile);
    app_main();assert(state.slots.coins==321 && state.theme==2 && storage_ready);
    assert(backlight_percent==100 && backlight_calls>0);
    worker_once(false);assert(adc_reads==1);
    now_us=diagnostic_until;worker_once(false);assert(adc_reads==1);now_us=0;
    nvs_get_error=1;
    FILE *inventory=fopen("assets/fonts/racer/glyphs.txt","rb");assert(inventory);static char chars[131072]={0};fread(chars,1,sizeof chars-1,inventory);fclose(inventory);
    unsigned glyphs=0;for(const unsigned char *p=(unsigned char *)chars;*p;){uint32_t c=*p++;if(c>=0xe0){c=((c&15)<<12)|((p[0]&63)<<6)|(p[1]&63);p+=2;}else if(c>=0xc0){c=((c&31)<<6)|(p[0]&63);p++;}lv_font_glyph_dsc_t d={0};assert(lv_font_get_glyph_dsc(&racer_font_16,&d,c,0) && !d.is_placeholder);glyphs++;}
    lv_font_glyph_dsc_t missing={0};assert(!lv_font_get_glyph_dsc(&racer_font_16,&missing,0x10ffff,0) || missing.is_placeholder);
    assert(lv_obj_get_style_text_font(header,0)==&racer_font_16);
    for(int theme=0;theme<4;theme++){state.theme=theme;char name[24];snprintf(name,sizeof name,"home-%d",theme);snapshot(name);assert_labels_fit();}
    press(BSP_BTN_OK,BSP_BTN_DOUBLE);assert(state.page==SUITE_CLOCK);snapshot("clock");assert_labels_fit();
    for(int field=0;field<5;field++){press(BSP_BTN_OK,BSP_BTN_CLICK);}
    assert(state.clock.calibrated);snapshot("home-clock");
    press(BSP_BTN_UP,BSP_BTN_CLICK);press(BSP_BTN_DOWN,BSP_BTN_RELEASE);press(BSP_BTN_UP,BSP_BTN_LONG);press(BSP_BTN_OK,BSP_BTN_PRESS);
    press(BSP_BTN_OK,BSP_BTN_CLICK);assert(state.page==SUITE_MENU);snapshot("menu");assert_labels_fit();
    atomic_store(&battery_level,76);
    for(int page=SUITE_RACER;page<=SUITE_POMO;page++){
        state.page=page;char name[24];snprintf(name,sizeof name,"app-%d",page);snapshot(name);assert_labels_fit();
        press(BSP_BTN_UP,BSP_BTN_PRESS);press(BSP_BTN_DOWN,BSP_BTN_PRESS);
        if(page==SUITE_GOMOKU)press(BSP_BTN_OK,BSP_BTN_DOUBLE);
        press(BSP_BTN_OK,BSP_BTN_CLICK);snapshot(name);assert_labels_fit();
        press(BSP_BTN_OK,BSP_BTN_LONG);assert(state.page==SUITE_MENU);
    }
    state.page=SUITE_RACER;state.racer.phase=RACER_PAUSED;snapshot("race-paused");
    state.racer.phase=RACER_CRASHED;snapshot("race-crashed");press(BSP_BTN_OK,BSP_BTN_DOUBLE);snapshot("race-select");
    state.page=SUITE_SLOTS;state.slots.spinning=false;state.slots.coins=0;snapshot("slots-empty");
    state.slots.coins=SUITE_COIN_CAP;state.slots.payout=200;snapshot("slots-result");assert_labels_fit();
    for(int winner=0;winner<=3;winner++){state.page=SUITE_GOMOKU;state.gomoku.winner=winner;state.gomoku.axis=winner%2;snapshot("gomoku");}
    state.page=SUITE_2048;state.tiles.score=UINT32_MAX;state.tiles.over=true;snapshot("tiles-over");assert_labels_fit();
    state.tiles.over=false;state.tiles.won=true;state.tiles.cells[0]=0x40000000u;snapshot("tiles-won");assert_labels_fit();
    state.page=SUITE_DICE;state.dice.rolling=false;state.dice.count=3;snapshot("dice-result");
    state.page=SUITE_FLASH;state.flash.flipped=false;snapshot("flash-front");state.flash.flipped=true;state.flash.reviews=UINT32_MAX;
    for(int i=0;i<SUITE_CARDS;i++){state.flash.index=i;refresh_ui();assert_labels_fit();}snapshot("flash-back");
    state.page=SUITE_POMO;state.pomo.running=false;state.pomo.rest=true;state.pomo.remaining=300000;atomic_store(&audio_failed,true);snapshot("pomo-rest");assert_labels_fit();atomic_store(&audio_failed,false);
    now_us+=30000000;press(BSP_BTN_OK,BSP_BTN_CLICK);assert(state.pomo.running && state.pomo.remaining==300000);
    press(BSP_BTN_OK,BSP_BTN_CLICK);assert(!state.pomo.running);
    state.page=SUITE_HOME;state.pomo.running=true;state.pomo.rest=false;state.pomo.remaining=10;now_us+=20000;frame(NULL);assert(atomic_load(&alarm_pending));snapshot("alarm");
    state.page=SUITE_MENU;refresh_ui();state.pomo.rest=false;refresh_ui();now_us+=5000000;frame(NULL);state.pomo.running=false;
    state.page=SUITE_HOME;refresh_ui();state.page=SUITE_CLOCK;refresh_ui();press(BSP_BTN_OK,BSP_BTN_LONG);assert(state.page==SUITE_HOME);
    state.page=SUITE_MENU;state.selected=7;snapshot("network-menu");assert_labels_fit();state.selected=11;refresh_ui();
    for(int page=SUITE_WEATHER;page<=SUITE_NETWORK;page++){
        state.page=page;snapshot("net-empty");assert_labels_fit();
        press(BSP_BTN_UP,BSP_BTN_PRESS);press(BSP_BTN_DOWN,BSP_BTN_PRESS);press(BSP_BTN_OK,BSP_BTN_CLICK);press(BSP_BTN_OK,BSP_BTN_DOUBLE);
    }
    fake_net.connected=true;fake_net.synced=true;fake_net.epoch=1792022400;fake_net.quote_count=2;fake_net.pack_count=2;
    fake_net.setup_code=123456;
    snprintf(fake_net.city,sizeof fake_net.city,"北京");snprintf(fake_net.ip,sizeof fake_net.ip,"192.168.100.100");snprintf(fake_net.status,sizeof fake_net.status,"手机设置 配对码 123456");
    fake_net.weather=(net_weather_t){.valid=true,.temperature10=-123,.code=95,.low10={-99,10,12},.high10={42,88,123},.rain={100,50,0},.date={"2026-10-15","2026-10-16","2026-10-17"}};
    fake_quote_available=fake_card_available=true;snprintf(fake_quote.text,sizeof fake_quote.text,"春风又绿江南岸明月何时照我还春风又绿江南岸明月何时照我还春风又绿江南岸明月何时照我还春风又绿江南岸明月何时照我还");snprintf(fake_quote.source,sizeof fake_quote.source,"诗词来源");
    snprintf(fake_card.word,sizeof fake_card.word,"forest");snprintf(fake_card.meaning,sizeof fake_card.meaning,"森林");snprintf(fake_card.example,sizeof fake_card.example,"A dense collection of trees covering a relatively large area.");
    for(int page=SUITE_WEATHER;page<=SUITE_NETWORK;page++){
        state.page=page;char label[32];snprintf(label,sizeof label,"network-%d",page);snapshot(label);assert_labels_fit();
        press(BSP_BTN_UP,BSP_BTN_PRESS);press(BSP_BTN_DOWN,BSP_BTN_PRESS);press(BSP_BTN_OK,BSP_BTN_CLICK);press(BSP_BTN_OK,BSP_BTN_DOUBLE);state.page=page;snapshot(label);assert_labels_fit();
    }
    state.page=SUITE_WORLD;for(int i=0;i<5;i++){press(BSP_BTN_DOWN,BSP_BTN_PRESS);refresh_ui();assert_labels_fit();}
    state.page=SUITE_PACK;
    snprintf(fake_card.phonetic,sizeof fake_card.phonetic,"/ˈfɒrɪst/");refresh_ui();assert(!strcmp(lv_label_get_text(text[4]),fake_card.phonetic));assert_labels_fit();
    fake_card.phonetic[0]=0;refresh_ui();assert(!strcmp(lv_label_get_text(text[4]),"/ˈfɒrɪst/"));
    snprintf(fake_card.word,sizeof fake_card.word,"unknown");refresh_ui();assert(!strcmp(lv_label_get_text(text[4]),"音标未提供"));
    state.page=SUITE_QUOTE;quote_page=UINT32_MAX;refresh_ui();assert(quote_page<3);
    snprintf(fake_quote.text,sizeof fake_quote.text,"床前明月光，疑是地上霜。举头望明月，低头思故乡。");snprintf(fake_quote.source,sizeof fake_quote.source,"静夜思");quote_page=0;snapshot("poetry-five");assert_labels_fit();
    assert(!strncmp(lv_label_get_text(text[0]),"床前明月光，\n疑是地上霜。",sizeof("床前明月光，\n疑是地上霜。")-1));
    snprintf(fake_quote.text,sizeof fake_quote.text,"春风又绿江南岸，明月何时照我还。");snprintf(fake_quote.source,sizeof fake_quote.source,"泊船瓜洲");quote_page=0;snapshot("poetry-seven");assert_labels_fit();
    snprintf(fake_quote.text,sizeof fake_quote.text,"大江东去，浪淘尽，千古风流人物。人间如梦，一尊还酹江月。");snprintf(fake_quote.source,sizeof fake_quote.source,"念奴娇·赤壁怀古");quote_page=0;snapshot("poetry-ci");assert_labels_fit();
    assert(!strncmp(lv_label_get_text(text[0]),"大江东去，\n浪淘尽，\n千古风流人物。",sizeof("大江东去，\n浪淘尽，\n千古风流人物。")-1));
    snprintf(fake_quote.text,sizeof fake_quote.text,"一二三四五六七八九十一二三四，五六七八九十一二三四五六七。末句。");
    for(quote_page=0;quote_page<3;){unsigned next=quote_page+1;refresh_ui();assert_labels_fit();quote_page=next;}
    state.page=SUITE_HOME;snapshot("home-online");assert_labels_fit();
    fake_net.connected=false;fake_net.provisioning=true;state.page=SUITE_NETWORK;snapshot("network-blufi");assert_labels_fit();
    assert(net_commands>0);
    char paged[512];assert(page_text("",0,paged)==1 && !paged[0]);assert(page_text("   A long English sentence should wrap at complete word boundaries.   ",0,paged)>=1);
    for(int i=0;i<18;i++){on_button(BSP_BTN_UP,BSP_BTN_PRESS,NULL);}
    now_us+=20000;frame(NULL);
    assert(atomic_load(&input_dropped)>0 && atomic_load(&input_received)>atomic_load(&input_applied) && atomic_load(&ui_frames)>0);
    now_us+=((int64_t)UINT32_MAX+1)*1000;frame(NULL);
    battery_fail=true;storage_ready=false;worker_once(true);battery_fail=false;storage_ready=true;
    worker_once(true);assert(atomic_load(&battery_level)==76 && storage_writes);
    nvs_set_error=1;worker_once(true);assert(atomic_load(&save_failed));state.page=SUITE_MENU;snapshot("save-failed");
    now_us+=5000000;frame(NULL);nvs_set_error=0;nvs_commit_error=1;worker_once(true);nvs_commit_error=0;worker_once(true);assert(!atomic_load(&save_failed));
    storage_ready=false;refresh_ui();storage_ready=true;worker_once(false);
    audio_init_fail=true;alarm_sound();assert(atomic_load(&audio_failed));audio_init_fail=false;
    audio_wake_fail=true;alarm_sound();assert(atomic_load(&audio_failed));audio_wake_fail=false;
    audio_format_fail=true;alarm_sound();audio_format_fail=false;audio_write_fail=true;alarm_sound();audio_write_fail=false;
    audio_sleep_fail=true;alarm_sound();audio_sleep_fail=false;alarm_sound();assert(!atomic_load(&audio_failed) && audio_writes>=6);
    atomic_store(&alarm_pending,true);worker_once(false);
#ifdef SUITE_POOL_TEST
    lv_mem_monitor_t monitor;lv_mem_monitor(&monitor);
    _Static_assert(LV_MEM_SIZE==32*1024,"Host pool must match firmware allocation");
    printf("Fixed LVGL pool: allocated 32768, usable %lu, free %lu, max used %lu\n",(unsigned long)monitor.total_size,(unsigned long)monitor.free_size,(unsigned long)monitor.max_used);
    assert(monitor.total_size>0 && monitor.total_size<=32*1024 && monitor.free_size>1024 && monitor.max_used<=monitor.total_size);
#endif
    printf("Suite actual LVGL: PASS (%u glyphs, all apps/themes, controls, background timer, NVS and audio faults)\n",glyphs);return 0;
}
