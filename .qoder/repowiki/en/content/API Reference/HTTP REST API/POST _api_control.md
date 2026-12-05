# POST /api/control

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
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

## Introduction
This document describes the `POST /api/control` endpoint used to send control commands to an ESP32 RFID device through a Node.js server. The endpoint accepts a JSON body with a `mode` parameter that controls RFID scanning behavior. Supported modes are:

- `single`: Trigger one single scan.
- `multi`: Start continuous multi-tag scanning.
- `idle`: Stop scanning and return to idle state.

The server validates the request, updates internal command state, publishes the command over MQTT, and returns a JSON response containing success status, current mode, pending single-scan flag, command sequence number, and a human-readable message.

## Project Structure
The endpoint is implemented in the Node.js HTTP server. The ESP32 firmware receives commands via MQTT and applies them to the UHF RFID reader.

```mermaid
graph TB
Client["Client Application"] --> Server["Node.js HTTP Server<br/>server.js"]
Server --> MQTTBroker["Embedded MQTT Broker<br/>server.js"]
MQTTBroker --> ESP32["ESP32 Firmware<br/>src/main.cpp"]
ESP32 --> RFIDReader["UHF RFID Reader"]
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1361-1388](file://server.js#L1361-L1388)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)

**Section sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)

## Core Components
- HTTP handler for `/api/control`
- Request body parser and validator
- Command state machine (`scanMode`, `singlePending`, `commandSeq`)
- MQTT command publisher
- ESP32 command receiver and scanner controller

Key responsibilities:
- Validate `mode` value and reject invalid inputs.
- Enforce ordering using a monotonically increasing `seq`.
- Publish commands to the ESP32 command topic.
- Return consistent JSON responses.

**Section sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:620-732](file://server.js#L620-L732)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

## Architecture Overview
The control flow starts at the client, goes through the HTTP server, then into the embedded MQTT broker, and finally reaches the ESP32 firmware where the command is applied to the RFID reader.

```mermaid
sequenceDiagram
participant Client as "Client"
participant Server as "HTTP Server<br/>server.js"
participant Broker as "MQTT Broker<br/>server.js"
participant Device as "ESP32 Firmware<br/>src/main.cpp"
participant Reader as "RFID Reader"
Client->>Server : POST /api/control {mode}
Server->>Server : Validate JSON and mode
Server->>Server : Update scanMode, singlePending, commandSeq
Server->>Broker : publishCommand()
Broker-->>Device : MQTT cmd payload {mode,single,seq}
Device->>Device : applyServerCommand(mode,single,seq)
alt mode == "multi"
Device->>Reader : startMultiInventory()
else mode == "idle"
Device->>Reader : stopMultiInventory()
else mode == "single"
Device->>Device : set singlePending = true
Device->>Reader : requestRFIDScan() on next loop
end
Server-->>Client : 200 OK {success,message,mode,single,seq}
```

**Diagram sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:1361-1388](file://server.js#L1361-L1388)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)

## Detailed Component Analysis

### Endpoint Specification
- Method: `POST`
- URL: `/api/control`
- Content-Type: `application/json`
- Request Body Schema:
  - `mode` (string, required): One of `"single"`, `"multi"`, `"idle"`
- Response Schema:
  - `success` (boolean)
  - `message` (string)
  - `mode` (string): Current server-side scan mode after applying the command
  - `single` (boolean): Whether a single scan is pending
  - `seq` (number): Monotonic command sequence number

Request examples:
- Single scan:
  ```json
  { "mode": "single" }
  ```
- Multi scan:
  ```json
  { "mode": "multi" }
  ```
- Idle/stop:
  ```json
  { "mode": "idle" }
  ```

Response example (accepted command):
```json
{
  "success": true,
  "mode": "multi",
  "single": false,
  "seq": 1,
  "message": "Perintah multi scan dikirim, menunggu perangkat..."
}
```

Response example (invalid mode):
```json
{
  "success": false,
  "mode": "idle",
  "single": false,
  "seq": 0,
  "message": "Mode tidak dikenal (single/multi/idle)"
}
```

Response example (conflict when trying single while multi is active):
```json
{
  "success": false,
  "mode": "multi",
  "single": false,
  "seq": 1,
  "message": "Hentikan multi scan sebelum single scan"
}
```

Behavior by mode:
- `single`:
  - If currently in `multi` mode, reject with conflict response.
  - Otherwise, set `singlePending = true` and respond with success. The actual scan is executed on the next main loop iteration when not already active.
- `multi`:
  - Set `scanMode = "multi"` and clear `singlePending`. Respond with success.
- `idle`:
  - Set `scanMode = "idle"` and clear `singlePending`. Respond with success.

Error handling:
- Invalid or missing `mode` returns HTTP 400 with `success: false`.
- Conflict between `single` and active `multi` returns HTTP 409 with `success: false`.
- Network failures from clients should be handled by retrying with backoff; the server does not guarantee delivery beyond publishing to MQTT.

Command sequence mechanism (`cmdSeq`):
- The server increments `commandSeq` for every accepted command and includes it in both the MQTT payload and the HTTP response.
- The ESP32 compares incoming `seq` with its last known `serverCommandSeq`. If equal and already synced, the command is ignored to prevent duplicate application.
- On first valid command, the device sets `commandSynced = true` and applies the command.

MQTT forwarding:
- The server publishes the command to the device-specific command topic under the base topic `rsv/rfid/<device>/cmd`.
- The ESP32 subscribes to this topic and parses the JSON payload `{mode, single, seq}`.

**Section sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:620-732](file://server.js#L620-L732)
- [server.js:1361-1388](file://server.js#L1361-L1388)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)

### Command Sequence Flowchart
```mermaid
flowchart TD
Start(["POST /api/control"]) --> Parse["Parse JSON body"]
Parse --> Valid{"Valid JSON?"}
Valid --> |No| Err400["Return 400 {success:false, message}"]
Valid --> |Yes| ModeCheck{"mode in ['single','multi','idle']?"}
ModeCheck --> |No| Err400
ModeCheck --> |Yes| SingleConflict{"mode=='single' AND scanMode=='multi'?"}
SingleConflict --> |Yes| Err409["Return 409 {success:false, message}"]
SingleConflict --> |No| Apply["Update scanMode/singlePending/commandSeq"]
Apply --> Publish["publishCommand() to MQTT"]
Publish --> Resp["Return 200 {success:true, ...}"]
```

**Diagram sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:620-732](file://server.js#L620-L732)

### Client Implementation Examples

JavaScript (browser or Node.js with fetch):
```js
async function sendControl(mode) {
  const res = await fetch("/api/control", {
    method: "POST",
    headers: { "Content-Type": "application/json" },
    body: JSON.stringify({ mode })
  });
  const data = await res.json();
  if (!data.success) {
    console.error("Control failed:", data.message);
  } else {
    console.log("Control ok:", data);
  }
}
```

Python (requests):
```python
import requests

def send_control(mode):
    url = "/api/control"
    payload = {"mode": mode}
    resp = requests.post(url, json=payload)
    data = resp.json()
    if not data.get("success"):
        print("Control failed:", data.get("message"))
    else:
        print("Control ok:", data)
```

Notes:
- Always include `Content-Type: application/json`.
- Handle non-2xx responses and parse the JSON body to check `success`.
- For network errors, implement retries with exponential backoff and jitter.

[No sources needed since this section provides general implementation guidance]

## Dependency Analysis
The endpoint depends on:
- HTTP request parsing and validation utilities
- In-memory command state variables
- MQTT broker integration for command forwarding
- ESP32 firmware command processing and RFID reader control

```mermaid
graph LR
A["HTTP Handler<br/>server.js"] --> B["JSON Parser<br/>server.js"]
A --> C["Command State<br/>server.js"]
A --> D["MQTT Publisher<br/>server.js"]
D --> E["ESP32 Subscriber<br/>src/main.cpp"]
E --> F["Scanner Controller<br/>src/main.cpp"]
```

**Diagram sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:620-732](file://server.js#L620-L732)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

**Section sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

## Performance Considerations
- The server enforces a maximum body size to avoid large payloads.
- Commands are published immediately upon acceptance; delivery depends on MQTT connectivity.
- The ESP32 avoids re-sending multi-inventory commands while the reader is actively streaming notifications.
- Clients should avoid rapid repeated commands; use UI disabling or debounce logic.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Invalid mode:
  - Symptom: HTTP 400 with `success: false`.
  - Cause: `mode` is missing or not one of `single`, `multi`, `idle`.
  - Resolution: Ensure the request body contains a valid `mode` string.
- Conflict with multi scan:
  - Symptom: HTTP 409 with `success: false`.
  - Cause: Attempting `single` while `multi` is active.
  - Resolution: Send `idle` first, then `single`.
- No effect on device:
  - Check MQTT connectivity and device subscription to the command topic.
  - Verify `seq` values increase and match between server and device logs.
- Network failures:
  - Implement retries with backoff on the client side.
  - Inspect server logs for MQTT publish errors.

**Section sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:620-732](file://server.js#L620-L732)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

## Conclusion
The `POST /api/control` endpoint provides a simple, validated interface to control RFID scanning modes on an ESP32 device. It uses a monotonic command sequence to ensure ordered execution and integrates with an embedded MQTT broker to forward commands to the device. Clients should validate responses, handle conflicts, and implement robust error handling for network conditions.

[No sources needed since this section summarizes without analyzing specific files]