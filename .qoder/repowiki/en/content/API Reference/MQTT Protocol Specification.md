# MQTT Protocol Specification

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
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
This document specifies the MQTT protocol used by the RSV RFID Monitoring System. It covers the topic hierarchy, message schemas for telemetry and status, command syntax for scan control, connection management including Last Will and Testament, reconnection handling, broker configuration, security settings, performance tuning, client implementation examples, and troubleshooting guidance. The system consists of an ESP32 device that publishes RFID telemetry and a Node.js server hosting an embedded MQTT broker, dashboard, and bridge to push commands back to devices.

## Project Structure
The project contains:
- An ESP32 firmware implementing MQTT publishing, subscription, heartbeat, frame parsing, and scan control.
- A Node.js server providing an HTTP dashboard, embedded MQTT broker via Aedes, and a bridge client that subscribes to device topics and publishes commands.

```mermaid
graph TB
subgraph "ESP32 Device"
E["ESP32 Firmware<br/>PubSubClient"]
end
subgraph "Node.js Server"
B["Aedes Broker<br/>Port 1883"]
BR["Bridge Client<br/>rsv-server-bridge"]
H["HTTP Dashboard<br/>/api/events, /api/data, /api/control"]
end
E --> |"MQTT publish"| B
B --> |"MQTT message"| BR
BR --> |"MQTT publish retained"| B
B --> |"MQTT subscribe"| E
H --> |"HTTP REST + SSE"| Browser["Browser Dashboard"]
BR --> |"State update"| H
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1389](file://server.js#L1202-L1389)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)

**Section sources**
- [server.js:1-23](file://server.js#L1-L23)
- [main.cpp:183-211](file://src/main.cpp#L183-L211)
- [app_config.h:19-42](file://src/app_config.h#L19-L42)

## Core Components
- Topic base: rsv/rfid
- Device identity: derived from MAC address as esp32-XXXXXX
- Topics per device:
  - rsv/rfid/{device}/telemetry
  - rsv/rfid/{device}/status
  - rsv/rfid/{device}/cmd
- Telemetry payload fields include device, deviceId, status, counter, rfid, rssi, pc, raw, event, scan, cmdSeq, uptime.
- Status payload is a simple string: online or offline.
- Command payload includes mode (single/multi/idle), single flag, seq number, and optional debug flag.

Key responsibilities:
- ESP32 publishes telemetry and status, subscribes to commands, handles heartbeat and scan modes.
- Server hosts broker, bridges messages into dashboard state, and publishes commands with QoS 1 and retain.

**Section sources**
- [main.cpp:1025-1046](file://src/main.cpp#L1025-L1046)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1043-1082](file://server.js#L1043-L1082)

## Architecture Overview
The bidirectional flow uses MQTT over TCP on port 1883. The ESP32 connects using its device ID, sets LWT to offline, publishes online on connect, and subscribes to its command topic. The server runs an embedded broker, subscribes to telemetry and status, updates internal state, and pushes snapshots to the browser via SSE. Commands are published from the server to the device’s command topic with QoS 1 and retain.

```mermaid
sequenceDiagram
participant Dev as "ESP32 Device"
participant Broker as "Aedes Broker"
participant Bridge as "Server Bridge Client"
participant Dash as "Dashboard UI"
Dev->>Broker : CONNECT clientId=esp32-XXXXXX, LWT=statusTopic/offline
Broker-->>Dev : CONNACK
Dev->>Broker : PUBLISH statusTopic "online" (retain=true)
Dev->>Broker : SUBSCRIBE commandTopic (QoS 1)
Dev->>Broker : PUBLISH telemetryTopic JSON (event/tag|heartbeat|single_done)
Broker-->>Bridge : MESSAGE telemetryTopic/device/telemetry
Bridge->>Bridge : Update state, dedupe tags, activities
Bridge-->>Dash : SSE data : snapshot JSON
Dash->>Bridge : POST /api/control {mode}
Bridge->>Broker : PUBLISH commandTopic/device/cmd {mode,single,seq} (QoS 1, retain=true)
Broker-->>Dev : MESSAGE commandTopic/device/cmd
Dev->>Broker : PUBLISH telemetryTopic JSON (scan updated, cmdSeq echoed)
```

**Diagram sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1043-1082](file://server.js#L1043-L1082)
- [server.js:1130-1200](file://server.js#L1130-L1200)
- [server.js:1230-1307](file://server.js#L1230-L1307)

## Detailed Component Analysis

### MQTT Topic Hierarchy
- Base prefix: rsv/rfid
- Per-device topics:
  - rsv/rfid/{device}/telemetry: JSON telemetry from device
  - rsv/rfid/{device}/status: plain text online/offline
  - rsv/rfid/{device}/cmd: JSON command from server

Device identity construction:
- Device ID is built from WiFi MAC address as esp32-XXXXXX.
- Topic strings are normalized by trimming leading/trailing slashes and defaulting to rsv/rfid if empty.

```mermaid
flowchart TD
Start(["Build Device Identity"]) --> Mac["Read WiFi MAC<br/>Format esp32-XXXXXX"]
Mac --> Normalize["Normalize topicBase<br/>Trim '/' and whitespace"]
Normalize --> Topics["Compose topics:<br/>base/device/telemetry<br/>base/device/status<br/>base/device/cmd"]
Topics --> End(["Ready for MQTT"])
```

**Diagram sources**
- [main.cpp:1025-1046](file://src/main.cpp#L1025-L1046)

**Section sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [app_config.h:19-42](file://src/app_config.h#L19-L42)
- [app_config.cpp:29-58](file://src/app_config.cpp#L29-L58)

### Telemetry Message Schema
Telemetry is published as JSON on rsv/rfid/{device}/telemetry. Fields include:
- device: string, e.g., ESP32-DEVKIT-V1
- deviceId: string, esp32-XXXXXX
- status: string, typically online
- counter: number, packet/read counter
- rfid: string, uppercase EPC when present
- rssi: string, hex RSSI value
- pc: string, hex PC word
- raw: string, raw frame hex
- event: string, tag | heartbeat | single_done
- scan: string, multi | idle
- cmdSeq: number, echoed command sequence
- uptime: number, seconds since boot

Validation and normalization on the server side:
- deviceId is set from the connecting client ID.
- rfid is uppercased and trimmed.
- event defaults to tag if rfid is present; otherwise heartbeat unless single_done.
- scan maps to multi or idle based on device-reported scan field.

```mermaid
classDiagram
class TelemetryPayload {
+string device
+string deviceId
+string status
+number counter
+string rfid
+string rssi
+string pc
+string raw
+string event
+string scan
+number cmdSeq
+number uptime
}
```

**Diagram sources**
- [main.cpp:1085-1103](file://src/main.cpp#L1085-L1103)
- [server.js:738-800](file://server.js#L738-L800)
- [server.js:1043-1082](file://server.js#L1043-L1082)

**Section sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [server.js:738-924](file://server.js#L738-L924)

### Status Message Schema
Status is a plain text string published on rsv/rfid/{device}/status:
- online: device connected and reporting
- offline: device disconnected or LWT triggered

Behavior:
- On successful connect, device publishes online with retain=true.
- On disconnect, device publishes offline with retain=true.
- LWT is configured to publish offline if connection drops without clean disconnect.
- Server updates deviceStatus and broadcasts snapshot.

```mermaid
stateDiagram-v2
[*] --> Offline
Offline --> Online : "CONNECT + PUBLISH 'online' (retain)"
Online --> Offline : "DISCONNECT or LWT triggers 'offline'"
Offline --> Online : "Reconnect + PUBLISH 'online'"
```

**Diagram sources**
- [main.cpp:1194-1249](file://src/main.cpp#L1194-L1249)
- [main.cpp:1278-1288](file://src/main.cpp#L1278-L1288)
- [server.js:1073-1082](file://server.js#L1073-L1082)

**Section sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [server.js:1073-1082](file://server.js#L1073-L1082)

### Command Syntax and Scan Modes
Commands are published on rsv/rfid/{device}/cmd as JSON:
- mode: string, one of single, multi, idle
- single: boolean, true to trigger a one-shot single scan
- seq: number, incrementing sequence for idempotency
- debug: boolean, optional runtime toggle for frame dump

Server behavior:
- Accepts POST /api/control with mode.
- Validates mode and enforces constraints (e.g., cannot start single while multi is active).
- Increments seq and publishes command with QoS 1 and retain=true.
- Tracks singlePending and lastCommandResult for dashboard feedback.

Device behavior:
- Subscribes to commandTopic with QoS 1.
- Parses JSON, applies mode, toggles single flag, echoes cmdSeq in telemetry.
- Starts/stops multi inventory accordingly.

```mermaid
flowchart TD
Ctrl(["POST /api/control {mode}"]) --> Validate{"Mode valid?"}
Validate --> |No| Error["Return 400 with message"]
Validate --> |Yes| SetState["Set scanMode/singlePending<br/>Increment seq"]
SetState --> Publish["Publish commandTopic/device/cmd<br/>{mode,single,seq}<br/>QoS 1, retain=true"]
Publish --> Ack["Device receives command<br/>Apply mode, echo cmdSeq"]
Ack --> Feedback["Update dashboard via SSE"]
```

**Diagram sources**
- [server.js:1230-1307](file://server.js#L1230-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

**Section sources**
- [server.js:1230-1307](file://server.js#L1230-L1307)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

### Connection Management, LWT, and Reconnection Handling
ESP32 connection setup:
- Sets broker host/port, buffer size, keepalive, socket timeout, and callback.
- Connects with clientId=deviceId, optional username/password, LWT topic=statusTopic, LWT message="offline", retain=true.
- After connect, publishes "online" on statusTopic and subscribes to commandTopic.
- Heartbeat publishes full telemetry periodically.

Reconnection:
- mqttLoop checks WiFi and broker connectivity.
- If not connected, retries after MQTT_RETRY_INTERVAL.
- On disconnect, publishes "offline" with retain and disconnects cleanly.

Server bridge:
- Connects to local broker with clientId=rsv-server-bridge, keepalive=30, reconnectPeriod=2000.
- Subscribes to telemetry and status with wildcard patterns.
- Handles errors and offline events.

```mermaid
sequenceDiagram
participant Dev as "ESP32"
participant Broker as "Broker"
participant Bridge as "Bridge Client"
Dev->>Broker : CONNECT (clientId, LWT offline)
Broker-->>Dev : CONNACK
Dev->>Broker : PUBLISH statusTopic "online" (retain)
Dev->>Broker : SUBSCRIBE commandTopic (QoS 1)
Note over Dev,Broker : Periodic heartbeat telemetry
alt Network failure
Dev->>Broker : DISCONNECT or drop
Broker-->>Dev : LWT "offline" (retain)
Dev->>Dev : Retry after interval
end
Bridge->>Broker : CONNECT (clientId=rsv-server-bridge)
Broker-->>Bridge : CONNACK
Bridge->>Broker : SUBSCRIBE rsv/rfid/+/telemetry, rsv/rfid/+/status (QoS 1)
```

**Diagram sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:1251-1288](file://src/main.cpp#L1251-L1288)
- [server.js:1130-1200](file://server.js#L1130-L1200)

**Section sources**
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [server.js:1130-1200](file://server.js#L1130-L1200)

### Broker Configuration, Security Settings, and Performance Tuning
Embedded broker:
- Uses Aedes created asynchronously.
- Listens on MQTT_PORT (default 1883) bound to 0.0.0.0.
- Logs client connections and disconnections.

Security:
- Optional username/password supported by ESP32 PubSubClient connect call.
- No authentication enforced by the embedded broker in this code; credentials are passed only if provided.

Performance tuning:
- ESP32:
  - MQTT_BUFFER_SIZE = 768
  - MQTT_PAYLOAD_SIZE = 768
  - MQTT_KEEP_ALIVE_SEC = 15
  - MQTT_SOCKET_TIMEOUT_SEC = 2
  - MQTT_RETRY_INTERVAL = 5000 ms
- Server:
  - OFFLINE_TIMEOUT = 15000 ms
  - MAX_BODY_SIZE = 10000 bytes
  - MAX_ACTIVITIES = 20
  - SERVER_DEDUPE_MS = 10000 ms
  - MAX_TRACKED_TAGS = 300
  - SSE_PING_MS = 20000 ms
  - Bridge keepalive = 30 s, reconnectPeriod = 2000 ms

Configuration persistence:
- AppConfig stores ssid, wifiPassword, mqttHost, mqttPort, mqttUser, mqttPassword, topicBase.
- Validation ensures no wildcards or control characters in topicBase and host.

**Section sources**
- [server.js:10-23](file://server.js#L10-L23)
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [server.js:1130-1200](file://server.js#L1130-L1200)
- [main.cpp:183-191](file://src/main.cpp#L183-L191)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [app_config.h:19-42](file://src/app_config.h#L19-L42)
- [app_config.cpp:29-58](file://src/app_config.cpp#L29-L58)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)

### Client Implementation Examples
ESP32 client:
- Initialize PubSubClient with network client.
- Configure broker host/port, buffer sizes, keepalive, socket timeout.
- Build device identity and topics.
- Connect with LWT, publish online, subscribe to command topic.
- Publish telemetry with event types and scan mode.
- Handle incoming commands and apply scan modes.

Server bridge client:
- Connect to local broker with clientId=rsv-server-bridge.
- Subscribe to telemetry and status with wildcard patterns.
- Parse messages, update state, broadcast snapshot via SSE.
- Publish commands with QoS 1 and retain.

These flows are implemented in the referenced source files. Refer to the section sources for exact line ranges.

**Section sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [server.js:1130-1200](file://server.js#L1130-L1200)

## Dependency Analysis
Component dependencies:
- main.cpp depends on app_config.h/cpp for configuration validation and NVS storage.
- main.cpp uses PubSubClient for MQTT operations.
- server.js uses Aedes for broker, net for TCP server, and mqtt for bridge client.
- server.js exposes HTTP endpoints for dashboard and control.

```mermaid
graph LR
Main["main.cpp"] --> ConfigH["app_config.h"]
Main --> ConfigCpp["app_config.cpp"]
Main --> PubSub["PubSubClient"]
Server["server.js"] --> Aedes["Aedes Broker"]
Server --> Net["net.createServer"]
Server --> MqttLib["mqtt bridge client"]
Server --> Http["http.createServer"]
```

**Diagram sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [server.js:1-15](file://server.js#L1-L15)
- [server.js:1088-1200](file://server.js#L1088-L1200)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [server.js:1-15](file://server.js#L1-L15)

## Performance Considerations
- Deduplication:
  - ESP32 filters duplicate EPC within a TTL window to reduce MQTT traffic.
  - Server deduplicates reads within SERVER_DEDUPE_MS and caps tracked tags at MAX_TRACKED_TAGS.
- Activity limits:
  - Server keeps only MAX_ACTIVITIES recent readings.
- Heartbeats:
  - ESP32 sends periodic heartbeats to maintain liveness and sync state.
- Keepalive and timeouts:
  - Adjust MQTT_KEEP_ALIVE_SEC and MQTT_SOCKET_TIMEOUT_SEC for network conditions.
  - Bridge keepalive and reconnectPeriod tuned for stability.
- Payload sizing:
  - MQTT_PAYLOAD_SIZE and MAX_BODY_SIZE protect against oversized payloads.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Device shows offline:
  - Verify LWT is configured and statusTopic publishes offline on disconnect.
  - Check MQTT_RETRY_INTERVAL and ensure WiFi is connected before attempting connect.
- No telemetry received:
  - Confirm telemetryTopic matches rsv/rfid/{device}/telemetry.
  - Ensure device publishes event types correctly (tag, heartbeat, single_done).
  - Validate JSON payload fields and sizes within MQTT_PAYLOAD_SIZE.
- Commands not applied:
  - Ensure commandTopic matches rsv/rfid/{device}/cmd.
  - Check QoS 1 and retain flags on server-side publish.
  - Verify seq increments and device echoes cmdSeq in telemetry.
- Duplicate reads:
  - Tune EPC_DUPLICATE_TTL on ESP32 and SERVER_DEDUPE_MS on server.
  - Monitor duplicateReads counter and dedupe logs.
- Broker connectivity:
  - Confirm MQTT_PORT is open and accessible from ESP32.
  - Check bridge client connection logs and error events.

**Section sources**
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [server.js:1043-1082](file://server.js#L1043-L1082)
- [server.js:1130-1200](file://server.js#L1130-L1200)

## Conclusion
The RSV RFID Monitoring System uses a clear MQTT topic hierarchy and well-defined message schemas to exchange telemetry, status, and commands between ESP32 devices and a Node.js server. Connection management leverages LWT for reliable offline detection, while reconnection logic ensures resilience. The embedded broker simplifies deployment, and performance tuning parameters help manage high-frequency RFID data. By following this specification, developers can implement compatible clients and troubleshoot connectivity issues effectively.