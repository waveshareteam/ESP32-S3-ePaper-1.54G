#pragma once

#define LED_PIN_Red 47
#define LED_PIN_Green 48
#define LED_ON 1
#define LED_OFF 0
#define LED_REFRESH_HALF_PERIOD_MS 250

#ifdef __cplusplus
extern "C" {
#endif

// Active-high status LEDs. Initialize once at app startup.
void led_init(void);
// Green starts on, then blinks until the matching end call. Red stays on.
void led_refresh_begin(void);
void led_refresh_end(void);

#ifdef __cplusplus
}
#endif
