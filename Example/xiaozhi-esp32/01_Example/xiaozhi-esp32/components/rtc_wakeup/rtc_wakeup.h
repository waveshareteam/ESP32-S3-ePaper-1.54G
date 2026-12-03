#pragma once
#include <stdint.h>
#include "esp_err.h"
#define RTC_WAKEUP_MAX_SECONDS (27U * 24U * 60U * 60U)
#ifdef __cplusplus
extern "C" {
#endif
// Clear retained alarm/timer sources on every cold boot before PMIC setup.
esp_err_t rtc_wakeup_clear(void);
// Relative alarm in seconds, without changing the RTC's time/calendar.
// Limit to 27 days so the day-of-month alarm cannot match an earlier month.
esp_err_t rtc_wakeup_schedule(uint32_t seconds);
#ifdef __cplusplus
}
#endif
