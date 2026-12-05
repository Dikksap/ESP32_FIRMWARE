---
kind: error_handling
name: Error Handling in ESP32 Firmware and Node.js Dashboard
category: error_handling
scope:
    - '**'
source_files:
    - src/main.cpp
    - src/config_portal.cpp
    - server.js
---

## Overview

The repository is split into two independent error-handling domains: an ESP32 firmware (C++) that talks to an UHF RFID reader over a serial protocol, and a Node.js dashboard (`server.js`) that embeds an MQTT broker and serves a live HTML UI. There is no shared error type or framework; each side uses idiomatic patterns for its language.

## ESP32 Firmware (`src/main.cpp`, `src/config_portal.cpp`)

### Protocol-level sentinel errors

RFID command and parameter errors are represented as `uint8_t` constants rather than C++ exceptions:

- `RFID_CMD_ERROR = 0xFF` — response-type error frame from the reader.
- `RFID_ERROR_NO_TAG = 0x15` — parameter error meaning "no tag detected / CRC wrong".

These are consumed in `processFrame()` where the code branches on `type == RFID_TYPE_RESPONSE && command == RFID_CMD_ERROR`. When `errorCode == RFID_ERROR_NO_TAG`, it logs `[RFID] Tidak ada tag terdeteksi (0x15)` and calls `finishSingleScan()` if a single scan was pending; any other error code is logged via `Serial.printf("[RFID] Error reader: 0x%02X\n", errorCode)`. This is the primary way the firmware distinguishes expected "no tag" conditions from genuine hardware errors.

### JSON parsing errors

MQTT command payloads are parsed with ArduinoJson's `deserializeJson()`, which returns a `DeserializationError`. The handler checks `if (error)` and logs `[CMD] JSON error: %s` with `error.c_str()`, then returns without applying the command. No exception is thrown; the error is swallowed after logging.

### Frame validation verdicts

Frames go through `validateInventoryFrame()` returning a `FrameVerdict` enum value. Invalid frames increment `frameRejectedTotal` and log `[RFID] Frame ditolak: <verdictName(verdict)> (total N)`. Valid frames proceed to telemetry publishing. Rejected frames are not propagated upward — they are counted and discarded.

### Telemetry publish failures

`publishTelemetry()` returns `bool`. Callers check the return value and set `serverStatus = "PAYLOAD ERROR"` when publishing fails, so the failure surfaces in the dashboard snapshot rather than crashing the loop.

### Config portal errors

In `config_portal.cpp`, WiFi connection failures are reported by building a `String& errorMessage` (e.g. `"Gagal terhubung ke WiFi <ssid>. Periksa SSID dan password."`). The JS embedded in the portal uses `.catch(function(){...})` to show `Gagal memindai WiFi` and `Gagal menguji koneksi` on the client side.

### Notable absences

- No `try`/`catch` blocks anywhere in the C++ code.
- No custom exception classes or error-code enums beyond the RFID byte constants.
- No `panic`/`recover` equivalent; fatal conditions are handled by logging and continuing the main loop.

## Node.js Dashboard (`server.js`)

### try/catch + `console.error` pattern

Every asynchronous boundary wraps its body in `try { ... } catch (error) { console.error("..."); }`. Examples:

- `updateDashboard()` catches fetch/render failures with `console.error("Dashboard error:", error)`.
- `renderDashboard()` catches DOM manipulation failures with `console.error("Dashboard render error:", error)`.
- SSE `onmessage` handler catches `JSON.parse` failures with `console.error("SSE parse error:", error)`.
- Command and reset handlers log `Command error` / `Reset error`.
- HTTP request body reading logs `[HTTP] Gagal membaca body:`.
- JSON parsing in MQTT message handling logs `[MQTT] Payload JSON tidak valid:`.
- Broker connection errors log `[MQTT] Broker error:`.

Errors are never re-thrown to crash the process; they are logged and execution continues. This keeps the dashboard alive even when individual messages or renders fail.

### EventSource error handling

`source.onerror` is registered to fall back to polling via `updateDashboard()`, ensuring the UI stays fresh even if the SSE stream drops.

### Response.ok guard

`updateDashboard()` throws `new Error("Gagal mengambil data")` when `response.ok` is false, which is then caught and logged. This converts non-OK HTTP responses into a typed error object before logging.

### Notable absences

- No centralized error middleware or error class hierarchy.
- No `process.on('uncaughtException')` handler.
- No structured error objects with codes; errors are plain `Error` instances.

## Conventions Observed

1. **Firmware uses sentinel bytes, not exceptions.** RFID errors flow as `uint8_t` constants (`0xFF`, `0x15`) matched in `processFrame()`.
2. **Parsing errors are logged and ignored.** Both ArduinoJson `DeserializationError` and malformed MQTT payloads result in a `Serial.printf`/`console.error` line followed by early return.
3. **Failures degrade gracefully.** `publishTelemetry()` failures set `serverStatus = "PAYLOAD ERROR"`; SSE dropouts fall back to polling; invalid frames are counted but do not abort processing.
4. **Node.js wraps every async boundary in try/catch** and logs via `console.error` with a descriptive prefix (`Dashboard error:`, `SSE parse error:`, `[MQTT] ...`, `[HTTP] ...`).
5. **No global error propagation.** Errors stay local to the function that encountered them; there is no middleware layer or error channel between components.