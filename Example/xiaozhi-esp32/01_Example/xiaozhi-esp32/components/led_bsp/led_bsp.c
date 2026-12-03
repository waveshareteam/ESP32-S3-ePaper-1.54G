#include "led_bsp.h"
#include "driver/gpio.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include <stdbool.h>
#include <stdint.h>

static portMUX_TYPE led_lock = portMUX_INITIALIZER_UNLOCKED;
static esp_timer_handle_t blink_timer;
static bool initialized;
static unsigned refresh_depth;
static int green_level;

static void blink_tick(void *arg) {
    portENTER_CRITICAL(&led_lock);
    if (refresh_depth) {
        green_level = !green_level;
        gpio_set_level(LED_PIN_Green, green_level);
    }
    portEXIT_CRITICAL(&led_lock);
}

void led_init(void) {
    if (initialized) return;
    // Set output latches before enabling outputs to avoid startup flashes.
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN_Red, LED_ON));
    ESP_ERROR_CHECK(gpio_set_level(LED_PIN_Green, LED_OFF));
    const gpio_config_t config = {
        .pin_bit_mask = (1ULL << LED_PIN_Red) | (1ULL << LED_PIN_Green),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&config));
    const esp_timer_create_args_t timer = {
        .callback = blink_tick,
        .name = "refresh_led",
    };
    ESP_ERROR_CHECK(esp_timer_create(&timer, &blink_timer));
    initialized = true;
    // An idle tick performs no GPIO writes. No task or blocking delay is used.
    ESP_ERROR_CHECK(esp_timer_start_periodic(blink_timer, LED_REFRESH_HALF_PERIOD_MS * 1000ULL));
}

void led_refresh_begin(void) {
    if (!initialized) return;
    portENTER_CRITICAL(&led_lock);
    if (refresh_depth++ == 0) {
        green_level = LED_ON;
        gpio_set_level(LED_PIN_Green, green_level);
    }
    portEXIT_CRITICAL(&led_lock);
}

void led_refresh_end(void) {
    if (!initialized) return;
    portENTER_CRITICAL(&led_lock);
    if (refresh_depth) --refresh_depth;
    if (!refresh_depth) {
        green_level = LED_OFF;
        gpio_set_level(LED_PIN_Green, green_level);
    }
    // Sharing the same lock with blink_tick prevents a late callback relighting it.
    portEXIT_CRITICAL(&led_lock);
}
