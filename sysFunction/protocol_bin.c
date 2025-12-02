/**
 * @file protocol_bin.c
 * @brief 二进制报文协议实现
 */
#include "protocol_bin.h"
#include "mcu_cmic_gd32f470vet6.h"
#include "usart_app.h"
#include "rtc_app.h"
#include <string.h>
#include <stdio.h>

/* 外部变量 */
extern char g_device_id[32];
extern void config_save_to_flash(void);

/* 静态变量: 本机设备ID (2字节整数形式) */
static uint16_t s_local_device_id = 0x0001;

/* 发送缓冲区 */
static uint8_t tx_buffer[64];

/* CRC16 MODBUS 查表法表项 */
static const uint16_t crc16_table[256] = {
    0x0000, 0xC0C1, 0xC181, 0x0140, 0xC301, 0x03C0, 0x0280, 0xC241,
    0xC601, 0x06C0, 0x0780, 0xC741, 0x0500, 0xC5C1, 0xC481, 0x0440,
    0xCC01, 0x0CC0, 0x0D80, 0xCD41, 0x0F00, 0xCFC1, 0xCE81, 0x0E40,
    0x0A00, 0xCAC1, 0xCB81, 0x0B40, 0xC901, 0x09C0, 0x0880, 0xC841,
    0xD801, 0x18C0, 0x1980, 0xD941, 0x1B00, 0xDBC1, 0xDA81, 0x1A40,
    0x1E00, 0xDEC1, 0xDF81, 0x1F40, 0xDD01, 0x1DC0, 0x1C80, 0xDC41,
    0x1400, 0xD4C1, 0xD581, 0x1540, 0xD701, 0x17C0, 0x1680, 0xD641,
    0xD201, 0x12C0, 0x1380, 0xD341, 0x1100, 0xD1C1, 0xD081, 0x1040,
    0xF001, 0x30C0, 0x3180, 0xF141, 0x3300, 0xF3C1, 0xF281, 0x3240,
    0x3600, 0xF6C1, 0xF781, 0x3740, 0xF501, 0x35C0, 0x3480, 0xF441,
    0x3C00, 0xFCC1, 0xFD81, 0x3D40, 0xFF01, 0x3FC0, 0x3E80, 0xFE41,
    0xFA01, 0x3AC0, 0x3B80, 0xFB41, 0x3900, 0xF9C1, 0xF881, 0x3840,
    0x2800, 0xE8C1, 0xE981, 0x2940, 0xEB01, 0x2BC0, 0x2A80, 0xEA41,
    0xEE01, 0x2EC0, 0x2F80, 0xEF41, 0x2D00, 0xEDC1, 0xEC81, 0x2C40,
    0xE401, 0x24C0, 0x2580, 0xE541, 0x2700, 0xE7C1, 0xE681, 0x2640,
    0x2200, 0xE2C1, 0xE381, 0x2340, 0xE101, 0x21C0, 0x2080, 0xE041,
    0xA001, 0x60C0, 0x6180, 0xA141, 0x6300, 0xA3C1, 0xA281, 0x6240,
    0x6600, 0xA6C1, 0xA781, 0x6740, 0xA501, 0x65C0, 0x6480, 0xA441,
    0x6C00, 0xACC1, 0xAD81, 0x6D40, 0xAF01, 0x6FC0, 0x6E80, 0xAE41,
    0xAA01, 0x6AC0, 0x6B80, 0xAB41, 0x6900, 0xA9C1, 0xA881, 0x6840,
    0x7800, 0xB8C1, 0xB981, 0x7940, 0xBB01, 0x7BC0, 0x7A80, 0xBA41,
    0xBE01, 0x7EC0, 0x7F80, 0xBF41, 0x7D00, 0xBDC1, 0xBC81, 0x7C40,
    0xB401, 0x74C0, 0x7580, 0xB541, 0x7700, 0xB7C1, 0xB681, 0x7640,
    0x7200, 0xB2C1, 0xB381, 0x7340, 0xB101, 0x71C0, 0x7080, 0xB041,
    0x5000, 0x90C1, 0x9181, 0x5140, 0x9301, 0x53C0, 0x5280, 0x9241,
    0x9601, 0x56C0, 0x5780, 0x9741, 0x5500, 0x95C1, 0x9481, 0x5440,
    0x9C01, 0x5CC0, 0x5D80, 0x9D41, 0x5F00, 0x9FC1, 0x9E81, 0x5E40,
    0x5A00, 0x9AC1, 0x9B81, 0x5B40, 0x9901, 0x59C0, 0x5880, 0x9841,
    0x8801, 0x48C0, 0x4980, 0x8941, 0x4B00, 0x8BC1, 0x8A81, 0x4A40,
    0x4E00, 0x8EC1, 0x8F81, 0x4F40, 0x8D01, 0x4DC0, 0x4C80, 0x8C41,
    0x4400, 0x84C1, 0x8581, 0x4540, 0x8701, 0x47C0, 0x4680, 0x8641,
    0x8201, 0x42C0, 0x4380, 0x8341, 0x4100, 0x81C1, 0x8081, 0x4040
};

/**
 * @brief CRC16-MODBUS计算 (查表法)
 */
uint16_t crc16_modbus(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    while (len--) {
        crc = (crc >> 8) ^ crc16_table[(crc ^ *data++) & 0xFF];
    }
    return crc;
}

/**
 * @brief 判断是否为二进制报文
 */
bool protocol_is_bin_frame(const uint8_t *data, uint16_t len)
{
    if (len < 2) return false;
    return (data[0] == FRAME_HEAD_H && data[1] == FRAME_HEAD_L);
}

/**
 * @brief 从字符串设备ID解析为整数
 */
static uint16_t parse_device_id_str(const char *str)
{
    uint16_t id = 0x0001;
    if (str && strlen(str) > 0) {
        if (strncmp(str, "0x", 2) == 0 || strncmp(str, "0X", 2) == 0) {
            sscanf(str + 2, "%hx", &id);
        } else {
            sscanf(str, "%hu", &id);
        }
    }
    return id;
}

/**
 * @brief 将整数设备ID转为字符串
 */
static void device_id_to_str(uint16_t id, char *buf, size_t len)
{
    snprintf(buf, len, "0x%04X", id);
}

/**
 * @brief 发送响应报文
 * @param device_id 设备ID
 * @param msg_type 报文类型
 * @param content 内容数据
 * @param content_len 内容长度
 */
static void send_response(uint16_t device_id, uint8_t msg_type, const uint8_t *content, uint16_t content_len)
{
    uint16_t total_len = FRAME_MIN_LEN + content_len;
    uint16_t idx = 0;

    /* 帧头 */
    tx_buffer[idx++] = FRAME_HEAD_H;
    tx_buffer[idx++] = FRAME_HEAD_L;

    /* 设备ID (大端) */
    tx_buffer[idx++] = (device_id >> 8) & 0xFF;
    tx_buffer[idx++] = device_id & 0xFF;

    /* 报文类型 */
    tx_buffer[idx++] = msg_type;

    /* 报文长度 (大端) */
    tx_buffer[idx++] = (total_len >> 8) & 0xFF;
    tx_buffer[idx++] = total_len & 0xFF;

    /* 协议版本 */
    tx_buffer[idx++] = PROTOCOL_VERSION;

    /* 内容 */
    if (content && content_len > 0) {
        memcpy(&tx_buffer[idx], content, content_len);
        idx += content_len;
    }

    /* CRC16 (大端, 计算范围: 从帧头到内容) */
    uint16_t crc = crc16_modbus(&tx_buffer[0], idx);
    tx_buffer[idx++] = (crc >> 8) & 0xFF;
    tx_buffer[idx++] = crc & 0xFF;

    /* 帧尾 */
    tx_buffer[idx++] = FRAME_TAIL_H;
    tx_buffer[idx++] = FRAME_TAIL_L;

    /* 发送 */
    for (uint16_t i = 0; i < idx; i++) {
        usart_data_transmit(DEBUG_USART, tx_buffer[i]);
        while (RESET == usart_flag_get(DEBUG_USART, USART_FLAG_TBE));
    }
}

/**
 * @brief 处理修改设备ID命令 (0x01)
 */
static int cmd_handle_set_device_id(uint16_t src_device_id, const uint8_t *content, uint16_t content_len)
{
    if (content_len < 2) return -1;

    /* 解析新设备ID (大端) */
    uint16_t new_id = ((uint16_t)content[0] << 8) | content[1];

    /* 更新本机设备ID */
    s_local_device_id = new_id;

    /* 更新字符串形式并保存 */
    device_id_to_str(new_id, g_device_id, sizeof(g_device_id));
    config_save_to_flash();

    /* 发送响应: 类型0xFF, 无内容 */
    send_response(new_id, RSP_OK, NULL, 0);

    return 0;
}

/**
 * @brief 处理读取设备ID命令 (0x41)
 */
static int cmd_handle_get_device_id(uint16_t src_device_id)
{
    uint8_t content[3];

    /* 同步本机设备ID */
    s_local_device_id = parse_device_id_str(g_device_id);

    /* 内容: 0x41 + 2字节设备ID */
    content[0] = CMD_GET_DEVICE_ID;
    content[1] = (s_local_device_id >> 8) & 0xFF;
    content[2] = s_local_device_id & 0xFF;

    /* 发送响应: 类型0x02 */
    send_response(s_local_device_id, RSP_ACK, content, 3);

    return 0;
}

/**
 * @brief 处理时间设置命令 (0x03)
 */
static int cmd_handle_set_time(uint16_t src_device_id, const uint8_t *content, uint16_t content_len)
{
    if (content_len < 4) return -1;

    /* 解析Unix时间戳 (大端, 4字节) */
    uint32_t timestamp = ((uint32_t)content[0] << 24) |
                         ((uint32_t)content[1] << 16) |
                         ((uint32_t)content[2] << 8) |
                         content[3];

    /* Unix时间戳转换为标准时间 (简化实现, 北京时间UTC+8) */
    timestamp += 8 * 3600;  /* 时区偏移 */

    uint32_t days = timestamp / 86400;
    uint32_t secs = timestamp % 86400;

    /* 计算年月日 */
    uint16_t year = 1970;
    while (1) {
        uint16_t days_in_year = ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0) ? 366 : 365;
        if (days < days_in_year) break;
        days -= days_in_year;
        year++;
    }

    uint8_t month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if ((year % 4 == 0 && year % 100 != 0) || year % 400 == 0) {
        month_days[1] = 29;
    }

    uint8_t month = 1;
    for (int i = 0; i < 12; i++) {
        if (days < month_days[i]) break;
        days -= month_days[i];
        month++;
    }

    uint8_t day = days + 1;
    uint8_t hour = secs / 3600;
    uint8_t minute = (secs % 3600) / 60;
    uint8_t second = secs % 60;

    /* 设置RTC时间 */
    standard_time_t new_time;
    new_time.year = year;
    new_time.month = month;
    new_time.day = day;
    new_time.hour = hour;
    new_time.minute = minute;
    new_time.second = second;
    new_time.day_of_week = 1;

    rtc_set_current_time(&new_time);

    /* 同步本机设备ID */
    s_local_device_id = parse_device_id_str(g_device_id);

    /* 发送响应: 类型0xFF, 无内容 */
    send_response(s_local_device_id, RSP_OK, NULL, 0);

    return 0;
}

/**
 * @brief 处理二进制报文
 */
int protocol_bin_process(const uint8_t *data, uint16_t len)
{
    /* 长度检查 */
    if (len < FRAME_MIN_LEN) {
        my_printf(DEBUG_USART, "[BIN] len too short: %d\r\n", len);
        return -1;
    }

    /* 帧头检查 */
    if (data[0] != FRAME_HEAD_H || data[1] != FRAME_HEAD_L) {
        my_printf(DEBUG_USART, "[BIN] head error\r\n");
        return -2;
    }

    /* 解析帧长度 (大端) */
    uint16_t frame_len = ((uint16_t)data[OFFSET_LENGTH] << 8) | data[OFFSET_LENGTH + 1];
    my_printf(DEBUG_USART, "[BIN] frame_len=%d\r\n", frame_len);

    if (frame_len > len || frame_len < FRAME_MIN_LEN) {
        my_printf(DEBUG_USART, "[BIN] frame_len invalid\r\n");
        return -3;
    }

    /* 帧尾检查 */
    if (data[frame_len - 2] != FRAME_TAIL_H || data[frame_len - 1] != FRAME_TAIL_L) {
        my_printf(DEBUG_USART, "[BIN] tail error: %02X %02X\r\n", data[frame_len-2], data[frame_len-1]);
        return -4;
    }

    /* CRC校验 (校验范围: 从帧头到内容, 不含CRC和帧尾) */
    uint16_t crc_calc_len = frame_len - 2 - 2;  /* 减去CRC、帧尾 */
    uint16_t crc_calc = crc16_modbus(&data[0], crc_calc_len);

    /* CRC在报文中是大端存储 (高字节在前) */
    uint16_t crc_recv = ((uint16_t)data[frame_len - 4] << 8) | data[frame_len - 3];

    my_printf(DEBUG_USART, "[BIN] CRC range=%d calc=%04X recv=%04X\r\n",
              crc_calc_len, crc_calc, crc_recv);

    if (crc_calc != crc_recv) {
        my_printf(DEBUG_USART, "[BIN] CRC mismatch\r\n");
        return -5;
    }

    /* 解析设备ID (大端) */
    uint16_t device_id = ((uint16_t)data[OFFSET_DEVICE_ID] << 8) | data[OFFSET_DEVICE_ID + 1];

    /* 报文类型 */
    uint8_t msg_type = data[OFFSET_MSG_TYPE];

    my_printf(DEBUG_USART, "[BIN] device_id=%04X cmd=%02X\r\n", device_id, msg_type);

    /* 协议版本检查 */
    if (data[OFFSET_VERSION] != PROTOCOL_VERSION) {
        my_printf(DEBUG_USART, "[BIN] version error: %02X\r\n", data[OFFSET_VERSION]);
        return -6;
    }

    /* 计算内容长度 */
    uint16_t content_len = frame_len - FRAME_MIN_LEN;
    const uint8_t *content = (content_len > 0) ? &data[OFFSET_CONTENT] : NULL;

    /* 根据命令类型处理 */
    switch (msg_type) {
        case CMD_SET_DEVICE_ID:
            my_printf(DEBUG_USART, "[BIN] -> CMD_SET_DEVICE_ID\r\n");
            return cmd_handle_set_device_id(device_id, content, content_len);

        case CMD_GET_DEVICE_ID:
            my_printf(DEBUG_USART, "[BIN] -> CMD_GET_DEVICE_ID\r\n");
            return cmd_handle_get_device_id(device_id);

        case CMD_SET_TIME:
            my_printf(DEBUG_USART, "[BIN] -> CMD_SET_TIME\r\n");
            return cmd_handle_set_time(device_id, content, content_len);

        default:
            my_printf(DEBUG_USART, "[BIN] unknown cmd: %02X\r\n", msg_type);
            return -7;  /* 未知命令 */
    }
}

/**
 * @brief 单个ASCII HEX字符转数值
 */
static int hex_char_to_val(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/**
 * @brief 判断是否为ASCII HEX格式的二进制报文
 */
bool protocol_is_ascii_hex_frame(const uint8_t *data, uint16_t len)
{
    if (len < 4) return false;

    /* 检查是否以 "AA55" 或 "aa55" 开头 */
    if ((data[0] == 'A' || data[0] == 'a') &&
        (data[1] == 'A' || data[1] == 'a') &&
        (data[2] == '5') &&
        (data[3] == '5')) {
        return true;
    }
    return false;
}

/**
 * @brief 将ASCII HEX字符串转换为二进制并处理
 */
int protocol_ascii_hex_process(const uint8_t *ascii_data, uint16_t ascii_len)
{
    static uint8_t bin_buffer[128];
    uint16_t bin_len = 0;

    /* 跳过可能的空格和换行符，只处理有效的HEX字符 */
    for (uint16_t i = 0; i < ascii_len && bin_len < sizeof(bin_buffer); ) {
        /* 跳过空格、换行等 */
        while (i < ascii_len && (ascii_data[i] == ' ' || ascii_data[i] == '\r' ||
               ascii_data[i] == '\n' || ascii_data[i] == '\t')) {
            i++;
        }
        if (i >= ascii_len) break;

        /* 获取高4位 */
        int high = hex_char_to_val(ascii_data[i]);
        if (high < 0) break;
        i++;

        if (i >= ascii_len) break;

        /* 获取低4位 */
        int low = hex_char_to_val(ascii_data[i]);
        if (low < 0) break;
        i++;

        /* 组合成一个字节 */
        bin_buffer[bin_len++] = (high << 4) | low;
    }

    my_printf(DEBUG_USART, "[HEX->BIN] converted %d bytes\r\n", bin_len);

    if (bin_len < FRAME_MIN_LEN) {
        my_printf(DEBUG_USART, "[HEX->BIN] too short\r\n");
        return -1;
    }

    /* 调用二进制处理函数 */
    return protocol_bin_process(bin_buffer, bin_len);
}
