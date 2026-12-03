#pragma once
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
void network_power_init(void);
void network_power_connected(bool connected);
bool network_power_begin_transfer(void);
void network_power_end_transfer(void);
// 0=no shutdown, 2=unconnected/disconnected for five minutes.
int network_power_claim_shutdown(void);
bool network_power_shutdown_pending(void);
void network_power_retry_shutdown(void);
#ifdef __cplusplus
}
#endif
