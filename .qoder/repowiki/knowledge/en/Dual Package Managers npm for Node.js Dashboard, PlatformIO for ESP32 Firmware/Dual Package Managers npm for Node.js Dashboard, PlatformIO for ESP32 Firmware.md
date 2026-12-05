---
kind: dependency_management
name: 'Dual Package Managers: npm for Node.js Dashboard, PlatformIO for ESP32 Firmware'
category: dependency_management
scope:
    - '**'
source_files:
    - package.json
    - package-lock.json
    - platformio.ini
    - scripts/pio_fix_intellisense.py
---

## Systems Used

The repository manages dependencies through two independent package managers, one per language target:

- **npm** (Node.js dashboard) — declared in `package.json`, with a committed lockfile `package-lock.json`.
- **PlatformIO** (ESP32 firmware) — declared in `platformio.ini` under `[env:esp32dev]` via `lib_deps`.

There is no vendored `node_modules/` directory and no `vendor/` or `lib/` tree for Arduino libraries; both ecosystems resolve packages at build time from remote registries.

## Key Files

- `package.json` — declares the Node.js project metadata (`name: rsv-rfid-server`, `version: 1.0.0`, `private: true`) and runtime dependencies.
- `package-lock.json` — lockfile v3 pinning exact versions and integrity hashes of all resolved npm packages.
- `platformio.ini` — declares the ESP32 environment and its Arduino library dependencies.
- `scripts/pio_fix_intellisense.py` — post-script invoked by PlatformIO to rewrite compile flags so VS Code IntelliSense can parse headers.

## Node.js Dependencies

`package.json` lists exactly two direct runtime dependencies:

| Package | Version Range | Purpose |
|---|---|---|
| `aedes` | `^1.2.0` | Embedded MQTT broker served by the dashboard |
| `mqtt` | `^5.17.0` | MQTT client used by the server code |

Both use caret ranges (`^`), allowing minor/patch upgrades within the major version. The lockfile records the exact resolved versions (e.g. `aedes@1.2.0`, `mqtt@5.17.0`) plus their transitive dependency graph, including peer dependencies such as `aedes-persistence-level`, `aedes-persistence-mongodb`, and `aedes-persistence-redis` marked optional. No devDependencies are declared.

The `scripts.start` entry runs `node server.js`; there is no install/build script that regenerates the lockfile automatically.

## ESP32 / Arduino Dependencies

`platformio.ini` defines a single environment `[env:esp32dev]` with `platform = espressif32`, `board = esp32dev`, and `framework = arduino`. Three Arduino libraries are pulled from the PlatformIO registry:

| Library | Version Range |
|---|---|
| `marcoschwartz/LiquidCrystal_I2C` | `^1.1.4` |
| `bblanchon/ArduinoJson` | `^7.0.4` |
| `knolleary/PubSubClient` | `^2.8` |

All three use caret ranges. There is no `lib_ignore` or private registry configuration; resolution goes to the default PlatformIO registry.

An `extra_scripts = post:scripts/pio_fix_intellisense.py` hook runs after compilation to expand ESP-IDF response-file flags into plain `-I` include paths for IDE indexing.

## Conventions Observed

- **Lockfiles are committed.** `package-lock.json` is tracked in the repo, so CI and other developers get deterministic installs without running `npm install` first.
- **Version ranges are caret-based.** Both npm and PlatformIO dependencies use `^` ranges rather than exact pins, trading reproducibility for automatic patch/minor updates.
- **No vendoring.** Neither `node_modules/` nor a PlatformIO `lib/` folder is committed; dependencies are downloaded on demand.
- **No private registries.** There is no `.npmrc`, `npm config set registry`, `GOPRIVATE`, or PlatformIO `--global-storage-dir` override present in the repository.
- **Single-environment firmware build.** Only one `[env:esp32dev]` block exists; multi-board builds are not configured.
- **Private flag on npm manifest.** `"private": true` prevents accidental `npm publish` of the dashboard package.