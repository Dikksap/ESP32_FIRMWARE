---
kind: design
name: Introduce a two-mode state machine (config portal + scan) with NVS-backed AppConfig
source: session
category: adr
---

# Introduce a two-mode state machine (config portal + scan) with NVS-backed AppConfig

_Source: coding plans from commit period 4a4177f → 5b5afa7 — records intent at planning time; the implementation may lag or differ._

**Status:** accepted

## Context
The ESP32 firmware previously had hardcoded SSID/password/server URL and no way to reconfigure in the field. A boot-time check for missing or invalid config plus a runtime long-press trigger was needed so devices can be set up without serial access, while preserving all existing RFID/LCD/heartbeat behavior.

## Decision drivers
- field-reconfigurability without flashing
- zero new dependencies (use built-in Preferences/WebServer/DNSServer)
- keep existing scan-mode logic untouched
- avoid conflicting with GPIO0 strapping behavior

## Considered options
- **Two-mode state machine with AP captive portal and NVS store** — pros: no extra libraries; captive portal auto-opens on phones; credentials survive power cycles; existing scan mode reused unchanged; cons: adds two new modules and an enum/state branch in main; AP mode consumes more RAM and flash than STA-only
- **Serial-only configuration via AT-style commands** _(rejected)_ — pros: simplest code change; cons: requires physical serial access; unusable in deployed units
- **SPIFFS-hosted HTML config page** _(rejected)_ — pros: cleaner separation of UI from code; cons: requires provisioning SPIFFS images at build time; adds flash wear and a failure mode

## Decision
Add SystemMode { MODE_CONFIG, MODE_SCAN } in src/main.cpp, persist credentials through AppConfig stored under the rfidcfg Preferences namespace (ssid, pass, url), and run a captive portal on 192.168.4.1 when config is invalid or WiFi connect fails. Runtime entry is via a non-blocking 3-second long-press on BOOT (GPIO0).

## Consequences
Boot path now branches on ConfigStore::load() result; connectWiFi() accepts an AppConfig parameter instead of globals. Config portal owns its own loop (loopConfigPortal) and does not run RFID scan/heartbeat/POST, saving resources. Long-press must avoid holding during reset (serial download mode) — only checked at runtime. Reverting requires restoring the old global constants and removing the two new modules.