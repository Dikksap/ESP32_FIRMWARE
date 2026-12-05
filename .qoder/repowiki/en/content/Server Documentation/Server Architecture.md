# Server Architecture

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [package.json](file://package.json)
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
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
This document describes the server architecture for a Node.js dashboard and embedded MQTT broker that monitors ESP32 UHF RFID readers. The system runs an HTTP server on port 3000 and an embedded MQTT broker on port 1883 within the same process. ESP32 devices publish telemetry and status over MQTT, while the dashboard consumes real-time updates via Server-Sent Events (SSE) and REST endpoints. Commands from the dashboard are published back to devices through MQTT.

Key goals:
- Explain the dual-port architecture (HTTP 3000, MQTT 1883).
- Detail server initialization, configuration via environment variables, and component relationships.
- Describe data flow between MQTT broker and HTTP endpoints.
- Outline integration patterns with ESP32 devices.
- Address memory management, connection handling, and performance considerations for production.

## Project Structure
The repository contains:
- A Node.js server entry point implementing both HTTP and MQTT services.
- An ESP32 firmware module that connects to the MQTT broker and publishes telemetry/status.
- Configuration files for the Node.js project and PlatformIO build.

```mermaid
graph TB
subgraph "Node.js Process"
HTTP["HTTP Server<br/>Port 3000"]
SSE["SSE Stream<br/>/api/events"]
API["REST Endpoints<br/>/api/data, /api/control, /api/reset"]
Broker["Embedded MQTT Broker<br/>Aedes on Port 1883"]
Bridge["MQTT Bridge Client<br/>Local Loopback"]
State["In-Memory State<br/>Latest Data, Tag Index, Activities"]
end
subgraph "ESP32 Devices"
Device["ESP32 Firmware<br/>PubSubClient"]
end
Browser["Web Dashboard"] --> HTTP
Browser --> SSE
Browser --> API
Device --> |Publish Telemetry/Status| Broker
Bridge --> |Subscribe Telemetry/Status| Broker
Bridge --> |Publish Commands| Broker
Broker --> Bridge
Bridge --> State
State --> SSE
State --> API
```

**Diagram sources**
- [server.js:1-1404](file://server.js#L1-L1404)
- [main.cpp:1-800](file://src/main.cpp#L1-L800)

**Section sources**
- [server.js:1-1404](file://server.js#L1-L1404)
- [package.json:1-15](file://package.json#L1-L15)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Core Components
- Embedded MQTT Broker: Uses Aedes to create an in-process broker listening on port 1883.
- HTTP Server: Native Node.js http module serves the dashboard HTML, REST endpoints, and SSE stream.
- MQTT Bridge: A local mqtt client connects to the embedded broker to subscribe to device topics and publish commands.
- In-Memory State: Tracks latest telemetry, unique tag index, activity history, counters, and command state.
- Dashboard UI: Embedded HTML/JS fetches data via REST and subscribes to SSE for live updates.

Configuration highlights:
- Ports are configurable via environment variables PORT and MQTT_PORT; defaults are 3000 and 1883 respectively.
- Topic base is rsv/rfid; device-specific topics follow rsv/rfid/<device>/telemetry, status, cmd.

**Section sources**
- [server.js:1-1404](file://server.js#L1-L1404)
- [package.json:1-15](file://package.json#L1-L15)

## Architecture Overview
The system uses a dual-port design:
- HTTP on port 3000 serves the dashboard and APIs.
- MQTT on port 1883 handles device communication.

Data flows:
- ESP32 publishes telemetry and status to the broker.
- The bridge subscribes to these topics, updates in-memory state, and pushes snapshots to SSE clients.
- Dashboard requests can poll REST endpoints or receive live updates via SSE.
- Dashboard control commands are published to the broker for the target device.

```mermaid
sequenceDiagram
participant Dev as "ESP32 Device"
participant Broker as "Embedded MQTT Broker"
participant Bridge as "MQTT Bridge Client"
participant State as "In-Memory State"
participant SSE as "SSE Stream"
participant API as "REST Endpoints"
participant Browser as "Web Dashboard"
Dev->>Broker : Publish telemetry/status
Broker-->>Bridge : Deliver message
Bridge->>State : Update latest data, tag index, activities
State->>SSE : Broadcast snapshot
SSE-->>Browser : EventSource push
Browser->>API : GET /api/data (fallback)
API-->>Browser : JSON snapshot
Browser->>API : POST /api/control (mode/single/multi/idle)
API->>Bridge : Publish command to device topic
Bridge->>Broker : Publish command
Broker-->>Dev : Command received
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1361-1395](file://server.js#L1361-L1395)

## Detailed Component Analysis

### Embedded MQTT Broker (Aedes)
Responsibilities:
- Create and listen on port 1883 using net.createServer with Aedes handle.
- Track connected clients and their remote addresses.
- Provide error handling for broker-level errors.

Initialization:
- Asynchronously creates the broker instance.
- Starts the TCP listener and logs readiness.
- Subscribes to device topics via the bridge after connecting.

```mermaid
flowchart TD
Start(["startMqttBroker"]) --> CreateBroker["Create Aedes Broker"]
CreateBroker --> Listen["net.createServer(broker.handle)"]
Listen --> OnError{"Broker Error?"}
OnError --> |Yes| LogErr["Log error"]
OnError --> |No| Ready["Listening on MQTT_PORT"]
Ready --> ClientEvents["client/clientDisconnect handlers"]
ClientEvents --> TrackAddr["Map clientId -> remoteAddress"]
```

**Diagram sources**
- [server.js:1088-1124](file://server.js#L1088-L1124)

**Section sources**
- [server.js:1088-1124](file://server.js#L1088-L1124)

### MQTT Bridge (Local Client)
Responsibilities:
- Connects to the embedded broker via loopback address.
- Subscribes to telemetry and status topics for all devices.
- Routes incoming messages to telemetry or status handlers.
- Publishes commands to device topics with QoS 1 and retain flag.

Connection lifecycle:
- On connect, subscribes to wildcard topics and broadcasts initial snapshot.
- On message, parses topic segments to determine device and kind (telemetry/status).
- On error/offline, logs warnings and allows automatic reconnection.

```mermaid
sequenceDiagram
participant Bridge as "MQTT Bridge"
participant Broker as "Embedded Broker"
participant Handlers as "Telemetry/Status Handlers"
participant State as "In-Memory State"
Bridge->>Broker : Connect (clientId, keepalive, reconnectPeriod)
Broker-->>Bridge : Connected
Bridge->>Broker : Subscribe rsv/rfid/+/telemetry, rsv/rfid/+/status
Broker-->>Bridge : Subscribe ACK
Bridge->>Handlers : Route message by topic kind
Handlers->>State : Update latest data, counters, dedupe
State->>Bridge : Broadcast snapshot (via SSE)
```

**Diagram sources**
- [server.js:1130-1200](file://server.js#L1130-L1200)
- [server.js:1043-1082](file://server.js#L1043-L1082)

**Section sources**
- [server.js:1130-1200](file://server.js#L1130-L1200)
- [server.js:1043-1082](file://server.js#L1043-L1082)

### HTTP Server and REST Endpoints
Responsibilities:
- Serve the dashboard HTML at root path.
- Expose REST endpoints:
  - GET /api/data returns a JSON snapshot.
  - POST /api/control accepts mode (single/multi/idle) and publishes commands.
  - POST /api/reset clears statistics and resets in-memory structures.
- Manage SSE connections for real-time updates.

Request handling:
- JSON body parsing with size limits and validation.
- Command sequencing and idempotency via seq field.
- Immediate broadcast of updated snapshot after state changes.

```mermaid
flowchart TD
Req(["HTTP Request"]) --> Route{"URL Match"}
Route --> |GET /| ServeHTML["Serve Dashboard HTML"]
Route --> |GET /api/events| OpenSSE["Open SSE Stream"]
Route --> |GET /api/data| Snapshot["Return JSON Snapshot"]
Route --> |POST /api/control| ParseBody["Parse JSON Body"]
ParseBody --> ValidateMode{"Mode Valid?"}
ValidateMode --> |single| SetSingle["Set singlePending"]
ValidateMode --> |multi| SetMulti["Set scanMode multi"]
ValidateMode --> |idle| SetIdle["Set scanMode idle"]
ValidateMode --> |Invalid| Err400["Return 400"]
SetSingle --> PublishCmd["publishCommand()"]
SetMulti --> PublishCmd
SetIdle --> PublishCmd
PublishCmd --> Broadcast["broadcastSnapshot()"]
Route --> |POST /api/reset| ResetStats["Reset counters and arrays"]
ResetStats --> Broadcast
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)

**Section sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)

### In-Memory State and Deduplication
Responsibilities:
- Maintain latest telemetry snapshot including device info, RSSI, PC, raw frame, timestamps.
- Track unique tags with counts, last seen times, and RSSI values.
- Maintain a bounded activity list of recent reads.
- Implement per-EPC deduplication within a time window to avoid duplicate processing.

Deduplication logic:
- For each EPC, check if it was seen within SERVER_DEDUPE_MS.
- If duplicate, increment duplicate counter and log periodically.
- If new or expired, update tag index and prepend activity entry.

Memory management:
- Cap tracked tags at MAX_TRACKED_TAGS; evict oldest based on lastSeenMs.
- Limit activities to MAX_ACTIVITIES; drop oldest when exceeded.

```mermaid
flowchart TD
Entry(["handleEsp32Payload"]) --> Normalize["Normalize fields (deviceId, rfid, event)"]
Normalize --> BuildSnapshot["Build latestData object"]
BuildSnapshot --> CheckEpc{"Has EPC?"}
CheckEpc --> |Yes| DedupeCheck["Check tagIndex for EPC within window"]
DedupeCheck --> IsDup{"Duplicate?"}
IsDup --> |Yes| IncDup["Increment duplicateReads"]
IsDup --> |No| UpdateTag["Update or insert tag entry"]
UpdateTag --> AddActivity["Prepend activity entry"]
AddActivity --> TrimActivities["Trim to MAX_ACTIVITIES"]
CheckEpc --> |No| HandleOther["Handle heartbeat/single_done"]
IncDup --> Broadcast["broadcastSnapshot()"]
TrimActivities --> Broadcast
HandleOther --> Broadcast
```

**Diagram sources**
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:801-887](file://server.js#L801-L887)

**Section sources**
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:801-887](file://server.js#L801-L887)

### ESP32 Integration Patterns
Responsibilities:
- Connect to WiFi and establish MQTT client using PubSubClient.
- Configure topics based on AppConfig (topicBase, host, port).
- Publish telemetry frames containing EPC, RSSI, PC, and metadata.
- Publish status heartbeat and respond to commands from the server.

Configuration persistence:
- AppConfig stores SSID, password, MQTT host/port/user/password, and topicBase.
- ConfigStore persists settings to NVS and supports migration from legacy HTTP URL.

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
+load(AppConfig& config) bool
+save(const AppConfig& config) bool
+clear() void
}
class MainFirmware {
+WiFiClient mqttNet
+PubSubClient mqtt
+String deviceId
+String telemetryTopic
+String statusTopic
+String commandTopic
+publishTelemetry(...)
+applyServerCommand(...)
}
AppConfig <.. ConfigStore : "persist/load"
MainFirmware --> AppConfig : "uses"
MainFirmware --> ConfigStore : "reads/writes"
```

**Diagram sources**
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [main.cpp:1-800](file://src/main.cpp#L1-L800)

**Section sources**
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [main.cpp:1-800](file://src/main.cpp#L1-L800)

## Dependency Analysis
External dependencies:
- Aedes: Provides the embedded MQTT broker functionality.
- mqtt: Provides the client used by the bridge to communicate with the broker.

Internal coupling:
- HTTP server depends on in-memory state for snapshots and SSE broadcasting.
- MQTT bridge depends on broker availability and topic conventions.
- State management is centralized and shared across handlers and broadcasters.

```mermaid
graph LR
Aedes["aedes"] --> Broker["Embedded Broker"]
MqttLib["mqtt"] --> Bridge["MQTT Bridge Client"]
Broker --> Bridge
Bridge --> State["In-Memory State"]
State --> HTTP["HTTP Server"]
HTTP --> SSE["SSE Stream"]
HTTP --> API["REST Endpoints"]
```

**Diagram sources**
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:1-1404](file://server.js#L1-L1404)

**Section sources**
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:1-1404](file://server.js#L1-L1404)

## Performance Considerations
- Memory Management:
  - Tag index capped at MAX_TRACKED_TAGS; oldest entries evicted based on lastSeenMs.
  - Activity list capped at MAX_ACTIVITIES; oldest entries dropped when exceeded.
  - Duplicate detection uses a time window to reduce redundant processing.
- Connection Handling:
  - SSE connections maintained in a Set; closed connections removed automatically.
  - MQTT bridge uses keepalive and reconnectPeriod for resilience.
- Throughput:
  - JSON body size limited to MAX_BODY_SIZE to prevent large payloads.
  - Deduplication reduces unnecessary state updates and broadcasts.
- Production Deployment:
  - Use reverse proxy buffering disabled for SSE (X-Accel-Buffering: no).
  - Ensure ports are not conflicting; process exits on server error.
  - Monitor logs for broker errors, bridge offline events, and duplicate read spikes.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Broker not starting:
  - Check MQTT_PORT binding and ensure no other service occupies port 1883.
  - Review broker error logs for network issues.
- Bridge cannot connect:
  - Verify loopback connectivity and broker readiness before bridge starts.
  - Inspect bridge error and offline logs.
- Dashboard not receiving updates:
  - Confirm SSE endpoint is open and ping interval is active.
  - Ensure state is being updated by MQTT messages.
- Commands not reaching devices:
  - Validate deviceId presence and topic construction.
  - Check command sequence and device acknowledgment.

Operational tips:
- Use /api/reset to clear statistics when diagnosing duplicate reads.
- Monitor uniqueTagCount and duplicateReads to assess deduplication effectiveness.
- Log levels include warnings for bridge offline and errors for JSON parsing failures.

**Section sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1361-1395](file://server.js#L1361-L1395)

## Conclusion
The server architecture integrates an embedded MQTT broker and an HTTP dashboard within a single Node.js process. It provides real-time monitoring of ESP32 RFID readers through MQTT telemetry and status, with live updates delivered via SSE and REST endpoints. Configuration is flexible via environment variables and persistent storage on the ESP32 side. Careful attention to memory limits, deduplication, and connection handling ensures robust operation suitable for production environments.

[No sources needed since this section summarizes without analyzing specific files]