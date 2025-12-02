// spi_port.h
#ifndef __SPI_PORT_H
#define __SPI_PORT_H

#include "gd32f4xx.h"

// SPI硬件定义
#define SPI_PERIPH          SPI0
#define AD3344_CS_PORT      GPIOA
#define AD3344_CS_PIN       GPIO_PIN_4

// CS控制宏
#define SPI_CLR_CS()        gpio_bit_reset(AD3344_CS_PORT, AD3344_CS_PIN)
#define SPI_SET_CS()        gpio_bit_set(AD3344_CS_PORT, AD3344_CS_PIN)

// 函数声明
void spi_port_init(void);
uint16_t ad3344_spi_txrx16bit(uint16_t data);

#endif

