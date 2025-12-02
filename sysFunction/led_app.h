#ifndef __LED_APP_H__
#define __LED_APP_H__

#include <stdint.h>

// LED应用层初始化接口
void led_app_init(void);

// LED控制和任务接口
void led_disp(uint8_t *ucLed);
void led_task(void);

#endif
