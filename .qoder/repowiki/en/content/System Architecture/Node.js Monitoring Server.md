# Node.js Monitoring Server

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [config_portal.h](file://src/config_portal.h)
- [platformio.ini](file://platformio.ini)
- [package.json](file://package.json)
</cite>

## Update Summary
**Changes Made**
- Complete architectural shift from HTTP polling to MQTT messaging with embedded Aedes broker
- Added Server-Sent Events (SSE) for real-time dashboard updates
- Implemented new API endpoints (/api/events, /api/reset)
- Added comprehensive MQTT client bridge functionality
- Updated ESP32 firmware to use PubSubClient for MQTT communication
- Enhanced dependency management with aedes and mqtt packages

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
This project implements a Node.js monitoring server that receives telemetry from an ESP32-based UHF RFID reader using MQTT messaging with an embedded broker, and exposes a web dashboard for real-time monitoring and scan control via Server-Sent Events (SSE). The ESP32 firmware publishes heartbeat and tag read events to the MQTT broker, while the server processes these messages and pushes real-time updates to the dashboard through SSE.

The system consists of:
- A Node.js server with embedded Aedes MQTT broker and SSE-enabled dashboard UI
- An ESP32 Arduino sketch that reads RFID frames, manages WiFi, and communicates via MQTT
- Configuration stored on the ESP32 via NVS and a setup portal
- Real-time bidirectional communication through MQTT topics and SSE streams

## Project Structure
At a high level, the repository contains:
- `server.js`: Node.js server with embedded MQTT broker, SSE streaming, API endpoints, and data handling
- `src/main.cpp`: ESP32 firmware including WiFi, RFID parsing, LCD display, and MQTT communication
- `src/app_config.h` and `src/config_portal.h`: ESP32 configuration structures and setup portal interface
- `platformio.ini`: PlatformIO build configuration for the ESP32 environment
- `package.json`: Node.js dependencies including aedes MQTT broker and mqtt client

```mermaid
graph TB
subgraph "Node.js Server"
S["server.js"]
Broker["Aedes MQTT Broker<br/>Port 1883"]
Bridge["MQTT Bridge Client"]
SSE["SSE Stream<br/>/api/events"]
end
subgraph "ESP32 Firmware"
M["src/main.cpp"]
Cfg["src/app_config.h"]
Portal["src/config_portal.h"]
PubSub["PubSubClient"]
end
subgraph "Build Config"
PIO["platformio.ini"]
Pkg["package.json"]
end
Client["Browser Dashboard"] --> SSE
Client --> |HTTP| S
S --> |Publish Commands| Broker
Broker --> |Subscribe Telemetry| Bridge
Bridge --> |Process Messages| S
M --> |Publish Telemetry| Broker
M --> |Subscribe Commands| Broker
M --> PubSub
M --> Cfg
M --> Portal
PIO --> M
Pkg --> S
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [main.cpp:404-415](file://src/main.cpp#L404-L415)
- [main.cpp:1233-1248](file://src/main.cpp#L1233-L1248)
- [package.json:10-13](file://package.json#L10-L13)

**Section sources**
- [server.js:1-1404](file://server.js#L1-L1404)
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [app_config.h:1-41](file://src/app_config.h#L1-L41)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [platformio.ini:1-14](file://platformio.ini#L1-L14)
- [package.json:1-15](file://package.json#L1-L15)

## Core Components
- **Node.js Server with Embedded MQTT Broker**
  - Embedded Aedes MQTT broker listening on port 1883
  - SSE-enabled dashboard served at root path
  - MQTT bridge client for processing device messages
  - Endpoints for receiving telemetry, pushing commands, and real-time updates
  - In-memory state tracking for latest data, activity history, counters, and command sequencing
- **ESP32 Firmware with MQTT Client**
  - WiFi connection management and periodic heartbeats via MQTT
  - RFID frame parsing and validation
  - MQTT publishing of telemetry and status updates
  - MQTT subscription for receiving scan commands
  - Local LCD display updates and setup button handling

Key responsibilities:
- **Server**: Process MQTT telemetry, validate and deduplicate data, expose real-time updates via SSE, coordinate scan control through MQTT commands
- **Device**: Parse hardware frames, publish telemetry via MQTT, subscribe to commands, execute scans, update LCD

**Section sources**
- [server.js:1-1404](file://server.js#L1-L1404)
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)

## Architecture Overview
The architecture uses a message-driven model where the ESP32 publishes telemetry to an embedded MQTT broker, and the Node.js server acts as both a consumer and controller. The browser connects via SSE for real-time updates and uses HTTP for control commands.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Server as "Node.js Server"
participant Broker as "MQTT Broker"
participant Device as "ESP32 Firmware"
Browser->>Server : GET "/"
Server-->>Browser : Dashboard HTML
Browser->>Server : GET "/api/events"
Server-->>Browser : SSE Stream (text/event-stream)
Device->>Broker : Publish rsv/rfid/<device>/telemetry
Broker->>Server : Forward to bridge client
Server-->>Browser : Push snapshot via SSE
Browser->>Server : POST "/api/control" {mode}
Server->>Broker : Publish rsv/rfid/<device>/cmd
Broker->>Device : Forward command
Device->>Broker : Publish rsv/rfid/<device>/status
Broker->>Server : Status update
Server-->>Browser : Push status change via SSE
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [main.cpp:1233-1248](file://src/main.cpp#L1233-L1248)

## Detailed Component Analysis

### Node.js Server (server.js)
Responsibilities:
- Serve the dashboard UI with SSE support
- Start embedded Aedes MQTT broker on port 1883
- Manage MQTT bridge client for processing device messages
- Provide current state via SSE stream and REST endpoint
- Accept control commands via HTTP and publish via MQTT
- Handle real-time event broadcasting

Data flow highlights:
- MQTT telemetry normalization and event classification
- Duplicate suppression within a short time window
- Activity list capped to a fixed size
- Command sequence synchronization between dashboard and device
- SSE push notifications for real-time updates

Endpoints:
- GET `/` — Dashboard HTML with SSE integration
- GET `/api/events` — Server-Sent Events stream for real-time updates
- GET `/api/data` — Current state snapshot (fallback when SSE disconnected)
- POST `/api/control` — Send scan mode commands via MQTT
- POST `/api/reset` — Reset statistics and clear data

```mermaid
flowchart TD
Start(["Incoming Request"]) --> Route{"Route?"}
Route --> |"/"| ServeDashboard["Serve Dashboard HTML"]
Route --> |"/api/events"| StartSSE["Start SSE Stream"]
StartSSE --> Broadcast["Broadcast Snapshot"]
Route --> |"/api/data"| ReturnState["Return State + Activities"]
Route --> |"/api/control"| Control["Validate Mode<br/>Update Scan State<br/>Increment Seq<br/>Publish via MQTT"]
Control --> AckCtrl["ACK with new seq"]
Route --> |"/api/reset"| Reset["Reset Statistics<br/>Clear Data"]
AckCtrl --> End(["Response Sent"])
Reset --> End
Broadcast --> End
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)

Key implementation notes:
- JSON body reading enforces maximum payload size and validates structure
- Event classification defaults to heartbeat when no tag is present
- Single-scan acknowledgment logic ties device responses to pending commands
- Activity history is limited to a fixed number of entries
- SSE stream maintains persistent connections for real-time updates
- MQTT broker runs independently on port 1883 with bridge client connecting locally

**Section sources**
- [server.js:1-1404](file://server.js#L1-L1404)

### ESP32 Firmware (main.cpp)
Responsibilities:
- Initialize and manage WiFi, LCD, and RFID UART
- Connect to MQTT broker and establish subscriptions
- Parse incoming RFID frames with header, length, CRC, and end-byte checks
- Publish telemetry and heartbeats to MQTT broker
- Subscribe to and process scan commands from MQTT
- Handle single-scan timeouts and no-tag responses

```mermaid
flowchart TD
Init(["Setup"]) --> ConnectWiFi["Connect WiFi"]
ConnectWiFi --> ValidCfg{"Config Valid?"}
ValidCfg --> |Yes| EnterScan["Enter SCAN Mode"]
ValidCfg --> |No| EnterConfig["Enter CONFIG Portal"]
EnterScan --> ConnectMQTT["Connect MQTT Broker"]
ConnectMQTT --> Loop["Main Loop"]
EnterConfig --> LoopConfig["Config Portal Loop"]
Loop --> ReadRFID["Read UART Bytes"]
ReadRFID --> ParseBuffer["Parse Frames<br/>Header/CRC/End"]
ParseBuffer --> ProcessFrame["Process Frame"]
ProcessFrame --> PublishTelemetry["Publish MQTT Telemetry"]
PublishTelemetry --> CheckCmd["Check MQTT Commands"]
CheckCmd --> ApplyCmd["Apply Mode (idle/multi/single)"]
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
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:1233-1248](file://src/main.cpp#L1233-L1248)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

Key implementation notes:
- Frame parser validates header byte, parameter length, end byte, and checksum before processing
- Single inventory command is sent over UART; responses are parsed into EPC, RSSI, PC
- MQTT connection uses PubSubClient with automatic reconnection
- Scan modes are synchronized using a sequence number to avoid redundant operations
- Heartbeat and status updates published periodically via MQTT

**Section sources**
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)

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
- **Node.js server depends on**:
  - Built-in modules (`http`, `net`) for HTTP server and TCP socket handling
  - `aedes` package for embedded MQTT broker functionality
  - `mqtt` package for MQTT client bridge functionality
  - Serves static HTML/JS inline with SSE support
- **ESP32 firmware depends on**:
  - Arduino core and WiFi
  - PubSubClient for MQTT communication
  - LiquidCrystal_I2C for LCD
  - ArduinoJson for JSON parsing
  - Custom app_config and config_portal modules

```mermaid
graph LR
Server["server.js"] --> |MQTT| Broker["Aedes Broker"]
Broker --> |TCP| Device["main.cpp"]
Device --> WiFi["WiFi"]
Device --> PubSub["PubSubClient"]
Device --> LCD["LiquidCrystal_I2C"]
Device --> JSON["ArduinoJson"]
Device --> AppCfg["app_config.h"]
Device --> Portal["config_portal.h"]
Build["platformio.ini"] --> Device
Pkg["package.json"] --> Server
```

**Diagram sources**
- [server.js:1-1404](file://server.js#L1-L1404)
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [platformio.ini:1-14](file://platformio.ini#L1-L14)
- [package.json:10-13](file://package.json#L10-L13)

**Section sources**
- [server.js:1-1404](file://server.js#L1-L1404)
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [platformio.ini:1-14](file://platformio.ini#L1-L14)
- [package.json:1-15](file://package.json#L1-L15)

## Performance Considerations
- **Server-side deduplication** prevents duplicate tag events within a short window, reducing noise and UI churn
- **Activity list is capped** to a fixed size to bound memory usage
- **Maximum request body size** is enforced to protect against oversized payloads
- **Device-side frame parsing** validates lengths and checksums to avoid processing malformed data
- **MQTT QoS levels** ensure reliable message delivery without excessive overhead
- **SSE keep-alive pings** maintain persistent connections through proxies and firewalls
- **Polling intervals** for commands and heartbeats are bounded to limit network overhead
- **Embedded broker** eliminates external dependencies and reduces latency

## Troubleshooting Guide
Common issues and resolutions:
- **No data in dashboard**
  - Ensure ESP32 can reach the configured MQTT broker URL
  - Verify MQTT broker is running on port 1883
  - Check MQTT topic format: `rsv/rfid/<device>/telemetry`
  - Verify SSE connection is established and not blocked by firewall
- **Commands not applied**
  - Confirm MQTT command topic: `rsv/rfid/<device>/cmd`
  - Validate device command sequence matches server sequence
  - Check MQTT broker logs for connection issues
- **Duplicate tags appearing**
  - Review server deduplication window and ensure timestamps are consistent
  - Check MQTT message ordering and QoS settings
- **Invalid JSON or large payloads**
  - Check request body size and JSON structure; server rejects invalid inputs
  - Verify MQTT payload size limits

Operational tips:
- Use serial logs on ESP32 to inspect WiFi status, MQTT codes, and frame parsing details
- Monitor server console for MQTT connections, command sequences, and duplicate detections
- Check MQTT broker logs for client connections and message routing
- Reset configuration via setup portal if WiFi credentials or MQTT broker URL change
- Verify SSE stream is working by checking browser developer tools Network tab

**Section sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [main.cpp:1233-1248](file://src/main.cpp#L1233-L1248)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

## Conclusion
The Node.js monitoring server with embedded MQTT broker and ESP32 firmware form a cohesive system for real-time RFID monitoring and control. The server processes MQTT telemetry, provides real-time updates via SSE, and coordinates scan modes through MQTT commands, while the device reliably parses hardware frames, communicates via MQTT, and applies server-driven commands. With clear MQTT topics, robust validation, bounded data structures, and real-time streaming, the system balances responsiveness with resource constraints suitable for embedded environments while providing modern web capabilities through SSE.