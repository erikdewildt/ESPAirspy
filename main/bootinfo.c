#include "bootinfo.h"
#include <stdio.h>
#include <string.h>
#include "esp_attr.h"
#include "esp_system.h"

#define BOOTINFO_MAGIC 0x45535042u /* "ESPB" */

typedef struct {
    uint32_t magic;
    char reason[96];
    uint32_t uptime, epoch, check; /* see bootinfo_alive */
} bootinfo_t;

RTC_NOINIT_ATTR static bootinfo_t record;
static char previous[sizeof(record.reason)];
static uint32_t previous_uptime, previous_epoch;

void bootinfo_capture(void)
{
    previous[0] = 0;
    previous_uptime = previous_epoch = 0;
    if (record.magic == BOOTINFO_MAGIC) {
        snprintf(previous, sizeof(previous), "%.*s", (int)sizeof(record.reason) - 1, record.reason);
        if (record.check == (record.uptime ^ record.epoch ^ BOOTINFO_MAGIC)) {
            previous_uptime = record.uptime;
            previous_epoch = record.epoch;
        }
    }
    memset(&record, 0, sizeof(record));
    record.magic = BOOTINFO_MAGIC;
}

void bootinfo_set_reason(const char *reason)
{
    snprintf(record.reason, sizeof(record.reason), "%s", reason ? reason : "");
    record.magic = BOOTINFO_MAGIC;
}

void bootinfo_alive(uint32_t uptime, uint32_t epoch)
{
    record.uptime = uptime;
    record.epoch = epoch;
    record.check = uptime ^ epoch ^ BOOTINFO_MAGIC;
}

const char *bootinfo_previous_reason(void) { return previous; }
uint32_t bootinfo_previous_uptime(void) { return previous_uptime; }
uint32_t bootinfo_previous_epoch(void) { return previous_epoch; }

const char *bootinfo_reset_name(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "external";
    case ESP_RST_SW: return "software";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "interrupt-watchdog";
    case ESP_RST_TASK_WDT: return "task-watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep-sleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO: return "sdio";
    case ESP_RST_USB: return "usb";
    case ESP_RST_PWR_GLITCH: return "power-glitch";
    case ESP_RST_CPU_LOCKUP: return "cpu-lockup";
    default: return "unknown";
    }
}
