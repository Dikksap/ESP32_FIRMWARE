# MQTT Communication Layer

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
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
This document explains the MQTT communication layer for an ESP32-based UHF RFID reader system. It covers PubSubClient integration, connection and reconnection behavior, keep-alive handling, topic hierarchy, message formats for RFID telemetry, command processing for scan control and debug toggling, heartbeat monitoring, error handling, and performance considerations for high-frequency data streams. The server-side bridge is also summarized to show how commands are published and telemetry is consumed.

## Project Structure
The MQTT layer spans the ESP32 firmware and a Node.js server that embeds an MQTT broker and dashboard:

- ESP32 firmware
  - `src/main.cpp`: MQTT client, telemetry publishing, command subscription, RFID parsing, heartbeat, WiFi management, and device identity.
  - `src/app_config.h` and `src/app_config.cpp`: Persistent configuration including MQTT host, port, credentials, and topic base.
  - `src/config_portal.h`: Configuration portal interface used during setup mode.
- Server
  - `server.js`: Embedded Aedes broker, MQTT bridge, telemetry handlers, command publisher, and dashboard state.

```mermaid
graph TB
subgraph "ESP32 Firmware"
M["main.cpp<br/>MQTT client, RFID parser, heartbeat"]
C["app_config.cpp<br/>NVS config store"]
H["app_config.h<br/>Config structure"]
P["config_portal.h<br/>Setup portal API"]
end
subgraph "Server"
B["server.js<br/>Aedes broker + dashboard"]
S["server.js<br/>Bridge client"]
end
M --> |Publish telemetry/status| B
S --> |Subscribe telemetry/status| B
S --> |Publish commands| B
B --> |Deliver commands| M
M --> |WiFi/NVS| C
M --> |Config struct| H
M --> |Portal API| P
```

**Diagram sources**
- [main.cpp:1052-1288](file://src/main.cpp#L1052-L1288)
- [app_config.cpp:128-269](file://src/app_config.cpp#L128-L269)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [config_portal.h:20-33](file://src/config_portal.h#L20-L33)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1043-1082](file://server.js#L1043-L1082)

**Section sources**
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [server.js:1-1404](file://server.js#L1-L1404)

## Core Components
- MQTT client and connection manager
  - PubSubClient instance with buffer, keep-alive, socket timeout, callback registration, last will, optional username/password, status topic publish, and command subscription.
- Topic builder and identity
  - Device ID derived from MAC; topics built under a configurable base prefix.
- Telemetry publisher
  - JSON payload includes device metadata, EPC, RSSI, PC, raw frame, event type, scan mode, command sequence, and uptime.
- Command subscriber and processor
  - Parses JSON commands for scan mode (idle/multi), single-scan trigger, optional debug toggle, and idempotent sequencing.
- Heartbeat mechanism
  - Periodic full-status telemetry events ensure connectivity monitoring and recovery signaling.
- Error handling and reconnection
  - WiFi checks, broker retry intervals, offline logging, retained status messages, and LWT.

**Section sources**
- [main.cpp:187-238](file://src/main.cpp#L187-L238)
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [main.cpp:1424-1431](file://src/main.cpp#L1424-L1431)

## Architecture Overview
The ESP32 connects to an MQTT broker using PubSubClient. On successful connection, it publishes an online retained status, subscribes to its device-specific command topic, and begins publishing telemetry on the telemetry topic. The server embeds an Aedes broker and runs a bridge client that subscribes to telemetry and status topics and publishes commands back to devices.

```mermaid
sequenceDiagram
participant FW as "ESP32 Firmware"
participant PUB as "PubSubClient"
participant BROKER as "Aedes Broker"
participant BRG as "Server Bridge Client"
participant DASH as "Dashboard"
FW->>PUB : mqttSetup()
FW->>PUB : mqttConnect()
PUB-->>BROKER : CONNECT (clientId, optional user/pass, LWT)
BROKER-->>PUB : CONNACK
PUB->>BROKER : PUBLISH statusTopic "online" (retain=true)
PUB->>BROKER : SUBSCRIBE commandTopic (QoS 1)
BRG->>BROKER : SUBSCRIBE telemetry/status (QoS 1)
FW->>BROKER : PUBLISH telemetryTopic {event : "heartbeat", ...}
DASH->>BRG : UI action (scan control/debug)
BRG->>BROKER : PUBLISH commandTopic {mode,single,seq} (retain=true)
BROKER-->>FW : DELIVER commandTopic
FW->>FW : applyServerCommand(...)
FW->>BROKER : PUBLISH telemetryTopic {event : "tag",...}
```

**Diagram sources**
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1043-1082](file://server.js#L1043-L1082)

## Detailed Component Analysis

### MQTT Connection Management and Reconnection
- Setup
  - Sets server address, buffer size, keep-alive interval, socket timeout, and registers the message callback.
- Connect
  - Validates WiFi and broker host.
  - Uses Last Will and Testament on the status topic so the broker marks the device offline if the connection drops unexpectedly.
  - Supports optional username/password authentication.
  - Publishes retained "online" status and subscribes to the command topic at QoS 1.
  - Immediately sends a heartbeat telemetry event after connecting.
- Loop and retry
  - Calls `mqtt.loop()` when connected.
  - When disconnected, retries every fixed interval until connected.
- Disconnect
  - Publishes retained "offline" status before disconnecting.

```mermaid
flowchart TD
Start(["mqttLoop"]) --> CheckWiFi{"WiFi connected?"}
CheckWiFi --> |No| End(["Return"])
CheckWiFi --> |Yes| Connected{"mqtt.connected()?"}
Connected --> |Yes| RunLoop["mqtt.loop()"]
RunLoop --> End
Connected --> |No| RetryCheck{"Retry interval elapsed?"}
RetryCheck --> |No| End
RetryCheck --> |Yes| Attempt["mqttConnect()"]
Attempt --> Success{"Connected?"}
Success --> |Yes| PublishOnline["Publish 'online' retained"]
PublishOnline --> SubscribeCmd["Subscribe commandTopic QoS 1"]
SubscribeCmd --> SendHB["publishTelemetry(...,'heartbeat')"]
SendHB --> End
Success --> |No| LogFail["Log failure state"]
LogFail --> End
```

**Diagram sources**
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)

**Section sources**
- [main.cpp:187-191](file://src/main.cpp#L187-L191)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)

### Topic Hierarchy
- Base prefix is configurable via NVS; default is `rsv/rfid`.
- Topics per device:
  - Telemetry: `<topicBase>/<deviceId>/telemetry`
  - Status: `<topicBase>/<deviceId>/status`
  - Commands: `<topicBase>/<deviceId>/cmd`
- Device ID is derived from the last six characters of the MAC address, prefixed with `esp32-`.

```mermaid
graph LR
BASE["topicBase = rsv/rfid"] --> T["/telemetry"]
BASE --> S["/status"]
BASE --> C["/cmd"]
DEV["deviceId = esp32-XXXXXX"] --> T
DEV --> S
DEV --> C
```

**Diagram sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [app_config.h:19-21](file://src/app_config.h#L19-L21)

**Section sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [app_config.h:19-21](file://src/app_config.h#L19-L21)

### Message Formats

#### Telemetry Payload
Published to `<topicBase>/<deviceId>/telemetry`. Fields include:
- `device`: hardware identifier string
- `deviceId`: unique device ID
- `status`: always "online" in this payload
- `counter`: cumulative tag counter
- `rfid`: EPC hex string
- `rssi`: signal strength hex string
- `pc`: PC word hex string
- `raw`: raw RFID frame hex string
- `event`: event name such as "tag" or "heartbeat"
- `scan`: "multi" or "idle"
- `cmdSeq`: last accepted command sequence number
- `uptime`: seconds since boot

Status topic publishes simple strings:
- "online" on connect
- "offline" on disconnect or LWT

Commands are published by the server to `<topicBase>/<deviceId>/cmd` with fields:
- `mode`: "idle" or "multi"
- `single`: boolean trigger for one-shot scan
- `seq`: incrementing sequence number for idempotency
- Optional `debug`: boolean to enable/disable frame dumps

**Section sources**
- [main.cpp:1085-1103](file://src/main.cpp#L1085-L1103)
- [main.cpp:1125-1153](file://src/main.cpp#L1125-L1153)
- [main.cpp:1233-1246](file://src/main.cpp#L1233-L1246)
- [server.js:1003-1037](file://server.js#L1003-L1037)

### RFID Tag Telemetry Fields
- EPC: Hex-encoded Electronic Product Code extracted from validated inventory frames.
- RSSI: Received signal strength indicator byte, formatted as two-digit hex.
- PC: EPC Gen2 PC word, formatted as four-digit hex.
- Raw frame: Full hex representation of the validated reader notification frame.

Validation ensures:
- Frame header, type, command, parameter length, end byte, and frame checksum.
- Minimum parameter length and EPC length constraints.
- PC-derived EPC length consistency.
- EPC format validation.
- Tag CRC verification against computed CRC-16/CCITT.

```mermaid
flowchart TD
In(["Incoming frame"]) --> Header["Validate header/type/command"]
Header --> PL["Parse parameter length"]
PL --> Bounds{"PL within bounds?"}
Bounds --> |No| Reject["Reject frame"]
Bounds --> |Yes| EndByte["Check end byte"]
EndByte --> CRCFrame["Verify frame CRC"]
CRCFrame --> Valid{"Valid?"}
Valid --> |No| Reject
Valid --> |Yes| Parse["Extract RSSI, PC, EPC, tag CRC"]
Parse --> PCMatch{"PC EPC length matches?"}
PCMatch --> |No| Reject
PCMatch --> |Yes| EPCFmt{"EPC hex valid?"}
EPCFmt --> |No| Reject
EPCFmt --> |Yes| TagCRC{"Tag CRC match?"}
TagCRC --> |No| Reject
TagCRC --> |Yes| Accept["Accept and publish telemetry"]
```

**Diagram sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

**Section sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

### Command Processing
- Subscription
  - Device subscribes to its command topic at QoS 1.
- Parsing
  - JSON payload parsed with defaults for missing fields.
- Control logic
  - `mode` "multi" starts continuous inventory; "idle" stops multi-stream and optionally sets a pending single scan.
  - `single` triggers a one-shot scan when not already active.
  - `seq` ensures idempotent application; duplicate sequences are ignored once synced.
- Debug toggle
  - Optional `debug` field enables or disables raw frame dumps without breaking older payloads.

```mermaid
sequenceDiagram
participant SRV as "Server"
participant BROKER as "Broker"
participant FW as "ESP32"
participant PROC as "applyServerCommand"
SRV->>BROKER : PUBLISH cmdTopic {mode,single,seq} (retain=true)
BROKER-->>FW : DELIVER cmdTopic
FW->>FW : deserializeJson(...)
FW->>PROC : applyServerCommand(mode,single,seq)
alt mode == "multi"
PROC->>FW : startMultiInventory()
else mode == "idle"
PROC->>FW : stopMultiInventory()
PROC->>FW : set singlePending
end
opt debug field present
FW->>FW : update rfidDebugFrames
end
```

**Diagram sources**
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [server.js:1003-1037](file://server.js#L1003-L1037)

**Section sources**
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [server.js:1003-1037](file://server.js#L1003-L1037)

### Heartbeat Mechanism
- Purpose
  - Provides periodic full-status telemetry to monitor device health and network connectivity.
- Trigger points
  - After successful MQTT connection.
  - Periodically based on a heartbeat interval.
- Behavior
  - Publishes a telemetry event named "heartbeat" with current counters, uptime, and scan mode.

**Section sources**
- [main.cpp:1424-1431](file://src/main.cpp#L1424-L1431)
- [main.cpp:1233-1246](file://src/main.cpp#L1233-L1246)

### Error Handling and Network Failures
- WiFi
  - Periodic check attempts reconnection when disconnected.
- MQTT
  - Retries connection at a fixed interval when disconnected.
  - Logs failures and updates internal status strings.
  - Uses LWT to mark device offline on abrupt disconnection.
  - Publishes retained "offline" on explicit disconnect.
- Publishing
  - Checks WiFi and MQTT connection before building/publishing payloads.
  - Updates status to indicate offline or publish failure conditions.

**Section sources**
- [main.cpp:1060-1083](file://src/main.cpp#L1060-L1083)
- [main.cpp:1175-1227](file://src/main.cpp#L1175-L1227)
- [main.cpp:1251-1288](file://src/main.cpp#L1251-L1288)
- [main.cpp:2288-2308](file://src/main.cpp#L2288-L2308)

### Message Queuing Strategy
- No in-memory queue is implemented.
- Reliability is ensured through:
  - Application-level heartbeats that periodically resend full status.
  - Retained status messages ("online"/"offline").
  - Retained command messages so new connections receive the latest command immediately.
  - QoS 1 for command subscriptions and server-side command publication.

**Section sources**
- [main.cpp:1121-1123](file://src/main.cpp#L1121-L1123)
- [main.cpp:1233-1246](file://src/main.cpp#L1233-L1246)
- [server.js:1027-1032](file://server.js#L1027-L1032)

### Security Considerations and Authentication
- Authentication
  - Optional MQTT username/password supported during connection.
- Transport security
  - The implementation uses standard MQTT over TCP; TLS is not configured in the firmware code shown.
- Topic safety
  - Topic base validation rejects wildcards, spaces, and control characters.
  - Host validation rejects invalid characters.
- Operational security
  - Use strong credentials and restrict broker access.
  - Prefer TLS-capable brokers and clients where possible.

**Section sources**
- [main.cpp:1194-1215](file://src/main.cpp#L1194-L1215)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)

### Performance Optimization for High-Frequency RFID Streams
- Buffering
  - Increased UART RX buffer and drain limit prevent frame loss while MQTT/LCD tasks run.
- Parser limits
  - Parameter length bounds and frame size checks avoid excessive memory use.
- Deduplication
  - EPC duplicate filter reduces redundant telemetry during continuous scans.
- Debug throttling
  - Frame dump rate limiting prevents Serial I/O from stalling the loop.
- Keep-alive and timeouts
  - Short socket timeout and reasonable keep-alive help detect dead links quickly.

**Section sources**
- [main.cpp:78-86](file://src/main.cpp#L78-L86)
- [main.cpp:157-161](file://src/main.cpp#L157-L161)
- [main.cpp:241-335](file://src/main.cpp#L241-L335)
- [main.cpp:187-191](file://src/main.cpp#L187-L191)

## Dependency Analysis
- Firmware dependencies
  - PubSubClient for MQTT transport.
  - ArduinoJson for payload serialization/deserialization.
  - Preferences for NVS storage of configuration.
  - WiFi stack for network connectivity.
- Server dependencies
  - Aedes for embedded broker.
  - mqtt package for bridge client.
  - http module for dashboard serving.

```mermaid
graph TB
FW["ESP32 main.cpp"] --> PUB["PubSubClient"]
FW --> JSON["ArduinoJson"]
FW --> PREF["Preferences (NVS)"]
FW --> WIFI["WiFi"]
SRV["server.js"] --> ADES["Aedes broker"]
SRV --> MQTTC["mqtt bridge client"]
SRV --> HTTP["http server"]
```

**Diagram sources**
- [main.cpp:1-11](file://src/main.cpp#L1-L11)
- [app_config.cpp:1-4](file://src/app_config.cpp#L1-L4)
- [server.js:1-15](file://server.js#L1-L15)

**Section sources**
- [main.cpp:1-11](file://src/main.cpp#L1-L11)
- [app_config.cpp:1-4](file://src/app_config.cpp#L1-L4)
- [server.js:1-15](file://server.js#L1-L15)

## Performance Considerations
- Tune MQTT keep-alive and socket timeout according to network reliability.
- Adjust EPC duplicate TTL and filter slots based on expected tag density.
- Limit debug dumps in production to reduce CPU and I/O overhead.
- Ensure UART buffer sizes accommodate peak frame rates.
- Use retained commands and QoS 1 to minimize missed control updates.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
- Cannot connect to broker
  - Verify SSID, password, broker host, and port stored in NVS.
  - Check WiFi status and retry logs.
  - Confirm broker is reachable and accepts the clientId and credentials.
- No telemetry received
  - Ensure device is connected and heartbeat is being sent.
  - Validate topic base and deviceId construction.
  - Check server bridge subscription patterns.
- Commands not applied
  - Confirm command topic matches `<topicBase>/<deviceId>/cmd`.
  - Verify retained command publish and increasing `seq`.
  - Inspect JSON parse errors in device logs.
- Excessive rejected frames
  - Review frame checksum and tag CRC diagnostics.
  - Check baud rate and wiring between ESP32 and RFID reader.

**Section sources**
- [main.cpp:1175-1227](file://src/main.cpp#L1175-L1227)
- [main.cpp:1369-1377](file://src/main.cpp#L1369-L1377)
- [main.cpp:1544-1580](file://src/main.cpp#L1544-L1580)

## Conclusion
The MQTT communication layer integrates PubSubClient with robust connection management, keep-alive handling, and a clear topic hierarchy. Telemetry messages carry validated EPC, RSSI, PC, and raw frame data, while commands provide scan control and runtime debug toggling. Heartbeats and retained status messages compensate for QoS 0 telemetry by ensuring reliable connectivity monitoring. Error handling covers WiFi and broker failures, and performance optimizations protect the high-frequency RFID stream. For stronger security, consider enabling TLS on both broker and client sides.