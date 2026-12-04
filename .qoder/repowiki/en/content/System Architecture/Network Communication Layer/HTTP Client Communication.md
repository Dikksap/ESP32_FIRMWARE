# HTTP Client Communication

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [server.js](file://server.js)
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

## Introduction
This document explains the HTTP client communication system implemented on an ESP32 device that collects UHF RFID tag data and sends it to a remote server via POST requests. The core function sendRFIDToServer() builds a JSON payload containing device information, RFID EPC, RSSI, PC, and raw frame bytes, then transmits it using the ArduinoHTTPClient library with a 3000ms timeout and application/json content type. A heartbeat mechanism periodically checks connectivity by sending minimal payloads every 5 seconds. The documentation covers error handling, server status tracking, response validation, retry logic considerations, network security, connection pooling, and performance optimization for embedded systems.

## Project Structure
The project is an Arduino-based ESP32 sketch with a companion Node.js server:
- src/main.cpp: Main firmware implementing WiFi, RFID parsing, LCD display, and HTTP client operations.
- server.js: Node.js HTTP server exposing endpoints for receiving RFID data and serving a dashboard.
- platformio.ini: Build configuration for the ESP32 environment.

```mermaid
graph TB
subgraph "ESP32 Firmware"
A["main.cpp<br/>WiFi + RFID + HTTP"]
end
subgraph "Network"
W["WiFi Network"]
end
subgraph "Node.js Server"
S["server.js<br/>/api/esp32 (POST)<br/>/api/data (GET)<br/>/ (Dashboard)"]
end
A --> |HTTP POST /api/esp32| S
A -.->|Heartbeat every 5s| S
S --> |JSON responses| A
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [server.js:339-450](file://server.js#L339-L450)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [server.js:1-513](file://server.js#L1-L513)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Core Components
- sendRFIDToServer(): Builds and sends JSON payload with device info, RFID fields (EPC, RSSI, PC), and raw frame data; sets Content-Type header; configures 3000ms timeout; processes HTTP response codes; updates serverStatus and lastHTTPCode.
- sendHeartbeat(): Periodically calls sendRFIDToServer() with empty RFID fields to signal device liveness.
- processFrame(): Parses incoming RFID frames from UART, validates CRC, extracts EPC/RSSI/PC, and triggers sendRFIDToServer().
- parseRFIDBuffer()/readRFID(): Buffering and streaming parser for RFID frames over UART.
- WiFi management: connectWiFi(), checkWiFi() ensure connectivity before HTTP operations.

Key behaviors:
- Header: Content-Type set to application/json.
- Timeout: http.setTimeout(3000).
- Response processing: Success when code is 2xx; otherwise marks HTTP or SERVER errors.
- Status tracking: serverStatus transitions between WAITING, SENDING, SEND SUCCESS, HTTP ERROR, SERVER ERROR, WIFI OFFLINE.

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)

## Architecture Overview
The ESP32 firmware performs periodic RFID scans, parses frames, and posts structured JSON to the server. The server stores latest telemetry, maintains activity history, and exposes a dashboard API.

```mermaid
sequenceDiagram
participant MCU as "ESP32 main.cpp"
participant WiFi as "WiFi Stack"
participant HTTP as "HTTPClient"
participant SRV as "server.js"
Note over MCU : Loop runs readRFID(), updateLCD(), heartbeat, scan, wifi check
MCU->>MCU : parseRFIDBuffer() -> processFrame()
MCU->>HTTP : begin(SERVER_URL), addHeader("Content-Type","application/json"), setTimeout(3000)
MCU->>HTTP : POST(jsonPayload)
HTTP->>SRV : POST /api/esp32 {device,status,counter,rfid,rssi,pc,raw}
SRV-->>HTTP : 200 OK {success,message,rfid_received}
HTTP-->>MCU : httpCode, body
MCU->>MCU : Update serverStatus, lastHTTPCode
MCU->>MCU : sendHeartbeat() every 5s (empty RFID fields)
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [server.js:339-450](file://server.js#L339-L450)

## Detailed Component Analysis

### sendRFIDToServer()
Responsibilities:
- Validate WiFi connectivity; if offline, set serverStatus to "WIFI OFFLINE".
- Initialize HTTPClient, set base URL, add Content-Type header, configure timeout.
- Construct JSON payload including device identifier, status, counter, RFID EPC, RSSI, PC, and raw frame hex string.
- Send POST request; capture HTTP code and response body.
- Update lastHTTPCode and serverStatus based on response code ranges.
- Release HTTP resources.

Error handling:
- Non-positive httpCode indicates failure; logs error string and sets serverStatus to "SERVER ERROR".
- Positive but non-2xx codes mark "HTTP ERROR".
- 2xx codes mark "SEND SUCCESS".

Retry logic:
- No automatic retry is implemented within this function. Retries can be added at call sites or via a wrapper that tracks consecutive failures and exponential backoff.

Connection pooling:
- Uses per-call HTTPClient instance; no persistent connection pool. For high-frequency traffic, consider reusing a single HTTPClient instance and calling end() only when necessary, or use a lightweight TCP client with keep-alive.

Security:
- Uses plain HTTP; no TLS. For production, switch to HTTPS and validate certificates.

```mermaid
flowchart TD
Start(["sendRFIDToServer(epc,rssi,pc,raw)"]) --> CheckWiFi{"WiFi Connected?"}
CheckWiFi --> |No| SetOffline["Set serverStatus = 'WIFI OFFLINE'"] --> End([Return])
CheckWiFi --> |Yes| InitHTTP["Init HTTPClient<br/>begin(SERVER_URL)<br/>addHeader('Content-Type','application/json')<br/>setTimeout(3000)"]
InitHTTP --> BuildJSON["Build JSON payload<br/>{device,status,counter,rfid,rssi,pc,raw}"]
BuildJSON --> Post["http.POST(json)"]
Post --> CodeCheck{"httpCode > 0?"}
CodeCheck --> |No| HandleFail["lastHTTPCode=0<br/>serverStatus='SERVER ERROR'<br/>log errorToString(httpCode)"] --> End
CodeCheck --> |Yes| UpdateCode["lastHTTPCode=httpCode<br/>log response"]
UpdateCode --> RangeCheck{"200 <= code < 300?"}
RangeCheck --> |Yes| SetSuccess["serverStatus='SEND SUCCESS'"] --> End
RangeCheck --> |No| SetHttpErr["serverStatus='HTTP ERROR'"] --> End
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### sendHeartbeat()
Responsibilities:
- Logs heartbeat intent.
- Calls sendRFIDToServer() with empty RFID fields to signal device liveness.

Timing:
- Invoked every 5000ms in loop() when WiFi is connected.

```mermaid
sequenceDiagram
participant Loop as "loop()"
participant HB as "sendHeartbeat()"
participant RF as "sendRFIDToServer()"
Loop->>HB : Every 5s if WiFi connected
HB->>RF : sendRFIDToServer("", "", "", "")
RF-->>Loop : Updates serverStatus
```

**Diagram sources**
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

### RFID Frame Processing and Transmission
Responsibilities:
- parseRFIDBuffer() reads bytes into a fixed-size buffer, validates frame header, length, end byte, and CRC.
- processFrame() decodes inventory results, extracts RSSI, PC, EPC, and raw frame, updates counters and last values, and calls sendRFIDToServer().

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
Extract --> Send["sendRFIDToServer(epc,rssi,pc,raw)"]
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

### Server Integration (server.js)
Responsibilities:
- Accepts POST /api/esp32 with JSON payload.
- Validates body size and JSON structure.
- Stores latestData, increments counters, maintains activity history.
- Exposes GET /api/data for dashboard and serves HTML dashboard at /.

Response behavior:
- Returns 200 with success message and rfid_received flag.
- Returns 400 for invalid JSON.
- Returns 413 for oversized payloads.

```mermaid
sequenceDiagram
participant FW as "ESP32 main.cpp"
participant SRV as "server.js"
FW->>SRV : POST /api/esp32 {device,status,counter,rfid,rssi,pc,raw}
SRV->>SRV : Parse JSON, validate size
SRV->>SRV : Update latestData, activities
SRV-->>FW : 200 {success,message,rfid_received}
```

**Diagram sources**
- [server.js:339-450](file://server.js#L339-L450)

**Section sources**
- [server.js:339-450](file://server.js#L339-L450)

## Dependency Analysis
- Firmware dependencies:
  - Arduino core, WiFi, HTTPClient, Wire, LiquidCrystal_I2C.
  - HardwareSerial for RFID UART.
- External integration:
  - Node.js server on port 3000 with REST endpoints.

```mermaid
graph LR
FW["main.cpp"] --> HTTP["HTTPClient"]
FW --> WIFI["WiFi"]
FW --> UART["HardwareSerial (RFID)"]
FW --> LCD["LiquidCrystal_I2C"]
FW --> SRV["server.js :3000"]
```

**Diagram sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [server.js:1-12](file://server.js#L1-L12)

**Section sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [server.js:1-12](file://server.js#L1-L12)

## Performance Considerations
- JSON construction: String concatenation occurs on each request; consider preallocating buffers or using a compact JSON builder to reduce memory churn.
- HTTPClient lifecycle: Creating and ending HTTPClient per request adds overhead; reuse where possible and minimize allocations.
- Timeout: 3000ms prevents long hangs; tune based on network conditions.
- Heartbeat interval: 5000ms balances connectivity signaling with bandwidth usage.
- Payload size: Raw frame hex strings can grow; limit raw field length or omit when unnecessary to reduce bandwidth.
- Connection pooling: Not used; implement keep-alive or a pooled HTTP client for high-throughput scenarios.
- Memory: Fixed buffer size (300 bytes) for RFID frames; ensure it accommodates maximum expected frames.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and diagnostics:
- WiFi offline:
  - serverStatus shows "WIFI OFFLINE"; ensure connectWiFi() succeeds and checkWiFi() attempts reconnects.
- HTTP errors:
  - serverStatus "HTTP ERROR" indicates non-2xx response; inspect lastHTTPCode and server logs.
- Server unreachable:
  - serverStatus "SERVER ERROR"; verify server.js is running on port 3000 and reachable from ESP32.
- Invalid JSON:
  - Server returns 400; ensure payload fields are present and properly formatted.
- Oversized payload:
  - Server returns 413; trim raw frame or reduce payload size.
- RFID parsing failures:
  - Check CRC mismatches and frame length constraints in parseRFIDBuffer() and processFrame().

Operational tips:
- Monitor lastHTTPCode and serverStatus on LCD and Serial output.
- Use server.js logs to confirm receipt and parsing of payloads.
- Adjust SCAN_INTERVAL and HEARTBEAT_INTERVAL to balance throughput and power.

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [server.js:339-450](file://server.js#L339-L450)

## Conclusion
The ESP32 firmware implements a robust HTTP client workflow for transmitting RFID telemetry to a Node.js server. sendRFIDToServer() handles payload construction, header configuration, timeouts, and response validation, while sendHeartbeat() ensures periodic connectivity checks. Error handling updates serverStatus and lastHTTPCode for visibility. For production deployments, consider adding retries with backoff, switching to HTTPS with certificate validation, optimizing JSON construction, and implementing connection pooling to improve performance and security on embedded systems.

[No sources needed since this section summarizes without analyzing specific files]