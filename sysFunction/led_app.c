/* Licence
* Company: MCUSTUDIO
* Auther: Ahypnis.
* Version: V0.10
* Time: 2025/06/05
* Note:
*/
/*
 * LED控制模块，负责LED1/LED2的显示和状态管理
 * 设计目标：接口简单，采样控制模块独立管理LED状态
 */
#include "mcu_cmic_gd32f470vet6.h"

uint8_t ucLed[2] = {0, 0}; // ucLed[0]=LED1, ucLed[1]=LED2，初始化为熄灭状态

/**
 * @brief 控制LED1和LED2的亮灭
 * @param ucLed LED状态数组，ucLed[0]=LED1, ucLed[1]=LED2
 * 注意：由于硬件设计，LED是低电平点亮，高电平熄灭
 */
void led_disp(uint8_t *ucLed)
{
    // 使用正确的LED控制宏（LED_ON/LED_OFF），而不是LED_SET
    // 因为LED_SET的逻辑与LED_ON/LED_OFF相反
    if (ucLed[0]) {
        LED1_ON;   // 点亮LED1
    } else {
        LED1_OFF;  // 熄灭LED1
    }

    if (ucLed[1]) {
        LED2_ON;   // 点亮LED2
    } else {
        LED2_OFF;  // 熄灭LED2
    }
}

/**
 * @brief LED应用层初始化，确保所有LED在上电时处于熄灭状态
 * 设计目标：不干扰其他LED响应逻辑，只确保初始状态正确
 */
void led_app_init(void)
{
    // 确保应用层LED状态数组为熄灭状态
    ucLed[0] = 0;  // LED1熄灭
    ucLed[1] = 0;  // LED2熄灭

    // 立即应用到硬件，确保物理LED也是熄灭状态
    led_disp(ucLed);

    // 确保所有其他LED也处于熄灭状态（使用正确的熄灭宏）
    LED3_OFF;
    LED4_OFF;
    LED5_OFF;
    LED6_OFF;
}

/**
 * @brief LED任务，周期调用，刷新LED状态
 */
void led_task(void)
{
    led_disp(ucLed);
}

