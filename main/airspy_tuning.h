#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool airspy_parse_calibration(const uint8_t *data,size_t size,int32_t *ppb);
/* Front-end words of the factory record (CONFIG_READ): VCTCXO trim at offset 8
 * and front-end option flags at offset 12. libairspyhf sends both back with
 * SET_VCTCXO_CALIBRATION (17) and SET_FRONTEND_OPTIONS (18) whenever the record
 * magic is valid, independent of the ppb plausibility check. */
bool airspy_parse_frontend_config(const uint8_t *data,size_t size,uint16_t *vctcxo,uint32_t *options);
double airspy_adjusted_frequency(uint32_t requested_hz,int32_t ppb);
bool airspy_parse_frequency_delta(const uint8_t *data,size_t size,double *hz);
