# Server Documentation

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [package.json](file://package.json)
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
This document describes the Node.js server that powers the RSV RFID dashboard and embedded MQTT broker. The server:
- Hosts an embedded MQTT broker using Aedes for ESP32 telemetry and control.
- Serves a single-page dashboard with live updates via Server-Sent Events (SSE).
- Exposes REST endpoints for data, control commands, and statistics reset.
- Implements a statistics engine for tag deduplication, activity tracking, and counter management.

The system is designed to be simple to deploy on a workstation or edge machine where ESP32 devices publish MQTT messages and the browser consumes real-time updates.

## Project Structure
At runtime, the project consists primarily of:
- A single Node.js entry point that embeds the HTTP server, MQTT broker, bridge client, dashboard HTML/JS/CSS, and all business logic.
- A package manifest declaring dependencies for the MQTT broker and client.

```mermaid
graph TB
A["Node Process"] --> B["HTTP Server<br/>REST + SSE + Dashboard"]
A --> C["Embedded MQTT Broker<br/>Aedes"]
A --> D["MQTT Bridge Client<br/>Local Connection"]
D --> C
E["ESP32 Devices"] --> C
F["Browser Dashboard"] --> B
```

**Diagram sources**
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [server.js:1130-1200](file://server.js#L1130-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

**Section sources**
- [server.js:1-23](file://server.js#L1-L23)
- [package.json:1-15](file://package.json#L1-L15)

## Core Components
- Embedded MQTT Broker: Created with Aedes and exposed over TCP for ESP32 clients.
- MQTT Bridge Client: Connects to the local broker to subscribe to device telemetry and status topics.
- HTTP Server: Serves the dashboard, provides REST endpoints, and streams live snapshots via SSE.
- Statistics Engine: Tracks total packets, reads, duplicates, unique tags, and recent activities; enforces deduplication windows and limits.
- Control Pipeline: Accepts scan mode commands from the dashboard, publishes them to devices, and tracks command sequence and results.

Key responsibilities are implemented within the single server file, keeping deployment straightforward while maintaining clear separation of concerns through functions and modules.

**Section sources**
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [server.js:1130-1200](file://server.js#L1130-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1003-1037](file://server.js#L1003-L1037)

## Architecture Overview
The server integrates three subsystems:
- MQTT Broker: Listens on a configurable port for ESP32 connections.
- MQTT Bridge: Subscribes to telemetry and status topics, translates messages into internal state.
- HTTP/SSE: Serves the dashboard UI, exposes REST APIs, and pushes live snapshots to connected browsers.

```mermaid
sequenceDiagram
participant ESP as "ESP32 Device"
participant Broker as "Embedded MQTT Broker"
participant Bridge as "MQTT Bridge Client"
participant State as "Server State & Stats"
participant HTTP as "HTTP Server"
participant Browser as "Dashboard Browser"
ESP->>Broker : Publish telemetry/status
Broker-->>Bridge : Deliver message
Bridge->>State : handleMqttTelemetry / handleMqttStatus
State->>State : Update latestData, counters, dedupe, activities
State->>HTTP : broadcastSnapshot()
Browser->>HTTP : GET /api/events (SSE)
HTTP-->>Browser : data : snapshot JSON
Browser->>HTTP : GET /api/data (fallback)
HTTP-->>Browser : JSON snapshot
Browser->>HTTP : POST /api/control {mode}
HTTP->>State : publishCommand()
State->>Broker : Publish cmd topic
Broker-->>ESP : Command delivery
```

**Diagram sources**
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [server.js:1130-1200](file://server.js#L1130-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1003-1037](file://server.js#L1003-L1037)

## Detailed Component Analysis

### Embedded MQTT Broker
- Uses Aedes to create an in-process broker.
- Starts a TCP server bound to a configurable port.
- Tracks client addresses by clientId for later IP resolution in telemetry processing.
- Logs connection and disconnection events.

```mermaid
flowchart TD
Start(["startMqttBroker"]) --> CreateBroker["Create Aedes broker"]
CreateBroker --> ListenTCP["Start TCP listener on MQTT_PORT"]
ListenTCP --> OnClient["On client connect:<br/>store remoteAddress by clientId"]
ListenTCP --> OnDisconnect["On client disconnect:<br/>remove address mapping"]
OnClient --> End(["Broker ready"])
OnDisconnect --> End
```

**Diagram sources**
- [server.js:1088-1124](file://server.js#L1088-L1124)

**Section sources**
- [server.js:1088-1124](file://server.js#L1088-L1124)

### MQTT Bridge and Topic Routing
- Connects to the local broker as a bridge client.
- Subscribes to telemetry and status topics for all devices using wildcard patterns.
- Parses topic segments to determine device identifier and message kind.
- Routes telemetry to payload handler and status to status handler.

```mermaid
flowchart TD
BridgeStart(["startMqttBridge"]) --> Connect["Connect to mqtt://127.0.0.1:MQTT_PORT"]
Connect --> Subscribe["Subscribe to telemetry/status wildcards"]
Subscribe --> OnMessage["On message:<br/>parse topic -> device, kind"]
OnMessage --> |kind=telemetry| Telemetry["handleMqttTelemetry(device, payload)"]
OnMessage --> |kind=status| Status["handleMqttStatus(device, payload)"]
Telemetry --> Broadcast["broadcastSnapshot()"]
Status --> Broadcast
```

**Diagram sources**
- [server.js:1130-1200](file://server.js#L1130-L1200)

**Section sources**
- [server.js:1130-1200](file://server.js#L1130-L1200)

### HTTP Server and REST Endpoints
- Serves the embedded dashboard at root path.
- Provides REST endpoints:
  - GET /api/data: Returns current snapshot.
  - POST /api/control: Accepts scan mode commands.
  - POST /api/reset: Resets counters and tracked tags.
- Streams live snapshots via SSE at GET /api/events.

```mermaid
flowchart TD
Request(["Incoming HTTP Request"]) --> Route{"Route?"}
Route --> |GET /| ServeDashboard["Serve embedded HTML"]
Route --> |GET /api/events| OpenSSE["Open SSE stream<br/>send initial snapshot"]
Route --> |GET /api/data| ReturnSnapshot["Return JSON snapshot"]
Route --> |POST /api/control| ParseBody["Parse JSON body"]
ParseBody --> ValidateMode{"Valid mode?"}
ValidateMode --> |single/multi/idle| UpdateState["Update scanMode/singlePending/commandSeq"]
UpdateState --> PublishCmd["publishCommand()"]
PublishCmd --> SendControlResp["Send control response"]
ValidateMode --> |invalid| SendError["Send 400 error"]
Route --> |POST /api/reset| ResetStats["Reset counters/tags/activities"]
ResetStats --> SendResetResp["Send reset response"]
Route --> |other| NotFound["404 Not Found"]
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)

**Section sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)

### Real-Time Communication with SSE
- Clients open an EventSource to /api/events.
- Server writes SSE frames containing a JSON snapshot.
- Periodic ping frames keep proxies and browsers alive.
- On disconnect, clients are removed from the active set.

```mermaid
sequenceDiagram
participant Browser as "Dashboard Browser"
participant HTTP as "HTTP Server"
participant State as "Server State"
Browser->>HTTP : GET /api/events
HTTP-->>Browser : text/event-stream + initial snapshot
HTTP->>State : Add client to sseClients
loop Every SSE_PING_MS
HTTP->>HTTP : Write " : ping\n\n"
end
Note over HTTP,Browser : On new MQTT data, broadcastSnapshot() pushes updated snapshot
Browser->>HTTP : Close connection
HTTP->>HTTP : Remove client from sseClients
```

**Diagram sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:1361-1389](file://server.js#L1361-L1389)

**Section sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:1361-1389](file://server.js#L1361-L1389)

### Dashboard Interface
- Single-page HTML embedded in the server file includes:
  - Header, status card, summary cards, controls, last read section, ESP32 info, unique tags table, and activity history table.
  - CSS for responsive layout and styling.
  - JavaScript for:
    - Fetching snapshot via /api/data.
    - Rendering dashboard elements from snapshot.
    - Connecting to SSE /api/events for live updates.
    - Sending control commands to /api/control.
    - Resetting statistics via /api/reset.

```mermaid
flowchart TD
Load(["Load Dashboard"]) --> FetchData["GET /api/data"]
FetchData --> Render["renderDashboard(snapshot)"]
Load --> ConnectSSE["connectEvents() -> GET /api/events"]
ConnectSSE --> OnMessage["onmessage -> renderDashboard(JSON)"]
ConnectSSE --> OnError["onerror -> updateDashboard()"]
UserAction["User clicks buttons"] --> SendControl["POST /api/control {mode}"]
SendControl --> UpdateUI["Update commandInfo and refresh"]
ResetClick["User clicks Reset"] --> ResetAPI["POST /api/reset"]
ResetAPI --> UpdateUI
```

**Diagram sources**
- [server.js:59-614](file://server.js#L59-L614)
- [server.js:1202-1355](file://server.js#L1202-L1355)

**Section sources**
- [server.js:59-614](file://server.js#L59-L614)

### Statistics Engine
- Deduplication:
  - Maintains a Map keyed by EPC with lastSeenMs timestamps.
  - Ignores reads within SERVER_DEDUPE_MS window per EPC.
  - Logs duplicate bursts periodically to avoid log flooding.
- Counters:
  - totalPackets increments for every incoming packet.
  - totalReads increments only for non-duplicate tag reads.
  - duplicateReads counts ignored duplicates.
- Tag Index:
  - Stores per-tag count, RSSI, PC, firstSeen, lastSeen, lastSeenMs.
  - Limits tracked tags to MAX_TRACKED_TAGS by evicting oldest based on lastSeenMs.
- Activities:
  - Keeps most recent activities up to MAX_ACTIVITIES, unshifted on new entries.
- Snapshot:
  - buildSnapshot aggregates online status, device info, counters, tags, and activities for both REST and SSE.

```mermaid
flowchart TD
Ingest(["handleEsp32Payload(data, ip)"]) --> Normalize["Normalize fields<br/>deviceId, rfid, event, cmdSeq, scan"]
Normalize --> UpdateLatest["Update latestData and counters"]
UpdateLatest --> CheckRFID{"Has RFID?"}
CheckRFID --> |Yes| DedupeCheck["Check tagIndex for known EPC<br/>compare lastSeenMs vs SERVER_DEDUPE_MS"]
DedupeCheck --> IsDup{"Duplicate?"}
IsDup --> |Yes| IncDup["duplicateReads++<br/>log burst"]
IsDup --> |No| IncRead["totalReads++<br/>update tagIndex<br/>push activity"]
CheckRFID --> |No| Heartbeat["Treat as heartbeat or single_done"]
IncDup --> Broadcast["broadcastSnapshot()"]
IncRead --> Broadcast
Heartbeat --> Broadcast
```

**Diagram sources**
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)

**Section sources**
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)

### Control Pipeline
- Accepts POST /api/control with JSON body containing mode.
- Validates mode:
  - single: Requires not in multi mode; sets singlePending flag.
  - multi: Sets scanMode to multi and clears singlePending.
  - idle: Stops scanning and clears pending flags.
- Increments commandSeq and records commandUpdatedAt.
- Publishes command to device-specific topic with retain and QoS 1.
- Responds with success payload including mode, single flag, seq, and message.

```mermaid
sequenceDiagram
participant Browser as "Dashboard"
participant HTTP as "HTTP Server"
participant State as "Server State"
participant Broker as "MQTT Broker"
participant Device as "ESP32 Device"
Browser->>HTTP : POST /api/control {mode}
HTTP->>HTTP : readJsonBody() validate mode
HTTP->>State : Update scanMode/singlePending/commandSeq
HTTP->>State : publishCommand()
State->>Broker : Publish TOPIC_BASE/<device>/cmd {mode,single,seq}
Broker-->>Device : Command delivered
HTTP-->>Browser : {success : true, mode, single, seq, message}
```

**Diagram sources**
- [server.js:1230-1307](file://server.js#L1230-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)

**Section sources**
- [server.js:1230-1307](file://server.js#L1230-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)

## Dependency Analysis
- Runtime dependencies:
  - aedes: Embedded MQTT broker implementation.
  - mqtt: MQTT client used for the bridge connection to the local broker.
- Internal coupling:
  - HTTP server depends on shared state for snapshot building and broadcasting.
  - MQTT bridge depends on broker lifecycle and topic routing.
  - Statistics engine is central to both telemetry handling and snapshot generation.

```mermaid
graph LR
Pkg["package.json"] --> DepA["aedes"]
Pkg --> DepB["mqtt"]
Server["server.js"] --> DepA
Server --> DepB
Server --> HTTP["HTTP Routes"]
Server --> Broker["Embedded Broker"]
Server --> Bridge["MQTT Bridge"]
Server --> Stats["Statistics Engine"]
HTTP --> Stats
Bridge --> Stats
```

**Diagram sources**
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:1-23](file://server.js#L1-L23)

**Section sources**
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:1-23](file://server.js#L1-L23)

## Performance Considerations
- Deduplication window:
  - SERVER_DEDUPE_MS prevents rapid duplicate reads from inflating counters.
- Activity and tag limits:
  - MAX_ACTIVATIONS caps recent activity list size.
  - MAX_TRACKED_TAGS bounds memory usage for unique tag index.
- SSE efficiency:
  - broadcastSnapshot avoids unnecessary writes when no clients are connected.
  - Periodic ping frames maintain proxy and browser connections without heavy payloads.
- Body parsing:
  - readJsonBody enforces MAX_BODY_SIZE and validates JSON structure to prevent resource exhaustion.
- Offline detection:
  - OFFLINE_TIMEOUT determines online status based on lastSeen timestamp.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Port conflicts:
  - If the HTTP server fails to start due to port binding errors, check PORT environment variable and ensure no other process occupies it.
- MQTT broker errors:
  - Errors during broker startup or client connections are logged; verify MQTT_PORT availability and firewall rules.
- Bridge connectivity:
  - Bridge offline or subscription failures are logged; confirm local broker is running and topics match expected patterns.
- Invalid request bodies:
  - POST /api/control requires valid JSON with a recognized mode; otherwise returns 400 with a descriptive message.
- Large payloads:
  - Requests exceeding MAX_BODY_SIZE return 413; reduce payload size or adjust configuration if necessary.
- SSE disconnections:
  - Clients automatically reconnect; ensure network stability and consider proxy buffering settings.

**Section sources**
- [server.js:1397-1404](file://server.js#L1397-L1404)
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [server.js:1130-1200](file://server.js#L1130-L1200)
- [server.js:632-732](file://server.js#L632-L732)
- [server.js:1230-1307](file://server.js#L1230-L1307)

## Conclusion
The server provides a cohesive integration of an embedded MQTT broker, a lightweight REST API, and a real-time dashboard powered by SSE. Its statistics engine ensures accurate metrics through deduplication and bounded memory usage. With clear topic conventions and robust error handling, the system is suitable for development and production deployments where simplicity and reliability are priorities.

[No sources needed since this section summarizes without analyzing specific files]