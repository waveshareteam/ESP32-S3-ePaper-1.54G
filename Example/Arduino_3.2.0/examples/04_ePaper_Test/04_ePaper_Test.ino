#include "EPD_1in69e.h"
#include "GUI_Paint.h"
#include "fonts.h"
#include "ImageData.h"

void setup()
{
    printf("EPD_1IN69E_test Demo\r\n");
    DEV_Module_Init();

    printf("e-Paper Init and Clear...\r\n");
    if (!EPD_1IN69E_Init(0xFF)) return;
    EPD_1IN69E_Clear(EPD_WHITE);
    DEV_Delay_ms(2000);

    //Create a new image cache
    UBYTE *Image;
    UDOUBLE Imagesize = ((EPD_WIDTH % 2 == 0)? (EPD_WIDTH / 2 ): (EPD_WIDTH / 2 + 1)) * EPD_HEIGHT;
    if ((Image = (UBYTE *)malloc(Imagesize)) == NULL) {
        printf("Failed to apply for image memory...\r\n");
        EPD_1IN69E_Sleep();
        return;
    }

    printf("Paint_NewImage\r\n");
    Paint_NewImage(Image, EPD_WIDTH, EPD_HEIGHT, 0, EPD_WHITE);
    Paint_SetScale(6);

#if 1   // Show  image 
    printf("show bmp--------------\r\n");
    EPD_1IN69E_Display(Image6color);
    DEV_Delay_ms(3000);
#endif

#if 1   // Drawing on the image
    Paint_NewImage(Image, EPD_WIDTH, EPD_HEIGHT, 0, EPD_WHITE);
    Paint_SetScale(6);
    printf("SelectImage:BlackImage\r\n");
    Paint_SelectImage(Image);
    Paint_Clear(EPD_WHITE);

    printf("Drawing:BlackImage\r\n");
    Paint_DrawPoint(60, 190, EPD_RED, DOT_PIXEL_1X1, DOT_STYLE_DFT);
    Paint_DrawPoint(60, 200, EPD_BLUE, DOT_PIXEL_2X2, DOT_STYLE_DFT);
    Paint_DrawPoint(60, 210, EPD_GREEN, DOT_PIXEL_3X3, DOT_STYLE_DFT);

    Paint_DrawLine(70, 180, 120, 230, EPD_YELLOW, DOT_PIXEL_1X1, LINE_STYLE_SOLID);
    Paint_DrawLine(120, 180, 70, 230, EPD_YELLOW, DOT_PIXEL_1X1, LINE_STYLE_SOLID);

    Paint_DrawRectangle(70, 180, 120, 230, EPD_BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    Paint_DrawRectangle(130, 180, 180, 230, EPD_BLACK, DOT_PIXEL_1X1, DRAW_FILL_FULL);

    Paint_DrawCircle(95, 205, 20, EPD_BLACK, DOT_PIXEL_1X1, DRAW_FILL_EMPTY);
    Paint_DrawCircle(155, 205, 20, EPD_WHITE, DOT_PIXEL_1X1, DRAW_FILL_FULL);

    Paint_DrawLine(135, 205, 175, 205, EPD_YELLOW, DOT_PIXEL_1X1, LINE_STYLE_DOTTED);
    Paint_DrawLine(155, 185, 155, 225, EPD_YELLOW, DOT_PIXEL_1X1, LINE_STYLE_DOTTED);

    Paint_DrawString_CN(60, 235, "你好abc", &Font12CN, EPD_BLACK, EPD_WHITE);
    Paint_DrawString_CN(60, 265, "微雪电子", &Font24CN, EPD_WHITE, EPD_BLACK);

    Paint_DrawNum(60, 130, 123456789, &Font12, EPD_BLACK, EPD_WHITE);
    Paint_DrawNum(60, 150, 987654321, &Font12, EPD_WHITE, EPD_BLACK);

    const char title[] = "waveshare";
    const UWORD titleColors[] = {EPD_WHITE, EPD_GREEN, EPD_BLUE, EPD_RED, EPD_YELLOW, EPD_BLACK};
    // Keep the text block centered on the reference column despite the different font size.
    const int titleWidth = (sizeof(title) - 1) * Font24.Width;
    const UWORD titleX = 200 + (9 * 16 - titleWidth) / 2;
    const UWORD titleY = 110 + (31 - Font24.Height) / 2;
    for (UWORD row = 0; row < sizeof(titleColors) / sizeof(titleColors[0]); ++row) {
        const UWORD background = titleColors[row] == EPD_BLACK ? EPD_WHITE : EPD_BLACK;
        Paint_DrawString_EN(titleX, titleY + row * 30, title, &Font24, titleColors[row], background);
    }

    printf("EPD_Display\r\n");
    EPD_1IN69E_Display(Image);
    DEV_Delay_ms(3000);
#endif

    printf("Clear...\r\n");
    EPD_1IN69E_Clear(EPD_WHITE);
    DEV_Delay_ms(500);
    printf("Goto Sleep...\r\n");
    EPD_1IN69E_Sleep();
    free(Image);
    Image = NULL;
    DEV_Delay_ms(2000);

}

void loop()
{
    
}
