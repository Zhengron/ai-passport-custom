#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "network_stubs/net_stubs.h"
#include "../main/network_app.c"
struct host_cfg ble_hs_cfg;
static jmp_buf park;
static bool parking;
static const char *fail_at;
static int fail(const char *name){return fail_at && !strcmp(fail_at,name)?ESP_FAIL:ESP_OK;}
static request_t queue_data[64];static unsigned qhead,qtail,steps,max_steps=6;
static int64_t fake_now;static bool connect_during_worker;
static unsigned requests_made,errors,reports,adc_unused;
static const char *http_payload,*override_payload;static size_t http_pos,http_length;
static int http_status=200;static bool complete=true;
static bool preload,empty_ssid,short_blob;static unsigned string_mode;
static net_pack_t saved_pack;static net_quotes_t saved_quotes;static net_weather_t saved_weather;
static int malloc_fail_after=-1;static bool calloc_fail;
void *__real_malloc(size_t);
void *__real_calloc(size_t,size_t);
void *__wrap_malloc(size_t n){if(malloc_fail_after==0){malloc_fail_after=-1;return NULL;}if(malloc_fail_after>0)malloc_fail_after--;return __real_malloc(n);}
void *__wrap_calloc(size_t n,size_t size){if(calloc_fail){calloc_fail=false;return NULL;}return __real_calloc(n,size);}
static const char *weather_data="{\"current\":{\"temperature_2m\":20,\"weather_code\":0},\"daily\":{\"time\":[\"2026-10-15\",\"2026-10-16\",\"2026-10-17\"],\"temperature_2m_min\":[10,11,12],\"temperature_2m_max\":[20,21,22],\"precipitation_probability_max\":[0,10,20]}}";
static const char *quote_data="{\"hitokoto\":\"明月照山河\",\"from\":\"原创\"}";
static const char *pack_data="{\"title\":\"默认\",\"cards\":[{\"word\":\"sun\",\"meaning\":\"太阳\",\"example\":\"The sun shines.\"}]}";
QueueHandle_t xQueueCreate(unsigned depth,unsigned size){assert(depth==8 && size==sizeof(request_t));return fail("queue")?NULL:queue_data;}
int xQueueSend(QueueHandle_t h,const void *item,unsigned timeout){assert(h && !timeout);if(qtail-qhead==8 || fail("send"))return 0;queue_data[qtail++%64]=*(const request_t *)item;return pdTRUE;}
int xQueueReceive(QueueHandle_t h,void *item,unsigned timeout){assert(h && timeout==250);fake_now+=1000000;if(connect_during_worker && steps==0)atomic_store(&online,true);if(++steps>max_steps)longjmp(park,1);if(qhead==qtail)return 0;*(request_t *)item=queue_data[qhead++%64];return pdTRUE;}
SemaphoreHandle_t xSemaphoreCreateBinary(void){return fail("binary")?NULL:(void *)2;}
SemaphoreHandle_t xSemaphoreCreateMutex(void){return fail("mutex")?NULL:(void *)1;}
int xSemaphoreTake(SemaphoreHandle_t h,unsigned timeout){assert(h);return timeout==3000 && fail("wait")?0:pdTRUE;}
int xSemaphoreGive(SemaphoreHandle_t h){assert(h);return pdTRUE;}
int xTaskCreate(void (*task)(void *),const char *name,unsigned stack,void *arg,unsigned priority,void *handle){assert(task==worker && name && stack==8192 && !arg && priority==1 && !handle);return fail("task")?0:pdPASS;}
void vTaskDelete(void *task){assert(!task && parking);longjmp(park,1);}
int64_t esp_timer_get_time(void){return fake_now;}
uint32_t esp_random(void){return 123456;}
size_t esp_get_free_heap_size(void){return 80000;}
size_t heap_caps_get_largest_free_block(unsigned cap){assert(cap==MALLOC_CAP_8BIT);return 50000;}
int nvs_open(const char *name,int mode,nvs_handle_t *h){assert(!strcmp(name,"pocket_net") && mode==NVS_READWRITE);*h=1;return fail("nvs");}
int nvs_get_u32(nvs_handle_t h,const char *key,uint32_t *out){(void)h;(void)key;*out=99;return ESP_OK;}
int nvs_set_u32(nvs_handle_t h,const char *key,uint32_t value){(void)h;(void)key;(void)value;return ESP_OK;}
int nvs_get_str(nvs_handle_t h,const char *key,char *out,size_t *size){(void)h;(void)key;if(!string_mode)return ESP_FAIL;snprintf(out,*size,"%s",string_mode==1?"https://example.com/cards.json":string_mode==2?"http://invalid":"");return ESP_OK;}
int nvs_set_str(nvs_handle_t h,const char *key,const char *value){(void)h;(void)key;(void)value;return ESP_OK;}
int nvs_get_blob(nvs_handle_t h,const char *key,void *out,size_t *size){(void)h;if(!preload)return ESP_FAIL;if(short_blob){(*size)--;return ESP_OK;}memcpy(out,!strcmp(key,"pack")?(void *)&saved_pack:!strcmp(key,"quotes")?(void *)&saved_quotes:(void *)&saved_weather,*size);return ESP_OK;}
int nvs_set_blob(nvs_handle_t h,const char *key,const void *data,size_t size){assert(h && key && data && size);return fail("save");}
int nvs_commit(nvs_handle_t h){assert(h);return fail("commit");}
int esp_netif_init(void){return fail("netif_existing")?ESP_ERR_INVALID_STATE:fail("netif");}
int esp_event_loop_create_default(void){return fail("loop_existing")?ESP_ERR_INVALID_STATE:fail("loop");}
void *esp_netif_create_default_wifi_sta(void){return fail("sta")?NULL:(void *)1;}
int esp_event_handler_register(esp_event_base_t base,int id,void (*cb)(void *,esp_event_base_t,int32_t,void *),void *arg){assert(base && cb && !arg);return fail(id==ESP_EVENT_ANY_ID?"wifi_event":"ip_event");}
int esp_wifi_init(const wifi_init_config_t *cfg){assert(cfg);return fail("wifi_init");}
int esp_wifi_set_storage(int mode){(void)mode;return fail("storage");}
int esp_wifi_set_mode(int mode){assert(mode==WIFI_MODE_STA);return fail("mode");}
int esp_wifi_start(void){return fail("wifi_start");}
int esp_wifi_scan_get_ap_records(uint16_t *n,wifi_ap_record_t *records){*n=2;memset(records,0,2*sizeof *records);return fail("scan_records");}
int esp_wifi_scan_start(const wifi_scan_config_t *cfg,bool block){assert(cfg && !block);return fail("scan");}
int esp_wifi_disconnect(void){return ESP_OK;}
int esp_wifi_connect(void){return ESP_OK;}
int esp_wifi_get_config(int mode,wifi_config_t *cfg){assert(mode==WIFI_IF_STA);memset(cfg,0,sizeof *cfg);if(!empty_ssid)memcpy(cfg->sta.ssid,"saved",5);return ESP_OK;}
int esp_wifi_set_config(int mode,const wifi_config_t *cfg){assert(mode==WIFI_IF_STA && cfg);return ESP_OK;}
int esp_netif_sntp_init(const esp_sntp_config_t *cfg){assert(cfg && !cfg->start);return fail("sntp");}
int esp_netif_sntp_start(void){return ESP_OK;}
int esp_blufi_register_callbacks(const esp_blufi_callbacks_t *cb){assert(cb==&callbacks);return fail("callbacks");}
int esp_blufi_profile_init(void){return fail("profile");}
void esp_blufi_profile_deinit(void){}
void esp_blufi_adv_start_with_name(const char *name){assert(!strcmp(name,BLE_NAME));}
void esp_blufi_adv_stop(void){}
void esp_blufi_disconnect(void){}
void esp_blufi_send_error_info(int error){(void)error;errors++;}
void esp_blufi_send_wifi_conn_report(int mode,int state,int count,void *extra){(void)state;assert(mode==WIFI_MODE_STA && !count && !extra);reports++;}
void esp_blufi_send_wifi_list(unsigned count,esp_blufi_ap_record_t *list){assert(count==2 && list);}
int esp_blufi_gatt_svr_init(void){return fail("gatt");}
void esp_blufi_gatt_svr_deinit(void){}
void esp_blufi_gatt_svr_register_cb(void *a,void *b){(void)a;(void)b;}
void esp_blufi_btc_init(void){}
void esp_blufi_btc_deinit(void){}
int nimble_port_init(void){return fail("nimble");}
int nimble_port_stop(void){return fail("stop");}
void nimble_port_deinit(void){}
void nimble_port_run(void){}
void nimble_port_freertos_deinit(void){}
int esp_nimble_enable(void (*task)(void *)){assert(task==host_task);return fail("enable");}
int ble_svc_gap_device_name_set(const char *name){assert(name);return ESP_OK;}
void network_blufi_negotiate(uint8_t *d,int n,uint8_t **o,int *l,bool *f){(void)d;(void)n;(void)o;(void)l;(void)f;}
int network_blufi_encrypt(uint8_t v,uint8_t *d,int n){(void)v;(void)d;return n;}
int network_blufi_decrypt(uint8_t v,uint8_t *d,int n){(void)v;(void)d;return n;}
uint16_t network_blufi_checksum(uint8_t v,uint8_t *d,int n){(void)v;(void)d;(void)n;return 0;}
int network_blufi_security_init(void){return fail("security");}
void network_blufi_security_deinit(void){}
int esp_crt_bundle_attach(void *cfg){(void)cfg;return ESP_OK;}
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *c){
    assert(c->crt_bundle_attach && c->disable_auto_redirect && c->timeout_ms==12000);requests_made++;http_pos=0;
    http_payload=override_payload?override_payload:strstr(c->url,"open-meteo")?weather_data:strstr(c->url,"hitokoto")?quote_data:strstr(c->url,"dictionaryapi")?"[{\"meanings\":[{\"definitions\":[{\"definition\":\"A bright star.\"}]}]}]":pack_data;
    http_length=strlen(http_payload);return fail("http_init")?NULL:(void *)1;
}
int esp_http_client_open(esp_http_client_handle_t h,int length){assert(h && !length);return fail("http_open");}
int64_t esp_http_client_fetch_headers(esp_http_client_handle_t h){assert(h);return fail("headers")?10000:(int64_t)http_length;}
int esp_http_client_get_status_code(esp_http_client_handle_t h){assert(h);return http_status;}
int esp_http_client_read(esp_http_client_handle_t h,char *out,int cap){assert(h && cap>=0);if(fail("read"))return -1;size_t n=http_length-http_pos;if(n>(size_t)cap)n=(size_t)cap;if(n>37)n=37;memcpy(out,http_payload+http_pos,n);http_pos+=n;return (int)n;}
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t h){assert(h);return complete;}
void esp_http_client_close(esp_http_client_handle_t h){assert(h);}
void esp_http_client_cleanup(esp_http_client_handle_t h){assert(h);}
int httpd_start(httpd_handle_t *h,const httpd_config_t *c){assert(c->max_open_sockets==2 && c->stack_size==6144);if(fail("server"))return ESP_FAIL;*h=(void *)1;return ESP_OK;}
int httpd_stop(httpd_handle_t h){assert(h);return ESP_OK;}
int httpd_register_uri_handler(httpd_handle_t h,const httpd_uri_t *u){assert(h && u);return ESP_OK;}
int httpd_resp_set_type(httpd_req_t *r,const char *type){assert(r && type);return ESP_OK;}
int httpd_resp_send(httpd_req_t *r,const char *data,int size){assert(r && data && size==HTTPD_RESP_USE_STRLEN);return ESP_OK;}
int httpd_resp_sendstr(httpd_req_t *r,const char *data){assert(r && data);return ESP_OK;}
int httpd_resp_send_err(httpd_req_t *r,int code,const char *data){assert(r && code==400 && data);return 400;}
int httpd_req_recv(httpd_req_t *r,char *out,size_t cap){if(fail("recv"))return -1;size_t n=r->content_len-r->position;if(n>cap)n=cap;if(n>17)n=17;memcpy(out,r->payload+r->position,n);r->position+=n;return (int)n;}
static void reset(void){qhead=qtail=steps=0;fake_now=0;max_steps=6;fail_at=NULL;override_payload=NULL;http_status=200;complete=true;preload=empty_ssid=short_blob=false;string_mode=0;malloc_fail_after=-1;calloc_fail=false;connect_during_worker=false;atomic_store(&import_pending,false);atomic_store(&online,false);atomic_store(&ble_connected,false);host_initialized=host_running=gatt_ready=btc_ready=profile_ready=false;server=NULL;pack_url[0]=0;memset(&view,0,sizeof view);memset(&pack,0,sizeof pack);memset(&quotes,0,sizeof quotes);guard=(void *)1;requests=queue_data;}
static void run_worker(void){parking=true;if(!setjmp(park))worker(NULL);parking=false;}
static void post(const char *json,int expected){httpd_req_t r={.payload=json,.content_len=strlen(json)};assert(setup_post(&r)==expected);}
int main(void){
    (void)adc_unused;net_snapshot_t s;guard=NULL;network_snapshot(&s);assert(!s.ready);net_card_t card;net_quote_t quote;assert(!network_card(0,&card) && !network_quote(0,&quote));network_command(NET_START_SETUP);
    guard=NULL;fail_at="mutex";network_start();guard=NULL;fail_at="queue";network_start();guard=NULL;fail_at="task";network_start();network_start();reset();
    assert(!network_card(0,&card) && !network_quote(0,&quote));
    enqueue(1,NULL,257);
    const char *faults[]={"binary","netif","loop","sta","wifi_init","wifi_event","ip_event","storage","mode","wifi_start","nvs","sntp"};
    for(unsigned i=0;i<sizeof faults/sizeof faults[0];i++){reset();fail_at=faults[i];run_worker();}
    reset();run_worker();assert(view.ready);network_snapshot(&s);assert(s.ready);
    reset();fail_at="netif_existing";run_worker();reset();fail_at="loop_existing";run_worker();reset();empty_ssid=true;run_worker();
    assert(net_pack_parse(pack_data,&saved_pack));net_quote_t saved_quote;assert(net_quote_parse(quote_data,&saved_quote));net_quote_push(&saved_quotes,&saved_quote);assert(net_weather_parse(weather_data,&saved_weather));
    reset();preload=true;string_mode=1;run_worker();assert(view.pack_count==1 && view.quote_count==1 && view.weather.valid);
    reset();preload=short_blob=true;run_worker();assert(!view.pack_count);reset();string_mode=2;run_worker();assert(!pack_url[0]);reset();string_mode=3;run_worker();assert(!pack_url[0]);
    reset();connect_during_worker=true;run_worker();assert(online);reset();network_command(NET_START_SETUP);run_worker();assert(view.provisioning);
    reset();atomic_store(&online,true);network_command(NET_START_SETUP);network_command(NET_START_SETUP);run_worker();assert(server);setup_get(&(httpd_req_t){0});
    reset();server=NULL;fail_at="server";start_setup_server();assert(!server);fail_at=NULL;start_setup_server();assert(server);start_setup_server();
    char payload[512];snprintf(payload,sizeof payload,"{\"pin\":\"%06u\",\"city\":1,\"url\":\"https://example.com/cards.json\"}",setup_pin);post(payload,ESP_OK);
    post("{}",400);post("{\"pin\":\"000000\",\"city\":1,\"url\":\"\"}",400);
    fake_now=setup_deadline+1;post(payload,400);fake_now=0;fail_at="recv";post(payload,ESP_FAIL);fail_at="send";post(payload,400);fail_at=NULL;
    httpd_req_t empty={0};assert(setup_post(&empty)==400);httpd_req_t huge={.content_len=512};assert(setup_post(&huge)==400);
    reset();start_ble();start_ble();host_sync();host_reset(7);host_task(NULL);assert(stop_ble());
    reset();start_setup_server();snprintf(payload,sizeof payload,"{\"pin\":\"%06u\",\"title\":\"自然\",\"cards\":[{\"word\":\"sun\",\"meaning\":\"太阳\"}]}",setup_pin);
    httpd_req_t upload={.payload=payload,.content_len=strlen(payload)};assert(upload_post(&upload)==ESP_OK);assert(atomic_load(&import_pending));
    upload.position=0;assert(upload_post(&upload)==400);run_worker();assert(pack.count==1 && !atomic_load(&import_pending));
    upload.position=0;fail_at="recv";assert(upload_post(&upload)==400);fail_at="send";upload.position=0;assert(upload_post(&upload)==400);fail_at=NULL;
    upload.position=0;malloc_fail_after=0;assert(upload_post(&upload)==400);upload.position=0;malloc_fail_after=1;assert(upload_post(&upload)==400);
    upload=(httpd_req_t){.payload="{}",.content_len=2};assert(upload_post(&upload)==400);upload=(httpd_req_t){.content_len=8193};assert(upload_post(&upload)==400);
    fake_now=setup_deadline;upload.content_len=1;assert(upload_post(&upload)==400);fake_now=0;
    const char *ble_faults[]={"callbacks","nimble","gatt","enable"};for(unsigned i=0;i<4;i++){reset();fail_at=ble_faults[i];assert(!start_ble());}
    reset();assert(start_ble());fail_at="stop";assert(!stop_ble());fail_at="wait";assert(!stop_ble());fail_at=NULL;assert(stop_ble());assert(stop_ble());
    reset();esp_blufi_cb_param_t p={.sta_ssid={(uint8_t *)"test",4},.sta_passwd={(uint8_t *)"password",8}};
    for(int i=ESP_BLUFI_EVENT_INIT_FINISH;i<=ESP_BLUFI_EVENT_OTHER;i++)blufi_event((esp_blufi_cb_event_t)i,&p);
    atomic_store(&ble_connected,true);fail_at="security";blufi_event(ESP_BLUFI_EVENT_BLE_CONNECT,&p);fail_at="scan";blufi_event(ESP_BLUFI_EVENT_GET_WIFI_LIST,&p);fail_at=NULL;
    p.sta_ssid.ssid_len=0;blufi_event(ESP_BLUFI_EVENT_RECV_STA_SSID,&p);p.sta_ssid.ssid_len=33;blufi_event(ESP_BLUFI_EVENT_RECV_STA_SSID,&p);p.sta_passwd.passwd_len=64;blufi_event(ESP_BLUFI_EVENT_RECV_STA_PASSWD,&p);
    run_worker();
    ip_event_got_ip_t ip={.ip_info.ip.addr=0x0100007f};ip_event(NULL,IP_EVENT,0,&ip);ip_event(NULL,IP_EVENT,IP_EVENT_STA_GOT_IP,&ip);blufi_event(ESP_BLUFI_EVENT_GET_WIFI_STATUS,&p);wifi_event(NULL,WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED,NULL);wifi_event(NULL,WIFI_EVENT,WIFI_EVENT_SCAN_DONE,NULL);fail_at="scan_records";wifi_event(NULL,WIFI_EVENT,WIFI_EVENT_SCAN_DONE,NULL);fail_at=NULL;wifi_event(NULL,WIFI_EVENT,99,NULL);
    reset();atomic_store(&online,true);store_ok=true;store=1;
    assert(refresh_weather() && view.weather.valid);assert(refresh_quote() && network_quote(0,&quote));assert(!download_pack());
    snprintf(pack_url,sizeof pack_url,"https://example.com/cards.json");assert(download_pack() && pack.count==1 && network_card(0,&card));
    calloc_fail=true;assert(!download_pack());
    override_payload="{}";assert(!refresh_weather() && !refresh_quote() && !download_pack());override_payload=NULL;
    const char *http_faults[]={"http_init","http_open","headers","read"};for(unsigned i=0;i<4;i++){fail_at=http_faults[i];assert(!fetch("https://example.com",1024));}fail_at=NULL;
    http_status=503;assert(!fetch("https://example.com",1024));http_status=200;complete=false;assert(!fetch("https://example.com",1024));complete=true;
    assert(!fetch("http://example.com",1024));host_initialized=true;assert(!fetch("https://example.com",1024));host_initialized=false;atomic_store(&online,false);assert(!fetch("https://example.com",1024));atomic_store(&online,true);
    assert(!fetch("https://example.com",strlen(pack_data)));override_payload="";assert(!fetch("https://example.com",1024));override_payload=NULL;
    fail_at="http_open";assert(!refresh_weather() && !refresh_quote() && !download_pack());fail_at=NULL;
    fail_at="save";cache("x",&s,sizeof s);assert(!last_cache_saved);fail_at="commit";cache("x",&s,sizeof s);assert(!last_cache_saved);fail_at=NULL;store_ok=false;cache("x",&s,sizeof s);assert(!last_cache_saved);
    reset();network_command(NET_REFRESH_WEATHER);network_command(NET_REFRESH_QUOTE);network_command(NET_DOWNLOAD_PACK);run_worker();assert(strstr(view.status,"未联网"));
    reset();atomic_store(&online,true);network_command(NET_REFRESH_WEATHER);network_command(NET_REFRESH_QUOTE);network_command(NET_DOWNLOAD_PACK);network_command(NET_CITY_NEXT);network_command(NET_CLEAR_WIFI);run_worker();
    reset();atomic_store(&online,true);string_mode=1;network_command(NET_DOWNLOAD_PACK);override_payload="{}";run_worker();
    reset();atomic_store(&online,true);fail_at="save";network_command(NET_REFRESH_WEATHER);run_worker();
    reset();atomic_store(&online,true);fail_at="nvs";network_command(NET_CITY_NEXT);run_worker();
    reset();network_command(NET_CITY_PREV);max_steps=1;run_worker();assert(city_index==7);
    reset();atomic_store(&ble_connected,true);enqueue(REQ_SCAN,NULL,0);run_worker();reset();enqueue(REQ_SCAN,NULL,0);run_worker();reset();enqueue(REQ_SCAN,NULL,0);fail_at="scan_records";run_worker();
    reset();request_t settings={.type=REQ_SETTINGS,.length=2};snprintf((char *)settings.bytes,sizeof settings.bytes,"https://example.com/cards.json");xQueueSend(requests,&settings,0);run_worker();assert(city_index==2 && pack_url[0]);
    reset();enqueue(999,NULL,0);run_worker();reset();atomic_store(&online,true);fail_at="sntp";run_worker();
    reset();network_command(NET_START_SETUP);max_steps=190;run_worker();assert(!host_initialized);
    reset();atomic_store(&online,true);network_command(NET_START_SETUP);max_steps=190;run_worker();assert(!server);
    assert(requests_made && errors && reports);puts("Network adapter: PASS (BLE lifecycle, credentials queue, HTTPS failures, cache, local setup, retries and deadlines)");return 0;
}
