#pragma once
#include <stdint.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "network_frame.h"
extern EventGroupHandle_t server_groups;
#define NETWORK_FRAME_READY BIT0
#ifdef __cplusplus
extern "C" {
#endif
esp_err_t network_server_start(uint8_t *frame);
esp_err_t network_frame_complete(void);
void network_reset_to_ap(void);
#ifdef __cplusplus
}
#endif
