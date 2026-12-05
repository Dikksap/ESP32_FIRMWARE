---
kind: error_handling
name: Error Handling in ESP32 Firmware and Node.js Dashboard
category: error_handling
scope:
    - '**'
source_files:
    - src/app_config.cpp
    - src/config_portal.cpp
    - server.js
---

## Overview

The repository is a small embedded + web project with two very different error-handling styles, one per side:

- **ESP32 firmware (C++)** — no exceptions, no custom error types. Failures are reported by returning `bool` / `int` status codes from functions and logging human-readable messages to the serial console via `Serial.println` / `Serial.printf`. There is no `try/catch`, no `throw`, no `panic/recover`, and no centralized error type.
- **Node.js dashboard (`server.js`)** — uses JavaScript's built-in `Error` objects with `try/catch` blocks around async operations (fetch, JSON parsing, SSE handling) and logs failures through `console.error`. There is no middleware layer, no custom error class hierarchy, and no HTTP error response wrapper.

## Key Files

- `src/app_config.cpp` — NVS configuration store; every failure path returns `false` after printing a `[CONFIG] Gagal ...` message.
- `src/config_portal.cpp` — WiFi/MQTT portal; errors are logged via `Serial.printf` / `Serial.println` with `[PORTAL]` tags; network state is tracked by booleans rather than thrown.
- `server.js` — single-file Express-style server that embeds an MQTT broker and serves the dashboard HTML/JS. Error handling lives inline inside request handlers and client-side `<script>` blocks.

## C++ Firmware Conventions

1. **Return-code style.** Functions such as `ConfigStore::save`, `ConfigStore::load`, and `ConfigStore::clear` return `bool` to signal success/failure. Callers check the return value and branch accordingly (e.g., `if (!preferences.begin(...)) { Serial.println(...); return false; }`).
2. **Serial logging for diagnostics.** Errors are not propagated up the call stack beyond the immediate caller; they are printed to the serial port with a consistent `[CONFIG]` or `[PORTAL]` prefix so a developer can read them on the serial monitor. Example: `[CONFIG] Gagal membuka NVS untuk menyimpan`, `[CONFIG] Gagal menyimpan konfigurasi MQTT`, `[CONFIG] Gagal membuka NVS`.
3. **No exception machinery.** The codebase does not use `throw`, `catch`, or any custom exception class. This is appropriate for ESP-IDF/Arduino on ESP32 where exceptions are generally disabled.
4. **Validation returns booleans.** `isValid()` on `AppConfig` and `isValidTopicBase()` return `bool`; callers short-circuit on `false` instead of raising.
5. **NVS helpers return `size_t` / `bool`.** `preferences.putString` / `putUShort` return written byte counts; `save()` checks `written == 0` to detect a write failure.

## Node.js Conventions

1. **Inline `try/catch` around async I/O.** Each asynchronous operation that can fail is wrapped individually:
   - `updateDashboard()` wraps `fetch("/api/data")` and throws `new Error("Gagal mengambil data")` when `response.ok` is false, caught by `catch (error)` which calls `console.error("Dashboard error:", error)`.
   - `renderDashboard(data)` is wrapped in `try/catch` so a malformed snapshot never crashes the page; it logs `"Dashboard render error:"`.
   - `connectEvents()` SSE handler parses each event with `JSON.parse(event.data)` inside `try/catch`, logging `"SSE parse error:"`.
   - Command/reset handlers similarly wrap their `try/catch` and log `"Command error:"` / `"Reset error:"`.
2. **EventSource `onerror` fallback.** When the SSE stream breaks, `source.onerror` triggers a synchronous `updateDashboard()` poll to keep the UI fresh.
3. **HTTP request error listener.** `req.on("error", ...)` reads `error.message` and prints `[HTTP] Gagal membaca body:`.
4. **No custom error classes or middleware.** All errors are plain `Error` instances; there is no global error handler, no `express-async-errors`-style wrapper, and no structured error envelope returned over HTTP.
5. **Errors are logged, not surfaced to clients.** The only place an error reaches the browser is the explicit `throw new Error("Gagal mengambil data")` inside the client-side script, which is caught locally and logged to the browser console rather than rendered into the page.

## Architecture & Design Decisions

- **Fail-fast, log-and-return.** Both sides prefer to fail fast at the point of failure, print/log a diagnostic line, and return a status value. There is no attempt to build a unified error propagation chain across the MQTT boundary between firmware and dashboard.
- **Side-specific tooling.** C++ relies on the serial console (the only reliable debug channel on an unconnected ESP32), while JS relies on `console.error` in the Node process and the browser console.
- **No cross-process error semantics.** Because the firmware and dashboard communicate over MQTT topics (`rsv/rfid`), errors do not cross the process boundary as typed values — the dashboard observes device state fields (e.g., `data.online`, `data.brokerConnected`) rather than receiving error payloads.

## Constraints Observed

- C++ code does not use exceptions or custom error types; all failures are communicated via return values and serial output.
- `server.js` does not define a shared error module or middleware; error handling is duplicated inline per handler.
- Client-side errors in `server.js` are caught locally and logged to the browser console; they are not mapped to HTTP status codes or user-facing messages beyond the `"Gagal mengambil data"` string.