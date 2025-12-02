#include "selftest_app.h"
#include "gd25qxx.h"
#include "sdio_sdcard.h"
#include "rtc_app.h"
#include "mcu_cmic_gd32f470vet6.h"
#include "usart_app.h" // 添加串口函数支持
#include <ctype.h> // for isdigit
#include <string.h> // for strncpy, strlen, strcmp
#include "gd32f4xx_rtc.h" // 添加RTC寄存器定义

extern __IO uint32_t prescaler_a;
extern __IO uint32_t prescaler_s;
#ifndef RTC_AM
#define RTC_AM 0
#endif

extern rtc_parameter_struct rtc_initpara;

// ================= RTC工具函数 =================

// BCD转十进制
static uint8_t bcd_to_dec(uint8_t bcd) {
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}
// 十进制转BCD
static uint8_t dec_to_bcd(uint8_t dec) {
    return ((dec / 10) << 4) | (dec % 10);
}
// 判断闰年
static uint8_t is_leap_year(uint16_t year) {
    return ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
}
// 获取某月天数
static uint8_t get_days_in_month(uint8_t month, uint16_t year) {
    const uint8_t days_in_month[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if(month == 2 && is_leap_year(year)) return 29;
    return days_in_month[month-1];
}

#define TIMEZONE_OFFSET_HOURS 8
#define TIMEZONE_OFFSET_SECONDS (TIMEZONE_OFFSET_HOURS * 3600)

// 时间戳转本地时间结构体
static standard_time_t timestamp_to_local_time(uint32_t timestamp) {
    standard_time_t local_time = {0};
    uint32_t local_timestamp = timestamp + TIMEZONE_OFFSET_SECONDS;
    uint32_t days_since_epoch = local_timestamp / 86400;
    uint32_t seconds_in_day = local_timestamp % 86400;
    uint16_t year = 1970;
    uint32_t remaining_days = days_since_epoch;
    uint32_t days_in_year;
    while (remaining_days >= (days_in_year = (is_leap_year(year) ? 366 : 365))) {
        remaining_days -= days_in_year;
        year++;
    }
    uint8_t month = 1;
    uint32_t days_in_month_val;
    while (remaining_days >= (days_in_month_val = get_days_in_month(month, year))) {
        remaining_days -= days_in_month_val;
        month++;
    }
    uint8_t day = remaining_days + 1;
    uint8_t hour = seconds_in_day / 3600;
    uint8_t minute = (seconds_in_day % 3600) / 60;
    uint8_t second = seconds_in_day % 60;
    local_time.year = year;
    local_time.month = month;
    local_time.day = day;
    local_time.hour = hour;
    local_time.minute = minute;
    local_time.second = second;
    return local_time;
}

// 获取当前RTC的Unix时间戳
static uint32_t get_unix_timestamp(void) {
    rtc_current_time_get(&rtc_initpara);
    uint16_t year = 2000 + bcd_to_dec(rtc_initpara.year);
    uint8_t month = bcd_to_dec(rtc_initpara.month);
    uint8_t day = bcd_to_dec(rtc_initpara.date);
    uint8_t hour = bcd_to_dec(rtc_initpara.hour);
    uint8_t minute = bcd_to_dec(rtc_initpara.minute);
    uint8_t second = bcd_to_dec(rtc_initpara.second);
    const uint16_t epoch_year = 1970;
    if (year < epoch_year) return 0;
    uint32_t days = 0;
    for (uint16_t y = epoch_year; y < year; y++) days += is_leap_year(y) ? 366 : 365;
    for (uint8_t m = 1; m < month; m++) days += get_days_in_month(m, year);
    days += (day - 1);
    uint32_t timestamp = days * 24 * 3600 + hour * 3600 + minute * 60 + second;
    return timestamp;
}

// ================= RTC应用层接口 =================

// 解析多种时间字符串到结构体，成功返回1，失败返回0
int rtc_parse_time_string(const char *str, rtc_parameter_struct *out) {
    if (!str || !out) {
        return 0;
    }
    
    int year, month, day, hour, minute, second;
    int parsed = 0;
    
    // 尝试多种时间格式
    parsed = sscanf(str, "%d-%d-%d %d:%d:%d", &year, &month, &day, &hour, &minute, &second);
    if(parsed != 6) parsed = sscanf(str, "%d/%d/%d %d:%d:%d", &year, &month, &day, &hour, &minute, &second);
    if(parsed != 6) parsed = sscanf(str, "%d %d %d %d %d %d", &year, &month, &day, &hour, &minute, &second);
    if(parsed != 6) parsed = sscanf(str, "%d-%d-%d %d-%d-%d", &year, &month, &day, &hour, &minute, &second);
    
    if(parsed != 6) {
        return 0;
    }
    
    // 验证时间范围
    if(year < 2000 || year > 2099 || month < 1 || month > 12 || day < 1 || day > 31 || 
       hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
        return 0;
    }
    
    // 转换为BCD格式
    out->year = dec_to_bcd(year - 2000);
    out->month = dec_to_bcd(month);
    out->date = dec_to_bcd(day);
    out->hour = dec_to_bcd(hour);
    out->minute = dec_to_bcd(minute);
    out->second = dec_to_bcd(second);
    out->day_of_week = 1;
    out->factor_asyn = prescaler_a;
    out->factor_syn = prescaler_s;
    out->am_pm = RTC_AM;
    out->display_format = RTC_24HOUR;
    
    return 1;
}

// 设置RTC时间，成功返回1，失败返回0
int rtc_set_time(const rtc_parameter_struct *param) {
    // 添加参数验证
    if (!param) {
        return 0;
    }
    
    // 验证时间参数的有效性 - 注意：这些是BCD格式的值
    if (param->year > 0x99 || param->month > 0x12 || param->date > 0x31 || 
        param->hour > 0x23 || param->minute > 0x59 || param->second > 0x59) {
        return 0;
    }
    
    // 使用正确的方法设置RTC时间
    // 1. 进入RTC初始化模式
    if(rtc_init_mode_enter() != SUCCESS) {
        return 0;
    }
    
    // 2. 设置时间寄存器 - 使用正确的宏定义
    RTC_TIME = (TIME_HR(param->hour) | TIME_MN(param->minute) | TIME_SC(param->second));
    
    // 3. 设置日期寄存器 - 使用正确的宏定义
    RTC_DATE = (DATE_DAY(param->date) | DATE_MON(param->month));
    
    // 4. 等待寄存器同步
    rtc_register_sync_wait();
    
    // 5. 退出初始化模式
    rtc_init_mode_exit();
    
    // 6. 更新全局变量
    rtc_initpara = *param;
    
    return 1;
}

// 串口命令：配置RTC时间，支持多格式，低耦合
void rtc_config_from_string(const char *time_str) {
    if (!time_str || strlen(time_str) == 0) {
        my_printf(DEBUG_USART, "report:fail\r\n");
        return;
    }
    
    rtc_parameter_struct tmp;
    if(rtc_parse_time_string(time_str, &tmp)) {
        if(rtc_set_time(&tmp)) {
            my_printf(DEBUG_USART, "report:ok\r\n");
        } else {
            my_printf(DEBUG_USART, "report:fail\r\n");
        }
    } else {
        my_printf(DEBUG_USART, "report:fail\r\n");
    }
}

// 串口命令：显示当前本地时间（按RTC寄存器原值显示）
void rtc_show_now(void) {
    rtc_current_time_get(&rtc_initpara);
    my_printf(DEBUG_USART, "report:currentTime= %04d-%02d-%02d %02d:%02d:%02d\r\n",
        2000 + bcd_to_dec(rtc_initpara.year),
        bcd_to_dec(rtc_initpara.month),
        bcd_to_dec(rtc_initpara.date),
        bcd_to_dec(rtc_initpara.hour),
        bcd_to_dec(rtc_initpara.minute),
        bcd_to_dec(rtc_initpara.second));
}

// RTC状态检查函数
void rtc_status_check(void) {
    my_printf(DEBUG_USART, "=== RTC Status Check ===\r\n");
    
    // 检查RTC是否已初始化
    if (rtc_initpara.year == 0 && rtc_initpara.month == 0 && rtc_initpara.date == 0) {
        my_printf(DEBUG_USART, "Status: RTC not initialized\r\n");
    } else {
        my_printf(DEBUG_USART, "Status: RTC initialized\r\n");
    }
    
    // 显示当前RTC寄存器值
    my_printf(DEBUG_USART, "Current RTC registers:\r\n");
    my_printf(DEBUG_USART, "  Year: 0x%02X (%d)\r\n", rtc_initpara.year, bcd_to_dec(rtc_initpara.year) + 2000);
    my_printf(DEBUG_USART, "  Month: 0x%02X (%d)\r\n", rtc_initpara.month, bcd_to_dec(rtc_initpara.month));
    my_printf(DEBUG_USART, "  Date: 0x%02X (%d)\r\n", rtc_initpara.date, bcd_to_dec(rtc_initpara.date));
    my_printf(DEBUG_USART, "  Hour: 0x%02X (%d)\r\n", rtc_initpara.hour, bcd_to_dec(rtc_initpara.hour));
    my_printf(DEBUG_USART, "  Minute: 0x%02X (%d)\r\n", rtc_initpara.minute, bcd_to_dec(rtc_initpara.minute));
    my_printf(DEBUG_USART, "  Second: 0x%02X (%d)\r\n", rtc_initpara.second, bcd_to_dec(rtc_initpara.second));
    

    
    my_printf(DEBUG_USART, "======================\r\n");
}

void selftest_run(void)
{
	     my_printf(DEBUG_USART, "report:device_id=%s\r\n", g_device_id);
	
	
	
	
//    // log_operation("system hardware test"); // 如需日志请自行实现
//    my_printf(DEBUG_USART, "======System selftest======\r\n");

//    uint32_t flash_id = spi_flash_read_id();
//    if(flash_id != 0x000000 && flash_id != 0xFFFFFF) {
//        my_printf(DEBUG_USART, "flash......ok\r\n");
//    } else {
//        my_printf(DEBUG_USART, "flash......error\r\n");
//    }

//    DSTATUS sd_status = disk_initialize(0);
//    if(sd_status == 0) {
//        my_printf(DEBUG_USART, "TF card......ok\r\n");
//        my_printf(DEBUG_USART, "flash ID:0x%06X\r\n", flash_id & 0xFFFFFF);
//        uint32_t capacity = sd_card_capacity_get();
//        my_printf(DEBUG_USART, "TF card memory: %d KB\r\n", capacity);
//        // log_operation("test ok");
//    } else {
//        my_printf(DEBUG_USART, "TF card.......error\r\n");
//        my_printf(DEBUG_USART, "flash ID:0x%06X\r\n", flash_id & 0xFFFFFF);
//        my_printf(DEBUG_USART, "can not find TF card\r\n");
//        // log_operation("test error: tf card not found");
//    }

//    // 直接用rtc_initpara输出RTC时间
//    rtc_current_time_get(&rtc_initpara);
//    my_printf(DEBUG_USART, "RTC: %04d-%02d-%02d %02d:%02d:%02d\r\n",
//              rtc_initpara.year, rtc_initpara.month, rtc_initpara.date,
//              rtc_initpara.hour, rtc_initpara.minute, rtc_initpara.second);

//    my_printf(DEBUG_USART, "=====System selftest=====\r\n");
}

/**
 * @brief 设置设备ID
 * @param device_id 新的设备ID字符串
 * @return 无返回值
 * @note 验证设备ID格式并保存到Flash
 */
void set_device_id(const char *device_id)
{
    if (device_id && strlen(device_id) > 0) {
        // 验证设备ID格式（可选：验证是否为有效的十六进制格式 0xXXXX）
        // 这里可以添加更严格的验证逻辑
        
        // 保存到全局变量
        strncpy(g_device_id, device_id, sizeof(g_device_id) - 1);
        g_device_id[sizeof(g_device_id) - 1] = '\0';
        
        // 保存到Flash实现持久化存储
        config_save_to_flash();
        
        my_printf(DEBUG_USART, "report:ok\r\n");
        my_printf(DEBUG_USART, "Device ID updated to: %s\r\n", g_device_id);
    } else {
        my_printf(DEBUG_USART, "report:fail\r\n");
        my_printf(DEBUG_USART, "Invalid device ID format\r\n");
    }
}

// 辅助函数：跳过非数字字符
// static const char* skip_non_digit(const char* p) {
//     while (*p && !isdigit((unsigned char)*p)) p++;
//     return p;
// }

void config_read_from_sdcard(void)
{
    FATFS fs;
    FIL file;
    FRESULT res;
    char line[128];
    float ratio = 0.0f;
    int limit = 0;
    int found_ratio = 0, found_limit = 0;
    UINT br;
    int in_ratio = 0, in_limit = 0;

    res = f_mount(0, &fs);
    if (res != FR_OK) {
        my_printf(DEBUG_USART, "config.ini file not found.\r\n");
        return;
    }
    res = f_open(&file, "config.ini", FA_READ);
    if (res != FR_OK) {
        my_printf(DEBUG_USART, "config.ini file not found.\r\n");
        return;
    }
    // 用f_read逐行读取
    char c;
    int idx = 0;
    while (1) {
        br = 0;
        res = f_read(&file, &c, 1, &br);
        if (res != FR_OK || br == 0) break;
        if (c == '\r') continue;
        if (c == '\n' || idx >= (int)sizeof(line) - 1) {
            line[idx] = '\0';
            idx = 0;
            // 解析逻辑
            if (strstr(line, "[Ratio]") != NULL) { in_ratio = 1; in_limit = 0; continue; }
            if (strstr(line, "[Limit]") != NULL) { in_limit = 1; in_ratio = 0; continue; }
            if (in_ratio && strstr(line, "Ch0=") != NULL) {
                sscanf(line, "Ch0=%f", &ratio);
                found_ratio = 1;
            }
            if (in_limit && strstr(line, "Ch0=") != NULL) {
                sscanf(line, "Ch0=%d", &limit);
                found_limit = 1;
            }
            continue;
        }
        line[idx++] = c;
    }
    f_close(&file);
    if (!found_ratio && !found_limit) {
        my_printf(DEBUG_USART, "config.ini file not found.\r\n");
        return;
    }
    if (found_ratio) {
        my_printf(DEBUG_USART, "Ratio=%.2f\r\n", ratio);
    }
    if (found_limit) {
        my_printf(DEBUG_USART, "Limit=%d\r\n", limit);
    }
    // 写入Flash（此处仅示例，实际应调用flash写接口）
    // flash_write_ratio_limit(ratio, limit); // 可扩展
    my_printf(DEBUG_USART, "config read success\r\n");
}

// 新增：保存配置到TF卡的config.ini文件
void config_save_to_sdcard(void)
{
    FATFS fs;
    FIL file;
    FRESULT res;
    char buffer[256];
    
    res = f_mount(0, &fs);
    if (res != FR_OK) {
        my_printf(DEBUG_USART, "Failed to mount TF card\r\n");
        return;
    }
    
    // 删除原文件
    f_unlink("config.ini");
    
    // 创建新文件
    res = f_open(&file, "config.ini", FA_CREATE_ALWAYS | FA_WRITE);
    if (res != FR_OK) {
        return;
    }
    
    // 写入变比配置
    snprintf(buffer, sizeof(buffer), "ch0=%.2f,ch1=%.2f,ch2=%.2f\r\n", 
             g_ratio_ch0, g_ratio_ch1, g_ratio_ch2);
    
    UINT bw;
    f_write(&file, buffer, strlen(buffer), &bw);
    
    // 写入阈值配置
    snprintf(buffer, sizeof(buffer), "limit_ch0=%.2f,limit_ch1=%.2f,limit_ch2=%.2f\r\n", 
             g_limit_ch0, g_limit_ch1, g_limit_ch2);
    
    f_write(&file, buffer, strlen(buffer), &bw);
    f_close(&file);
    
    my_printf(DEBUG_USART, "Config saved to TF card: ratio and limit\r\n");
}

// 阈值持久化变量（可扩展为Flash存储）
// float g_limit = 10.0f;  // 设置为合理的初始值，避免上电时误触发超限
extern uint16_t adc_value[1];

#include "gd25qxx.h"

#define PARAM_FLASH_ADDR 0x00010000

// 采样周期参数及持久化
static unsigned int g_sample_period_ms = 5000; // 默认5s
static const unsigned int led1_period_ms = 1000;
static const unsigned int sample_period_table[3] = {5000, 10000, 15000};
static int g_sample_period_idx = 0; // 0:5s, 1:10s, 2:15s

// 变比全局变量，支持3通道
float g_ratio_ch0 = 1.0f;
float g_ratio_ch1 = 1.0f;
float g_ratio_ch2 = 1.0f;
// 兼容原有单通道接口
float g_ratio = 1.0f;

// 阈值全局变量，支持3通道
float g_limit_ch0 = 10.0f;
float g_limit_ch1 = 10.0f;
float g_limit_ch2 = 10.0f;
// 兼容原有单通道接口
float g_limit = 10.0f;

typedef struct {
    float ratio_ch[3];
    float limit_ch[3];
    uint32_t flag; // 校验标志
    uint32_t sample_period_idx; // 新增采样周期索引
    char device_id[32]; // 新增设备ID存储
} param_store_t;

// 设备ID持久化变量（存储在Flash中）
char g_device_id[32] = "0x0001";

/**
 * @brief 配置参数显示格式化（可扩展设计）
 * @param show_sample_cycle 是否显示采样周期索引
 */
static void config_display_parameters(int show_sample_cycle)
{
    // 简化输出，去除参数显示
}

void config_save_to_flash_ex(int silent)
{
    param_store_t param;
    param.ratio_ch[0] = g_ratio_ch0;
    param.ratio_ch[1] = g_ratio_ch1;
    param.ratio_ch[2] = g_ratio_ch2;
    param.limit_ch[0] = g_limit_ch0;
    param.limit_ch[1] = g_limit_ch1;
    param.limit_ch[2] = g_limit_ch2;
    param.flag = 0xA5A5A5A5;
    param.sample_period_idx = g_sample_period_idx;
    strncpy(param.device_id, g_device_id, sizeof(param.device_id) - 1);
    param.device_id[sizeof(param.device_id) - 1] = '\0';
    spi_flash_sector_erase(PARAM_FLASH_ADDR);
    spi_flash_buffer_write((uint8_t*)&param, PARAM_FLASH_ADDR, sizeof(param));
    if (!silent) {
        config_display_parameters(0);
    }
}
// 兼容原有接口
void config_save_to_flash(void) { config_save_to_flash_ex(0); }

void config_read_from_flash(void)
{
    param_store_t param;
    memset(&param, 0, sizeof(param));
    spi_flash_buffer_read((uint8_t*)&param, PARAM_FLASH_ADDR, sizeof(param));
    if(param.flag == 0xA5A5A5A5) {
        g_ratio_ch0 = param.ratio_ch[0];
        g_ratio_ch1 = param.ratio_ch[1];
        g_ratio_ch2 = param.ratio_ch[2];
        g_ratio = g_ratio_ch0; // 兼容原有单通道接口
        g_limit_ch0 = param.limit_ch[0];
        g_limit_ch1 = param.limit_ch[1];
        g_limit_ch2 = param.limit_ch[2];
        g_limit = g_limit_ch0; // 兼容原有单通道接口
        g_sample_period_idx = (param.sample_period_idx <= 2) ? param.sample_period_idx : 0;
        g_sample_period_ms = sample_period_table[g_sample_period_idx];
        // 从Flash中读取设备ID，如果Flash中有自定义ID则使用它
        if (strlen(param.device_id) > 0 && strcmp(param.device_id, "2025-CIMC-2025400268") != 0) {
            // Flash中有自定义的设备ID，使用它
            strncpy(g_device_id, param.device_id, sizeof(g_device_id) - 1);
            g_device_id[sizeof(g_device_id) - 1] = '\0';
        } else {
            // 使用默认设备ID
            strncpy(g_device_id, "0x0001", sizeof(g_device_id) - 1);
            g_device_id[sizeof(g_device_id) - 1] = '\0';
        }
    } else {
        g_ratio_ch0 = g_ratio_ch1 = g_ratio_ch2 = g_ratio = 1.0f;
        g_limit_ch0 = g_limit_ch1 = g_limit_ch2 = g_limit = 10.0f;
        g_sample_period_idx = 0;
        g_sample_period_ms = sample_period_table[0];
        strncpy(g_device_id, "0x0001", sizeof(g_device_id) - 1);
        g_device_id[sizeof(g_device_id) - 1] = '\0';
//        my_printf(DEBUG_USART, "flash parameter invalid\r\n");
    }
}

// 采样周期调整接口
void sampling_cycle_adjust(int idx)
{
    if(idx < 0 || idx > 2) return;
    g_sample_period_idx = idx;
    g_sample_period_ms = sample_period_table[idx];
    config_save_to_flash_ex(1); // 静默保存
    my_printf(DEBUG_USART, "sample cycle adjust: %ds\r\n", g_sample_period_ms/1000);
}

static int sampling_active = 0;
static int led1_state = 0;
static unsigned int led1_tick = 0;
static unsigned int sample_tick = 0;

// 采样启动
void sampling_start(void)
{
    if (sampling_active) return;
    sampling_active = 1;
    led1_tick = 0;
    sample_tick = 0;
    LED1_OFF;
    // 简化启动，减少干扰
}

// 采样停止
void sampling_stop(void)
{
    if (!sampling_active) return;
    sampling_active = 0;
    LED1_OFF;
    // 简化停止，减少干扰
}

// 采样状态查询
int is_sampling_active(void) { return sampling_active; }

// 采样周期任务（需在主循环或定时器中周期调用，假设每次调用间隔为1ms）
void sampling_periodic_task(void)
{
    if (!sampling_active) return;
    led1_tick++;
    if (led1_tick >= led1_period_ms) {
        led1_tick = 0;
        led1_state = !led1_state;
        if (led1_state) LED1_ON; else LED1_OFF;
    }
    rtc_current_time_get(&rtc_initpara);
    float voltage = adc_value[0] * 3.3f / 4095.0f;
    // 移除OLED操作，减少干扰
    sample_tick++;
    if (sample_tick >= g_sample_period_ms) {
        sample_tick = 0;
        if (voltage > g_limit_ch0) {
            LED2_ON;
            my_printf(DEBUG_USART, "%04d-%02d-%02d %02d:%02d:%02d ch0=%.2fV OverLimit(%.2f)!\r\n",
                rtc_initpara.year, rtc_initpara.month, rtc_initpara.date,
                rtc_initpara.hour, rtc_initpara.minute, rtc_initpara.second,
                voltage, g_limit_ch0);
        } else {
            LED2_OFF;
            my_printf(DEBUG_USART, "%04d-%02d-%02d %02d:%02d:%02d ch0=%.2fV\r\n",
                rtc_initpara.year, rtc_initpara.month, rtc_initpara.date,
                rtc_initpara.hour, rtc_initpara.minute, rtc_initpara.second,
                voltage);
        }
    }
}

// 新增oled_idle_display接口，供oled_task等调用
void oled_idle_display(void)
{
    // 简化OLED显示，减少干扰
}

// 变比值持久化变量（可扩展为Flash存储）
// float g_ratio = 1.0f; // This line is now redundant as g_ratio is now g_ratio_ch0

// ================= 缺失的函数实现 =================

// 静态变量用于跟踪输入状态
static int g_ratio_waiting = 0;
static int g_limit_waiting = 0;

// 变比命令处理器
void ratio_cmd_handler(void)
{
    // 启动变比输入模式
    g_ratio_waiting = 1;
    my_printf(DEBUG_USART, "report:waiting for ratio input\r\n");
}

// 变比输入处理器
void ratio_input_handler(const char *input)
{
    if (!input) return;
    
    // 解析变比输入，格式：ch0=1.0,ch1=1.0,ch2=1.0
    float ch0 = 1.0f, ch1 = 1.0f, ch2 = 1.0f;
    int parsed = sscanf(input, "ch0=%f,ch1=%f,ch2=%f", &ch0, &ch1, &ch2);
    
    if (parsed >= 1) {
        g_ratio_ch0 = ch0;
        if (parsed >= 2) g_ratio_ch1 = ch1;
        if (parsed >= 3) g_ratio_ch2 = ch2;
        g_ratio = g_ratio_ch0; // 兼容原有接口
        
        // 保存到Flash
        config_save_to_flash();
        
        my_printf(DEBUG_USART, "report:ok\r\n");
        my_printf(DEBUG_USART, "Ratio updated: ch0=%.2f, ch1=%.2f, ch2=%.2f\r\n", 
                 g_ratio_ch0, g_ratio_ch1, g_ratio_ch2);
    } else {
        my_printf(DEBUG_USART, "report:fail\r\n");
        my_printf(DEBUG_USART, "Invalid ratio format. Expected: ch0=1.0,ch1=1.0,ch2=1.0\r\n");
    }
    
    // 退出输入模式
    g_ratio_waiting = 0;
}

// 检查是否等待变比输入
int is_ratio_wait_input(void)
{
    return g_ratio_waiting;
}

// 阈值命令处理器
void limit_cmd_handler(void)
{
    // 启动阈值输入模式
    g_limit_waiting = 1;
    my_printf(DEBUG_USART, "report:waiting for limit input\r\n");
}

// 阈值输入处理器
void limit_input_handler(const char *input)
{
    if (!input) return;
    
    // 解析阈值输入，格式：limit_ch0=10.0,limit_ch1=10.0,limit_ch2=10.0
    float limit_ch0 = 10.0f, limit_ch1 = 10.0f, limit_ch2 = 10.0f;
    int parsed = sscanf(input, "limit_ch0=%f,limit_ch1=%f,limit_ch2=%f", 
                        &limit_ch0, &limit_ch1, &limit_ch2);
    
    if (parsed >= 1) {
        g_limit_ch0 = limit_ch0;
        if (parsed >= 2) g_limit_ch1 = limit_ch1;
        if (parsed >= 3) g_limit_ch2 = limit_ch2;
        g_limit = g_limit_ch0; // 兼容原有接口
        
        // 保存到Flash
        config_save_to_flash();
        
        my_printf(DEBUG_USART, "report:ok\r\n");
        my_printf(DEBUG_USART, "Limit updated: ch0=%.2f, ch1=%.2f, ch2=%.2f\r\n", 
                 g_limit_ch0, g_limit_ch1, g_limit_ch2);
    } else {
        my_printf(DEBUG_USART, "report:fail\r\n");
        my_printf(DEBUG_USART, "Invalid limit format. Expected: limit_ch0=10.0,limit_ch1=10.0,limit_ch2=10.0\r\n");
    }
    
    // 退出输入模式
    g_limit_waiting = 0;
}

// 检查是否等待阈值输入
int is_limit_wait_input(void)
{
    return g_limit_waiting;
}
