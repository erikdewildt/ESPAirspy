#pragma once

/* Explains why the previous run ended, when the firmware itself restarted.
 * The reason lives in RTC no-init memory, so it survives a software reset and
 * is reported on the next boot. A power cycle or panic leaves it empty. */

/* Capture the reason left by the previous run. Call once, early in app_main. */
void bootinfo_capture(void);
/* Record why the firmware is about to restart. */
void bootinfo_set_reason(const char *reason);
/* Reason recorded before the current boot, or "" when there is none. */
const char *bootinfo_previous_reason(void);
