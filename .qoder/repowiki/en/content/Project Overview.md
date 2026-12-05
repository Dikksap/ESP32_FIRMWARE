# Project Overview

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [config_portal.h](file://src/config_portal.h)
- [server.js](file://server.js)
- [package.json](file://package.json)
- [platformio.ini](file://platformio.ini)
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
The RSV RFID Monitoring System is a real-time UHF RFID tag monitoring solution that combines an ESP32 firmware with a Node.js server. The ESP32 reads EPC tags from the EL-UHF-RMT01 reader, validates frames, filters duplicates, and publishes telemetry over MQTT. The Node.js server hosts an embedded MQTT broker, exposes a web dashboard, and forwards control commands back to the device.

Key capabilities include:
- Single and multi-inventory scanning modes controlled via MQTT or the web dashboard.
- Real-time dashboard showing last read tag, RSSI, PC, unique tag list, activity log, and statistics.
- WiFi configuration portal for initial setup without hardcoding credentials.
- MQTT-based device control with command sequencing and idempotent behavior.

Target use cases include industrial asset tracking, inventory management, and educational RFID projects where low-cost hardware, real-time visibility, and simple configuration are important.

## Project Structure
The repository contains firmware sources under `src/`, a Node.js server entry point, package metadata, and PlatformIO configuration for ESP32 compilation.

```mermaid
graph TB
subgraph "ESP32 Firmware"
A["src/main.cpp"]
B["src/app_config.h"]
C["src/config_portal.h"]
end
subgraph "Node.js Server"
D["server.js"]
E["package.json"]
end
subgraph "Build Config"
F["platformio.ini"]
end
A --> B
A --> C
D --> E
A -.->|"MQTT telemetry/status/cmd"| D
```

**Diagram sources**
- [main.cpp:1-250](file://src/main.cpp#L1-L250)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [server.js:1-60](file://server.js#L1-L60)
- [package.json:1-15](file://package.json#L1-L15)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

**Section sources**
- [main.cpp:1-250](file://src/main.cpp#L1-L250)
- [server.js:1-60](file://server.js#L1-L60)
- [package.json:1-15](file://package.json#L1-L15)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Core Components
- ESP32 firmware:
  - Reads UHF RFID frames from the EL-UHF-RMT01 module over UART.
  - Validates frame structure, CRC, and EPC length/format.
  - Filters duplicate EPCs within a time window.
  - Publishes telemetry and status over MQTT; listens for scan control commands.
  - Supports single and multi-inventory scanning modes.
  - Provides a WiFi configuration portal when no valid network is available.
- Node.js server:
  - Hosts an embedded MQTT broker on port 1883.
  - Serves a real-time web dashboard using HTTP and Server-Sent Events.
  - Accepts scan control commands and publishes them to the device.
  - Maintains tag index, activity history, and statistics.
  - Exposes API endpoints for data, control, and reset operations.

**Section sources**
- [main.cpp:1-250](file://src/main.cpp#L1-L250)
- [server.js:1-60](file://server.js#L1-L60)

## Architecture Overview
The system uses MQTT as the central communication channel between the ESP32 and the server. The server runs both the broker and the dashboard in one process.

```mermaid
sequenceDiagram
participant User as "Web Browser"
participant Dashboard as "HTTP/SSE Server"
participant Broker as "Embedded MQTT Broker"
participant Bridge as "MQTT Bridge Client"
participant Device as "ESP32 Firmware"
User->>Dashboard : GET / (dashboard HTML)
Dashboard-->>User : HTML + SSE stream /api/events
User->>Dashboard : POST /api/control {mode}
Dashboard->>Bridge : publish cmd topic
Bridge->>Broker : forward command
Broker->>Device : deliver command
Device->>Broker : publish telemetry/status
Broker->>Bridge : deliver message
Bridge->>Dashboard : update snapshot
Dashboard-->>User : push updated dashboard state
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [main.cpp:400-420](file://src/main.cpp#L400-L420)

## Detailed Component Analysis

### ESP32 Firmware
The firmware implements:
- System mode selection between configuration hotspot and normal scanning.
- Hardware serial connection to the UHF RFID reader with buffer limits and drain logic.
- Frame parsing and validation including header, type, command, parameter length, RSSI, PC, EPC, tag CRC, and frame checksum.
- Duplicate EPC filtering with TTL and slot rotation.
- MQTT client for telemetry, status, and command handling.
- Scan control states for idle, single pending, and multi-inventory modes.

```mermaid
flowchart TD
Start(["Boot"]) --> Probe["Probe RFID Module"]
Probe --> Mode{"Valid WiFi?"}
Mode --> |No| Portal["Start Config Portal"]
Mode --> |Yes| Connect["Connect to WiFi"]
Connect --> MqttInit["Initialize MQTT Client"]
MqttInit --> Loop["Main Loop"]
Loop --> ReadRFID["Read UART Frames"]
ReadRFID --> Validate["Validate Frame & EPC"]
Validate --> Filter{"Duplicate?"}
Filter --> |Yes| Drop["Drop Packet"]
Filter --> |No| Publish["Publish Telemetry"]
Publish --> Commands{"Command Received?"}
Commands --> |Single| DoSingle["Trigger Single Inventory"]
Commands --> |Multi| DoMulti["Start Multi Inventory"]
Commands --> |Idle| Stop["Stop Multi Inventory"]
DoSingle --> WaitAck["Wait Ack or Timeout"]
DoMulti --> Stream["Stream Notifications"]
Stop --> Idle["Return to Idle"]
WaitAck --> Loop
Stream --> Loop
```

**Diagram sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [main.cpp:56-149](file://src/main.cpp#L56-L149)
- [main.cpp:240-335](file://src/main.cpp#L240-L335)
- [main.cpp:490-697](file://src/main.cpp#L490-L697)
- [main.cpp:194-210](file://src/main.cpp#L194-L210)

**Section sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [main.cpp:56-149](file://src/main.cpp#L56-L149)
- [main.cpp:240-335](file://src/main.cpp#L240-L335)
- [main.cpp:490-697](file://src/main.cpp#L490-L697)
- [main.cpp:194-210](file://src/main.cpp#L194-L210)

### WiFi Configuration Portal
The firmware supports a configuration portal that creates an access point and allows saving SSID, password, and MQTT settings into persistent storage.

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
class ConfigPortal {
+startConfigPortal(config, onSaved) void
+loopConfigPortal() void
+stopConfigPortal() void
+isConfigPortalActive() bool
}
AppConfig <.. ConfigStore : "persisted"
ConfigPortal --> AppConfig : "reads/writes"
```

**Diagram sources**
- [app_config.h:26-57](file://src/app_config.h#L26-L57)
- [config_portal.h:12-34](file://src/config_portal.h#L12-L34)

**Section sources**
- [app_config.h:26-57](file://src/app_config.h#L26-L57)
- [config_portal.h:12-34](file://src/config_portal.h#L12-L34)

### Node.js Server
The server provides:
- Embedded MQTT broker listening on port 1883.
- HTTP server serving the dashboard and APIs.
- Server-Sent Events for real-time updates.
- Command publishing to devices with sequence numbers and retained messages.
- Tag deduplication, activity history, and statistics.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant HTTP as "HTTP Server"
participant SSE as "SSE Stream"
participant State as "In-Memory State"
participant Bridge as "MQTT Bridge"
participant Broker as "MQTT Broker"
participant Device as "ESP32"
Browser->>HTTP : GET /
HTTP-->>Browser : Dashboard HTML
Browser->>HTTP : GET /api/events
HTTP->>SSE : Open stream
SSE-->>Browser : Initial snapshot
Browser->>HTTP : POST /api/control {mode}
HTTP->>State : Update scanMode/singlePending/seq
HTTP->>Bridge : publish cmd topic
Bridge->>Broker : forward command
Broker->>Device : deliver command
Device->>Broker : publish telemetry/status
Broker->>Bridge : deliver message
Bridge->>State : handleEsp32Payload()
State->>SSE : broadcastSnapshot()
SSE-->>Browser : Push updated state
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)

**Section sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)

## Dependency Analysis
- ESP32 firmware depends on:
  - Arduino core and ESP32 WiFi.
  - PubSubClient for MQTT.
  - LiquidCrystal_I2C for LCD display.
  - ArduinoJson for payload formatting.
  - Internal modules app_config and config_portal.
- Node.js server depends on:
  - Aedes for embedded MQTT broker.
  - mqtt client library for bridge communication.
  - Standard Node.js http and net modules.

```mermaid
graph LR
FW["ESP32 Firmware<br/>main.cpp"] --> LibA["PubSubClient"]
FW --> LibB["ArduinoJson"]
FW --> LibC["LiquidCrystal_I2C"]
FW --> ModA["app_config.h"]
FW --> ModB["config_portal.h"]
SVR["Node.js Server<br/>server.js"] --> NPM1["aedes"]
SVR --> NPM2["mqtt"]
SVR --> STD["http/net"]
```

**Diagram sources**
- [platformio.ini:7-10](file://platformio.ini#L7-L10)
- [package.json:10-13](file://package.json#L10-L13)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [server.js:1-7](file://server.js#L1-L7)

**Section sources**
- [platformio.ini:7-10](file://platformio.ini#L7-L10)
- [package.json:10-13](file://package.json#L10-L13)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [server.js:1-7](file://server.js#L1-L7)

## Performance Considerations
- ESP32 side:
  - UART RX buffer size and drain limit prevent frame loss during heavy MQTT/LCD workloads.
  - Duplicate EPC filter reduces redundant telemetry while preserving new tag detection after TTL expiry.
  - Debug frame dumping is rate-limited to avoid blocking the main loop.
- Server side:
  - In-memory tag index and activity list are bounded by maximum tracked tags and activities.
  - Server-side dedupe window prevents repeated processing of the same EPC within a short interval.
  - SSE ping keeps long-lived connections alive across proxies.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and checks:
- No dashboard data:
  - Verify MQTT broker is running and ESP32 connects to the correct broker address and port.
  - Confirm telemetry and status topics match the expected base prefix and device ID.
- Commands not applied:
  - Ensure the device has connected at least once so the server knows the device ID.
  - Check command sequence and retained messages; the server increments sequence per command.
- Duplicate readings:
  - Adjust server-side dedupe window if too many legitimate reads are filtered.
  - On ESP32, verify EPC validation and duplicate TTL settings.
- WiFi configuration:
  - If the device cannot connect to WiFi, hold the BOOT button to enter configuration portal and save credentials.

**Section sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [main.cpp:240-335](file://src/main.cpp#L240-L335)
- [main.cpp:150-180](file://src/main.cpp#L150-L180)

## Conclusion
The RSV RFID Monitoring System integrates ESP32 firmware and a Node.js server to provide real-time UHF RFID tag monitoring through MQTT. It supports flexible scanning modes, a live dashboard, and easy WiFi configuration. The architecture separates concerns cleanly: the ESP32 handles hardware I/O and protocol validation, while the server manages messaging, persistence of runtime state, and user interaction. This design suits industrial asset tracking, inventory workflows, and educational projects requiring reliable, observable RFID data.

[No sources needed since this section summarizes without analyzing specific files]