#include "user_app.h"
#include "axp_prot.h"
#include "button_bsp.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "i2c_bsp.h"
#include "led_bsp.h"
#include "sdcard_bsp.h"
#include <stdio.h>
#include <string.h>

#include "GUI_BMPfile.h"
#include "GUI_Paint.h"
#include "epaper_port.h"
#include "epaper_bsp.h"
#include "DEV_Config.h"


#include "nvs_flash.h"

#include "i2c_equipment.h"
#include "driver/gpio.h"
#include "rtc_wakeup.h"
#include <atomic>

SemaphoreHandle_t  epaper_gui_semapHandle = NULL; // Mutual exclusion lock to prevent repeated refreshing
EventGroupHandle_t epaper_groups;                 // Event group for map refreshing

static std::atomic<bool> mode_switch_pending{false};

bool User_Mode_switch_pending(void) { return mode_switch_pending.load(); }

static void key1_button_user_Task(void *arg) {
    for (;;) {
        // This task is only created in normal modes. Menu KEY1 has one owner.
        xEventGroupWaitBits(key_groups, set_bit_button(1), pdTRUE, pdFALSE, portMAX_DELAY);
        mode_switch_pending = true;
        nvs_handle_t handle;
        esp_err_t err = nvs_open("PhotoPainter", NVS_READWRITE, &handle);
        if (err == ESP_OK) {
            err = nvs_set_u8(handle, "Mode_Flag", 0x00);
            if (err == ESP_OK) err = nvs_set_u8(handle, "PhotPainterMode", 0x04);
            if (err == ESP_OK) err = nvs_commit(handle);
            nvs_close(handle);
        }
        if (err != ESP_OK) {
            mode_switch_pending = false;
            ESP_LOGE("mode", "Cannot enter mode selection: %s", esp_err_to_name(err));
            continue;
        }
        esp_restart();
    }
}

uint8_t User_Mode_init(uint8_t startup_mode)
{
    i2c_master_Init();
    // RTC flags survive AXP power-off. Clear them before enabling PMIC wakeup.
    esp_err_t rtc_status = rtc_wakeup_clear();
    if (rtc_status != ESP_OK) ESP_LOGW("RTC", "Cannot clear retained interrupt: %s", esp_err_to_name(rtc_status));
    axp_init();
    uint8_t sdcard_win = _sdcard_init();
    if (!sdcard_win) ESP_LOGW("init", "SD unavailable; keeping mode controls and voice available");
    epaper_gui_semapHandle = xSemaphoreCreateMutex(); /* Acquire the mutual exclusion lock to prevent re-flashing */
    if (startup_mode == 0x01 || (sdcard_win && startup_mode != 0x04)) EPD_Init(0xFF);
    epaper_groups        = xEventGroupCreate();

    button_Init(startup_mode == 0x04);
    if (startup_mode != 0x04) {
        xTaskCreate(key1_button_user_Task, "key1_button_user_Task", 4 * 1024, NULL, 3, NULL);
    }
    return sdcard_win;
}
