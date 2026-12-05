#!/usr/bin/env python3
"""Rewrite compile_commands.json so VS Code IntelliSense can read it.

PlatformIO 6.2 / ESP-IDF 5.5 generates commands like:

    ... -iprefix <root> @<root>/flags/includes ...

where the response file contains hundreds of

    -iwithprefixbefore freertos/FreeRTOS-Kernel/include

The VS Code C/C++ extension does not support response files, -iprefix or
-iwithprefixbefore, so every ESP-IDF header becomes "cannot open source
file".  This script expands the response file and turns the prefix options
into ordinary -I entries, drops -I paths that do not exist, then stores the
command as an `arguments` array.

Usage:
    python3 scripts/fix_compile_commands.py [path/to/compile_commands.json]

It is also registered in platformio.ini as a post-build action, so it runs
after every `pio run` / `pio run -t compiledb`.
"""

from __future__ import annotations

import json
import os
import shlex
import sys

DEFAULT_DB = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
    "compile_commands.json",
)


def expand_response_files(args: list[str], base_dir: str) -> list[str]:
    """Replace @file arguments with the tokens read from that file."""
    expanded: list[str] = []
    for arg in args:
        if arg.startswith("@") and len(arg) > 1:
            path = arg[1:]
            if not os.path.isabs(path):
                path = os.path.join(base_dir, path)
            if not os.path.isfile(path):
                # Not a response file after all; keep it untouched.
                expanded.append(arg)
                continue
            with open(path, "r", encoding="utf-8", errors="replace") as fh:
                expanded.extend(shlex.split(fh.read(), posix=True))
        else:
            expanded.append(arg)
    return expanded


def prefix_to_include(args: list[str]) -> list[str]:
    """Convert -iprefix/-iwithprefixbefore/-iwithprefix into -I entries."""
    prefix = ""
    result: list[str] = []
    i = 0
    while i < len(args):
        arg = args[i]

        if arg == "-iprefix" and i + 1 < len(args):
            prefix = args[i + 1]
            i += 2
            continue
        if arg.startswith("-iprefix="):
            prefix = arg.split("=", 1)[1]
            i += 1
            continue

        if arg in ("-iwithprefixbefore", "-iwithprefix") and i + 1 < len(args):
            rel = args[i + 1]
            result.append("-I" + os.path.normpath(os.path.join(prefix, rel)))
            i += 2
            continue
        if arg.startswith("-iwithprefixbefore=") or arg.startswith("-iwithprefix="):
            rel = arg.split("=", 1)[1]
            result.append("-I" + os.path.normpath(os.path.join(prefix, rel)))
            i += 1
            continue

        result.append(arg)
        i += 1

    return result


def absolutize_include_paths(args: list[str], directory: str) -> list[str]:
    """Make -I/-isystem paths absolute; VS Code resolves them more reliably."""
    result: list[str] = []
    i = 0
    while i < len(args):
        arg = args[i]

        if arg in ("-I", "-isystem") and i + 1 < len(args):
            path = args[i + 1]
            if not os.path.isabs(path):
                path = os.path.join(directory, path)
            result.extend([arg, os.path.normpath(path)])
            i += 2
            continue

        if arg.startswith("-I") and len(arg) > 2 and not os.path.isabs(arg[2:]):
            result.append("-I" + os.path.normpath(os.path.join(directory, arg[2:])))
            i += 1
            continue

        result.append(arg)
        i += 1

    return result


_dropped_includes = 0


def prune_missing_includes(args: list[str], directory: str) -> list[str]:
    """Drop -I/-isystem entries whose directory does not exist on disk.

    The ESP-IDF 5.5 flags file lists a couple of include directories that the
    package does not actually contain (`include/esp_system/port/soc`,
    `include/espressif__esp_matter/.../bluedroid`).  gcc ignores them, but VS
    Code reports "Cannot find" for each one, so they are removed here.
    """
    global _dropped_includes

    result: list[str] = []
    removed = 0
    i = 0
    while i < len(args):
        arg = args[i]

        if arg in ("-I", "-isystem") and i + 1 < len(args):
            path = args[i + 1]
            if not os.path.isabs(path):
                path = os.path.join(directory, path)
            if os.path.isdir(path):
                result.extend([arg, args[i + 1]])
            else:
                removed += 1
            i += 2
            continue

        if arg.startswith("-I") and len(arg) > 2:
            path = arg[2:]
            if not os.path.isabs(path):
                path = os.path.join(directory, path)
            if os.path.isdir(path):
                result.append(arg)
            else:
                removed += 1
            i += 1
            continue

        result.append(arg)
        i += 1

    _dropped_includes += removed
    return result


def convert_entry(entry: dict) -> dict:
    directory = entry.get("directory") or os.getcwd()

    if "arguments" in entry:
        args = list(entry["arguments"])
    else:
        args = shlex.split(entry["command"], posix=True)

    args = expand_response_files(args, directory)
    args = prefix_to_include(args)
    args = absolutize_include_paths(args, directory)
    args = prune_missing_includes(args, directory)

    entry = dict(entry)
    entry.pop("command", None)
    entry["arguments"] = args

    source = entry.get("file")
    if source and not os.path.isabs(source):
        entry["file"] = os.path.normpath(os.path.join(directory, source))

    return entry


def main() -> int:
    db_path = sys.argv[1] if len(sys.argv) > 1 else DEFAULT_DB
    db_path = os.path.abspath(db_path)

    if not os.path.isfile(db_path):
        print(f"fix_compile_commands: {db_path} not found, nothing to do")
        return 0

    with open(db_path, "r", encoding="utf-8") as fh:
        entries = json.load(fh)

    # Skip work if the file has already been converted and is current.
    converted = [convert_entry(e) for e in entries]

    with open(db_path, "w", encoding="utf-8") as fh:
        json.dump(converted, fh, indent=4)

    inc = sum(1 for e in converted for a in e.get("arguments", []) if a.startswith("-I"))
    dropped = ""
    if _dropped_includes:
        dropped = f", dropped {_dropped_includes} missing include dir(s)"
    print(
        f"fix_compile_commands: converted {len(converted)} entries, "
        f"{inc} -I paths{dropped}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
