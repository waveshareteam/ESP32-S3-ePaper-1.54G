#include <stdio.h>
#include <string.h>
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "axp_prot.h"
#include "led_bsp.h"

#include "epaper_port.h"
#include "DEV_Config.h"

static spi_device_handle_t spi;
static const char *TAG = "EPD_DRIVER";

unsigned char Temptr_Cur = 0;
unsigned char OTP_PWR[5] = {0};

/******************************************************************************
function :	Software reset
parameter:
******************************************************************************/
static void EPD_Reset(void)
{
    DEV_Digital_Write(EPD_RST_PIN, 1);
    DEV_Delay_ms(30);
    DEV_Digital_Write(EPD_RST_PIN, 0);
    DEV_Delay_ms(30);
    DEV_Digital_Write(EPD_RST_PIN, 1);
    DEV_Delay_ms(10);
}


void EPD_MS(UBYTE Value)
{
    DEV_Digital_Write(EPD_MS_PIN, Value);
}

/******************************************************************************
function :	send command
parameter:
     Reg : Command register
******************************************************************************/
#if SPI_line
static void EPD_SendCommand_0(UBYTE Reg)
{
    DEV_Digital_Write(EPD_DC_PIN, 0);
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_SPI_SendData(Reg);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
}
static void EPD_SendCommand_1(UBYTE Reg)
{
    DEV_Digital_Write(EPD_DC_PIN, 0);
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendData(Reg);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}
static void EPD_SendCommand_ALL(UBYTE Reg)
{
    DEV_Digital_Write(EPD_DC_PIN, 0);
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendData(Reg);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}

#else
static void EPD_SendCommand_0(UBYTE Reg)
{
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_SPI_SendData_Command(Reg);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
}

static void EPD_SendCommand_1(UBYTE Reg)
{
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendData_Command(Reg);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}

static void EPD_SendCommand_ALL(UBYTE Reg)
{
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendData_Command(Reg);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}


#endif
/******************************************************************************
function :	send data
parameter:
    Data : Write data
******************************************************************************/
#if SPI_line
static void EPD_SendData_0(UBYTE Data)
{
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_SPI_SendData(Data);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
}
static void EPD_SendData_1(UBYTE Data)
{
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendData(Data);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}

static void EPD_SendnData_0(UBYTE *Data, UDOUBLE Len)
{
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_SPI_SendnData(Data, Len);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
}
static void EPD_SendnData_1(UBYTE *Data, UDOUBLE Len)
{
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendnData(Data, Len);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}

static void EPD_SendData_ALL(UBYTE Data)
{
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendData(Data);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}

static UBYTE EPD_ReadData_0()
{
    UBYTE Reg;
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    Reg = DEV_SPI_ReadData();
    DEV_Digital_Write(EPD_CS0_PIN, 1);
    return Reg;
}

static UBYTE EPD_ReadData_1()
{
    UBYTE Reg;
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    Reg = DEV_SPI_ReadData();
    DEV_Digital_Write(EPD_CS1_PIN, 1);
    return Reg;
}
#else
static void EPD_SendData_0(UBYTE Data)
{
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_SPI_SendData_Data(Data);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
}

static void EPD_SendData_1(UBYTE Data)
{
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendData_Data(Data);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}

static void EPD_SendnData_0(UBYTE *Data, UDOUBLE Len)
{
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_SPI_SendnData_Data(Data, Len);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
}

static void EPD_SendnData_1(UBYTE *Data, UDOUBLE Len)
{
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendnData_Data(Data, Len);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}

static void EPD_SendData_ALL(UBYTE Data)
{
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    DEV_SPI_SendData_Data(Data);
    DEV_Digital_Write(EPD_CS0_PIN, 1);
    DEV_Digital_Write(EPD_CS1_PIN, 1);
}

static UBYTE EPD_ReadData_0()
{
    UBYTE Reg;
    DEV_Digital_Write(EPD_CS0_PIN, 0);
    Reg = DEV_SPI_ReadData_Data();
    DEV_Digital_Write(EPD_CS0_PIN, 1);
    return Reg;
}

static UBYTE EPD_ReadData_1()
{
    UBYTE Reg;
    DEV_Digital_Write(EPD_CS1_PIN, 0);
    Reg = DEV_SPI_ReadData_Data();
    DEV_Digital_Write(EPD_CS1_PIN, 1);
    return Reg;
}
#endif


/******************************************************************************
function :	Wait until the busy_pin goes LOW
parameter:
******************************************************************************/
void EPD_ReadBusy(void)
{
    ESP_LOGI(TAG,"e-Paper busy");
    // DEV_Delay_ms(1000);
	while(1)
	{	 //=0 BUSY
		if(DEV_Digital_Read(EPD_BUSY_PIN)==1) 
			break;
		DEV_Delay_ms(10);
	}
	DEV_Delay_ms(10);
    ESP_LOGI(TAG,"e-Paper busy release");
}

/******************************************************************************
function :	Power on/off control for e-ink screens
parameter:
******************************************************************************/
static void EPD_Power_ON(void)
{
    enapwrstate(ALDO2);
}

static void EPD_Power_OFF(void)
{
    disapwrstate(ALDO2);
}

/******************************************************************************
function :	Turn On Display
parameter:
******************************************************************************/
static void EPD_TurnOnDisplay(void)
{
    ESP_LOGI(TAG,"Write PON");
    EPD_SendCommand_ALL(0x04); // POWER_ON
    EPD_ReadBusy();
    DEV_Delay_ms(10); 

    ESP_LOGI(TAG,"Write DRF");
    EPD_SendCommand_ALL(0x12);
    EPD_SendData_ALL(0x00);
    DEV_Delay_ms(10); 
    EPD_ReadBusy();

    ESP_LOGI(TAG,"Write POF");
    EPD_SendCommand_ALL(0x02);
    EPD_SendData_ALL(0x00);
    EPD_ReadBusy();
    DEV_Delay_ms(20); 
    ESP_LOGI(TAG,"Display Done!!");

}

unsigned char ReadTemptr(void)
{
    unsigned char temptr_intgr = 0;
    unsigned char temptr_decml = 0;
    
    EPD_SendCommand_0(0x40);
    DEV_Delay_ms(100);  
    EPD_ReadBusy();

    temptr_intgr = EPD_ReadData_0();
    temptr_decml = EPD_ReadData_0();

    printf("temptr_intgr = %d, temptr_decml =%d\r\n", temptr_intgr, temptr_decml);
    
    Temptr_Cur = temptr_intgr;
    
    return temptr_intgr;
}


void WriteTemptr(unsigned char temptr_lock)
{
    EPD_SendCommand_ALL(0xE0);
    EPD_SendData_ALL(0x03);
    
    EPD_SendCommand_ALL(0xE5);
    EPD_SendData_ALL(temptr_lock);
    EPD_ReadBusy();
}


/******************************************************************************
function :	Initialize the e-Paper register
parameter:
******************************************************************************/
void EPD_Init(unsigned char temptr_opt)
{
	unsigned long i,j;
    unsigned char OTP_VCOM;
    unsigned char temptr_val = 0;

    DEV_GPIO_Init();

    EPD_Power_ON();
    DEV_Delay_ms(100);  

    EPD_Reset();
    EPD_ReadBusy();

    EPD_MS(1);
	EPD_Reset();
    EPD_MS(0);
    EPD_ReadBusy();

	EPD_SendCommand_ALL(0x00);
	EPD_SendData_ALL(0x0F);
    EPD_SendData_ALL(0x69);

    ReadTemptr();

    if(temptr_opt > 0 && temptr_opt != 0xFF)
    {
        temptr_val = temptr_opt;
    }
    else
    {
        temptr_val = Temptr_Cur;
    }
    EPD_MS(1);

    EPD_SendCommand_ALL(0x00);
	EPD_SendData_ALL(0x0F);
    EPD_SendData_ALL(0x69);

    EPD_SendCommand_ALL(0x01);
	EPD_SendData_ALL(0x00);

    WriteTemptr(temptr_val);

    EPD_SendCommand_ALL(0x04);
    EPD_ReadBusy();
    DEV_Delay_ms(10);
    
    EPD_SendCommand_ALL(0x02);
    EPD_SendData_ALL(0x00);
    EPD_ReadBusy();
    DEV_Delay_ms(10);

    EPD_MS(0);


    EPD_SendCommand_ALL(0xF0);
    EPD_ReadData_0();

    for(j=0;j<207;j++)
        EPD_ReadData_0();

    OTP_VCOM = EPD_ReadData_0();
    printf("OTP_VCOM = %d\r\n", OTP_VCOM);

    EPD_SendCommand_ALL(0xF5);
	EPD_SendData_ALL(0xA5);

    EPD_SendCommand_ALL(0x94);
    EPD_ReadData_0();

    for(i=0;i<5;i++)
    {
      OTP_PWR[i] = EPD_ReadData_0();
      printf("OTP_PWR[%ld] = %d\r\n", i, OTP_PWR[i]);
    }
    
    EPD_SendCommand_ALL(0xF5);
	EPD_SendData_ALL(0x00);

    EPD_MS(1);
	EPD_Reset();
    EPD_MS(0);


    EPD_SendCommand_ALL(0x66);
    EPD_SendData_ALL(0x49);
    EPD_SendData_ALL(0x55);
    EPD_SendData_ALL(0x13);
    EPD_SendData_ALL(0x5D);
    EPD_SendData_ALL(0x05);
    EPD_SendData_ALL(0x10);
    
    EPD_SendCommand_ALL(0x13);
    EPD_SendData_ALL(0x00);
    EPD_SendData_ALL(0x00);
    
    EPD_SendCommand_ALL(0xE0);
    EPD_SendData_ALL(0x01);
    
    EPD_SendCommand_ALL(0x00);
    EPD_SendData_ALL(0x13);
    EPD_SendData_ALL(0xE9);
   

    // The primary controller supplies power; the secondary must not boost it.
    EPD_SendCommand_0(0x01);
    EPD_SendData_0(0x0F);
    EPD_SendData_0(OTP_PWR[0]);
    EPD_SendData_0(OTP_PWR[1]);
    EPD_SendData_0(OTP_PWR[2]);
    EPD_SendData_0(OTP_PWR[3]);
    EPD_SendData_0(OTP_PWR[4]);

    EPD_SendCommand_1(0x01);
    EPD_SendData_1(0x00);
    EPD_SendData_1(0x00);
    
    EPD_SendCommand_ALL(0x06);
    EPD_SendData_ALL(0xD7);
    EPD_SendData_ALL(0xDE);
    EPD_SendData_ALL(0x12);
	 
    EPD_SendCommand_ALL(0x61);
	EPD_SendData_ALL(0x00);
    EPD_SendData_ALL(0xC8);
    EPD_SendData_ALL(0x01);
	EPD_SendData_ALL(0x90);
	
    EPD_SendCommand_ALL(0x82);
	EPD_SendData_ALL(OTP_VCOM);
    
    EPD_SendCommand_ALL(0xE3);
    EPD_SendData_ALL(0x01);
    
    
    EPD_SendCommand_ALL(0xE9);
    EPD_SendData_ALL(0x01);
}

/******************************************************************************
function :	Clear screen
parameter:
******************************************************************************/
void EPD_Clear(UBYTE color)
{
    led_refresh_begin();
    UWORD Width, Height;
    Width = (EPD_WIDTH % 4 == 0)? (EPD_WIDTH / 4 ): (EPD_WIDTH / 4 + 1);
    Height = EPD_HEIGHT;
    UBYTE Color;
    Color = (color<<4)|color;

    EPD_SendCommand_0(0x00);
    EPD_SendData_0(0x13);
    EPD_SendData_0(0xE9);

    EPD_SendCommand_0(0x10);
    DEV_Delay_ms(10);
    for(UWORD col=0; col<Height; col++)
    {
        for(UWORD row=0; row<Width; row++)
        {               
            EPD_SendData_0(Color);  
        }
    }

    EPD_SendCommand_1(0x00);
    EPD_SendData_1(0x17);
    EPD_SendData_1(0xE9);

    EPD_SendCommand_1(0x10);
    DEV_Delay_ms(10);
    for(UWORD col=0; col<Height; col++)
    {
        for(UWORD row=0; row<Width; row++)
        {
            EPD_SendData_1(Color);  
        }
    }

	EPD_TurnOnDisplay();
    led_refresh_end();
}

/******************************************************************************
function :	Sends the image buffer in RAM to e-Paper and displays
parameter:
	Image : Image data
******************************************************************************/
void EPD_Display(const UBYTE *Image)
{
    led_refresh_begin();
	UWORD Width, Height;
    Width = (EPD_WIDTH % 4 == 0)? (EPD_WIDTH / 4 ): (EPD_WIDTH / 4 + 1);
    Height = EPD_HEIGHT;
    UBYTE buf;

    EPD_SendCommand_0(0x00);
    EPD_SendData_0(0x13);
    EPD_SendData_0(0xE9);

    EPD_SendCommand_0(0x10);
    DEV_Delay_ms(10);
    for(UWORD j=0; j<Height; j++)
    {
        for(UWORD i=0; i<Width; i++)
        {      
            buf = (Image[j*Width*2 + i*2]<<4) | (Image[j*Width*2 + i*2+1] & 0x0F);
            EPD_SendData_0(buf);  
        }
    }

    EPD_SendCommand_1(0x00);
    EPD_SendData_1(0x17);
    EPD_SendData_1(0xE9);

    EPD_SendCommand_1(0x10);
    DEV_Delay_ms(10);
    for(UWORD j=0; j<Height; j++)
    {
        for(UWORD i=0; i<Width; i++)
        {
            buf = (Image[j*Width*2 + i*2] & 0xF0) | (Image[j*Width*2 + i*2+1] >> 4);
            EPD_SendData_1(buf);  
        }
    }

	EPD_TurnOnDisplay();
    led_refresh_end();
}

/******************************************************************************
function :	Enter sleep mode
parameter:
******************************************************************************/
void EPD_Sleep(void)
{
    DEV_Digital_Write(EPD_RST_PIN, 0);
    esp_rom_delay_us(1000); // Keep the 1 ms pulse independent of the RTOS tick.
    DEV_Digital_Write(EPD_RST_PIN, 1);
    DEV_Delay_ms(10);

    EPD_SendCommand_1(0x07);
    EPD_SendData_1(0xA5);
    DEV_Delay_ms(50);

    EPD_SendCommand_0(0x07);
    EPD_SendData_0(0xA5);
    DEV_Delay_ms(100);
    EPD_Power_OFF();
}

