#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "axp_prot.h"
#include "i2c_bsp.h"
#include "esp_log.h"
#include "esp_err.h"


extern "C" void app_main(void)
{
	i2c_master_init();
	axp_init();
	xTaskCreate(axp2101_getVoltage_Task, "bat_task", 4096, NULL, 1, NULL);
}