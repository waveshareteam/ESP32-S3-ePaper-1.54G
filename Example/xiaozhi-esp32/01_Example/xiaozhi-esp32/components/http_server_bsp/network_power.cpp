#include "network_power.h"
#include "network_power_state.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"

static portMUX_TYPE power_lock = portMUX_INITIALIZER_UNLOCKED;
static NetworkPowerState state;
static bool initialized;
static uint64_t now_ms() { return esp_timer_get_time() / 1000; }

void network_power_init(void) {
    portENTER_CRITICAL(&power_lock);
    state.Reset(now_ms()); initialized = true;
    portEXIT_CRITICAL(&power_lock);
}
void network_power_connected(bool connected) {
    portENTER_CRITICAL(&power_lock);
    if (initialized) state.Connected(connected, now_ms());
    portEXIT_CRITICAL(&power_lock);
}
bool network_power_begin_transfer(void) {
    portENTER_CRITICAL(&power_lock);
    bool accepted = !initialized || state.BeginTransfer();
    portEXIT_CRITICAL(&power_lock);
    return accepted;
}
void network_power_end_transfer(void) {
    portENTER_CRITICAL(&power_lock);
    if (initialized) state.EndTransfer();
    portEXIT_CRITICAL(&power_lock);
}
int network_power_claim_shutdown(void) {
    portENTER_CRITICAL(&power_lock);
    int reason = initialized ? state.ClaimShutdown(now_ms()) : 0;
    portEXIT_CRITICAL(&power_lock);
    return reason;
}
bool network_power_shutdown_pending(void) {
    portENTER_CRITICAL(&power_lock);
    bool pending = initialized && state.ShutdownPending(now_ms());
    portEXIT_CRITICAL(&power_lock);
    return pending;
}
void network_power_retry_shutdown(void) {
    portENTER_CRITICAL(&power_lock);
    state.RetryShutdown();
    portEXIT_CRITICAL(&power_lock);
}
