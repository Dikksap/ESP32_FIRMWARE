---
kind: error_handling
name: Serial-Logged Error Handling with Boolean Return Codes and Status Strings
category: error_handling
scope:
    - '**'
source_files:
    - src/app_config.h
    - src/app_config.cpp
    - src/config_portal.cpp
    - src/main.cpp
---

# Error Handling in ESP32 RFID Tag Reader Firmware

## What System / Approach Is Used

The firmware does **not** define a custom error type, sentinel-error enum, or exception-based system. Instead it uses a lightweight, embedded-friendly pattern:

1. **`bool` return codes** — functions that can fail return `true` on success and `false` on failure (e.g. `AppConfig::isValid()`, `ConfigStore::load()`, `ConfigStore::save()`, `connectCandidate()`, `probeServer()`).
2. **`Serial.printf/println` diagnostics** — every failure path prints a human-readable message prefixed by a module tag (`[RFID]`, `[HTTP]`, `[WIFI]`, `[CONFIG]`, `[PARSER]`, `[PORTAL]`). There is no logging framework or log-level management.
3. **Mutable status strings** — global variables such as `serverStatus` and `lastHTTPCode` are updated to reflect the latest outcome so the LCD can display it.
4. **Early-return / guard clauses** — most functions validate inputs at the top and `return` immediately rather than nesting deep error branches.
5. **No `throw` / `try-catch` / `panic` / `recover`** — C++ exceptions are not used; the Arduino core on ESP32 has them disabled by default and the code never invokes them.
6. **Web-server HTTP status codes** — the captive portal returns standard HTTP codes (`200`, `302`, `503`) via `portalServer.send(...)` for client-facing errors.

## Key Files and Packages

| File | Role in error handling |
| --- | --- |
| `src/app_config.h` | Declares `AppConfig::isValid()` and `ConfigStore::{load,save,clear}` returning `bool`; defines `CONFIG_MAX_*` length limits used for validation. |
| `src/app_config.cpp` | Implements validation (`ssid` non-empty, lengths bounded, URL must start with `http://` or `https://`); NVS open/save failures print `[CONFIG] Gagal membuka NVS` / `Gagal menyimpan URL server`. |
| `src/config_portal.cpp` | Web-layer error handling: form validation, WiFi connect failure messages, `probeServer()` returning `(httpCode, message)`, `handleNotFound()` redirecting unknown routes with `302`, `handleSave()` returning `503` when portal is not ready. |
| `src/main.cpp` | Core runtime error paths: frame parsing (`parseRFIDBuffer`), CRC mismatch, buffer overflow reset, duplicate EPC filtering, HTTP POST result classification (`SEND SUCCESS` / `HTTP ERROR` / `SERVER ERROR` / `WIFI OFFLINE` / `NO SERVER URL`), WiFi reconnection loop. |

## Architecture and Conventions

### Validation-first design
Every input boundary validates before use:
- `AppConfig::isValid()` enforces SSID length ≤ `CONFIG_MAX_SSID`, password length ≤ `CONFIG_MAX_PASSWORD`, URL non-empty and ≤ `CONFIG_MAX_URL`, plus scheme check via `isHttpUrl()`.
- `ConfigStore::save()` refuses to write if `config.isValid()` is false.
- `handleSave()` rejects malformed form fields and re-renders the form with an error message instead of persisting.

### Boolean + out-parameter convention
Functions that need to communicate both a boolean result and a diagnostic string use an out-parameter:
- `connectCandidate(const AppConfig&, String& errorMessage)` — sets `errorMessage` on failure.
- `probeServer(const String&, int& httpCode, String& message)` — fills `httpCode` and `message`.
Callers then branch on the `bool` and surface the string to the user (LCD or HTML page).

### Serial-tagged diagnostics
All `Serial` output follows a consistent `[TAG] message` format, making it easy to grep logs per subsystem:
- `[RFID]` — frame too short, payload too short, invalid EPC length, duplicate EPC ignored, reader error payload.
- `[PARSER]` — frame too long, end byte wrong, CRC mismatch, buffer reset.
- `[HTTP]` — WiFi offline, no server URL, response code, `http.errorToString(httpCode)`.
- `[WIFI]` — config invalid, connection timeout, reconnect attempt.
- `[CONFIG]` — NVS open/save/clear results.
- `[PORTAL]` — request log, AP status, WiFi scan/test results.

### Status-string state machine
`serverStatus` is a global `String` cycled through values like `"WAITING"`, `"SENDING"`, `"SEND SUCCESS"`, `"HTTP ERROR"`, `"SERVER ERROR"`, `"WIFI OFFLINE"`, `"NO SERVER URL"`. It is read by `updateLCD()` (case 5) and `lastHTTPCode` (case 6) to present the last outcome on the 16x2 LCD.

### Frame-parsing error flow
`parseRFIDBuffer()` guards against:
- Buffer overflow → resets `bufferLength = 0` and prints `[PARSER] Buffer reset`.
- Missing `0xBB` header → drops one byte and continues.
- `expectedLength > BUFFER_SIZE` → prints `[PARSER] Frame terlalu panjang` and drops one byte.
- Incomplete frame → returns early until more bytes arrive.
- Wrong end byte `0x7E` → prints `[PARSER] End byte salah` and drops one byte.
- CRC mismatch → prints `[PARSER] CRC salah: hitung %02X, terima %02X` and drops one byte.
Only after all checks pass does it call `processFrame(frameBuffer, expectedLength)`.

### HTTP POST error classification
`sendRFIDToServer()` classifies outcomes into four mutually exclusive states:
- `WiFi.status() != WL_CONNECTED` → `serverStatus = "WIFI OFFLINE"`.
- `config.serverUrl.length() == 0` → `serverStatus = "NO SERVER URL"`.
- `httpCode >= 200 && httpCode < 300` → `serverStatus = "SEND SUCCESS"`.
- otherwise → `serverStatus = "HTTP ERROR"` (or `"SERVER ERROR"` when `httpCode <= 0`).
On failure it also calls `http.errorToString(httpCode)` and prints it.

### Web-layer error responses
- `handleRoot()` / `handleScan()` / `handleStatus()` → `200 text/html` or `application/json`.
- `handleSave()` → `503 text/plain "Portal belum siap"` when `portalConfig == nullptr`.
- `handleSave()` → `200 text/html` with `buildFormPage(message, true)` when validation fails or WiFi connect fails.
- `handleTest()` → `200 application/json {ok, httpCode, ip, message}`.
- `handleReset()` → `200 text/html` with success notice.
- `handleNotFound()` → `302 Location: http://<SETUP_AP_IP>/`.

### No centralized error propagation
There is no error object returned up the call stack beyond `bool`. Callers decide what to do: `main.cpp`'s `connectWiFi()` returns `false` and lets `loop()` keep retrying; `ConfigStore::load()` returns `false` and the caller falls back to config mode.

## Conventions and Constraints

- **Return `bool` for recoverable failures.** Functions that may fail (`isValid`, `load`, `save`, `connectCandidate`, `probeServer`, `connectWiFi`) return `bool`; callers branch on it. This is the de-facto contract across the codebase.
- **Log every failure path with a `[MODULE]` prefix.** Every `Serial` print from an error branch uses a consistent tag, which is the only structured trace mechanism available.
- **Prefer early `return` over nested error handling.** Guard clauses at function entry keep the happy path readable; e.g. `sendRFIDToServer`, `parseRFIDBuffer`, `handleSave`.
- **Use mutable global status strings for UI feedback.** `serverStatus` and `lastHTTPCode` are the single source of truth for the LCD; they are written by `sendRFIDToServer` and read by `updateLCD`.
- **Validate before acting.** `AppConfig::isValid()` is called before any NVS save or WiFi connect; `ConfigStore::save()` refuses invalid configs.
- **No exceptions, no panics.** The codebase contains no `throw`, `try`, `catch`, or `__builtin_unreachable` usage; error signaling is entirely via `bool` + `Serial` + status strings.
- **HTTP status codes are used only for the captive portal.** Outbound requests to the remote server use `HTTPClient` and classify results manually; there is no middleware layer between `HTTPClient` and the handler.
- **NVS failures are logged but not fatal.** `ConfigStore::load()` and `save()` print `[CONFIG] Gagal membuka NVS` / `Gagal menyimpan URL server` and return `false`; the caller falls back to config mode rather than crashing.
- **Parser resilience over aborts.** A bad frame causes the parser to drop one byte and continue scanning; it never halts the main loop.

## Summary

Error handling in this firmware is intentionally minimal and pragmatic for an embedded sketch: `bool` return codes carry success/failure, `Serial.printf` with `[TAG]` prefixes carries diagnostics, and a small set of global status strings (`serverStatus`, `lastHTTPCode`) bridges the gap to the LCD UI. The captive portal adds a thin HTTP-status-code layer for browser clients. There is no shared error type, no exception machinery, and no middleware — each subsystem owns its own validation and logging.