// 采样控制模块，实现采样启停、周期调整、数据输出、报警等功能
// 设计目标：低耦合、易扩展、接口统一，便于后续维护
#include "sampler_app.h"
#include "adc_app.h"      // ADC采样接口
#include "oled_app.h"     // OLED显示接口
#include "led_app.h"      // LED控制接口
#include "rtc_app.h"      // RTC时钟接口
#include "usart_app.h"    // 串口输出接口
#include "gd32f4xx_rtc.h"
#include "mcu_cmic_gd32f470vet6.h"
#include <stdio.h>
#include <string.h>

// 外部变量声明（来自selftest_app.c）
extern float g_limit;  // 可配置的超限阈值
extern float g_ratio;  // 可配置的变比值
extern char g_device_id[32];  // 可配置的设备ID（存储在Flash中）

// 新增：3通道变比变量声明
extern float g_ratio_ch0, g_ratio_ch1, g_ratio_ch2;

// 采样状态与参数
static bool sampler_active = false;           // 采样是否激活
static sampler_cycle_t sampler_cycle = SAMPLER_CYCLE_5S; // 当前采样周期
static uint32_t sampler_tick = 0;            // 采样定时计数
static uint32_t led1_blink_tick = 0;         // LED1闪烁计数
extern uint16_t adc_value[1];                // ADC采样值
extern rtc_parameter_struct rtc_initpara;     // RTC时间参数
extern uint8_t ucLed[2];                     // LED状态
void led_disp(uint8_t *ucLed);               // LED显示函数

// 采样数据输出格式状态（普通/HEX）
static sampler_output_format_t sampler_output_format = SAMPLER_OUTPUT_NORMAL;

// 获取当前采样电压（单位：V，应用变比值）
static float sampler_get_voltage(void) {
    // 基础电压：ADC值转换为实际电压
    float base_voltage = adc_value[0] * 3.3f / 4095.0f;

    // 应用变比值：最终电压 = 基础电压 × 变比值
    float final_voltage = base_voltage * g_ratio;

    return final_voltage;
}
// 采样数据状态（供OLED模块查询）
static float current_voltage = 0.0f;
static bool voltage_updated = false;
static bool over_limit_status = false;

// 获取当前采样电压（供外部模块查询）
float sampler_get_current_voltage(void) {
    return current_voltage;
}

// 检查电压数据是否已更新（供OLED模块查询）
bool sampler_is_voltage_updated(void) {
    bool updated = voltage_updated;
    voltage_updated = false; // 读取后清除标志
    return updated;
}

// 检查当前是否超限（供外部模块查询）
bool sampler_is_over_limit(void) {
    return over_limit_status;
}

// 获取当前限制阈值（供外部模块查询）
float sampler_get_limit_threshold(void) {
    return g_limit;
}
// 串口输出采样数据
static void sampler_uart_send(const char* str) {
    my_printf(DEBUG_USART, "%s\r\n", str);
}
// 获取当前日期时间字符串（YYYY-MM-DD HH:MM:SS）- 使用标准时间接口
static void sampler_get_datetime(char* buf, size_t len) {
    standard_time_t current_time;
    if (rtc_get_current_time(&current_time)) {
        snprintf(buf, len, "%04d-%02d-%02d %02d:%02d:%02d",
                 current_time.year, current_time.month, current_time.day,
                 current_time.hour, current_time.minute, current_time.second);
    } else {
        snprintf(buf, len, "2025-01-01 00:00:00"); // 默认值
    }
}

// 获取当前时间字符串（hh:mm:ss）- 公共接口，供其他模块使用
void sampler_get_time_string(char* buf, size_t len) {
    standard_time_t current_time;
    if (rtc_get_current_time(&current_time)) {
        rtc_format_time_string(&current_time, buf, len);
    } else {
        snprintf(buf, len, "00:00:00"); // 默认值
    }
}

// 获取当前日期时间字符串（YYYY-MM-DD HH:MM:SS）- 公共接口
void sampler_get_datetime_string(char* buf, size_t len) {
    sampler_get_datetime(buf, len);
}
// 持久化采样周期（预留，便于后续扩展）
static void sampler_save_cycle(sampler_cycle_t cycle) {
    (void)cycle;
}

// 辅助函数：从Flash读取设备ID（实际从Flash存储中读取）
static void read_device_id(char* buf, size_t len) {
    // 从Flash中读取设备ID，如果Flash中没有则使用默认值
    strncpy(buf, g_device_id, len - 1);
    buf[len - 1] = '\0'; // 确保字符串结束
}

// 初始化采样控制器，系统上电时调用
void sampler_ctrl_init(void) {
    // 1.1 串口打印系统初始化信息
    sampler_uart_send("====system init====\r\n");
    // 1.2 读取设备ID并打印
    char device_id[32];
    read_device_id(device_id, sizeof(device_id));
    char id_msg[64];
    snprintf(id_msg, sizeof(id_msg), "Device_ID:%s\r\n", device_id);
    sampler_uart_send(id_msg);
    // 1.3 打印系统就绪
    sampler_uart_send("====system ready====\r\n");
    // 1.4 初始化采样状态（确保采样未激活，LED2熄灭）
    sampler_active = false;           // 明确设置采样为非激活状态
    sampler_cycle = SAMPLER_CYCLE_5S;
    sampler_tick = 0;
    led1_blink_tick = 0;
    current_voltage = 0.0f;
    voltage_updated = false;
    over_limit_status = false;        // 明确设置超限状态为false
    ucLed[0] = 0;                     // LED1熄灭
    ucLed[1] = 0;                     // LED2熄灭（重要：避免上电时误亮）
    led_disp(ucLed);                  // 立即应用LED状态到硬件

    // 1.5 输出初始化完成信息
    sampler_uart_send("Sampling system initialized (inactive)\r\n");
}

// 静默初始化采样控制器（不输出系统信息，仅初始化状态）
void sampler_ctrl_init_silent(void) {
    // 初始化采样状态（确保采样未激活，LED2熄灭）
    sampler_active = false;           // 明确设置采样为非激活状态
    sampler_cycle = SAMPLER_CYCLE_5S;
    sampler_tick = 0;
    led1_blink_tick = 0;
    current_voltage = 0.0f;
    voltage_updated = false;
    over_limit_status = false;        // 明确设置超限状态为false
    ucLed[0] = 0;                     // LED1熄灭
    ucLed[1] = 0;                     // LED2熄灭（重要：避免上电时误亮）
    led_disp(ucLed);                  // 立即应用LED状态到硬件
}
// 启动采样，LED1亮，OLED显示数据，串口提示
void sampler_ctrl_start(void) {
    if (!sampler_active) {
        sampler_active = true;
        sampler_tick = 0;
        led1_blink_tick = 0;
        // 移除多余的调试信息，只保留必要的启动确认
        ucLed[0] = 1;
        led_disp(ucLed);
        // 采样激活时更新电压数据
        current_voltage = sampler_get_voltage();
        voltage_updated = true;
    }
}
// 停止采样，LED熄灭，OLED idle，串口提示
void sampler_ctrl_stop(void) {
    if (sampler_active) {
        sampler_active = false;
        // 移除多余的调试信息，只保留必要的停止确认
        ucLed[0] = 0;
        ucLed[1] = 0;
        led_disp(ucLed);
        // 停止采样时清除电压数据和超限状态
        current_voltage = 0.0f;
        voltage_updated = false;
        over_limit_status = false;
    }
}
// 切换采样启停状态
void sampler_ctrl_toggle(void) {
    if (sampler_active) sampler_ctrl_stop();
    else sampler_ctrl_start();
}
// 设置采样周期，变更后串口提示
void sampler_ctrl_set_cycle(sampler_cycle_t cycle) {
    if (sampler_cycle != cycle) {
        sampler_cycle = cycle;
        sampler_save_cycle(cycle);
        // 移除多余的调试信息
    }
}
// 切换采样数据输出格式（hide/unhide）
void sampler_ctrl_set_output_format(sampler_output_format_t fmt) {
    sampler_output_format = fmt;
}
// 查询当前采样数据输出格式
sampler_output_format_t sampler_ctrl_get_output_format(void) {
    return sampler_output_format;
}
// HEX编码采样数据（Unix时间戳+电压高低字节，超限加*）
static void sampler_encode_hex(uint32_t unix_ts, float voltage, char* out, size_t out_len, bool over_limit) {
    // 时间戳4字节
    uint8_t ts_bytes[4];
    ts_bytes[0] = (unix_ts >> 24) & 0xFF;
    ts_bytes[1] = (unix_ts >> 16) & 0xFF;
    ts_bytes[2] = (unix_ts >> 8) & 0xFF;
    ts_bytes[3] = unix_ts & 0xFF;
    // 电压整数部分2字节，小数部分2字节
    uint16_t v_int = (uint16_t)voltage;
    uint16_t v_frac = (uint16_t)((voltage - v_int) * 65536.0f);
    // 组包为HEX字符串
    snprintf(out, out_len, "%02X%02X%02X%02X%04X%04X%s\r\n",
        ts_bytes[0], ts_bytes[1], ts_bytes[2], ts_bytes[3],
        v_int, v_frac, over_limit ? "*" : "");
}
// 获取Unix时间戳（简化实现，适合嵌入式）
static uint32_t sampler_get_unix_timestamp(void) {
    uint32_t year = rtc_initpara.year + 2000;
    uint32_t mon = rtc_initpara.month;
    uint32_t day = rtc_initpara.date;
    uint32_t hour = rtc_initpara.hour;
    uint32_t min = rtc_initpara.minute;
    uint32_t sec = rtc_initpara.second;
    // 近似计算天数
    uint32_t days = (year-1970)*365 + ((year-1969)/4) + (mon-1)*30 + (day-1);
    return days*86400 + hour*3600 + min*60 + sec;
}
// 采样调度函数，需周期调用，负责LED闪烁、定时采样、数据输出
void sampler_ctrl_periodic(void) {
    if (sampler_active) {
        // LED1 1s闪烁
        led1_blink_tick += 10;
        if (led1_blink_tick >= 1000) {
            ucLed[0] = !ucLed[0];
            led_disp(ucLed);
            led1_blink_tick = 0;
        }
        sampler_tick += 10;
        if (sampler_tick >= sampler_cycle * 1000) {
            sampler_tick = 0;
            float voltage = sampler_get_voltage();
            current_voltage = voltage; // 更新当前电压
            voltage_updated = true;    // 标记电压已更新

            char datetime_str[32];
            sampler_get_datetime(datetime_str, sizeof(datetime_str));
            char buf[128];
            bool over_limit = voltage > g_limit;  // 使用可配置的limit变量
            over_limit_status = over_limit;       // 更新超限状态

            if (sampler_output_format == SAMPLER_OUTPUT_HIDE) {
                // 输出HEX编码
                uint32_t unix_ts = sampler_get_unix_timestamp();
                sampler_encode_hex(unix_ts, voltage, buf, sizeof(buf), over_limit);
                sampler_uart_send(buf);
            } else {
                // 普通文本输出，按照新要求的格式：时间+3通道数据
                float ch0_voltage = voltage * g_ratio_ch0;
                float ch1_voltage = voltage * g_ratio_ch1;
                float ch2_voltage = voltage * g_ratio_ch2;
                
                snprintf(buf, sizeof(buf), "report:%s ch0=%.2f,ch1=%.2f,ch2=%.2f\r\n",
                         datetime_str, ch0_voltage, ch1_voltage, ch2_voltage);
                sampler_uart_send(buf);
                
                // LED状态控制（简化版）
                if (over_limit) {
                    ucLed[1] = 1;  // 点亮LED2
                } else {
                    ucLed[1] = 0;  // 熄灭LED2
                }
                led_disp(ucLed);
            }
        }
    } else {
        // 采样未激活时，确保所有LED熄灭
        ucLed[0] = 0;  // LED1熄灭
        ucLed[1] = 0;  // LED2熄灭（重要：非采样状态下LED2必须熄灭）
        led_disp(ucLed);
        // 清除超限状态，避免误判
        over_limit_status = false;
    }
}
// 查询采样是否激活
bool sampler_ctrl_is_active(void) {
    return sampler_active;
}
// 串口命令入口，支持start/stop/hide/unhide等
void sampler_ctrl_uart_cmd(const char* cmd) {
    if (strcmp(cmd, "start") == 0) {
        sampler_ctrl_start();
    } else if (strcmp(cmd, "stop") == 0) {
        sampler_ctrl_stop();
    } else if (strcmp(cmd, "hide") == 0) {
        sampler_ctrl_set_output_format(SAMPLER_OUTPUT_HIDE);
        // 去掉提示信息，直接切换到HEX加密模式
    } else if (strcmp(cmd, "unhide") == 0) {
        sampler_ctrl_set_output_format(SAMPLER_OUTPUT_NORMAL);
        // 去掉提示信息，直接切换到普通模式
    }
}
// 按键事件入口，按键ID对应不同采样控制
void sampler_ctrl_key_event(uint8_t key_id) {
    switch (key_id) {
        case 1:
            sampler_ctrl_toggle();
            break;
        case 2:
            sampler_ctrl_set_cycle(SAMPLER_CYCLE_5S);
            break;
        case 3:
            sampler_ctrl_set_cycle(SAMPLER_CYCLE_10S);
            break;
        case 4:
            sampler_ctrl_set_cycle(SAMPLER_CYCLE_15S);
            break;
        default:
            break;
    }
}
