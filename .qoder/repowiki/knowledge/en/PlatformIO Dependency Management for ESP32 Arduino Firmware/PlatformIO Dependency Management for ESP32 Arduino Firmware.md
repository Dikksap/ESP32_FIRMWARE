---
kind: dependency_management
name: PlatformIO Dependency Management for ESP32 Arduino Firmware
category: dependency_management
scope:
    - '**'
source_files:
    - platformio.ini
    - scripts/pio_fix_intellisense.py
    - scripts/fix_compile_commands.py
    - compile_commands.json
---

## System / Approach

This repository is an ESP32 firmware project built with **PlatformIO** (not a standard Arduino IDE sketch). PlatformIO is the sole dependency manager used: it resolves and installs third-party libraries declared in `platformio.ini`, downloads them into its own cache, and compiles them together with the user's source under `src/`.

## Key Files

- `platformio.ini` — the single manifest that declares the platform (`espressif32`), board (`esp32dev`), framework (`arduino`), serial speeds, and library dependencies via `lib_deps`.
- `scripts/pio_fix_intellisense.py` — a PlatformIO `extra_scripts` hook invoked after `pio run -t compiledb`; it rewrites `compile_commands.json` so VS Code IntelliSense can resolve headers from installed PlatformIO libraries. This is how the build tooling stays consistent with PlatformIO's internal include paths.
- `compile_commands.json` — generated output of `pio run -t compiledb`; not committed as a source of truth but consumed by editor tooling.
- `scripts/fix_compile_commands.py` — helper script referenced by the project; likely used to normalize the generated compile database.

## Architecture and Conventions

- **Single-environment config**: The `[env:esp32dev]` section is the only environment defined, meaning there is one target configuration rather than per-board or per-framework variants.
- **Library resolution via `lib_deps`**: Third-party Arduino libraries are pinned using PlatformIO's libspec syntax. The only dependency declared is `marcoschwartz/LiquidCrystal_I2C@^1.1.4`, which uses a caret range (`^`) to allow compatible minor/patch updates while fixing the major version.
- **No vendoring**: There is no `lib/` directory, no `vendor/` tree, and no checked-in copies of third-party sources. All external code is fetched at build time by PlatformIO into its managed cache.
- **Lockfile behavior**: No `platformio.lock` file is present in the repository root. This means versions are resolved on each build against PlatformIO's registry unless a lockfile is generated externally and added later.
- **Private registries / auth**: No `lib_registry_*` settings, `PIO_LIB_REGISTRY_*` environment variables, or private registry URLs appear in the config. Dependencies come from the default PlatformIO/libraries registry.
- **Build-tool integration**: The `extra_scripts = post:scripts/pio_fix_intellisense.py` line shows the convention of extending PlatformIO's build pipeline through Python scripts placed under `scripts/`, keeping tooling logic separate from firmware source.

## Conventions and Constraints Observed

- Library versions are expressed as PlatformIO libspecs with semantic-version ranges (e.g. `^1.1.4`) rather than exact pins.
- Only one library is currently depended upon; additional libraries should be appended to the `lib_deps` list in `platformio.ini` following the same `author/name@version` format.
- Editor/tooling fixes are implemented as PlatformIO `extra_scripts` hooks rather than manual post-build steps.
- Because no lockfile is committed, reproducible builds across machines rely on PlatformIO resolving the same registry state; any change to the caret range in `lib_deps` will alter the resolved version on the next build.