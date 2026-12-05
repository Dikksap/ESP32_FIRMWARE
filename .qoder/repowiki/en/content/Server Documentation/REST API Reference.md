# REST API Reference

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [config_portal.h](file://src/config_portal.h)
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
This document describes the REST API exposed by the Node.js server that monitors ESP32 UHF RFID devices via MQTT. It covers:
- GET /api/data: current device status, statistics, and RFID data
- POST /api/control: scan mode control with single/multi/idle modes
- POST /api/reset: reset read statistics
It also includes request/response examples, error handling patterns, content-type requirements, payload validation rules, client implementation examples in JavaScript and curl, and notes on authentication and rate limiting.

## Project Structure
The HTTP API is implemented in a single Node.js file. The ESP32 firmware publishes telemetry and status over MQTT; the server subscribes to those topics, updates an in-memory snapshot, and exposes it through REST endpoints.

```mermaid
graph TB
Client["HTTP Client"] --> Server["Node.js HTTP Server<br/>server.js"]
Server --> Snapshot["In-Memory Snapshot<br/>latestData, tagIndex, activities"]
Server --> SSE["SSE Stream<br/>/api/events"]
Server --> MQTTBridge["MQTT Bridge<br/>subscribe telemetry/status"]
MQTTBridge --> Broker["Embedded MQTT Broker<br/>Aedes"]
Broker --> Device["ESP32 Device<br/>publishes telemetry/status"]
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

**Section sources**
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Core Components
- HTTP server listens on PORT (default 3000).
- Embedded MQTT broker runs on MQTT_PORT (default 1883).
- A bridge subscribes to rsv/rfid/<device>/telemetry and rsv/rfid/<device>/status.
- In-memory state holds latest device data, unique tags, activity history, and counters.
- REST endpoints serve dashboard snapshots, accept scan commands, and reset statistics.

Key runtime constants:
- OFFLINE_TIMEOUT: 15000 ms
- MAX_BODY_SIZE: 10000 bytes
- MAX_ACTIVITIES: 20
- SERVER_DEDUPE_MS: 10000 ms
- MAX_TRACKED_TAGS: 300
- SSE_PING_MS: 20000 ms

**Section sources**
- [server.js:10-22](file://server.js#L10-L22)
- [server.js:24-57](file://server.js#L24-L57)
- [server.js:1361-1388](file://server.js#L1361-L1388)

## Architecture Overview
The server acts as both an HTTP API and an MQTT bridge. Devices publish telemetry and status; the server updates its snapshot and pushes it to connected clients via SSE or serves it on demand. Control commands from the dashboard are published back to the device via MQTT.

```mermaid
sequenceDiagram
participant Browser as "Dashboard"
participant HTTP as "HTTP Server"
participant State as "Snapshot State"
participant MQTT as "MQTT Bridge"
participant Broker as "Embedded Broker"
participant Device as "ESP32 Device"
Browser->>HTTP : GET /api/data
HTTP->>State : buildSnapshot()
State-->>HTTP : JSON object
HTTP-->>Browser : 200 JSON
Browser->>HTTP : POST /api/control {mode}
HTTP->>State : update scanMode/singlePending/commandSeq
HTTP->>MQTT : publish cmd topic
MQTT->>Broker : forward command
Broker->>Device : deliver command
HTTP-->>Browser : 200 {success, mode, single, seq, message}
Device->>Broker : publish telemetry/status
Broker->>MQTT : route messages
MQTT->>State : handleEsp32Payload()
State-->>HTTP : broadcastSnapshot()
HTTP-->>Browser : SSE event stream
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1088-1200](file://server.js#L1088-L1200)

## Detailed Component Analysis

### GET /api/data
Returns the current dashboard snapshot including device status, statistics, and RFID data.

- Method: GET
- URL: /api/data
- Authentication: None
- Rate Limiting: Not enforced at the endpoint level
- Content-Type: application/json
- Response Codes:
  - 200 OK: Returns snapshot JSON

Response schema:
- online: boolean
- device: string|null
- deviceId: string|null
- counter: number|null
- ip: string|null
- lastSeen: string|null (ISO timestamp)
- rfid: string
- rssi: string
- pc: string
- raw: string
- rfidLastSeen: string|null (ISO timestamp)
- scanMode: string ("idle"|"multi")
- singlePending: boolean
- commandSeq: number
- commandUpdatedAt: string|null (ISO timestamp)
- lastCommandResult: string
- deviceScanMode: string|null
- deviceCmdSeq: number|null
- brokerConnected: boolean
- brokerPort: number
- totalPackets: number
- totalReads: number
- duplicateReads: number
- dedupeWindowMs: number
- uniqueTagCount: number
- tags: array of objects
  - rfid: string
  - count: number
  - rssi: string
  - pc: string
  - firstSeen: string (ISO timestamp)
  - lastSeen: string (ISO timestamp)
  - lastSeenMs: number
- activities: array of objects
  - rfid: string
  - rssi: string
  - pc: string
  - time: string (ISO timestamp)

Example response:
{
  "online": true,
  "device": "ESP32",
  "deviceId": "esp32-001",
  "counter": 1234,
  "ip": "192.168.1.10",
  "lastSeen": "2024-05-01T12:00:00.000Z",
  "rfid": "A1B2C3D4E5F6",
  "rssi": "-45",
  "pc": "0000",
  "raw": "",
  "rfidLastSeen": "2024-05-01T12:00:00.000Z",
  "scanMode": "multi",
  "singlePending": false,
  "commandSeq": 5,
  "commandUpdatedAt": "2024-05-01T11:59:55.000Z",
  "lastCommandResult": "Perintah multi scan dikirim, menunggu perangkat...",
  "deviceScanMode": "multi",
  "deviceCmdSeq": 5,
  "brokerConnected": true,
  "brokerPort": 1883,
  "totalPackets": 1000,
  "totalReads": 42,
  "duplicateReads": 12,
  "dedupeWindowMs": 10000,
  "uniqueTagCount": 7,
  "tags": [
    {
      "rfid": "A1B2C3D4E5F6",
      "count": 3,
      "rssi": "-45",
      "pc": "0000",
      "firstSeen": "2024-05-01T11:50:00.000Z",
      "lastSeen": "2024-05-01T12:00:00.000Z",
      "lastSeenMs": 1714555200000
    }
  ],
  "activities": [
    {
      "rfid": "A1B2C3D4E5F6",
      "rssi": "-45",
      "pc": "0000",
      "time": "2024-05-01T12:00:00.000Z"
    }
  ]
}

Client example (JavaScript):
- Use fetch to call GET /api/data and parse JSON.
- Handle non-ok responses and network errors.

curl example:
- curl -s http://localhost:3000/api/data

Notes:
- The server sets Cache-Control: no-store for JSON responses.
- If offline timeout exceeds OFFLINE_TIMEOUT, online becomes false even if device was previously seen.

**Section sources**
- [server.js:620-628](file://server.js#L620-L628)
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1310-1313](file://server.js#L1310-L1313)

### POST /api/control
Controls the scan mode of the device. Accepts a JSON body with a mode parameter.

- Method: POST
- URL: /api/control
- Authentication: None
- Rate Limiting: Not enforced at the endpoint level
- Content-Type: application/json
- Request Body Schema:
  - mode: string, one of "single", "multi", "idle"
- Response Codes:
  - 200 OK: Command accepted and published
  - 400 Bad Request: Invalid JSON or unknown mode
  - 409 Conflict: Single scan requested while multi scan is active
  - 413 Payload Too Large: Body exceeds MAX_BODY_SIZE

Request body examples:
- Start multi scan: {"mode":"multi"}
- Trigger single scan: {"mode":"single"}
- Stop scanning: {"mode":"idle"}

Response schema:
- success: boolean
- mode: string (current scanMode)
- single: boolean (singlePending)
- seq: number (commandSeq)
- message: string

Example response (200 OK):
{
  "success": true,
  "mode": "multi",
  "single": false,
  "seq": 6,
  "message": "Perintah multi scan dikirim, menunggu perangkat..."
}

Error responses:
- 400:
  {
    "success": false,
    "mode": "multi",
    "single": false,
    "seq": 5,
    "message": "Mode tidak dikenal (single/multi/idle)"
  }
- 409:
  {
    "success": false,
    "mode": "multi",
    "single": false,
    "seq": 5,
    "message": "Hentikan multi scan sebelum single scan"
  }

Validation rules:
- Body must be a JSON object.
- mode must be a string; trimmed and lowercased.
- Unknown modes return 400.
- Single scan while multi scan is active returns 409.
- Body size limit enforced at 10000 bytes; larger payloads return 413.

Client example (JavaScript):
- Use fetch with method POST, headers Content-Type: application/json, and body JSON.stringify({ mode }).
- Read response.json() and display message.

curl examples:
- Multi scan: curl -X POST http://localhost:3000/api/control -H "Content-Type: application/json" -d '{"mode":"multi"}'
- Single scan: curl -X POST http://localhost:3000/api/control -H "Content-Type: application/json" -d '{"mode":"single"}'
- Idle: curl -X POST http://localhost:3000/api/control -H "Content-Type: application/json" -d '{"mode":"idle"}'

Behavior details:
- On success, commandSeq increments and commandUpdatedAt is updated.
- The command is published to rsv/rfid/<device>/cmd with QoS 1 and retain flag.
- The server broadcasts the new snapshot to SSE clients immediately.

**Section sources**
- [server.js:632-732](file://server.js#L632-L732)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1231-1307](file://server.js#L1231-L1307)

### POST /api/reset
Resets read statistics and clears tracked tags and activities.

- Method: POST
- URL: /api/reset
- Authentication: None
- Rate Limiting: Not enforced at the endpoint level
- Content-Type: Not required (no body expected)
- Response Codes:
  - 200 OK: Statistics cleared

Response schema:
- success: boolean
- message: string

Example response:
{
  "success": true,
  "message": "Statistik pembacaan dibersihkan"
}

Behavior details:
- Resets totalPackets, totalReads, duplicateReads.
- Clears activities and tagIndex.
- Broadcasts the updated snapshot to SSE clients.

curl example:
- curl -X POST http://localhost:3000/api/reset

**Section sources**
- [server.js:1316-1337](file://server.js#L1316-L1337)

## Dependency Analysis
The HTTP endpoints depend on:
- In-memory state variables for snapshot building
- MQTT bridge for publishing commands and receiving telemetry/status
- Embedded broker for local MQTT communication

```mermaid
graph LR
DataEndpoint["GET /api/data"] --> BuildSnapshot["buildSnapshot()"]
ControlEndpoint["POST /api/control"] --> PublishCommand["publishCommand()"]
ResetEndpoint["POST /api/reset"] --> ClearState["Reset counters/tags"]
BuildSnapshot --> LatestData["latestData"]
BuildSnapshot --> TagIndex["tagIndex"]
BuildSnapshot --> Activities["activities"]
PublishCommand --> Bridge["MQTT Bridge"]
Bridge --> Broker["Embedded Broker"]
```

**Diagram sources**
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1316-1337](file://server.js#L1316-L1337)

**Section sources**
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1316-1337](file://server.js#L1316-L1337)

## Performance Considerations
- Deduplication window: SERVER_DEDUPE_MS (10000 ms) prevents repeated processing of the same EPC within the window.
- Activity list capped at MAX_ACTIVITIES (20); oldest entries are dropped.
- Unique tag index capped at MAX_TRACKED_TAGS (300); oldest entry removed when exceeded.
- Offline detection uses OFFLINE_TIMEOUT (15000 ms) to mark device offline if no recent heartbeat.
- SSE ping interval SSE_PING_MS (20000 ms) keeps connections alive across proxies.
- Body size limited to MAX_BODY_SIZE (10000 bytes) to prevent oversized requests.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- 400 Bad Request:
  - Cause: Invalid JSON or unknown mode.
  - Action: Ensure Content-Type is application/json and mode is one of single/multi/idle.
- 409 Conflict:
  - Cause: Single scan requested while multi scan is active.
  - Action: Send idle first, then single.
- 413 Payload Too Large:
  - Cause: Body exceeds 10000 bytes.
  - Action: Reduce payload size.
- No data returned:
  - Cause: Device offline or not connected to MQTT broker.
  - Action: Verify device connectivity and broker status; check online field and lastSeen timestamp.
- SSE not updating:
  - Cause: Proxy buffering or connection closed.
  - Action: Ensure X-Accel-Buffering: no and keep-alive headers; reconnect EventSource.

**Section sources**
- [server.js:632-732](file://server.js#L632-L732)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Conclusion
The REST API provides straightforward endpoints to monitor device status and RFID reads, control scan modes, and reset statistics. All endpoints use JSON payloads where applicable, enforce basic validation, and integrate tightly with an embedded MQTT broker to communicate with ESP32 devices. Clients should handle standard HTTP error codes and implement reconnection logic for SSE streams.

[No sources needed since this section summarizes without analyzing specific files]