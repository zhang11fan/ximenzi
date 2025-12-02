#ifndef __RTC_APP_H_
#define __RTC_APP_H_

#include "stdint.h"
#include "stdbool.h"
#include "stddef.h"  // for size_t

// 标准时间结构体定义（十进制格式，符合常识）
typedef struct {
    uint16_t year;      // 完整年份，如2025
    uint8_t month;      // 月份：1-12
    uint8_t day;        // 日期：1-31
    uint8_t hour;       // 小时：0-23（24小时制）
    uint8_t minute;     // 分钟：0-59
    uint8_t second;     // 秒：0-59
    uint8_t day_of_week; // 星期：1-7（1=周一，7=周日）
} standard_time_t;

// RTC应用层接口函数
void rtc_task(void);

// 时间获取接口（低耦合设计）
bool rtc_get_current_time(standard_time_t* time);

// 时间设置接口（可扩展）
bool rtc_set_current_time(const standard_time_t* time);

// 时间格式化接口（便于显示）
void rtc_format_time_string(const standard_time_t* time, char* buffer, size_t buffer_size);
void rtc_format_date_string(const standard_time_t* time, char* buffer, size_t buffer_size);

// 时间有效性检查（增强健壮性）
bool rtc_is_time_valid(const standard_time_t* time);

// 兼容性接口（便于旧代码迁移）
standard_time_t* rtc_get_current_time_ptr(void);

#endif /* __RTC_APP_H_ */
