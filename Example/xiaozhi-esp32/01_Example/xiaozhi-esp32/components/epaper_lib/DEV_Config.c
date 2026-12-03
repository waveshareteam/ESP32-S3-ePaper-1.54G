#include "DEV_Config.h"
#include "esp_log.h"
#include <stdio.h>
#include <string.h>
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_log.h"


static const char *TAG = "DEV_Config";

void DEV_GPIO_Init(void)
{
  gpio_config_t gpio_conf = {};
  gpio_conf.intr_type = GPIO_INTR_DISABLE;
  gpio_conf.mode = GPIO_MODE_OUTPUT;
  gpio_conf.pin_bit_mask = ((uint64_t)0x01<<EPD_RST_PIN) | ((uint64_t)0x01<<EPD_DC_PIN) | ((uint64_t)0x01<<EPD_CS0_PIN) | ((uint64_t)0x01<<EPD_CS1_PIN) | ((uint64_t)0x01<<EPD_SCLK_PIN) | ((uint64_t)0x01<<EPD_MS_PIN);
  gpio_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
  gpio_conf.pull_up_en = GPIO_PULLUP_ENABLE;
  ESP_ERROR_CHECK_WITHOUT_ABORT(gpio_config(&gpio_conf));


  gpio_conf.intr_type = GPIO_INTR_DISABLE;
  gpio_conf.mode = GPIO_MODE_INPUT;
  gpio_conf.pin_bit_mask = ((uint64_t)0x01<<EPD_BUSY_PIN);
  gpio_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
  gpio_conf.pull_up_en = GPIO_PULLDOWN_ENABLE;
  ESP_ERROR_CHECK_WITHOUT_ABORT(gpio_config(&gpio_conf));

  gpio_conf.intr_type = GPIO_INTR_DISABLE;
  gpio_conf.mode = GPIO_MODE_INPUT_OUTPUT;
  gpio_conf.pin_bit_mask = ((uint64_t)0x01<<EPD_MOSI_PIN);
  gpio_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
  gpio_conf.pull_up_en = GPIO_PULLDOWN_ENABLE;
  ESP_ERROR_CHECK_WITHOUT_ABORT(gpio_config(&gpio_conf));
}

/**
 * GPIO Mode
**/
void DEV_GPIO_Mode(UWORD Pin, UWORD Mode){
	if(Mode == 0) {
		gpio_set_direction(Pin, GPIO_MODE_INPUT);
	} else {
		gpio_set_direction(Pin, GPIO_MODE_OUTPUT);
	}
}


/**
 * GPIO read and write
**/
void DEV_Digital_Write(UWORD Pin, UBYTE Value)
{
    gpio_set_level(Pin, Value);
}

UBYTE DEV_Digital_Read(UWORD Pin)
{
	UBYTE Read_value = 0;
    Read_value = gpio_get_level(Pin);
	return Read_value;
}


/**
 * SPI
**/
#if SPI_line

void DEV_SPI_SendData(UBYTE Reg)
{
	UBYTE i,j=Reg;
    DEV_Digital_Write(EPD_SCLK_PIN, 0); 
	for(i = 0; i<8; i++)
    {
        DEV_Digital_Write(EPD_SCLK_PIN, 0);     
        if (j & 0x80)
        {
            DEV_Digital_Write(EPD_MOSI_PIN, 1);
        }
        else
        {
            DEV_Digital_Write(EPD_MOSI_PIN, 0);
        }
        
        DEV_Digital_Write(EPD_SCLK_PIN, 1);
        j = j << 1;
    }
	DEV_Digital_Write(EPD_SCLK_PIN, 0);
}

void DEV_SPI_SendnData(UBYTE *Data, UDOUBLE Len)
{
    for(UDOUBLE i=0;i<Len;i++)
        DEV_SPI_SendData(Data[i]);
}

UBYTE DEV_SPI_ReadData()
{
	UBYTE i,j=0xff;
	DEV_Digital_Write(EPD_SCLK_PIN, 0); 
    DEV_GPIO_Mode(EPD_MOSI_PIN, 0);
	for(i = 0; i<8; i++)
	{
		DEV_Digital_Write(EPD_SCLK_PIN, 0);
		j = j << 1;
		if (DEV_Digital_Read(EPD_MOSI_PIN))
		{
				j = j | 0x01;
		}
		else
		{
				j= j & 0xfe;
		}
		DEV_Digital_Write(EPD_SCLK_PIN, 1);
	}
	DEV_Digital_Write(EPD_SCLK_PIN, 0);
    DEV_GPIO_Mode(EPD_MOSI_PIN, 1);
	return j;
}

#else

void DEV_SPI_SendData_Command(UBYTE Reg)
{
	UBYTE i,j=Reg;
    DEV_Digital_Write(EPD_SCLK_PIN, 0); 
    DEV_Digital_Write(EPD_MOSI_PIN, 0);
    DEV_Digital_Write(EPD_SCLK_PIN, 1);
	for(i = 0; i<8; i++)
    {
        DEV_Digital_Write(EPD_SCLK_PIN, 0);     
        if (j & 0x80)
        {
            DEV_Digital_Write(EPD_MOSI_PIN, 1);
        }
        else
        {
            DEV_Digital_Write(EPD_MOSI_PIN, 0);
        }
        
        DEV_Digital_Write(EPD_SCLK_PIN, 1);
        j = j << 1;
    }
	DEV_Digital_Write(EPD_SCLK_PIN, 0);
}

void DEV_SPI_SendData_Data(UBYTE Reg)
{
	UBYTE i,j=Reg;
    DEV_Digital_Write(EPD_SCLK_PIN, 0); 
    DEV_Digital_Write(EPD_MOSI_PIN, 1);
    DEV_Digital_Write(EPD_SCLK_PIN, 1); 
	for(i = 0; i<8; i++)
    {
        DEV_Digital_Write(EPD_SCLK_PIN, 0);     
        if (j & 0x80)
        {
            DEV_Digital_Write(EPD_MOSI_PIN, 1);
        }
        else
        {
            DEV_Digital_Write(EPD_MOSI_PIN, 0);
        }
        
        DEV_Digital_Write(EPD_SCLK_PIN, 1);
        j = j << 1;
    }
	DEV_Digital_Write(EPD_SCLK_PIN, 0);
}

void DEV_SPI_SendnData_Data(UBYTE *Data, UDOUBLE Len)
{
    for(UDOUBLE i=0;i<Len;i++)
        DEV_SPI_SendData_Data(Data[i]);
}

UBYTE DEV_SPI_ReadData_Data()
{
	UBYTE i,j=0xff;
	DEV_Digital_Write(EPD_SCLK_PIN, 0); 
    DEV_Digital_Write(EPD_MOSI_PIN, 1);
    DEV_Digital_Write(EPD_SCLK_PIN, 1); 
    DEV_GPIO_Mode(EPD_MOSI_PIN, 0);
	for(i = 0; i<8; i++)
	{
		DEV_Digital_Write(EPD_SCLK_PIN, 0);
		j = j << 1;
		if (DEV_Digital_Read(EPD_MOSI_PIN))
		{
				j = j | 0x01;
		}
		else
		{
				j= j & 0xfe;
		}
		DEV_Digital_Write(EPD_SCLK_PIN, 1);
	}
	DEV_Digital_Write(EPD_SCLK_PIN, 0);
    DEV_GPIO_Mode(EPD_MOSI_PIN, 1);
	return j;
}
#endif


/**
 * delay x ms
**/
void DEV_Delay_ms(UDOUBLE xms)
{
    vTaskDelay(pdMS_TO_TICKS(xms));
}



UBYTE DEV_Module_Init(void)
{
    /************ 使用软件SPI无SPI初始化 ***************/
    DEV_GPIO_Init();
    return 1;
}























