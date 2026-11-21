#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "settings.h"

/* NTP client for the system clock.
 * The time zone is fixed to Central European Time so diagnostic timestamps and
 * history are shown in local time. Servers are DNS names or IP literals from
 * settings; an empty entry selects the built-in default. */

/* Apply the server list and time zone. The client is not started until the
 * network is up; call ntp_start() from IP_EVENT_ETH_GOT_IP. */
esp_err_t ntp_init(const settings_t *s);
/* Start or restart the SNTP service once the interface has an address. */
esp_err_t ntp_start(void);
/* Apply a changed server list without a reboot; starts the client if needed. */
esp_err_t ntp_apply(const settings_t *s);
/* True when the system clock has been set (by NTP or /api/time). */
bool ntp_synced(void);
/* Current UNIX time in seconds, 0 while the clock is not set. */
uint32_t ntp_epoch(void);
