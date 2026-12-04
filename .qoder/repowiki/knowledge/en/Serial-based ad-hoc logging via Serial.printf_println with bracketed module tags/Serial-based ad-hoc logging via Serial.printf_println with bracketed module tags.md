---
kind: logging_system
name: Serial-based ad-hoc logging via Serial.printf/println with bracketed module tags
category: logging_system
scope:
    - '**'
source_files:
    - src/main.cpp
    - src/app_config.cpp
---

## What system/approach is used

The firmware has **no dedicated logging framework**. All diagnostics are produced directly through the Arduino `Serial` object (the ESP32 UART0 console, typically routed to the USB-serial debugger). There is no log level abstraction, no structured logger, no file sink, and no runtime log-level switch. Output is plain text written with `Serial.println(...)`, `Serial.print(...)`, and `Serial.printf(...)`.

## Key files and packages

- `src/main.cpp` — the dominant source of log output: RFID frame parsing (`processFrame`, `parseRFIDBuffer`), WiFi connection attempts (`connectWiFi`, `checkWiFi`), HTTP POST results (`sendRFIDToServer`), heartbeat (`sendHeartbeat`), duplicate EPC filtering (`isDuplicateEpc`), and raw byte dumping in `readRFID`).
- `src/app_config.cpp` — NVS load/save/clear operations emit `[CONFIG] ...` messages.
- `src/config_portal.*` — captive portal code (not inspected here) follows the same pattern.

No separate `log/` or `logging/` directory exists; there is no central logger initialization anywhere in the sketch.

## Architecture and conventions

### Bracketed module tags
Every diagnostic line begins with a short uppercase tag inside square brackets identifying the subsystem that emitted it:

- `[RFID]` — RFID reader frames, inventory results, duplicate detection, errors.
- `[HTTP]` — WiFi-not-connected / missing server URL, request payload, response codes, error strings.
- `[WIFI]` — connection state changes, IP addresses, reconnect attempts.
- `[PARSER]` — buffer overflow, end-byte mismatch, CRC mismatch, buffer reset.
- `[CONFIG]` — NVS open/save/delete outcomes.
- `[HEARTBEAT]` — periodic status push.

This convention is consistent across all three inspected files and is the only structural organization applied to log lines.

### Log levels are not modeled
There is no enum or macro for DEBUG/INFO/WARN/ERROR. Severity is conveyed purely by message content (e.g. `"Gagal membuka NVS"`, `"CRC salah"`, `"Belum berhasil terhubung"`) rather than by a level field. Every call site prints unconditionally at full verbosity.

### Structured fields are absent from logs
Log lines are free-form human-readable text, not JSON or key=value pairs. The only semi-structured data is the JSON body sent over HTTP to the remote server (inside `sendRFIDToServer`), which contains fields `device`, `status`, `counter`, `rfid`, `rssi`, `pc`, `raw` — but this is application payload, not a log record.

### Sinks
There is exactly one sink: the default `Serial` stream on the ESP32. It is initialized implicitly by the Arduino core (and explicitly via `HardwareSerial RFID(2)` for the RFID UART). No alternate sinks (SD card, flash, network, ring buffer) are configured.

### Verbosity control
The only built-in throttling is local and coarse:
- `readRFID()` prints every incoming byte as hex (`Serial.printf("%02X ", ...)`) and inserts a newline after 100 ms of inactivity to avoid flooding the console.
- `updateLCD()` / `updateConfigLCD()` gate LCD updates with `LCD_INTERVAL` (3000 ms).
- `checkWiFi()` gates reconnection checks with `WIFI_CHECK_INTERVAL` (5000 ms).
These are rate-limiting guards, not log-level filters.

## Conventions and constraints

- **Convention observed**: Prefix every diagnostic line with a `[MODULE]` tag so that grepping the serial console by subsystem is possible. This is enforced by the consistent usage of `Serial.println("[TAG] ...")` / `Serial.printf("[TAG] ...\n", ...)` across `main.cpp` and `app_config.cpp`.
- **Convention observed**: Use Indonesian language for user-facing diagnostic text (e.g. `"Gagal membuka NVS"`, `"Mengirim data"`, `"Belum berhasil terhubung"`), while keeping tags and protocol keywords in English.
- **Constraint observed**: No log-level configuration exists anywhere in the codebase; all calls to `Serial` execute unconditionally, so enabling/disabling debug output requires editing source or removing calls.
- **Constraint observed**: There is no centralized logger API to wrap `Serial`; each module calls `Serial` directly, so adding a new sink would require touching every call site.