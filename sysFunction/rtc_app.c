/*
 * RTC时钟模块，负责获取和更新当前时间
 * 设计目标：提供标准化的时间接口，支持BCD到十进制转换，确保时间显示正确
 * 采用低耦合设计，便于扩展和维护
 */
#include "mcu_cmic_gd32f470vet6.h"
#include "rtc_app.h"
#include <stdio.h>
#include <string.h>

extern rtc_parameter_struct rtc_initpara; // 底层RTC参数（BCD格式）

// 静态全局变量，存储当前标准时间
static standard_time_t current_time = {0};
static bool time_initialized = false;

// ================= 内部工具函数 =================

/**
 * @brief BCD转十进制
 * @param bcd BCD编码的值
 * @return 十进制值
 */
static uint8_t bcd_to_decimal(uint8_t bcd)
{
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}

/**
 * @brief 十进制转BCD
 * @param decimal 十进制值
 * @return BCD编码的值
 */
static uint8_t decimal_to_bcd(uint8_t decimal)
{
    return ((decimal / 10) << 4) | (decimal % 10);
}

/**
 * @brief 将底层RTC参数转换为标准时间格式
 * @param rtc_param 底层RTC参数（BCD格式）
 * @param std_time 输出的标准时间格式
 */
static void convert_rtc_to_standard_time(const rtc_parameter_struct* rtc_param, standard_time_t* std_time)
{
    if (!rtc_param || !std_time) return;

    std_time->year = 2000 + bcd_to_decimal(rtc_param->year);
    std_time->month = bcd_to_decimal(rtc_param->month);
    std_time->day = bcd_to_decimal(rtc_param->date);
    std_time->hour = bcd_to_decimal(rtc_param->hour);
    std_time->minute = bcd_to_decimal(rtc_param->minute);
    std_time->second = bcd_to_decimal(rtc_param->second);
    std_time->day_of_week = rtc_param->day_of_week;

    // 确保时间值在有效范围内
    if (std_time->hour > 23) std_time->hour = 23;
    if (std_time->minute > 59) std_time->minute = 59;
    if (std_time->second > 59) std_time->second = 59;
    if (std_time->month < 1) std_time->month = 1;
    if (std_time->month > 12) std_time->month = 12;
    if (std_time->day < 1) std_time->day = 1;
    if (std_time->day > 31) std_time->day = 31;
}

/**
 * @brief 将标准时间格式转换为底层RTC参数
 * @param std_time 标准时间格式
 * @param rtc_param 输出的底层RTC参数（BCD格式）
 */
static void convert_standard_time_to_rtc(const standard_time_t* std_time, rtc_parameter_struct* rtc_param)
{
    if (!std_time || !rtc_param) return;

    rtc_param->year = decimal_to_bcd(std_time->year - 2000);
    rtc_param->month = decimal_to_bcd(std_time->month);
    rtc_param->date = decimal_to_bcd(std_time->day);
    rtc_param->hour = decimal_to_bcd(std_time->hour);
    rtc_param->minute = decimal_to_bcd(std_time->minute);
    rtc_param->second = decimal_to_bcd(std_time->second);
    rtc_param->day_of_week = std_time->day_of_week;
}

// ================= 公共接口函数 =================

/**
 * @brief RTC任务，周期调用，更新全局时间变量
 * 这是原有的接口，保持兼容性
 */
void rtc_task(void)
{
    rtc_current_time_get(&rtc_initpara); // 获取底层RTC时间
    convert_rtc_to_standard_time(&rtc_initpara, &current_time); // 转换为标准格式
    time_initialized = true;
}

/**
 * @brief 获取当前标准时间
 * @param time 输出时间结构体指针
 * @return true 成功，false 失败
 */
bool rtc_get_current_time(standard_time_t* time)
{
    if (!time) return false;

    // 如果时间未初始化，先更新一次
    if (!time_initialized) {
        rtc_task();
    }

    *time = current_time;
    return true;
}

/**
 * @brief 设置当前时间
 * @param time 要设置的时间结构体指针
 * @return true 成功，false 失败
 */
bool rtc_set_current_time(const standard_time_t* time)
{
    if (!time || !rtc_is_time_valid(time)) return false;

    rtc_parameter_struct rtc_param;
    convert_standard_time_to_rtc(time, &rtc_param);

    // 设置其他必要的RTC参数
    extern uint16_t prescaler_a, prescaler_s;
    rtc_param.factor_asyn = prescaler_a;
    rtc_param.factor_syn = prescaler_s;
    rtc_param.display_format = RTC_24HOUR;
    rtc_param.am_pm = RTC_AM;

    // 调用底层RTC设置函数
    if (rtc_init(&rtc_param) == SUCCESS) {
        current_time = *time;
        time_initialized = true;
        return true;
    }

    return false;
}

/**
 * @brief 格式化时间字符串（HH:MM:SS）
 * @param time 时间结构体指针
 * @param buffer 输出缓冲区
 * @param buffer_size 缓冲区大小
 */
void rtc_format_time_string(const standard_time_t* time, char* buffer, size_t buffer_size)
{
    if (!time || !buffer || buffer_size < 9) return; // "HH:MM:SS\0" 需要9字节

    snprintf(buffer, buffer_size, "%02d:%02d:%02d",
             time->hour, time->minute, time->second);
}

/**
 * @brief 格式化日期字符串（YYYY-MM-DD）
 * @param time 时间结构体指针
 * @param buffer 输出缓冲区
 * @param buffer_size 缓冲区大小
 */
void rtc_format_date_string(const standard_time_t* time, char* buffer, size_t buffer_size)
{
    if (!time || !buffer || buffer_size < 11) return; // "YYYY-MM-DD\0" 需要11字节

    snprintf(buffer, buffer_size, "%04d-%02d-%02d",
             time->year, time->month, time->day);
}

/**
 * @brief 检查时间有效性
 * @param time 时间结构体指针
 * @return true 有效，false 无效
 */
bool rtc_is_time_valid(const standard_time_t* time)
{
    if (!time) return false;

    // 检查年份范围（2000-2099）
    if (time->year < 2000 || time->year > 2099) return false;

    // 检查月份范围（1-12）
    if (time->month < 1 || time->month > 12) return false;

    // 检查小时范围（0-23）
    if (time->hour > 23) return false;

    // 检查分钟范围（0-59）
    if (time->minute > 59) return false;

    // 检查秒范围（0-59）
    if (time->second > 59) return false;

    // 检查日期范围（1-31，简化检查）
    if (time->day < 1 || time->day > 31) return false;

    // 更精确的日期检查（考虑每月天数）
    uint8_t days_in_month[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    // 闰年2月有29天
    if (time->month == 2) {
        bool is_leap = ((time->year % 4 == 0) && (time->year % 100 != 0)) || (time->year % 400 == 0);
        if (is_leap && time->day > 29) return false;
        if (!is_leap && time->day > 28) return false;
    } else {
        if (time->day > days_in_month[time->month - 1]) return false;
    }

    // 检查星期范围（1-7）
    if (time->day_of_week < 1 || time->day_of_week > 7) return false;

    return true;
}

// ================= 兼容性接口 =================

/**
 * @brief 获取当前时间的全局变量访问接口（兼容旧代码）
 * 注意：这个函数返回的是转换后的标准时间，不是原始的BCD格式
 */
standard_time_t* rtc_get_current_time_ptr(void)
{
    if (!time_initialized) {
        rtc_task();
    }
    return &current_time;
}
