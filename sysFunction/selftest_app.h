#ifndef __SELFTEST_APP_H__
#define __SELFTEST_APP_H__

#include "gd32f4xx_rtc.h"  // 包含RTC相关类型定义

#ifdef __cplusplus
extern "C" {
#endif

void selftest_run(void);
void set_device_id(const char *device_id);
void rtc_config_from_string(const char *timestr);
void rtc_show_now(void);
void config_read_from_sdcard(void);
void config_save_to_flash(void);
void config_read_from_flash(void);

// 新增：保存配置到TF卡
void config_save_to_sdcard(void);

// RTC相关函数声明
int rtc_parse_time_string(const char *str, rtc_parameter_struct *out);
int rtc_set_time(const rtc_parameter_struct *param);
void rtc_status_check(void);

// 设备ID全局变量声明
extern char g_device_id[32];

// 变比全局变量声明
extern float g_ratio_ch0;
extern float g_ratio_ch1;
extern float g_ratio_ch2;

// 阈值全局变量声明
extern float g_limit_ch0;
extern float g_limit_ch1;
extern float g_limit_ch2;

// 配置显示管理接口（可扩展设计）
void config_save_to_flash_ex(int silent);  // 扩展保存接口，支持静默模式
void ratio_cmd_handler(void);
void ratio_input_handler(const char *input);
int is_ratio_wait_input(void);
void limit_cmd_handler(void);
void limit_input_handler(const char *input);
int is_limit_wait_input(void);
void sampling_start(void);
void sampling_stop(void);
void sampling_periodic_task(void);
int is_sampling_active(void);
void sampling_cycle_adjust(int idx);

#ifdef __cplusplus
}
#endif

#endif // __SELFTEST_APP_H__
