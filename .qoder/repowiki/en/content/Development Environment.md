# Development Environment

<cite>
**Referenced Files in This Document**
- [platformio.ini](file://platformio.ini)
- [package.json](file://package.json)
- [server.js](file://server.js)
- [scripts/pio_fix_intellisense.py](file://scripts/pio_fix_intellisense.py)
- [scripts/fix_compile_commands.py](file://scripts/fix_compile_commands.py)
- [src/main.cpp](file://src/main.cpp)
- [src/app_config.h](file://src/app_config.h)
- [src/config_portal.h](file://src/config_portal.h)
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
This document describes the development environment for the RSV RFID Monitoring System. It covers PlatformIO configuration for ESP32, Node.js server setup with Aedes and MQTT client, IntelliSense integration via custom scripts, debugging workflows, build automation, and troubleshooting tips to accelerate development cycles.

## Project Structure
The project is organized into three main areas:
- Embedded firmware (ESP32) configured by PlatformIO
- Node.js dashboard server using Aedes and MQTT
- Build and IDE helper scripts that improve IntelliSense and compile database handling

```mermaid
graph TB
subgraph "Embedded Firmware"
PIO["PlatformIO Config<br/>platformio.ini"]
SRC_MAIN["src/main.cpp"]
SRC_CFG["src/app_config.h"]
SRC_PORTAL["src/config_portal.h"]
end
subgraph "Node.js Server"
PKG["package.json"]
SRV["server.js"]
end
subgraph "Build & IDE Tools"
FIX_INT["scripts/pio_fix_intellisense.py"]
FIX_DB["scripts/fix_compile_commands.py"]
end
PIO --> SRC_MAIN
PIO --> FIX_INT
FIX_INT --> FIX_DB
PKG --> SRV
```

**Diagram sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [scripts/pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)
- [scripts/fix_compile_commands.py:1-219](file://scripts/fix_compile_commands.py#L1-L219)
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:1-800](file://server.js#L1-L800)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)
- [scripts/pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)
- [scripts/fix_compile_commands.py:1-219](file://scripts/fix_compile_commands.py#L1-L219)

## Core Components
- PlatformIO environment defines ESP32 target, Arduino framework, monitor/upload speeds, and library dependencies.
- Node.js package declares server entry point, start script, and runtime dependencies (Aedes, mqtt).
- Custom Python scripts integrate with PlatformIO to fix compile commands for VS Code IntelliSense.

Key responsibilities:
- platformio.ini: Target board, framework, serial speed, upload speed, libraries, and post-build script hook.
- package.json: npm scripts and dependencies for running the dashboard server.
- scripts/pio_fix_intellisense.py: Post-build action to run the compile command converter and prune missing includes for IDE data targets.
- scripts/fix_compile_commands.py: Rewrites compile_commands.json so VS Code can parse include paths and response files.

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)
- [scripts/pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)
- [scripts/fix_compile_commands.py:1-219](file://scripts/fix_compile_commands.py#L1-L219)

## Architecture Overview
At a high level, the system consists of:
- ESP32 firmware that reads UHF RFID frames over UART, validates them, publishes telemetry via MQTT, and accepts scan control commands from the server.
- Node.js server hosting an embedded MQTT broker (Aedes), serving a web dashboard, and relaying commands to the device via MQTT.

```mermaid
graph TB
subgraph "ESP32 Firmware"
E_MAIN["main.cpp"]
E_LIBS["Libraries:<br/>LiquidCrystal_I2C<br/>ArduinoJson<br/>PubSubClient"]
end
subgraph "Node.js Dashboard"
N_SRV["server.js"]
N_BROKER["Aedes Broker"]
N_MQTT["mqtt client"]
end
E_MAIN --> |MQTT publish/subscribe| N_BROKER
N_SRV --> |HTTP + SSE| Browser["Web Dashboard"]
N_SRV --> |MQTT commands| N_BROKER
N_BROKER --> |MQTT messages| E_MAIN
```

**Diagram sources**
- [src/main.cpp:1-800](file://src/main.cpp#L1-L800)
- [server.js:1-800](file://server.js#L1-L800)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Detailed Component Analysis

### PlatformIO Configuration and Build Environment
- Target: ESP32 dev board using Arduino framework.
- Serial monitor speed set to 115200; upload speed set to 921600.
- Libraries:
  - LiquidCrystal_I2C for I2C LCD display
  - ArduinoJson for JSON parsing/generation
  - PubSubClient for MQTT communication
- Post-build script hooks into CompilationDatabase builder to run the compile command fixer and prune missing includes for IDE data targets.

```mermaid
flowchart TD
Start(["pio run / pio run -t compiledb"]) --> Build["Compile firmware"]
Build --> DBGen["Generate compile_commands.json"]
DBGen --> FixDB["Run fix_compile_commands.py"]
FixDB --> IntelliSense["VS Code IntelliSense index updated"]
Build --> Monitor["Serial Monitor @ 115200"]
```

**Diagram sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [scripts/pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)
- [scripts/fix_compile_commands.py:1-219](file://scripts/fix_compile_commands.py#L1-L219)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

### Node.js Development Setup
- Entry point: server.js
- Dependencies:
  - aedes: embedded MQTT broker
  - mqtt: MQTT client used by the server
- Scripts:
  - start: runs node server.js

Operational notes:
- The server exposes HTTP endpoints and an EventSource stream for real-time updates.
- It hosts an embedded MQTT broker on port 1883 by default.
- Ports can be overridden via environment variables.

```mermaid
sequenceDiagram
participant Dev as "Developer"
participant NPM as "npm start"
participant Node as "server.js"
participant Broker as "Aedes Broker"
participant Client as "ESP32 Device"
Dev->>NPM : Run "npm start"
NPM->>Node : Launch server.js
Node->>Broker : Initialize Aedes
Node->>Node : Start HTTP + SSE
Client->>Broker : MQTT connect + publish telemetry
Broker-->>Node : Deliver messages
Node-->>Dev : Serve dashboard + SSE events
```

**Diagram sources**
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:1-800](file://server.js#L1-L800)

**Section sources**
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:1-800](file://server.js#L1-L800)

### IntelliSense Integration Using pio_fix_intellisense.py
Purpose:
- Ensure compile_commands.json is rewritten so VS Code C/C++ extension can resolve all include paths.
- Prune non-existent include directories from CPPPATH when generating IDE data.

Workflow:
- When CompilationDatabase builder runs, the script appends a post-action to call fix_compile_commands.py.
- For IDE data targets, it prunes missing include paths to avoid IntelliSense warnings.

```mermaid
flowchart TD
A["CompilationDatabase builder"] --> B["Write compile_commands.json"]
B --> C["Invoke fix_compile_commands.py"]
C --> D["Rewrite entries:<br/>expand @files,<br/>convert -iprefix/-iwithprefixbefore,<br/>absolutize -I paths,<br/>prune missing dirs"]
D --> E["VS Code IntelliSense works"]
```

**Diagram sources**
- [scripts/pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)
- [scripts/fix_compile_commands.py:1-219](file://scripts/fix_compile_commands.py#L1-L219)

**Section sources**
- [scripts/pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)
- [scripts/fix_compile_commands.py:1-219](file://scripts/fix_compile_commands.py#L1-L219)

### Build Script: fix_compile_commands.py
Responsibilities:
- Expand response files referenced by @file arguments.
- Convert -iprefix and -iwithprefixbefore/-iwithprefix into standard -I include paths.
- Make include paths absolute for reliable resolution.
- Remove include directories that do not exist on disk.
- Output a clean compile_commands.json with arguments array per entry.

```mermaid
flowchart TD
S["Start"] --> L["Load compile_commands.json"]
L --> P{"File exists?"}
P --> |No| X["Exit (nothing to do)"]
P --> |Yes| T["For each entry"]
T --> E["Expand @response files"]
E --> Xp["Convert -iprefix/-iwithprefix* to -I"]
Xp --> A["Absolutize -I paths"]
A --> D["Prune missing include dirs"]
D --> W["Write updated compile_commands.json"]
W --> O["Print summary"]
O --> End(["End"])
```

**Diagram sources**
- [scripts/fix_compile_commands.py:1-219](file://scripts/fix_compile_commands.py#L1-L219)

**Section sources**
- [scripts/fix_compile_commands.py:1-219](file://scripts/fix_compile_commands.py#L1-L219)

### Firmware Modules and Data Structures
- main.cpp implements:
  - WiFi and MQTT connectivity
  - RFID frame parsing and validation
  - Telemetry publishing and command handling
  - LCD output and debug controls
- app_config.h defines configuration structure and NVS storage interface.
- config_portal.h provides AP-based configuration portal API.

```mermaid
classDiagram
class AppConfig {
+String ssid
+String wifiPassword
+String mqttHost
+uint16_t mqttPort
+String mqttUser
+String mqttPassword
+String topicBase
+isValid() bool
}
class ConfigStore {
+load(config) bool
+save(config) bool
+clear() void
}
class MainFirmware {
+setup()
+loop()
+publishTelemetry(...)
+applyServerCommand(...)
}
MainFirmware --> AppConfig : "uses"
MainFirmware --> ConfigStore : "persists"
```

**Diagram sources**
- [src/app_config.h:1-57](file://src/app_config.h#L1-L57)
- [src/main.cpp:1-800](file://src/main.cpp#L1-L800)

**Section sources**
- [src/app_config.h:1-57](file://src/app_config.h#L1-L57)
- [src/main.cpp:1-800](file://src/main.cpp#L1-L800)
- [src/config_portal.h:1-34](file://src/config_portal.h#L1-L34)

## Dependency Analysis
- PlatformIO libraries:
  - LiquidCrystal_I2C: I2C LCD driver
  - ArduinoJson: JSON serialization/deserialization
  - PubSubClient: MQTT client for ESP32
- Node.js dependencies:
  - aedes: embedded MQTT broker
  - mqtt: MQTT client for server-side operations

```mermaid
graph LR
ESP["ESP32 Firmware"] --> Libs["Libraries:<br/>LiquidCrystal_I2C<br/>ArduinoJson<br/>PubSubClient"]
Node["Node.js Server"] --> Deps["Dependencies:<br/>aedes<br/>mqtt"]
ESP -- "MQTT" --> Node
```

**Diagram sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)

## Performance Considerations
- Use the provided monitor_speed and upload_speed settings for stable serial communication and fast flashing.
- Keep MQTT payload sizes reasonable; the server enforces a maximum body size to prevent oversized requests.
- Limit debug frame dumps to avoid blocking the main loop during high-frequency multi-inventory modes.
- Prefer SSE over polling where possible to reduce network overhead.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide

Common issues and resolutions:
- IntelliSense cannot find headers or reports missing includes:
  - Ensure you run pio run or pio run -t compiledb so the post-build script rewrites compile_commands.json.
  - If VS Code still shows missing includes, verify that the prune step removed non-existent directories.
- Compile errors related to response files or -iprefix flags:
  - The fix_compile_commands.py script converts these to standard -I paths; confirm it ran after compilation.
- Serial monitor shows no output:
  - Verify monitor_speed matches the configured value.
- MQTT connection failures:
  - Confirm the broker address and port match the server’s configuration.
  - Check firewall rules and ensure the server is running.

Debugging tools and techniques:
- Serial Monitor: Use the configured baud rate to inspect logs and debug outputs.
- Network debugging:
  - Use MQTT clients to subscribe to topics and verify message flow.
  - Inspect HTTP endpoints and SSE streams from the dashboard server.
- Build diagnostics:
  - Re-run pio run -t compiledb and check console output from fix_compile_commands.py for conversion summaries.

Optimization tips:
- Disable verbose debug frame dumps in production builds to keep the main loop responsive.
- Use single-scan mode when only one tag read is needed to reduce traffic.
- Keep MQTT payloads minimal and structured to reduce parsing overhead.

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [scripts/fix_compile_commands.py:1-219](file://scripts/fix_compile_commands.py#L1-L219)
- [server.js:1-800](file://server.js#L1-L800)

## Conclusion
This development environment integrates ESP32 firmware development with PlatformIO, Node.js dashboard services, and robust IDE support through custom scripts. By following the configurations and troubleshooting steps outlined here, developers can efficiently build, debug, and optimize the RSV RFID Monitoring System.

[No sources needed since this section summarizes without analyzing specific files]