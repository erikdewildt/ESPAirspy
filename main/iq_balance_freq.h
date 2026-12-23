#pragma once
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Adaptive I/Q-imbalance (image-rejection) correction.
 *
 * A small gain and phase difference between the I and Q paths adds a weak
 * mirror image of every signal around the oscillator: z' = z + k*conj(z). This
 * module estimates the complex k and subtracts k*conj(z').
 *
 * k follows from the correlation between FFT bins that mirror each other
 * around the oscillator, averaged over about 100 seconds. libairspyhf uses the
 * same correlation in a perturbed search over short averages; at the FFT rate
 * this processor can spare, that search was too noisy and could make the image
 * stronger than without correction.
 *
 * Samples are in Airspy USB order: interleaved Q,I int16 pairs. The estimate
 * runs in its own task; the USB callback only copies one frame per 24 ms and
 * applies the correction. */

#define IQ_BAL_FREQ_FFT_BINS 512u /* 1.5 kHz per bin at 768 kS/s */

typedef struct { float re, im; } iq_balance_freq_complex_t;

/* Estimator buffers and statistics, about 12 KiB. */
typedef struct {
    iq_balance_freq_complex_t frame[IQ_BAL_FREQ_FFT_BINS];
    iq_balance_freq_complex_t corr[IQ_BAL_FREQ_FFT_BINS / 2]; /* by distance from the LO */
    float power[IQ_BAL_FREQ_FFT_BINS];
    float window[IQ_BAL_FREQ_FFT_BINS];
    float frames;
    unsigned since_solve;
} iq_balance_freq_work_t;

typedef struct {
    /* Written by the estimator, read by the callback. Each load and store is
     * atomic on the target; a mixed pair for one block is harmless. */
    volatile float re, im;
    float last_re, last_im; /* value at the end of the previous block */
    float err_q, err_i;     /* rounding error carried to the next sample */
    uint32_t wait, fill;    /* samples until the next frame, samples in it */
    atomic_bool busy;       /* the estimator owns work->frame */
    iq_balance_freq_work_t *work; /* NULL: samples pass unchanged */
    void *task;
} iq_balance_freq_t;

void iq_balance_freq_init(iq_balance_freq_t *b, iq_balance_freq_work_t *work);
/* Call from the callback when the stage is toggled. Keeps the estimate. */
void iq_balance_freq_reset(iq_balance_freq_t *b);
/* Correct samples in place and feed the estimator. */
void iq_balance_freq_process(iq_balance_freq_t *b, int16_t *samples, size_t count);
/* Add work->frame to the statistics. Called by the task, or inline on a host. */
void iq_balance_freq_estimate(iq_balance_freq_t *b);
/* Image level that is being corrected, in dB relative to its signal. */
float iq_balance_freq_image_db(const iq_balance_freq_t *b);
#ifdef ESP_PLATFORM
/* Allocate the work area and start the estimator task. */
bool iq_balance_freq_start(iq_balance_freq_t *b, int priority);
#endif
