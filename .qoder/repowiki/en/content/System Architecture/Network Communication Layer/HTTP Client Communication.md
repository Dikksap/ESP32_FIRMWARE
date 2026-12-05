# HTTP Client Communication

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [server.js](file://server.js)
- [platformio.ini](file://platformio.ini)
</cite>

## Update Summary
**Changes Made**
- Complete migration from HTTP client communication to MQTT messaging architecture
- Replaced sendRFIDToServer() with publishTelemetry() function
- Updated heartbeat mechanism to use MQTT status topics
- Added MQTT broker integration with PubSubClient library
- Migrated server endpoints from REST API to MQTT topics
- Added command and control via MQTT topics
- Maintained legacy HTTP patterns documentation for migration reference

## Table of Contents
1. [Introduction](#introduction)
2. [Project Structure](#project-structure)
3. [Core Components](#core-components)
4. [Architecture Overview](#architecture-overview)
5. [Detailed Component Analysis](#detailed-component-analysis)
6. [MQTT Messaging System](#mqtt-messaging-system)
7. [Legacy HTTP Patterns (Migration Reference)](#legacy-http-patterns-migration-reference)
8. [Dependency Analysis](#dependency-analysis)
9. [Performance Considerations](#performance-considerations)
10. [Troubleshooting Guide](#troubleshooting-guide)
11. [Conclusion](#conclusion)

## Introduction
This document explains the ESP32 RFID monitoring system that has been migrated from HTTP client communication to MQTT messaging architecture. The system collects UHF RFID tag data and publishes it to an MQTT broker using structured JSON payloads containing device information, RFID EPC, RSSI, PC, and raw frame bytes. The core function `publishTelemetry()` handles MQTT publishing with connection management, payload serialization, and error handling. A heartbeat mechanism periodically sends connectivity checks every 5 seconds via MQTT status topics. The documentation covers the new MQTT-based architecture, error handling strategies, server status tracking, response validation, retry logic, network security considerations, connection pooling, and performance optimization for embedded systems.

## Project Structure
The project is an Arduino-based ESP32 sketch with a companion Node.js server that includes an embedded MQTT broker:
- src/main.cpp: Main firmware implementing WiFi, RFID parsing, LCD display, and MQTT client operations.
- server.js: Node.js server with embedded Aedes MQTT broker exposing dashboard endpoints and MQTT bridge functionality.
- platformio.ini: Build configuration for the ESP32 environment with PubSubClient dependency.

```mermaid
graph TB
subgraph "ESP32 Firmware"
A["main.cpp<br/>WiFi + RFID + MQTT"]
end
subgraph "Network"
W["WiFi Network"]
end
subgraph "Node.js Server"
S["server.js<br/>Embedded MQTT Broker<br/>Dashboard API<br/>MQTT Bridge"]
end
B["MQTT Broker<br/>Port 1883"]
A --> |MQTT Publish| B
B --> |MQTT Subscribe| S
S --> |HTTP Dashboard| W
```

**Diagram sources**
- [main.cpp:404-414](file://src/main.cpp#L404-L414)
- [server.js:1088-1124](file://server.js#L1088-L1124)

**Section sources**
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [server.js:1-1404](file://server.js#L1-L1404)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Core Components
- **publishTelemetry()**: Builds and publishes JSON payload with device info, RFID fields (EPC, RSSI, PC), and raw frame data; uses MQTT QoS 0; processes connection status; updates serverStatus.
- **sendHeartbeat()**: Periodically calls publishTelemetry() with empty RFID fields to signal device liveness via MQTT status topic.
- **processFrame()**: Parses incoming RFID frames from UART, validates CRC, extracts EPC/RSSI/PC, and triggers publishTelemetry().
- **parseRFIDBuffer()/readRFID()**: Buffering and streaming parser for RFID frames over UART.
- **WiFi management**: connectWiFi(), checkWiFi() ensure connectivity before MQTT operations.
- **MQTT Connection Management**: mqttSetup(), mqttConnect(), mqttLoop() handle broker connection, keep-alive, and reconnection logic.

Key behaviors:
- **Topic Structure**: telemetry/status/cmd topics under base path.
- **Payload Format**: JSON with device, deviceId, status, counter, rfid, rssi, pc, raw, event fields.
- **Connection Status**: Success when MQTT connected; otherwise marks BROKER OFFLINE or WIFI OFFLINE.
- **Status Tracking**: serverStatus transitions between WAITING, MQTT CONNECTED, MQTT SENT, BROKER OFFLINE, WIFI OFFLINE.

**Section sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1424-1431](file://src/main.cpp#L1424-L1431)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:1787-1966](file://src/main.cpp#L1787-L1966)
- [main.cpp:2223-2308](file://src/main.cpp#L2223-L2308)

## Architecture Overview
The ESP32 firmware performs periodic RFID scans, parses frames, and publishes structured JSON to the MQTT broker. The server maintains an embedded Aedes MQTT broker, stores latest telemetry, maintains activity history, and exposes a dashboard API. Commands are sent back to devices via MQTT topics.

```mermaid
sequenceDiagram
participant MCU as "ESP32 main.cpp"
participant WiFi as "WiFi Stack"
participant MQTT as "PubSubClient"
participant Broker as "Aedes Broker"
participant SRV as "server.js"
Note over MCU : Loop runs readRFID(), updateLCD(), heartbeat, scan, wifi check
MCU->>MCU : parseRFIDBuffer() -> processFrame()
MCU->>MQTT : publish(telemetryTopic, jsonPayload)
MQTT->>Broker : MQTT PUBLISH {device,status,counter,rfid,rssi,pc,raw}
Broker->>SRV : Forward to subscribed clients
SRV-->>MCU : Command via /cmd topic
MCU->>MCU : sendHeartbeat() every 5s (empty RFID fields)
```

**Diagram sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1424-1431](file://src/main.cpp#L1424-L1431)
- [server.js:1088-1124](file://server.js#L1088-L1124)

## Detailed Component Analysis

### publishTelemetry()
Responsibilities:
- Validate WiFi connectivity; if offline, set serverStatus to "WIFI OFFLINE".
- Check MQTT connection; if disconnected, set serverStatus to "BROKER OFFLINE".
- Construct JSON payload including device identifier, status, counter, RFID EPC, RSSI, PC, raw frame hex string, event type, scan mode, command sequence, and uptime.
- Serialize payload using ArduinoJson; publish to telemetry topic with QoS 0.
- Update serverStatus based on publish success/failure.

Error handling:
- Non-connected WiFi sets "WIFI OFFLINE" status.
- Non-connected MQTT sets "BROKER OFFLINE" status.
- Failed publish sets "PUBLISH FAILED" status.
- Successful publish sets "MQTT SENT" status.

Retry logic:
- No automatic retry within this function; relies on heartbeat mechanism and MQTT broker reliability.
- Heartbeat ensures periodic retransmission of device status.

Connection management:
- Uses persistent PubSubClient instance with keep-alive settings.
- Automatic reconnection handled by mqttLoop() with exponential backoff.

Security:
- Supports optional MQTT authentication (username/password).
- Uses Last Will Topic (LWT) for device presence detection.

```mermaid
flowchart TD
Start(["publishTelemetry(epc,rssi,pc,raw,event)"]) --> CheckWiFi{"WiFi Connected?"}
CheckWiFi --> |No| SetOffline["Set serverStatus = 'WIFI OFFLINE'"] --> End([Return false])
CheckWiFi --> |Yes| CheckMQTT{"MQTT Connected?"}
CheckMQTT --> |No| SetBrokerOff["Set serverStatus = 'BROKER OFFLINE'"] --> End
CheckMQTT --> |Yes| BuildJSON["Build JSON payload<br/>using ArduinoJson"]
BuildJSON --> Serialize["serializeJson(payload)"]
Serialize --> Publish["mqtt.publish(telemetryTopic, payload)"]
Publish --> Success{"published == true?"}
Success --> |No| SetFail["serverStatus='PUBLISH FAILED'"] --> End
Success --> |Yes| SetSent["serverStatus='MQTT SENT'"] --> End
```

**Diagram sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

**Section sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

### sendHeartbeat()
Responsibilities:
- Logs heartbeat intent.
- Calls publishTelemetry() with empty RFID fields to signal device liveness.

Timing:
- Invoked every 5000ms in loop() when WiFi is connected and MQTT is connected.

```mermaid
sequenceDiagram
participant Loop as "loop()"
participant HB as "sendHeartbeat()"
participant PT as "publishTelemetry()"
Loop->>HB : Every 5s if WiFi & MQTT connected
HB->>PT : publishTelemetry("", "", "", "", "heartbeat")
PT-->>Loop : Updates serverStatus
```

**Diagram sources**
- [main.cpp:1424-1431](file://src/main.cpp#L1424-L1431)
- [main.cpp:2633-2643](file://src/main.cpp#L2633-L2643)

**Section sources**
- [main.cpp:1424-1431](file://src/main.cpp#L1424-L1431)
- [main.cpp:2633-2643](file://src/main.cpp#L2633-L2643)

### MQTT Connection Management
Responsibilities:
- **mqttSetup()**: Configures broker address, buffer size, keep-alive, socket timeout, and message callback.
- **mqttConnect()**: Establishes connection with optional authentication, sets up LWT, subscribes to command topic, publishes initial status.
- **mqttLoop()**: Handles connection maintenance, automatic reconnection with retry interval.
- **mqttDisconnect()**: Publishes offline status and disconnects cleanly.

Configuration:
- Broker connection: config.mqttHost, config.mqttPort
- Keep-alive: MQTT_KEEP_ALIVE_SEC (15 seconds)
- Socket timeout: MQTT_SOCKET_TIMEOUT_SEC (2 seconds)
- Buffer size: MQTT_BUFFER_SIZE (768 bytes)
- Retry interval: MQTT_RETRY_INTERVAL (5000ms)

```mermaid
flowchart TD
Setup["mqttSetup()"] --> Connect["mqttConnect()"]
Connect --> Success{"connected?"}
Success --> |No| SetOffline["serverStatus='BROKER OFFLINE'"] --> Retry["Wait MQTT_RETRY_INTERVAL"] --> Connect
Success --> |Yes| Subscribe["Subscribe to command topic"] --> PublishStatus["Publish 'online' status"] --> SendHeartbeat["Send initial heartbeat"]
```

**Diagram sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)

**Section sources**
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)

### RFID Frame Processing and Transmission
Responsibilities:
- parseRFIDBuffer() reads bytes into a fixed-size buffer, validates frame header, length, end byte, and CRC.
- processFrame() decodes inventory results, extracts RSSI, PC, EPC, and raw frame, updates counters and last values, and calls publishTelemetry().

Validation:
- Minimum frame size checks.
- Parameter length bounds and parity checks for EPC length.
- CRC verification against calculated checksum.

```mermaid
flowchart TD
Read["readRFID()"] --> Buffer["parseRFIDBuffer()<br/>append to frameBuffer"]
Buffer --> Header{"frameBuffer[0] == 0xBB ?"}
Header --> |No| DropByte["removeBufferBytes(1)"] --> Buffer
Header --> |Yes| Len["Compute parameterLength<br/>expectedLength = 7 + parameterLength"]
Len --> SizeOK{"expectedLength <= BUFFER_SIZE ?"}
SizeOK --> |No| DropByte
SizeOK --> |Yes| Enough{"bufferLength >= expectedLength ?"}
Enough --> |No| Wait["Wait for more bytes"] --> Buffer
Enough --> |Yes| EndByte{"frameBuffer[end] == 0x7E ?"}
EndByte --> |No| DropByte
EndByte --> |Yes| CRC["calculateFrameCRC() vs received CRC"]
CRC --> Valid{"CRC match?"}
Valid --> |No| DropByte
Valid --> |Yes| Process["processFrame(frame, expectedLength)"]
Process --> Extract["Extract RSSI, PC, EPC, raw"]
Extract --> Send["publishTelemetry(epc,rssi,pc,raw,'tag')"]
```

**Diagram sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

**Section sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

### Server Integration (server.js)
Responsibilities:
- **Embedded MQTT Broker**: Runs Aedes broker on port 1883 for device connections.
- **MQTT Bridge**: Subscribes to telemetry and status topics, forwards to dashboard state.
- **Command Publishing**: Sends scan control commands via MQTT topics.
- **Dashboard API**: Exposes HTTP endpoints for real-time dashboard updates via SSE.

Response behavior:
- MQTT messages processed asynchronously, no direct HTTP responses.
- Dashboard receives real-time updates via EventSource stream.
- Control commands published to device command topics.

```mermaid
sequenceDiagram
participant FW as "ESP32 main.cpp"
participant Broker as "Aedes Broker"
participant BR as "MQTT Bridge"
participant SRV as "server.js"
FW->>Broker : MQTT PUBLISH telemetry
Broker->>BR : Forward to subscribed clients
BR->>SRV : handleMqttTelemetry()
SRV->>SRV : Update latestData, activities
SRV-->>FW : MQTT PUBLISH cmd (via bridge)
```

**Diagram sources**
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [server.js:1130-1200](file://server.js#L1130-L1200)

**Section sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)

## MQTT Messaging System

### Topic Structure
The system uses a hierarchical topic structure:
- **Telemetry**: `{topicBase}/{deviceId}/telemetry` - Device data publication
- **Status**: `{topicBase}/{deviceId}/status` - Online/offline status
- **Command**: `{topicBase}/{deviceId}/cmd` - Server-to-device commands

### Payload Format
Telemetry payload structure:
```json
{
  "device": "ESP32-DEVKIT-V1",
  "deviceId": "esp32-XXXXXX",
  "status": "online",
  "counter": 1234,
  "rfid": "EPC_HEX_STRING",
  "rssi": "RSSI_HEX",
  "pc": "PC_HEX",
  "raw": "RAW_FRAME_HEX",
  "event": "tag|heartbeat|single_done",
  "scan": "multi|idle",
  "cmdSeq": 0,
  "uptime": 12345
}
```

Command payload structure:
```json
{
  "mode": "single|multi|idle",
  "single": false,
  "seq": 0,
  "debug": true|false
}
```

### Message Flow
1. **Device Telemetry**: ESP32 publishes RFID data to telemetry topic
2. **Status Updates**: Device publishes online/offline status to status topic
3. **Command Distribution**: Server publishes commands to device command topic
4. **Real-time Dashboard**: MQTT bridge forwards messages to dashboard clients

**Section sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [main.cpp:1085-1103](file://src/main.cpp#L1085-L1103)
- [server.js:1003-1037](file://server.js#L1003-L1037)

## Legacy HTTP Patterns (Migration Reference)

### Previous HTTP Implementation
For migration purposes, the previous HTTP-based implementation used:

**sendRFIDToServer() Function**:
- Built JSON payload with device info, RFID fields (EPC, RSSI, PC), and raw frame data
- Used ArduinoHTTPClient library with 3000ms timeout
- Set Content-Type header to application/json
- Sent POST requests to `/api/esp32` endpoint
- Processed HTTP response codes (2xx success, non-2xx errors)
- Updated serverStatus and lastHTTPCode variables

**HTTP Endpoints**:
- `POST /api/esp32` - Receive RFID telemetry data
- `GET /api/data` - Get current dashboard data
- `GET /` - Serve HTML dashboard

**Key Differences from MQTT**:
- **Connection Model**: HTTP was request-response, MQTT is publish-subscribe
- **Reliability**: HTTP had explicit response codes, MQTT relies on broker reliability
- **Commands**: HTTP required polling, MQTT provides push-based commands
- **Scalability**: MQTT supports multiple subscribers efficiently
- **Resource Usage**: MQTT maintains persistent connections, HTTP creates new connections per request

### Migration Benefits
- **Reduced Overhead**: MQTT eliminates HTTP headers and connection setup costs
- **Better Scalability**: Multiple clients can subscribe to same topics
- **Push-based Commands**: Server can send commands without device polling
- **Built-in Presence**: MQTT LWT provides automatic device presence detection
- **Lower Bandwidth**: Smaller protocol overhead compared to HTTP

**Section sources**
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [server.js:1-1404](file://server.js#L1-L1404)

## Dependency Analysis
- **Firmware dependencies**:
  - Arduino core, WiFi, PubSubClient, Wire, LiquidCrystal_I2C, ArduinoJson
  - HardwareSerial for RFID UART
- **External integration**:
  - Node.js server with embedded Aedes MQTT broker on port 1883
  - HTTP dashboard server on configurable port (default 3000)

```mermaid
graph LR
FW["main.cpp"] --> MQTT["PubSubClient"]
FW --> WIFI["WiFi"]
FW --> UART["HardwareSerial (RFID)"]
FW --> LCD["LiquidCrystal_I2C"]
FW --> JSON["ArduinoJson"]
FW --> BROKER["MQTT Broker :1883"]
SRV["server.js"] --> Aedes["Aedes Broker"]
SRV --> HTTP["HTTP Server :3000"]
SRV --> DASH["Dashboard API"]
```

**Diagram sources**
- [main.cpp:1-11](file://src/main.cpp#L1-L11)
- [platformio.ini:7-10](file://platformio.ini#L7-L10)
- [server.js:1-14](file://server.js#L1-L14)

**Section sources**
- [main.cpp:1-11](file://src/main.cpp#L1-L11)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [server.js:1-14](file://server.js#L1-L14)

## Performance Considerations
- **JSON construction**: ArduinoJson library used for efficient payload serialization; preallocated buffers reduce memory churn.
- **MQTT connection**: Persistent connection with keep-alive reduces overhead compared to HTTP connection establishment.
- **Keep-alive**: 15-second MQTT keep-alive prevents connection timeouts while minimizing bandwidth usage.
- **Heartbeat interval**: 5000ms balances connectivity signaling with bandwidth usage.
- **Payload size**: Fixed buffer size (768 bytes) for MQTT payloads; limits prevent memory issues.
- **Connection pooling**: Not applicable - MQTT maintains single persistent connection.
- **Memory**: Fixed buffer sizes for RFID frames (300 bytes) and MQTT payloads (768 bytes); optimized for embedded constraints.
- **QoS Level**: Uses QoS 0 for telemetry (best effort), QoS 1 for commands (guaranteed delivery).

## Troubleshooting Guide
Common issues and diagnostics:
- **WiFi offline**:
  - serverStatus shows "WIFI OFFLINE"; ensure connectWiFi() succeeds and checkWiFi() attempts reconnects.
- **MQTT broker offline**:
  - serverStatus "BROKER OFFLINE"; verify broker is running on configured port and reachable from ESP32.
- **Publish failures**:
  - serverStatus "PUBLISH FAILED"; check MQTT connection and payload size limits.
- **Invalid JSON**:
  - Server logs JSON parse errors; ensure payload fields are present and properly formatted.
- **Command not received**:
  - Verify command topic subscription and retained message settings.
- **RFID parsing failures**:
  - Check CRC mismatches and frame length constraints in parseRFIDBuffer() and processFrame().

Operational tips:
- Monitor serverStatus and Serial output for connection states.
- Use server.js logs to confirm MQTT message receipt and processing.
- Adjust HEARTBEAT_INTERVAL and MQTT_RETRY_INTERVAL to balance responsiveness and resource usage.
- Monitor MQTT broker logs for connection statistics and error rates.

**Section sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:1424-1431](file://src/main.cpp#L1424-L1431)
- [server.js:1088-1200](file://server.js#L1088-L1200)

## Conclusion
The ESP32 firmware has been successfully migrated from HTTP client communication to MQTT messaging architecture. The new `publishTelemetry()` function handles MQTT publishing with connection management, payload serialization, and comprehensive error handling, while `sendHeartbeat()` ensures periodic connectivity checks via MQTT status topics. The system now leverages an embedded Aedes MQTT broker for reliable message delivery, bidirectional communication, and scalable device management. Error handling updates serverStatus for visibility across all connection states. For production deployments, the MQTT architecture provides better scalability, lower overhead, built-in device presence detection, and efficient command distribution compared to the previous HTTP-based approach. The migration maintains backward compatibility concepts while significantly improving system reliability and performance for embedded RFID monitoring applications.