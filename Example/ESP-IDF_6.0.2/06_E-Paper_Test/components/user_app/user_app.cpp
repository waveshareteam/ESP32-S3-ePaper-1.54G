#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "user_app.h"
#include "driver/gpio.h"
#include "user_config.h"
#include "esp_log.h"
#include "esp_err.h"

#include "driver/rtc_io.h"
#include "esp_sleep.h"

#include "i2c_bsp.h"
#include "axp_prot.h"
#include "epaper_bsp.h"
#include "epaper_port.h"
#include "DEV_Config.h"

#define TAG "e-Paper"

// Define the data cache area of the e-ink screen
uint8_t *Image_Mono;

size_t buffer_size =  EPD_WIDTH * EPD_HEIGHT / 2;

void user_app_init(void)
{
    i2c_master_init();
    axp_init();

    //EPD_display_BMP();

    ESP_LOGI(TAG,"1.e-Paper Init and Clear...");
    DEV_GPIO_Init();
    EPD_Init(0xFF);
    EPD_Clear(EPD_WHITE);
    vTaskDelay(pdMS_TO_TICKS(2000));

    if((Image_Mono = (uint8_t *)heap_caps_malloc(buffer_size,MALLOC_CAP_SPIRAM)) == NULL){
        ESP_LOGE(TAG,"Failed to apply for black memory...");
        return;
    } 
    Paint_NewImage(Image_Mono, EPD_WIDTH, EPD_HEIGHT, 0, EPD_WHITE);
    Paint_SelectImage(Image_Mono);

#if 1
    EPD_Display(Image6color);
    vTaskDelay(pdMS_TO_TICKS(3000));
#endif

#if 1
    Paint_NewImage(Image_Mono, EPD_WIDTH, EPD_HEIGHT, 0, EPD_WHITE);
    Paint_SetScale(6);
    // 1.Select Image
    printf("SelectImage:BlackImage\r\n");
    Paint_SelectImage(Image_Mono);
    Paint_Clear(EPD_WHITE);

    // 2.Drawing on the image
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

    Paint_DrawString_CN(60, 235, "你好abc", &Font18_UTF8, EPD_BLACK, EPD_WHITE);
    Paint_DrawString_CN(60, 265, "微雪电子", &Font18_UTF8, EPD_WHITE, EPD_BLACK);

    Paint_DrawNum(60, 130, 123456789, &Font12, EPD_BLACK, EPD_WHITE);
    Paint_DrawNum(60, 150, 987654321, &Font12, EPD_WHITE, EPD_BLACK);

    Paint_DrawString_EN(200, 110, "waveshare", &Font18, EPD_WHITE, EPD_BLACK);
    Paint_DrawString_EN(200, 140, "waveshare", &Font18, EPD_GREEN, EPD_BLACK);
    Paint_DrawString_EN(200, 170, "waveshare", &Font18, EPD_BLUE, EPD_BLACK);
    Paint_DrawString_EN(200, 200, "waveshare", &Font18, EPD_RED, EPD_BLACK);
    Paint_DrawString_EN(200, 230, "waveshare", &Font18, EPD_YELLOW, EPD_BLACK);
    Paint_DrawString_EN(200, 260, "waveshare", &Font18, EPD_BLACK, EPD_WHITE);

    printf("EPD_Display\r\n");
    EPD_Display(Image_Mono);
    vTaskDelay(pdMS_TO_TICKS(3000));
#endif

    ESP_LOGI(TAG,"clear and go to sleep");

    EPD_Clear(EPD_WHITE);
    vTaskDelay(pdMS_TO_TICKS(2000));

    EPD_Sleep();
    ESP_LOGI(TAG,"close 5V, Module enters 0 power consumption ...");
    vTaskDelay(pdMS_TO_TICKS(2000));
}
