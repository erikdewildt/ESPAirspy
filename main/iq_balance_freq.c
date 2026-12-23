/* Adaptive I/Q-imbalance (image-rejection) correction; see iq_balance_freq.h.
 *
 * The FFT routine is derived from the BSD-3-Clause-style libairspyhf
 * iqbalancer.c:
 *   Copyright (c) 2016-2023, Youssef Touil <youssef@airspy.com>
 *   Copyright (c) 2018, Leif Asbrink <leif@sm5bsz.com>
 */
#include "iq_balance_freq.h"
#include "airspy_signal.h"
#include <math.h>
#include <string.h>
#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

#define PI 3.14159265358979f
#define N IQ_BAL_FREQ_FFT_BINS
/* Bins near the LO are skipped: they hold the DC leak, and a station whose
 * carrier sits on the LO has sidebands that look like an image. 7 kHz. */
#define CENTER_SKIP 5
/* Bins in the anti-alias filter slope at both edges are skipped. */
#define EDGE_SKIP 23
/* One frame per 24 ms. The averages forget over FORGET frames (about 100 s),
 * because the imbalance only drifts slowly. */
#define FRAME_INTERVAL 18432u
#define FORGET 4096.f
#define SOLVE_FRAMES 32
/* The HF+ default from libairspyhf, weighted as if it were known to 0.003.
 * Without enough signal the correction stays close to it. */
#define PRIOR_RE 0.0045f
#define PRIOR_WEIGHT (1.f/(.003f*.003f))
/* Limits how much one strong station counts, so that several contribute. */
#define MAX_WEIGHT 1e4f
/* Larger estimates are not physical for this receiver and are rejected. */
#define MAX_IMAGE .05f

/* In-place radix-2 DIT FFT with a final half-swap (FFT-shifted output). */
static void fft(iq_balance_freq_complex_t *buffer, int length)
{
    int nm1 = length - 1, nd2 = length / 2;
    int i, j, jm1, k, l, m, le, le2, ip;
    iq_balance_freq_complex_t u, t, r;

    m = 0; i = length;
    while (i > 1) { ++m; i >>= 1; }

    j = nd2;
    for (i = 1; i < nm1; ++i) {
        if (i < j) { t = buffer[j]; buffer[j] = buffer[i]; buffer[i] = t; }
        k = nd2;
        while (k <= j) { j -= k; k >>= 1; }
        j += k;
    }

    for (l = 1; l <= m; ++l) {
        le = 1 << l; le2 = le / 2;
        u.re = 1.0f; u.im = 0.0f;
        r.re = cosf(PI / le2); r.im = -sinf(PI / le2);
        for (j = 1; j <= le2; ++j) {
            jm1 = j - 1;
            for (i = jm1; i <= nm1; i += le) {
                ip = i + le2;
                t.re = u.re * buffer[ip].re - u.im * buffer[ip].im;
                t.im = u.im * buffer[ip].re + u.re * buffer[ip].im;
                buffer[ip].re = buffer[i].re - t.re;
                buffer[ip].im = buffer[i].im - t.im;
                buffer[i].re += t.re;
                buffer[i].im += t.im;
            }
            t.re = u.re * r.re - u.im * r.im;
            t.im = u.im * r.re + u.re * r.im;
            u.re = t.re; u.im = t.im;
        }
    }

    for (i = 0; i < nd2; i++) {
        j = nd2 + i;
        t = buffer[i]; buffer[i] = buffer[j]; buffer[j] = t;
    }
}

void iq_balance_freq_init(iq_balance_freq_t *b,iq_balance_freq_work_t *work)
{
    memset(b,0,sizeof(*b));memset(work,0,sizeof(*work));
    b->work=work;
    b->re=b->last_re=PRIOR_RE;
    for(unsigned i=0;i<N;i++) {
        float x=2.f*PI*(float)i/(float)(N-1);
        work->window[i]=.35875f-.48829f*cosf(x)+.14128f*cosf(2.f*x)-.01168f*cosf(3.f*x);
    }
}

void iq_balance_freq_reset(iq_balance_freq_t *b)
{
    b->wait=0;b->fill=0;b->err_q=b->err_i=0.f;
}

/* For a small image z'=z+k*conj(z), E[Z'(f)Z'(-f)] = k*(P(f)+P(-f)). Combine
 * all bin pairs, each weighted by the inverse variance P(f)P(-f). A pair with
 * a signal on one side only is therefore the most informative. */
static void solve(iq_balance_freq_t *b)
{
    iq_balance_freq_work_t *w=b->work;
    float weight=PRIOR_WEIGHT,re=PRIOR_RE*PRIOR_WEIGHT,im=0.f;
    for(unsigned d=CENTER_SKIP;d<N/2-EDGE_SKIP;d++) {
        float p=w->power[N/2+d],m=w->power[N/2-d],sum=p+m;
        if(!(p>0.f && m>0.f))continue;
        float ratio=sum/p*(sum/m),scale=ratio>MAX_WEIGHT?MAX_WEIGHT/ratio:1.f;
        float information=scale*ratio*w->frames;
        re+=information*(w->corr[d].re/sum);im+=information*(w->corr[d].im/sum);
        weight+=information;
    }
    re/=weight;im/=weight;
    /* Also false for NaN: start again instead of applying nonsense. */
    if(!(re*re+im*im<MAX_IMAGE*MAX_IMAGE)) {
        memset(w->power,0,sizeof(w->power));memset(w->corr,0,sizeof(w->corr));w->frames=0.f;
        return;
    }
    b->re=re;b->im=im;
}

void iq_balance_freq_estimate(iq_balance_freq_t *b)
{
    iq_balance_freq_work_t *w=b->work;
    iq_balance_freq_complex_t *z=w->frame;
    for(unsigned i=0;i<N;i++) { z[i].re*=w->window[i];z[i].im*=w->window[i]; }
    fft(z,(int)N);
    const float keep=1.f-1.f/FORGET;
    for(unsigned d=CENTER_SKIP;d<N/2-EDGE_SKIP;d++) {
        const iq_balance_freq_complex_t p=z[N/2+d],m=z[N/2-d];
        float *pp=&w->power[N/2+d],*pm=&w->power[N/2-d];
        *pp=*pp*keep+p.re*p.re+p.im*p.im;
        *pm=*pm*keep+m.re*m.re+m.im*m.im;
        w->corr[d].re=w->corr[d].re*keep+p.re*m.re-p.im*m.im;
        w->corr[d].im=w->corr[d].im*keep+p.re*m.im+p.im*m.re;
    }
    w->frames=w->frames*keep+1.f;
    if(++w->since_solve>=SOLVE_FRAMES) { w->since_solve=0;solve(b); }
}

/* Copy one frame out of every FRAME_INTERVAL samples for the estimator. */
static void collect(iq_balance_freq_t *b,const int16_t *samples,size_t count)
{
    while(count) {
        size_t n;
        if(b->wait) {
            n=b->wait<count?b->wait:count;b->wait-=(uint32_t)n;
        } else {
            /* Still busy with the previous frame: skip, nothing is lost. */
            if(!b->fill && atomic_load(&b->busy)) { b->wait=N;continue; }
            n=N-b->fill<count?N-b->fill:count;
            iq_balance_freq_complex_t *out=&b->work->frame[b->fill];
            for(size_t i=0;i<n;i++) { out[i].im=samples[2*i];out[i].re=samples[2*i+1]; }
            b->fill+=(uint32_t)n;
            if(b->fill==N) {
                b->fill=0;b->wait=FRAME_INTERVAL-N;
#ifdef ESP_PLATFORM
                atomic_store(&b->busy,true);
                xTaskNotifyGive((TaskHandle_t)b->task);
#else
                iq_balance_freq_estimate(b);
#endif
            }
        }
        samples+=2*n;count-=n;
    }
}

void iq_balance_freq_process(iq_balance_freq_t *b,int16_t *samples,size_t count)
{
    if(!b->work || !count)return;
    collect(b,samples,count);
    /* Ramp to a new estimate over one block, without a step in the signal. */
    float re=b->last_re,im=b->last_im,to_re=b->re,to_im=b->im;
    const float step_re=(to_re-re)/(float)count,step_im=(to_im-im)/(float)count;
    float err_q=b->err_q,err_i=b->err_i;
    for(size_t n=0;n<count;n++) {
        float q=samples[2*n],i=samples[2*n+1];
        samples[2*n]=airspy_quantize_shaped(q-(im*i-re*q),&err_q);
        samples[2*n+1]=airspy_quantize_shaped(i-(re*i+im*q),&err_i);
        re+=step_re;im+=step_im;
    }
    b->last_re=to_re;b->last_im=to_im;b->err_q=err_q;b->err_i=err_i;
}

float iq_balance_freq_image_db(const iq_balance_freq_t *b)
{
    float re=b->re,im=b->im;
    return 10.f*log10f(re*re+im*im+1e-12f);
}

#ifdef ESP_PLATFORM
/* The FFT runs here, outside the USB callback. */
static void iq_balance_freq_task(void *arg)
{
    iq_balance_freq_t *b=arg;
    for(;;) {
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        iq_balance_freq_estimate(b);
        atomic_store(&b->busy,false);
    }
}

bool iq_balance_freq_start(iq_balance_freq_t *b,int priority)
{
    /* The work area may live in PSRAM: it only holds statistics, and solve()
     * rejects implausible results. Internal RAM is scarce. */
    iq_balance_freq_work_t *work=heap_caps_malloc_prefer(sizeof(*work),2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT,MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT);
    if(!work)return false;
    iq_balance_freq_init(b,work);
    TaskHandle_t task=NULL;
    if(xTaskCreatePinnedToCore(iq_balance_freq_task,"iqbal_freq",3072,b,priority,&task,1)!=pdPASS) {
        b->work=NULL;heap_caps_free(work);return false;
    }
    b->task=task;return true;
}
#endif
