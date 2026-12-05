---
kind: configuration_system
name: ESP32 NVS-backed AppConfig with Web Config Portal
category: configuration_system
scope:
    - '**'
source_files:
    - src/app_config.h
    - src/app_config.cpp
    - src/config_portal.h
    - src/config_portal.cpp
    - platformio.ini
---

## What system/approach is used

The firmware uses a custom, in-repo configuration subsystem rather than a third-party config library. It combines three mechanisms:

1. **Compile-time defaults** — `#define` constants in `src/app_config.h` (`CONFIG_MAX_SSID`, `CONFIG_MAX_PASSWORD`, `CONFIG_MAX_URL`) and `src/config_portal.h` (`SETUP_AP_SSID`, `SETUP_AP_PASSWORD`, `SETUP_AP_IP`).
2. **Persistent runtime storage** — the ESP32 `Preferences` (NVS) partition under namespace `"rfidcfg"` with keys `ssid`, `pass`, `url`, accessed through the `ConfigStore` namespace.
3. **Web-based provisioning portal** — an AP-mode captive portal (`config_portal.cpp`) that exposes `/`, `/scan`, `/save`, `/test`, `/reset`, `/status` on port 80 so a user can set SSID/password/server URL without serial access.

There are no `.env`, `.yaml`, `.toml`, or `application.properties` files; all application configuration lives in C++ source and the device's non-volatile storage.

## Key files and packages

- `src/app_config.h` / `src/app_config.cpp` — defines the `AppConfig` struct and the `ConfigStore` persistence layer over `Preferences`.
- `src/config_portal.h` / `src/config_portal.cpp` — implements the captive portal web server, route handlers, WiFi scanning, server connectivity probe, and AP lifecycle.
- `platformio.ini` — build-time framework/board selection and dependency declarations (`ArduinoJson`, `LiquidCrystal_I2C`).
- `scripts/pio_fix_intellisense.py` — post-script that expands ESP-IDF response-file flags for IntelliSense; not part of runtime config.

## Architecture and conventions

### Data model

`AppConfig` holds exactly three fields: `ssid`, `wifiPassword`, `serverUrl`. Validation is centralized in `AppConfig::isValid()`, which enforces:
- `ssid` must be non-empty and at most `CONFIG_MAX_SSID` (32).
- `wifiPassword` must be at most `CONFIG_MAX_PASSWORD` (64).
- `serverUrl` must be non-empty, at most `CONFIG_MAX_URL` (128), and start with `http://` or `https://` (checked by the local `isHttpUrl()` helper).

### Persistence layer (`ConfigStore`)

- A single static `Preferences preferences` object is opened per operation with `preferences.begin(PREF_NAMESPACE, read_only)` for load and `preferences.begin(PREF_NAMESPACE, false)` for save/clear.
- Keys are string literals in the anonymous namespace: `KEY_SSID = "ssid"`, `KEY_PASSWORD = "pass"`, `KEY_URL = "url"`.
- `load()` returns `false` if NVS open fails or if the loaded values fail `isValid()`.
- `save()` refuses to persist invalid configs and returns `false` when the final `putString(KEY_URL, ...)` writes 0 bytes.
- `clear()` calls `preferences.clear()` inside the same namespace.

### Provisioning portal

- The portal runs in `WIFI_AP_STA` mode with a fixed softAP IP `192.168.4.1/24` and SSID `RSV-RFID-SETUP` / password `rsvrfid2024`.
- A `DNSServer` resolves `*` to the AP IP, enabling captive-portal behavior.
- Routes are registered once via `registerRoutes()` guarded by a `routesRegistered` flag; the `WebServer` instance is named `portalServer` and listens on port 80.
- Form state (`formSsid`, `formPassword`, `formUrl`) is held in module-local globals and repopulated from the live `AppConfig` pointer via `resetFormFromConfig()` before each render.
- HTML is built as concatenated `String`s using `F(...)` macros for flash storage.
- User input is escaped with `htmlEscape()` for HTML and `jsonEscape()` for JSON responses.
- `handleSave()` validates the candidate, attempts `connectCandidate()` (which disconnects STA, calls `WiFi.begin(...)`, and polls `WiFi.status()` up to `PORTAL_WIFI_TIMEOUT` = 15000 ms), then persists via `ConfigStore::save()` and sets `portalSaveCompleted`.
- `loopConfigPortal()` drives `portalServer.handleClient()`, logs status every 5 s, and after a successful save delays ~1200 ms then invokes the caller-supplied `PortalCallback` (the callback is nulled out afterward).
- `stopConfigPortal()` tears down the server, DNS, and softAP.

### Build-time configuration

`platformio.ini` declares the target `[env:esp32dev]` with `platform = espressif32`, `board = esp32dev`, `framework = arduino`, plus `lib_deps` for `LiquidCrystal_I2C` and `ArduinoJson`. No `build_flags` or environment variables are used for runtime configuration.

## Conventions and constraints observed

- Configuration is never read from files or environment variables at runtime; it is either compile-time `#define` constants or NVS entries.
- All persistent configuration goes through the `ConfigStore` namespace; direct `Preferences` usage outside this file is not present in the scanned sources.
- `AppConfig::isValid()` is the single authority for field validation and is called both by `ConfigStore::load()` (return value gate) and by `handleSave()` / `handleTest()` before attempting network operations.
- The NVS namespace is hard-coded to `"rfidcfg"`; changing it requires editing `app_config.cpp`.
- The portal AP credentials and IP are hard-coded in `config_portal.h` and re-applied in `startConfigPortal()`; they are not configurable through the portal itself.
- The portal only accepts `http://` or `https://` URLs; any other scheme is rejected by `isHttpUrl()`.
- The portal does not require authentication — any client connected to the AP can reach `/save`, `/reset`, etc. There is no token or session check in the handlers.
- After saving, the firmware relies on the caller-supplied `onSaved` callback to exit the portal loop; the portal itself does not auto-restart the main application.
- Logging strings use the `[CONFIG]` and `[PORTAL]` prefixes consistently across `app_config.cpp` and `config_portal.cpp`.