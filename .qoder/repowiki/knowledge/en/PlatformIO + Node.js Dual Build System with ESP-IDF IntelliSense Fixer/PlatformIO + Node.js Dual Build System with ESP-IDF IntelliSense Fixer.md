---
kind: build_system
name: PlatformIO + Node.js Dual Build System with ESP-IDF IntelliSense Fixer
category: build_system
scope:
    - '**'
source_files:
    - platformio.ini
    - package.json
    - scripts/pio_fix_intellisense.py
    - scripts/fix_compile_commands.py
    - compile_commands.json
---

## Overview

The repository has two independent build targets that share no common orchestrator:

1. **ESP32 firmware** — built with **PlatformIO** (`platformio.ini`) using the `espressif32` platform, `esp32dev` board, and Arduino framework.
2. **Node.js dashboard server** — built/installed with **npm** (`package.json`, `package-lock.json`), entry point `server.js`.

There is no Makefile, Dockerfile, CI pipeline, or release script in the repository; the only automation lives inside PlatformIO's SCons hooks and a Python post-build converter.

## Key Files

- `platformio.ini` — declares the `[env:esp32dev]` environment, framework, board, monitor/upload speeds, and library dependencies (`LiquidCrystal_I2C`, `ArduinoJson`, `PubSubClient`). It also registers `scripts/pio_fix_intellisense.py` as an `extra_scripts = post:` hook.
- `scripts/pio_fix_intellisense.py` — a PlatformIO/SCons extra script that (a) prunes non-existent `CPPPATH` entries when building IDE data targets (`idedata`, `__idedata`) so `.vscode/c_cpp_properties.json` stays clean, and (b) appends a custom action to the `CompilationDatabase` builder so `compile_commands.json` is rewritten after every `pio run -t compiledb`.
- `scripts/fix_compile_commands.py` — the actual rewrite logic. It reads `compile_commands.json`, expands `@response-file` arguments, converts `-iprefix` / `-iwithprefixbefore` / `-iwithprefix` into plain `-I` paths, absolutizes include directories, drops `-I` entries whose directory does not exist on disk, and rewrites the file with an `arguments` array instead of a single `command` string. It is invoked both manually (`python3 scripts/fix_compile_commands.py [path]`) and automatically by the PIO hook.
- `compile_commands.json` — generated output (committed for convenience) consumed by VS Code's C/C++ extension.
- `package.json` — npm manifest declaring `name: rsv-rfid-server`, version `1.0.0`, `main: server.js`, a `start` script running `node server.js`, and runtime dependencies `aedes` (^1.2.0) and `mqtt` (^5.17.0).
- `package-lock.json` — frozen dependency tree for reproducible installs.

## Architecture & Conventions

### Firmware build flow

```
pio run -t compiledb   →   SCons writes compile_commands.json
                           ↓
extra_scripts=post: scripts/pio_fix_intellisense.py
                           ↓
CompilationDatabase builder action appended
                           ↓
scripts/fix_compile_commands.py rewrites compile_commands.json
                           ↓
VS Code C/C++ extension parses the cleaned database
```

The design decision documented in the scripts is that **PlatformIO 6.2 / ESP-IDF 5.5 generates commands containing response files (`@flags/includes`) and `-iprefix` flags that the VS Code C/C++ extension cannot parse**. The fixer is therefore treated as part of the build contract rather than optional tooling.

### Node.js build flow

```bash
npm install            # resolves package-lock.json
npm start              # runs node server.js
```

No transpilation step exists — `server.js` is executed directly by Node.

### Directory conventions

- Firmware sources live under `src/` (`main.cpp`, `app_config.*`, `config_portal.*`).
- Build-tooling scripts live under `scripts/`.
- The root holds both build manifests (`platformio.ini`, `package.json`) and the generated `compile_commands.json`.

## Conventions & Constraints

- **Firmware target**: the only declared environment is `[env:esp32dev]`; adding new boards requires editing `platformio.ini` explicitly.
- **Library versions**: pinned via caret ranges in `platformio.ini` (`marcoschwartz/LiquidCrystal_I2C@^1.1.4`, `bblanchon/ArduinoJson@^7.0.4`, `knolleary/PubSubClient@^2.8`).
- **IntelliSense hygiene**: `scripts/pio_fix_intellisense.py` prunes `CPPPATH` entries that do not exist on disk *only* for IDE-data targets (`idedata`, `__idedata`); normal builds are left untouched to avoid invalidating SCons signatures and triggering full rebuilds. This is enforced by the `COMMAND_LINE_TARGETS` check at the bottom of the script.
- **Response-file expansion**: `scripts/fix_compile_commands.py` treats any argument starting with `@` as a response file path relative to the command's `directory`; if the file does not exist it is kept verbatim (not an error). Missing `-I` directories are silently dropped rather than failing the build.
- **Output format**: the converter always rewrites entries to use an `arguments` array and removes the legacy `command` string field, which is what VS Code expects.
- **Node.js dependencies**: locked via `package-lock.json`; the `start` script is the single documented entry point.
- **No cross-compilation orchestration, CI, Docker, or release pipeline** was found in the repository — builds are driven locally through `pio run` and `npm`.