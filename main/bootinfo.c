#include "bootinfo.h"
#include <stdio.h>
#include <string.h>
#include "esp_attr.h"

#define BOOTINFO_MAGIC 0x45535042u /* "ESPB" */

typedef struct {
    uint32_t magic;
    char reason[96];
} bootinfo_t;

RTC_NOINIT_ATTR static bootinfo_t record;
static char previous[sizeof(record.reason)];

void bootinfo_capture(void)
{
    if (record.magic == BOOTINFO_MAGIC && record.reason[0])
        snprintf(previous, sizeof(previous), "%s", record.reason);
    else
        previous[0] = 0;
    memset(&record, 0, sizeof(record));
    record.magic = BOOTINFO_MAGIC;
}

void bootinfo_set_reason(const char *reason)
{
    snprintf(record.reason, sizeof(record.reason), "%s", reason ? reason : "");
    record.magic = BOOTINFO_MAGIC;
}

const char *bootinfo_previous_reason(void) { return previous; }
