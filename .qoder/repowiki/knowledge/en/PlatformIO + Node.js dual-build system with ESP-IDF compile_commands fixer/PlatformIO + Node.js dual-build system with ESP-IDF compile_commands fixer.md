---
kind: build_system
name: PlatformIO + Node.js dual-build system with ESP-IDF compile_commands fixer
category: build_system
scope:
    - '**'
source_files:
    - platformio.ini
    - scripts/pio_fix_intellisense.py
    - scripts/fix_compile_commands.py
    - compile_commands.json
    - package.json
    - package-lock.json
---

## Build System Overview

The repository is a dual-component project built by two independent toolchains:

- **ESP32 firmware** — built with **PlatformIO** (`platformio.ini`, `src/main.cpp`, `src/app_config.*`, `src/config_portal.*`).
- **Node.js dashboard server** — built/started via npm (`package.json`, `server.js`).

There is no top-level Makefile, Dockerfile, or CI pipeline in the repository; the build surface is limited to these two toolchain configs plus two Python helper scripts under `scripts/`.

## Key Files

- `platformio.ini` — PlatformIO environment definition for the ESP32 target.
- `scripts/pio_fix_intellisense.py` — SCons post-script invoked by PlatformIO.
- `scripts/fix_compile_commands.py` — Standalone Python script that rewrites `compile_commands.json` for VS Code IntelliSense.
- `compile_commands.json` — Generated (and rewritten) compilation database at repo root.
- `package.json` — npm manifest declaring `aedes` and `mqtt` dependencies and a `start` script that runs `node server.js`.
- `package-lock.json` — Locked dependency tree for reproducible installs.

## Architecture & Conventions

### ESP32 Firmware (PlatformIO)

`platformio.ini` defines a single environment `[env:esp32dev]`:

- `platform = espressif32`, `board = esp32dev`, `framework = arduino`.
- Serial settings: `monitor_speed = 115200`, `upload_speed = 921600`.
- Library dependencies resolved from the PlatformIO registry: `marcoschwartz/LiquidCrystal_I2C@^1.1.4`, `bblanchon/ArduinoJson@^7.0.4`, `knolleary/PubSubClient@^2.8`.
- A post-build hook is registered via `extra_scripts = post:scripts/pio_fix_intellisense.py`.

The firmware source lives flat under `src/` (`main.cpp`, `app_config.cpp/.h`, `config_portal.cpp/.h`) — no subdirectory per component.

### Compile Commands Fixer Pipeline

Because PlatformIO 6.2 / ESP-IDF 5.5 emits GCC response files (`@flags/includes`) and `-iprefix`/`-iwithprefixbefore` options that the VS Code C/C++ extension cannot parse, the build hooks a two-step conversion:

1. `pio_fix_intellisense.py` is imported as an SCons action. It wraps the `CompilationDatabase` builder so that after `pio run -t compiledb` writes `compile_commands.json`, it invokes `scripts/fix_compile_commands.py`.
2. `fix_compile_commands.py` reads `compile_commands.json` and:
   - expands `@file` response-file arguments into inline tokens,
   - converts `-iprefix` / `-iwithprefixbefore` / `-iwithprefix` into plain `-I` entries,
   - absolutizes relative `-I` / `-isystem` paths,
   - prunes include directories that do not exist on disk (e.g. `include/esp_system/port/soc`, `include/espressif__esp_matter/.../bluedroid`),
   - rewrites each entry to use an `arguments` array instead of a `command` string.

The script defaults to rewriting `compile_commands.json` in the repo root but can be pointed at another path via CLI argument. It is also documented as runnable manually:

```
python3 scripts/fix_compile_commands.py [path/to/compile_commands.json]
```

Additionally, when the IDE-data targets `idedata` or `__idedata` are requested, `pio_fix_intellisense.py` prunes non-existent `CPPPATH` entries before PlatformIO generates `.vscode/c_cpp_properties.json`, keeping the IntelliSense config clean without affecting normal builds (to avoid invalidating SCons signatures).

### Node.js Dashboard

`package.json` declares:

- `name: rsv-rfid-server`, `version: 1.0.0`, `private: true`.
- `main: server.js`.
- A single npm script: `npm start` → `node server.js`.
- Runtime dependencies: `aedes ^1.2.0` (embedded MQTT broker) and `mqtt ^5.17.0`.

No build step is defined beyond `start`; there is no transpilation, bundling, or test script. Dependency resolution uses `package-lock.json`.

## Conventions & Constraints Observed

- The ESP32 target is pinned to the `esp32dev` board using the Arduino framework on the `espressif32` platform; changing hardware requires editing `platformio.ini`.
- All third-party Arduino libraries are declared in `lib_deps` with caret ranges (`^x.y.z`) rather than exact pins.
- The only way to regenerate the IntelliSense database is through PlatformIO (`pio run -t compiledb`); the converter is attached to the `CompilationDatabase` builder, so manual invocation of `fix_compile_commands.py` is a fallback.
- The converter is designed to be idempotent: if `compile_commands.json` has already been converted, it still rewrites the file but skips work where possible.
- Only the `idedata` / `__idedata` targets trigger `CPPPATH` pruning; ordinary `pio run` builds are left untouched to avoid unnecessary rebuilds.
- The Node.js side has no build or test scripts — deployment is `npm install && npm start` against `server.js`.
- There is no cross-compilation configuration beyond PlatformIO's default ESP-IDF toolchain, no Dockerfile, and no CI configuration present in the repository.