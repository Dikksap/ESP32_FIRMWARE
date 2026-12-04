---
kind: build_system
name: PlatformIO Build System with ESP-IDF Response-File Fixer
category: build_system
scope:
    - '**'
source_files:
    - platformio.ini
    - scripts/pio_fix_intellisense.py
    - scripts/fix_compile_commands.py
    - compile_commands.json
---

## What system/approach is used

The project is built exclusively with **PlatformIO** (SCons-based) targeting the **ESP32** via the `espressif32` platform and the **Arduino** framework. There are no Makefiles, Dockerfiles, shell build scripts, or CI pipelines in the repository — the entire build configuration lives in a single `platformio.ini` file plus two Python helper scripts under `scripts/`.

## Key files and packages

- `platformio.ini` — the only PlatformIO environment definition. It declares:
  - `[env:esp32dev]` as the sole environment
  - `platform = espressif32`, `board = esp32dev`, `framework = arduino`
  - Serial settings: `monitor_speed = 115200`, `upload_speed = 921600`
  - One library dependency: `marcoschwartz/LiquidCrystal_I2C@^1.1.4`
  - `extra_scripts = post:scripts/pio_fix_intellisense.py` — registers a post-build hook that runs after every `pio run` / `pio run -t compiledb`
- `scripts/pio_fix_intellisense.py` — a PlatformIO SCons script (`Import("env")`) that:
  - Wraps the `CompilationDatabase` builder so that after `compile_commands.json` is written, it invokes `scripts/fix_compile_commands.py` via `subprocess.check_call`.
  - Prunes non-existent `CPPPATH` entries from the environment when the target is `idedata` or `__idedata` (used by PlatformIO's VS Code integration to generate `.vscode/c_cpp_properties.json`).
- `scripts/fix_compile_commands.py` — a standalone Python 3 tool that rewrites `compile_commands.json` so the VS Code C/C++ extension can parse it. It performs three transformations on each entry:
  1. Expands response-file arguments (`@flags/includes`) into plain tokens using `shlex.split(..., posix=True)`.
  2. Converts `-iprefix` / `-iwithprefixbefore` / `-iwithprefix` into ordinary `-I` include paths.
  3. Absolutizes relative `-I` / `-isystem` paths against the entry's `directory`.
  The rewritten database uses an `arguments` array instead of a single `command` string, and the output is written back to `compile_commands.json` at the repo root.
- `compile_commands.json` — generated artifact (committed alongside sources); consumed by VS Code IntelliSense.

## Architecture and conventions

- **Single-environment convention**: All build configuration is centralized in one `[env:esp32dev]` block; there are no multi-board or multi-target environments.
- **Post-build hook pattern**: Instead of editing PlatformIO internals directly, the project uses `extra_scripts = post:` to attach behavior to the end of the build pipeline. This keeps the fix out of the user's source tree beyond `scripts/`.
- **Two-phase IntelliSense fix**: The SCons wrapper (`pio_fix_intellisense.py`) delegates the actual JSON rewriting to a separate script (`fix_compile_commands.py`). This separation means the converter can also be invoked manually (`python3 scripts/fix_compile_commands.py [path/to/compile_commands.json]`) without going through PlatformIO.
- **Target-aware pruning**: Include-path pruning is gated on `COMMAND_LINE_TARGETS & {"idedata", "__idedata"}` so normal builds are not affected and SCons signature invalidation is avoided.
- **Dependency pinning style**: Library versions use caret ranges (`^1.1.4`), letting PlatformIO resolve compatible updates.

## Conventions and constraints

- **Build entry point**: Builds are driven by PlatformIO commands (`pio run`, `pio run -t compiledb`, `pio upload`, etc.) — there is no Makefile or shell script to invoke them.
- **Response-file handling is mandatory for IntelliSense**: PlatformIO 6.2 / ESP-IDF 5.5 generates `compile_commands.json` entries containing `-iprefix` and `@response-file` arguments that the VS Code C/C++ extension does not understand. The `extra_scripts` hook in `platformio.ini` ensures `fix_compile_commands.py` always runs after `compiledb` generation, so the converted `compile_commands.json` is what the IDE reads.
- **Include path pruning is scoped to IDE-data targets only**: The `_prune_missing_includes` function is deliberately skipped for regular builds to avoid invalidating SCons signatures; it only runs when the target is `idedata` or `__idedata`.
- **Default database location**: If no argument is passed, `fix_compile_commands.py` resolves `compile_commands.json` relative to its own parent directory (the repo root).
- **No cross-compilation or containerization**: There are no Dockerfiles, CI YAMLs, or cross-compilation wrappers — the build assumes a local PlatformIO installation on the developer machine.