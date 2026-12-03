#include <stdio.h>
#include <string.h>
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_heap_caps.h"

#include "epaper_bsp.h"
#include "epaper_port.h"
#include "GUI_BMPfile.h"
#include "GUI_Paint.h"
#include "Debug.h"
#include "ImageData.h"
#include "DEV_Config.h"

static const char *TAG = "EPD_BSP";

int EPD_display_BMP(void)
{
    esp_err_t err = ESP_FAIL;

    DEV_GPIO_Init();

    ESP_LOGI(TAG,"EPD_Init");
    EPD_Init(0xFF);
    
    EPD_Display(Image6color);
    DEV_Delay_ms(1000);

    ESP_LOGI(TAG,"EPD_Sleep");
    EPD_Sleep();
    return 0;
}


int EPD_display_BMP_SD(void)
{
    esp_err_t err = ESP_FAIL;
    DEV_GPIO_Init();

    ESP_LOGI(TAG,"EPD_Init");
    EPD_Init(0xFF);

    UBYTE *Image;
    UDOUBLE Imagesize = ((EPD_WIDTH % 2 == 0)? (EPD_WIDTH / 2 ): (EPD_WIDTH / 2 + 1)) * EPD_HEIGHT;
    if((Image = (UBYTE *)heap_caps_malloc(Imagesize,MALLOC_CAP_SPIRAM)) == NULL) 
    {
        ESP_LOGE(TAG,"Failed to apply for black memory...");
        return ESP_FAIL;
    }
    ESP_LOGI(TAG,"Paint_NewImage");
    Paint_NewImage(Image, EPD_WIDTH, EPD_HEIGHT, 0, WHITE);
    Paint_SetScale(6);

    Paint_SelectImage(Image);
    GUI_ReadBmp_RGB_6Color("/sdcard/pic/01.bmp", 0, 0);
    EPD_Display(Image);
    DEV_Delay_ms(3000);

    ESP_LOGI(TAG,"EPD_Sleep");
    EPD_Sleep();
    ESP_LOGI(TAG,"EPD_Sleep");
    heap_caps_free(Image);
    ESP_LOGI(TAG,"EPD_Sleep");
    Image = NULL;
    ESP_LOGI(TAG,"EPD_Sleep");
    DEV_Delay_ms(2000);//important, at least 2s
    return 0;
}




