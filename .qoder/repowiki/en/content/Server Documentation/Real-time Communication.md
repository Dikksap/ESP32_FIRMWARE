# Real-time Communication

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [config_portal.h](file://src/config_portal.h)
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
This document explains the Server-Sent Events (SSE) implementation that powers real-time dashboard updates for an ESP32 UHF RFID reader system. It covers:
- The /api/events endpoint and how clients establish a persistent connection
- The SSE message format and event stream handling
- The server-side ping mechanism used to keep connections healthy
- The complete dashboard state snapshot payload structure
- Client-side EventSource usage, reconnection behavior, and error recovery strategies
- Performance considerations for multiple concurrent connections and memory management for large datasets

The solution consists of a Node.js server that embeds an MQTT broker, bridges telemetry from the ESP32 device, and pushes live snapshots to connected dashboards via SSE.

## Project Structure
At runtime, the Node.js server exposes HTTP endpoints and an embedded MQTT broker. The ESP32 firmware publishes telemetry and status over MQTT, which the server consumes and converts into SSE events for the browser dashboard.

```mermaid
graph TB
subgraph "Browser"
Dashboard["Dashboard HTML + JS"]
end
subgraph "Node.js Server"
HTTP["HTTP Server<br/>/api/events<br/>/api/data<br/>/api/control<br/>/api/reset"]
SSE["SSE Stream Manager"]
Snapshot["Snapshot Builder"]
MQTTBridge["MQTT Bridge Client"]
MQTTLB["Embedded MQTT Broker"]
end
subgraph "ESP32 Device"
Firmware["ESP32 Firmware"]
end
Dashboard --> |GET /api/events| HTTP
HTTP --> SSE
SSE --> |text/event-stream| Dashboard
SSE --> Snapshot
Snapshot --> |JSON| SSE
MQTTBridge --> |subscribe telemetry/status| MQTTLB
Firmware --> |publish telemetry/status| MQTTLB
MQTTLB --> MQTTBridge
MQTTBridge --> Snapshot
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1361-1389](file://server.js#L1361-L1389)
- [server.js:1088-1200](file://server.js#L1088-L1200)

**Section sources**
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1361-1389](file://server.js#L1361-L1389)
- [package.json:1-15](file://package.json#L1-L15)

## Core Components
- HTTP server with SSE endpoint at /api/events
- Embedded MQTT broker using Aedes
- MQTT bridge client subscribing to telemetry and status topics
- Snapshot builder aggregating device status, statistics, RFID data, and tag lists
- SSE broadcast loop pushing JSON snapshots to all connected clients
- Periodic ping messages to keep proxies and browsers alive

Key responsibilities:
- Accepting and managing long-lived SSE connections
- Building consistent snapshots on every state change
- Broadcasting snapshots to all clients efficiently
- Handling errors and cleaning up dead connections

**Section sources**
- [server.js:57-58](file://server.js#L57-L58)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:1368-1375](file://server.js#L1368-L1375)

## Architecture Overview
The architecture is a push-based real-time pipeline:
- ESP32 publishes telemetry and status to the local MQTT broker
- The server’s MQTT bridge subscribes to those topics and updates internal state
- On any state change, the server builds a full dashboard snapshot and broadcasts it via SSE
- The browser connects to /api/events, receives JSON snapshots, and renders the UI

```mermaid
sequenceDiagram
participant Browser as "Browser Dashboard"
participant Server as "Node.js HTTP Server"
participant SSE as "SSE Stream Manager"
participant Snapshot as "Snapshot Builder"
participant Bridge as "MQTT Bridge Client"
participant Broker as "Embedded MQTT Broker"
participant Device as "ESP32 Firmware"
Browser->>Server : GET /api/events
Server->>SSE : Create response with text/event-stream
SSE-->>Browser : retry : 2000\n\ndata : {initial snapshot}
SSE->>Snapshot : buildSnapshot()
Snapshot-->>SSE : JSON object
SSE-->>Browser : data : <JSON>\n\n
Device->>Broker : publish telemetry/status
Broker->>Bridge : deliver message
Bridge->>Snapshot : handleEsp32Payload(...)
Snapshot->>SSE : broadcastSnapshot()
SSE-->>Browser : data : <updated snapshot>\n\n
```

**Diagram sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1088-1200](file://server.js#L1088-L1200)

## Detailed Component Analysis

### SSE Endpoint: Connection Establishment and Message Format
- The server handles GET /api/events by setting headers for SSE:
  - Content-Type: text/event-stream
  - Cache-Control: no-store
  - Connection: keep-alive
  - X-Accel-Buffering: no
- It writes a retry directive and immediately sends the first snapshot
- The connection is registered in an in-memory set of active clients
- On client close, the connection is removed from the set

Message format:
- Each event is a standard SSE frame:
  - data: <JSON string>\n\n
- The initial message includes a retry directive for automatic reconnection

```mermaid
flowchart TD
Start(["GET /api/events"]) --> Headers["Set SSE headers"]
Headers --> Retry["Write 'retry: 2000'"]
Retry --> Initial["Write initial snapshot"]
Initial --> Register["Register client in sseClients"]
Register --> Wait["Keep connection open"]
Wait --> Close{"Client closed?"}
Close --> |Yes| Unregister["Remove from sseClients"]
Close --> |No| Wait
```

**Diagram sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)

**Section sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)

### SSE Ping Mechanism: 20-Second Health Monitoring
- A periodic interval writes a comment-only ping line to all active SSE clients
- The ping interval is configured as 20 seconds
- Pings prevent idle timeouts in proxies and keep the stream alive

Behavior:
- Every 20 seconds, the server writes ": ping\n\n" to each client
- If a write fails, the client is removed from the active set

```mermaid
flowchart TD
Timer["setInterval(20000ms)"] --> Loop["For each sseClients"]
Loop --> WritePing["client.write(': ping\\n\\n')"]
WritePing --> Error{"Write error?"}
Error --> |Yes| Remove["Delete client from sseClients"]
Error --> |No| Next["Next client"]
Remove --> Next
Next --> End(["Wait next interval"])
```

**Diagram sources**
- [server.js:1368-1375](file://server.js#L1368-L1375)

**Section sources**
- [server.js:22](file://server.js#L22)
- [server.js:1368-1375](file://server.js#L1368-L1375)

### Event Payload Structure: Complete Dashboard State Snapshot
The snapshot contains a comprehensive view of the current dashboard state:
- Device status and identity
- Statistics counters
- Latest RFID read details
- Tag list with per-tag statistics
- Activity history
- Scan control state and command sequence

Fields include:
- online: boolean derived from device status and last seen time
- device, deviceId, counter, ip, lastSeen
- rfid, rssi, pc, raw, rfidLastSeen
- scanMode, singlePending, commandSeq, commandUpdatedAt, lastCommandResult
- deviceScanMode, deviceCmdSeq
- brokerConnected, brokerPort
- totalPackets, totalReads, duplicateReads, dedupeWindowMs
- uniqueTagCount
- tags: array of tracked tags sorted by last seen
- activities: recent RFID activity entries

```mermaid
erDiagram
SNAPSHOT {
boolean online
string device
string deviceId
number counter
string ip
datetime lastSeen
string rfid
string rssi
string pc
string raw
datetime rfidLastSeen
string scanMode
boolean singlePending
number commandSeq
datetime commandUpdatedAt
string lastCommandResult
string deviceScanMode
number deviceCmdSeq
boolean brokerConnected
number brokerPort
number totalPackets
number totalReads
number duplicateReads
number dedupeWindowMs
number uniqueTagCount
}
TAG {
string rfid
number count
string rssi
string pc
datetime firstSeen
datetime lastSeen
number lastSeenMs
}
ACTIVITY {
string rfid
string rssi
string pc
datetime time
}
SNAPSHOT ||--o{ TAG : "tags"
SNAPSHOT ||--o{ ACTIVITY : "activities"
```

**Diagram sources**
- [server.js:930-977](file://server.js#L930-L977)

**Section sources**
- [server.js:930-977](file://server.js#L930-L977)

### Client-Side EventSource Implementation and Reconnection Handling
The embedded dashboard uses the native EventSource API to connect to /api/events:
- Creates an EventSource pointing to /api/events
- Parses incoming JSON payloads and renders the dashboard
- Handles errors by refreshing the snapshot via /api/data
- Uses the retry directive sent by the server for automatic reconnection

Recovery strategy:
- On error, the client calls the fallback snapshot endpoint to ensure fresh data
- The server sets retry: 2000 so the browser retries after 2 seconds if disconnected

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Server as "Node.js Server"
Browser->>Server : new EventSource("/api/events")
Server-->>Browser : text/event-stream + initial snapshot
Browser->>Browser : renderDashboard(JSON.parse(event.data))
Browser->>Server : GET /api/data (fallback on error)
Server-->>Browser : JSON snapshot
Browser->>Browser : update UI from snapshot
```

**Diagram sources**
- [server.js:367-610](file://server.js#L367-L610)
- [server.js:1202-1228](file://server.js#L1202-L1228)

**Section sources**
- [server.js:367-610](file://server.js#L367-L610)
- [server.js:1202-1228](file://server.js#L1202-L1228)

### MQTT Integration and State Updates
- The server starts an embedded MQTT broker and a bridge client
- The bridge subscribes to telemetry and status topics for all devices
- When telemetry arrives, the server updates latestData, statistics, tag index, and activities
- After processing, it broadcasts a new snapshot to all SSE clients

```mermaid
flowchart TD
Receive["MQTT message received"] --> Parse["Parse JSON payload"]
Parse --> UpdateState["Update latestData and counters"]
UpdateState --> Dedupe{"Duplicate EPC?"}
Dedupe --> |Yes| IncrementDupes["Increment duplicateReads"]
Dedupe --> |No| UpdateTags["Update tagIndex and activities"]
UpdateTags --> Broadcast["broadcastSnapshot()"]
IncrementDupes --> Broadcast
Broadcast --> Clients["Write SSE frames to all clients"]
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:980-997](file://server.js#L980-L997)

**Section sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:980-997](file://server.js#L980-L997)

### Control Flow: Commands from Dashboard to Device
- The dashboard can send commands via POST /api/control
- The server validates the mode (single, multi, idle), updates state, increments command sequence, and publishes to the device topic
- The device acknowledges via telemetry or status, allowing the server to update lastCommandResult and notify clients

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Server as "Node.js Server"
participant Bridge as "MQTT Bridge"
participant Broker as "MQTT Broker"
participant Device as "ESP32 Device"
Browser->>Server : POST /api/control {mode}
Server->>Server : Validate mode and update state
Server->>Bridge : publish cmd topic with seq
Bridge->>Broker : publish
Broker->>Device : deliver command
Device-->>Broker : telemetry/status ack
Broker-->>Bridge : deliver ack
Bridge->>Server : handleEsp32Payload(...)
Server->>Server : update lastCommandResult
Server->>Server : broadcastSnapshot()
Server-->>Browser : SSE updated snapshot
```

**Diagram sources**
- [server.js:1230-1307](file://server.js#L1230-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:903-924](file://server.js#L903-L924)

**Section sources**
- [server.js:1230-1307](file://server.js#L1230-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:903-924](file://server.js#L903-L924)

## Dependency Analysis
The server depends on:
- Node.js http and net modules for HTTP and TCP
- Aedes for the embedded MQTT broker
- mqtt client library for bridging to the broker

The ESP32 firmware depends on:
- Arduino core, WiFi, PubSubClient, LiquidCrystal_I2C, ArduinoJson
- Configuration structures and portal helpers

```mermaid
graph LR
ServerJS["server.js"] --> HTTP["http module"]
ServerJS --> NET["net module"]
ServerJS --> Aedes["aedes"]
ServerJS --> MQTT["mqtt"]
MainCPP["src/main.cpp"] --> Arduino["Arduino core"]
MainCPP --> WiFi["WiFi"]
MainCPP --> PubSub["PubSubClient"]
MainCPP --> LCD["LiquidCrystal_I2C"]
MainCPP --> Json["ArduinoJson"]
MainCPP --> AppConfig["app_config.h"]
MainCPP --> ConfigPortal["config_portal.h"]
```

**Diagram sources**
- [server.js:1-7](file://server.js#L1-L7)
- [package.json:10-13](file://package.json#L10-L13)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)

**Section sources**
- [server.js:1-7](file://server.js#L1-L7)
- [package.json:1-15](file://package.json#L1-L15)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)

## Performance Considerations
- Multiple concurrent connections:
  - Active clients are stored in a Set; broadcasting iterates over this set
  - Writes are wrapped in try/catch to remove dead clients promptly
- Memory management for large datasets:
  - Tag index is bounded by MAX_TRACKED_TAGS; oldest entries are evicted when exceeded
  - Activities array is capped at MAX_ACTIVITIES; older entries are dropped
  - Duplicate detection window limits redundant processing
- Proxy and network stability:
  - SSE ping every 20 seconds keeps streams alive across proxies
  - retry directive ensures automatic reconnection on disconnect
- CPU efficiency:
  - Snapshot building is centralized and reused by both SSE and fallback endpoint
  - Deduplication reduces unnecessary broadcasts and UI updates

Recommendations:
- Monitor sseClients size and log growth trends
- Consider batching snapshots if payload size grows significantly
- Use compression at the proxy layer if needed, while keeping X-Accel-Buffering disabled for SSE

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- No data on dashboard:
  - Verify MQTT broker is running and bridge is subscribed
  - Check telemetry and status topics are being published by the device
- Frequent reconnections:
  - Ensure SSE ping is enabled and not blocked by proxies
  - Confirm retry directive is present in the SSE response
- High memory usage:
  - Review tag index and activities caps
  - Reset statistics periodically via /api/reset
- Command not applied:
  - Check command sequence and device acknowledgment
  - Ensure device is online and subscribed to the correct topic

Operational checks:
- Inspect console logs for MQTT bridge errors and offline events
- Validate JSON payloads and body size limits
- Confirm port bindings for HTTP and MQTT

**Section sources**
- [server.js:630-732](file://server.js#L630-L732)
- [server.js:1191-1200](file://server.js#L1191-L1200)
- [server.js:1315-1337](file://server.js#L1315-L1337)

## Conclusion
The SSE-based real-time communication layer provides a robust, low-latency dashboard experience for RFID monitoring. By combining an embedded MQTT broker, a bridge client, and a centralized snapshot builder, the server ensures consistent state propagation to all connected clients. The 20-second ping mechanism and retry directive improve resilience across networks and proxies. With bounded data structures and careful error handling, the system scales to multiple concurrent connections while maintaining performance and memory safety.

[No sources needed since this section summarizes without analyzing specific files]