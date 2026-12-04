---
kind: configuration_system
name: NVS-backed AppConfig with Captive-Portal Configuration on ESP32
category: configuration_system
scope:
    - '**'
source_files:
    - src/app_config.h
    - src/app_config.cpp
    - src/config_portal.h
    - src/config_portal.cpp
    - src/main.cpp
    - platformio.ini
---

## What system/approach is used

The firmware uses a minimal, hand-rolled configuration system built on the Arduino `Preferences` library (ESP-IDF NVS) for non-volatile storage, plus an in-flight captive portal (`WebServer` + `DNSServer`) for first-run and reconfiguration. There are no YAML/TOML/env files; all runtime configuration lives in one C++ struct persisted under a single NVS namespace.

## Key files and packages

- `src/app_config.h` — declares the `AppConfig` struct (`ssid`, `wifiPassword`, `serverUrl`) and the `ConfigStore` namespace (`load`, `save`, `clear`). Also defines compile-time length limits: `CONFIG_MAX_SSID=32`, `CONFIG_MAX_PASSWORD=64`, `CONFIG_MAX_URL=128`.
- `src/app_config.cpp` — implements validation (`AppConfig::isValid()`) and NVS persistence via `Preferences`. Uses namespace `rfidcfg` and keys `ssid`, `pass`, `url`. Validation enforces non-empty SSID/URL within max lengths and requires the URL to start with `http://` or `https://`.
- `src/config_portal.h` / `src/config_portal.cpp` — captive portal implementation. AP SSID/password/IP are hard-coded as macros: `SETUP_AP_SSID="RSV-RFID-SETUP"`, `SETUP_AP_PASSWORD="rsvrfid2024"`, `SETUP_AP_IP="192.168.4.1"`. Exposes `startConfigPortal(AppConfig&, PortalCallback)`, `loopConfigPortal()`, `stopConfigPortal()`, `isConfigPortalActive()`.
- `src/main.cpp` — owns the global `AppConfig config`, boots into `MODE_CONFIG`, calls `ConfigStore::load(&config)` at startup, falls back to `startConfigPortal(...)` when invalid, and transitions to `MODE_SCAN` after a successful save.
- `platformio.ini` — build-level configuration only (board, framework, lib_deps); no application config flags.

## Architecture and conventions

**Single source of truth.** `AppConfig` is the only configuration object. It is declared as a global in `main.cpp` and passed by reference into `startConfigPortal`, which stores a pointer so the web form can pre-fill fields from the current values.

**Validation before persistence.** Every write path funnels through `AppConfig::isValid()`:
- `load()` returns `false` if any field fails validation (empty SSID/URL, over-length, missing scheme).
- `save()` refuses to write if `isValid()` is false.
- The `/save` handler in the portal constructs a candidate `AppConfig`, validates it, then attempts WiFi connection before calling `ConfigStore::save`.

**NVS layout.** All three fields live in one NVS key-value store:
- Namespace: `rfidcfg`
- Keys: `ssid`, `pass`, `url`
- Read mode: `preferences.begin(PREF_NAMESPACE, true)` (read-only open for load)
- Write mode: `preferences.begin(PREF_NAMESPACE, false)` (read-write open for save/clear)

**Captive portal lifecycle.**
- `startConfigPortal()` sets `WiFi.mode(WIFI_AP_STA)`, disables sleep, configures softAP to `192.168.4.1`, starts DNS wildcard, registers routes once (`routesRegistered` guard), and begins the server.
- Routes: `GET /` (form), `GET /scan` (JSON list of nearby SSIDs), `POST /save`, `POST /test` (probe server connectivity), `POST /reset`, `GET /status`, plus a 302 redirect to `http://192.168.4.1/` for unknown paths.
- `loopConfigPortal()` drives `portalServer.handleClient()`, logs status every 5s, and after a successful save waits ~1.2s then invokes the `onSaved` callback (which stops the portal and enters scan mode).
- `stopConfigPortal()` tears down server, DNS, and softAP.

**Boot flow.** `main.cpp` loads config from NVS; if invalid, it enters `MODE_CONFIG` and starts the portal. On success it connects to WiFi using `connectWiFi(cfg)` and switches to `MODE_SCAN`. A long press on `BUTTON_PIN` (GPIO 0, held ≥ 3000 ms) re-enters setup mode.

**Runtime usage.** During scan mode, `sendRFIDToServer()` reads `config.serverUrl` and POSTs JSON to it; if the URL is empty it logs `[HTTP] URL server belum diatur` and skips transmission.

## Conventions and constraints

- **Field names and sizes are fixed at compile time.** `ssid` ≤ 32, `wifiPassword` ≤ 64, `serverUrl` ≤ 128. These limits are enforced in `AppConfig::isValid()` and mirrored in the HTML form `maxlength` attributes.
- **URL scheme is mandatory.** `isHttpUrl()` rejects anything not prefixed with `http://` or `https://`; the portal error message explicitly states "SSID wajib diisi dan URL server harus diawali http:// atau https://".
- **NVS namespace and keys are constants in `app_config.cpp`.** New fields must be added to both `AppConfig` and the `PREF_NAMESPACE`/key constants, plus `load`, `save`, and `clear`.
- **Portal credentials are hard-coded.** `SETUP_AP_SSID`, `SETUP_AP_PASSWORD`, `SETUP_AP_IP` are `#define`s in `config_portal.h` and also referenced from `main.cpp`'s LCD setup screen.
- **Configuration is never read directly from environment variables or files.** The only inputs are NVS (persistent) and HTTP form submissions (transient). There is no `.env`, `.yaml`, or `.toml` support.
- **Clearing config wipes the whole namespace.** `ConfigStore::clear()` calls `preferences.clear()` on `rfidcfg`, removing all three keys at once — there is no per-key delete API used.