#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1
#define ESP_ERR_INVALID_STATE 2
#define pdTRUE 1
#define pdPASS 1
#define portMAX_DELAY 0xffffffffu
#define pdMS_TO_TICKS(x) (x)
#define MALLOC_CAP_8BIT 1
static inline void log_stub(const char *format,...) {(void)format;}
#define ESP_LOGI(tag,...) ((void)(tag),log_stub(__VA_ARGS__))
#define ESP_LOGW(tag,...) ((void)(tag),log_stub(__VA_ARGS__))
typedef void *QueueHandle_t;
typedef void *SemaphoreHandle_t;
QueueHandle_t xQueueCreate(unsigned,unsigned);
int xQueueSend(QueueHandle_t,const void *,unsigned);
int xQueueReceive(QueueHandle_t,void *,unsigned);
SemaphoreHandle_t xSemaphoreCreateBinary(void);
SemaphoreHandle_t xSemaphoreCreateMutex(void);
int xSemaphoreTake(SemaphoreHandle_t,unsigned);
int xSemaphoreGive(SemaphoreHandle_t);
int xTaskCreate(void (*)(void *),const char *,unsigned,void *,unsigned,void *);
void vTaskDelete(void *);
int64_t esp_timer_get_time(void);
uint32_t esp_random(void);
size_t esp_get_free_heap_size(void);
size_t heap_caps_get_largest_free_block(unsigned);
typedef const char *esp_event_base_t;
#define WIFI_EVENT "wifi"
#define IP_EVENT "ip"
enum {WIFI_EVENT_STA_DISCONNECTED=1,WIFI_EVENT_SCAN_DONE,IP_EVENT_STA_GOT_IP};
#define ESP_EVENT_ANY_ID -1
typedef struct {uint32_t addr;} ip4_addr_t;
#define IPSTR "%u.%u.%u.%u"
#define IP2STR(p) ((p)->addr&255),(((p)->addr>>8)&255),(((p)->addr>>16)&255),(((p)->addr>>24)&255)
typedef struct {struct {ip4_addr_t ip;} ip_info;} ip_event_got_ip_t;
typedef struct {int rssi;uint8_t ssid[33];} wifi_ap_record_t;
typedef struct {int rssi;uint8_t ssid[33];} esp_blufi_ap_record_t;
typedef struct {struct {uint8_t ssid[32],password[64];} sta;} wifi_config_t;
typedef struct {int unused;} wifi_init_config_t,wifi_scan_config_t;
#define WIFI_INIT_CONFIG_DEFAULT() (wifi_init_config_t){0}
enum {WIFI_MODE_STA,WIFI_IF_STA,WIFI_STORAGE_FLASH,WIFI_STORAGE_RAM};
esp_err_t esp_wifi_scan_get_ap_records(uint16_t *,wifi_ap_record_t *);
esp_err_t esp_wifi_scan_start(const wifi_scan_config_t *,bool);
esp_err_t esp_wifi_disconnect(void);
esp_err_t esp_wifi_connect(void);
esp_err_t esp_wifi_get_config(int,wifi_config_t *);
esp_err_t esp_wifi_set_config(int,const wifi_config_t *);
esp_err_t esp_wifi_init(const wifi_init_config_t *);
esp_err_t esp_wifi_set_storage(int);
esp_err_t esp_wifi_set_mode(int);
esp_err_t esp_wifi_start(void);
esp_err_t esp_netif_init(void);
esp_err_t esp_event_loop_create_default(void);
void *esp_netif_create_default_wifi_sta(void);
esp_err_t esp_event_handler_register(esp_event_base_t,int,void (*)(void *,esp_event_base_t,int32_t,void *),void *);
typedef unsigned nvs_handle_t;
#define NVS_READWRITE 1
esp_err_t nvs_open(const char *,int,nvs_handle_t *);
esp_err_t nvs_get_u32(nvs_handle_t,const char *,uint32_t *);
esp_err_t nvs_set_u32(nvs_handle_t,const char *,uint32_t);
esp_err_t nvs_get_str(nvs_handle_t,const char *,char *,size_t *);
esp_err_t nvs_set_str(nvs_handle_t,const char *,const char *);
esp_err_t nvs_get_blob(nvs_handle_t,const char *,void *,size_t *);
esp_err_t nvs_set_blob(nvs_handle_t,const char *,const void *,size_t);
esp_err_t nvs_commit(nvs_handle_t);
typedef struct {bool start;const char *servers[2];} esp_sntp_config_t;
#define ESP_SNTP_SERVER_LIST(...) {__VA_ARGS__}
#define ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(n,list) {.start=true,.servers=list}
esp_err_t esp_netif_sntp_init(const esp_sntp_config_t *);
esp_err_t esp_netif_sntp_start(void);
typedef int esp_blufi_sta_conn_state_t;
enum {ESP_BLUFI_STA_CONN_FAIL,ESP_BLUFI_STA_CONN_SUCCESS,ESP_BLUFI_WIFI_SCAN_FAIL,ESP_BLUFI_INIT_SECURITY_ERROR,ESP_BLUFI_DATA_FORMAT_ERROR};
typedef enum {ESP_BLUFI_EVENT_INIT_FINISH,ESP_BLUFI_EVENT_BLE_CONNECT,ESP_BLUFI_EVENT_BLE_DISCONNECT,ESP_BLUFI_EVENT_RECV_STA_SSID,ESP_BLUFI_EVENT_RECV_STA_PASSWD,ESP_BLUFI_EVENT_REQ_CONNECT_TO_AP,ESP_BLUFI_EVENT_GET_WIFI_STATUS,ESP_BLUFI_EVENT_GET_WIFI_LIST,ESP_BLUFI_EVENT_REQ_DISCONNECT_FROM_AP,ESP_BLUFI_EVENT_DEAUTHENTICATE_STA,ESP_BLUFI_EVENT_RECV_SLAVE_DISCONNECT_BLE,ESP_BLUFI_EVENT_OTHER} esp_blufi_cb_event_t;
typedef struct {struct {uint8_t *ssid;unsigned ssid_len;} sta_ssid;struct {uint8_t *passwd;unsigned passwd_len;} sta_passwd;} esp_blufi_cb_param_t;
typedef struct {void (*event_cb)(esp_blufi_cb_event_t,esp_blufi_cb_param_t *);void (*negotiate_data_handler)(uint8_t *,int,uint8_t **,int *,bool *);int (*encrypt_func)(uint8_t,uint8_t *,int);int (*decrypt_func)(uint8_t,uint8_t *,int);uint16_t (*checksum_func)(uint8_t,uint8_t *,int);} esp_blufi_callbacks_t;
esp_err_t esp_blufi_register_callbacks(const esp_blufi_callbacks_t *);
int esp_blufi_profile_init(void);
void esp_blufi_profile_deinit(void);
void esp_blufi_adv_start_with_name(const char *);
void esp_blufi_adv_stop(void);
void esp_blufi_disconnect(void);
void esp_blufi_send_error_info(int);
void esp_blufi_send_wifi_conn_report(int,int,int,void *);
void esp_blufi_send_wifi_list(unsigned,esp_blufi_ap_record_t *);
int esp_blufi_gatt_svr_init(void);
void esp_blufi_gatt_svr_deinit(void);
void esp_blufi_gatt_svr_register_cb(void *,void *);
void esp_blufi_btc_init(void);
void esp_blufi_btc_deinit(void);
extern struct host_cfg {void (*reset_cb)(int);void (*sync_cb)(void);void (*gatts_register_cb)(void *,void *);} ble_hs_cfg;
int nimble_port_init(void);
int nimble_port_stop(void);
void nimble_port_deinit(void);
void nimble_port_run(void);
void nimble_port_freertos_deinit(void);
int esp_nimble_enable(void (*)(void *));
int ble_svc_gap_device_name_set(const char *);
typedef void *esp_http_client_handle_t;
typedef struct {const char *url;int timeout_ms;int (*crt_bundle_attach)(void *);int buffer_size,buffer_size_tx;bool disable_auto_redirect;} esp_http_client_config_t;
int esp_crt_bundle_attach(void *);
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t *);
int esp_http_client_open(esp_http_client_handle_t,int);
int64_t esp_http_client_fetch_headers(esp_http_client_handle_t);
int esp_http_client_get_status_code(esp_http_client_handle_t);
int esp_http_client_read(esp_http_client_handle_t,char *,int);
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t);
void esp_http_client_close(esp_http_client_handle_t);
void esp_http_client_cleanup(esp_http_client_handle_t);
typedef void *httpd_handle_t;
typedef struct {size_t content_len;const char *payload;size_t position;} httpd_req_t;
typedef struct {int stack_size,max_open_sockets;bool lru_purge_enable;} httpd_config_t;
#define HTTPD_DEFAULT_CONFIG() (httpd_config_t){0}
#define HTTPD_RESP_USE_STRLEN -1
#define HTTPD_400_BAD_REQUEST 400
enum {HTTP_GET,HTTP_POST};
typedef struct {const char *uri;int method;esp_err_t (*handler)(httpd_req_t *);} httpd_uri_t;
int httpd_start(httpd_handle_t *,const httpd_config_t *);
int httpd_stop(httpd_handle_t);
int httpd_register_uri_handler(httpd_handle_t,const httpd_uri_t *);
int httpd_resp_set_type(httpd_req_t *,const char *);
int httpd_resp_send(httpd_req_t *,const char *,int);
int httpd_resp_sendstr(httpd_req_t *,const char *);
int httpd_resp_send_err(httpd_req_t *,int,const char *);
int httpd_req_recv(httpd_req_t *,char *,size_t);
