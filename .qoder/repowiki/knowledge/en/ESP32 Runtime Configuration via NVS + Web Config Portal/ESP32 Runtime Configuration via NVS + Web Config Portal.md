---
kind: configuration_system
name: ESP32 Runtime Configuration via NVS + Web Config Portal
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

## Overview

The ESP32 firmware (Arduino framework, PlatformIO) manages its runtime configuration entirely on-device. There is no external config file, `.env`, YAML, or TOML. Instead, a small in-memory `AppConfig` struct is persisted to the ESP32's non-volatile storage (NVS) through the Arduino `Preferences` library, and edited at runtime through an embedded web-based "config portal" served from the device itself.

## Key files

- `src/app_config.h` — declares the `AppConfig` struct, compile-time length defaults (`CONFIG_MAX_SSID`, `CONFIG_MAX_PASSWORD`, `CONFIG_MAX_HOST`, `CONFIG_MAX_TOPIC`), MQTT defaults (`CONFIG_DEFAULT_MQTT_PORT = 1883`, `CONFIG_DEFAULT_TOPIC_BASE = "rsv/rfid"`), and the `ConfigStore` namespace (`load`, `save`, `clear`).
- `src/app_config.cpp` — implements validation (`isValid()`, `isValidHost()`, `isValidTopicBase()`), NVS persistence via `Preferences` under the namespace `"rfidcfg"` with keys `ssid`, `pass`, `mqttHost`, `mqttPort`, `mqttUser`, `mqttPass`, `topic`, plus migration of a legacy `url` key into the new MQTT fields.
- `src/config_portal.h` / `src/config_portal.cpp` — implement the captive-portal web UI: AP SSID `RSV-RFID-SETUP` (password `rsvrfid2024`, IP `192.168.4.1`), routes `/`, `/scan`, `/save`, `/test`, `/reset`, `/status`, and the `startConfigPortal` / `loopConfigPortal` / `stopConfigPortal` lifecycle.
- `platformio.ini` — build-time configuration for the ESP32 target; no `build_flags` are used to inject runtime config.

## Architecture

### In-memory model

`AppConfig` holds:

- WiFi: `ssid`, `wifiPassword`
- MQTT broker: `mqttHost`, `mqttPort`, `mqttUser`, `mqttPassword`
- Topic prefix: `topicBase` (used as `<prefix>/<device>/telemetry`)

All string fields are `String`; `mqttPort` is `uint16_t` with default `1883`. The struct exposes `bool isValid() const` which enforces length limits and field rules.

### Persistence layer - NVS

`ConfigStore::load(config)` opens the `"rfidcfg"` Preferences namespace read-only, reads each key with defaults, then performs a one-shot migration: if `mqttHost` is empty but the legacy `url` key exists, it parses out the host from `http://host[:port]/path...` and populates `mqttHost`, `mqttPort = 1883`, `topicBase = "rsv/rfid"`, then calls `save()` to rewrite the store. `ConfigStore::save(config)` validates first, writes all fields, removes the legacy `url` key, and returns false on failure. `ConfigStore::clear()` wipes the whole namespace.

### Validation rules (enforced by code)

- `ssid`: non-empty, <= 32 chars.
- `wifiPassword`: <= 64 chars.
- `mqttHost`: non-empty, <= 64 chars, no spaces/`/`:`\, no control chars < 0x20.
- `mqttPort`: non-zero (0 means "use default", which `isValid()` rejects).
- `mqttUser`: <= 64 chars.
- `mqttPassword`: <= 64 chars.
- `topicBase`: non-empty, <= 64 chars, must not start/end with `/`, must not contain `+`, `#`, space, `$`, or any char < 0x20.

### Config portal (runtime editing)

The portal runs in `WIFI_AP_STA` mode with a fixed softAP IP `192.168.4.1` and DNS wildcard redirect. It serves an HTML form that posts to `/save` and supports:

- `GET /` - render form pre-filled from current `AppConfig`.
- `GET /scan` - list nearby SSIDs with RSSI (JSON).
- `POST /save` - validate -> connect STA to the candidate SSID -> call `ConfigStore::save(candidate)` -> update in-memory config -> signal completion so the main loop can stop the portal.
- `POST /test` - attempt `WiFi.begin` + `PubSubClient.connect` to the broker and return `{ok, state, ip, message}`.
- `POST /reset` - call `ConfigStore::clear()` and reset the in-memory struct.
- `GET /status` - JSON status of the portal/AP/STA.

A `PORTAL_WIFI_TIMEOUT` of 15000 ms gates STA connection attempts; after a successful save the portal waits ~1200 ms before invoking the registered `onSaved` callback and shutting down.

### Build-time vs runtime separation

There is no mechanism to override these values at compile time - `platformio.ini` contains only platform/board/framework/lib settings and a post-script for IntelliSense. All runtime values come from NVS or the portal form; the only compile-time constants are the max lengths and MQTT defaults in `app_config.h`.

## Conventions and constraints observed

- **Single source of truth**: `AppConfig` is the only configuration object; both the portal and the rest of the firmware operate on it.
- **Persistence key contract**: NVS namespace `"rfidcfg"` and keys `ssid`, `pass`, `mqttHost`, `mqttPort`, `mqttUser`, `mqttPass`, `topic` are hard-coded in `app_config.cpp` and must stay in sync with `load()`/`save()`.
- **Validation gate**: every write path goes through `AppConfig::isValid()` before calling `preferences.putString`/`putUShort`; invalid configs are rejected rather than written.
- **Legacy migration invariant**: on load, if `mqttHost` is empty and `url` exists, the old HTTP URL is parsed and rewritten into the new fields once, then the `url` key is removed.
- **Portal credentials are compile-time constants** in `config_portal.h` (`SETUP_AP_SSID`, `SETUP_AP_PASSWORD`, `SETUP_AP_IP`) - they are not stored in NVS.
- **No environment variables, no config files**: the repository contains no `.env`, `.yaml`, `.toml`, or property files; configuration is exclusively NVS-backed on the ESP32.