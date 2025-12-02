#ifndef STORAGE_APP_H_
#define STORAGE_APP_H_

#include <stdint.h>
#include <stdbool.h>

// 存储系统初始化，启动时调用，自动建目录、加载日志ID
void storage_init(void);
// 存储普通采样数据（时间+电压），每10条自动新建文件
void storage_save_sample(const char* time, float voltage);
// 存储超限采样数据（时间+电压），每10条自动新建文件
void storage_save_overlimit(const char* time, float voltage);
// 存储日志（如操作、事件），本次上电期间写同一文件
void storage_save_log(const char* logstr);
// 存储加密（hide）数据（时间+HEX+明文电压），每10条自动新建文件
void storage_save_hide(const char* time, float voltage, const char* hexstr);

#endif // STORAGE_APP_H_
