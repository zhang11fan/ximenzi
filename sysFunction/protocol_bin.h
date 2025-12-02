/**
 * @file protocol_bin.h
 * @brief 二进制报文协议模块
 * @note 与明文协议共用同一串口，通过起始标志区分
 */
#ifndef __PROTOCOL_BIN_H__
#define __PROTOCOL_BIN_H__

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 帧结构常量定义 */
#define FRAME_HEAD_H        0xAA
#define FRAME_HEAD_L        0x55
#define FRAME_TAIL_H        0x55
#define FRAME_TAIL_L        0xAA
#define PROTOCOL_VERSION    0x01

/* 帧最小长度: 起始(2)+设备ID(2)+类型(1)+长度(2)+版本(1)+CRC(2)+结束(2) = 12 */
#define FRAME_MIN_LEN       12

/* 帧字段偏移 */
#define OFFSET_HEAD         0
#define OFFSET_DEVICE_ID    2
#define OFFSET_MSG_TYPE     4
#define OFFSET_LENGTH       5
#define OFFSET_VERSION      7
#define OFFSET_CONTENT      8

/* 下发报文类型 */
#define CMD_SET_DEVICE_ID   0x01    /* 控制命令: 修改设备ID */
#define CMD_SET_TIME        0x03    /* 控制命令: 时间设置 */
#define CMD_GET_DEVICE_ID   0x41    /* 系统命令: 读取设备ID */

/* 上报报文类型 */
#define RSP_DATA            0x01    /* 数据帧 */
#define RSP_ACK             0x02    /* 应答帧 */
#define RSP_INIT            0x88    /* 上电初始化 */
#define RSP_OK              0xFF    /* 返回OK */

/**
 * @brief 判断是否为二进制报文
 * @param data 接收数据指针
 * @param len 数据长度
 * @return true-是二进制报文, false-不是
 */
bool protocol_is_bin_frame(const uint8_t *data, uint16_t len);

/**
 * @brief 处理二进制报文
 * @param data 接收数据指针
 * @param len 数据长度
 * @return 0-成功, 其他-错误码
 */
int protocol_bin_process(const uint8_t *data, uint16_t len);

/**
 * @brief CRC16-MODBUS计算
 * @param data 数据指针
 * @param len 数据长度
 * @return CRC16校验值
 */
uint16_t crc16_modbus(const uint8_t *data, uint16_t len);

/**
 * @brief 判断是否为ASCII HEX格式的二进制报文
 * @param data 接收数据指针
 * @param len 数据长度
 * @return true-是ASCII HEX格式, false-不是
 * @note 以"AA55"或"aa55"开头
 */
bool protocol_is_ascii_hex_frame(const uint8_t *data, uint16_t len);

/**
 * @brief 将ASCII HEX字符串转换为二进制并处理
 * @param ascii_data ASCII数据指针
 * @param ascii_len ASCII数据长度
 * @return 0-成功, 其他-错误码
 */
int protocol_ascii_hex_process(const uint8_t *ascii_data, uint16_t ascii_len);

#ifdef __cplusplus
}
#endif

#endif /* __PROTOCOL_BIN_H__ */
