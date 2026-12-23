#include "restart_log.h"
#include "nvs.h"
#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
static unsigned char blob[4096];
static size_t blob_size;
static bool fail_open, fail_write;
esp_err_t nvs_open(const char *n, int m, nvs_handle_t *h) { assert(!strcmp(n, "restarts") && m == NVS_READWRITE); *h = 1; return fail_open ? ESP_FAIL : ESP_OK; }
void nvs_close(nvs_handle_t h) { (void)h; }
esp_err_t nvs_get_blob(nvs_handle_t h, const char *k, void *out, size_t *size) { (void)h; (void)k; if (!blob_size || *size < blob_size) return ESP_FAIL; memcpy(out, blob, blob_size); *size = blob_size; return ESP_OK; }
esp_err_t nvs_set_blob(nvs_handle_t h, const char *k, const void *in, size_t size) { (void)h; (void)k; if (fail_write) return ESP_FAIL; assert(size <= sizeof(blob)); memcpy(blob, in, size); blob_size = size; return ESP_OK; }
esp_err_t nvs_commit(nvs_handle_t h) { (void)h; return ESP_OK; }
int main(void)
{
    restart_entry_t out[RESTART_LOG_ENTRIES + 4];
    uint32_t total = 9;
    assert(restart_log_get(out, 4, &total) == 0 && total == 0);
    assert(restart_log_add("power-on", "", 0, 0) == ESP_OK);
    assert(restart_log_add("panic", "stream on", 3276, 1798006680u) == ESP_OK);
    assert(restart_log_get(out, 28, &total) == 2 && total == 2);
    assert(!strcmp(out[0].reset, "panic") && !strcmp(out[0].note, "stream on") && out[0].uptime == 3276 && out[0].ended == 1798006680u);
    assert(!strcmp(out[1].reset, "power-on") && !out[1].note[0]);
    /* Wrap: only the newest entries stay, the total keeps counting. */
    for (uint32_t i = 0; i < 40; i++) assert(restart_log_add("watchdog", "x", i, 0) == ESP_OK);
    assert(restart_log_get(out, 28, &total) == RESTART_LOG_ENTRIES && total == 42);
    for (uint32_t i = 0; i < RESTART_LOG_ENTRIES; i++) assert(out[i].uptime == 39 - i);
    /* Unprintable or JSON-breaking bytes and long notes are made safe. */
    assert(restart_log_add("panic", "a\"b\\c\n\xff" "0123456789012345678901234567890123456789", 1, 0) == ESP_OK);
    restart_log_get(out, 1, NULL);
    assert(!strncmp(out[0].note, "a?b?c??0123", 11) && strlen(out[0].note) == sizeof(out[0].note) - 1);
    /* A failed write still reports this boot from RAM, and is not persisted. */
    fail_write = true;
    assert(restart_log_add("brownout", "", 5, 0) != ESP_OK);
    restart_log_get(out, 1, &total);
    assert(!strcmp(out[0].reset, "brownout") && total == 44);
    fail_write = false;
    assert(restart_log_add("software", "", 6, 0) == ESP_OK);
    restart_log_get(out, 2, &total);
    assert(total == 44 && !strcmp(out[1].reset, "panic"));
    /* Corrupt or unavailable storage starts a new log instead of failing. */
    blob[0] ^= 1;
    assert(restart_log_add("panic", "", 1, 0) == ESP_OK && restart_log_get(out, 28, &total) == 1 && total == 1);
    fail_open = true;
    assert(restart_log_add("panic", "", 1, 0) != ESP_OK && restart_log_get(out, 28, &total) == 1);
    puts("Restart log: order, wrap, text sanitising, failed write, corrupt and missing storage passed");
}
