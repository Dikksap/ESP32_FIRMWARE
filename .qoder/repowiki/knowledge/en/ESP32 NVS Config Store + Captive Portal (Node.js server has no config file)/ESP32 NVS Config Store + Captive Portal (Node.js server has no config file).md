---
kind: configuration_system
name: ESP32 NVS Config Store + Captive Portal (Node.js server has no config file)
category: configuration_system
scope:
    - '**'
source_files:
    - src/app_config.h
    - src/app_config.cpp
    - src/config_portal.h
    - src/config_portal.cpp
    - platformio.ini
    - package.json
---

## What system/approach is used

The repository uses two independent configuration mechanisms — one for the ESP32 firmware and one for the Node.js dashboard.

- **ESP32 firmware**: a hand-rolled `AppConfig` struct persisted to the ESP-IDF `Preferences`/NVS partition under the namespace `rfidcfg`, with a captive WiFi AP + WebServer-based setup portal (`config_portal`) that validates, saves, and migrates configuration. No external config files (`.env`, `.yaml`, `.toml`) are read at runtime on the device.
- **Node.js dashboard** (`server.js`): no configuration file or environment variable loading logic exists in the repo; the broker address/port and MQTT topic prefix are effectively hard-coded into the firmware's default values and the portal form. The only project-level metadata is `package.json` (name, version, `main`, `scripts`, `dependencies`).

## Key files and packages

| File | Role |
|---|---|
| `src/app_config.h` | Declares `AppConfig` struct, length limits (`CONFIG_MAX_SSID`, `CONFIG_MAX_PASSWORD`, `CONFIG_MAX_HOST`, `CONFIG_MAX_TOPIC`), defaults (`CONFIG_DEFAULT_MQTT_PORT = 1883`, `CONFIG_DEFAULT_TOPIC_BASE = "rsv/rfid"`), and the `ConfigStore::load/save/clear` API. |
| `src/app_config.cpp` | Implements validation (`isValid`, `isValidHost`, `isValidTopicBase`), NVS persistence via `Preferences` under namespace `rfidcfg` with keys `ssid`, `pass`, `mqttHost`, `mqttPort`, `mqttUser`, `mqttPass`, `topic`, plus legacy `url` migration. |
| `src/config_portal.h` | Declares AP constants (`SETUP_AP_SSID = "RSV-RFID-SETUP"`, `SETUP_AP_PASSWORD = "rsvrfid2024"`, `SETUP_AP_IP = "192.168.4.1"`) and portal lifecycle functions. |
| `src/config_portal.cpp` | Captive portal: `WebServer` on port 80, `DNSServer` wildcard, routes `/`, `/scan`, `/save`, `/test`, `/reset`, `/status`; form parsing, WiFi STA connect probe, MQTT broker probe via `PubSubClient`, HTML/JSON rendering. |
| `platformio.ini` | Build-time config for the ESP32 target (`board = esp32dev`, `framework = arduino`, lib deps including `knolleary/PubSubClient`, `bblanchon/ArduinoJson`). Not runtime config. |
| `package.json` | Project metadata for the Node.js side; no config fields beyond `main`/`scripts`/`dependencies`. |
| `server.js` | Dashboard entry point; does not load any config file/env vars (verified by absence of `process.env` usage in the codebase). |

## Architecture and conventions

### Layering model

1. **Defaults layer** — compile-time `#define`s in `app_config.h` provide fallbacks (`CONFIG_DEFAULT_MQTT_PORT`, `CONFIG_DEFAULT_TOPIC_BASE`).
2. **Persistence layer** — `ConfigStore` namespace wraps `Preferences` (NVS) reads/writes. Keys are string literals defined as `const char*` constants (`KEY_SSID`, `KEY_PASSWORD`, `KEY_HOST`, `KEY_PORT`, `KEY_USER`, `KEY_MQTT_PASS`, `KEY_TOPIC`, `KEY_LEGACY_URL`).
3. **Validation layer** — `AppConfig::isValid()` enforces non-empty SSID, password ≤ 64, host valid, port ≠ 0, user/password lengths, and `isValidTopicBase()` which rejects leading/trailing `/`, `+`, `#`, space, `$`, and control characters (< 0x20).
4. **Migration layer** — on `load()`, if `mqttHost` is empty but legacy key `url` exists, `hostFromLegacyUrl()` strips `http(s)://` and path/port to extract the host, then re-saves the migrated config.
5. **Input layer** — `config_portal.cpp` parses HTTP form fields (`ssid`, `password`, `host`, `port`, `user`, `mqttpass`, `topic`), applies defaults (empty port → `CONFIG_DEFAULT_MQTT_PORT`, empty topic → `CONFIG_DEFAULT_TOPIC_BASE`), runs `isValid()`, optionally connects to WiFi and probes the MQTT broker before saving.

### Persistence details

- Namespace: `rfidcfg`.
- Read mode: `preferences.begin(PREF_NAMESPACE, true)` for load; write mode `false` for save/clear.
- Types: `putString` for text fields, `putUShort` for `mqttPort`.
- On save, the legacy `url` key is explicitly removed (`preferences.remove(KEY_LEGACY_URL)`).
- `clear()` calls `preferences.clear()` to wipe the whole namespace.

### Portal behavior

- AP SSID/password/IP are hard-coded constants in `config_portal.h`.
- Routes are registered once via a `routesRegistered` guard inside an anonymous namespace.
- After a successful `/save`, `portalSaveCompleted` triggers `stopConfigPortal()` after a 1200 ms delay so the success response can be delivered first.
- All HTML strings are built from `F(...)` macros to keep them in flash.
- User input is escaped via `htmlEscape` (for HTML) and `jsonEscape` (for JSON responses).

### Node.js side

- `package.json` declares dependencies `aedes` (embedded MQTT broker) and `mqtt` client.
- There is no `.env`, `config.json`, or environment-variable loading in `server.js`; the broker address and topic prefix are supplied by the firmware defaults and the captive portal form.

## Conventions and constraints

- **Length limits are enforced at both parse and persist time.** `CONFIG_MAX_SSID` (32), `CONFIG_MAX_PASSWORD` (64), `CONFIG_MAX_HOST` (64), `CONFIG_MAX_TOPIC` (64) are checked in `isValid()` and mirrored by `maxlength` attributes on the portal `<input>` elements.
- **Topic base must not contain MQTT wildcards or control chars.** `isValidTopicBase()` rejects `+`, `#`, space, `$`, and any byte < 0x20; this is a hard constraint enforced by the validator.
- **Host must not contain spaces, `/`, `:`, `\`, or control chars.** Enforced by `isValidHost()`.
- **Port must be 1–65535.** `parsePort()` returns 0 for invalid/empty values; `isValid()` treats port == 0 as invalid.
- **SSID is required; password is optional but bounded.** `isValid()` requires `ssid.length() > 0` and bounds `wifiPassword`.
- **Legacy HTTP URL migration is automatic and one-shot.** `load()` detects `KEY_LEGACY_URL`, extracts the host, sets `mqttPort = CONFIG_DEFAULT_MQTT_PORT` and `topicBase = CONFIG_DEFAULT_TOPIC_BASE`, then immediately calls `save()` to rewrite NVS with the new keys.
- **All config I/O goes through `ConfigStore` only.** Direct `Preferences` access outside the file is avoided; the public surface is `load(AppConfig&)`, `save(const AppConfig&)`, and `clear()`.
- **AP credentials are compile-time constants**, not stored in NVS — they live in `config_portal.h` (`SETUP_AP_SSID`, `SETUP_AP_PASSWORD`, `SETUP_AP_IP`).
- **Build toolchain config lives in `platformio.ini`** (target board, framework, `lib_deps`, `monitor_speed`, `upload_speed`, `extra_scripts`); it is not consumed at runtime by the application.
- **No environment variables or config files are read on either side.** This is a genuine constraint of the implementation: the firmware relies entirely on NVS + portal, and the Node.js server has no config-loading code.