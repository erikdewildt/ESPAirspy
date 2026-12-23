#pragma once
#include <stdint.h>

/* Explains why the previous run ended. The firmware keeps its last recorded
 * step and a heartbeat in RTC no-init memory, so they survive a software
 * reset, a panic and a watchdog reset. A power cycle clears them. */

/* Capture what the previous run left. Call once, early in app_main. */
void bootinfo_capture(void);
/* Record why the firmware is about to restart, or the step it is at. */
void bootinfo_set_reason(const char *reason);
/* Heartbeat from the metrics task: uptime in seconds and the epoch, or 0
 * while the clock is not set. */
void bootinfo_alive(uint32_t uptime, uint32_t epoch);
/* Reason recorded before the current boot, or "" when there is none. */
const char *bootinfo_previous_reason(void);
/* Last heartbeat before the current boot; 0 when unknown. */
uint32_t bootinfo_previous_uptime(void);
uint32_t bootinfo_previous_epoch(void);
/* Cause of the last reset as reported by the chip. */
const char *bootinfo_reset_name(void);
