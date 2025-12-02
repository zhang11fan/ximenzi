#ifndef SAMPLER_APP_H_
#define SAMPLER_APP_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>  // for size_t

// 采样周期枚举，表示采样的时间间隔（秒）
typedef enum {
    SAMPLER_CYCLE_5S = 5,   // 5秒采样一次
    SAMPLER_CYCLE_10S = 10, // 10秒采样一次
    SAMPLER_CYCLE_15S = 15  // 15秒采样一次
} sampler_cycle_t;

// 采样数据输出格式枚举
typedef enum {
    SAMPLER_OUTPUT_NORMAL = 0, // 普通文本格式输出
    SAMPLER_OUTPUT_HIDE   = 1  // HEX隐藏格式输出
} sampler_output_format_t;

// 初始化采样控制器，系统启动时调用，重置采样状态
void sampler_ctrl_init(void);
// 静默初始化采样控制器（不输出系统信息，仅初始化状态）
void sampler_ctrl_init_silent(void);
// 启动采样流程，进入定时采样状态
void sampler_ctrl_start(void);
// 停止采样流程，采样任务暂停
void sampler_ctrl_stop(void);
// 切换采样启停状态（如按键翻转）
void sampler_ctrl_toggle(void);
// 设置采样周期（单位：秒），并可持久化保存
void sampler_ctrl_set_cycle(sampler_cycle_t cycle);
// 切换采样数据输出格式（普通/HEX），如hide/unhide指令
void sampler_ctrl_set_output_format(sampler_output_format_t fmt);
// 查询当前采样数据输出格式
sampler_output_format_t sampler_ctrl_get_output_format(void);
// 串口命令入口，解析如start/stop/hide/unhide等指令
void sampler_ctrl_uart_cmd(const char* cmd);
// 按键事件入口，处理按键ID对应的采样控制
void sampler_ctrl_key_event(uint8_t key_id);
// 需周期调用的采样调度函数，建议10ms或更快定时调用
void sampler_ctrl_periodic(void);
// 查询采样是否处于激活状态（只读接口）
bool sampler_ctrl_is_active(void);

// 数据查询接口（供OLED等模块使用，低耦合设计）
float sampler_get_current_voltage(void);
bool sampler_is_voltage_updated(void);

// 超限状态查询接口（可扩展设计）
bool sampler_is_over_limit(void);
float sampler_get_limit_threshold(void);

// 时间格式化接口（供其他模块使用）
void sampler_get_time_string(char* buf, size_t len);
void sampler_get_datetime_string(char* buf, size_t len);

// 兼容旧接口，便于btn_app/usart_app等模块复用
static inline void sampler_on_key_event(uint8_t key_id) { sampler_ctrl_key_event(key_id); }
static inline void sampler_on_uart_cmd(const char* cmd) { sampler_ctrl_uart_cmd(cmd); }

#endif // SAMPLER_APP_H_
