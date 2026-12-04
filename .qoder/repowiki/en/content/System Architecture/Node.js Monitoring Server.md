# Node.js Monitoring Server

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [config_portal.h](file://src/config_portal.h)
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
This project implements a Node.js monitoring server that receives telemetry from an ESP32-based UHF RFID reader and exposes a web dashboard for real-time monitoring and scan control. The ESP32 firmware periodically sends heartbeat and tag read events to the server, while the server polls the device for scan commands and relays user actions from the dashboard back to the device.

The system consists of:
- A Node.js HTTP server with an embedded dashboard UI
- An ESP32 Arduino sketch that reads RFID frames, manages WiFi, and communicates with the server
- Configuration stored on the ESP32 via NVS and a setup portal

## Project Structure
At a high level, the repository contains:
- `server.js`: Node.js HTTP server, dashboard HTML/JS, API endpoints, and data handling
- `src/main.cpp`: ESP32 firmware including WiFi, RFID parsing, LCD display, and server communication
- `src/app_config.h` and `src/config_portal.h`: ESP32 configuration structures and setup portal interface
- `platformio.ini`: PlatformIO build configuration for the ESP32 environment

```mermaid
graph TB
subgraph "Node.js Server"
S["server.js"]
end
subgraph "ESP32 Firmware"
M["src/main.cpp"]
Cfg["src/app_config.h"]
Portal["src/config_portal.h"]
end
subgraph "Build Config"
PIO["platformio.ini"]
end
Client["Browser Dashboard"] --> S
S --> |POST /api/esp32| S
S --> |GET /api/data| Client
S --> |POST /api/control| S
S --> |GET /api/esp32/command| S
M --> |HTTP POST JSON| S
M --> |HTTP GET command| S
M --> Cfg
M --> Portal
PIO --> M
```

**Diagram sources**
- [server.js:691-866](file://server.js#L691-L866)
- [main.cpp:337-587](file://src/main.cpp#L337-L587)
- [app_config.h:18-38](file://src/app_config.h#L18-L38)
- [config_portal.h:12-33](file://src/config_portal.h#L12-L33)
- [platformio.ini:1-14](file://platformio.ini#L1-L14)

**Section sources**
- [server.js:1-866](file://server.js#L1-L866)
- [main.cpp:1-1419](file://src/main.cpp#L1-L1419)
- [app_config.h:1-41](file://src/app_config.h#L1-L41)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [platformio.ini:1-14](file://platformio.ini#L1-L14)

## Core Components
- Node.js HTTP server
  - Embedded dashboard served at root path
  - Endpoints for receiving ESP32 payloads, polling commands, and controlling scan modes
  - In-memory state tracking for latest data, activity history, counters, and command sequencing
- ESP32 firmware
  - WiFi connection management and periodic heartbeats
  - RFID frame parsing and validation
  - Command polling and application of server-driven scan modes (idle, multi, single)
  - Local LCD display updates and setup button handling

Key responsibilities:
- Server: receive, validate, deduplicate, and expose RFID telemetry; coordinate scan control
- Device: parse hardware frames, send telemetry, poll commands, execute scans, update LCD

**Section sources**
- [server.js:1-866](file://server.js#L1-L866)
- [main.cpp:1-1419](file://src/main.cpp#L1-L1419)

## Architecture Overview
The architecture uses a simple client-server model where the ESP32 is a data producer and the Node.js server is both a consumer and controller. The browser acts as a control plane through the dashboard.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Server as "Node.js Server"
participant Device as "ESP32 Firmware"
Browser->>Server : GET "/"
Server-->>Browser : Dashboard HTML
Browser->>Server : GET "/api/data"
Server-->>Browser : {online, rfid, activities, ...}
Device->>Server : POST "/api/esp32" {device,status,counter,rfid,rssi,pc,raw,event,scan,cmdSeq}
Server-->>Device : {success,message,event,scan,seq,rfid_received}
Browser->>Server : POST "/api/control" {mode}
Server-->>Browser : {success,mode,single,seq,message}
Device->>Server : GET "/api/esp32/command"
Server-->>Device : {mode,single,seq}
```

**Diagram sources**
- [server.js:691-866](file://server.js#L691-L866)
- [main.cpp:337-587](file://src/main.cpp#L337-L587)

## Detailed Component Analysis

### Node.js Server (server.js)
Responsibilities:
- Serve the dashboard UI
- Accept ESP32 telemetry via POST
- Provide current state via GET
- Accept control commands via POST
- Polling endpoint for device command retrieval

Data flow highlights:
- Telemetry normalization and event classification
- Duplicate suppression within a short time window
- Activity list capped to a fixed size
- Command sequence synchronization between dashboard and device

Endpoints:
- GET `/` — Dashboard HTML
- GET `/api/data` — Current state and recent activities
- POST `/api/esp32` — Receive telemetry from ESP32
- GET `/api/esp32/command` — Device polls for scan commands
- POST `/api/control` — Dashboard controls scan mode

```mermaid
flowchart TD
Start(["Incoming Request"]) --> Route{"Route?"}
Route --> |"/"| ServeDashboard["Serve Dashboard HTML"]
Route --> |"/api/data"| ReturnState["Return State + Activities"]
Route --> |"/api/esp32"| ReadBody["Read JSON Body"]
ReadBody --> Normalize["Normalize Fields<br/>Classify Event"]
Normalize --> Dedupe{"Duplicate Tag?"}
Dedupe --> |Yes| Ignore["Ignore & ACK"]
Dedupe --> |No| Update["Update Latest Data<br/>Append Activity"]
Update --> Ack["ACK with event, seq, scan"]
Route --> |"/api/control"| Control["Validate Mode<br/>Update Scan State<br/>Increment Seq"]
Control --> AckCtrl["ACK with new seq"]
Route --> |"/api/esp32/command"| CmdPoll["Return mode, single, seq"]
Ack --> End(["Response Sent"])
AckCtrl --> End
CmdPoll --> End
Ignore --> End
```

**Diagram sources**
- [server.js:438-550](file://server.js#L438-L550)
- [server.js:556-689](file://server.js#L556-L689)
- [server.js:691-866](file://server.js#L691-L866)

Key implementation notes:
- JSON body reading enforces maximum payload size and validates structure
- Event classification defaults to heartbeat when no tag is present
- Single-scan acknowledgment logic ties device responses to pending commands
- Activity history is limited to a fixed number of entries

**Section sources**
- [server.js:1-866](file://server.js#L1-L866)

### ESP32 Firmware (main.cpp)
Responsibilities:
- Initialize and manage WiFi, LCD, and RFID UART
- Parse incoming RFID frames with header, length, CRC, and end-byte checks
- Send telemetry and heartbeats to the server
- Poll for commands and apply scan modes
- Handle single-scan timeouts and no-tag responses

```mermaid
flowchart TD
Init(["Setup"]) --> ConnectWiFi["Connect WiFi"]
ConnectWiFi --> ValidCfg{"Config Valid?"}
ValidCfg --> |Yes| EnterScan["Enter SCAN Mode"]
ValidCfg --> |No| EnterConfig["Enter CONFIG Portal"]
EnterScan --> Loop["Main Loop"]
EnterConfig --> LoopConfig["Config Portal Loop"]
Loop --> ReadRFID["Read UART Bytes"]
ReadRFID --> ParseBuffer["Parse Frames<br/>Header/CRC/End"]
ParseBuffer --> ProcessFrame["Process Frame"]
ProcessFrame --> SendTelemetry["Send Heartbeat or Tag Event"]
SendTelemetry --> PollCmd["Poll Server Command"]
PollCmd --> ApplyCmd["Apply Mode (idle/multi/single)"]
ApplyCmd --> ExecuteScan{"Mode?"}
ExecuteScan --> |Multi| PeriodicScan["Periodic Inventory"]
ExecuteScan --> |Single| SingleScan["Start Single Scan"]
SingleScan --> Timeout{"Timeout?"}
Timeout --> |Yes| FinishSingle["Finish Single (no tag)"]
Timeout --> |No| WaitTag["Wait for Tag"]
PeriodicScan --> Loop
FinishSingle --> Loop
WaitTag --> Loop
```

**Diagram sources**
- [main.cpp:1273-1332](file://src/main.cpp#L1273-L1332)
- [main.cpp:1338-1419](file://src/main.cpp#L1338-L1419)
- [main.cpp:847-937](file://src/main.cpp#L847-L937)
- [main.cpp:337-587](file://src/main.cpp#L337-L587)

Key implementation notes:
- Frame parser validates header byte, parameter length, end byte, and checksum before processing
- Single inventory command is sent over UART; responses are parsed into EPC, RSSI, PC
- Command polling respects intervals and handles JSON deserialization errors
- Scan modes are synchronized using a sequence number to avoid redundant operations

**Section sources**
- [main.cpp:1-1419](file://src/main.cpp#L1-L1419)

### Configuration and Setup Portal (app_config.h, config_portal.h)
Responsibilities:
- Define configuration structure and limits
- Provide NVS load/save/clear interfaces
- Expose setup portal start/stop and loop functions
- Define AP SSID, password, and IP constants

```mermaid
classDiagram
class AppConfig {
+String ssid
+String wifiPassword
+String serverUrl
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
- [app_config.h:18-38](file://src/app_config.h#L18-L38)
- [config_portal.h:12-33](file://src/config_portal.h#L12-L33)

**Section sources**
- [app_config.h:1-41](file://src/app_config.h#L1-L41)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)

## Dependency Analysis
- Node.js server depends only on built-in modules (`http`) and serves static HTML/JS inline
- ESP32 firmware depends on:
  - Arduino core and WiFi
  - HTTPClient for server communication
  - LiquidCrystal_I2C for LCD
  - ArduinoJson for JSON parsing
  - Custom app_config and config_portal modules

```mermaid
graph LR
Server["server.js"] --> |HTTP| Device["main.cpp"]
Device --> WiFi["WiFi"]
Device --> HTTPClient["HTTPClient"]
Device --> LCD["LiquidCrystal_I2C"]
Device --> JSON["ArduinoJson"]
Device --> AppCfg["app_config.h"]
Device --> Portal["config_portal.h"]
Build["platformio.ini"] --> Device
```

**Diagram sources**
- [server.js:1-866](file://server.js#L1-L866)
- [main.cpp:1-1419](file://src/main.cpp#L1-L1419)
- [platformio.ini:1-14](file://platformio.ini#L1-L14)

**Section sources**
- [server.js:1-866](file://server.js#L1-L866)
- [main.cpp:1-1419](file://src/main.cpp#L1-L1419)
- [platformio.ini:1-14](file://platformio.ini#L1-L14)

## Performance Considerations
- Server-side deduplication prevents duplicate tag events within a short window, reducing noise and UI churn
- Activity list is capped to a fixed size to bound memory usage
- Maximum request body size is enforced to protect against oversized payloads
- Device-side frame parsing validates lengths and checksums to avoid processing malformed data
- Polling intervals for commands and heartbeats are bounded to limit network overhead

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- No data in dashboard
  - Ensure ESP32 can reach the configured server URL
  - Verify POST `/api/esp32` returns success
  - Check offline timeout threshold and last seen timestamps
- Commands not applied
  - Confirm GET `/api/esp32/command` returns updated mode and sequence
  - Validate device command sequence matches server sequence
- Duplicate tags appearing
  - Review server deduplication window and ensure timestamps are consistent
- Invalid JSON or large payloads
  - Check request body size and JSON structure; server rejects invalid inputs

Operational tips:
- Use serial logs on ESP32 to inspect WiFi status, HTTP codes, and frame parsing details
- Monitor server console for command sequences and duplicate detections
- Reset configuration via setup portal if WiFi credentials or server URL change

**Section sources**
- [server.js:438-550](file://server.js#L438-L550)
- [server.js:556-689](file://server.js#L556-L689)
- [main.cpp:337-587](file://src/main.cpp#L337-L587)
- [main.cpp:847-937](file://src/main.cpp#L847-L937)

## Conclusion
The Node.js monitoring server and ESP32 firmware form a cohesive system for real-time RFID monitoring and control. The server normalizes and exposes telemetry while coordinating scan modes, and the device reliably parses hardware frames, communicates over HTTP, and applies server-driven commands. With clear endpoints, robust validation, and bounded data structures, the system balances responsiveness with resource constraints suitable for embedded environments.

[No sources needed since this section summarizes without analyzing specific files]