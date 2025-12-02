// 存储管理模块，实现采样、超限、日志、加密数据的自动分文件存储
// 设计目标：低耦合、自动分文件、接口统一，便于维护和扩展
#include "storage_app.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../Components/fatfs/ff.h"

#define SAMPLE_DIR      "sample"      // 普通采样数据目录
#define OVERLIMIT_DIR   "overLimit"   // 超限数据目录
#define LOG_DIR         "log"         // 日志目录
#define HIDE_DIR        "hideData"    // 加密数据目录
#define SAMPLE_MAX      10             // 每个文件存储10条数据
#define LOG_ID_FILE     "log_id.dat"  // 日志ID持久化文件

// 各类数据的计数器和文件句柄
static uint16_t sample_count = 0;
static uint16_t overlimit_count = 0;
static uint16_t hide_count = 0;
static uint16_t log_count = 0;
static uint32_t log_id = 0; // 日志文件编号（上电次数）
static FIL sample_fp, overlimit_fp, hide_fp, log_fp;
static char sample_filename[64];
static char overlimit_filename[64];
static char hide_filename[64];
static char log_filename[64];

// 辅助：获取当前时间字符串（yyyyMMddHHmmss），用于文件命名
static void get_datetime_str(char* buf, size_t len) {
    // 这里应从RTC获取真实时间，示例用固定值
    snprintf(buf, len, "20250101003010");
}
// 辅助：确保目录存在，不存在则自动创建
static void ensure_dir(const char* dir) {
    FRESULT res;
    DIR d;
    res = f_opendir(&d, dir);
    if (res != FR_OK) f_mkdir(dir);
}
// 辅助：加载日志ID（断电自增，TF卡清空不影响）
static void load_log_id(void) {
    FIL f;
    UINT br;
    if (f_open(&f, LOG_ID_FILE, FA_READ) == FR_OK) {
        f_read(&f, &log_id, sizeof(log_id), &br);
        f_close(&f);
    } else {
        log_id = 0;
    }
}
// 辅助：保存日志ID
static void save_log_id(void) {
    FIL f;
    UINT bw;
    if (f_open(&f, LOG_ID_FILE, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK) {
        f_write(&f, &log_id, sizeof(log_id), &bw);
        f_close(&f);
    }
}
// 存储系统初始化，自动建目录、加载日志ID、创建日志文件
void storage_init(void) {
    ensure_dir(SAMPLE_DIR);
    ensure_dir(OVERLIMIT_DIR);
    ensure_dir(LOG_DIR);
    ensure_dir(HIDE_DIR);
    load_log_id();
    snprintf(log_filename, sizeof(log_filename), LOG_DIR"/log%lu.txt", log_id);
    f_open(&log_fp, log_filename, FA_WRITE | FA_CREATE_ALWAYS);
    log_id++;
    save_log_id();
    log_count = 0;
}
// 存储普通采样数据，每10条自动新建新文件
void storage_save_sample(const char* time, float voltage) {
    if (sample_count % SAMPLE_MAX == 0) {
        if (sample_count > 0) f_close(&sample_fp);
        char datetime[20];
        get_datetime_str(datetime, sizeof(datetime));
        snprintf(sample_filename, sizeof(sample_filename), SAMPLE_DIR"/sampleData%s.txt", datetime);
        f_open(&sample_fp, sample_filename, FA_WRITE | FA_CREATE_ALWAYS);
    }
    char line[64];
    snprintf(line, sizeof(line), "%s,%.2f\r\n", time, voltage);
    UINT bw;
    f_write(&sample_fp, line, strlen(line), &bw);
    sample_count++;
}
// 存储超限采样数据，每10条自动新建新文件
void storage_save_overlimit(const char* time, float voltage) {
    if (overlimit_count % SAMPLE_MAX == 0) {
        if (overlimit_count > 0) f_close(&overlimit_fp);
        char datetime[20];
        get_datetime_str(datetime, sizeof(datetime));
        snprintf(overlimit_filename, sizeof(overlimit_filename), OVERLIMIT_DIR"/overLimit%s.txt", datetime);
        f_open(&overlimit_fp, overlimit_filename, FA_WRITE | FA_CREATE_ALWAYS);
    }
    char line[64];
    snprintf(line, sizeof(line), "%s,%.2f\r\n", time, voltage);
    UINT bw;
    f_write(&overlimit_fp, line, strlen(line), &bw);
    overlimit_count++;
}
// 存储日志，每次写一行，断电前都写同一文件
void storage_save_log(const char* logstr) {
    UINT bw;
    f_write(&log_fp, logstr, strlen(logstr), &bw);
    f_write(&log_fp, "\r\n", 2, &bw);
    log_count++;
}
// 存储加密（hide）数据，每10条自动新建新文件，明文和HEX同时存
void storage_save_hide(const char* time, float voltage, const char* hexstr) {
    if (hide_count % SAMPLE_MAX == 0) {
        if (hide_count > 0) f_close(&hide_fp);
        char datetime[20];
        get_datetime_str(datetime, sizeof(datetime));
        snprintf(hide_filename, sizeof(hide_filename), HIDE_DIR"/hideData%s.txt", datetime);
        f_open(&hide_fp, hide_filename, FA_WRITE | FA_CREATE_ALWAYS);
    }
    char line[80];
    snprintf(line, sizeof(line), "%s,%s,%.2f\r\n", time, hexstr, voltage); // 同时存明文和密文
    UINT bw;
    f_write(&hide_fp, line, strlen(line), &bw);
    hide_count++;
}
