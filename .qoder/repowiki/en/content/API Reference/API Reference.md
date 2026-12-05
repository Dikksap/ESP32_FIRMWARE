# API Reference

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [config_portal.h](file://src/config_portal.h)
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
10. [Appendices](#appendices)

## Introduction
This document provides a comprehensive API reference for the RSV RFID Monitoring System. It covers:
- HTTP REST endpoints used by the dashboard and external clients
- MQTT topic structures, message formats, and command syntax between the ESP32 device and the server
- Server-Sent Events (SSE) for real-time updates
- Authentication, error handling, rate limiting, versioning, deprecation, and migration guidance

The system consists of:
- An embedded ESP32 firmware that reads UHF RFID tags via UART and publishes telemetry/status over MQTT
- A Node.js server hosting an embedded MQTT broker, an HTML dashboard, and HTTP/SSE APIs

## Project Structure
At a high level:
- The ESP32 firmware publishes telemetry and status to an MQTT broker and subscribes to commands
- The Node.js server runs an embedded MQTT broker, bridges messages into application state, exposes HTTP endpoints, and pushes SSE updates to connected dashboards

```mermaid
graph TB
subgraph "ESP32 Firmware"
ESP["ESP32<br/>RFID Reader + WiFi + MQTT Client"]
end
subgraph "Node.js Server"
BROKER["Embedded MQTT Broker (Aedes)<br/>Port 1883"]
BRIDGE["MQTT Bridge<br/>Subscribes to telemetry/status"]
HTTP["HTTP Server<br/>REST + SSE"]
DASH["Dashboard HTML<br/>(embedded)"]
end
ESP --> |Publishes telemetry/status| BROKER
BROKER --> BRIDGE
BRIDGE --> HTTP
HTTP --> |SSE| DASH
HTTP --> |Commands| BROKER
BROKER --> |Retained commands| ESP
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [main.cpp:1025-1046](file://src/main.cpp#L1025-L1046)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

**Section sources**
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [main.cpp:1025-1046](file://src/main.cpp#L1025-L1046)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

## Core Components
- MQTT Broker: Embedded using Aedes on port 1883; devices connect directly to this broker
- MQTT Bridge: Subscribes to telemetry and status topics, translates them into server state
- HTTP Server: Serves the dashboard, exposes REST endpoints, and streams SSE events
- Dashboard: Uses GET /api/data, POST /api/control, POST /api/reset, and SSE /api/events

Key constants and defaults:
- Base topic prefix: rsv/rfid
- Default server port: 3000 (overridable via PORT)
- Default MQTT port: 1883 (overridable via MQTT_PORT)
- Body size limit: 10000 bytes
- Offline timeout: 15000 ms
- Max tracked unique tags: 300
- Max activities history: 20
- SSE ping interval: 20000 ms

**Section sources**
- [server.js:10-22](file://server.js#L10-L22)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Architecture Overview
The data flow is:
- ESP32 publishes telemetry and status to MQTT topics under rsv/rfid/<device>/...
- The server’s MQTT bridge receives these messages and updates in-memory state
- HTTP endpoints serve snapshots and accept control commands
- SSE pushes live snapshots to the dashboard

```mermaid
sequenceDiagram
participant Device as "ESP32 Device"
participant Broker as "Embedded MQTT Broker"
participant Bridge as "MQTT Bridge"
participant Server as "HTTP Server"
participant Client as "Dashboard Client"
Device->>Broker : Publish telemetry/status
Broker-->>Bridge : Deliver message
Bridge->>Server : Update state (latestData, counters)
Client->>Server : GET /api/data
Server-->>Client : JSON snapshot
Client->>Server : GET /api/events (SSE)
Server-->>Client : Streamed snapshots
Client->>Server : POST /api/control {mode}
Server->>Broker : Publish retained command
Broker-->>Device : Command delivery
Device-->>Broker : Ack via telemetry/cmdSeq
Broker-->>Bridge : Telemetry update
Bridge->>Server : Broadcast new snapshot
Server-->>Client : SSE push
```

**Diagram sources**
- [server.js:1043-1082](file://server.js#L1043-L1082)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

## Detailed Component Analysis

### HTTP REST Endpoints

#### GET /api/data
Returns a full snapshot of current system state including device info, latest tag read, statistics, and activity history.

- Method: GET
- Path: /api/data
- Headers: None required
- Response: 200 OK with JSON body

Response schema:
- online: boolean
- device: string or null
- deviceId: string or null
- counter: number or null
- ip: string or null
- lastSeen: ISO timestamp or null
- rfid: string
- rssi: string
- pc: string
- raw: string
- rfidLastSeen: ISO timestamp or null
- scanMode: string ("idle" | "multi")
- singlePending: boolean
- commandSeq: number
- commandUpdatedAt: ISO timestamp or null
- lastCommandResult: string or null
- deviceScanMode: string or null
- deviceCmdSeq: number or null
- brokerConnected: boolean
- brokerPort: number
- totalPackets: number
- totalReads: number
- duplicateReads: number
- dedupeWindowMs: number
- uniqueTagCount: number
- tags: array of objects with fields rfid, count, rssi, pc, firstSeen, lastSeen, lastSeenMs
- activities: array of objects with fields rfid, rssi, pc, time

Error codes:
- 404 Not Found: Unknown path

Notes:
- Cache-Control: no-store is set on all JSON responses
- Snapshot reflects the latest MQTT-derived state

**Section sources**
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1310-1313](file://server.js#L1310-L1313)

#### POST /api/control
Accepts a scan mode command to control the device’s scanning behavior.

- Method: POST
- Path: /api/control
- Content-Type: application/json
- Request body schema:
  - mode: string, one of "single", "multi", "idle"
- Response: 200 OK with JSON body

Response schema:
- success: boolean
- mode: string
- single: boolean
- seq: number
- message: string

Behavior:
- "single": Sets singlePending if not already in multi mode; otherwise returns 409 Conflict with current mode and sequence
- "multi": Switches to multi scan and clears single pending
- "idle": Stops scanning and clears single pending
- Invalid mode returns 400 Bad Request with descriptive message
- On success, increments commandSeq, sets commandUpdatedAt, publishes retained command to MQTT, and broadcasts a new snapshot

Error codes:
- 400 Bad Request: Invalid mode or malformed JSON
- 409 Conflict: Attempting single scan while multi scan is active
- 413 Payload Too Large: Body exceeds MAX_BODY_SIZE
- 400 Bad Request: JSON parse failure or non-object body

Notes:
- Commands are published with QoS 1 and retain flag so newly connected devices receive the latest command
- Command idempotency is enforced via seq field

**Section sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)

#### POST /api/reset
Resets reading statistics and clears activity/tag indexes.

- Method: POST
- Path: /api/reset
- Request body: None
- Response: 200 OK with JSON body

Response schema:
- success: boolean
- message: string

Behavior:
- Resets totalPackets, totalReads, duplicateReads
- Clears activities and tagIndex
- Broadcasts updated snapshot

Error codes:
- 404 Not Found: Unknown path

**Section sources**
- [server.js:1316-1337](file://server.js#L1316-L1337)

#### GET / (Dashboard)
Serves the embedded dashboard HTML page.

- Method: GET
- Path: /
- Response: 200 OK with HTML content

Notes:
- The dashboard uses /api/data, /api/control, /api/reset, and SSE /api/events

**Section sources**
- [server.js:59-614](file://server.js#L59-L614)
- [server.js:1340-1348](file://server.js#L1340-L1348)

### Server-Sent Events (SSE)

#### GET /api/events
Establishes a persistent SSE stream pushing JSON snapshots whenever state changes.

- Method: GET
- Path: /api/events
- Headers: None required
- Response: text/event-stream with retry directive and initial snapshot
- Messages: Each message contains a JSON snapshot identical to GET /api/data

Behavior:
- Initial response includes retry: 2000 and a snapshot
- Server periodically writes keep-alive comments to maintain proxy connections
- Clients should handle reconnection automatically

Error codes:
- 404 Not Found: Unknown path

Notes:
- SSE clients are tracked and removed on connection close
- Ping interval is configured to avoid proxy timeouts

**Section sources**
- [server.js:1204-1228](file://server.js#L1204-L1228)
- [server.js:980-997](file://server.js#L980-L997)
- [server.js:1369-1375](file://server.js#L1369-L1375)

### MQTT API

#### Topic Structures
- Telemetry: rsv/rfid/<device>/telemetry
- Status: rsv/rfid/<device>/status
- Commands: rsv/rfid/<device>/cmd

Device identity:
- deviceId is derived from MAC address suffix when available, else defaults to esp32-devkit
- Topic base can be customized via configuration

#### Message Formats

Telemetry payload (published by ESP32):
- device: string
- deviceId: string
- status: string ("online" typically)
- counter: number
- rfid: string (EPC)
- rssi: string
- pc: string
- raw: string (hex frame)
- event: string ("tag" | "heartbeat" | "single_done")
- scan: string ("multi" | "idle")
- cmdSeq: number
- uptime: number

Status payload:
- Plain text "online" or "offline"

Command payload (published by server to device):
- mode: string ("multi" | "idle")
- single: boolean
- seq: number

Behavior:
- Server subscribes to telemetry and status topics with QoS 1
- Commands are published with QoS 1 and retain flag
- Device acknowledges via cmdSeq in telemetry; server tracks single scan completion based on event and seq

Authentication:
- Optional username/password supported by ESP32 client; server-side authentication is not implemented

Rate limiting:
- No explicit HTTP rate limiting is implemented
- Body size limited to 10000 bytes
- Duplicate detection windows and limits apply to in-memory state

**Section sources**
- [main.cpp:1025-1046](file://src/main.cpp#L1025-L1046)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [server.js:1043-1082](file://server.js#L1043-L1082)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1003-1037](file://server.js#L1003-L1037)

### WebSocket Support
There is no WebSocket implementation in the current codebase. Real-time communication is provided via Server-Sent Events (SSE).

[No sources needed since this section clarifies absence of WebSocket]

### Error Handling and Validation
- JSON parsing errors return 400 with a descriptive message
- Non-object bodies return 400
- Oversized payloads return 413
- Invalid modes return 400
- Conflicting states (e.g., single while multi) return 409
- Unknown paths return 404

**Section sources**
- [server.js:620-732](file://server.js#L620-L732)
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:1350-1355](file://server.js#L1350-L1355)

### Versioning, Deprecation, and Migration
- No explicit API versioning scheme is implemented
- No deprecation headers or version fields are present in responses
- Migration guidance:
  - Treat endpoints as stable but monitor for breaking changes
  - Use robust client logic to handle 4xx/5xx responses and retries
  - For MQTT, rely on retained commands and seq-based idempotency to tolerate transient issues

[No sources needed since this section provides general guidance]

## Dependency Analysis
The server depends on:
- Node.js http/net modules for HTTP and TCP
- Aedes for embedded MQTT broker
- mqtt client library for bridging to the local broker

The ESP32 firmware depends on:
- Arduino core, WiFi, PubSubClient, LiquidCrystal_I2C, ArduinoJson

```mermaid
graph LR
NODE["server.js"] --> Aedes["aedes"]
NODE --> MQTTLib["mqtt"]
NODE --> HTTP["http/net"]
FW["src/main.cpp"] --> ARDUINO["Arduino/WiFi/PubSubClient"]
FW --> JSON["ArduinoJson"]
```

**Diagram sources**
- [package.json:10-13](file://package.json#L10-L13)
- [server.js:1-7](file://server.js#L1-L7)
- [platformio.ini:7-10](file://platformio.ini#L7-L10)

**Section sources**
- [package.json:1-15](file://package.json#L1-L15)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Performance Considerations
- In-memory deduplication window prevents repeated processing of the same EPC within SERVER_DEDUPE_MS
- Tag index capped at MAX_TRACKED_TAGS; oldest entries evicted when exceeded
- Activities list capped at MAX_ACTIVITIES
- SSE ping interval avoids proxy timeouts
- Body size limit protects against large payloads
- MQTT publish uses QoS 0 on device side; reliability ensured via heartbeat and retained commands

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Dashboard shows OFFLINE: Ensure ESP32 connects to MQTT broker and publishes status "online"; check broker connectivity and device IP
- Commands not applied: Verify command topic matches rsv/rfid/<device>/cmd and that device has subscribed; confirm seq increases and singlePending is cleared after acknowledgment
- High duplicate counts: Check environment for tag reflection or reader noise; adjust dedupe window if necessary
- SSE disconnects: Ensure proxies allow long-lived connections; verify retry directive and reconnect logic in client

**Section sources**
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1204-1228](file://server.js#L1204-L1228)
- [server.js:1369-1375](file://server.js#L1369-L1375)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)

## Conclusion
The RSV RFID Monitoring System exposes a concise set of HTTP REST endpoints and an MQTT interface for telemetry, status, and control. Real-time updates are delivered via SSE. While there is no formal API versioning or authentication layer, the design emphasizes idempotent commands and robust state synchronization through retained messages and sequence numbers.

[No sources needed since this section summarizes without analyzing specific files]

## Appendices

### Configuration and Environment
- Server port: PORT (default 3000)
- MQTT port: MQTT_PORT (default 1883)
- Base topic: rsv/rfid
- Config portal AP SSID: RSV-RFID-SETUP
- Config portal password: rsvrfid2024
- Config portal IP: 192.168.4.1

**Section sources**
- [server.js:10-15](file://server.js#L10-L15)
- [config_portal.h:12-15](file://src/config_portal.h#L12-L15)
- [app_config.h:19-21](file://src/app_config.h#L19-L21)

### Client Implementation Examples
- JavaScript (browser):
  - Use fetch for GET /api/data and POST /api/control, /api/reset
  - Use EventSource for GET /api/events
- Node.js:
  - Use axios or node-fetch for HTTP calls
  - Use mqtt package to subscribe to telemetry/status and publish commands to rsv/rfid/<device>/cmd
- ESP32:
  - Use PubSubClient to publish telemetry/status and subscribe to commands
  - Build device identity and topics per configuration

[No sources needed since this section provides general guidance]