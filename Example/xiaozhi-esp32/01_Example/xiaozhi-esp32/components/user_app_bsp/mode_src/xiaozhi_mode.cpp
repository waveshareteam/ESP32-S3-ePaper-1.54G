#include "button_bsp.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "sdcard_bsp.h"
#include "user_app.h"
#include "epaper_port.h"
#include "album_image.h"
#include "album_playback_state.h"
#include "application.h"
#include "freertos/semphr.h"

int sdcard_bmp_Quantity = 0;
static SemaphoreHandle_t album_mutex;
static TaskHandle_t album_task;
static AlbumPlaybackState playback;

static uint32_t album_now() { return (uint32_t)(esp_timer_get_time() / 1000); }

void User_xiaozhi_stop_chat(void) {
    ESP_LOGI("xiaozhi_standby", "Explicit voice/tool standby request");
    Application::GetInstance().RequestStandby();
}

bool User_xiaozhi_select_image(int number) {
    xSemaphoreTake(album_mutex, portMAX_DELAY);
    bool accepted = playback.Select(number - 1, sdcard_bmp_Quantity);
    xSemaphoreGive(album_mutex);
    if (accepted && album_task) xTaskNotifyGive(album_task);
    return accepted;
}

bool User_xiaozhi_set_loop(bool enabled) {
    xSemaphoreTake(album_mutex, portMAX_DELAY);
    bool accepted = true;
    if (enabled) accepted = playback.Start(sdcard_bmp_Quantity, album_now());
    else playback.Stop();
    xSemaphoreGive(album_mutex);
    if (album_task) xTaskNotifyGive(album_task);
    return accepted;
}

bool User_xiaozhi_set_interval(uint32_t seconds) {
    xSemaphoreTake(album_mutex, portMAX_DELAY);
    bool accepted = playback.SetInterval(seconds, sdcard_bmp_Quantity, album_now());
    xSemaphoreGive(album_mutex);
    if (accepted && album_task) xTaskNotifyGive(album_task);
    return accepted;
}

static void gui_user_Task(void*) {
    const size_t size = ((EXAMPLE_LCD_WIDTH + 1) / 2) * EXAMPLE_LCD_HEIGHT;
    auto *frame = (uint8_t*)heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
    if (!frame) {
        ESP_LOGE("xiaozhi_image", "Cannot allocate image buffer");
        vTaskDelete(NULL); return;
    }
    for (;;) {
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(100));
        xSemaphoreTake(album_mutex, portMAX_DELAY);
        int index = playback.TakeNext(sdcard_bmp_Quantity, album_now());
        xSemaphoreGive(album_mutex);
        if (index < 0) continue;
        if (xSemaphoreTake(epaper_gui_semapHandle, portMAX_DELAY) == pdTRUE) {
            list_node_t *node = list_at(sdcard_scan_listhandle, index);
            if (node) {
                auto *image = (sdcard_node_t*)node->val;
                esp_err_t err = album_image_load(image->sdcard_name, frame, size,
                                                 EXAMPLE_LCD_WIDTH, EXAMPLE_LCD_HEIGHT);
                if (err == ESP_OK) {
                    EPD_Display(frame);
                    set_Currently_node(node);
                } else ESP_LOGE("xiaozhi_image", "Cannot refresh %s: %s", image->sdcard_name, esp_err_to_name(err));
            }
            xSemaphoreGive(epaper_gui_semapHandle);
        }
        xSemaphoreTake(album_mutex, portMAX_DELAY);
        // Count from completion; a slow display must not queue repeated refreshes.
        playback.Complete(album_now());
        xSemaphoreGive(album_mutex);
    }
}

static void key_wakeUp_user_Task(void*) {
    for (;;) {
        xEventGroupWaitBits(key_groups, set_bit_button(0), pdTRUE, pdFALSE, portMAX_DELAY);
        Application::GetInstance().WakeWordInvoke("你好小智");
    }
}

void User_xiaozhi_app_init(void) {
    if (card_host) {
        list_scan_album_dir("/sdcard/img");
        sdcard_bmp_Quantity = list_iterator();
    } else {
        sdcard_bmp_Quantity = 0;
        ESP_LOGW("xiaozhi_image", "No SD card; voice chat is available, SD image tools are unavailable");
    }
    album_mutex = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(album_mutex ? ESP_OK : ESP_ERR_NO_MEM);
    if (sdcard_bmp_Quantity > 0) {
        ESP_ERROR_CHECK(xTaskCreate(gui_user_Task, "xiaozhi_album", 6 * 1024, nullptr, 2, &album_task) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    }
    xTaskCreate(key_wakeUp_user_Task, "key_wakeUp_user_Task", 4 * 1024, nullptr, 3, nullptr);
}
