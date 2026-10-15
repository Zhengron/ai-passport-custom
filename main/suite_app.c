/* One lifetime LVGL screen and one dispatcher; individual apps own no tasks. */
#include "bsp_display.h"
#include "bsp_button.h"
#include "bsp_battery.h"
#include "bsp_audio.h"
#include "bsp_pins.h"
#include "suite.h"
#include "network_app.h"
#include "lvgl.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_random.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
LV_FONT_DECLARE(racer_font_16);
static const char *TAG="pocket-suite";
static const char *names[SUITE_MENU_COUNT]={"汽车躲避","水果机","五子棋","2048","摇骰子","随身闪卡","番茄时钟","像素天气","每日一言","联网闪卡","世界时钟","网络设置"};
static net_snapshot_t net;
static unsigned quote_index,quote_page,pack_index,world_index;
static unsigned pack_page;
static uint32_t pack_revision;
static const int world_offsets[]={480,0,540,330,-300};
static const char *world_names[]={"北京时间","协调世界时","东京时间","印度时间","纽约标准时"};
static void utc_time(time_t epoch,struct tm *out){
#ifdef _WIN32
    gmtime_s(out,&epoch);
#else
    gmtime_r(&epoch,out);
#endif
}
static suite_t state;
static uint16_t framebuffer[RACER_W*RACER_H];
static lv_image_dsc_t descriptor;
static lv_obj_t *screen,*scene,*header,*footer,*battery,*text[20];
static QueueHandle_t input_queue,save_queue;
static nvs_handle_t storage;
static bool storage_ready;
static atomic_int battery_level=-1;
static atomic_bool alarm_pending=false,audio_failed=false;
static atomic_bool save_failed=false;
static int64_t last_us;
static int64_t notice_until;
static suite_saved_t last_saved;
static bool visible[20];
static atomic_uint input_received,input_dropped,input_applied,ui_frames;
static int64_t diagnostic_until;

static lv_obj_t *make_label(lv_obj_t *parent,int x,int y,int width,const lv_font_t *font) {
    lv_obj_t *o=lv_label_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_width(o,width);
    lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,lv_color_hex(0xe9eee3),0);
    lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);return o;
}
static lv_obj_t *make_bar(int y,int height) {
    lv_obj_t *o=lv_obj_create(screen);lv_obj_set_pos(o,0,y);lv_obj_set_size(o,BSP_LCD_W,height);
    lv_obj_set_style_bg_color(o,lv_color_hex(0x121f2d),0);lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_border_width(o,0,0);lv_obj_set_style_radius(o,0,0);lv_obj_set_style_pad_all(o,0,0);
    lv_obj_remove_flag(o,LV_OBJ_FLAG_SCROLLABLE);return o;
}
static void set_text(lv_obj_t *o,const char *value) {
    if(strcmp(lv_label_get_text(o),value))lv_label_set_text(o,value);
}
static void show(unsigned i,int x,int y,int width,const char *value,bool large) {
    visible[i]=true;lv_obj_remove_flag(text[i],LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_pos(text[i],x,y);lv_obj_set_width(text[i],width);
    lv_obj_set_style_text_font(text[i],large ? &lv_font_montserrat_20 : &racer_font_16,0);
    lv_obj_set_style_text_color(text[i],lv_color_hex(0xe9eee3),0);set_text(text[i],value);
}
static void centered(unsigned i,int y,const char *value) {show(i,18,y,204,value,false);}
/* Four measured lines per page; prefer word boundaries, never split UTF-8. */
static unsigned page_text(const char *source,unsigned page,char out[512]){
    const unsigned char *p=(const unsigned char *)source;unsigned lines=0,written=0;
    while(*p){
        while(*p==' ')p++;
        if(!*p)break;
        const unsigned char *q=p,*space=NULL;unsigned width=0;
        while(*q){
            unsigned n=*q<128?1:(*q&0xe0)==0xc0?2:3;uint32_t code=*q;
            if(n==2)code=((q[0]&31)<<6)|(q[1]&63);
            if(n==3)code=((q[0]&15)<<12)|((q[1]&63)<<6)|(q[2]&63);
            lv_font_glyph_dsc_t glyph={0};lv_font_get_glyph_dsc(&racer_font_16,&glyph,code,0);
            if(width+glyph.adv_w>192 && q>p)break;
            if(*q==' ')space=q;
            width+=glyph.adv_w;q+=n;
        }
        const unsigned char *end=q;
        if(*q && space)end=space;
        if(lines/4==page){size_t bytes=(size_t)(end-p);if(written)out[written++]='\n';memcpy(out+written,p,bytes);written+=(unsigned)bytes;}
        lines++;p=end;
    }
    out[written]=0;return lines?(lines+3)/4:1;
}
static void network_key(suite_key_t key){
    if(state.page==SUITE_NETWORK){if(key==SUITE_OK)network_command(NET_START_SETUP);if(key==SUITE_DOUBLE)network_command(NET_CLEAR_WIFI);}
    if(state.page==SUITE_WEATHER){if(key==SUITE_OK)network_command(NET_REFRESH_WEATHER);if(key==SUITE_NEXT || key==SUITE_PREV)network_command(key==SUITE_NEXT?NET_CITY_NEXT:NET_CITY_PREV);}
    if(state.page==SUITE_QUOTE){if(key==SUITE_OK){network_command(NET_REFRESH_QUOTE);quote_index=quote_page=0;}if(key==SUITE_NEXT)quote_page++;if(key==SUITE_PREV){quote_index=(quote_index+1)%(net.quote_count?net.quote_count:1);quote_page=0;}}
    if(state.page==SUITE_PACK){if(key==SUITE_DOUBLE)network_command(NET_DOWNLOAD_PACK);
        if(key==SUITE_OK){net_card_t card;if(network_card(pack_index,&card)){char joined[320],content[512];snprintf(joined,sizeof joined,"%s / %s",card.meaning,card.example);pack_page=(pack_page+1)%(page_text(joined,0,content)+1);}}
        if(key==SUITE_NEXT || key==SUITE_PREV){unsigned count=net.pack_count?net.pack_count:1;pack_index=(pack_index+(key==SUITE_NEXT?1:count-1))%count;pack_page=0;}}
    if(state.page==SUITE_WORLD){if(key==SUITE_NEXT || key==SUITE_PREV)world_index=(world_index+(key==SUITE_NEXT?1:4))%5;if(key==SUITE_OK){network_command(NET_START_SETUP);state.page=SUITE_NETWORK;}}
}
static void refresh_ui(void) {
    network_snapshot(&net);
    state.weather_code=(uint8_t)net.weather.code;
    suite_render(&state,framebuffer);lv_obj_invalidate(scene);memset(visible,0,sizeof visible);
    char a[128],b[128];const char *title="口袋游乐场",*hint="上下换图 OK菜单";
    int soc=atomic_load(&battery_level);snprintf(a,sizeof a,soc<0 ? "--%%" : "%d%%",soc);set_text(battery,a);
    if(state.page==SUITE_HOME) {
        if(net.synced){time_t epoch=(time_t)(net.epoch+480*60);struct tm t;utc_time(epoch,&t);snprintf(a,sizeof a,"%02d:%02d",t.tm_hour,t.tm_min);snprintf(b,sizeof b,"%04d-%02d-%02d",t.tm_year+1900,t.tm_mon+1,t.tm_mday);}
        else if(state.clock.calibrated){snprintf(a,sizeof a,"%02u:%02u",state.clock.hour,state.clock.minute);
            snprintf(b,sizeof b,"%04u-%02u-%02u",state.clock.year,state.clock.month,state.clock.day);
        }else{snprintf(a,sizeof a,"--:--");snprintf(b,sizeof b,"双击OK设置日期时间");}
        show(0,18,60,204,a,true);centered(1,92,b);
        if(state.pomo.running){snprintf(a,sizeof a,"%s %02lu:%02lu",state.pomo.rest ? "休息" : "专注",(unsigned long)(state.pomo.remaining/60000),(unsigned long)(state.pomo.remaining/1000%60));centered(2,250,a);}
        else centered(2,250,"随身游乐 在线与离线");
    }else if(state.page==SUITE_MENU) {
        title="应用菜单";hint="上下选择 OK进入";
        char menu_hint[64];snprintf(menu_hint,sizeof menu_hint,"菜单 %u/2 长按OK首屏",state.selected/7+1);
        centered(0,40,!storage_ready ? "存储不可用 仅本次开机" : atomic_load(&save_failed) ? "保存失败 正在重试" : state.pomo.running ? "番茄计时在后台继续" : menu_hint);
        for(unsigned i=0;i<7 && i+(state.selected/7)*7<SUITE_MENU_COUNT;i++){unsigned index=i+(state.selected/7)*7;show(i+1,43,72+(int)i*28,174,names[index],false);
            lv_obj_set_style_text_color(text[i+1],lv_color_hex(index==state.selected ? 0x74eec2 : 0xb8c9d0),0);}
    }else if(state.page==SUITE_RACER) {
        title="像素公路";hint="上下转向 长按OK菜单";
        snprintf(a,sizeof a,"%lu 米 / %lu 分",(unsigned long)(state.racer.distance_mm/1000),(unsigned long)state.racer.avoided);centered(0,38,a);
        if(state.racer.phase==RACER_SELECT){centered(1,82,state.racer.car ? "越野车 / 硬派探索" : "跑车 / 极速巡航");
            centered(2,112,"上下选车 OK出发");centered(3,226,"跑车       越野车");}
        else if(state.racer.phase!=RACER_RUNNING){centered(1,94,state.racer.phase==RACER_PAUSED ? "已暂停" : "碰撞！挑战结束");
            snprintf(a,sizeof a,"最佳 %lu 米",(unsigned long)(state.racer.best_mm/1000));centered(2,126,a);centered(3,160,"OK继续或重试");centered(4,192,"双击OK重新选车");}
    }else if(state.page==SUITE_SLOTS) {
        title="水果机";hint="上下押注 OK转动";static const unsigned bets[3]={1,5,10};
        snprintf(a,sizeof a,"积分 %lu  押注 %u",(unsigned long)state.slots.coins,bets[state.slots.bet_index]);centered(0,38,a);
        if(state.slots.spinning)centered(1,216,"好运正在转动…");
        else{snprintf(a,sizeof a,"本次获得 %lu 积分",(unsigned long)state.slots.payout);centered(1,216,a);}
        centered(2,250,state.slots.coins<bets[state.slots.bet_index] ? "积分不足 双击OK补给" : "本地虚拟积分 无现金");
    }else if(state.page==SUITE_GOMOKU) {
        title="五子棋";hint="上下移动 双击OK切轴";
        const char *result=state.gomoku.winner==1 ? "你赢了！OK再来" : state.gomoku.winner==2 ? "电脑获胜 OK再来" : state.gomoku.winner==3 ? "平局 OK再来" : state.gomoku.axis ? "纵向选择 OK落子" : "横向选择 OK落子";
        centered(0,38,result);
    }else if(state.page==SUITE_2048) {
        title="2048";hint="上下选方向 OK移动";static const char *dirs[4]={"左","右","上","下"};
        snprintf(a,sizeof a,"分数 %lu  方向%s",(unsigned long)state.tiles.score,dirs[state.tiles.direction]);centered(0,38,a);
        for(unsigned i=0;i<16;i++)if(state.tiles.cells[i]){
            if(state.tiles.cells[i]>=65536){unsigned power=0;uint32_t value=state.tiles.cells[i];while(value>1){value>>=1;power++;}snprintf(a,sizeof a,"2^%u",power);}
            else snprintf(a,sizeof a,"%lu",(unsigned long)state.tiles.cells[i]);
            show(i+1,20+(int)(i%4)*50,89+(int)(i/4)*50,46,a,false);}
        if(state.tiles.over)hint="无法移动 双击OK重开";
        else if(state.tiles.won)title="2048 已达成";
    }else if(state.page==SUITE_DICE) {
        title="摇骰子";hint="上下数量 OK摇骰子";
        snprintf(a,sizeof a,"%u 颗骰子",state.dice.count);centered(0,38,a);
        unsigned sum=0;for(unsigned i=0;i<state.dice.count;i++)sum+=state.dice.faces[i];
        if(state.dice.rolling)centered(1,216,"正在摇动…");
        else {snprintf(a,sizeof a,"点数合计 %u",sum);centered(1,216,a);}
        centered(2,250,"一到三颗 公平随机");
    }else if(state.page==SUITE_FLASH) {
        title="随身闪卡";hint="上忘记 下记住 OK翻面";
        const flashcard_t *card=&suite_cards[state.flash.index];
        snprintf(a,sizeof a,"%u/%u 已复习 %lu",state.flash.index+1,SUITE_CARDS,(unsigned long)state.flash.reviews);centered(0,38,a);
        show(1,24,85,192,card->word,true);centered(4,117,card->phonetic);
        if(state.flash.flipped){centered(2,150,card->meaning);show(3,28,188,184,card->example,false);}
        else{centered(2,160,"回忆含义 OK查看答案");centered(3,204,"双击OK跳过此卡");}
    }else if(state.page==SUITE_POMO) {
        title="番茄时钟";hint="OK启停 双击OK重置";
        snprintf(a,sizeof a,"%s / %s",state.pomo.rest ? "休息" : "专注",state.pomo.running ? "进行中" : "已暂停");centered(0,38,a);
        uint32_t seconds=(state.pomo.remaining+999)/1000;snprintf(a,sizeof a,"%02lu:%02lu",(unsigned long)(seconds/60),(unsigned long)(seconds%60));show(1,18,132,204,a,true);
        snprintf(a,sizeof a,"已完成 %lu 次专注",(unsigned long)state.pomo.completed);centered(2,234,a);
        centered(3,258,atomic_load(&audio_failed) ? "声音不可用 屏幕提醒" : "上下设置15/25/45分");
    }else if(state.page==SUITE_WEATHER){
        title="像素天气";hint="上下换城市 OK更新";snprintf(a,sizeof a,"%s  Open-Meteo",net.city);centered(0,40,a);
        if(net.weather.valid){snprintf(a,sizeof a,"%.5s · 单日预报",net.weather.date[0]+5);centered(1,70,a);
            centered(2,185,net_weather_name(net.weather.code));snprintf(a,sizeof a,"%.1f C",net.weather.temperature10/10.0);show(3,18,208,204,a,true);
            snprintf(a,sizeof a,"最低 %.0f / 最高 %.0f C",net.weather.low10[0]/10.0,net.weather.high10[0]/10.0);centered(4,238,a);
            snprintf(a,sizeof a,"降雨 %d%% · 缓存预报",net.weather.rain[0]);centered(5,260,a);
        }else centered(1,210,"暂无预报 OK联网更新");
    }else if(state.page==SUITE_QUOTE){
        title="每日一言";hint="上历史 下翻页 OK换句";net_quote_t quote;
        if(network_quote(quote_index,&quote)){char content[512],joined[512];snprintf(joined,sizeof joined,"%s\n来源：%s",quote.text,quote.source);unsigned pages=net_poetry_page(joined,0,content);quote_page%=pages;net_poetry_page(joined,quote_page,content);show(0,18,82,204,content,false);
            centered(1,225,"诗词与文学 · Hitokoto");snprintf(a,sizeof a,"缓存 %u/%u  页 %u/%u",quote_index+1,net.quote_count,quote_page+1,pages);centered(2,252,a);}
        else centered(0,110,"暂无一言 OK联网获取");
    }else if(state.page==SUITE_PACK){
        title="联网闪卡";hint="上下翻卡 OK翻页 双击下载";net_card_t card;
        if(pack_revision!=net.pack_count){pack_index=0;pack_page=0;pack_revision=net.pack_count;}
        if(network_card(pack_index,&card)){snprintf(a,sizeof a,"下载词包 %u/%u",pack_index+1,net.pack_count);centered(0,40,a);show(1,18,85,204,card.word,false);
            const char *ipa=card.phonetic;
            if(!*ipa){for(unsigned i=0;i<SUITE_CARDS;i++)if(!strcmp(card.word,suite_cards[i].word)){ipa=suite_cards[i].phonetic;break;}}
            centered(4,112,*ipa?ipa:"音标未提供");
            if(pack_page){char joined[320],content[512];snprintf(joined,sizeof joined,"%s / %s",card.meaning,card.example);unsigned pages=page_text(joined,0,content);pack_page=(pack_page-1)%pages+1;page_text(joined,pack_page-1,content);show(2,18,176,204,content,false);snprintf(a,sizeof a,"答案 %u/%u",pack_page,pages);centered(3,262,a);}else centered(2,198,"回忆含义 OK查看答案");}
        else{centered(0,100,"手机网络设置导入词包");centered(1,150,"双击OK从设置地址下载");}
    }else if(state.page==SUITE_WORLD){
        title="世界时钟";hint="上下换城市 OK网络设置";centered(0,50,world_names[world_index]);
        if(net.synced){time_t epoch=(time_t)(net.epoch+world_offsets[world_index]*60);struct tm t;utc_time(epoch,&t);snprintf(a,sizeof a,"%02d:%02d:%02d",t.tm_hour,t.tm_min,t.tm_sec);show(1,18,120,204,a,true);snprintf(a,sizeof a,"%04d-%02d-%02d",t.tm_year+1900,t.tm_mon+1,t.tm_mday);centered(2,175,a);centered(3,240,"网络校时 已同步");}
        else{centered(1,120,"等待网络校时");centered(2,170,"OK进入网络配置");}
    }else if(state.page==SUITE_NETWORK){
        title="网络设置";hint="OK配网/设置 双击清除WiFi";
        centered(0,48,net.connected?"Wi-Fi已连接":net.provisioning?"蓝牙配网已开启":"Wi-Fi未连接");
        char content[512];page_text(net.status,0,content);show(1,18,85,204,content,false);
        if(net.connected){if(net.setup_code){snprintf(a,sizeof a,"配对码 %06u",net.setup_code);centered(4,142,a);}snprintf(a,sizeof a,"http://%s",net.ip);centered(2,175,a);centered(3,215,"手机同一Wi-Fi 打开上方地址");}
        else{centered(2,175,"蓝牙配网-FoloToy");centered(3,200,"AI PASSPORT");centered(4,230,"设备 BLUFI_FoloPassport");}
    }else if(state.page==SUITE_CLOCK) {
        title="日期时间";hint="上下调整 OK下一项";
        centered(0,38,"长按OK取消校时");static const char *fields[5]={"年份","月份","日期","小时","分钟"};
        unsigned values[5]={state.clock_draft.year,state.clock_draft.month,state.clock_draft.day,state.clock_draft.hour,state.clock_draft.minute};
        for(unsigned i=0;i<5;i++){snprintf(a,sizeof a,"%s  %02u",fields[i],values[i]);centered(i+1,78+(int)i*36,a);}
    }
    if(esp_timer_get_time()<notice_until)title=state.pomo.rest ? "专注完成！休息" : "休息结束！专注";
    set_text(header,title);set_text(footer,hint);
    for(unsigned i=0;i<20;i++)if(!visible[i])lv_obj_add_flag(text[i],LV_OBJ_FLAG_HIDDEN);
}
static void alarm_sound(void) {
    if(bsp_audio_init()!=ESP_OK || bsp_audio_wake()!=ESP_OK || bsp_audio_set_format(16000,16,1)!=ESP_OK){atomic_store(&audio_failed,true);return;}
    atomic_store(&audio_failed,false);
    bsp_audio_set_volume(35);
    int16_t samples[640];
    for(unsigned i=0;i<640;i++)samples[i]=(i%36<18) ? 5000 : -5000;
    for(unsigned i=0;i<5;i++)if(bsp_audio_write(samples,sizeof samples)!=ESP_OK){atomic_store(&audio_failed,true);break;}
    if(bsp_audio_sleep()!=ESP_OK)atomic_store(&audio_failed,true);
}
static void services(void *unused) {
    (void)unused;bool battery_ok=bsp_battery_init()==ESP_OK;int64_t next_battery=0,next_diagnostic=0;
    for(;;) {
        suite_saved_t saved;
        if(xQueueReceive(save_queue,&saved,pdMS_TO_TICKS(100))==pdTRUE && storage_ready) {
            bool failed=nvs_set_blob(storage,"profile",&saved,sizeof saved)!=ESP_OK || nvs_commit(storage)!=ESP_OK;
            atomic_store(&save_failed,failed);
            if(failed)ESP_LOGW(TAG,"Profile save failed");
        }
        if(battery_ok && esp_timer_get_time()>=next_battery){atomic_store(&battery_level,bsp_battery_soc());next_battery=esp_timer_get_time()+5000000;}
        if(atomic_exchange(&alarm_pending,false))alarm_sound();
        int64_t now=esp_timer_get_time();
        if(now<diagnostic_until && now>=next_diagnostic){
            int mv=bsp_button_read_mv();
            ESP_LOGI(TAG,"INPUT adc_mv=%d received=%u dropped=%u applied=%u frames=%u",mv,
                     atomic_load(&input_received),atomic_load(&input_dropped),
                     atomic_load(&input_applied),atomic_load(&ui_frames));
            next_diagnostic=now+1000000;
        }
    }
}
static void on_button(bsp_btn_t btn,bsp_btn_ev_t event,void *unused) {
    (void)unused;suite_key_t key;
    if(event==BSP_BTN_PRESS && btn!=BSP_BTN_OK)key=btn==BSP_BTN_UP ? SUITE_PREV : SUITE_NEXT;
    else if(btn==BSP_BTN_OK && event==BSP_BTN_CLICK)key=SUITE_OK;
    else if(btn==BSP_BTN_OK && event==BSP_BTN_DOUBLE)key=SUITE_DOUBLE;
    else if(btn==BSP_BTN_OK && event==BSP_BTN_LONG)key=SUITE_BACK;
    else return;
    atomic_fetch_add(&input_received,1);
    if(xQueueSend(input_queue,&key,0)!=pdTRUE)atomic_fetch_add(&input_dropped,1);
}
static void frame(lv_timer_t *timer) {
    atomic_fetch_add(&ui_frames,1);
    (void)timer;int64_t now=esp_timer_get_time();uint64_t delta=(uint64_t)(now-last_us)/1000;last_us=now;
    uint32_t elapsed=delta>UINT32_MAX ? UINT32_MAX : (uint32_t)delta;
    suite_page_t previous=state.page;racer_phase_t race_phase=state.racer.phase;bool touched=false;
    bool was_focus_running=state.pomo.running,was_spinning=state.slots.spinning,was_rolling=state.dice.rolling;
    suite_key_t key;
    for(unsigned i=0;i<16 && xQueueReceive(input_queue,&key,0)==pdTRUE;i++){network_key(key);suite_key(&state,key);atomic_fetch_add(&input_applied,1);touched=true;}
    /* Keep wall-clock/pomodoro time, but skip inherited racer time on transitions. */
    bool skip_race=state.page==SUITE_RACER && (previous!=state.page || race_phase!=state.racer.phase);
    uint32_t alarms=state.pomo.alarms,old_visual=state.visual_ms;
    /* Newly started/resumed actions must not consume time from before the input. */
    bool defer_focus=!was_focus_running && state.pomo.running;
    bool defer_slots=!was_spinning && state.slots.spinning;
    bool defer_dice=!was_rolling && state.dice.rolling;
    if(defer_focus)state.pomo.running=false;
    if(defer_slots)state.slots.spinning=false;
    if(defer_dice)state.dice.rolling=false;
    if(skip_race){suite_page_t active=state.page;state.page=SUITE_MENU;suite_tick(&state,elapsed);state.page=active;}
    else suite_tick(&state,elapsed);
    if(defer_focus)state.pomo.running=true;
    if(defer_slots)state.slots.spinning=true;
    if(defer_dice)state.dice.rolling=true;
    if(state.pomo.alarms!=alarms){atomic_store(&alarm_pending,true);notice_until=now+4000000;}
    if(old_visual/500!=state.visual_ms/500){suite_saved_t saved;suite_save(&state,&saved);
        bool retry=storage_ready && atomic_load(&save_failed) && old_visual/5000!=state.visual_ms/5000;
        if(memcmp(&saved,&last_saved,sizeof saved) || retry){(void)xQueueOverwrite(save_queue,&saved);last_saved=saved;}}
    bool animated=state.page==SUITE_RACER || (state.page==SUITE_SLOTS && state.slots.spinning) || (state.page==SUITE_DICE && state.dice.rolling);
    if(touched || animated || old_visual/250!=state.visual_ms/250)refresh_ui();
}
void app_main(void) {
    diagnostic_until=esp_timer_get_time()+60000000;
    storage_ready=false;
    atomic_store(&save_failed,false);
    suite_init(&state,esp_random());
    if(nvs_flash_init()==ESP_OK && nvs_open("pocket_suite",NVS_READWRITE,&storage)==ESP_OK) {
        storage_ready=true;suite_saved_t saved;size_t size=sizeof saved;
        if(nvs_get_blob(storage,"profile",&saved,&size)==ESP_OK && size==sizeof saved)(void)suite_load(&state,&saved);
    }else ESP_LOGW(TAG,"NVS unavailable; volatile profile only");
    suite_save(&state,&last_saved);
    input_queue=xQueueCreate(16,sizeof(suite_key_t));save_queue=xQueueCreate(1,sizeof(suite_saved_t));
    if(!input_queue || !save_queue){ESP_LOGE(TAG,"Queue allocation failed");return;}
    ESP_ERROR_CHECK(bsp_display_init());
    if(!bsp_lvgl_init() || !bsp_lvgl_lock(1000)){ESP_LOGE(TAG,"Display unavailable");return;}
    screen=lv_obj_create(NULL);lv_obj_set_style_bg_color(screen,lv_color_hex(0x121f2d),0);
    lv_obj_set_style_pad_all(screen,0,0);lv_obj_remove_flag(screen,LV_OBJ_FLAG_SCROLLABLE);
    descriptor.header.magic=LV_IMAGE_HEADER_MAGIC;descriptor.header.cf=LV_COLOR_FORMAT_RGB565;
    descriptor.header.w=RACER_W;descriptor.header.h=RACER_H;descriptor.header.stride=RACER_W*2;
    descriptor.data_size=sizeof framebuffer;descriptor.data=(const uint8_t *)framebuffer;
    scene=lv_image_create(screen);lv_image_set_src(scene,&descriptor);lv_image_set_pivot(scene,0,0);
    lv_image_set_scale(scene,512);lv_image_set_antialias(scene,false);
    lv_obj_t *top=make_bar(0,62);header=make_label(top,18,12,155,&racer_font_16);
    battery=make_label(top,BSP_LCD_W-64,12,42,&racer_font_16);
    for(unsigned i=0;i<20;i++)text[i]=make_label(screen,18,38,204,&racer_font_16);
    footer=make_label(make_bar(BSP_LCD_H-34,34),18,4,204,&racer_font_16);
    refresh_ui();lv_screen_load(screen);last_us=esp_timer_get_time();lv_timer_t *timer=lv_timer_create(frame,20,NULL);
    bsp_lvgl_unlock();if(!timer){ESP_LOGE(TAG,"Frame timer unavailable");return;}
    /* BSP leaves LEDC duty at zero; enable light only after the UI is ready. */
    bsp_display_backlight(100);
    ESP_ERROR_CHECK(bsp_button_init(on_button,NULL));
    if(xTaskCreate(services,"suite-services",4096,NULL,2,NULL)!=pdPASS)ESP_LOGW(TAG,"Services unavailable");
    network_start();
}
