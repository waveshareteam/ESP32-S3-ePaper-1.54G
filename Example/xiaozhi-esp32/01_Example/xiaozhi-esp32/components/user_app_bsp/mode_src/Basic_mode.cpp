#include "axp_prot.h"
#include "button_bsp.h"
#include "esp_log.h"
#include "cJSON.h"
#include "rtc_wakeup.h"
#include "driver/gpio.h"
#include "led_bsp.h"
#include "sdcard_bsp.h"
#include "user_app.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <ctype.h>

#include "GUI_BMPfile.h"
#include "GUI_Paint.h"
#include "epaper_port.h"
#include "album_image.h"


static uint8_t *epd_blackImage = NULL; // Image buffer
static uint32_t Imagesize;             // Size of image buffer

static uint32_t               sdcard_Basic_bmp   = 0; 
static uint32_t sdcard_Basic_count = 0;
static const char *BASIC_IMAGE_DIR = "/sdcard/img";
static const char *BASIC_INDEX_FILE = "/sdcard/img/index.txt";

// index.txt contains the zero-based index of the next image to display.
static uint32_t read_basic_image_index(void) {
    FILE *file = fopen(BASIC_INDEX_FILE, "rb");
    if (file == NULL) {
        ESP_LOGI("Basic", "No readable index.txt; starting from the first image");
        return 0;
    }
    char text[32] = {0};
    size_t length = fread(text, 1, sizeof(text) - 1, file);
    bool invalid = ferror(file) || fgetc(file) != EOF;
    fclose(file);
    if (invalid || length == 0) {
        ESP_LOGW("Basic", "Invalid index.txt; starting from the first image");
        return 0;
    }
    char *start = text;
    while (isspace((unsigned char) *start)) start++;
    if (!isdigit((unsigned char) *start)) return 0;
    errno = 0;
    char *end = NULL;
    unsigned long index = strtoul(start, &end, 10);
    while (isspace((unsigned char) *end)) end++;
    if (errno == ERANGE || *end != '\0' || index > UINT32_MAX ||
        index >= sdcard_Basic_bmp) {
        ESP_LOGW("Basic", "Index out of range or invalid; starting from the first image");
        return 0;
    }
    return (uint32_t) index;
}

static void write_basic_image_index(uint32_t index) {
    FILE *file = fopen(BASIC_INDEX_FILE, "wb");
    if (file == NULL) {
        ESP_LOGE("Basic", "Cannot open index.txt for writing");
        return;
    }
    bool written = fprintf(file, "%lu", (unsigned long) index) > 0;
    if (fflush(file) != 0) written = false;
    if (fclose(file) != 0) written = false;
    if (!written) {
        ESP_LOGE("Basic", "Failed to save image index");
    } else {
        ESP_LOGI("Basic", "Saved next image index: %lu", (unsigned long) index);
    }
}


static uint32_t basic_rtc_set_time = 13 * 60; // Reloaded from SD after every PMIC power-on.

static SemaphoreHandle_t sleep_Semp;          // Binary call low-power task
 
static uint8_t           wakeup_basic_flag = 0;

static void boot_button_user_Task(void *arg) {
    Imagesize      = ((EXAMPLE_LCD_WIDTH % 2 == 0) ? (EXAMPLE_LCD_WIDTH / 2) : (EXAMPLE_LCD_WIDTH / 2 + 1)) * EXAMPLE_LCD_HEIGHT;
    if (card_host != NULL) {
        epd_blackImage = (uint8_t *) heap_caps_malloc(Imagesize, MALLOC_CAP_SPIRAM);
        if (epd_blackImage == NULL) {
            ESP_LOGE("Basic", "Image allocation failed; using built-in image");
        }
    }
    /*刷图的公共部分*/
    if (epd_blackImage != NULL) {
        Paint_NewImage(epd_blackImage, EXAMPLE_LCD_WIDTH, EXAMPLE_LCD_HEIGHT, 0, EPD_WHITE);
        Paint_SetScale(6);
        Paint_SelectImage(epd_blackImage);
        Paint_SetRotate(0);
    }

    uint8_t *wakeup_arg = (uint8_t *) arg;
    for (;;) {
        EventBits_t even = xEventGroupWaitBits(boot_groups, set_bit_all, pdTRUE, pdFALSE, pdMS_TO_TICKS(2000));
        if (get_bit_button(even, 0)) {
            if (*wakeup_arg == 0) {
                if (pdTRUE == xSemaphoreTake(epaper_gui_semapHandle, 2000)) {                       
                    bool displayed_sd = false;
                    if (card_host != NULL && epd_blackImage != NULL) {
                        list_node_t *sdcard_node = list_at(sdcard_scan_listhandle, sdcard_Basic_count);
                        if (sdcard_node == NULL) {
                            sdcard_Basic_count = 0;
                            sdcard_node = list_at(sdcard_scan_listhandle, sdcard_Basic_count);
                        }
                        if (sdcard_node != NULL) {
                            sdcard_node_t *image = (sdcard_node_t *) sdcard_node->val;
                            // Commit the next index before decoding, including failed images.
                            sdcard_Basic_count++;
                            write_basic_image_index(sdcard_Basic_count);
                            if (album_image_load(image->sdcard_name, epd_blackImage, Imagesize,
                                                 EXAMPLE_LCD_WIDTH, EXAMPLE_LCD_HEIGHT) == ESP_OK) {
                                ESP_LOGI("Basic", "Displaying SD image: %s", image->sdcard_name);
                                EPD_Display(epd_blackImage);
                                displayed_sd = true;
                            }
                        }
                    }
                    if (!displayed_sd) {
                        ESP_LOGI("Basic", "Displaying built-in image");
                        EPD_Display(Image6color);
                    }
                    // EPD_Display waits for BUSY to release before returning.
                    EPD_Sleep();
                    xSemaphoreGive(epaper_gui_semapHandle);
                    xSemaphoreGive(sleep_Semp);
                    vTaskDelete(NULL);
                }
            }
        }
    }
}

static uint32_t read_basic_interval(void) {
    const uint32_t fallback = 13 * 60;
    FILE *file = fopen("/sdcard/img/config.txt", "rb");
    if (!file) return fallback;
    char text[1024] = {};
    size_t length = fread(text, 1, sizeof(text) - 1, file);
    bool invalid = ferror(file) || fgetc(file) != EOF;
    fclose(file);
    if (invalid || !length) return fallback;
    cJSON *root = cJSON_ParseWithOpts(text, nullptr, true);
    if (!root) return fallback;
    const cJSON *timer = cJSON_GetObjectItemCaseSensitive(root, "timer");
    uint32_t seconds = fallback;
    if (cJSON_IsNumber(timer) && timer->valuedouble >= 1 &&
        timer->valuedouble <= RTC_WAKEUP_MAX_SECONDS &&
        timer->valuedouble == timer->valueint) {
        seconds = (uint32_t)timer->valueint;
    } else {
        ESP_LOGW("Basic", "Invalid timer; use 780 seconds (supported: 1..%u)", RTC_WAKEUP_MAX_SECONDS);
    }
    cJSON_Delete(root);
    return seconds;
}

static esp_err_t prepare_basic_poweroff(uint32_t interval) {
    // Without SD, show the built-in image once and leave all RTC alarms off.
    if (!card_host) return rtc_wakeup_clear();
    if (!axp_prepare_rtc_wakeup()) return ESP_FAIL;
    return rtc_wakeup_schedule(interval);
}

static void default_sleep_user_Task(void *arg) {
    for (;;) {
        xSemaphoreTake(sleep_Semp, portMAX_DELAY);
        for (;;) {
            // Let a held KEY1 finish entering the mode-selection menu instead
            // of cutting power during its NVS save/restart sequence.
            if (User_Mode_switch_pending() || !gpio_get_level(GPIO_NUM_1) || !gpio_get_level(GPIO_NUM_0)) {
                vTaskDelay(pdMS_TO_TICKS(20));
                continue;
            }
            vTaskDelay(pdMS_TO_TICKS(200));
            esp_err_t err = prepare_basic_poweroff(basic_rtc_set_time);
            if (err != ESP_OK) {
                ESP_LOGE("Basic", "Cannot prepare power off: %s; staying powered", esp_err_to_name(err));
                vTaskDelay(pdMS_TO_TICKS(2000));
                continue;
            }
            if (User_Mode_switch_pending() || !gpio_get_level(GPIO_NUM_1) || !gpio_get_level(GPIO_NUM_0)) {
                rtc_wakeup_clear();
                continue;
            }
            if (card_host) {
                ESP_LOGI("Basic", "Image saved; RTC INT scheduled in %lu seconds; AXP2101 power off",
                         (unsigned long)basic_rtc_set_time);
            } else {
                ESP_LOGI("Basic", "Built-in image displayed; no SD, RTC alarm disabled; AXP2101 power off");
            }
            axp_pwr_off();
            // Normally power disappears here. A failed shutdown must not fall
            // through into an ESP32 deep-sleep path or silently stop the timer.
            vTaskDelay(pdMS_TO_TICKS(2000));
            ESP_LOGE("Basic", "PMIC did not power off; retrying RTC/PMIC setup");
        }
    }
}

void User_Basic_mode_app_init(void) {
    sleep_Semp  = xSemaphoreCreateBinary();
    //xEventGroupSetBits(Red_led_Mode_queue, set_bit_button(0));  
    basic_rtc_set_time = card_host ? read_basic_interval() : 0;
    if (card_host) ESP_LOGI("Basic", "RTC refresh interval: %lu seconds", (unsigned long)basic_rtc_set_time);
    else ESP_LOGI("Basic", "No SD: show built-in image once, then power off without RTC alarm");
    if (card_host != NULL) {
        list_scan_album_dir(BASIC_IMAGE_DIR);
        sdcard_Basic_bmp = list_iterator();
        sdcard_Basic_count = read_basic_image_index();
        ESP_LOGI("Basic", "Restored image index: %lu", (unsigned long) sdcard_Basic_count);
    }
    xTaskCreate(boot_button_user_Task, "boot_button_user_Task", 6 * 1024, &wakeup_basic_flag, 3, NULL);
    xTaskCreate(default_sleep_user_Task, "default_sleep_user_Task", 4 * 1024, NULL, 3, NULL); 
    // With SD: scheduled playback; without SD: one built-in refresh then power off.
    xEventGroupSetBits(boot_groups, set_bit_button(0));
}

