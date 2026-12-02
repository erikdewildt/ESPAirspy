#pragma once
#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>
uint64_t spy_server_bytes_sent(void);
uint32_t spy_server_connections(void);
bool spy_server_client_connected(void);
bool spy_server_listening(void);
/* Allow clients to request 8-bit I/Q (half the bandwidth, about 48 dB less range). */
void spy_server_set_uint8(bool allowed);
esp_err_t spy_server_start(void);

uint32_t spy_server_iq_sample_rate(void);
uint32_t spy_server_iq_frequency(void);
uint64_t spy_server_clipped_components(void);

typedef struct {
    uint64_t samples_sent;
    uint64_t discarded_samples; /* input samples dropped from the ring at a retune or stream stop */
    uint32_t empty_reads;
    uint32_t send_failures;
    uint32_t max_send_us;
} spy_iq_stats_t;

void spy_server_iq_stats(spy_iq_stats_t *stats);
