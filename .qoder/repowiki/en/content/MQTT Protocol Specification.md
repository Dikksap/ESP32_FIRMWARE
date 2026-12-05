# MQTT Protocol Specification

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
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
This document specifies the MQTT protocol used by the RSV RFID Monitoring System. It defines the topic hierarchy, message schemas for telemetry and status, command formats for scan control, bidirectional communication patterns, heartbeat mechanisms, error handling strategies, and integration guidelines for external MQTT clients. The specification is derived from the ESP32 firmware and Node.js server implementation.

## Project Structure
The system consists of:
- ESP32 firmware that reads UHF RFID tags via UART, validates frames, publishes telemetry and status over MQTT, subscribes to commands, and controls the reader.
- A Node.js server that embeds an MQTT broker (Aedes), bridges device messages to a dashboard, exposes HTTP endpoints for control and snapshots, and pushes real-time updates via Server-Sent Events.

```mermaid
graph TB
subgraph "ESP32 Device"
E["ESP32 Firmware<br/>main.cpp"]
C["App Config<br/>app_config.h / app_config.cpp"]
R["RFID Reader (UART)"]
end
subgraph "Server"
B["MQTT Broker (Aedes)<br/>server.js"]
H["HTTP + SSE Dashboard<br/>server.js"]
end
E --> |Publish/Subscribe| B
H --> |HTTP/SSE| B
E --- R
C --> E
```

**Diagram sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [app_config.h:19-38](file://src/app_config.h#L19-L38)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [server.js:1130-1199](file://server.js#L1130-L1199)
- [server.js:1230-1307](file://server.js#L1230-L1307)

**Section sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [app_config.h:19-38](file://src/app_config.h#L19-L38)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [server.js:1130-1199](file://server.js#L1130-L1199)
- [server.js:1230-1307](file://server.js#L1230-L1307)

## Core Components
- Topic hierarchy:
  - Telemetry: rsv/rfid/{device}/telemetry
  - Status: rsv/rfid/{device}/status
  - Command: rsv/rfid/{device}/cmd
- Device identity:
  - deviceId is derived from MAC address or defaults to esp32-devkit.
- Default base topic:
  - rsv/rfid (configurable).

Message payloads are JSON. Telemetry includes fields such as device, deviceId, status, counter, rfid, rssi, pc, raw, event, scan, cmdSeq, uptime. Status uses simple strings "online"/"offline". Commands include mode, single, seq.

**Section sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [main.cpp:1085-1103](file://src/main.cpp#L1085-L1103)
- [main.cpp:1233-1249](file://src/main.cpp#L1233-L1249)
- [main.cpp:1379-1401](file://src/main.cpp#L1379-L1401)
- [app_config.h:19-38](file://src/app_config.h#L19-L38)
- [server.js:1019-1037](file://server.js#L1019-L1037)
- [server.js:1146-1189](file://server.js#L1146-L1189)

## Architecture Overview
The ESP32 connects to an MQTT broker, publishes telemetry and status, and subscribes to commands. The server runs an embedded broker, bridges device messages to a dashboard, and exposes HTTP endpoints for control and snapshots. Heartbeats ensure liveness; Last Will Topic indicates offline state.

```mermaid
sequenceDiagram
participant Dev as "ESP32 Device"
participant Broker as "MQTT Broker"
participant Bridge as "Server Bridge"
participant Dash as "Dashboard (SSE)"
Dev->>Broker : CONNECT (clientId=deviceId, LWT=statusTopic=offline)
Broker-->>Dev : CONNACK
Dev->>Broker : PUBLISH statusTopic "online" (retain=true)
Dev->>Broker : SUBSCRIBE commandTopic QoS 1
Note over Dev,Broker : Periodic heartbeats on telemetryTopic with event="heartbeat"
Dev->>Broker : PUBLISH telemetryTopic {event : "tag", rfid,rssi,pc,raw,...}
Broker-->>Bridge : Message routed to bridge subscription
Bridge->>Dash : SSE snapshot update
Dash->>Broker : POST /api/control -> publishCommand()
Broker-->>Dev : PUBLISH commandTopic {mode,single,seq} (retain=true, QoS 1)
Dev-->>Broker : PUBLISH telemetryTopic {event : "single_done" or "tag"}
```

**Diagram sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1130-1199](file://server.js#L1130-L1199)
- [server.js:1230-1307](file://server.js#L1230-L1307)

## Detailed Component Analysis

### Topic Hierarchy and Naming
- Base topic: rsv/rfid (default).
- Full topics:
  - rsv/rfid/{device}/telemetry
  - rsv/rfid/{device}/status
  - rsv/rfid/{device}/cmd
- Device ID derivation:
  - Lowercase MAC-derived suffix appended to "esp32-" if available; otherwise "esp32-devkit".

```mermaid
flowchart TD
Start(["Build Device Identity"]) --> Mac["Read WiFi MAC"]
Mac --> Normalize["Normalize topicBase (trim slashes)"]
Normalize --> BuildTopics["Build telemetry/status/cmd topics"]
BuildTopics --> Log["Log device and topics"]
```

**Diagram sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)

**Section sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [app_config.h:19-38](file://src/app_config.h#L19-L38)

### Telemetry Schema
- Topic: rsv/rfid/{device}/telemetry
- QoS: 0 (application-level reliability via heartbeats and retained commands)
- Payload fields:
  - device: string (e.g., "ESP32-DEVKIT-V1")
  - deviceId: string (derived from MAC or default)
  - status: string ("online")
  - counter: number (total accepted tags)
  - rfid: string (EPC hex, uppercase)
  - rssi: string (hex RSSI)
  - pc: string (hex PC field)
  - raw: string (hex-encoded full frame)
  - event: string ("tag", "heartbeat", "single_done")
  - scan: string ("multi" or "idle")
  - cmdSeq: number (echoed server command sequence)
  - uptime: number (seconds since boot)

Examples:
- Tag detection:
  - event = "tag"
  - rfid, rssi, pc, raw populated
- Heartbeat:
  - event = "heartbeat"
  - minimal fields present
- Single scan completion without tag:
  - event = "single_done"

**Section sources**
- [main.cpp:1085-1103](file://src/main.cpp#L1085-L1103)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1407-1418](file://src/main.cpp#L1407-L1418)
- [main.cpp:1424-1431](file://src/main.cpp#L1424-L1431)

### Status Schema
- Topic: rsv/rfid/{device}/status
- QoS: 1
- Retained: true
- Payload:
  - "online" when connected and publishing
  - "offline" via Last Will Topic on unexpected disconnect

Behavior:
- On connect, device publishes "online" retained.
- On disconnect, broker publishes "offline" retained via LWT.

**Section sources**
- [main.cpp:1194-1215](file://src/main.cpp#L1194-L1215)
- [main.cpp:1233-1249](file://src/main.cpp#L1233-L1249)
- [server.js:1073-1082](file://server.js#L1073-L1082)

### Command Schema
- Topic: rsv/rfid/{device}/cmd
- QoS: 1
- Retained: true
- Payload fields:
  - mode: string ("multi" | "idle")
  - single: boolean (true triggers one-shot single scan)
  - seq: number (monotonic command sequence for idempotency)

Additional runtime option:
- debug: boolean (enables/disables raw frame dumps on device)

Device behavior:
- applyServerCommand enforces idempotency using seq and sync flag.
- mode "multi" starts continuous inventory notifications until stopped.
- mode "idle" stops multi inventory; if single=true, triggers a single scan once.

**Section sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [server.js:1003-1037](file://server.js#L1003-L1037)

### Bidirectional Communication Patterns
- Device publishes telemetry and status; subscribes to commands.
- Server publishes commands to device; subscribes to telemetry and status.
- Heartbeats every fixed interval provide liveness and keep counters and scan state fresh.
- Single scan flow:
  - Server sets single=true and increments seq.
  - Device executes single scan, publishes either "tag" or "single_done".
  - Server acknowledges based on event and seq.

```mermaid
sequenceDiagram
participant Srv as "Server"
participant Brk as "Broker"
participant Dev as "ESP32"
Srv->>Brk : PUBLISH cmdTopic {mode,idle,multi}, single=true/false, seq=N (retain,QoS1)
Brk-->>Dev : PUBLISH cmdTopic
Dev->>Brk : PUBLISH telemetryTopic {event : "tag"|"single_done", cmdSeq=N}
Brk-->>Srv : Route telemetry to bridge
Srv->>Srv : Acknowledge single scan result
```

**Diagram sources**
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1230-1307](file://server.js#L1230-L1307)

### Heartbeat Mechanism
- Interval: HEARTBEAT_INTERVAL (every few seconds).
- Publishes telemetry with event="heartbeat" when WiFi and MQTT are connected.
- Ensures server sees periodic updates even without tag events.

**Section sources**
- [main.cpp:1424-1431](file://src/main.cpp#L1424-L1431)
- [main.cpp:2633-2643](file://src/main.cpp#L2633-L2643)

### Error Handling Strategies
- Frame validation:
  - Rejects malformed frames (bad end byte, checksum mismatch, invalid parameter length, EPC length/format, PC/EPC mismatch, tag CRC mismatch).
- Parser rejection logging:
  - Rate-limited logs for dropped frames due to parsing issues.
- MQTT connectivity:
  - Retry loop with backoff; publishes "offline" via LWT on disconnect.
- Duplicate suppression:
  - Device-side EPC duplicate filter within TTL window.
  - Server-side dedupe window per EPC.

```mermaid
flowchart TD
In(["Incoming RFID Frame"]) --> Parse["Parse Header/Type/CMD/PL"]
Parse --> CheckEnd{"End Byte OK?"}
CheckEnd --> |No| Drop1["Drop & Re-sync"]
CheckEnd --> |Yes| CheckCRC{"Frame CRC OK?"}
CheckCRC --> |No| Drop2["Drop & Log"]
CheckCRC --> |Yes| Validate["Validate Inventory Fields"]
Validate --> Valid{"Valid?"}
Valid --> |No| Reject["Reject & Log Reason"]
Valid --> |Yes| Dedup{"Duplicate EPC?"}
Dedup --> |Yes| Ignore["Ignore"]
Dedup --> |No| Publish["Publish Telemetry"]
```

**Diagram sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

### Integration Guidelines for External MQTT Clients
- Connect to broker at configured host/port (default port 1883).
- Subscribe to:
  - rsv/rfid/+/telemetry
  - rsv/rfid/+/status
- To control devices:
  - Publish to rsv/rfid/{device}/cmd with {mode, single, seq}.
  - Use increasing seq for each new command.
  - Set retain=true and QoS 1 for reliable delivery.
- For single scan:
  - Send {mode:"idle", single:true, seq:N}.
  - Expect telemetry event "tag" or "single_done" with cmdSeq >= N.
- For continuous scanning:
  - Send {mode:"multi", single:false, seq:N}.
  - Stop with {mode:"idle", single:false, seq:N+1}.

**Section sources**
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1146-1189](file://server.js#L1146-L1189)
- [server.js:1230-1307](file://server.js#L1230-L1307)

## Dependency Analysis
- ESP32 depends on:
  - WiFi for network connectivity.
  - PubSubClient for MQTT.
  - ArduinoJson for payload serialization.
  - HardwareSerial for RFID UART.
- Server depends on:
  - Aedes for embedded MQTT broker.
  - mqtt client library for bridge.
  - http module for dashboard endpoints.

```mermaid
graph LR
ESP["ESP32 main.cpp"] --> PUBSUB["PubSubClient"]
ESP --> JSON["ArduinoJson"]
ESP --> SERIAL["HardwareSerial"]
ESP --> WIFI["WiFi"]
SRV["server.js"] --> ADES["Aedes Broker"]
SRV --> MQTTLIB["mqtt client"]
SRV --> HTTP["http server"]
```

**Diagram sources**
- [main.cpp:1-11](file://src/main.cpp#L1-L11)
- [server.js:1-15](file://server.js#L1-L15)

**Section sources**
- [main.cpp:1-11](file://src/main.cpp#L1-L11)
- [server.js:1-15](file://server.js#L1-L15)

## Performance Considerations
- Frame parser limits:
  - Parameter length capped to prevent buffer overflow.
  - Drain limit per read avoids blocking MQTT/LCD tasks.
- Debug frame dumping rate-limited to avoid loop stalls.
- EPC duplicate filtering reduces redundant telemetry.
- Server-side dedupe window prevents excessive processing of repeated tags.
- Multi-inventory refresh interval ensures stable notification stream.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- No tags detected:
  - Verify reader probe success and UART wiring/baud.
  - Ensure scan mode is not idle; start multi or trigger single.
- Frames rejected:
  - Check frame checksum and end byte; inspect debug dumps.
  - Validate EPC length and PC consistency.
- MQTT connectivity problems:
  - Confirm broker reachable; check credentials and topic base.
  - Observe LWT "offline" on unexpected disconnects.
- Duplicate readings:
  - Adjust device-side EPC TTL and server-side dedupe window as needed.

**Section sources**
- [main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)

## Conclusion
The RSV RFID Monitoring System uses a clear MQTT topic hierarchy and well-defined JSON schemas for telemetry, status, and commands. Bidirectional communication is robust through heartbeats, retained commands, and idempotent sequences. Strict frame validation and duplicate suppression ensure data integrity under high-throughput conditions. External clients can integrate by subscribing to telemetry/status and publishing commands with appropriate QoS and retention.

[No sources needed since this section summarizes without analyzing specific files]