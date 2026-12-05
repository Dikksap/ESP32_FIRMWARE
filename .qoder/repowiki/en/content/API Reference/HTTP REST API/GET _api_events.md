# GET /api/events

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
This document describes the Server-Sent Events (SSE) endpoint `GET /api/events` implemented by the Node.js server. It explains the HTTP method, URL pattern, long-lived connection behavior, SSE protocol details, automatic reconnection, ping mechanism, event payload structure, JavaScript client usage, connection management, browser compatibility, fallback strategies, and how it integrates with the dashboard to reduce polling overhead compared to the snapshot endpoint `/api/data`.

## Project Structure
The SSE implementation is part of a single-file Node.js server that also serves the dashboard HTML, handles MQTT telemetry/status, and exposes additional REST endpoints for control and reset operations. The SSE route is handled inside the HTTP request handler, while a background interval sends periodic keep-alive comments to all connected clients.

```mermaid
graph TB
Browser["Browser Dashboard"] --> HTTP["Node.js HTTP Server"]
HTTP --> SSE["GET /api/events<br/>text/event-stream"]
HTTP --> Data["GET /api/data<br/>JSON snapshot"]
HTTP --> Control["POST /api/control"]
HTTP --> Reset["POST /api/reset"]
HTTP --> MQTTBridge["MQTT Bridge"]
MQTTBridge --> Broker["Embedded MQTT Broker"]
Broker --> ESP["ESP32 RFID Device"]
SSE --> KeepAlive["Interval Ping every 20s"]
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1361-1389](file://server.js#L1361-L1389)

**Section sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1361-1389](file://server.js#L1361-L1389)

## Core Components
- SSE route handler: Accepts `GET /api/events`, sets SSE headers, writes an initial retry directive and snapshot, registers the response as a client, and removes it on close.
- Snapshot builder: Produces the same JSON object used by `/api/data`.
- Broadcast function: Pushes the latest snapshot to all registered SSE clients whenever state changes.
- Keep-alive interval: Writes a comment line every 20 seconds to keep proxies and browsers from closing idle streams.
- Client registry: A Set tracks active SSE responses so broadcasts can be fan-outed efficiently.

Key responsibilities are implemented in the HTTP handler, snapshot builder, broadcast loop, and service startup logic.

**Section sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1368-1375](file://server.js#L1368-L1375)

## Architecture Overview
The SSE endpoint provides a persistent, unidirectional data channel from the server to the browser. When new telemetry arrives via MQTT, the server updates its internal state and immediately pushes a full snapshot to all connected SSE clients. The dashboard uses the native `EventSource` API to connect, parse messages, and render the UI. If the stream disconnects, the browser automatically reconnects; the dashboard also polls `/api/data` on error to ensure the UI stays fresh.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Server as "Node.js HTTP Server"
participant State as "In-Memory State"
participant MQTT as "MQTT Bridge/Broker"
participant ESP as "ESP32 Device"
Browser->>Server : GET /api/events
Server-->>Browser : 200 text/event-stream + retry : 2000
Server-->>Browser : data : {snapshot}
Note over Browser,Server : Long-lived SSE connection
ESP->>MQTT : Publish telemetry/status
MQTT->>Server : Message received
Server->>State : Update latestData, counters, tags
Server->>Server : buildSnapshot()
Server-->>Browser : data : {snapshot}
Note over Server : Every 20s write " : ping\n\n" to keep proxy alive
```

**Diagram sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1368-1375](file://server.js#L1368-L1375)
- [server.js:1168-1189](file://server.js#L1168-L1189)

## Detailed Component Analysis

### Endpoint Specification
- Method: `GET`
- URL: `/api/events`
- Response type: `text/event-stream`
- Headers:
  - `Content-Type: text/event-stream`
  - `Cache-Control: no-store`
  - `Connection: keep-alive`
  - `X-Accel-Buffering: no`
- Initial directives:
  - `retry: 2000` instructs the client to attempt reconnection after 2000 ms if the connection drops.
  - First message contains a complete snapshot JSON object identical to `/api/data`.

Behavior:
- The server keeps the connection open until the client closes it or the process exits.
- Each new connection is added to the active client set and removed when the request closes.
- On any state change, the server fans out the latest snapshot to all connected clients.

**Section sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)

### SSE Protocol Details
- Event stream format:
  - Lines start with `data: ` followed by a JSON string, terminated by two newline characters (`\n\n`).
  - Comments like `: ping\n\n` are sent periodically to keep intermediaries from timing out.
- Automatic reconnection:
  - The `retry: 2000` directive tells the browser’s `EventSource` to reconnect after 2 seconds on failure.
- Ping mechanism:
  - A background interval writes a comment line every 20 seconds to all active clients.
  - This prevents reverse proxies and some browsers from dropping idle connections.

```mermaid
flowchart TD
Start(["Client connects"]) --> Headers["Set SSE headers"]
Headers --> Retry["Write 'retry: 2000'"]
Retry --> Initial["Write initial snapshot as 'data: {...}'"]
Initial --> Register["Register response in client set"]
Register --> Wait["Wait for events or close"]
Wait --> Change{"State changed?"}
Change --> |Yes| Broadcast["Fan-out latest snapshot to all clients"]
Change --> |No| PingCheck{"Every 20s"}
PingCheck --> |Yes| SendPing["Write ': ping\\n\\n'"]
SendPing --> Wait
Broadcast --> Wait
Wait --> Close{"Client closed?"}
Close --> |Yes| Unregister["Remove from client set"]
Unregister --> End(["Stream ends"])
Close --> |No| Wait
```

**Diagram sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:980-997](file://server.js#L980-L997)
- [server.js:1368-1375](file://server.js#L1368-L1375)

### Event Payload Structure
The SSE event payload is a JSON object produced by the snapshot builder. It contains the same fields returned by `/api/data`, including device status, counters, tag lists, activity history, scan mode, command sequence, broker connectivity, and timestamps. This ensures the dashboard renders identically whether it receives data via SSE or a direct poll.

Fields include:
- `online`: Derived from device status and last-seen time.
- `device`, `deviceId`, `counter`, `ip`, `lastSeen`.
- `rfid`, `rssi`, `pc`, `raw`, `rfidLastSeen`.
- `scanMode`, `singlePending`, `commandSeq`, `commandUpdatedAt`, `lastCommandResult`.
- `deviceScanMode`, `deviceCmdSeq`.
- `brokerConnected`, `brokerPort`.
- `totalPackets`, `totalReads`, `duplicateReads`, `dedupeWindowMs`.
- `uniqueTagCount`, `tags`, `activities`.

Because both `/api/events` and `/api/data` use the same snapshot builder, there is no divergence between real-time pushes and polled snapshots.

**Section sources**
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1309-1313](file://server.js#L1309-L1313)

### JavaScript Client Implementation
The embedded dashboard demonstrates a minimal `EventSource` client:
- Connects to `/api/events`.
- Uses `onmessage` to parse `event.data` as JSON and render the dashboard.
- Uses `onerror` to call the polling function for `/api/data` as a fallback when the stream fails.

Recommended practices:
- Always handle `onerror` to recover gracefully.
- Avoid storing large payloads in memory beyond what the UI needs.
- Reuse a single `EventSource` instance per page lifecycle.

```mermaid
sequenceDiagram
participant Page as "Dashboard Page"
participant ES as "EventSource"
participant Server as "GET /api/events"
Page->>ES : new EventSource("/api/events")
ES->>Server : GET /api/events
Server-->>ES : 200 text/event-stream + retry : 2000
Server-->>ES : data : {snapshot}
ES-->>Page : onmessage(event)
Page->>Page : renderDashboard(JSON.parse(event.data))
alt Connection lost
ES-->>Page : onerror()
Page->>Server : GET /api/data
Server-->>Page : JSON snapshot
Page->>Page : renderDashboard(data)
end
```

**Diagram sources**
- [server.js:544-561](file://server.js#L544-L561)
- [server.js:1202-1228](file://server.js#L1202-L1228)

### Connection Management
- Registration: Each SSE response is added to a Set when the connection is established.
- Cleanup: The response is removed from the Set when the client closes the request.
- Fan-out: On state changes, the server iterates over the Set and writes the snapshot frame to each client.
- Error handling during broadcast: If writing to a client throws, the client is removed from the Set to avoid repeated failures.

```mermaid
classDiagram
class Server {
+handleRequest(req, res)
+broadcastSnapshot()
+buildSnapshot()
}
class SSEClient {
+write(frame)
+close()
}
class ClientSet {
+add(res)
+delete(res)
+size
}
Server --> ClientSet : "tracks active responses"
Server --> SSEClient : "writes frames"
```

**Diagram sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:980-997](file://server.js#L980-L997)

**Section sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:980-997](file://server.js#L980-L997)

### Browser Compatibility and Fallback Strategies
- Native support: Modern browsers implement `EventSource` for SSE.
- Proxy considerations: Some proxies may buffer or drop long-lived connections. The server sets `X-Accel-Buffering: no` and sends periodic comments to mitigate this.
- Fallback strategy: The dashboard falls back to polling `/api/data` on `onerror`, ensuring the UI remains responsive even if SSE is blocked or fails.

[No sources needed since this section provides general guidance]

### Integration With Real-Time Updates and Polling Reduction
- Real-time push: Whenever MQTT telemetry or status changes, the server calls the broadcast function, which fans out the latest snapshot to all SSE clients.
- Reduced polling: Instead of the dashboard polling `/api/data` at a fixed interval, it maintains one SSE connection and updates only when the server pushes new data.
- Safety net: The dashboard still polls `/api/data` on error to recover quickly if the SSE stream breaks.

```mermaid
flowchart LR
MQTT["MQTT Telemetry/Status"] --> Update["Update In-Memory State"]
Update --> Build["buildSnapshot()"]
Build --> Push["Push to all SSE clients"]
Push --> Dashboard["Dashboard renders in real-time"]
Dashboard --> Fallback["On error, poll /api/data"]
```

**Diagram sources**
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1168-1189](file://server.js#L1168-L1189)
- [server.js:544-561](file://server.js#L544-L561)

**Section sources**
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:544-561](file://server.js#L544-L561)

## Dependency Analysis
The SSE endpoint depends on:
- HTTP server routing for `/api/events`.
- Snapshot builder shared with `/api/data`.
- Broadcast function triggered by MQTT handlers and control/reset endpoints.
- Background interval for keep-alive pings.

```mermaid
graph TB
Route["HTTP Route /api/events"] --> Snapshot["buildSnapshot()"]
Route --> Registry["sseClients Set"]
MQTT["MQTT Handlers"] --> Broadcast["broadcastSnapshot()"]
Control["POST /api/control"] --> Broadcast
Reset["POST /api/reset"] --> Broadcast
Interval["setInterval 20s"] --> Pings["Write ': ping\\n\\n'"]
Broadcast --> Registry
Pings --> Registry
```

**Diagram sources**
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:1368-1375](file://server.js#L1368-L1375)

**Section sources**
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:1368-1375](file://server.js#L1368-L1375)

## Performance Considerations
- Single source of truth: Both SSE and `/api/data` use the same snapshot builder, avoiding redundant computation.
- Fan-out cost: Broadcasting writes to all active clients; consider limiting concurrent clients or batching if the number grows large.
- Deduplication window: Server-side deduplication reduces noise before broadcasting.
- Keep-alive frequency: The 20-second ping balances proxy timeouts with network overhead.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and remedies:
- No data received: Verify the browser console for `onerror`; the dashboard will fall back to polling `/api/data`.
- Stream drops frequently: Ensure proxies allow long-lived connections and do not buffer SSE; the server sets appropriate headers and sends periodic comments.
- Stale UI after reconnect: Confirm the client parses `event.data` as JSON and calls the rendering function.
- High CPU or memory: Monitor the number of active SSE clients and ensure cleanup occurs on request close.

**Section sources**
- [server.js:544-561](file://server.js#L544-L561)
- [server.js:1202-1228](file://server.js#L1202-L1228)

## Conclusion
The `GET /api/events` endpoint delivers real-time dashboard updates using the SSE protocol. It establishes a long-lived connection, sends an initial snapshot, pushes updated snapshots on state changes, and maintains the stream with periodic comments. The dashboard uses `EventSource` for efficient real-time rendering and falls back to polling `/api/data` on errors. This design minimizes polling overhead while providing robust resilience against connection interruptions.