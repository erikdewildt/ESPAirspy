#pragma once
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

/* The last restarts, kept in NVS so they survive resets and power loss. One
 * entry is added per boot and describes how the run before it ended. */
#define RESTART_LOG_ENTRIES 24

typedef struct {
    uint32_t ended;     /* epoch the previous run was last seen alive, 0 = unknown */
    uint32_t uptime;    /* seconds the previous run lasted, 0 = unknown */
    char     reset[20]; /* reset cause reported by the chip */
    char     note[36];  /* last step the firmware recorded */
} restart_entry_t;

/* Load the log and append this boot. The entry stays available in RAM when
 * NVS cannot be written; the error is returned. */
esp_err_t restart_log_add(const char *reset, const char *note, uint32_t uptime, uint32_t ended);
/* Copy up to cap entries, newest first. total counts every logged boot. */
size_t restart_log_get(restart_entry_t *out, size_t cap, uint32_t *total);
