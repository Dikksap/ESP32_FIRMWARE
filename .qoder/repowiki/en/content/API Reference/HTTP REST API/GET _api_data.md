# GET /api/data

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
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
This document describes the `GET /api/data` endpoint that returns a complete dashboard state and telemetry snapshot for an ESP32-based RFID monitoring system. The endpoint is designed to be used by dashboards as a fallback when Server-Sent Events (SSE) are unavailable, and it shares the same snapshot logic with the SSE stream so both channels always show consistent data.

The response includes device identity, connection status, counters, last RFID read details, scan control state, broker connectivity, WiFi status indicators, unique tag statistics, recent activities, and more.

## Project Structure
The server is implemented in a single Node.js file that:
- Serves the dashboard HTML page
- Exposes REST endpoints including `/api/data`
- Runs an embedded MQTT broker and bridge
- Pushes real-time snapshots via SSE at `/api/events`

```mermaid
graph TB
Client["Dashboard Client"] --> HTTP["Node.js HTTP Server"]
HTTP --> DataEndpoint["GET /api/data"]
HTTP --> SSEEndpoint["GET /api/events"]
HTTP --> ControlEndpoint["POST /api/control"]
HTTP --> ResetEndpoint["POST /api/reset"]
DataEndpoint --> Snapshot["buildSnapshot()"]
SSEEndpoint --> Snapshot
Snapshot --> State["In-memory state<br/>device, counters, tags, activities"]
State --> MQTTBridge["MQTT Bridge"]
MQTTBridge --> Broker["Embedded MQTT Broker"]
Broker --> Device["ESP32 Device"]
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1088-1200](file://server.js#L1088-L1200)

**Section sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:930-977](file://server.js#L930-L977)

## Core Components
- Endpoint handler: Responds to `GET /api/data` with a JSON snapshot.
- Snapshot builder: Aggregates current device state, counters, tags, activities, and control flags into a single object.
- SSE integration: Uses the same snapshot function to push updates over `/api/events`.
- MQTT bridge: Receives telemetry and status from the ESP32 device and updates in-memory state.

Key responsibilities:
- Provide a consistent, up-to-date view of the dashboard state.
- Ensure no caching of responses so clients always see fresh data.
- Keep SSE and polling endpoints synchronized through shared state.

**Section sources**
- [server.js:1310-1313](file://server.js#L1310-L1313)
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1043-1082](file://server.js#L1043-L1082)

## Architecture Overview
The `/api/data` endpoint is part of a simple HTTP server that also serves the dashboard UI and exposes control and reset endpoints. Real-time updates flow from the ESP32 device via MQTT into the server’s in-memory state, which is then exposed either through SSE or on-demand via `/api/data`.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Server as "HTTP Server"
participant Snapshot as "buildSnapshot()"
participant MQTT as "MQTT Bridge"
participant Device as "ESP32 Device"
Browser->>Server : GET /api/data
Server->>Snapshot : buildSnapshot()
Snapshot-->>Server : { online, device, counters, rfid, ... }
Server-->>Browser : 200 OK + JSON
Note over MQTT,Device : Telemetry/status messages update in-memory state
MQTT-->>Snapshot : Updates latestData, counters, tags, activities
Snapshot-->>Server : New snapshot available via SSE
```

**Diagram sources**
- [server.js:1310-1313](file://server.js#L1310-L1313)
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1043-1082](file://server.js#L1043-L1082)

## Detailed Component Analysis

### Endpoint Specification
- Method: `GET`
- URL: `/api/data`
- Purpose: Return the full dashboard state and telemetry snapshot.
- Response: JSON object with fields described below.
- Headers:
  - `Content-Type: application/json`
  - `Cache-Control: no-store`

Response schema:
- `online`: boolean — whether the device is considered online based on status and last seen time.
- `device`: string | null — device name reported by the device.
- `deviceId`: string | null — internal device identifier.
- `counter`: number | null — device-reported counter value if present.
- `ip`: string | null — IP address of the device.
- `lastSeen`: string | null — ISO timestamp of the last heartbeat/telemetry.
- `rfid`: string — last RFID EPC read; empty string if none.
- `rssi`: string — last RSSI value; empty string if none.
- `pc`: string — last PC value; empty string if none.
- `raw`: string — raw payload field if present.
- `rfidLastSeen`: string | null — ISO timestamp of the last RFID read.
- `scanMode`: string — dashboard-side scan mode (`idle` or `multi`).
- `singlePending`: boolean — whether a single-scan command is pending.
- `commandSeq`: number — sequence number of the last dashboard command.
- `commandUpdatedAt`: string | null — ISO timestamp when the last command was updated.
- `lastCommandResult`: string — human-readable result of the last command.
- `deviceScanMode`: string | null — device-reported scan mode (`idle` or `multi`).
- `deviceCmdSeq`: number | null — device-reported command sequence.
- `brokerConnected`: boolean — whether the MQTT bridge is connected.
- `brokerPort`: number — port of the embedded MQTT broker.
- `totalPackets`: number — total packets received from the device.
- `totalReads`: number — total non-duplicate RFID reads counted by the server.
- `duplicateReads`: number — duplicate reads filtered within the dedupe window.
- `dedupeWindowMs`: number — deduplication window in milliseconds.
- `uniqueTagCount`: number — number of unique tags tracked.
- `tags`: array — list of unique tag objects sorted by most recent activity.
  - Each tag object contains:
    - `rfid`: string — EPC code.
    - `count`: number — how many times this tag has been read.
    - `rssi`: string — last RSSI for this tag.
    - `pc`: string — last PC for this tag.
    - `firstSeen`: string — ISO timestamp of first known read.
    - `lastSeen`: string — ISO timestamp of last read.
    - `lastSeenMs`: number — epoch milliseconds of last read.
- `activities`: array — recent RFID read history entries.
  - Each activity object contains:
    - `rfid`: string — EPC code.
    - `rssi`: string — RSSI value.
    - `pc`: string — PC value.
    - `time`: string — ISO timestamp of the read.

Validation rules and defaults:
- Missing or invalid numeric fields default to `null` or `0` where appropriate.
- String fields like `rfid`, `rssi`, and `pc` default to empty strings when absent.
- Timestamps are ISO strings; missing timestamps are `null`.
- Arrays may be empty if there is no data yet.

Example response:
```json
{
  "online": true,
  "device": "ESP32",
  "deviceId": "esp32-01",
  "counter": 1234,
  "ip": "192.168.1.10",
  "lastSeen": "2024-05-01T12:34:56.789Z",
  "rfid": "A1B2C3D4E5F6",
  "rssi": "-45",
  "pc": "10",
  "raw": "",
  "rfidLastSeen": "2024-05-01T12:34:56.789Z",
  "scanMode": "idle",
  "singlePending": false,
  "commandSeq": 5,
  "commandUpdatedAt": "2024-05-01T12:30:00.000Z",
  "lastCommandResult": "Single scan selesai: tag diterima",
  "deviceScanMode": "idle",
  "deviceCmdSeq": 5,
  "brokerConnected": true,
  "brokerPort": 1883,
  "totalPackets": 9876,
  "totalReads": 432,
  "duplicateReads": 12,
  "dedupeWindowMs": 10000,
  "uniqueTagCount": 7,
  "tags": [
    {
      "rfid": "A1B2C3D4E5F6",
      "count": 3,
      "rssi": "-45",
      "pc": "10",
      "firstSeen": "2024-05-01T12:00:00.000Z",
      "lastSeen": "2024-05-01T12:34:56.789Z",
      "lastSeenMs": 1714564496789
    }
  ],
  "activities": [
    {
      "rfid": "A1B2C3D4E5F6",
      "rssi": "-45",
      "pc": "10",
      "time": "2024-05-01T12:34:56.789Z"
    }
  ]
}
```

Real-time behavior and SSE relationship:
- The same snapshot function powers both `/api/data` and `/api/events`.
- When new telemetry arrives, the server broadcasts the snapshot to all SSE clients.
- If SSE disconnects, the client can poll `/api/data` to catch up without stale cache.

Client implementation example (JavaScript using fetch):
```javascript
async function fetchDashboardState() {
  const response = await fetch("/api/data", {
    cache: "no-store"
  });

  if (!response.ok) {
    throw new Error("Failed to fetch dashboard state");
  }

  return await response.json();
}

// Usage
fetchDashboardState().then(data => {
  console.log("Online:", data.online);
  console.log("RFID:", data.rfid);
  console.log("Tags:", data.tags.length);
});
```

Caching behavior:
- Responses include `Cache-Control: no-store`, instructing browsers and intermediaries not to cache the payload.
- Clients should also set `cache: "no-store"` in fetch options to ensure fresh data.

Error handling:
- The endpoint returns `200 OK` with a valid JSON body under normal conditions.
- Network errors or malformed requests are handled by the underlying HTTP layer; the client should check `response.ok` and handle exceptions.

**Section sources**
- [server.js:1310-1313](file://server.js#L1310-L1313)
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:620-628](file://server.js#L620-L628)
- [server.js:368-383](file://server.js#L368-L383)

## Dependency Analysis
The `/api/data` endpoint depends on:
- In-memory state variables holding device info, counters, tags, and activities.
- The snapshot builder that aggregates these values into a response object.
- MQTT bridge updates that refresh the in-memory state upon receiving telemetry and status messages.

```mermaid
flowchart TD
Start(["GET /api/data"]) --> Build["buildSnapshot()"]
Build --> OnlineCheck{"Device online?"}
OnlineCheck --> |Yes| IncludeFields["Include device, counters, rfid, etc."]
OnlineCheck --> |No| FallbackNulls["Use null/default values"]
IncludeFields --> Tags["Collect tags and activities"]
FallbackNulls --> Tags
Tags --> Response["Return JSON with Cache-Control: no-store"]
```

**Diagram sources**
- [server.js:1310-1313](file://server.js#L1310-L1313)
- [server.js:930-977](file://server.js#L930-L977)

**Section sources**
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1043-1082](file://server.js#L1043-L1082)

## Performance Considerations
- The snapshot is built from in-memory structures, making it fast for frequent polling.
- Deduplication limits redundant counts and keeps `duplicateReads` accurate.
- Tag tracking is bounded by a maximum count to prevent unbounded memory growth.
- Activities are limited to a fixed size to avoid excessive payload sizes.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Empty or stale data: Ensure the device is publishing telemetry and status via MQTT. Check broker connectivity and logs.
- High duplicateReads: Verify RF environment and dedupe window settings; consider adjusting timing or antenna placement.
- No tags or activities: Confirm the device is sending RFID payloads and that the server is receiving them.
- SSE vs polling: If SSE fails, fall back to polling `/api/data` with `cache: "no-store"`.

**Section sources**
- [server.js:1043-1082](file://server.js#L1043-L1082)
- [server.js:1310-1313](file://server.js#L1310-L1313)

## Conclusion
The `GET /api/data` endpoint provides a reliable, non-cached snapshot of the entire dashboard state, including device status, telemetry, scan control, and tag statistics. It complements the SSE stream by offering a consistent fallback mechanism. Clients should use `cache: "no-store"` and handle network errors gracefully. The endpoint’s design ensures consistency between polling and real-time updates through shared state and snapshot logic.

[No sources needed since this section summarizes without analyzing specific files]