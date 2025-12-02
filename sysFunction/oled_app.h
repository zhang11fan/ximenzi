#ifndef __OLED_APP_H__
#define __OLED_APP_H__

#include "stdint.h"

#ifdef __cplusplus
extern "C" {
#endif

int oled_printf(uint8_t x, uint8_t y, const char *format, ...);
void oled_task(void);
void oled_clear(void);
void oled_idle_display(void);

// 新增的OLED显示控制函数
void oled_on_key_event(uint8_t key_id);
const char* oled_get_mode_name(uint8_t mode);
void oled_get_display_data(char* data_str, size_t max_len);

/* CUSTOM EDIT */

#ifdef __cplusplus
}
#endif

#endif


