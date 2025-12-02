/* Licence
* Company: MCUSTUDIO
* Auther: Ahypnis.
* Version: V0.10
* Time: 2025/05/15
* Note:
*/
#include "mcu_cmic_gd32f470vet6.h"
#include "sampler_app.h" // 添加采样控制头文件
#include "led_app.h"     // 添加LED应用层头文件
#include "selftest_app.h" // 添加自检和配置管理头文件
#include "system_init.h" // 添加系统初始化头文件


int main(void)
{
#ifdef __FIRMWARE_VERSION_DEFINE
    uint32_t fw_ver = 0;
#endif
    systick_config();
    init_cycle_counter(false);
    delay_ms(200); // Wait download if SWIO be set to GPIO
    
#ifdef __FIRMWARE_VERSION_DEFINE
    fw_ver = gd32f4xx_firmware_version_get();
    /* print firmware version */
    //printf("\r\nGD32F4xx series firmware version: V%d.%d.%d", (uint8_t)(fw_ver >> 24), (uint8_t)(fw_ver >> 16), (uint8_t)(fw_ver >> 8));
#endif /* __FIRMWARE_VERSION_DEFINE */
    
    bsp_led_init();
    bsp_btn_init();
    bsp_oled_init();
    bsp_gd25qxx_init();
    bsp_usart_init();
    bsp_adc_init();
    bsp_dac_init();
    bsp_rtc_init();

    sd_fatfs_init();
    app_btn_init();
    OLED_Init();
    oled_clear();
//	ad3344_init();
    // LED应用层初始化，确保所有LED在上电时处于熄灭状态
    led_app_init();

    // 系统启动初始化 - 显示系统初始化信息和设备ID
    system_startup_init();

    // 从Flash读取配置参数
    config_read_from_flash();

    // 应用层初始化（不再输出系统提示，因为已在system_startup_init中处理）
    // 使用静默初始化函数，避免重复输出系统信息
    sampler_ctrl_init_silent();

    // 底层自检和存储测试延后
    //test_spi_flash(); // 屏蔽底层自检输出
    //sd_fatfs_test();  // 屏蔽底层自检输出
    
    scheduler_init();
    while(1) 
			{
        scheduler_run();
    }
}

#ifdef GD_ECLIPSE_GCC
/* retarget the C library printf function to the USART, in Eclipse GCC environment */
int __io_putchar(int ch)
{
    usart_data_transmit(EVAL_COM0, (uint8_t)ch);
    while(RESET == usart_flag_get(EVAL_COM0, USART_FLAG_TBE));
    return ch;
}
#else
/* retarget the C library printf function to the USART */
int fputc(int ch, FILE *f)
{
    usart_data_transmit(USART0, (uint8_t)ch);
    while(RESET == usart_flag_get(USART0, USART_FLAG_TBE));
    return ch;
}
#endif /* GD_ECLIPSE_GCC */
