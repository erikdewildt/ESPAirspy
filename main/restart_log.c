#include "restart_log.h"
#include <string.h>
#include "nvs.h"

#define FORMAT 0x52535431u /* "RST1"; change it when the layout changes */
#define KEY "log"

typedef struct {
    uint32_t format, total, count;
    restart_entry_t entries[RESTART_LOG_ENTRIES]; /* newest first */
} restart_log_t;
_Static_assert(sizeof(restart_entry_t) == 64, "Change FORMAT when the persistent layout changes");

/* Written once by app_main before the web server starts, read-only after. */
static restart_log_t state;

/* The note comes from RTC memory; keep it printable and safe inside JSON. */
static void copy_text(char *out, size_t size, const char *in)
{
    size_t i = 0;
    for (; in && in[i] && i + 1 < size; i++)
        out[i] = in[i] < 0x20 || in[i] > 0x7e || in[i] == '"' || in[i] == '\\' ? '?' : in[i];
    memset(out + i, 0, size - i);
}

esp_err_t restart_log_add(const char *reset, const char *note, uint32_t uptime, uint32_t ended)
{
    nvs_handle_t h;
    size_t size = sizeof(state);
    esp_err_t e = nvs_open("restarts", NVS_READWRITE, &h);
    if (e != ESP_OK || nvs_get_blob(h, KEY, &state, &size) != ESP_OK || size != sizeof(state) ||
        state.format != FORMAT || state.count > RESTART_LOG_ENTRIES)
        memset(&state, 0, sizeof(state));
    state.format = FORMAT;
    state.total++;
    memmove(&state.entries[1], &state.entries[0], sizeof(state.entries) - sizeof(state.entries[0]));
    if (state.count < RESTART_LOG_ENTRIES) state.count++;
    restart_entry_t *n = &state.entries[0];
    n->ended = ended;
    n->uptime = uptime;
    copy_text(n->reset, sizeof(n->reset), reset);
    copy_text(n->note, sizeof(n->note), note);
    if (e != ESP_OK) return e;
    e = nvs_set_blob(h, KEY, &state, sizeof(state));
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e;
}

size_t restart_log_get(restart_entry_t *out, size_t cap, uint32_t *total)
{
    size_t n = state.count < cap ? state.count : cap;
    if (n) memcpy(out, state.entries, n * sizeof(*out));
    if (total) *total = state.total;
    return n;
}
