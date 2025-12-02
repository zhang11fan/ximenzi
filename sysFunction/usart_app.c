/*
 * 串口通信模块，负责与上位机/外部设备的数据交互
 * 设计目标：支持命令解析、数据输出，接口简洁
 */
#include "mcu_cmic_gd32f470vet6.h"
#include "selftest_app.h"
#include "sampler_app.h"
#include "protocol_bin.h"
#include <ctype.h>
#include <string.h>
#include <stdio.h>

// 外部变量声明
extern float g_ratio_ch0, g_ratio_ch1, g_ratio_ch2, g_ratio;

__IO uint16_t tx_count = 0;      // 发送计数器
__IO uint8_t rx_flag = 0;        // 接收标志
uint8_t uart_dma_buffer[1024] = {0}; // 接收缓冲区，增加大小以支持长命令

// RTC配置等待标志
static int g_rtc_wait_input = 0;

// set_ratio 命令分段累积解析状态
static int g_ratio_accum_active = 0;
static char g_ratio_accum_buf[160];
static size_t g_ratio_accum_len = 0;

// set_limit 命令分段累积解析状态
static int g_limit_accum_active = 0;
static char g_limit_accum_buf[160];
static size_t g_limit_accum_len = 0;

// 安全追加到累积缓冲，自动剔除回车换行
static void append_to_ratio_accum(const char* src)
{
    if (!src) return;
    // 去掉前后空格
    while (*src == ' ' || *src == '\t') src++;
    // 过滤回车换行
    char filtered[180];
    size_t fidx = 0;
    for (size_t i = 0; src[i] != '\0' && fidx < sizeof(filtered) - 1; i++) {
        char c = src[i];
        if (c == '\r' || c == '\n') continue;
        filtered[fidx++] = c;
    }
    filtered[fidx] = '\0';

    // 如需，自动插入逗号
    if (g_ratio_accum_len > 0) {
        char last = g_ratio_accum_buf[g_ratio_accum_len - 1];
        if (last != ',' && filtered[0] != ',' && filtered[0] != '\0') {
            if (g_ratio_accum_len < sizeof(g_ratio_accum_buf) - 2) {
                g_ratio_accum_buf[g_ratio_accum_len++] = ',';
                g_ratio_accum_buf[g_ratio_accum_len] = '\0';
            }
        }
    }

    size_t remaining = sizeof(g_ratio_accum_buf) - 1 - g_ratio_accum_len;
    size_t to_copy = strlen(filtered);
    if (to_copy > remaining) to_copy = remaining;
    memcpy(&g_ratio_accum_buf[g_ratio_accum_len], filtered, to_copy);
    g_ratio_accum_len += to_copy;
    g_ratio_accum_buf[g_ratio_accum_len] = '\0';
}

// 安全追加到阈值累积缓冲，自动剔除回车换行
static void append_to_limit_accum(const char* src)
{
    if (!src) return;
    // 去掉前后空格
    while (*src == ' ' || *src == '\t') src++;
    // 过滤回车换行
    char filtered[180];
    size_t fidx = 0;
    for (size_t i = 0; src[i] != '\0' && fidx < sizeof(filtered) - 1; i++) {
        char c = src[i];
        if (c == '\r' || c == '\n') continue;
        filtered[fidx++] = c;
    }
    filtered[fidx] = '\0';

    // 如需，自动插入逗号
    if (g_limit_accum_len > 0) {
        char last = g_limit_accum_buf[g_limit_accum_len - 1];
        if (last != ',' && filtered[0] != ',' && filtered[0] != '\0') {
            if (g_limit_accum_len < sizeof(g_limit_accum_buf) - 2) {
                g_limit_accum_buf[g_limit_accum_len++] = ',';
                g_limit_accum_buf[g_limit_accum_len] = '\0';
            }
        }
    }

    size_t remaining = sizeof(g_limit_accum_buf) - 1 - g_limit_accum_len;
    size_t to_copy = strlen(filtered);
    if (to_copy > remaining) to_copy = remaining;
    memcpy(&g_limit_accum_buf[g_limit_accum_len], filtered, to_copy);
    g_limit_accum_len += to_copy;
    g_limit_accum_buf[g_limit_accum_len] = '\0';
}

/**
 * @brief 格式化串口输出，类似printf
 * @param usart_periph 串口外设号
 * @param format 格式化字符串
 * @return 实际输出字符数
 */
int my_printf(uint32_t usart_periph, const char *format, ...)
{
    char buffer[512];
    va_list arg;
    int len;
    // ��ʼ���ɱ�����б�
    va_start(arg, format);
    len = vsnprintf(buffer, sizeof(buffer), format, arg);
    va_end(arg);
    
    for(tx_count = 0; tx_count < len; tx_count++){
        usart_data_transmit(usart_periph, buffer[tx_count]);
        while(RESET == usart_flag_get(usart_periph, USART_FLAG_TBE));
    }
    
    return len;
}

// 辅助：判断字符串是否为标准时间格式（包含6个数字段）
static int is_time_string(const char *str) {
    // 先排除命令字符串
    if (strncmp(str, "command:", 8) == 0) {
        return 0; // 不是时间字符串
    }
    
    int count = 0;
    while (*str) {
        if (isdigit((unsigned char)*str)) {
            count++;
            while (isdigit((unsigned char)*str)) str++;
        } else {
            str++;
        }
    }
    return count >= 6;
}

/**
 * @brief 串口主任务，处理接收命令和数据
 *        支持采样控制、参数配置、RTC设置等
 */
void uart_task(void)
{
    if(!rx_flag) return;

    /* 二进制报文检测: 以0xAA 0x55开头则为真正的二进制报文 */
    if (protocol_is_bin_frame(uart_dma_buffer, sizeof(uart_dma_buffer))) {
        protocol_bin_process(uart_dma_buffer, sizeof(uart_dma_buffer));
        memset(uart_dma_buffer, 0, sizeof(uart_dma_buffer));
        rx_flag = 0;
        return;
    }

    /* ASCII HEX报文检测: 以"AA55"文本开头则为ASCII HEX格式 */
    if (protocol_is_ascii_hex_frame(uart_dma_buffer, strlen((const char*)uart_dma_buffer))) {
        protocol_ascii_hex_process(uart_dma_buffer, strlen((const char*)uart_dma_buffer));
        memset(uart_dma_buffer, 0, sizeof(uart_dma_buffer));
        rx_flag = 0;
        return;
    }

    if (is_limit_wait_input()) {
        limit_input_handler((const char*)uart_dma_buffer);
        memset(uart_dma_buffer, 0, 256);
        rx_flag = 0;
        return;
    }
    if (is_ratio_wait_input()) {
        ratio_input_handler((const char*)uart_dma_buffer);
        memset(uart_dma_buffer, 0, 256);
        rx_flag = 0;
        return;
    }
    // 新增：直接设置RTC命令
    if (strncmp((const char*)uart_dma_buffer, "command:set_RTC=", 16) == 0) {
        const char* time_str = (const char*)uart_dma_buffer + 16;
        // 复用rtc_parse_time_string和rtc_set_time逻辑，但避免多余串口输出
        extern int rtc_parse_time_string(const char *str, rtc_parameter_struct *out);
        extern int rtc_set_time(const rtc_parameter_struct *param);
        rtc_parameter_struct tmp;
        if(rtc_parse_time_string(time_str, &tmp) && rtc_set_time(&tmp)) {
            my_printf(DEBUG_USART, "report:ok\r\n");
        } else {
            my_printf(DEBUG_USART, "report:fail\r\n");
        }
    } else if (strncasecmp((const char*)uart_dma_buffer, "config save", 11) == 0) {
        config_save_to_flash();
    } else if (strncasecmp((const char*)uart_dma_buffer, "config read", 11) == 0) {
        config_read_from_flash();
    } else if (strncmp((const char*)uart_dma_buffer, "start", 5) == 0 || strncmp((const char*)uart_dma_buffer, "stop", 4) == 0) {
        sampler_on_uart_cmd((const char*)uart_dma_buffer);
    } else if (strncmp((const char*)uart_dma_buffer, "command:get_device_id ", 21) == 0) {
       selftest_run();
    } else if (strncmp((const char*)uart_dma_buffer, "command:deviceID_read", 21) == 0) {
       selftest_run();
    } else if (strncmp((const char*)uart_dma_buffer, "command:set_device_id=", 22) == 0) {
        // 解析设备ID设置命令
        const char* device_id_str = (const char*)uart_dma_buffer + 22; // 跳过 "command:set_device_id="
        if (strlen(device_id_str) > 0) {
            // 调用设备ID设置函数
            extern void set_device_id(const char *device_id);
            set_device_id(device_id_str);
        } else {
            my_printf(DEBUG_USART, "report:fail\r\n");
        }
    } else if (strncasecmp((const char*)uart_dma_buffer, "RTC Config", 10) == 0) {
        my_printf(DEBUG_USART, "Input Datetime\r\n");
        g_rtc_wait_input = 1; // 进入等待时间输入状态
    } else if (strncasecmp((const char*)uart_dma_buffer, "command:get_RTC", 15) == 0) {
        rtc_show_now();
    } else if (strncasecmp((const char*)uart_dma_buffer, "command:rtc_status", 18) == 0) {
        extern void rtc_status_check(void);
        rtc_status_check();
    } else if (strncasecmp((const char*)uart_dma_buffer, "conf", 4) == 0) {
        config_read_from_sdcard();
    } else if (strncasecmp((const char*)uart_dma_buffer, "ratio", 5) == 0) {
        ratio_cmd_handler();
    } else if (strncasecmp((const char*)uart_dma_buffer, "limit", 5) == 0) {
        limit_cmd_handler();
    } else if (strncmp((const char*)uart_dma_buffer, "command:set_limit:", 18) == 0 && strlen((const char*)uart_dma_buffer) == 18) {
        // 特殊处理：只收到了命令前缀，没有参数，立即进入累积等待模式
        my_printf(DEBUG_USART, "Received prefix only, entering accumulation mode...\r\n");
        g_limit_accum_active = 1;
        g_limit_accum_len = 0;
        g_limit_accum_buf[0] = '\0';
    } else if (strncmp((const char*)uart_dma_buffer, "hide", 4) == 0 || strncmp((const char*)uart_dma_buffer, "unhide", 6) == 0) {
        sampler_on_uart_cmd((const char*)uart_dma_buffer);
    } else if (strncmp((const char*)uart_dma_buffer, "command:set_ratio:", 18) == 0) {
     
        // 先尝试直接解析完整命令 - 使用更灵活的解析方法
        float ch0 = 0.0f, ch1 = 0.0f, ch2 = 0.0f;
        int found = 0;
        
        // 查找各个字段的位置
        char* ch0_pos = strstr((const char*)uart_dma_buffer, "ch0=");
        char* ch1_pos = strstr((const char*)uart_dma_buffer, "ch1=");
        char* ch2_pos = strstr((const char*)uart_dma_buffer, "ch2=");
        
        if (ch0_pos && ch1_pos && ch2_pos) {
            // 解析ch0
            if (sscanf(ch0_pos, "ch0=%f", &ch0) == 1) {
                // 解析ch1
                if (sscanf(ch1_pos, "ch1=%f", &ch1) == 1) {
                    // 解析ch2
                    if (sscanf(ch2_pos, "ch2=%f", &ch2) == 1) {
                        found = 3;
                    }
                }
            }
        }
        
        
        if (found == 3) {
            // 一次性完整命令，直接处理
            g_ratio_ch0 = ch0;
            g_ratio_ch1 = ch1;
            g_ratio_ch2 = ch2;
            g_ratio = g_ratio_ch0; // 兼容原有单通道接口
            config_save_to_flash();
            config_save_to_sdcard();
            my_printf(DEBUG_USART, "report:ok\r\n");
        } else {
            // 不完整命令，进入累积模式
            if (!g_ratio_accum_active) {
                g_ratio_accum_active = 1;
                g_ratio_accum_len = 0;
                g_ratio_accum_buf[0] = '\0';
            }
            const char* cmd_start = (const char*)uart_dma_buffer + 18; // 跳过前缀
            append_to_ratio_accum(cmd_start);
            my_printf(DEBUG_USART, "Accum: [%s]\r\n", g_ratio_accum_buf);
            
            // 再次尝试解析累积后的内容
            found = sscanf(g_ratio_accum_buf, "ch0=%f,ch1=%f,ch2=%f", &ch0, &ch1, &ch2);
            if (found == 3) {
                g_ratio_ch0 = ch0;
                g_ratio_ch1 = ch1;
                g_ratio_ch2 = ch2;
                g_ratio = g_ratio_ch0;
                config_save_to_flash();
                config_save_to_sdcard();
                my_printf(DEBUG_USART, "report:ok\r\n");
                // 退出累积模式
                g_ratio_accum_active = 0;
                g_ratio_accum_len = 0;
                g_ratio_accum_buf[0] = '\0';
            } else {
                // 未凑齐三个字段，继续等待后续片段
                my_printf(DEBUG_USART, "waiting more fields (found=%d)\r\n", found);
            }
        }
    } else if (g_ratio_accum_active) {
        // set_ratio 累积模式下，继续追加后续片段
        // 检查是否包含新的完整命令
        if (strstr((const char*)uart_dma_buffer, "command:set_ratio:") != NULL) {
            // 如果包含新命令，重新开始累积
            g_ratio_accum_len = 0;
            g_ratio_accum_buf[0] = '\0';
            const char* cmd_start = strstr((const char*)uart_dma_buffer, "command:set_ratio:") + 18;
            append_to_ratio_accum(cmd_start);
        } else {
            // 普通片段，直接追加
            append_to_ratio_accum((const char*)uart_dma_buffer);
        }
        
        my_printf(DEBUG_USART, "Accum+: [%s]\r\n", g_ratio_accum_buf);

        float ch0 = 0.0f, ch1 = 0.0f, ch2 = 0.0f;
        int found = sscanf(g_ratio_accum_buf, "ch0=%f,ch1=%f,ch2=%f", &ch0, &ch1, &ch2);
        if (found == 3) {
            g_ratio_ch0 = ch0;
            g_ratio_ch1 = ch1;
            g_ratio_ch2 = ch2;
            g_ratio = g_ratio_ch0;
            config_save_to_flash();
            config_save_to_sdcard();
            my_printf(DEBUG_USART, "report:ok\r\n");
            g_ratio_accum_active = 0;
            g_ratio_accum_len = 0;
            g_ratio_accum_buf[0] = '\0';
        } else if (g_ratio_accum_len >= sizeof(g_ratio_accum_buf) - 1) {
            // 溢出保护
            my_printf(DEBUG_USART, "report:fail - overflow\r\n");
            g_ratio_accum_active = 0;
            g_ratio_accum_len = 0;
            g_ratio_accum_buf[0] = '\0';
        } else {
            my_printf(DEBUG_USART, "waiting more fields (found=%d)\r\n", found);
        }
    } else if (g_limit_accum_active) { // set_limit 累积模式下，继续追加后续片段
        // 检查是否包含新的完整命令
        if (strstr((const char*)uart_dma_buffer, "command:set_limit:") != NULL) {
            // 如果包含新命令，重新开始累积
            g_limit_accum_len = 0;
            g_limit_accum_buf[0] = '\0';
            const char* cmd_start = strstr((const char*)uart_dma_buffer, "command:set_limit:") + 18;
            append_to_limit_accum(cmd_start);
        } else {
            // 普通片段，直接追加
            append_to_limit_accum((const char*)uart_dma_buffer);
        }
        


        float ch0 = 0.0f, ch1 = 0.0f, ch2 = 0.0f;
        int found = sscanf(g_limit_accum_buf, "ch0=%f,ch1=%f,ch2=%f", &ch0, &ch1, &ch2);
        if (found == 3) {
            g_limit_ch0 = ch0;
            g_limit_ch1 = ch1;
            g_limit_ch2 = ch2;
            config_save_to_flash();
            config_save_to_sdcard();
            my_printf(DEBUG_USART, "report:ok\r\n");
            g_limit_accum_active = 0;
            g_limit_accum_len = 0;
            g_limit_accum_buf[0] = '\0';
        } else if (g_limit_accum_len >= sizeof(g_limit_accum_buf) - 1) {
            // 溢出保护
            my_printf(DEBUG_USART, "report:fail - overflow\r\n");
            g_limit_accum_active = 0;
            g_limit_accum_len = 0;
            g_limit_accum_buf[0] = '\0';
        } else {

        }
    } else if (is_time_string((const char*)uart_dma_buffer)) {
        if (g_rtc_wait_input) {
            rtc_config_from_string((const char*)uart_dma_buffer);
            g_rtc_wait_input = 0; // 配置后退出等待状态
        }
        // 未收到RTC Config则忽略时间字符串输入
    } else if (strncmp((const char*)uart_dma_buffer, "command:get_ratio", 17) == 0) {
        my_printf(DEBUG_USART, "report:ch0ratio=%.2f,ch1ratio=%.2f,ch2ratio=%.2f\r\n", g_ratio_ch0, g_ratio_ch1, g_ratio_ch2);
    } else if (strncmp((const char*)uart_dma_buffer, "command:set_limit:", 18) == 0) {
        // 阈值设置命令：支持3通道阈值设置，参考变比设置的累积逻辑
        


        // 先尝试直接解析完整命令 - 使用更灵活的解析方法
        float ch0 = 0.0f, ch1 = 0.0f, ch2 = 0.0f;
        int found = 0;
        
        // 查找各个字段的位置
        char* ch0_pos = strstr((const char*)uart_dma_buffer, "ch0=");
        char* ch1_pos = strstr((const char*)uart_dma_buffer, "ch1=");
        char* ch2_pos = strstr((const char*)uart_dma_buffer, "ch2=");
        
        if (ch0_pos && ch1_pos && ch2_pos) {
            // 解析ch0
            if (sscanf(ch0_pos, "ch0=%f", &ch0) == 1) {
                // 解析ch1
                if (sscanf(ch1_pos, "ch1=%f", &ch1) == 1) {
                    // 解析ch2
                    if (sscanf(ch2_pos, "ch2=%f", &ch2) == 1) {
                        found = 3;
                    }
                }
            }
        }
        
        if (found == 3) {
            // 一次性完整命令，直接处理
            g_limit_ch0 = ch0;
            g_limit_ch1 = ch1;
            g_limit_ch2 = ch2;
            config_save_to_flash(); // 保存到Flash
            config_save_to_sdcard(); // 保存到TF卡config.ini
            my_printf(DEBUG_USART, "report:ok\r\n");
        } else {
            // 不完整命令，进入累积模式
            if (!g_limit_accum_active) {
                g_limit_accum_active = 1;
                g_limit_accum_len = 0;
                g_limit_accum_buf[0] = '\0';
            }
            const char* cmd_start = (const char*)uart_dma_buffer + 18; // 跳过前缀
            append_to_limit_accum(cmd_start);
            
            // 再次尝试解析累积后的内容
            found = sscanf(g_limit_accum_buf, "ch0=%f,ch1=%f,ch2=%f", &ch0, &ch1, &ch2);
            if (found == 3) {
                g_limit_ch0 = ch0;
                g_limit_ch1 = ch1;
                g_limit_ch2 = ch2;
                config_save_to_flash();
                config_save_to_sdcard();
                my_printf(DEBUG_USART, "report:ok\r\n");
                // 退出累积模式
                g_limit_accum_active = 0;
                g_limit_accum_len = 0;
                g_limit_accum_buf[0] = '\0';
            }
        }
    } else if (strncmp((const char*)uart_dma_buffer, "command:get_limit", 17) == 0) {
        // 阈值读取命令：返回3通道阈值
        my_printf(DEBUG_USART, "report:ch0limit=%.2f,ch1limit=%.2f,ch2limit=%.2f\r\n", 
                 g_limit_ch0, g_limit_ch1, g_limit_ch2);
    } else if (strncmp((const char*)uart_dma_buffer, "command:get_data", 16) == 0) {
        // 单次采集命令：获取3通道数据（乘以变比，保留两位小数）
        extern uint16_t adc_value[1];  // ADC采样值
        float voltage_base = adc_value[0] * 3.3f / 4095.0f;  // 基础电压
        
        // 计算3通道电压（乘以对应变比）
        float ch0_voltage = voltage_base * g_ratio_ch0;
        float ch1_voltage = voltage_base * g_ratio_ch1;
        float ch2_voltage = voltage_base * g_ratio_ch2;
        
        // 检查是否超阈值，超阈值加*号
        const char* ch0_mark = (ch0_voltage > g_limit_ch0) ? "*" : "";
        const char* ch1_mark = (ch1_voltage > g_limit_ch1) ? "*" : "";
        const char* ch2_mark = (ch2_voltage > g_limit_ch2) ? "*" : "";
        
        my_printf(DEBUG_USART, "report:ch0%s=%.2f,ch1%s=%.2f,ch2%s=%.2f\r\n", 
                 ch0_mark, ch0_voltage, ch1_mark, ch1_voltage, ch2_mark, ch2_voltage);
    } else if (strncmp((const char*)uart_dma_buffer, "command:start_sample", 20) == 0) {
        // 连续采集启动命令
        extern void sampler_ctrl_start(void);
        sampler_ctrl_start();
    } else if (strncmp((const char*)uart_dma_buffer, "command:stop_sample", 19) == 0) {
        // 连续采集停止命令
        extern void sampler_ctrl_stop(void);
        sampler_ctrl_stop();
        my_printf(DEBUG_USART, "report:ok\r\n");
    } else if (strncmp((const char*)uart_dma_buffer, "debug", 5) == 0) {
        // 调试命令：显示接收到的原始数据
        my_printf(DEBUG_USART, "Debug: rx_flag=%d, buffer_len=%d\r\n", rx_flag, strlen((const char*)uart_dma_buffer));
        my_printf(DEBUG_USART, "Buffer content: [%s]\r\n", uart_dma_buffer);
    } else {
        my_printf(DEBUG_USART, "%s\r\n", uart_dma_buffer);
    }
    memset(uart_dma_buffer, 0, 1024);
    rx_flag = 0;
}
