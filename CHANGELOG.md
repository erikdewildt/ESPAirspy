# Changelog

All notable changes to ESPAirspy are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/)
and this project adheres to [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [0.10.0] - 2026-12-23

### Added
- The adaptive I/Q balancer is compiled in and can be switched on under
  Settings, Experiments. It is off by default: it has only been tested on
  simulated signals so far. `/api/status` reports the image level it corrects
  as `iq_image_db`, also shown with the frequency and gain.

### Changed
- The balancer has a new estimator. The previous port of the libairspyhf search
  averaged too briefly for the FFT rate used here: on simulated wideband noise
  it raised a -48 dB image to -39 dB on average. The new one averages the
  correlation between mirrored FFT bins over about 100 seconds and solves for
  the imbalance directly. In the host test the image drops from -48 dB to
  -56 dB or lower on noise and to -71 dB or lower with stations present.
- It needs about 12 KiB of PSRAM and a 3 KiB task stack, instead of about 40 KiB
  of internal RAM. The correction rounds with error feedback, like the DC
  blocker.

### Fixed
- Saving settings no longer resets a gain that the connected client chose, unless
  the receiver settings themselves were changed.

## [0.9.6] - 2026-12-23

### Added
- Restart history: the last 24 restarts are kept in NVS with the time and
  duration of the run that ended, the reset cause and the last recorded step.
  Shown on the System page and in `GET /api/restarts`; the diagnostics log
  starts with a line about the previous run. The in-memory log starts empty
  after a reset, and a hardware watchdog reset leaves no core dump, so such
  restarts left no trace.

### Changed
- The CPU runs at 360 MHz instead of 400 MHz. ESP-IDF marks 400 MHz on pre-v3
  silicon as experimental, for chips qualified by Espressif only, and warns of
  instability on others. This is a test of one suspected cause of the crashes
  and watchdog resets seen on 0.9.3 to 0.9.5; the cause is not proven.

## [0.9.5] - 2026-12-23

### Fixed
- Core dumps are stored again. 0.9.4 enabled `CONFIG_ESP_COREDUMP_CAPTURE_DRAM`
  to include internal RAM, but in ESP-IDF v5.5.4 that option also adds every
  used heap block in PSRAM. The I/Q ring with its guards is over 4 MiB, the
  `coredump` partition is 1 MiB, so the write was refused and the previous
  dump stayed in flash: a device that panicked on 0.9.4 still offered a dump
  from 0.9.3. `patches/esp-idf-coredump-internal-ram.patch`, applied by
  `build.sh`, limits the heap part of a dump to internal RAM and feeds the
  panic watchdog while the dump is written, because a dump of several hundred
  KiB is written in 32-byte flash writes and the panic watchdog allows 10 s.
  Task stacks in PSRAM are still included; other PSRAM contents, such as the
  I/Q ring, are not.

## [0.9.4] - 2026-12-04

### Added
- Guard bands around the I/Q ring in PSRAM: 4 KiB before it and 2 MiB after
  it, scanned every 5 s by the metrics task. `/api/status` reports
  `iq_ring_address`, `iq_ring_guard_hits` and `iq_ring_guard_offset`; the
  diagnostics log names the side, offset and size of each hit. Two crashes (a
  load fault in the USB client task) showed I/Q-like data in USB host objects
  in PSRAM about 64 KiB past the ring end, exactly 2 MiB above addresses inside
  the ring, which points at ring writes with PSRAM address bit 21 flipped.
  With the 2 MiB guard every such write lands in the guard instead of in live
  objects, and is counted.
- Core dumps now include internal RAM (.bss, .data and heap), so the stream
  buffer and USB host state can be read after a crash.

## [0.9.3] - 2026-12-02

### Added
- `/api/status` counts `input_stopped_samples` (samples the receiver delivered
  while the client stream was stopped), `input_gap_samples` (samples the
  receiver did not deliver while it retuned, against the ESP clock) and
  `iq_discarded_samples` (samples dropped from the ring at a retune or stream
  stop). A retune stops the stream
  for about 35 ms, so a client that changes band every 2-minute WSPR slot
  received about 300 ppm fewer samples than nominal without any counter
  showing it. Measured over 15 minutes with a retune every 2 minutes: per
  retune about 23 ms arrives while the stream is stopped, the HF+ sends
  nothing for about 9 ms and about 3 ms is discarded from the ring.
  `input_iq_samples + input_stopped_samples + input_gap_samples` came to
  −5 ppm of the nominal rate.

## [0.9.2] - 2026-12-02

### Fixed
- Remove the LO-leak line that stood in the middle of the spectrum with high
  attenuation (gain index 1: about 28 dB above the noise floor). The DC
  blocker rounded its output to int16, which left the fractional part of the
  DC (up to 0.5 LSB) in the stream; with only about 1 LSB of noise that showed
  as a line. The rounding now uses error feedback, so no DC residue is left.
  The line was not caused by the 0.9.1 front-end options: the same firmware
  without those requests showed the same level.
- Move the LO 5 kHz above the requested frequency, as libairspyhf does in
  zero-IF mode; the mixer shifts the signal back. Any leak and the DC-blocker
  notch now sit 5 kHz off the tuned frequency, and at 12 kS/s outside the
  passband.
- Widen the DC blocker from ~12 Hz to ~120 Hz so it also removes the slow
  drift of the LO leak. With the IF shift the notch no longer touches the
  tuned frequency.

## [0.9.1] - 2026-12-01

### Fixed
- Restore the receiver's factory VCTCXO trim and front-end options from its
  configuration record when the Airspy HF+ is opened, as libairspyhf does.
  Receiver firmware that does not support these requests keeps its defaults.

### Documentation
- Added `docs/reception-improvements.md`, a ranked list of firmware changes that
  may improve reception, with host and hardware checks for each.

## [0.9.0] - 2026-12-01

### Changed
- Restyled the web dashboard to match the Zed-style One Dark / One Light design
  shared with WSPRscope: title bar, tab bar with accent marker, collapsible
  receiver status panel (Ctrl+B) and a status bar with UTC clock.
- Receiver gain is shown and selected by index: 0 is AGC, 1–9 switch AGC off
  with 48–0 dB attenuation. Settings explains each index and when the AGC
  threshold applies.

### Added
- Publish a versioned GitHub Release automatically after the main-branch CI
  tests and firmware build succeed. Release assets include OTA and factory
  images with checksums and installation notes.

## [0.8.2] - 2026-11-21

### Fixed
- Stop resetting the live spectrum lane when a block is dropped. Drops are gaps
  in the display input, not retunes, and treating them as such made the worker
  reconfigure its filters on every drop and starve the lane.
- Restart the FFT accumulation after a gap instead of rebuilding the tuning.
- Yield once per eight processed blocks rather than once per block, which used
  to cap the lane below the USB block rate.

## [0.8.1] - 2026-11-21

### Changed
- A task-watchdog timeout now panics and writes a core dump instead of only
  logging a warning. A starved task therefore reboots, but leaves a backtrace.

## [0.8.0] - 2026-11-21

### Added
- Core dumps to a `coredump` flash partition after a panic, with
  `GET /api/coredump` to download the ELF, `POST /api/coredump` (`X-Coredump:
  erase`) to clear it, and a System page panel that shows the stored size.
  Requires the new partition table; an app-only OTA does not install it. The
  download is the bare ELF (the flash header is stripped), and a diagnostic
  `X-Coredump: test` request crashes on demand to check the path.

## [0.7.1] - 2026-11-21

### Added
- Record the last stream or tuning step in RTC memory, so a reset without a
  panic message still shows where it happened on the next boot.

## [0.7.0] - 2026-11-21

### Added
- Optional 8-bit I/Q streaming, selected in Settings. It halves the network
  traffic at the same sample rate and costs about 48 dB of dynamic range; the
  client asks for the format, so it takes effect on the next connection.

### Fixed
- Abandon a retune as soon as a newer one replaces it. Waiting for a frequency
  the writer no longer targets kept the I/Q stream stopped for up to three
  seconds per command while a client dragged the waterfall.

## [0.6.7] - 2026-11-21

### Fixed
- Space out retries of a refusing receiver (50 ms cooldown) so a failed tune
  cannot hammer the USB control pipe until it stops answering.

## [0.6.6] - 2026-11-21

### Fixed
- Retry a stalled control request after 2 ms instead of 20 ms. The receiver
  stalls the first attempts of a tune command, and the longer backoff turned
  every retune into a ~125 ms gap in the stream.

## [0.6.5] - 2026-11-21

### Fixed
- Read the application size from the image headers instead of verifying the
  whole image during startup.
- Let the spectrum worker yield when its queue is backed up, so it cannot starve
  the idle task on its core during a long run.
- Raise the task watchdog timeout to 20 s. The startup path still spends several
  seconds initialising the history partition, which exceeded the former 5 s and
  could end in a watchdog reset before a new OTA image was confirmed.
- Confirm a new OTA image 3 s after the receiver is ready instead of 10 s, to
  shorten the window in which a reset rolls the image back.

## [0.6.4] - 2026-11-21

### Fixed
- Retry receiver enumeration with a USB port power cycle instead of rebooting
  after a single transient control error at startup.

### Added
- Startup timing in the serial log, to identify steps that starve the idle task.

## [0.6.3] - 2026-11-21

### Fixed
- Never clear endpoint 0 after a stalled control request; the host controller
  does that itself, and clearing it corrupts the channel.

## [0.6.2] - 2026-11-21

### Fixed
- Retry a STALLed USB control request instead of failing the command.
- Retry a failed tune, gain, LNA or AGC command on the next loop pass instead of
  restarting the firmware; only a receiver that keeps refusing commands is
  power cycled.

### Added
- Record why the firmware restarted and show it on the System page.

## [0.6.1] - 2026-11-21

### Fixed
- Deepen the I/Q input ring from 512 KiB to 2 MiB so a brief client stall no longer
  overflows it and closes the stream.

### Changed
- Shorten the retune settle delay from 50 ms to 20 ms.

## [0.6.0] - 2026-11-21

### Added
- NTP clock client with two configurable servers in the network settings
  (default `ntppool1.time.nl` and `ntppool2.time.nl`), applied without a restart.
- Clock state on the System page; diagnostic timestamps use local time once the
  clock is synchronised.
- Last reset cause in the status API and on the System page.

## [0.5.1] - 2026-11-21

### Fixed
- Send diagnostic events to the serial console using a bounded, non-blocking queue.

## [0.5.0] - 2026-11-21

### Added
- Live diagnostic event log over WebSocket with optional tuning and transport detail.


### Documentation

- Archive outdated dashboard imagery and align the build, hardware and firmware
  update guides with 0.4.0. Label historical measurements with their test scope.

## [0.4.0] - 2026-11-19

### Added
- Responsive web dashboard with persistent light and dark themes, streaming
  counters and a sanitized diagnostic summary.

### Changed
- Poll live status independently from Streaming history, suspend background
  reads in hidden tabs and mark stale telemetry after a failed refresh.

## [0.3.0] - 2026-11-19

### Added
- I/Q transport counters for ring-buffer pressure, lost and transmitted samples,
  empty reads, send failures, and maximum frame send time in `/api/status`.

### Fixed
- Surface NVS write failures when saving settings.

## [0.2.1] - 2026-11-19

### Fixed
- Close the SpyServer connection when the I/Q buffer drops an input block, so
  the client receives a disconnect instead of treating a sample gap as
  continuous input. Clients can open a fresh stream with reset filter state.

## [0.2.0] - 2026-11-15

### Changed
- Renamed the Kconfig option `CONFIG_AIRSPY_EXPERIMENTAL_FFT_SERVER` to
  `CONFIG_AIRSPY_FFT_SERVER`; the on-device FFT spectrum stream is stable.
- The frequency-domain IQ balancer's FFT estimate now runs in a dedicated task
  instead of the USB callback, keeping the streaming path predictable
  (`iq_balance_freq_start_task`).
- Consolidated to a single committed configuration (`sdkconfig.p4`); the
  parallel `sdkconfig.defaults` was removed so they cannot drift.

### Investigated
- FFT/spectrum cost at the narrowest decimation stages. The reported
  `max_process_us` is wall-clock time and includes preemption by the USB task;
  the FFT itself is amortised (a few frames per second) while the per-block
  halfband decimation dominates, and that path is already `-O3` with mirrored
  ring buffers. A SIMD FFT (ESP-DSP) was re-assessed and is not warranted, so no
  new dependency was added.

### Added
- `CONTRIBUTING.md`, `SECURITY.md` and `.editorconfig`.
- A real dashboard screenshot in the `README.md`; documentation is generic
  (no session-specific IPs).

## [0.1.1] - 2026-11-15

### Fixed
- The IQ-balancer settings toggle now controls whichever corrector is compiled
  in (static or frequency-domain) and resets its filter state on toggle.

### Changed
- The web dashboard no longer loads Google Fonts; it uses system fonts, so it
  works fully offline on an isolated LAN.

### Added
- `POST /api/factory-reset` and a "Reset settings to defaults" button that clear
  the persisted settings and restart.
- The release CI container image (`espressif/idf:v5.5.4`) was validated.

## [0.1.0] - 2026-11-15

Initial open-source release.

### Added
- Airspy HF+ Discovery streaming to a network **SpyServer** (TCP 5555), one
  client, signed 16-bit I/Q at 768 / 384 / 192 / 96 / 48 / 24 / 12 kS/s.
- Six-stage 55-tap halfband decimation cascade with >79 dB alias rejection.
- Software complex mixer for sub-kHz tuning and frequency-delta correction.
- Factory oscillator calibration (ppb) read from the receiver and applied.
- Receiver gain model: AGC on/off, 0–48 dB HF attenuation, LNA (+6 dB) and
  AGC-threshold low/high, settable at runtime and persisted in NVS.
- Optional DC blocker and static / frequency-domain IQ-imbalance correctors.
- On-device FFT spectrum stream with independent I/Q and FFT tuning.
- Ethernet (DHCP or static IP), OTA firmware updates and Airspy receiver
  firmware updates through the web dashboard.
- Web dashboard with live telemetry, persisted 24-hour history, settings,
  firmware update and a Changelog page.
- 400 MHz operation on pre-v3 ESP32-P4 silicon via an ESP-IDF patch.
- GitHub Actions release workflow and easy flash scripts (`flash.sh`,
  `flash.bat`).

### Notes
- Single-client design; SDORxide 1.7.2 is the validated client.
- Tested on the M5Stack Unit PoE-P4 (U213) with an Airspy HF+ Discovery.
