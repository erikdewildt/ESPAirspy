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
/* Zero-IF IF shift, as libairspyhf DEFAULT_IF_SHIFT: the LO sits 5 kHz above
 * the requested frequency, so the LO leak and the DC-blocker notch land 5 kHz
 * off the stream centre. The mixer moves the signal back. */
#define AIRSPY_IF_SHIFT_HZ 5000
/* LO in kHz for an oscillator-adjusted frequency: IF shift, rounded to the
 * receiver's 1 kHz grid, never below the 180 kHz floor. */
uint32_t airspy_lo_khz(double adjusted_hz);
bool airspy_parse_frequency_delta(const uint8_t *data,size_t size,double *hz);
