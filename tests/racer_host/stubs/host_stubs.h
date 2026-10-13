#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERROR_CHECK(x) do { if((x)!=ESP_OK) abort(); } while(0)
extern unsigned test_logs;
#define ESP_LOGE(tag,...) ((void)(tag),(void)++test_logs)
#define ESP_LOGW(tag,...) ((void)(tag),(void)++test_logs)
static inline void test_log_info(const char *format,...) { (void)format;++test_logs; }
#define ESP_LOGI(tag,...) ((void)(tag),test_log_info(__VA_ARGS__))
#define BSP_LCD_W 240
#define BSP_LCD_H 320
typedef enum { BSP_BTN_UP, BSP_BTN_DOWN, BSP_BTN_OK } bsp_btn_t;
typedef enum { BSP_BTN_PRESS,BSP_BTN_CLICK,BSP_BTN_DOUBLE,BSP_BTN_LONG,BSP_BTN_RELEASE } bsp_btn_ev_t;
typedef void (*bsp_btn_cb_t)(bsp_btn_t,bsp_btn_ev_t,void *);
typedef void *QueueHandle_t;
typedef void *TaskHandle_t;
typedef unsigned TickType_t;
#define pdTRUE 1
#define pdPASS 1
#define pdMS_TO_TICKS(x) (x)
esp_err_t bsp_display_init(void);
void bsp_display_backlight(uint8_t);
struct _lv_display_t *bsp_lvgl_init(void);
bool bsp_lvgl_lock(int);
void bsp_lvgl_unlock(void);
esp_err_t bsp_button_init(bsp_btn_cb_t,void *);
int bsp_button_read_mv(void);
esp_err_t bsp_battery_init(void);
int bsp_battery_soc(void);
QueueHandle_t xQueueCreate(unsigned,unsigned);
int xQueueSend(QueueHandle_t,const void *,unsigned);
int xQueueReceive(QueueHandle_t,void *,unsigned);
int xQueueOverwrite(QueueHandle_t,const void *);
int xTaskCreate(void (*)(void *),const char *,unsigned,void *,unsigned,TaskHandle_t *);
void vTaskDelete(TaskHandle_t);
void vTaskDelay(unsigned);
int64_t esp_timer_get_time(void);
uint32_t esp_random(void);
