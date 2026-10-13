#include "host_stubs.h"
esp_err_t bsp_audio_init(void);
esp_err_t bsp_audio_set_format(uint32_t,uint8_t,uint8_t);
esp_err_t bsp_audio_write(const void *,size_t);
esp_err_t bsp_audio_sleep(void);
esp_err_t bsp_audio_wake(void);
void bsp_audio_set_volume(uint8_t);
