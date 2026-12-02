#pragma once
#include <stddef.h>
#include <stdint.h>

/* First-order DC blocker (high-pass) for the Airspy HF+ baseband.
 *
 * The HF+ zero/low-IF front end leaks the LO into the baseband, producing a DC
 * spike at the passband center that masks weak signals within a few Hz of
 * center and biases an IQ-imbalance estimate. This module removes the DC (and
 * very low frequencies) with a first-order high-pass:
 *
 *     y[n] = x[n] - x[n-1] + R * y[n-1]
 *
 * with R close to 1, giving a -3 dB cutoff near (1-R)*Fs/(2*pi). For
 * R = 0.999 at 768 kS/s the cutoff is about 120 Hz, wide enough to also take
 * out the few-hertz drift of the LO leak; signals above ~1 kHz pass
 * essentially unchanged. The LO sits 5 kHz above the requested frequency (IF
 * shift), so the notch never lands on the frequency the client tuned.
 *
 * Samples are the raw Airspy USB order: interleaved Q,I int16 pairs. The filter
 * runs on Q and I independently and keeps its state across blocks.
 *
 * The int16 output uses first-order error feedback. Plain rounding of x - DC
 * leaves the fractional part of the DC (up to 0.5 LSB) in the stream; with
 * high attenuation the noise is only about 1 LSB and that residue shows as
 * the LO-leak line. Feeding the rounding error into the next sample puts a
 * zero of the quantisation noise at DC instead.
 */
typedef struct {
    float x1_q, x1_i; /* previous input */
    float y1_q, y1_i; /* previous output (filter state) */
    float e_q, e_i;   /* rounding error carried to the next sample */
} dc_block_t;

void dc_block_init(dc_block_t *d);
void dc_block_process(dc_block_t *d, int16_t *samples, size_t complex_count);
