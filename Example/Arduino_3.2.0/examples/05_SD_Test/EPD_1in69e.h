#pragma once
#include "DEV_Config.h"

// Display resolution
#define EPD_WIDTH               400
#define EPD_HEIGHT              400
#define EPD_SIZE                80000

#define EPD_BLACK               0x0
#define EPD_WHITE               0x1
#define EPD_YELLOW              0x2
#define EPD_RED                 0x3
#define EPD_BLUE                0x5
#define EPD_GREEN               0x6

bool EPD_1IN69E_Init(unsigned char temperature);
void EPD_1IN69E_Clear(UBYTE color);
void EPD_1IN69E_Display(const UBYTE *image);
void EPD_1IN69E_Sleep(void);
