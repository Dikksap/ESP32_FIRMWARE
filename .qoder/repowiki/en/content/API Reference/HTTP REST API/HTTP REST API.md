# HTTP REST API

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [package.json](file://package.json)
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
10. [Appendices](#appendices)

## Introduction
This document describes the HTTP REST and Server-Sent Events (SSE) interface exposed by the RSV RFID Monitoring System Node.js server. It covers:
- Dashboard HTML served at the root path
- GET /api/data for telemetry snapshot and dashboard state
- POST /api/control for device commands such as single scan, multi scan, and idle
- POST /api/reset for resetting statistics
- GET /api/events for real-time SSE updates
- Request/response schemas, validation rules, error codes, authentication status, rate limiting behavior, CORS configuration, security considerations, and performance tips
- Client integration examples in JavaScript, Python, and other common languages

The system receives RFID telemetry from an ESP32 over MQTT, maintains in-memory statistics, and exposes a lightweight web dashboard with live updates.

## Project Structure
The HTTP server is implemented in a single Node.js file. The embedded dashboard HTML is included in the same file and served at the root path. MQTT broker and bridge logic are also part of this process.

```mermaid
graph TB
Browser["Web Browser"] --> Root["GET /"]
Browser --> Data["GET /api/data"]
Browser --> Control["POST /api/control"]
Browser --> Reset["POST /api/reset"]
Browser --> Events["GET /api/events"]
Server["Node.js HTTP Server<br/>server.js"] --> Broker["Embedded MQTT Broker<br/>Aedes"]
Server --> Bridge["MQTT Bridge to Topics"]
Bridge --> Telemetry["ESP32 Telemetry Topic"]
Bridge --> Status["ESP32 Status Topic"]
Bridge --> Command["ESP32 Command Topic"]
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1088-1200](file://server.js#L1088-L1200)

**Section sources**
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [package.json:1-15](file://package.json#L1-L15)

## Core Components
- HTTP server with four endpoints:
  - GET /
  - GET /api/data
  - POST /api/control
  - POST /api/reset
  - GET /api/events
- Embedded dashboard HTML that polls GET /api/data and connects to GET /api/events
- MQTT broker and bridge for receiving telemetry/status and publishing commands
- In-memory state for telemetry snapshots, tag index, activities, and command control

Key runtime constants:
- Default HTTP port from environment or 3000
- Default MQTT broker port from environment or 1883
- Maximum request body size
- Deduplication window for duplicate reads
- Maximum tracked tags and activity history length
- SSE ping interval

**Section sources**
- [server.js:8-22](file://server.js#L8-L22)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:930-997](file://server.js#L930-L997)

## Architecture Overview
The server listens on an HTTP port and serves the dashboard at the root path. Clients can fetch a JSON snapshot via GET /api/data or connect to GET /api/events for real-time updates. Device control commands are sent via POST /api/control, which publishes an MQTT command to the target device topic. Statistics reset is handled by POST /api/reset.

```mermaid
sequenceDiagram
participant Client as "Browser"
participant HTTP as "HTTP Server"
participant State as "In-Memory State"
participant MQTT as "MQTT Bridge"
participant Broker as "Embedded Broker"
participant Device as "ESP32 Device"
Client->>HTTP : GET /
HTTP-->>Client : HTML Dashboard
Client->>HTTP : GET /api/data
HTTP->>State : buildSnapshot()
State-->>HTTP : Snapshot JSON
HTTP-->>Client : 200 JSON
Client->>HTTP : GET /api/events
HTTP->>HTTP : Open SSE stream
loop Realtime
Device->>Broker : MQTT telemetry/status
Broker->>HTTP : message event
HTTP->>State : handleEsp32Payload()
HTTP-->>Client : SSE data : snapshot
end
Client->>HTTP : POST /api/control {mode}
HTTP->>State : update scanMode/singlePending/commandSeq
HTTP->>MQTT : publish command topic
MQTT->>Broker : QoS 1 retained
Broker-->>Device : command
Device-->>Broker : response/telemetry
Broker-->>HTTP : message event
HTTP-->>Client : SSE updated snapshot
Client->>HTTP : POST /api/reset
HTTP->>State : clear counters/tags/activities
HTTP-->>Client : 200 JSON
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1088-1200](file://server.js#L1088-L1200)

## Detailed Component Analysis

### Root Path: GET /
- Purpose: Serve the embedded dashboard HTML
- Response: HTML page with embedded JavaScript
- Integration:
  - Calls GET /api/data initially
  - Connects to GET /api/events for live updates
  - Sends POST /api/control for scan commands
  - Sends POST /api/reset to clear statistics

Request
- Method: GET
- URL: /
- Headers: none required

Response
- Status: 200
- Content-Type: text/html; charset=utf-8
- Body: HTML string containing dashboard UI and client scripts

Notes
- Cache-Control: no-cache is set for the HTML response
- No authentication is enforced at this endpoint

**Section sources**
- [server.js:59-614](file://server.js#L59-L614)
- [server.js:1340-1348](file://server.js#L1340-L1348)

### Telemetry Snapshot: GET /api/data
- Purpose: Return current dashboard state and telemetry snapshot
- Authentication: None
- Rate Limiting: Not implemented; clients should avoid excessive polling
- Caching: Response includes Cache-Control: no-store

Request
- Method: GET
- URL: /api/data
- Headers: none required

Response
- Status: 200
- Content-Type: application/json
- Body fields:
  - online: boolean indicating device connectivity within offline timeout
  - device: string device name
  - deviceId: string last known device identifier
  - counter: number or null
  - ip: string device IP address
  - lastSeen: ISO timestamp of last telemetry
  - rfid: string last EPC read
  - rssi: string RSSI value
  - pc: string PC field
  - raw: string raw payload
  - rfidLastSeen: ISO timestamp of last EPC read
  - scanMode: string "idle" or "multi"
  - singlePending: boolean pending single scan trigger
  - commandSeq: number command sequence
  - commandUpdatedAt: ISO timestamp when command was last updated
  - lastCommandResult: string result message
  - deviceScanMode: string device-reported scan mode
  - deviceCmdSeq: number device-reported command sequence
  - brokerConnected: boolean
  - brokerPort: number
  - totalPackets: number
  - totalReads: number
  - duplicateReads: number
  - dedupeWindowMs: number
  - uniqueTagCount: number
  - tags: array of tag objects sorted by last seen time
  - activities: array of recent read events

Example Response
{
  "online": true,
  "device": "ESP32",
  "deviceId": "esp32-1234",
  "counter": 42,
  "ip": "192.168.1.10",
  "lastSeen": "2024-01-01T12:00:00.000Z",
  "rfid": "A1B2C3D4E5F6",
  "rssi": "-52",
  "pc": "0000",
  "raw": "",
  "rfidLastSeen": "2024-01-01T12:00:00.000Z",
  "scanMode": "idle",
  "singlePending": false,
  "commandSeq": 3,
  "commandUpdatedAt": "2024-01-01T11:59:50.000Z",
  "lastCommandResult": "Perintah stop dikirim, menunggu perangkat...",
  "deviceScanMode": "idle",
  "deviceCmdSeq": 3,
  "brokerConnected": true,
  "brokerPort": 1883,
  "totalPackets": 120,
  "totalReads": 88,
  "duplicateReads": 32,
  "dedupeWindowMs": 10000,
  "uniqueTagCount": 12,
  "tags": [
    {
      "rfid": "A1B2C3D4E5F6",
      "count": 5,
      "rssi": "-52",
      "pc": "0000",
      "firstSeen": "2024-01-01T11:50:00.000Z",
      "lastSeen": "2024-01-01T12:00:00.000Z",
      "lastSeenMs": 1704110400000
    }
  ],
  "activities": [
    {
      "rfid": "A1B2C3D4E5F6",
      "rssi": "-52",
      "pc": "0000",
      "time": "2024-01-01T12:00:00.000Z"
    }
  ]
}

Validation Rules
- All fields are derived from in-memory state; optional fields may be null if not yet populated
- Timestamps are ISO strings
- Arrays may be empty when no data has been received

Error Codes
- 200 on success
- 404 for unknown routes

**Section sources**
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1310-1313](file://server.js#L1310-L1313)

### Device Control: POST /api/control
- Purpose: Send device commands to change scan mode or trigger a single scan
- Authentication: None
- Rate Limiting: Not implemented; callers should debounce repeated requests
- Validation:
  - Request body must be a JSON object
  - Field mode must be one of: "single", "multi", "idle"
  - Mode values are trimmed and lowercased
  - Single scan is rejected while multi scan is active

Request
- Method: POST
- URL: /api/control
- Headers:
  - Content-Type: application/json
- Body schema:
  - mode: string "single" | "multi" | "idle"

Example Request
{
  "mode": "single"
}

Response
- Success: 200
- Error:
  - 400 invalid JSON or unsupported mode
  - 409 conflict when attempting single scan while multi scan is active
  - 413 payload too large
  - 400 malformed body

Success Response Fields
- success: boolean
- mode: string current scan mode
- single: boolean whether single scan is pending
- seq: number command sequence
- message: string human-readable result

Conflict Response Example
{
  "success": false,
  "mode": "multi",
  "single": false,
  "seq": 3,
  "message": "Hentikan multi scan sebelum single scan"
}

Behavior Notes
- On valid mode:
  - Updates internal scanMode and singlePending flags
  - Increments commandSeq and sets commandUpdatedAt
  - Publishes an MQTT command with QoS 1 and retain flag
  - Broadcasts updated snapshot to SSE clients
  - Returns 200 with updated state

Invalid Mode Response Example
{
  "success": false,
  "mode": "idle",
  "single": false,
  "seq": 3,
  "message": "Mode tidak dikenal (single/multi/idle)"
}

**Section sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)

### Statistics Reset: POST /api/reset
- Purpose: Clear telemetry counters, tag index, and activity history
- Authentication: None
- Rate Limiting: Not implemented; callers should guard against frequent resets

Request
- Method: POST
- URL: /api/reset
- Headers: none required
- Body: none required

Response
- Status: 200
- Content-Type: application/json
- Body:
  - success: boolean
  - message: string confirmation message

Example Response
{
  "success": true,
  "message": "Statistik pembacaan dibersihkan"
}

Behavior Notes
- Resets totalPackets, totalReads, duplicateReads
- Clears activities and tagIndex
- Resets duplicate logging counters
- Broadcasts updated snapshot to SSE clients

**Section sources**
- [server.js:1316-1337](file://server.js#L1316-L1337)

### Real-Time Updates: GET /api/events
- Purpose: Server-Sent Events stream delivering the latest dashboard snapshot whenever state changes
- Authentication: None
- Connection Handling:
  - Opens a long-lived connection
  - Sends initial retry directive and snapshot
  - Adds client to SSE client set
  - Removes client on close
  - Periodically sends ping frames to keep connections alive through proxies

Request
- Method: GET
- URL: /api/events
- Headers: none required

Response
- Status: 200
- Content-Type: text/event-stream
- Cache-Control: no-store
- Connection: keep-alive
- X-Accel-Buffering: no
- Initial frame:
  - retry: 2000
  - data: JSON snapshot

Event Format
- Each event is a line starting with "data: " followed by a JSON snapshot identical to GET /api/data

Example Event Frame
data: {"online":true,"device":"ESP32","totalPackets":120,...}

Notes
- If no clients are connected, broadcasts are skipped
- Failed writes remove disconnected clients from the set
- A periodic ping keeps streams alive across intermediaries

**Section sources**
- [server.js:1205-1228](file://server.js#L1205-L1228)
- [server.js:980-997](file://server.js#L980-L997)
- [server.js:1369-1375](file://server.js#L1369-L1375)

### Dashboard Integration
The embedded dashboard performs:
- Initial fetch of GET /api/data
- Rendering of status, counters, device info, unique tags, and activity history
- Connecting to GET /api/events for live updates
- Sending POST /api/control with mode "single", "multi", or "idle"
- Sending POST /api/reset to clear statistics

Client Behavior
- Uses fetch with cache: "no-store" for GET /api/data
- Parses JSON responses and updates DOM elements
- Handles SSE messages and reconnects on errors
- Disables buttons based on current scanMode and singlePending state

**Section sources**
- [server.js:367-610](file://server.js#L367-L610)

## Dependency Analysis
The HTTP server depends on:
- Node.js http module for serving requests
- Embedded MQTT broker using Aedes
- MQTT client library for bridging topics to in-memory state
- In-memory Map and arrays for tag index and activity history

External Dependencies
- aedes: embedded MQTT broker
- mqtt: MQTT client for subscribing/publishing

Runtime Ports
- HTTP port from environment variable PORT or default 3000
- MQTT broker port from environment variable MQTT_PORT or default 1883

Topic Layout
- Base topic: rsv/rfid
- Telemetry: rsv/rfid/<device>/telemetry
- Status: rsv/rfid/<device>/status
- Command: rsv/rfid/<device>/cmd

```mermaid
graph LR
HTTP["HTTP Endpoints"] --> State["In-Memory State"]
HTTP --> SSE["SSE Stream"]
HTTP --> Control["Control Logic"]
Control --> MQTTBridge["MQTT Bridge"]
MQTTBridge --> Broker["Embedded Broker"]
Broker --> Topics["Telemetry/Status/Command Topics"]
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1088-1200](file://server.js#L1088-L1200)

**Section sources**
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [package.json:1-15](file://package.json#L1-L15)

## Performance Considerations
- Request body size limit: Requests exceeding MAX_BODY_SIZE return 413
- Duplicate read deduplication window reduces redundant processing
- Tag index capped at MAX_TRACKED_TAGS; oldest entries are evicted
- Activity history capped at MAX_ACTIVITIES
- SSE ping interval prevents proxy timeouts
- Avoid excessive polling of GET /api/data; prefer SSE for real-time updates
- Use debouncing on POST /api/control to prevent rapid command bursts
- Ensure reverse proxies disable buffering for SSE endpoints

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common Issues
- Invalid JSON body: Returns 400 with message indicating invalid JSON
- Unsupported mode: Returns 400 with message listing allowed modes
- Conflict with multi scan: Returns 409 when requesting single scan during multi scan
- Payload too large: Returns 413 when body exceeds maximum size
- SSE disconnection: Client reconnects automatically; dashboard falls back to GET /api/data on error
- MQTT bridge offline: Commands are not published until bridge is connected; logs warn about unready bridge

Debugging Tips
- Check console logs for "[MQTT]" and "[CONTROL]" messages
- Verify MQTT broker is listening on expected port
- Confirm device publishes to correct telemetry and status topics
- Validate request headers and JSON structure for POST /api/control
- Inspect browser network tab for SSE events and JSON payloads

**Section sources**
- [server.js:632-732](file://server.js#L632-L732)
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)

## Conclusion
The RSV RFID Monitoring System exposes a simple HTTP interface for dashboard access, telemetry retrieval, device control, statistics reset, and real-time updates via SSE. While there is no built-in authentication or rate limiting, the server enforces input validation, payload size limits, and deduplication to maintain stability. Clients should use SSE for live updates, debounce control requests, and handle error responses gracefully.

[No sources needed since this section summarizes without analyzing specific files]

## Appendices

### Endpoint Summary
- GET /
  - Serves dashboard HTML
- GET /api/data
  - Returns JSON snapshot of telemetry and dashboard state
- POST /api/control
  - Accepts JSON with mode field; returns updated control state
- POST /api/reset
  - Clears statistics and broadcasts new snapshot
- GET /api/events
  - SSE stream pushing JSON snapshots on state changes

### Authentication and Security
- No authentication is implemented for any HTTP endpoint
- No CORS middleware is configured; browsers may block cross-origin requests unless the server is deployed origin-matching or CORS is added
- Input validation is limited to JSON parsing and mode enumeration
- Consider adding:
  - Basic or token-based authentication
  - CORS configuration for allowed origins
  - Rate limiting per IP or per route
  - HTTPS termination at a reverse proxy

### Client Implementation Examples

JavaScript Fetch
- GET /api/data
  - Use fetch with cache: "no-store"
  - Parse JSON and render dashboard fields
- POST /api/control
  - Set Content-Type: application/json
  - Send { "mode": "single" | "multi" | "idle" }
  - Handle 400, 409, 413 responses
- POST /api/reset
  - Send POST with no body
  - Update UI after success
- GET /api/events
  - Use EventSource("/api/events")
  - Parse event.data as JSON
  - Reconnect on error and fallback to GET /api/data

Python Requests
- GET /api/data
  - requests.get(url).json()
- POST /api/control
  - requests.post(url, json={"mode": "single"})
- POST /api/reset
  - requests.post(url)
- SSE streaming
  - Use sseclient or httpx streaming to read text/event-stream lines
  - Parse "data: ..." lines into JSON

cURL
- GET /api/data
  - curl http://localhost:3000/api/data
- POST /api/control
  - curl -X POST -H "Content-Type: application/json" -d '{"mode":"multi"}' http://localhost:3000/api/control
- POST /api/reset
  - curl -X POST http://localhost:3000/api/reset
- GET /api/events
  - curl -N http://localhost:3000/api/events

[No sources needed since this section provides general guidance]