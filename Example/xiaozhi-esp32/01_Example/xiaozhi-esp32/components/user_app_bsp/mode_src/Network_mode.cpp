#include "server_bsp.h"
#include "network_power.h"
#include "axp_prot.h"
#include "rtc_wakeup.h"
#include "driver/gpio.h"
#include "user_app.h"
#include "sdcard_bsp.h"
#include "button_bsp.h"
#include "epaper_port.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/task.h"

static uint8_t *network_image;
static_assert(NETWORK_WIDTH==EPD_WIDTH && NETWORK_HEIGHT==EPD_HEIGHT && NETWORK_FRAME_BYTES==EPD_SIZE);

static void network_display_task(void*) {
    for (;;) {
        xEventGroupWaitBits(server_groups,NETWORK_FRAME_READY,pdTRUE,pdFALSE,portMAX_DELAY);
        xSemaphoreTake(epaper_gui_semapHandle,portMAX_DELAY);
        EPD_Init(0xFF);
        EPD_Display(network_image);
        EPD_Sleep();
        vTaskDelay(pdMS_TO_TICKS(2000));
        xSemaphoreGive(epaper_gui_semapHandle);
        esp_err_t err=network_frame_complete();
        if (err!=ESP_OK) ESP_LOGE("network","Image displayed, but network mode could not be saved");
    }
}

static void network_button_task(void*) {
    for (;;) {
        // GPIO0 BOOT double-click, also active when STA is connected normally.
        xEventGroupWaitBits(boot_groups,set_bit_button(4),pdTRUE,pdFALSE,portMAX_DELAY);
        network_reset_to_ap();
    }
}

static bool mode_key_held(void) {
    return User_Mode_switch_pending() || !gpio_get_level(GPIO_NUM_1) || !gpio_get_level(GPIO_NUM_0);
}

static void network_power_task(void*) {
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        if (mode_key_held()) continue;
        int reason = network_power_claim_shutdown();
        if (!reason) continue;
        // No transfer can start after claiming shutdown. Disable any retained
        // RTC alarm so this manual-transfer mode does not power on cyclically.
        esp_err_t err = rtc_wakeup_clear();
        if (err != ESP_OK || mode_key_held() || !network_power_shutdown_pending()) {
            if (err != ESP_OK) ESP_LOGE("network", "Cannot clear RTC alarm: %s; staying powered", esp_err_to_name(err));
            network_power_retry_shutdown();
            continue;
        }
        ESP_LOGI("network", "No connection for 5 minutes; AXP2101 power off");
        axp_pwr_off();
        vTaskDelay(pdMS_TO_TICKS(2000));
        ESP_LOGE("network", "Power off did not complete; retrying");
        network_power_retry_shutdown();
    }
}

void User_Network_mode_app_init(void) {
    network_power_init();
    ESP_ERROR_CHECK(xTaskCreate(network_power_task,"network_power",3*1024,nullptr,2,nullptr)==pdPASS ? ESP_OK:ESP_ERR_NO_MEM);
    if (!card_host) {
        ESP_LOGW("network", "No SD web files; long-press KEY1 to select another mode");
        return;
    }
    BaseType_t button_created=xTaskCreate(network_button_task,"network_button",3*1024,nullptr,3,nullptr);
    ESP_ERROR_CHECK(button_created==pdPASS ? ESP_OK:ESP_ERR_NO_MEM);
    network_image=(uint8_t*)heap_caps_malloc(NETWORK_FRAME_BYTES,MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!network_image) { ESP_LOGE("network","Cannot allocate display buffer"); return; }
    esp_err_t start_status=network_server_start(network_image);
    if (start_status!=ESP_OK) {
        ESP_LOGE("network", "Network start failed: %s; double-click BOOT for AP or long-press KEY1 for mode selection", esp_err_to_name(start_status));
        return;
    }
    BaseType_t display_created=xTaskCreate(network_display_task,"network_display",6*1024,nullptr,2,nullptr);
    ESP_ERROR_CHECK(display_created==pdPASS ? ESP_OK:ESP_ERR_NO_MEM);

}
