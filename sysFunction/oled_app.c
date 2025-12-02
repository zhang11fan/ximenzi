/* Licence
* Company: MCUSTUDIO
* Auther: Ahypnis.
* Version: V0.10
* Time: 2025/06/05
* Note:
*/

/*
 * OLED显示模块，负责实时数据显示和空闲界面显示
 * 设计目标：与采样控制低耦合，自动根据采样状态切换显示内容
 * 更新：使用标准化时间接口，确保时间显示正确（24小时制，逐秒递增）
 */

#include "mcu_cmic_gd32f470vet6.h"
#include "rtc_app.h"
#include "sampler_app.h"
#include "selftest_app.h"

// OLED显示模式枚举
typedef enum {
    OLED_MODE_CH0_RAW = 0,    // 显示Ch0原始数据
    OLED_MODE_CH1_RAW,        // 显示Ch1原始数据
    OLED_MODE_CH2_RAW,        // 显示Ch2原始数据
    OLED_MODE_CH0_RATIO,      // 显示Ch0变比后数据
    OLED_MODE_CH1_RATIO,      // 显示Ch1变比后数据
    OLED_MODE_CH2_RATIO,      // 显示Ch2变比后数据
    OLED_MODE_MAX
} oled_display_mode_t;

// 当前显示模式
static oled_display_mode_t current_display_mode = OLED_MODE_CH0_RAW;

void oled_task(void)
{
    static uint8_t last_sec = 0xFF;
    static char last_time[16] = "";
    static char last_voltage[16] = "";
    static int idle_shown = 0;
    static int sampling_display_initialized = 0; // 采样显示初始化标志

    if (sampler_ctrl_is_active()) {
        // 从空闲状态切换到采样状态时，需要清屏并初始化显示
        if (idle_shown) {
            oled_clear();
            idle_shown = 0;
            sampling_display_initialized = 0; // 重置采样显示初始化标志
            // 清空缓存，强制刷新显示
            strcpy(last_time, "");
            strcpy(last_voltage, "");
            last_sec = 0xFF;
        }

        // 获取当前标准时间
        standard_time_t current_time;
        if (rtc_get_current_time(&current_time)) {
            // 初始化采样显示或秒变化时刷新时间显示
            if (!sampling_display_initialized || current_time.second != last_sec) {
                last_sec = current_time.second;

                // 使用标准化时间格式化函数
                char time_str[16];
                rtc_format_time_string(&current_time, time_str, sizeof(time_str));

                // 更新时间显示（初始化时或时间改变时）
                if (!sampling_display_initialized || strcmp(time_str, last_time) != 0) {
                    // 清除第一行，确保没有残留字符
                    oled_printf(0, 0, "                "); // 16个空格清除第一行
                    oled_printf(0, 0, "%s", time_str);
                    strcpy(last_time, time_str);
                }

                sampling_display_initialized = 1; // 标记采样显示已初始化
            }

            // 检查电压数据是否更新（独立于时间更新）
            if (sampler_is_voltage_updated()) {
                char voltage_str[16];
                oled_get_display_data(voltage_str, sizeof(voltage_str));

                // 更新电压显示
                if (strcmp(voltage_str, last_voltage) != 0) {
                    // 清除第二行，确保没有残留字符
                    oled_printf(0, 1, "                "); // 16个空格清除第二行
                    oled_printf(0, 1, "%s", voltage_str);
                    strcpy(last_voltage, voltage_str);
                }
            }
        }
    } else {
        // 系统空闲状态显示
        if (!idle_shown) {
            oled_clear();
            oled_printf(0, 0, "system idle");
            oled_printf(0, 1, "");
            idle_shown = 1;
            sampling_display_initialized = 0; // 重置采样显示初始化标志
            // 清空缓存的显示内容
            strcpy(last_time, "");
            strcpy(last_voltage, "");
            last_sec = 0xFF;
        }
    }
}

// 按键事件处理函数
void oled_on_key_event(uint8_t key_id) {
    switch (key_id) {
        case 5: // 按键5：切换到下一个显示模式
            current_display_mode = (current_display_mode + 1) % OLED_MODE_MAX;
            break;
        case 6: // 按键6：切换到上一个显示模式
            if (current_display_mode == 0) {
                current_display_mode = OLED_MODE_MAX - 1;
            } else {
                current_display_mode--;
            }
            break;
        default:
            break;
    }
    
    // 切换显示模式后清屏并重新显示
    oled_clear();
}

// 获取当前显示模式名称
const char* oled_get_mode_name(oled_display_mode_t mode) {
    switch (mode) {
        case OLED_MODE_CH0_RAW:   return "Ch0 Raw";
        case OLED_MODE_CH1_RAW:   return "Ch1 Raw";
        case OLED_MODE_CH2_RAW:   return "Ch2 Raw";
        case OLED_MODE_CH0_RATIO: return "Ch0 Ratio";
        case OLED_MODE_CH1_RATIO: return "Ch1 Ratio";
        case OLED_MODE_CH2_RATIO: return "Ch2 Ratio";
        default:                   return "Unknown";
    }
}

// 获取当前显示的数据值
void oled_get_display_data(char* data_str, size_t max_len) {
    extern uint16_t adc_value[1];  // ADC采样值
    extern float g_ratio_ch0, g_ratio_ch1, g_ratio_ch2;  // 变比系数
    
    float voltage_base = adc_value[0] * 3.3f / 4095.0f;  // 基础电压
    
    switch (current_display_mode) {
        case OLED_MODE_CH0_RAW:
            snprintf(data_str, max_len, "%.2f V", voltage_base);
            break;
        case OLED_MODE_CH1_RAW:
            snprintf(data_str, max_len, "%.2f V", voltage_base);
            break;
        case OLED_MODE_CH2_RAW:
            snprintf(data_str, max_len, "%.2f V", voltage_base);
            break;
        case OLED_MODE_CH0_RATIO:
            snprintf(data_str, max_len, "%.2f V", voltage_base * g_ratio_ch0);
            break;
        case OLED_MODE_CH1_RATIO:
            snprintf(data_str, max_len, "%.2f V", voltage_base * g_ratio_ch1);
            break;
        case OLED_MODE_CH2_RATIO:
            snprintf(data_str, max_len, "%.2f V", voltage_base * g_ratio_ch2);
            break;
        default:
            snprintf(data_str, max_len, "Error");
            break;
    }
}

void oled_clear(void) {
    OLED_Clear(); // 调用底层清屏
}



// oled_app.h
int oled_printf(uint8_t x, uint8_t y, const char* fmt, ...);

// oled_app.c
#include <stdarg.h>
#include <stdio.h>
int oled_printf(uint8_t x, uint8_t y, const char* fmt, ...) {
    char buf[32];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    OLED_ShowStr(x, y, buf, 8); // 使用正确的OLED显示函数，字体大小为8
    return 0;
}
