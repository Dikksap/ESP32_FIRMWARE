---
kind: logging_system
name: Serial-Only Logging with Per-Sink Prefixes and Rate-Limiting
category: logging_system
scope:
    - '**'
source_files:
    - src/main.cpp
    - src/config_portal.cpp
    - src/app_config.cpp
    - server.js
    - platformio.ini
---

## What system/approach is used

The repository has no dedicated logging framework. Both the ESP32 firmware (C++) and the Node.js dashboard (JavaScript) log exclusively to their standard output streams:

- **ESP32 firmware**: all log output goes through `Serial.printf` / `Serial.println` from the Arduino core, routed to the serial console (USB/UART). There is no logger abstraction, no log-level enum, no structured-log library, and no sink selection.
- **Node.js dashboard**: all log output goes through the built-in `console.log`, `console.warn`, and `console.error` methods. No logging package (winston, pino, bunyan, etc.) is declared in `package.json`.

There is no cross-process log aggregation, no file sink, and no remote log forwarding anywhere in the repo.

## Key files and packages

- `src/main.cpp` — primary firmware entry point; contains the majority of `Serial.*` calls for MQTT lifecycle, RFID frame processing, heartbeat, command handling, and duplicate/idle rejection.
- `src/config_portal.cpp` — captive portal HTTP server; logs request routing via a local `logRequest()` helper that wraps `Serial.printf`.
- `src/app_config.cpp` — NVS config persistence; logs save/load/migrate errors and success via `Serial.println`.
- `server.js` — Node.js dashboard; uses `console.log`, `console.warn`, `console.error` throughout for MQTT bridge, HTTP, SSE, and render errors.
- `platformio.ini` — PlatformIO build config; no `[env]` section defines a custom `monitor_filters` or `upload_port` beyond defaults, so serial output is observed through PlatformIO's default monitor.
- `package.json` — declares only runtime dependencies; no logging dependency is listed.

## Architecture and conventions

**1. Log source = Serial (firmware) / stdout (dashboard).**
Every log statement in `src/*.cpp` is a direct call to `Serial.printf` or `Serial.println`. The `config_portal.cpp` module exposes one small helper, `logRequest(const char* path)` (line 32), which formats an HTTP method/path/IP line via `Serial.printf("[PORTAL] %s %s dari %s\n", ...)`. This is the only centralized formatting helper in the firmware.

**2. Message prefix convention.**
Firmware messages use a bracketed component tag at the start of every line, e.g. `[MQTT]`, `[CMD]`, `[DEBUG]`, `[RFID]`, `[HEARTBEAT]`, `[CONFIG]`, `[PORTAL]`. Dashboard messages use bracketed tags too, e.g. `[HTTP]`, `[MQTT]`, `[RFID DITERIMA]`, `[SINGLE]`. These prefixes are purely stylistic — there is no parser consuming them.

**3. No log levels.**
There is no `enum LogLevel`, no `#define LOG_LEVEL`, and no conditional compilation around log statements. All `Serial.*` calls execute unconditionally except where the code itself guards against high-frequency paths (see below).

**4. Rate-limiting as the de-facto severity control.**
Because there are no levels, the firmware suppresses high-volume noise by gating repeated `Serial` calls with `millis()` deltas stored in static or global counters:

- `lastOfflineLog` (main.cpp ~1071): gates "Broker belum terhubung" to once per 2000 ms.
- `lastNoTagLog` (main.cpp ~1476): gates "Tidak ada tag terdeteksi" to once per 1000 ms, additionally gated behind the runtime `rfidDebugFrames` flag toggled via `{"debug":true}` MQTT commands.
- `lastRejectLog` (main.cpp ~1544): gates rejected-frame diagnostics to once per 1000 ms.
- `lastIdleLog` + `idleCount` (main.cpp ~1625): aggregates ignored tags into a single per-second count.
- `lastDuplicateLog` + `duplicateCount` (main.cpp ~1647): aggregates duplicate EPCs into a single per-second count.
- `lastPortalLog` (config_portal.cpp ~26): used alongside a periodic status block (~871–875) that emits diagnostic lines every 5000 ms.

On the dashboard side, `server.js` mirrors this pattern with `duplicateLogCount` / `lastDuplicateLogAt` (lines 36–38, 822–834) to throttle duplicate-tag reporting to once per 5000 ms.

**5. Structured fields exist only on the wire, not in logs.**
The telemetry payload sent over MQTT is a structured JSON document (`JsonDocument`) with explicit keys: `device`, `deviceId`, `status`, `counter`, `rfid`, `rssi`, `pc`, `raw`, `event`, `scan`, `cmdSeq`, `uptime` (main.cpp ~1087–1103). These fields are serialized via `serializeJson` and published to `telemetryTopic`. They are NOT embedded into the `Serial.*` log lines, which remain free-form human-readable strings.

**6. Debug toggle.**
A runtime debug mode exists for RFID frame dumps: the `onMqttMessage` handler reads an optional `debug` boolean from incoming commands and sets `rfidDebugFrames`, which controls whether verbose frame-dump logs are emitted (main.cpp ~1383–1394). This is the closest thing to a dynamic log level in the firmware.

## Conventions and constraints

Observed conventions (descriptive):

- Every firmware log line begins with a `[COMPONENT]` tag followed by a message string.
- High-frequency events (no-tag, rejected frames, idle tags, duplicate EPCs, broker offline) are wrapped in a `millis() - lastXxx >= N` guard using a static or global timestamp variable, typically 1000–2000 ms.
- Diagnostic-only output (frame hex dumps, CRC comparisons) is gated behind the `rfidDebugFrames` flag settable via MQTT.
- Dashboard error paths consistently use `console.error` while informational paths use `console.log`; warnings use `console.warn`.

Enforced rules (grounded in code):

- **Firmware logs go to `Serial` only.** There is no alternative sink wired anywhere in `src/`; `Serial.printf`/`println` is the sole logging API used across `main.cpp`, `config_portal.cpp`, and `app_config.cpp`.
- **Dashboard logs go to `console.*` only.** `server.js` never imports or instantiates a logging library; all output is via the global `console` object.
- **Telemetry payloads must be valid JSON.** `publishTelemetry` checks `serializeJson` return value and falls back to a `"PAYLOAD ERROR"` status plus a `Serial` message when serialization fails (main.cpp ~1112–1118).
- **MQTT publish failures are logged and surfaced.** When `mqtt.publish` returns false, the function logs `[MQTT] Publish gagal (%u byte)` and sets `serverStatus = "PUBLISH FAILED"` (main.cpp ~1132–1142).
- **Rate-limits are enforced per-path.** Each throttled log site maintains its own timestamp variable and threshold constant; there is no shared rate limiter, so each path independently decides its own cadence.