# ESPAirspy web dashboard

The dashboard is a self-contained HTML document with inline CSS, JavaScript and
Canvas charts. ESP-IDF embeds `main/page.html` into the firmware at build time
and the device serves it at `/`. There is no frontend build, package install,
font download or runtime CDN use. The firmware API and its HTTP server remain
the data source.

## Views

| View | What it provides |
|---|---|
| Overview | Receiver center frequency, receiver and server state, active I/Q rate, firmware version, CPU, internal heap, PSRAM, flash and uptime |
| Streaming | Client, sample and send counters, measured network rate, estimated USB payload rate, system and network history, optional FFT counters |
| Receiver | Read-only USB completions, sample rates, RF and I/Q center, oscillator calibration, applied gain and clipping |
| System | Board profile, firmware and SDK versions, OTA slot, Ethernet link, memory and a sanitized diagnostic summary |
| Firmware | ESP OTA, Airspy file verification and receiver firmware update, receiver calibration backup, recovery and restart |
| Settings | DHCP or static IPv4, NTP servers, compiled DSP options, receiver gain index (0 = AGC, 1–9 = AGC off with 48–0 dB attenuation, explained per step), AGC threshold, LNA and settings reset |
| Changelog | Current firmware version and release notes |

The layout and colors follow the Zed-style One Dark / One Light tokens shared
with WSPRscope: a title bar, a tab bar for the views, a collapsible receiver
status panel on the left (Ctrl+B or the status-bar button; the choice is stored
locally, and on narrow screens it opens as an overlay) and a status bar with
UTC time, SpyServer state, uptime and firmware version. Fonts prefer IBM Plex
Sans and Mono when installed and otherwise fall back to system fonts; nothing
is downloaded.

The dashboard uses the browser's color preference on first load and stores a
manual choice locally. Charts use the same palette. Color signals accompany
explicit status text. Native controls support keyboard focus and show a
confirmation before disruptive actions. On local HTTP, the diagnostics copy
button selects the allowlisted text for manual copying if the clipboard API is
unavailable. It excludes network addresses, serial numbers and calibration
data.

## API and refresh

- `GET /api/status` supplies the live snapshot. The next status poll is
  scheduled five seconds after a successful round, or ten seconds after
  failure. Status, listener readiness and publishing state are distinct.
- `GET /api/history?range=...` and `GET /api/spectrum-stats` run only while
  Streaming is visible. The periodic history interval is at least 15 seconds.
  Choosing a new range requests it on demand. An unavailable history or absent
  spectrum endpoint leaves live status operational.
- Background status rounds stop when the tab is hidden. A timeout or failure
  marks the last values stale. The browser offers its clock once if a live
  snapshot has no valid clock, using the existing `POST /api/time` route.
- `GET /api/settings` loads editable values on demand. Existing settings,
  update, restart, calibration and reset routes keep their request formats.
- USB payload throughput is calculated from consecutive snapshots during
  streaming. It excludes USB protocol overhead. The ring watermark is the
  estimated peak since boot, and send time includes scheduling. For definitions,
  see [performance](performance.md).

## Development and verification

Run `node tests/web-ui-test.mjs` for a dependency-free test of navigation,
theme persistence, API recovery, diagnostics privacy, hidden-tab behavior and
settings validation. It uses controlled fixtures and makes no device requests.
Build the embedded image using [the normal firmware build](build.md).
The dashboard has no separate release asset.

| Size or load | 0.3.0 | 0.4.0 |
|---|---:|---:|
| Embedded HTML, CSS and JS | 45,424 B | 55,953 B |
| ESP32-P4 app image | 685,120 B | 695,808 B |
| Periodic status/history/spectrum requests per minute on Overview, nominal | 36 | Up to 12 |
| Runtime RAM, HTTP response time and live I/Q streaming impact | NOT MEASURED | NOT MEASURED |

The request estimate assumes fast replies and a foreground tab and excludes
user actions. The build and fixture logic were verified locally. On 2026-11-19,
the desktop dashboard loaded on a Unit PoE-P4 running 0.4.0 after ESP OTA.
Overview showed the Airspy connected and SpyServer listening with no active
client. Mobile and tablet behavior on the device and the effect on live I/Q
streaming remain unverified.

## Live diagnostics

The Diagnostics page shows a bounded, in-memory event history over a WebSocket.
It records connection and I/Q-overrun events by default. Enable debug logging
for retune duration and slow I/Q send details. Debug is off after each reboot,
and the history is lost on reboot. The clear button clears the browser view;
it does not erase the device history. The display can be paused and copied.

The WebSocket is opened only while the page is visible and requests a snapshot
once per second. Its activity and diagnostic formatting may affect timing;
compare streaming with Diagnostics closed as well. Like the existing dashboard,
the endpoint has no authentication and is intended for a trusted network.
Selected diagnostic events are also sent to the configured serial console by a
low-priority task. The queue is bounded; serial messages can be dropped if the
console is too slow. These are selected application events, not a mirror of
every serial log line.

## Restart history

The System page lists the last 24 restarts, newest first, and
`GET /api/restarts` returns them as JSON with the total number of boots. Each
entry describes the run before that boot: when it was last seen alive (a 5 s
heartbeat in RTC memory), how long it lasted, the reset cause reported by the
chip and the last step the firmware recorded. The list is kept in NVS. After a
power cycle the time, duration and step are unknown. `watchdog` means a hardware
watchdog reset the chip without a panic, so there is no core dump for it.

## Core dump

A panic writes a core dump to the `coredump` partition (1 MiB at the end of the
flash). The System page shows how much is stored, offers a download and can
clear it; the same is available without the browser. A dump holds the task
stacks and internal RAM (.bss, .data and the internal heap); PSRAM contents
such as the I/Q ring are left out, because they do not fit the partition. A
crash that cannot store its dump leaves the previous one in place, so check
the log lines inside a dump against the time of the crash:

- `GET /api/coredump` returns the ELF image (`404` when nothing is stored).
  The flash header is stripped, so the file opens directly in a tool.
- `POST /api/coredump` with `X-Coredump: erase` clears the partition.
- `POST /api/coredump` with `X-Coredump: test` aborts deliberately: a
  diagnostic for checking the whole path without waiting for a real fault.

Decode a dump against the matching application image:

```sh
riscv32-esp-elf-gdb -batch -ex "thread apply all bt" \
    build-p4/ESPAirspy.elf espairspy-coredump.elf
```

`idf.py coredump-info` reads the dump over the serial port instead, which needs
the esp-coredump package.

## Clock

The device sets its clock over NTP. Two servers can be entered under
Settings → Network; empty fields fall back to `ntppool1.time.nl` and
`ntppool2.time.nl`, and a server change applies without a restart. The client
starts when Ethernet has an address, so a static configuration needs a working
DNS server unless the servers are given as IP addresses.

The time zone is fixed to Central European Time, including daylight saving.
Diagnostic event timestamps switch from uptime (`[123.456]`) to local time
(`[2026-11-21 10:22:31.456]`) once the clock is set; the System page shows the
current clock state. The browser still offers its own clock through
`POST /api/time` while the device has none.
