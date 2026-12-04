---
kind: design
name: Use built-in Preferences and WebServer/DNSServer for config persistence and captive portal
source: session
category: adr
---

# Use built-in Preferences and WebServer/DNSServer for config persistence and captive portal

_Source: coding plans from commit period 4a4177f → 5b5afa7 — records intent at planning time; the implementation may lag or differ._

**Status:** accepted

## Context
Configuration must survive restarts and be editable over Wi-Fi without adding third-party libraries to the Arduino ESP32 build.

## Decision drivers
- no new lib_deps
- NVS survives erase and reboot
- captive portal UX (auto-open on phone)

## Considered options
- **ESP32 Preferences (NVS) with WebServer and DNSServer from core** — pros: already available in arduino-esp32 framework; no dependency bump; native NVS persistence; cons: URL validation limited to http/https prefix; no certificate verification by default
- **External EEPROM or SD card storage** _(rejected)_ — pros: larger capacity; cons: extra hardware, slower writes, more wiring
- **Third-party config library such as ESPAsyncWebServer with JSON config file** _(rejected)_ — pros: richer feature set; cons: new dependency, larger binary, potential compatibility issues

## Decision
Persist ssid, wifiPassword, serverUrl via Preferences under key namespace rfidcfg with length caps (SSID 32, password 64, URL 128) and validate that serverUrl starts with http:// or https://. Serve the form and /scan JSON through WebServer(80) with DNSServer forwarding all requests to 192.168.4.1.

## Consequences
No external dependency changes; platformio.ini stays untouched. URL scheme is accepted but not verified against a CA list (HTTPClient default). Input escaping is limited to quote and backslash for JSON echo; full sanitization is delegated to the server-side validation before saving.