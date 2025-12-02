/*
 * ADC采样模块，负责采集模拟信号并存入全局变量
 * 设计目标：接口简单，采样控制模块通过全局变量获取电压
 */
#include "mcu_cmic_gd32f470vet6.h"

extern uint16_t adc_value[1];      // 当前ADC采样值
extern uint16_t convertarr[CONVERT_NUM]; // 采样结果缓存

/**
 * @brief ADC采样任务，周期调用，更新采样值
 */
void adc_task(void)
{
    convertarr[0] = adc_value[0]; // 采样值转存
}

