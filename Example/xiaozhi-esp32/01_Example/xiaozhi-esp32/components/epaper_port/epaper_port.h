#ifndef EPAPER_DRIVER_H
#define EPAPER_DRIVER_H

#include "GUI_BMPfile.h"
#include "GUI_Paint.h"
#include "ImageData.h"


#define UBYTE   uint8_t
#define UWORD   uint16_t
#define UDOUBLE uint32_t

// Display resolution
#define EXAMPLE_LCD_WIDTH       400
#define EXAMPLE_LCD_HEIGHT      400
#define EPD_WIDTH       400
#define EPD_HEIGHT      400
#define EPD_SIZE                80000

#define EPD_BLACK               0x0
#define EPD_WHITE               0x1
#define EPD_YELLOW              0x2
#define EPD_RED                 0x3
#define EPD_BLUE                0x5
#define EPD_GREEN               0x6

// Refresh mode
#define Partial_refresh         0
#define Global_refresh          1

#ifdef __cplusplus
extern "C" {
#endif

void EPD_Init(unsigned char temptr_opt);
void EPD_Clear(UBYTE color);
void EPD_Display(const UBYTE *Image);
void EPD_Sleep(void);

#ifdef __cplusplus
}
#endif



#endif // !EPAPER_PORT_H
