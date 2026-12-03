#include "Buttons.h"
#include "multi_button.h"

#include <Arduino.h>
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

namespace {
constexpr uint8_t BootPin = 0;
constexpr uint8_t KeyPin = 1;
Button buttons[2];
QueueHandle_t clicks;
esp_timer_handle_t pollTimer;

uint8_t readPin(uint8_t pin)
{
    return digitalRead(pin);
}

void queueClick(Button *button)
{
    xQueueSend(clicks, &button->button_id, 0);
}

void tick(void *)
{
    button_ticks();
}
}

bool Buttons::begin()
{
    clicks = xQueueCreate(8, sizeof(uint8_t));
    if (!clicks) {
        Serial.println("Unable to create button queue");
        return false;
    }

    const uint8_t pins[] = {BootPin, KeyPin};
    for (size_t i = 0; i < 2; ++i) {
        pinMode(pins[i], INPUT_PULLUP);
        button_init(&buttons[i], readPin, LOW, pins[i]);
        button_attach(&buttons[i], BTN_SINGLE_CLICK, queueClick);
        button_start(&buttons[i]);
    }

    esp_timer_create_args_t timerArgs = {};
    timerArgs.callback = tick;
    timerArgs.name = "sd_buttons";
    if (esp_timer_create(&timerArgs, &pollTimer) != ESP_OK ||
        esp_timer_start_periodic(pollTimer, TICKS_INTERVAL * 1000) != ESP_OK) {
        if (pollTimer) esp_timer_delete(pollTimer);
        for (auto &button : buttons) button_stop(&button);
        vQueueDelete(clicks);
        Serial.println("Unable to start button timer");
        return false;
    }
    return true;
}

bool Buttons::waitForClick()
{
    uint8_t pin;
    return xQueueReceive(clicks, &pin, pdMS_TO_TICKS(100)) == pdTRUE;
}
