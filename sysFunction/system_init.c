/* =================== 系统初始化模块 =================== */

#include "system_init.h"
#include "gd25qxx.h"
#include "usart_app.h"
#include "mcu_cmic_gd32f470vet6.h"
#include "oled_app.h"
#include "storage_app.h"
#include <string.h>
#include <stdio.h>

// 外部函数声明
extern void storage_init(void);
extern void storage_save_log(const char* logstr);

/**
 * @brief 从Flash读取设备ID
 * @param device_id 存储设备ID的缓冲区
 * @param max_len 缓冲区最大长度
 * @return 无返回值
 * @note 如果Flash中无有效ID则使用默认ID并写入Flash
 */
void read_device_id_from_flash(char* device_id, uint16_t max_len)
{
    // 从Flash读取设备ID
    spi_flash_buffer_read((uint8_t*)device_id, DEVICE_ID_FLASH_ADDR, max_len);

    // 检查读取的ID是否为期望的ID
    if(strncmp(device_id, DEFAULT_DEVICE_ID, strlen(DEFAULT_DEVICE_ID)) != 0) {
        // 如果不是期望的ID，强制使用默认ID
        strncpy(device_id, DEFAULT_DEVICE_ID, max_len - 1);
        device_id[max_len - 1] = '\0';

        // 将默认ID写入Flash
        spi_flash_sector_erase(DEVICE_ID_FLASH_ADDR);
        spi_flash_wait_for_write_end();
        spi_flash_buffer_write((uint8_t*)device_id, DEVICE_ID_FLASH_ADDR, strlen(device_id) + 1);
    }
}

/**
 * @brief 写入设备ID到Flash
 * @param device_id 要写入的设备ID字符串
 * @return 无返回值
 * @note 先擦除扇区再写入设备ID数据
 */
void write_device_id_to_flash(const char* device_id)
{
    // 擦除扇区
    spi_flash_sector_erase(DEVICE_ID_FLASH_ADDR);
    spi_flash_wait_for_write_end();

    // 写入设备ID
    spi_flash_buffer_write((uint8_t*)device_id, DEVICE_ID_FLASH_ADDR, strlen(device_id) + 1);
}

/**
 * @brief 系统启动初始化
 * @return 无返回值
 * @note 执行系统上电初始化流程：读取设备ID、初始化存储系统、记录启动日志
 */
void system_startup_init(void)
{
//    char device_id[DEVICE_ID_MAX_LEN];
    
    // 确保OLED任务运行
    oled_task();
    
//    // 1.1 系统上电打印
//    my_printf(DEBUG_USART, "====system init====\r\n");

//    // 1.2 从Flash中读取设备ID
//    read_device_id_from_flash(device_id, sizeof(device_id));
//    my_printf(DEBUG_USART, "Device_ID:%s\r\n", device_id);

//    // 初始化存储系统
//    storage_init();

//    // 记录系统启动日志
//    storage_save_log("system init");

//    // 1.3 系统就绪打印
//    my_printf(DEBUG_USART, "====system ready====\r\n");
}


/**
 * @brief 设备ID设置命令处理
 * @param new_id 新的设备ID字符串
 * @return 无返回值
 * @note 验证ID格式（2025-CIMC-XXX）后写入Flash，格式错误时提示正确格式
 */
void device_id_setting_handler(char* new_id)
{
    // 验证ID格式（应该以"2025-CIMC-"开头）
    if(strncmp(new_id, "2025-CIMC-", 10) == 0 && strlen(new_id) <= 30) {
        // 写入Flash
        write_device_id_to_flash(new_id);

        my_printf(DEBUG_USART, "Device ID updated: %s\r\n", new_id);
    } else {
        my_printf(DEBUG_USART, "Invalid Device ID format\r\n");
        my_printf(DEBUG_USART, "Format: 2025-CIMC-XXX (XXX is team number)\r\n");
        my_printf(DEBUG_USART, "Example: 2025-CIMC-001\r\n");
    }
}
