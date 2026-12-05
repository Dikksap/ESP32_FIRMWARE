---
kind: logging_system
name: Ad-hoc Serial and console.log Logging (No Centralized Framework)
category: logging_system
scope:
    - '**'
source_files:
    - src/config_portal.cpp
    - src/app_config.cpp
    - server.js
---

## What system/approach is used

The repository has **no centralized logging framework**. Both the ESP32 firmware (C++) and the Node.js dashboard server log directly to their standard output streams:

- **ESP32 firmware**: uses `Serial.println(...)`, `Serial.printf(...)`, and one small helper `logRequest(...)` in `src/config_portal.cpp`.
- **Node.js server**: uses the built-in `console.log`, `console.warn`, and `console.error` from `server.js`.

There is no logger initialization, no log-level configuration, no structured log fields, and no sink abstraction — each call writes a human-readable string line to stdout/serial.

## Key files and packages

- `src/config_portal.cpp` — only C++ file with logging; defines `logRequest()` at line 32 and emits `[PORTAL] ...` / `[CONFIG] ...` prefixed lines via `Serial.printf` / `Serial.println`.
- `src/app_config.cpp` — emits `[CONFIG] ...` messages on NVS open/save/delete failures and success.
- `server.js` — emits `[HTTP] ...`, `[RFID DITERIMA]`, `[SINGLE] ...`, and startup banner lines via `console.log` / `console.error` / `console.warn`.

## Architecture and conventions

**ESP32 side (`config_portal.cpp`)**

- A single helper function `logRequest(const char* path)` (line 32) centralizes HTTP request logging for the captive portal by printing the method, path, and client IP as `[PORTAL] GET|POST <path> dari <IP>`.
- All other logs are inline `Serial.println` / `Serial.printf` calls scattered across `app_config.cpp` and `config_portal.cpp`. There is no global logger object or level flag.
- Log prefixes act as the only source identification: `[CONFIG]` for NVS-related events, `[PORTAL]` for WiFi/captive-portal activity.

**Node.js side (`server.js`)**

- No logger library is imported; all output goes through `console.log`, `console.warn`, `console.error`.
- Prefix tags are used ad hoc: `[HTTP]`, `[RFID DITERIMA]`, `[SINGLE]`, `SERVER ERROR:`.
- Startup banner prints service endpoints via `console.log("RSV RFID SERVER")` followed by port and endpoint descriptions.

## Conventions and constraints observed

- **Human-readable, unstructured text lines** are the only format — no JSON, no timestamps, no severity levels, no correlation IDs.
- **Prefix convention**: ESP32 logs use bracketed tags like `[CONFIG]`, `[PORTAL]`; Node.js logs use bracketed tags like `[HTTP]`, `[RFID DITERIMA]`, `[SINGLE]` plus plain `SERVER ERROR:`.
- **Level strategy does not exist**: there is no compile-time or runtime log level switch; every `Serial.*` / `console.*` call produces output unconditionally.
- **Sink is fixed**: ESP32 → UART serial; Node.js → process stdout. Nothing redirects or buffers these outputs.
- The only reusable logging primitive is the local `logRequest(path)` helper in `src/config_portal.cpp`; it is not exported or shared beyond that file.

Because there is no logging framework, no level management, and no structured field support, this category describes an ad-hoc pattern rather than an engineered system.