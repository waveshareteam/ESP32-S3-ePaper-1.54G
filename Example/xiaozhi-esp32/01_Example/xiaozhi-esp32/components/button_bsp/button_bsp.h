#ifndef BUTTON_BSP_H
#define BUTTON_BSP_H
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "iot_button.h"
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

extern EventGroupHandle_t key_groups;
extern EventGroupHandle_t boot_groups;
extern EventGroupHandle_t pwr_groups;
#define set_bit_button(x) ((uint32_t)(0x01)<<(x))
#define get_bit_button(x,y) (((uint32_t)(x)>>(y)) & 0x01)
#define set_bit_all 0x00ffffff                   //Up to 24 bits


//set bit
#define set_bit_data(x,y) (x |= (0x01<<y))
#define clr_bit_data(x,y) (x &= ~(0x01<<y))
#define get_bit_data(x,y) ((x>>y) & 0x01)
#define rset_bit_data(x) ((uint32_t)0x01<<(x))

typedef enum { BUTTON_KEY1_CLICK, BUTTON_KEY1_LONG } button_key1_event_type_t;
typedef struct {
    button_key1_event_type_t type;
    uint8_t clicks;
} button_key1_event_t;
void button_Init(bool in_menu);
QueueHandle_t button_key1_event_queue(void);
button_handle_t button_boot_handle(void);
uint8_t user_button_get_repeat_count(void);
uint8_t user_boot_get_repeat_count(void);
#ifdef __cplusplus
}
#endif
#endif