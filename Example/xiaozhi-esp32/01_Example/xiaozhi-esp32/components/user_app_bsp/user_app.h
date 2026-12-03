#ifndef USER_APP_H
#define USER_APP_H
#include "freertos/FreeRTOS.h"


bool User_Mode_switch_pending(void);
uint8_t User_Mode_init(uint8_t startup_mode); // Common controls initialize even if SD mounting fails

extern SemaphoreHandle_t epaper_gui_semapHandle;  
extern EventGroupHandle_t epaper_groups;


void User_xiaozhi_app_init(void); // init
bool User_xiaozhi_select_image(int number);
bool User_xiaozhi_set_loop(bool enabled);
bool User_xiaozhi_set_interval(uint32_t seconds);
void User_xiaozhi_stop_chat(void);
extern int sdcard_bmp_Quantity;


void User_Basic_mode_app_init(void);


void User_Network_mode_app_init(void);

void Mode_Selection_Init(void);

#endif
