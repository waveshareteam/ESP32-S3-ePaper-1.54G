#ifndef _DEV_CONFIG_H_
#define _DEV_CONFIG_H_

#include <stdio.h>
#include <string.h>
#include "driver/gpio.h"


#define UBYTE   uint8_t
#define UWORD   uint16_t
#define UDOUBLE uint32_t


/**
 * GPIO config
**/
// #define EPD_SCLK_PIN    11
// #define EPD_MOSI_PIN    12
// #define EPD_CS_PIN      10
// #define EPD_DC_PIN      9
// #define EPD_RST_PIN     46
// #define EPD_BUSY_PIN    3


#define EPD_SCLK_PIN    11
#define EPD_MOSI_PIN    12
#define EPD_CS0_PIN     9
#define EPD_CS1_PIN     10
#define EPD_DC_PIN      8
#define EPD_RST_PIN     7
#define EPD_BUSY_PIN    6
#define EPD_MS_PIN      13


#define EPD_SCLK_PIN_1      gpio_set_level(EPD_SCLK_PIN,1)
#define EPD_SCLK_PIN_0      gpio_set_level(EPD_SCLK_PIN,0)
#define EPD_MOSI_PIN_1      gpio_set_level(EPD_MOSI_PIN,1)
#define EPD_MOSI_PIN_0      gpio_set_level(EPD_MOSI_PIN,0)
#define Read_EPD_MOSI_PIN   gpio_get_level(EPD_MOSI_PIN)

#define EPD_RST_PIN_1       gpio_set_level(EPD_RST_PIN,1)
#define EPD_RST_PIN_0       gpio_set_level(EPD_RST_PIN,0)

#define EPD_CS0_PIN_1       gpio_set_level(EPD_CS0_PIN,1)
#define EPD_CS0_PIN_0       gpio_set_level(EPD_CS0_PIN,0)
#define EPD_CS1_PIN_1       gpio_set_level(EPD_CS1_PIN,1)
#define EPD_CS1_PIN_0       gpio_set_level(EPD_CS1_PIN,0)

#define EPD_DC_PIN_1        gpio_set_level(EPD_DC_PIN,1)
#define EPD_DC_PIN_0        gpio_set_level(EPD_DC_PIN,0)

#define EPD_MS_PIN_1        gpio_set_level(EPD_MS_PIN,1)
#define EPD_MS_PIN_0        gpio_set_level(EPD_MS_PIN,0)

#define ReadBusy            gpio_get_level(EPD_BUSY_PIN)

// Used to decide whether to use 3-line SPI or 4-line SPI
#define SPI_line 1

/*------------------------------------------------------------------------------------------------------*/
#ifdef __cplusplus
extern "C" {
#endif

void DEV_Digital_Write(UWORD Pin, UBYTE Value);
UBYTE DEV_Digital_Read(UWORD Pin);

#if SPI_line

void DEV_SPI_SendData(UBYTE Reg);
void DEV_SPI_SendnData(UBYTE *Data, UDOUBLE Len);
UBYTE DEV_SPI_ReadData();

#else

void DEV_SPI_SendData_Command(UBYTE Reg);
void DEV_SPI_SendData_Data(UBYTE Reg);
void DEV_SPI_SendnData_Data(UBYTE *Data, UDOUBLE Len);
UBYTE DEV_SPI_ReadData_Data();

#endif

void DEV_GPIO_Init(void);
void DEV_Delay_ms(UDOUBLE xms);
UBYTE DEV_Module_Init(void);

#ifdef __cplusplus
}
#endif


#endif
