#include "button_bsp.h"
#include "button_gpio.h"
#include "driver/gpio.h"
#include "esp_log.h"

EventGroupHandle_t key_groups;
EventGroupHandle_t boot_groups;
EventGroupHandle_t pwr_groups;
static button_handle_t boot_button, key1_button, power_button;
static QueueHandle_t key1_events;
static bool menu_mode, key1_armed, key1_gesture_valid;

static void send_key1(button_key1_event_type_t type, uint8_t clicks) {
    if (!key1_gesture_valid) return;
    if (menu_mode) {
        button_key1_event_t event = {.type=type, .clicks=clicks};
        if (xQueueSend(key1_events, &event, 0) != pdTRUE)
            ESP_LOGW("buttons", "KEY1 queue full");
    } else if (type == BUTTON_KEY1_LONG) {
        xEventGroupSetBits(key_groups, set_bit_button(1));
    } else if (clicks == 1) {
        xEventGroupSetBits(key_groups, set_bit_button(0));
    } else if (clicks == 2) {
        xEventGroupSetBits(key_groups, set_bit_button(3));
    }
}

static void key1_event(void *handle, void *arg) {
    button_event_t event = iot_button_get_event(handle);
    if (event == BUTTON_PRESS_DOWN) {
        key1_gesture_valid = key1_armed;
    } else if (event == BUTTON_PRESS_UP) {
        // A press held across reboot must finish before accepting a new gesture.
        key1_armed = true;
        if (key1_gesture_valid) xEventGroupSetBits(key_groups, set_bit_button(2));
    } else if (event == BUTTON_SINGLE_CLICK) send_key1(BUTTON_KEY1_CLICK, 1);
    else if (event == BUTTON_DOUBLE_CLICK) send_key1(BUTTON_KEY1_CLICK, 2);
    else if (event == BUTTON_PRESS_REPEAT_DONE) {
        uint8_t count = iot_button_get_repeat(handle);
        if (count >= 3) send_key1(BUTTON_KEY1_CLICK, count);
    } else if (event == BUTTON_LONG_PRESS_START) send_key1(BUTTON_KEY1_LONG, 0);
}

static void boot_event(void *handle, void *arg) {
    switch (iot_button_get_event(handle)) {
    case BUTTON_SINGLE_CLICK: xEventGroupSetBits(boot_groups, set_bit_button(0)); break;
    case BUTTON_DOUBLE_CLICK: xEventGroupSetBits(boot_groups, set_bit_button(4)); break;
    case BUTTON_LONG_PRESS_START: xEventGroupSetBits(boot_groups, set_bit_button(1)); break;
    case BUTTON_PRESS_REPEAT: xEventGroupSetBits(boot_groups, set_bit_button(2)); break;
    case BUTTON_PRESS_UP: xEventGroupSetBits(boot_groups, set_bit_button(3)); break;
    default: break;
    }
}

static void power_click(void *handle, void *arg) {
    //ESP_LOGW("buttons", "GPIO21 power-key click (no voice-session action)");
    xEventGroupSetBits(pwr_groups, set_bit_button(0));
}

static button_handle_t create_button(int gpio, int active_level) {
    const button_config_t config = {.long_press_time=1000, .short_press_time=250};
    const button_gpio_config_t gpio_config = {.gpio_num=gpio, .active_level=active_level};
    button_handle_t handle = NULL;
    ESP_ERROR_CHECK(iot_button_new_gpio_device(&config, &gpio_config, &handle));
    return handle;
}

void button_Init(bool in_menu) {
    menu_mode = in_menu;
    key_groups = xEventGroupCreate();
    boot_groups = xEventGroupCreate();
    pwr_groups = xEventGroupCreate();
    key1_events = xQueueCreate(16, sizeof(button_key1_event_t));
    ESP_ERROR_CHECK(key_groups && boot_groups && pwr_groups && key1_events ? ESP_OK : ESP_ERR_NO_MEM);
    boot_button = create_button(0, 0);
    key1_button = create_button(1, 0);
    power_button = create_button(21, 1);
    key1_armed = gpio_get_level(GPIO_NUM_1) != 0;
    key1_gesture_valid = key1_armed;
    const button_event_t key1_types[] = {BUTTON_PRESS_DOWN, BUTTON_PRESS_UP,
        BUTTON_SINGLE_CLICK, BUTTON_DOUBLE_CLICK, BUTTON_PRESS_REPEAT_DONE, BUTTON_LONG_PRESS_START};
    for (unsigned i=0; i<sizeof(key1_types)/sizeof(key1_types[0]); ++i)
        ESP_ERROR_CHECK(iot_button_register_cb(key1_button, key1_types[i], NULL, key1_event, NULL));
    const button_event_t boot_types[] = {BUTTON_SINGLE_CLICK, BUTTON_DOUBLE_CLICK,
        BUTTON_LONG_PRESS_START, BUTTON_PRESS_REPEAT, BUTTON_PRESS_UP};
    for (unsigned i=0; i<sizeof(boot_types)/sizeof(boot_types[0]); ++i)
        ESP_ERROR_CHECK(iot_button_register_cb(boot_button, boot_types[i], NULL, boot_event, NULL));
    ESP_ERROR_CHECK(iot_button_register_cb(power_button, BUTTON_SINGLE_CLICK, NULL, power_click, NULL));
}

QueueHandle_t button_key1_event_queue(void) { return key1_events; }
button_handle_t button_boot_handle(void) { return boot_button; }
uint8_t user_button_get_repeat_count(void) { return iot_button_get_repeat(key1_button); }
uint8_t user_boot_get_repeat_count(void) { return iot_button_get_repeat(boot_button); }
