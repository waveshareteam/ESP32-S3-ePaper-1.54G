#pragma once

#include <Arduino.h>

using UBYTE = uint8_t;
using UWORD = uint16_t;
using UDOUBLE = uint32_t;

constexpr uint8_t EPD_SCLK_PIN = 11;
constexpr uint8_t EPD_MOSI_PIN = 12;
constexpr uint8_t EPD_CS0_PIN = 9;
constexpr uint8_t EPD_CS1_PIN = 10;
constexpr uint8_t EPD_DC_PIN = 8;
constexpr uint8_t EPD_RST_PIN = 7;
constexpr uint8_t EPD_BUSY_PIN = 6;
constexpr uint8_t EPD_MS_PIN = 13;

#define DEV_Digital_Write digitalWrite
#define DEV_Digital_Read digitalRead
#define DEV_Delay_ms delay

void DEV_Module_Init();
bool DEV_EpaperPower(bool enabled);
void DEV_SPI_SendData(UBYTE data);
UBYTE DEV_SPI_ReadData();