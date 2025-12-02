// spi_port.c
#include "spi_port.h"

/*!
    \brief      SPI port initialization
    \param[in]  none
    \param[out] none
    \retval     none
*/
void spi_port_init(void)
{
    spi_parameter_struct spi_init_struct;
    
    // 使能时钟
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_SPI0);
    
    // 配置SPI引脚
    gpio_init(GPIOA, GPIO_MODE_AF_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_5|GPIO_PIN_7);  // SCK, MOSI
    gpio_init(GPIOA, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_50MHZ, GPIO_PIN_6);       // MISO
    
    // 配置CS引脚
    gpio_init(AD3344_CS_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_50MHZ, AD3344_CS_PIN);
    SPI_SET_CS();  // 初始状态拉高
    
    // 配置SPI参数
    spi_struct_para_init(&spi_init_struct);
    spi_init_struct.device_mode = SPI_MASTER;
    spi_init_struct.trans_mode = SPI_TRANSMODE_FULLDUPLEX;
    spi_init_struct.frame_size = SPI_FRAMESIZE_8BIT;
    spi_init_struct.nss = SPI_NSS_SOFT;
    spi_init_struct.endian = SPI_ENDIAN_MSB;
    spi_init_struct.clock_polarity_phase = SPI_CK_PL_LOW_PH_1EDGE;
    spi_init_struct.prescale = SPI_PSC_16;  // 根据ADC要求调整
    
    spi_init(SPI_PERIPH, &spi_init_struct);
    spi_enable(SPI_PERIPH);
}

/*!
    \brief      SPI 16-bit transmit and receive
    \param[in]  data: data to be transmitted
    \param[out] none
    \retval     received data
*/
uint16_t ad3344_spi_txrx16bit(uint16_t data)
{
    uint16_t rx_data = 0;
    
    // 发送高8位
    while(RESET == spi_i2s_flag_get(SPI_PERIPH, SPI_FLAG_TBE));
    spi_i2s_data_transmit(SPI_PERIPH, (data >> 8) & 0xFF);
    while(RESET == spi_i2s_flag_get(SPI_PERIPH, SPI_FLAG_RBNE));
    rx_data = (spi_i2s_data_receive(SPI_PERIPH) << 8);
    
    // 发送低8位
    while(RESET == spi_i2s_flag_get(SPI_PERIPH, SPI_FLAG_TBE));
    spi_i2s_data_transmit(SPI_PERIPH, data & 0xFF);
    while(RESET == spi_i2s_flag_get(SPI_PERIPH, SPI_FLAG_RBNE));
    rx_data |= spi_i2s_data_receive(SPI_PERIPH);
    
    return rx_data;
}



