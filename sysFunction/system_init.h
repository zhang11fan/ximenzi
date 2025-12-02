#ifndef __SYSTEM_INIT_H__
#define __SYSTEM_INIT_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* =================== 系统初始化模块 =================== */

// 设备ID存储地址（Flash）
#define DEVICE_ID_FLASH_ADDR    0x3000

// 默认设备ID（如果Flash中没有有效ID）
#define DEFAULT_DEVICE_ID       "2025-CIMC-2025400268"

// 设备ID最大长度
#define DEVICE_ID_MAX_LEN       32

/**
 * @brief 从Flash读取设备ID
 * @param device_id 存储设备ID的缓冲区
 * @param max_len 缓冲区最大长度
 * @return 无返回值
 * @note 如果Flash中无有效ID则使用默认ID并写入Flash
 */
void read_device_id_from_flash(char* device_id, uint16_t max_len);

/**
 * @brief 写入设备ID到Flash
 * @param device_id 要写入的设备ID字符串
 * @return 无返回值
 * @note 先擦除扇区再写入设备ID数据
 */
void write_device_id_to_flash(const char* device_id);

/**
 * @brief 系统启动初始化
 * @return 无返回值
 * @note 执行系统上电初始化流程：读取设备ID、初始化存储系统、记录启动日志
 */
void system_startup_init(void);

/**
 * @brief 设备ID设置命令处理
 * @param new_id 新的设备ID字符串
 * @return 无返回值
 * @note 验证ID格式（2025-CIMC-XXX）后写入Flash，格式错误时提示正确格式
 */
void device_id_setting_handler(char* new_id);


#ifdef __cplusplus
}
#endif

#endif /* __SYSTEM_INIT_H__ */
