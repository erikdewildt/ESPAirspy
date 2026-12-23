/* Host test for the adaptive IQ balancer: residual image on realistic input,
 * through the same int16 path as the firmware. */
#include "iq_balance_freq.h"
#include <assert.h>
#include <complex.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#define BLOCK 4096
#define TAU 6.283185307179586
static uint64_t seed = 88172645463325252ull;
static double uniform(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return (double)(seed >> 11) / 9007199254740992.0; }
static float noise[1 << 18];
static iq_balance_freq_t b;
static iq_balance_freq_work_t work;

/* Residual image in dB after `seconds` of noise plus three fading stations. */
static double residual(double sigma, double station, double complex k, double dc, double seconds)
{
    static const double f[3] = {0.071, -0.183, 0.262}, level[3] = {1, .4, .2};
    static int16_t iq[2 * BLOCK];
    double complex osc[3] = {1, 1, 1}, step[3];
    for (int s = 0; s < 3; s++) step[s] = cexp(I * TAU * f[s]);
    iq_balance_freq_init(&b, &work);
    unsigned blocks = (unsigned)(seconds * 768000 / BLOCK);
    for (unsigned n = 0; n < blocks; n++) {
        for (int s = 0; s < 3; s++) osc[s] /= cabs(osc[s]);
        size_t at = (size_t)(uniform() * ((1 << 18) - 2 * BLOCK));
        for (unsigned i = 0; i < BLOCK; i++) {
            double complex z = sigma * (noise[at + 2 * i] + I * noise[at + 2 * i + 1]);
            if (station > 0) for (int s = 0; s < 3; s++) {
                z += station * level[s] * (1 + .5 * sin(n * .05 * (s + 1))) * osc[s];
                osc[s] *= step[s];
            }
            z += k * conj(z) + dc * (1 + I);
            iq[2 * i] = (int16_t)lrint(cimag(z));
            iq[2 * i + 1] = (int16_t)lrint(creal(z));
        }
        iq_balance_freq_process(&b, iq, BLOCK);
    }
    return 20 * log10(cabs(k - (b.re + I * b.im)) + 1e-9);
}

/* Image of a tone after correction, measured on the int16 output. */
static double output_image(double complex k, double amplitude)
{
    static int16_t iq[2 * 65536];
    for (unsigned i = 0; i < 65536; i++) {
        double complex z = amplitude * cexp(I * TAU * i / 64);
        z += k * conj(z);
        iq[2 * i] = (int16_t)lrint(cimag(z)); iq[2 * i + 1] = (int16_t)lrint(creal(z));
    }
    iq_balance_freq_process(&b, iq, 65536);
    double complex signal = 0, image = 0;
    for (unsigned i = 32768; i < 65536; i++) {
        double complex z = iq[2 * i + 1] + I * iq[2 * i], o = cexp(I * TAU * i / 64);
        signal += z * conj(o); image += z * o;
    }
    return 20 * log10(cabs(image) / cabs(signal));
}

int main(void)
{
    for (unsigned i = 0; i < sizeof(noise) / sizeof(*noise); i++)
        noise[i] = (float)(sqrt(-2 * log(uniform() + 1e-300)) * cos(TAU * uniform()));
    const double complex k = .0027 + .003 * I; /* -47.9 dB */
    static const struct { double sigma, station, dc, seconds, limit; } cases[] = {
        {2, 0, 0, 60, -56}, {40, 0, 0, 60, -56}, {300, 0, 0, 60, -56},
        {2, 30, 0, 20, -60}, {20, 300, 0, 20, -60}, {100, 3000, 0, 20, -60},
        {20, 300, 2000, 20, -60}, {5, 8000, 0, 5, -60},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(*cases); i++) {
        double r = residual(cases[i].sigma, cases[i].station, k, cases[i].dc, cases[i].seconds);
        printf("noise %3.0f LSB, station %4.0f LSB, DC %4.0f, %2.0f s: image -47.9 -> %.1f dB\n",
               cases[i].sigma, cases[i].station, cases[i].dc, cases[i].seconds, r);
        assert(r < cases[i].limit);
    }
    /* The applied correction must match the estimated k in sign and order. */
    double image = output_image(k, 20000);
    printf("Tone through the int16 path: image %.1f dB\n", image);
    assert(image < -60);

    /* Little signal: never worse than the library default. */
    double start = 20 * log10(cabs(k - .0045)), early = residual(300, 0, k, 0, 2);
    printf("After 2 s of noise: %.1f dB (start %.1f dB)\n", early, start);
    assert(early < start + 1);
    /* Corrupt statistics are dropped and the last estimate stays in use. */
    float re = b.re, im = b.im;
    work.corr[50].re = NAN;
    for (int i = 0; i < 40 && work.frames > 0; i++) { memset(work.frame, 0, sizeof(work.frame)); iq_balance_freq_estimate(&b); }
    assert(work.frames < 40 && b.re == re && b.im == im);
    /* Silence and a stage without memory leave zeros and samples alone. */
    int16_t s[4] = {0, 0, 0, 0};
    iq_balance_freq_process(&b, s, 2);
    iq_balance_freq_t off; memset(&off, 0, sizeof(off));
    int16_t t[2] = {1234, -4321};
    iq_balance_freq_process(&off, t, 1);
    assert(t[0] == 1234 && t[1] == -4321);
    puts("iq_balance_freq: residual image, sign, warm-up, corrupt statistics and missing memory passed");
    return 0;
}
