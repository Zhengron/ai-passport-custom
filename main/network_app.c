/* Network owner: serial HTTPS, on-demand BLUFI, bounded NVS cache, no LVGL calls. */
#include "network_app.h"
#include "network_blufi_security.h"
#include "esp_blufi_api.h"
#include "esp_blufi.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_http_client.h"
#include "esp_http_server.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "host/ble_hs.h"
#include "services/gap/ble_svc_gap.h"
#include "lwip/ip4_addr.h"
#include "cJSON.h"
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const char *TAG="pocket-net";
static const char *BLE_NAME="BLUFI_FoloPassport";
typedef struct { unsigned type; uint8_t bytes[256]; unsigned length; net_pack_t *import; } request_t;
enum { REQ_SSID=100,REQ_PASSWORD,REQ_CONNECT,REQ_SETTINGS,REQ_IMPORT,REQ_SCAN };
static QueueHandle_t requests;
static SemaphoreHandle_t guard,host_stopped;
static net_snapshot_t view;
static net_pack_t pack;
static net_quotes_t quotes;
static nvs_handle_t store;
static bool store_ok,host_initialized,host_running,gatt_ready,btc_ready;
static atomic_bool profile_ready;
static bool last_cache_saved;
static atomic_bool online,ble_connected;
static atomic_bool import_pending;
static atomic_uint ip_address;
static wifi_config_t wifi_config;
static char body[8193],pack_url[256];
static unsigned city_index,setup_pin;
static int64_t setup_deadline;
static httpd_handle_t server;
static const struct {const char *name;double lat,lon;} cities[]={
    {"北京",39.9042,116.4074},{"上海",31.2304,121.4737},{"广州",23.1291,113.2644},
    {"深圳",22.5431,114.0579},{"成都",30.5728,104.0668},{"杭州",30.2741,120.1551},
    {"武汉",30.5928,114.3055},{"西安",34.3416,108.9398}};
#define CITY_COUNT (sizeof cities/sizeof cities[0])
static void lock(void){xSemaphoreTake(guard,portMAX_DELAY);}
static void unlock(void){xSemaphoreGive(guard);}
static void status(const char *text){lock();snprintf(view.status,sizeof view.status,"%s",text);view.revision++;unlock();}
void network_snapshot(net_snapshot_t *out){
    if(!guard){memset(out,0,sizeof *out);snprintf(out->status,sizeof out->status,"网络服务未启动");return;}
    lock();*out=view;unlock();out->connected=atomic_load(&online);
    ip4_addr_t ip={.addr=atomic_load(&ip_address)};snprintf(out->ip,sizeof out->ip,IPSTR,IP2STR(&ip));
    time_t now=time(NULL);out->epoch=(int64_t)now;out->synced=now>=1767225600;
}
bool network_quote(unsigned index,net_quote_t *out){if(!guard)return false;lock();bool ok=index<quotes.count;if(ok)*out=quotes.items[index];unlock();return ok;}
bool network_card(unsigned index,net_card_t *out){if(!guard)return false;lock();bool ok=index<pack.count;if(ok)*out=pack.cards[index];unlock();return ok;}
static void enqueue(unsigned type,const void *data,unsigned length){
    if(!requests || length>sizeof(((request_t *)0)->bytes))return;
    request_t r={.type=type,.length=length};if(length)memcpy(r.bytes,data,length);
    (void)xQueueSend(requests,&r,0);
}
void network_command(net_command_t command){enqueue(command,NULL,0);}
static void report(esp_blufi_sta_conn_state_t state){if(atomic_load(&ble_connected))esp_blufi_send_wifi_conn_report(WIFI_MODE_STA,state,0,NULL);}
static void wifi_event(void *arg,esp_event_base_t base,int32_t id,void *data){
    (void)arg;(void)base;
    if(id==WIFI_EVENT_STA_DISCONNECTED){atomic_store(&online,false);atomic_store(&ip_address,0);report(ESP_BLUFI_STA_CONN_FAIL);}
    else if(id==WIFI_EVENT_SCAN_DONE)enqueue(REQ_SCAN,NULL,0);
    (void)data;
}
static void ip_event(void *arg,esp_event_base_t base,int32_t id,void *data){
    (void)arg;(void)base;if(id!=IP_EVENT_STA_GOT_IP)return;
    ip_event_got_ip_t *e=data;atomic_store(&ip_address,e->ip_info.ip.addr);atomic_store(&online,true);report(ESP_BLUFI_STA_CONN_SUCCESS);
}
static void host_reset(int reason){ESP_LOGW(TAG,"BLE reset %d",reason);}
static void host_sync(void){profile_ready=esp_blufi_profile_init()==ESP_OK;}
static void host_task(void *arg){(void)arg;nimble_port_run();xSemaphoreGive(host_stopped);nimble_port_freertos_deinit();}
static void blufi_event(esp_blufi_cb_event_t event,esp_blufi_cb_param_t *p){
    switch(event){
    case ESP_BLUFI_EVENT_INIT_FINISH:esp_blufi_adv_start_with_name(BLE_NAME);break;
    case ESP_BLUFI_EVENT_BLE_CONNECT:atomic_store(&ble_connected,true);esp_blufi_adv_stop();if(network_blufi_security_init()!=0)esp_blufi_send_error_info(ESP_BLUFI_INIT_SECURITY_ERROR);break;
    case ESP_BLUFI_EVENT_BLE_DISCONNECT:atomic_store(&ble_connected,false);network_blufi_security_deinit();esp_blufi_adv_start_with_name(BLE_NAME);break;
    case ESP_BLUFI_EVENT_RECV_STA_SSID:
        if(p->sta_ssid.ssid_len<1 || p->sta_ssid.ssid_len>32)esp_blufi_send_error_info(ESP_BLUFI_DATA_FORMAT_ERROR);
        else enqueue(REQ_SSID,p->sta_ssid.ssid,p->sta_ssid.ssid_len);
        break;
    case ESP_BLUFI_EVENT_RECV_STA_PASSWD:
        if(p->sta_passwd.passwd_len>63)esp_blufi_send_error_info(ESP_BLUFI_DATA_FORMAT_ERROR);
        else enqueue(REQ_PASSWORD,p->sta_passwd.passwd,p->sta_passwd.passwd_len);
        break;
    case ESP_BLUFI_EVENT_REQ_CONNECT_TO_AP:enqueue(REQ_CONNECT,NULL,0);break;
    case ESP_BLUFI_EVENT_GET_WIFI_STATUS:report(atomic_load(&online)?ESP_BLUFI_STA_CONN_SUCCESS:ESP_BLUFI_STA_CONN_FAIL);break;
    case ESP_BLUFI_EVENT_GET_WIFI_LIST:{wifi_scan_config_t c={0};if(esp_wifi_scan_start(&c,false)!=ESP_OK)esp_blufi_send_error_info(ESP_BLUFI_WIFI_SCAN_FAIL);break;}
    case ESP_BLUFI_EVENT_REQ_DISCONNECT_FROM_AP:esp_wifi_disconnect();break;
    case ESP_BLUFI_EVENT_DEAUTHENTICATE_STA:enqueue(NET_CLEAR_WIFI,NULL,0);break;
    case ESP_BLUFI_EVENT_RECV_SLAVE_DISCONNECT_BLE:esp_blufi_disconnect();break;
    default:break;
    }
}
static esp_blufi_callbacks_t callbacks={.event_cb=blufi_event,.negotiate_data_handler=network_blufi_negotiate,
    .encrypt_func=network_blufi_encrypt,.decrypt_func=network_blufi_decrypt,.checksum_func=network_blufi_checksum};
static bool stop_ble(void){
    if(!host_initialized)return true;
    esp_blufi_adv_stop();
    if(host_running){if(nimble_port_stop()!=0 || xSemaphoreTake(host_stopped,pdMS_TO_TICKS(3000))!=pdTRUE){status("蓝牙停止失败 请重启");return false;}host_running=false;}
    if(gatt_ready){esp_blufi_gatt_svr_deinit();gatt_ready=false;}
    if(profile_ready){esp_blufi_profile_deinit();profile_ready=false;}
    if(btc_ready){esp_blufi_btc_deinit();btc_ready=false;}
    nimble_port_deinit();host_initialized=false;network_blufi_security_deinit();atomic_store(&ble_connected,false);
    lock();view.provisioning=false;unlock();return true;
}
static bool start_ble(void){
    setup_deadline=esp_timer_get_time()+180000000;
    if(host_initialized)return host_running;
    if(esp_blufi_register_callbacks(&callbacks)!=ESP_OK || nimble_port_init()!=ESP_OK){status("蓝牙配网启动失败");return false;}
    host_initialized=true;ble_hs_cfg.reset_cb=host_reset;ble_hs_cfg.sync_cb=host_sync;ble_hs_cfg.gatts_register_cb=esp_blufi_gatt_svr_register_cb;
    if(esp_blufi_gatt_svr_init()!=0){stop_ble();return false;}gatt_ready=true;
    ble_svc_gap_device_name_set(BLE_NAME);esp_blufi_btc_init();btc_ready=true;
    if(esp_nimble_enable(host_task)!=ESP_OK){stop_ble();return false;}host_running=true;
    lock();view.provisioning=true;unlock();status("手机蓝牙配网 等待连接");return true;
}
static bool fetch(const char *url,size_t limit){
    if((!net_url_valid(url) && strncmp(url,"https://api.open-meteo.com/v1/forecast?",36)) || !atomic_load(&online) || host_initialized)return false;
    esp_http_client_config_t cfg={.url=url,.timeout_ms=12000,.crt_bundle_attach=esp_crt_bundle_attach,
        .buffer_size=1024,.buffer_size_tx=512,.disable_auto_redirect=true};
    esp_http_client_handle_t client=esp_http_client_init(&cfg);if(!client)return false;
    bool ok=false;size_t used=0;body[0]=0;
    if(esp_http_client_open(client,0)!=ESP_OK)goto done;
    int64_t length=esp_http_client_fetch_headers(client);
    if(length>(int64_t)limit || esp_http_client_get_status_code(client)!=200)goto done;
    for(;;){int n=esp_http_client_read(client,body+used,(int)(limit-used));if(n<0)goto done;if(!n)break;used+=(unsigned)n;if(used==limit)goto done;}
    body[used]=0;ok=used>0 && !memchr(body,0,used) && esp_http_client_is_complete_data_received(client);
done:esp_http_client_close(client);esp_http_client_cleanup(client);return ok;
}
static void cache(const char *key,const void *value,size_t size){
    last_cache_saved=store_ok && nvs_set_blob(store,key,value,size)==ESP_OK && nvs_commit(store)==ESP_OK;
}
static void load_blob(const char *key,void *out,size_t size){size_t n=size;if(!store_ok || nvs_get_blob(store,key,out,&n)!=ESP_OK || n!=size)memset(out,0,size);}
static bool refresh_weather(void){
    char url[512];snprintf(url,sizeof url,"https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,weather_code&daily=temperature_2m_min,temperature_2m_max,precipitation_probability_max&forecast_days=3&timezone=Asia%%2FShanghai",cities[city_index].lat,cities[city_index].lon);
    /* Provider URL exceeds the user-config URL bound; fixed query is trusted. */
    net_weather_t weather;if(!fetch(url,4096) || !net_weather_parse(body,&weather))return false;
    weather.fetched=time(NULL);lock();view.weather=weather;view.revision++;unlock();cache("weather",&weather,sizeof weather);return true;
}
static bool refresh_quote(void){
    net_quote_t quote;if(!fetch("https://v1.hitokoto.cn/?c=i&c=d&max_length=64",2048) || !net_quote_parse(body,&quote))return false;
    lock();net_quote_push(&quotes,&quote);view.quote_count=quotes.count;view.revision++;unlock();cache("quotes",&quotes,sizeof quotes);return true;
}
static bool download_pack(void){
    if(!pack_url[0])return false;
    net_pack_t *download=calloc(1,sizeof *download);if(!download)return false;bool ok=false;
    ok=fetch(pack_url,8192) && net_pack_parse(body,download);
    if(ok){lock();pack=*download;view.pack_count=pack.count;view.revision++;unlock();cache("pack",download,sizeof *download);}
    free(download);return ok;
}
/* Local phone configuration; PIN is ephemeral and never persisted/logged. */
static const char setup_html[]="<!doctype html><html lang=zh-CN><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'><title>口袋游乐场设置</title><style>body{max-width:440px;margin:30px auto;padding:20px;background:#121f2d;color:#e9eee3;font:18px sans-serif}input,select,button{box-sizing:border-box;width:100%;padding:12px;margin:8px 0}button{background:#74eec2;border:0}p{line-height:1.6}</style><h1>口袋游乐场</h1><p>填写设备网络页显示的六位配对码。词包地址可留空，直接通过手机导入。</p><input id=p placeholder=六位配对码 inputmode=numeric maxlength=6><select id=c><option value=0>北京</option><option value=1>上海</option><option value=2>广州</option><option value=3>深圳</option><option value=4>成都</option><option value=5>杭州</option><option value=6>武汉</option><option value=7>西安</option></select><input id=u placeholder='HTTPS词包JSON地址（可留空）'><button onclick=save()>保存设置</button><p id=s></p><script>async function save(){try{let r=await fetch('/settings',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({pin:p.value,city:Number(c.value),url:u.value})});s.textContent=r.ok?'设置已提交，请查看设备':await r.text()}catch(e){s.textContent='连接失败，请检查同一Wi-Fi'}}</script><h2>联网闪卡</h2><input type=file id=f accept=.json><button onclick=upload()>导入所选词包</button><button onclick=sample()>导入示例词包</button><script>async function sendCards(j){j.pin=p.value;let r=await fetch('/cards',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(j)});s.textContent=r.ok?'词包已提交，请查看设备':await r.text()}async function upload(){try{if(!f.files.length){s.textContent='请选择JSON文件';return}await sendCards(JSON.parse(await f.files[0].text()))}catch(e){s.textContent='文件或连接有误'}}async function sample(){await sendCards({\"title\":\"自然与生活\",\"cards\":[{\"word\":\"sun\",\"phonetic\":\"/sʌn/\",\"meaning\":\"太阳\",\"example\":\"The sun rises in the east.\"},{\"word\":\"moon\",\"phonetic\":\"/muːn/\",\"meaning\":\"月亮\",\"example\":\"The moon shines at night.\"},{\"word\":\"river\",\"phonetic\":\"/ˈrɪvə/\",\"meaning\":\"河流\",\"example\":\"A river flows through the forest.\"},{\"word\":\"forest\",\"phonetic\":\"/ˈfɒrɪst/\",\"meaning\":\"森林\",\"example\":\"Trees grow in the forest.\"}]})}</script></html>";
static esp_err_t setup_get(httpd_req_t *r){httpd_resp_set_type(r,"text/html; charset=utf-8");return httpd_resp_send(r,setup_html,HTTPD_RESP_USE_STRLEN);}
static esp_err_t setup_post(httpd_req_t *r){
    char data[512];if(r->content_len<=0 || r->content_len>=sizeof data)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Body too large");
    size_t used=0;while(used<r->content_len){int n=httpd_req_recv(r,data+used,r->content_len-used);if(n<=0)return ESP_FAIL;used+=(unsigned)n;}data[used]=0;
    char expected[8];snprintf(expected,sizeof expected,"%06u",setup_pin);
    request_t cmd={.type=REQ_SETTINGS};char url[256];
    bool ok=esp_timer_get_time()<setup_deadline && net_settings_parse(data,expected,&cmd.length,url);
    if(ok){snprintf((char *)cmd.bytes,sizeof cmd.bytes,"%s",url);ok=xQueueSend(requests,&cmd,0)==pdTRUE;}
    if(!ok)return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid code, city, URL or busy queue");
    return httpd_resp_sendstr(r,"Settings queued");
}
static esp_err_t upload_post(httpd_req_t *r){
    if(r->content_len<=0 || r->content_len>8192 || esp_timer_get_time()>=setup_deadline || atomic_exchange(&import_pending,true))return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Expired, oversized or busy");
    char *data=malloc(r->content_len+1);net_pack_t *incoming=malloc(sizeof *incoming);bool ok=false;size_t used=0;
    if(data && incoming){
        while(used<r->content_len){int n=httpd_req_recv(r,data+used,r->content_len-used);if(n<=0)break;used+=(unsigned)n;}
        data[used]=0;char pin[8];snprintf(pin,sizeof pin,"%06u",setup_pin);
        if(used==r->content_len && net_upload_parse(data,pin,incoming)){
            request_t request={.type=REQ_IMPORT,.import=incoming};ok=xQueueSend(requests,&request,0)==pdTRUE;
        }
    }
    free(data);if(!ok){free(incoming);atomic_store(&import_pending,false);return httpd_resp_send_err(r,HTTPD_400_BAD_REQUEST,"Invalid code, schema, text or queue");}
    return httpd_resp_sendstr(r,"Cards queued");
}
static void start_setup_server(void){
    if(server)return;
    setup_pin=100000+esp_random()%900000;setup_deadline=esp_timer_get_time()+180000000;
    httpd_config_t c=HTTPD_DEFAULT_CONFIG();c.stack_size=6144;c.max_open_sockets=2;c.lru_purge_enable=true;
    if(httpd_start(&server,&c)==ESP_OK){httpd_uri_t get={.uri="/",.method=HTTP_GET,.handler=setup_get},post={.uri="/settings",.method=HTTP_POST,.handler=setup_post},upload={.uri="/cards",.method=HTTP_POST,.handler=upload_post};httpd_register_uri_handler(server,&get);httpd_register_uri_handler(server,&post);httpd_register_uri_handler(server,&upload);}
    lock();view.setup_code=server?setup_pin:0;unlock();status(server?"手机设置已开启 三分钟有效":"手机设置启动失败");
}
static void worker(void *arg){
    (void)arg;request_t command;int64_t reconnect=0,weather_due=0,quote_due=0;
    host_stopped=xSemaphoreCreateBinary();if(!host_stopped){status("网络内存不足");vTaskDelete(NULL);return;}
    store_ok=nvs_open("pocket_net",NVS_READWRITE,&store)==ESP_OK;
    uint32_t city=0;if(store_ok)nvs_get_u32(store,"city",&city);city_index=city<CITY_COUNT?city:0;
    size_t len=sizeof pack_url;if(!store_ok || nvs_get_str(store,"pack_url",pack_url,&len)!=ESP_OK || (pack_url[0] && !net_url_valid(pack_url)))pack_url[0]=0;
    lock();
    void *saved=malloc(sizeof pack);size_t saved_size=sizeof pack;
    if(!saved || !store_ok || nvs_get_blob(store,"pack",saved,&saved_size)!=ESP_OK || !net_pack_restore(saved,saved_size,&pack))memset(&pack,0,sizeof pack);
    free(saved);
    load_blob("quotes",&quotes,sizeof quotes);if(!net_quotes_valid(&quotes))memset(&quotes,0,sizeof quotes);
    load_blob("weather",&view.weather,sizeof view.weather);
    if(!net_weather_valid(&view.weather))memset(&view.weather,0,sizeof view.weather);
    view.pack_count=pack.count;view.quote_count=quotes.count;snprintf(view.city,sizeof view.city,"%s",cities[city_index].name);unlock();
    esp_err_t e=esp_netif_init();if(e!=ESP_OK && e!=ESP_ERR_INVALID_STATE)goto fail;
    e=esp_event_loop_create_default();if(e!=ESP_OK && e!=ESP_ERR_INVALID_STATE)goto fail;
    if(!esp_netif_create_default_wifi_sta())goto fail;
    wifi_init_config_t cfg=WIFI_INIT_CONFIG_DEFAULT();if(esp_wifi_init(&cfg)!=ESP_OK)goto fail;
    if(esp_event_handler_register(WIFI_EVENT,ESP_EVENT_ANY_ID,wifi_event,NULL)!=ESP_OK || esp_event_handler_register(IP_EVENT,IP_EVENT_STA_GOT_IP,ip_event,NULL)!=ESP_OK)goto fail;
    if(esp_wifi_set_storage(store_ok?WIFI_STORAGE_FLASH:WIFI_STORAGE_RAM)!=ESP_OK || esp_wifi_set_mode(WIFI_MODE_STA)!=ESP_OK || esp_wifi_start()!=ESP_OK)goto fail;
    esp_wifi_get_config(WIFI_IF_STA,&wifi_config);
    esp_sntp_config_t sntp=ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(2,ESP_SNTP_SERVER_LIST("ntp.aliyun.com","pool.ntp.org"));sntp.start=false;
    bool sntp_ready=esp_netif_sntp_init(&sntp)==ESP_OK;
    lock();view.ready=true;unlock();status(wifi_config.sta.ssid[0]?"正在连接已保存 Wi-Fi":"进入网络页 OK蓝牙配网");
    bool was_online=false;
    for(;;){
        int64_t now=esp_timer_get_time();bool connected=atomic_load(&online);
        if(connected && !was_online){if(sntp_ready)esp_netif_sntp_start();stop_ble();status("Wi-Fi已连接 正在校时");weather_due=now+5000000;quote_due=now+8000000;}
        was_online=connected;
        if(host_initialized && now>setup_deadline)stop_ble();
        if(server && now>setup_deadline){httpd_stop(server);server=NULL;lock();view.setup_code=0;unlock();status("手机设置已关闭");}
        if(!connected && wifi_config.sta.ssid[0] && now>=reconnect){esp_wifi_connect();reconnect=now+30000000;}
        if(xQueueReceive(requests,&command,pdMS_TO_TICKS(250))==pdTRUE){
            if(command.type==REQ_IMPORT){
                lock();pack=*command.import;view.pack_count=pack.count;view.revision++;unlock();cache("pack",command.import,sizeof *command.import);free(command.import);atomic_store(&import_pending,false);status(last_cache_saved?"手机词包已导入并缓存":"手机词包已导入 本次可用");
            }else if(command.type==REQ_SCAN){
                uint16_t count=12;wifi_ap_record_t records[12];esp_blufi_ap_record_t list[12]={0};
                if(esp_wifi_scan_get_ap_records(&count,records)!=ESP_OK)esp_blufi_send_error_info(ESP_BLUFI_WIFI_SCAN_FAIL);
                else{for(unsigned i=0;i<count;i++){list[i].rssi=records[i].rssi;memcpy(list[i].ssid,records[i].ssid,sizeof list[i].ssid);}if(atomic_load(&ble_connected))esp_blufi_send_wifi_list(count,list);}
            }else if(command.type==REQ_SSID){memset(&wifi_config,0,sizeof wifi_config);memcpy(wifi_config.sta.ssid,command.bytes,command.length);}
            else if(command.type==REQ_PASSWORD){memset(wifi_config.sta.password,0,sizeof wifi_config.sta.password);memcpy(wifi_config.sta.password,command.bytes,command.length);}
            else if(command.type==REQ_CONNECT){esp_wifi_disconnect();esp_wifi_set_config(WIFI_IF_STA,&wifi_config);esp_wifi_connect();reconnect=now+30000000;status("正在连接新 Wi-Fi");}
            else if(command.type==NET_START_SETUP){if(connected){stop_ble();start_setup_server();}else start_ble();}
            else if(command.type==NET_CLEAR_WIFI){esp_wifi_disconnect();memset(&wifi_config,0,sizeof wifi_config);esp_wifi_set_config(WIFI_IF_STA,&wifi_config);status("网络凭据已清除 OK配网");}
            else if(command.type==NET_CITY_NEXT || command.type==NET_CITY_PREV || command.type==REQ_SETTINGS){
                city_index=command.type==REQ_SETTINGS?command.length:(city_index+(command.type==NET_CITY_NEXT?1:CITY_COUNT-1))%CITY_COUNT;
                if(command.type==REQ_SETTINGS)snprintf(pack_url,sizeof pack_url,"%s",command.bytes);
                if(store_ok){nvs_set_u32(store,"city",city_index);nvs_set_str(store,"pack_url",pack_url);nvs_commit(store);}
                lock();snprintf(view.city,sizeof view.city,"%s",cities[city_index].name);view.weather.valid=false;unlock();cache("weather",&view.weather,sizeof view.weather);weather_due=now+3000000;status("城市和词包设置已更新");
            }else if(command.type<=NET_DOWNLOAD_PACK){
                if(!connected){status("未联网 请到网络页配网");continue;}
                if(command.type==NET_DOWNLOAD_PACK && !pack_url[0]){status("请用手机导入或设置词包地址");continue;}
                if(!stop_ble())continue;
                lock();view.busy=true;unlock();status("正在下载 请稍候");
                bool ok=command.type==NET_REFRESH_WEATHER?refresh_weather():command.type==NET_REFRESH_QUOTE?refresh_quote():download_pack();
                lock();view.busy=false;unlock();status(ok?(last_cache_saved?"更新成功 已缓存":"更新成功 仅本次开机可用"):"更新失败 保留上次缓存");
                ESP_LOGI(TAG,"Request %u result=%d free=%lu largest=%lu",command.type,ok,(unsigned long)esp_get_free_heap_size(),(unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
            }
            memset(&command,0,sizeof command);
        }
        if(connected && !host_initialized && time(NULL)>=1767225600){
            if(now>=weather_due){enqueue(NET_REFRESH_WEATHER,NULL,0);weather_due=now+1800000000LL;}
            if(now>=quote_due){enqueue(NET_REFRESH_QUOTE,NULL,0);quote_due=now+86400000000LL;}
        }
    }
fail:status("网络初始化失败 请重启");vTaskDelete(NULL);
}
void network_start(void){
    if(guard)return;
    guard=xSemaphoreCreateMutex();requests=xQueueCreate(8,sizeof(request_t));
    if(!guard || !requests)return;
    snprintf(view.status,sizeof view.status,"网络启动中");
    if(xTaskCreate(worker,"pocket-network",8192,NULL,1,NULL)!=pdPASS)status("网络任务启动失败");
}
