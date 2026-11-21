#include "ntp.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "diagnostics.h"

#define TAG "ntp"
/* Any clock value before this is treated as "not set" (2023-11-14). */
#define VALID_EPOCH 1700000000u
/* Central European Time with the EU daylight-saving rules. */
#define NTP_TIMEZONE "CET-1CEST,M3.5.0,M10.5.0/3"

static char servers[SETTINGS_NTP_COUNT][SETTINGS_NTP_HOST_LEN];
static bool configured;

static void time_synced(struct timeval *tv)
{
    (void)tv;
    ESP_LOGI(TAG, "Clock synchronised");
    diagnostics_event(false, "Clock synchronised from NTP");
}

static void copy_servers(const settings_t *s)
{
    for (int i = 0; i < SETTINGS_NTP_COUNT; i++)
        snprintf(servers[i], sizeof(servers[i]), "%s", s->ntp[i]);
}

static esp_err_t configure(void)
{
    esp_sntp_config_t cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG_MULTIPLE(SETTINGS_NTP_COUNT,
        ESP_SNTP_SERVER_LIST(servers[0], servers[1]));
    cfg.start = false;          /* started from IP_EVENT_ETH_GOT_IP */
    cfg.wait_for_sync = false;
    cfg.sync_cb = time_synced;
    if (configured) esp_netif_sntp_deinit();
    esp_err_t e = esp_netif_sntp_init(&cfg);
    configured = e == ESP_OK;
    if (e != ESP_OK) ESP_LOGE(TAG, "SNTP init: %s", esp_err_to_name(e));
    return e;
}

esp_err_t ntp_init(const settings_t *s)
{
    if (!s) return ESP_ERR_INVALID_ARG;
    setenv("TZ", NTP_TIMEZONE, 1);
    tzset();
    copy_servers(s);
    return configure();
}

esp_err_t ntp_start(void)
{
    if (!configured) return ESP_ERR_INVALID_STATE;
    esp_err_t e = esp_netif_sntp_start();
    if (e != ESP_OK) ESP_LOGW(TAG, "SNTP start: %s", esp_err_to_name(e));
    return e;
}

esp_err_t ntp_apply(const settings_t *s)
{
    if (!s) return ESP_ERR_INVALID_ARG;
    bool changed = false;
    for (int i = 0; i < SETTINGS_NTP_COUNT; i++)
        if (strcmp(servers[i], s->ntp[i])) changed = true;
    if (changed) {
        copy_servers(s);
        esp_err_t e = configure();
        if (e != ESP_OK) return e;
    }
    return ntp_start();
}

bool ntp_synced(void) { return time(NULL) >= (time_t)VALID_EPOCH; }

uint32_t ntp_epoch(void)
{
    time_t now = time(NULL);
    return now >= (time_t)VALID_EPOCH ? (uint32_t)now : 0;
}
