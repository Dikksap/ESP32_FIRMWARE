---
kind: build_system
name: PlatformIO-based ESP32 Build with compile_commands.json Post-Processing
category: build_system
scope:
    - '**'
source_files:
    - platformio.ini
    - scripts/pio_fix_intellisense.py
    - scripts/fix_compile_commands.py
    - compile_commands.json
    - src/main.cpp
    - server.js
---

## Build System Overview

The repository uses **PlatformIO** (via `platformio.ini`) as the sole build system for the ESP32 firmware. There is no Makefile, Dockerfile, CI pipeline, or release script in the repository — the Node.js server (`server.js`) is a plain script run directly with `node`, and there is no `package.json`/npm manifest.

## Key Files

- `platformio.ini` — declares the single environment `[env:esp32dev]`: platform `espressif32`, board `esp32dev`, framework `arduino`, monitor/upload speeds, and two Arduino library dependencies (`marcoschwartz/LiquidCrystal_I2C@^1.1.4`, `bblanchon/ArduinoJson@^7.0.4`).
- `scripts/pio_fix_intellisense.py` — PlatformIO SCons post-build hook registered via `extra_scripts = post:`. It wraps the `CompilationDatabase` builder so that after every `pio run -t compiledb`, it invokes the converter script.
- `scripts/fix_compile_commands.py` — Python 3 utility that rewrites `compile_commands.json` into a form VS Code's C/C++ extension understands. It expands `@response-file` arguments, converts `-iprefix` / `-iwithprefixbefore` / `-iwithprefix` into plain `-I` include paths, absolutizes relative `-I`/`-isystem` paths, and normalizes `command` strings into an `arguments` array.
- `compile_commands.json` — generated output (committed to the repo) that is consumed by VS Code IntelliSense.
- `src/main.cpp`, `src/app_config.*`, `src/config_portal.*` — the only firmware sources compiled by PlatformIO.
- `server.js` — the Node.js dashboard server; built/run manually with `node server.js` on port 3000.

## Architecture & Conventions

- **Single-board target**: Only one PlatformIO environment (`esp32dev`) exists; there are no per-target variants or conditional builds.
- **Framework choice**: Arduino framework on top of ESP-IDF 5.x (the scripts explicitly reference ESP-IDF 5.5 response-file flags).
- **Post-build IDE integration**: The `extra_scripts = post:` hook is the only build-time customization. It does not alter compilation artifacts — it only augments the `CompilationDatabase` builder and prunes non-existent `CPPPATH` entries when the `idedata` / `__idedata` targets are requested (to keep `.vscode/c_cpp_properties.json` clean without invalidating SCons signatures).
- **IDE toolchain bridge**: `compile_commands.json` is treated as a first-class artifact. The convention is that after any `pio run` or `pio run -t compiledb`, the file is rewritten in place by `scripts/fix_compile_commands.py` (invoked through the SCons hook). The script defaults to `compile_commands.json` at the project root if no path argument is given.
- **No packaging/release automation**: There is no `Dockerfile`, no `Makefile`, no CI YAML, no versioning scheme, and no deployment script. The firmware binary is produced by `pio run` and uploaded via `pio run -t upload`; the server is started manually.

## Conventions & Constraints Observed

- Firmware source files live under `src/` and are picked up automatically by PlatformIO's Arduino framework discovery.
- Dependencies are declared as PlatformIO library versions in `lib_deps` using the `author/Library@^version` pinning style.
- Serial communication between the host and device uses `monitor_speed = 115200` and `upload_speed = 921600`.
- The `compile_commands.json` file is committed to the repository and is expected to be regenerated (and rewritten) by the post-build hook rather than hand-edited.
- The Node.js server has no dependency manifest; it runs against the system Node.js runtime and listens on port 3000 bound to `0.0.0.0`.
- No cross-compilation toolchain is configured beyond what PlatformIO resolves for `espressif32`; there is no custom toolchain path or SDK override.