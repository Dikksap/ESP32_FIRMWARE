Import("env")

import os
import subprocess
import sys

from SCons.Action import Action, ListAction
from SCons.Script import COMMAND_LINE_TARGETS

# Targets that dump .pio/build/<env>/idedata.json.  PlatformIO's VS Code
# integration turns that dump into .vscode/c_cpp_properties.json.
IDEDATA_TARGETS = {"idedata", "__idedata"}


def _fix_compile_commands(source, target, env):
    """Run the converter after SCons has written compile_commands.json."""
    project_dir = env.subst("$PROJECT_DIR")
    script = os.path.join(project_dir, "scripts", "fix_compile_commands.py")
    if not os.path.isfile(script):
        return
    subprocess.check_call([sys.executable, script])


def _prune_missing_includes(env):
    """Drop CPPPATH entries that do not exist on disk.

    The ESP-IDF 5.5 flags file shipped inside
    framework-arduinoespressif32-esp32-libs lists a few include directories
    that the package does not actually contain, e.g.

        include/esp_system/port/soc
        include/espressif__esp_matter/.../src/platform/ESP32/bluedroid

    The compiler silently ignores such -I paths, but PlatformIO copies them
    into .vscode/c_cpp_properties.json, where the C/C++ extension reports
    "Cannot find: ..." for each one.  Pruning them here keeps the generated
    IntelliSense configuration clean without touching the build itself.
    """
    print("PRUNE-DEBUG targets=%r cpppath=%d" % (list(map(str, COMMAND_LINE_TARGETS)), len(env.get("CPPPATH") or [])))
    cpppath = env.get("CPPPATH") or []
    kept = [path for path in cpppath if os.path.isdir(env.subst(path))]
    if len(kept) != len(cpppath):
        env.Replace(CPPPATH=kept)


# `pio run -t compiledb` (and the IDE's "Rebuild IntelliSense Index")
# writes compile_commands.json with the CompilationDatabase builder.
# Append the converter to that builder's action list, so it always runs
# right after the database has been (re)generated.
builder = env["BUILDERS"].get("CompilationDatabase")
if builder is not None:
    original = builder.action
    builder.action = ListAction(
        [
            original,
            Action(
                _fix_compile_commands,
                "Fixing compile_commands.json for IntelliSense",
            ),
        ]
    )

# Only the IDE-data dump needs the cleaned include list; leaving normal
# builds untouched avoids invalidating SCons signatures (and a full rebuild).
if IDEDATA_TARGETS & {str(target) for target in COMMAND_LINE_TARGETS}:
    _prune_missing_includes(env)
