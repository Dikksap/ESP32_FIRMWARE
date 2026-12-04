---
kind: external_dependency
name: PlatformIO build toolchain for ESP32 Arduino firmware
slug: platformio-espressif32-arduino
category: external_dependency
category_hints:
    - framework_behavior
scope:
    - '**'
---

### PlatformIO
- Build system declared in `platformio.ini` under `[env:esp32dev]`: `platform = espressif32`, `board = esp32dev`, `framework = arduino`, `monitor_speed = 115200`, `upload_speed = 921600`.
- A post-build script `scripts/pio_fix_intellisense.py` is wired via `extra_scripts = post:scripts/pio_fix_intellisense.py` to expand ESP-IDF response-file flags into plain `-I` paths so VS Code IntelliSense can parse headers after `pio run -t compiledb`.
- Stable integration shape: `pio run` builds, `pio run -t upload` flashes, `pio device monitor -b 115200` reads serial, `pio run -t erase` wipes NVS before re-flashing when the portal must be forced.