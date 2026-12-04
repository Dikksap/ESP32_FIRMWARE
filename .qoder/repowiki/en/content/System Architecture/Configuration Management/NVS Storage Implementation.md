# NVS Storage Implementation

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
</cite>

## Table of Contents
1. [Introduction](#introduction)
2. [Project Structure](#project-structure)
3. [Core Components](#core-components)
4. [Architecture Overview](#architecture-overview)
5. [Detailed Component Analysis](#detailed-component-analysis)
6. [Dependency Analysis](#dependency-analysis)
7. [Performance Considerations](#performance-considerations)
8. [Troubleshooting Guide](#troubleshooting-guide)
9. [Conclusion](#conclusion)

## Introduction
This document explains how to implement Non-Volatile Storage (NVS) for the configuration system, focusing on persisting WiFi credentials and a server URL across device reboots. It provides guidance on defining an AppConfig structure, initializing NVS, performing key-value storage operations, validating configuration, handling defaults, and recovering from storage corruption. It also includes examples for reading/writing configuration data and migrating configuration between firmware versions.

The repository currently contains a single-file ESP32 application that uses compile-time constants for WiFi SSID, password, and server URL. The NVS implementation described here is intended to replace those hard-coded values with persistent, user-configurable settings stored in NVS.

[No sources needed since this section doesn't analyze specific source files]

## Project Structure
The project is minimal:
- src/main.cpp: Main application logic including WiFi connection, RFID processing, LCD updates, and HTTP heartbeat.
- platformio.ini: Build configuration for PlatformIO.

```mermaid
graph TB
A["src/main.cpp"] --> B["WiFi Connection<br/>connectWiFi()"]
A --> C["RFID Processing<br/>parseRFIDBuffer(), processFrame()"]
A --> D["LCD Updates<br/>updateLCD()"]
A --> E["HTTP Heartbeat<br/>sendHeartbeat(), sendRFIDToServer()"]
```

**Diagram sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Core Components
- AppConfig structure: Holds WiFi SSID, password, and server URL.
- NVS initialization: Initializes NVS namespace and checks version/migration flags.
- Key-value storage: Read/write functions for SSID, password, server URL, and metadata like version and validity.
- Validation and defaults: Ensures required fields are present and valid; falls back to safe defaults if corrupted or missing.
- Error recovery: Detects invalid/corrupted entries and resets them safely.

[No sources needed since this section describes conceptual components]

## Architecture Overview
The NVS-backed configuration layer integrates into the existing main flow by replacing compile-time constants with runtime-loaded configuration.

```mermaid
sequenceDiagram
participant Boot as "Boot"
participant NVS as "NVS Layer"
participant App as "App Config Manager"
participant WiFi as "WiFi Module"
participant HTTP as "HTTP Client"
Boot->>NVS : Initialize NVS namespace
NVS-->>App : Load AppConfig (SSID, password, server URL, version)
App->>App : Validate config and apply defaults
App-->>WiFi : Provide SSID and password
App-->>HTTP : Provide server URL
WiFi-->>App : Connection status
App-->>HTTP : Send heartbeat/data
```

[No sources needed since this diagram shows conceptual workflow, not actual code structure]

## Detailed Component Analysis

### AppConfig Structure Definition
Define a simple AppConfig structure containing:
- ssid: string
- password: string
- server_url: string

These fields map directly to the compile-time constants used today in the main file. Replacing these constants with AppConfig enables persistence via NVS.

Key points:
- Keep field sizes bounded to fit within NVS entry limits.
- Use fixed-size buffers or length-prefixed strings for predictable serialization.
- Include a version field to support migration.

[No sources needed since this section defines conceptual structure]

### NVS Initialization and Namespace Management
- Create a dedicated NVS namespace for app configuration (e.g., "app_cfg").
- On boot, initialize NVS and check for a version key.
- If version is missing or mismatched, trigger migration or reset to defaults.

Best practices:
- Always handle nvs_init and nvs_open errors.
- Use consistent keys across reads and writes.
- Commit changes explicitly after write operations.

[No sources needed since this section describes conceptual initialization]

### Key-Value Storage Operations
Operations to implement:
- read_config(): Load all keys into AppConfig.
- write_config(config): Serialize and store AppConfig fields.
- delete_all(): Clear namespace for factory reset scenarios.

Data persistence:
- Values survive reboots because they are written to NVS flash.
- Ensure atomicity by writing metadata last (e.g., set valid flag after successful write).

Error handling:
- Check return codes for each NVS call.
- On failure, fall back to defaults and log error.

[No sources needed since this section describes conceptual operations]

### Configuration Validation and Default Handling
Validation rules:
- SSID must be non-empty and within allowed length.
- Password must meet minimum length requirements.
- Server URL must be a well-formed HTTP/HTTPS URL.

Default handling:
- If any field is missing or invalid, populate defaults.
- Mark config as default so UI can indicate it.

Recovery:
- If NVS is corrupted, detect via failed reads or checksum/version mismatch.
- Reset to defaults and mark namespace clean.

[No sources needed since this section describes conceptual validation]

### Reading and Writing Configuration Data
Typical flow:
- On startup, load AppConfig from NVS.
- Validate and apply defaults.
- Use AppConfig.ssid/password for WiFi.begin().
- Use AppConfig.server_url for HTTP requests.

Write flow:
- Update AppConfig fields.
- Serialize and write to NVS.
- Set version and valid flags.
- Commit and verify.

[No sources needed since this section describes conceptual flows]

### Handling Storage Corruption
Detection:
- Failed nvs_get calls for expected keys.
- Version mismatch or invalid flags.

Recovery:
- Wipe namespace or individual keys.
- Reinitialize with defaults.
- Optionally notify user via LCD or serial logs.

[No sources needed since this section describes conceptual recovery]

### Configuration Migration Between Firmware Versions
Strategy:
- Store a version number in NVS.
- On boot, compare current firmware version with stored version.
- If newer, run migration steps:
  - Rename or transform keys.
  - Add new fields with defaults.
  - Remove deprecated fields.
- After migration, update version and commit.

Example migration steps:
- v1 -> v2: Add server_url, set default.
- v2 -> v3: Enforce URL scheme, validate lengths.

[No sources needed since this section describes conceptual migration]

## Dependency Analysis
Current dependencies in main.cpp relevant to configuration:
- WiFi module: Uses compile-time SSID and password.
- HTTPClient: Uses compile-time server URL.

Proposed NVS integration replaces these compile-time constants with runtime AppConfig values.

```mermaid
graph LR
CFG["AppConfig (NVS-backed)"] --> WIFI["WiFi.begin(ssid, password)"]
CFG --> HTTP["HTTPClient(server_url)"]
```

**Diagram sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Performance Considerations
- NVS writes are relatively slow; batch writes and avoid frequent updates.
- Debounce configuration changes; only write when values actually change.
- Keep AppConfig small to minimize flash wear.
- Use non-blocking patterns where possible; defer heavy tasks outside critical paths.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and remedies:
- NVS init fails: Check partition table and ensure sufficient space for NVS.
- Keys missing after reboot: Verify commit after write and power stability during write.
- Corrupted config: Detect via version/valid flags; reset to defaults.
- WiFi never connects: Validate SSID/password lengths and characters; test with known-good values.
- HTTP failures: Validate server URL format and network connectivity.

Operational tips:
- Log NVS operation results and errors.
- Provide a manual reset path to clear NVS.
- Use LCD or serial to show current config state.

[No sources needed since this section provides general guidance]

## Conclusion
By introducing an AppConfig structure backed by NVS, the application can persist WiFi credentials and server URL across reboots, support configuration validation and defaults, and gracefully recover from storage corruption. Migration logic ensures forward compatibility across firmware versions. Integrating this layer replaces compile-time constants with robust, user-configurable settings while preserving the existing WiFi and HTTP workflows.

[No sources needed since this section summarizes without analyzing specific files]