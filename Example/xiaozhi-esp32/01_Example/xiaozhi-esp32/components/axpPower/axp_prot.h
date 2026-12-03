#ifndef AXP_PROT_H
#define AXP_PROT_H

#include <stdint.h>
#include <stdbool.h>

typedef enum axp2101_pwr_tab {
    DC1 = 1,
    ALDO1,
    ALDO2,
    ALDO3,
    ALDO4,
} axp2101_pwr_tab_t;

#ifdef __cplusplus
extern "C" {
#endif


void axp_init(void);
void axp2101_getVoltage_Task(void *arg);
int get_battery_power(void);
typedef struct {
    int level; // 0..100 when valid; -1 when unavailable.
    bool charging;
    bool discharging;
} axp_battery_status_t;
// Checked, bounded reads; false for absent battery, failed I2C or invalid data.
bool axp_get_battery_status(axp_battery_status_t *status);
bool axp_prepare_rtc_wakeup(void);
bool gatpwrstate(uint8_t tab);
bool enapwrstate(uint8_t tab); 
bool disapwrstate(uint8_t tab);
uint16_t getpwrVoltage(uint8_t tab);
uint16_t setpwrVoltage(uint8_t tab, uint16_t millivolt);
uint16_t getstat();
void axp_pwr_off();
bool get_usb_connected();

#ifdef __cplusplus
}
#endif

#endif 
