# Reception improvement candidates

Research note, 2026-12-01, written against firmware 0.4.x (`main` at
`89a8efc`). Candidate 1 (factory VCTCXO trim and front-end options) shipped in
0.9.1 and candidate 3 (IF shift) in 0.9.2; re-check the others against 0.9.x before implementing them. Each candidate lists the files it touches, the expected
benefit, the cost on the ESP32-P4 and the USB callback, and how to measure it.
Upstream behaviour was checked against `libairspyhf/src/airspyhf.c` and
`airspyhf_commands.h` (airspy/airspyhf, `master`). `iqbalancer.c` was not
re-read for this note.

## Summary

The receiver gain path is already complete for the HF+ Discovery. Indices 1..9
map to `SET_ATT` 8..0, which gives 48..0 dB in 6 dB steps. Index 0 selects
`SET_AGC`. LNA and AGC threshold are also supported. These are the same "legacy"
HF+ requests that libairspyhf uses. The largest gaps compared with the official
library and SpyServer are elsewhere:

1. The factory front-end options and VCTCXO trim in the config block are not
   sent to the receiver.
2. Zero-IF images are not corrected by default.
3. The LO is not offset by the 5 kHz IF shift, so the DC/LO-leak spike and the
   DC-blocker notch sit at the stream centre.
4. The firmware does not check whether the receiver offers cleaner native low-IF
   sample rates.

The DSP chain is numerically sound. Its 79 dB halfband alias rejection and
repeated int16 requantisation are second-order effects.

## Ranked candidates

| # | Candidate | Benefit | Risk / cost | Verify |
|---|---|---|---|---|
| 1 | Apply factory `calibration_vctcxo` and `frontend_options` at open | Same analog setup as libairspyhf. Possibly correct oscillator trim and front-end mode | Very low: two control transfers at open, none in `bulk_cb` | Host test for parser; hardware: compare tone offset and noise floor before/after |
| 2 | Enable zero-IF IQ correction by default (`AIRSPY_IQ_BALANCE_FREQ`) after validation | Image rejection is ~30-40 dB today (uncorrected HF+ zero-IF). Upstream adaptive balancer typically reaches much higher; matches real SpyServer | Medium: per-sample correction is cheap. The FFT estimator task adds a few % on core 1. Needs hardware validation first | Host: `iq_balance_freq_test`; hardware: `hardware_balance_analysis.py`, `hardware_sensitivity_test.py` image levels |
| 3 | 5 kHz IF shift in zero-IF mode (LO = f + 5 kHz, as libairspyhf `DEFAULT_IF_SHIFT`) | Moves the LO-leak spike, its phase-noise skirt and the DC-blocker notch 5 kHz off-centre. At 12 kS/s it is removed entirely by decimation | Low: `tune()` arithmetic only, the existing mixer does the shift. FFT centre logic must use the requested frequency (it already does) | Host: `airspy_tuning_test`/`iq_vfo_test`; hardware: `hardware_tuning_test.py`, spectrum at centre |
| 4 | Probe and use native low-IF sample rates (`GET_SAMPLERATE_ARCHITECTURES`, 14) | If the Discovery reports low-IF rates (e.g. ≤384 kS/s), these have no centre DC spike and no zero-IF image. They also cut USB load 2-4× | Medium-high: changing the device rate needs a stream restart on decimation change and a new rate/stage mapping. Unknown until probed | Hardware first: log the rate list and architecture bytes. Then rate, transition and sensitivity tests |
| 5 | Keep the 768 kS/s path in float until final quantisation | Removes up to three intermediate int16 roundings (DC block, IQ balance, mixer). Also removes the mixer clipping case where \|I+jQ\| > 32767 | Medium: restructures `bulk_cb`. Net CPU probably lower (one pass instead of three). The ring would carry float or the mixer moves to the consumer | Host: new bit-accuracy tests; hardware: `mixer_clipped` counter, noise floor at deep decimation |
| 6 | Stronger halfband for the first 1-2 stages (79 → ~100 dB) | Fewer alias spurs from strong broadcast/QRM signals 0.3-0.5 Fs away at narrow output rates | Low: ~18 instead of 14 coefficient pairs, about +25% decimator MACs (~+6 M MAC/s at stage 6) on core 0 | Host: extend `iq_decimator_test` stopband check; hardware: two-tone/strong-station alias search |
| 7 | Digital-gain headroom at deep decimation | With client digital gain 0, each 2× decimation lowers noise by 3 dB in LSB terms. At 12-24 kS/s the noise floor can approach 1 LSB, where quantisation adds noise | Low: either document client behaviour or add a server-side floor such as 3 dB per stage. That would change the levels clients see | Hardware: noise-floor RMS in LSB per stage with digital gain 0 vs 3·stage |
| 8 | Read att steps (`GET_ATT_STEPS`, 19) and filter gain (`GET_FILTER_GAIN`, 15) | Correct UI labels if the firmware reports steps other than 6 dB. Gives a consistent level across rates | Very low: read-only at open | Hardware: log values |
| 9 | User ppb override in settings | Corrects an aged oscillator beyond the factory value | Low, but needs settings, NVS and web UI changes. `page.html` is being edited in parallel | Host: `settings_test`; hardware: known carrier (e.g. a time/frequency station) |
| 10 | Gain defaults and guidance | Better results without code. AGC with threshold low is a safe default. For weak-signal HF with a modest antenna, try index 9 (0 dB attenuation) with LNA on | None | `hardware_noisefloor_test.py` per band |

## Details

### 1. Factory front-end options and VCTCXO trim

The 16-byte calibration header read by `CONFIG_READ` (5) contains, in order:
`magic` (0xA5CA71B0), `calibration_ppb`, `calibration_vctcxo` and
`frontend_options`. When the magic matches, libairspyhf `open_init` sends
`SET_VCTCXO_CALIBRATION` (17, wValue = vctcxo) and `SET_FRONTEND_OPTIONS`
(18, wValue = flags & 0xffff, wIndex = flags >> 16). `main/airspy.c`
`open_receiver()` stores the block and uses only the ppb value.
`main/airspy_tuning.c` `airspy_parse_calibration()` already validates the
header.

**Implemented (not yet released or hardware-tested).**
`airspy_parse_frontend_config()` in `main/airspy_tuning.c` extracts both words
whenever the record magic is valid. `open_receiver()` sends requests 17 and 18
before the sample rate and gain are set. It logs `Factory VCTCXO trim N
(applied|not supported), front-end options 0x... (applied|not supported)`. A
failed request is logged and does not stop the open. Host coverage is in
`tests/airspy_tuning_test.c`.

Hardware check: boot with serial attached and confirm the log line and that the
receiver still streams. If either request shows "not supported", confirm that
the stall did not leave the control pipe broken. Later control transfers (rate,
gain, tune) must still succeed, otherwise the firmware restarts in a loop. Then
compare a known carrier's offset and the noise floor with the previous build.
If both factory words are zero, the change has no audible effect.

### 2. Zero-IF image correction

At 768 kS/s the HF+ runs zero-IF. libairspyhf runs `iq_balancer_process`
whenever `enable_dsp` is set and the rate is not low-IF (comment: "Zero IF
requires external IQ correction"). The official SpyServer therefore delivers
corrected I/Q, and SpyServer clients usually do not correct images themselves.
Since 0.10.0 `main/iq_balance_freq.c` is compiled in with its own estimator, but
switched off by default. The earlier port of the libairspyhf balancer averaged
too briefly at the FFT rate used here and could strengthen the image. The static
Gram-Schmidt balancer (`main/iq_balance.c`) is biased by asymmetric spectra and
should not become the default.

First hardware result (2026-12-23, HF+ Discovery, LO 7.075 MHz, gain index 3,
48 kS/s, SpyServer client connected): the estimate settled at -56.7 dB within
80 seconds. This receiver's own image is therefore already weak, and correcting
it only matters next to signals more than about 57 dB above the noise. Core 1
load rose from 37% to 53%, with no dropped blocks. The remaining image after
correction was not measured. Validate further as follows:

1. Run `tests/hardware_balance_analysis.py` and `tests/hardware_sensitivity_test.py`
   on a strong in-band station with the frequency balancer on and off. Record the
   image level relative to the carrier at several offsets.
2. If it is better at every offset and the counters show no new drops, make it
   the default in `default_iq()` in `main/settings.c`.

Cost: a few multiply-adds per sample in `bulk_cb`, plus an FFT task at priority
4. This needs the transport counters from `docs/performance.md` under FFT load.

### 3. IF shift

libairspyhf computes
`freq_khz = max(180, round((f·(1+ppb/1e9) + if_shift)/1000))` with
`if_shift = 5000` in zero-IF DSP mode. It also computes
`freq_shift = adjusted − freq_khz·1000 + freq_delta`. `tune()` in
`main/airspy.c` is identical except for the `+5000`. Adding the shift keeps the
mixer correction exact, because the mixer already applies `adjusted - lo_hz +
frequency_delta`. The client then sees the DC spike at +5 kHz instead of
0 ±500 Hz. At 12 kS/s (usable about ±4.8 kHz) the spike falls into the
decimator stopband and disappears. At wider rates it moves off the frequency
the client tuned. The DC blocker keeps working, because it runs before the mixer
at the true LO.

Caveat: the 180 kHz LO floor and the `lo_hz` cache work unchanged. Clients that
assume the spike is at the centre lose nothing.

**Shipped in 0.9.2**, together with a wider DC blocker (pole 0.999, ~120 Hz
instead of ~12 Hz). Hardware measurement at 24.9165 MHz, 48 kS/s, gain index 1
(48 dB attenuation): with LO = f the leak stood about 28 dB above the noise
floor in 2.9 Hz bins, a few hertz around the LO; the narrow DC blocker removed
only the exact DC bin. The same firmware without the 0.9.1 front-end requests
showed the same level, so candidate 1 did not cause it. At gain index 9 the
leak is below the noise floor. The IF shift moved the line to +5 kHz, but the
wider notch did not lower it: the residue came from the DC blocker rounding
its output to int16 (the fractional DC, up to 0.5 LSB, stays when the noise is
about 1 LSB). 0.9.2 rounds with first-order error feedback, which removes it
(`tests/dc_block_test.c`, case 4).

### 4. Native low-IF rates

libairspyhf reads one architecture byte per rate. A nonzero byte means low-IF:
no IF shift, no IQ balancer and a lower LO floor of 84 kHz. The firmware
currently forces 768000 and never asks. A cheap first step is to log the rate
list and the architecture bytes at open, so the result is known. If low-IF rates
exist, map SpyServer stages to device rate plus remaining software stages. For
example, stage 1 → native 384 k, stage 2 → native 192 k, deeper stages → 192 k
plus halfbands. This removes the zero-IF artefacts for most real listening rates.
It is the largest potential gain, but also the largest change: the rate must be
switched with `SET_SAMPLERATE` while the stream is stopped, and the FFT path
assumes 768 k.

### 5. Requantisation in `bulk_cb`

The order today is near-rail count → DC block (int16 out) → IQ balance (int16
out) → mixer (int16 out, can clip at √2 × full scale) → ring → decimator (float)
→ int16. Each rounding adds 1/12 LSB² of noise. That is negligible while the
768 kS/s noise floor is many LSB. It becomes significant after 64× decimation
with digital gain 0 (see 7). A fused float pass would round once.
`iq_decimator_process_mixed()` already shows the pattern.

### 6. Halfband stopband

`main/iq_decimator.c` uses a 55-tap Kaiser halfband: passband 0..0.2 Fs with
<0.002 dB ripple, stopband from 0.3 Fs at >79 dB. Six cascaded stages add no
ripple of significance. Usable bandwidth is 80% of the output rate, which is
normal for halfband cascades. A −10 dBFS signal in an alias band leaves a spur
near −89 dBFS. That is visible in a 12 kHz window when the noise floor is lower.
Only the early stages see strong out-of-band signals, so the longer filter can
be limited to stages 1-2.

### 7. Digital gain and quantisation

`SET_IQ_DIGITAL_GAIN` (103) is honoured (0..60 dB) and applied once before final
rounding. SDR++ is believed to send about 3.01 dB × decimation stage for the
Airspy HF device type. This must be confirmed against the client version in use.
That keeps the noise level in LSB constant. Clients that send 0 lose low-level
resolution at 12-48 kS/s. First measure the noise RMS in LSB per stage. Change
behaviour only if it drops below about 2 LSB.

### Transport

A lost USB block ends the stream by design (README). It does not degrade the
audio silently, so it is not a reception-quality issue. The 512 KiB PSRAM ring
holds about 171 ms. The last sustained measurement (earlier build, SDROxide at
96 kS/s with FFT) showed CPU load near 81% / 24%. Any work added to `bulk_cb`
(candidates 2 and 5) must be re-measured with `tests/hardware_rates_test.py`
under FFT load before enabling.

## What can be verified where

| Candidate | Host (`./tests/run-host-tests.sh`) | Hardware (`tests/hardware_*.py`) |
|---|---|---|
| 1 front-end options | config parser | tone offset, noise floor (`hardware_tuning_test.py`, `hardware_noisefloor_test.py`) |
| 2 IQ balance default | estimator convergence on synthetic imbalance (`iq_balance_freq_test`) | image level (`hardware_balance_analysis.py`, `hardware_sensitivity_test.py`), drops (`hardware_rates_test.py`) |
| 3 IF shift | LO/shift arithmetic (`airspy_tuning_test`), VFO (`iq_vfo_test`) | centre spike position, tuning accuracy (`hardware_tuning_test.py`) |
| 4 low-IF rates | stage mapping logic | everything: probe first, then rates/transitions/sensitivity |
| 5 float path | bit-accuracy vs reference, clipping | `mixer_clipped`, noise floor at stage 6 |
| 6 halfband | stopband/passband (`iq_decimator_test`) | alias spurs near strong stations |
| 7 digital gain | scaling (`spy_server_fft_test`) | noise RMS per stage |
| 8 att/filter gain | none | log values |
| 9 ppb override | `settings_test` | known reference carrier |

Use fixed gain (not AGC), a stable reference signal and repeated measurements
for A/B tests. HF propagation is not a valid reference (see `docs/performance.md`).

## Suggested order

1 and 8 are cheap: they only read or forward what the receiver already provides.
Next, run the probe in 4 (log rate architectures) and the IQ balancer A/B in 2.
Then do 3. Decide on 4 and 5 based on the probe and the CPU numbers. 6, 7 and 9
are refinements.
