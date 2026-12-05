---
kind: logging_system
name: Logging System — Serial Console (ESP32) and Node.js console.log
category: logging_system
scope:
    - '**'
source_files:
    - src/main.cpp
    - src/app_config.cpp
    - src/config_portal.cpp
    - server.js
---

## What system/approach is used

The repository has no dedicated logging framework. Both the ESP32 firmware and the Node.js dashboard use their platform's built-in console output:

- **ESP32 firmware**: `Serial.print` / `Serial.println` / `Serial.printf` from `<Arduino.h>` to the UART serial port, consumed by a Serial Monitor.
- **Node.js dashboard**: `console.log`, `console.warn`, and `console.error` on standard output.

There is no logger abstraction, no log-level configuration, no structured JSON formatter, and no file/remote sink in either component.

## Key files and packages

- `src/main.cpp` — largest source of `Serial.*` calls; also contains the debug-frame dump path gated by `RFID_DEBUG_FRAMES`.
- `src/app_config.cpp` — NVS/config persistence messages via `Serial.println("[CONFIG] ...")`.
- `src/config_portal.cpp` — WiFi portal, MQTT broker connection, and HTTP server status messages via `Serial.printf` / `Serial.println("[PORTAL] ...")`.
- `server.js` — all Node.js diagnostics via `console.log` / `console.warn` / `console.error`.

## Architecture and conventions

### ESP32 side (`src/*.cpp`)

- Every module prefixes its messages with a bracketed tag so a human can distinguish sources when reading the raw Serial stream:
  - `[CONFIG]` for `app_config.cpp`.
  - `[PORTAL]` for `config_portal.cpp`.
  - Frame dumps in `main.cpp` print a fixed banner `========== RFID RAW FRAME ==========` followed by labeled key/value lines such as `RAW :`, `TYPE :`, `CMD :`, `PARAMETER LENGTH :`, `RSSI :`, `PC :`, `EPC LENGTH (PC) :`, `EPC LENGTH (FRAME) :`, `EPC :`, `TAG CRC RECEIVED :`, `TAG CRC CALCULATED :`, `FRAME CHECKSUM RECEIVED :`, `FRAME CHECKSUM CALCULATED:`, `VALIDATION :`, closed by `====================================`.
- The frame-dump path is compiled out at build time by the macro `#define RFID_DEBUG_FRAMES 1` (line ~157 of `main.cpp`) and additionally throttled at runtime by `RFID_DEBUG_DUMP_PER_SEC` (default 10 frames/sec) using a rolling window counter inside `dumpFrameReport()`.
- Parser statistics are printed periodically through `lastStatsLog` / `RFID_STATS_INTERVAL` rather than per-frame, to avoid flooding the Serial bus during multi-scan mode.
- There is no runtime log level switch exposed to the user; only the compile-time `RFID_DEBUG_FRAMES` macro controls whether the heavy hex dump is emitted.

### Node.js side (`server.js`)

- All diagnostics go straight to `console.log` / `console.warn` / `console.error`; there is no Winston, Pino, Bunyan, Morgan, or custom logger module imported anywhere in the file.
- Messages are tagged with bracketed categories that mirror the firmware convention, e.g. `[MQTT]`, `[HTTP]`, `[SINGLE]`, `[RFID DITERIMA]`.
- Error paths consistently use `console.error(...)` and include the thrown error object/message (e.g. `"Dashboard error:", error`, `"Payload JSON tidak valid:", error.message`).
- Warning paths use `console.warn(...)` for non-fatal conditions such as an unready MQTT bridge or a client-cancelled request.
- Normal operational events use `console.log(...)`.

## Conventions and constraints observed

- **No structured log format** — both sides emit plain text lines; fields are separated by spaces or colons in free-form strings rather than parsed JSON objects.
- **Tagged prefix convention** — every message starts with a `[MODULE]`-style tag (`[CONFIG]`, `[PORTAL]`, `[MQTT]`, `[HTTP]`, `[SINGLE]`, `[RFID DITERIMA]`) so logs can be grepped by component.
- **Level usage is informal** — `console.error` vs `console.warn` vs `console.log` is used descriptively in `server.js`; there is no central level enum or filter. On the ESP32 side there is no level concept at all beyond the single `RFID_DEBUG_FRAMES` compile flag.
- **Debug output is rate-limited on the device** — `dumpFrameReport()` enforces a maximum of `RFID_DEBUG_DUMP_PER_SEC` dumps per second to keep the main loop responsive under high-frequency MULTI inventory notifications.
- **No log rotation, file sink, or remote sink** — neither component writes logs to disk or forwards them over the network; the only sinks are the hardware UART (ESP32) and stdout (Node.js).
- **Language of messages** — log text is written in Indonesian (e.g. `Gagal membuka NVS`, `WiFi terhubung`, `Klien masuk`), which is a consistent stylistic choice across both components.