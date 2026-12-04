# Network Communication Layer

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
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
This document describes the network communication layer for an ESP32-based RFID monitoring system. It covers:
- WiFi connection management in STA mode, status monitoring, and reconnection logic
- HTTP client implementation to send RFID data to a remote server via POST with JSON payload
- Heartbeat mechanism that periodically checks connectivity every 5 seconds
- Server URL configuration, timeout handling, error recovery, and response code processing
- Network security considerations and connection pooling strategies

The implementation is contained primarily in a single Arduino sketch file and uses the ESP32 Arduino core libraries for WiFi and HTTP.

## Project Structure
The project consists of:
- A main Arduino sketch implementing WiFi, HTTP, RFID parsing, LCD updates, and periodic tasks
- A PlatformIO configuration defining the board, framework, dependencies, and serial monitor settings

```mermaid
graph TB
A["ESP32 Device"] --> B["WiFi (STA Mode)"]
A --> C["HTTP Client (POST JSON)"]
A --> D["RFID Reader (UART)"]
A --> E["LCD I2C Display"]
C --> F["Remote Server API"]
```

**Diagram sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Core Components
- WiFi Manager: Connects in STA mode, monitors connection status, and attempts reconnection when disconnected.
- HTTP Client: Sends POST requests with JSON payloads containing device metadata and RFID tag information.
- Heartbeat: Periodically sends a lightweight connectivity check to the server every 5 seconds.
- RFID Parser: Reads frames from UART, validates checksums, extracts EPC/RSSI/PC, and triggers HTTP transmission.
- LCD UI: Displays connection status, IP address, tag counts, last EPC, RSSI, PC, and HTTP response codes.

Key responsibilities and interactions are detailed in the following sections.

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:52-54](file://src/main.cpp#L52-L54)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Architecture Overview
The system runs on an ESP32 using the Arduino framework. The main loop coordinates RFID scanning, heartbeat, WiFi checks, and LCD updates. When a valid RFID frame is parsed, the device constructs a JSON payload and posts it to the configured server URL. A heartbeat task sends a minimal payload every 5 seconds to keep the connection alive and report device status.

```mermaid
sequenceDiagram
participant MCU as "ESP32 Main Loop"
participant RFID as "RFID UART Parser"
participant HTTP as "HTTP Client"
participant Srv as "Remote Server API"
MCU->>RFID : readRFID()
RFID-->>MCU : Valid inventory frame
MCU->>HTTP : sendRFIDToServer(epc,rssi,pc,raw)
HTTP->>Srv : POST /api/esp32 {device,status,counter,rfid,rssi,pc,raw}
Srv-->>HTTP : HTTP Response Code
HTTP-->>MCU : Status update (SEND SUCCESS / HTTP ERROR / SERVER ERROR)
MCU->>MCU : updateLCD()
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Detailed Component Analysis

### WiFi Connection Management (STA Mode)
- Connection initiation: The device sets WiFi mode to STA and begins connecting using SSID and password constants.
- Timeout behavior: An initial connection attempt has a bounded wait period before reporting success or failure.
- Status monitoring: The loop periodically checks WiFi status and displays it on the LCD.
- Reconnection logic: If the connection drops, the device calls reconnect to restore connectivity.

```mermaid
flowchart TD
Start(["Start"]) --> SetMode["Set WiFi Mode = STA"]
SetMode --> BeginConn["Begin Connection with SSID/Password"]
BeginConn --> WaitLoop{"Connected within timeout?"}
WaitLoop --> |Yes| Connected["Mark Connected<br/>Log IP"]
WaitLoop --> |No| NotConnected["Report Not Connected"]
Connected --> Monitor["Monitor Status in Loop"]
NotConnected --> Monitor
Monitor --> CheckInterval{"Check Interval Reached?"}
CheckInterval --> |No| Monitor
CheckInterval --> |Yes| IsConnected{"WiFi.status == WL_CONNECTED?"}
IsConnected --> |Yes| Monitor
IsConnected --> |No| Reconnect["Call WiFi.reconnect()"]
Reconnect --> Monitor
```

**Diagram sources**
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

### HTTP Client Implementation (POST JSON)
- Endpoint configuration: The server URL is defined as a constant and used by the HTTP client.
- Payload construction: A JSON object includes device identifier, status, counter, RFID fields (EPC, RSSI, PC), and raw frame bytes.
- Request lifecycle: The client initializes, sets headers, configures timeout, performs POST, processes response codes, and closes the connection.
- Error handling: Non-positive HTTP codes trigger error logging and status updates; successful responses update the last HTTP code and status.

```mermaid
flowchart TD
Entry(["sendRFIDToServer"]) --> WifiCheck{"WiFi connected?"}
WifiCheck --> |No| Offline["Set status=WIFI OFFLINE<br/>Return"]
WifiCheck --> |Yes| Init["Init HTTPClient<br/>begin(SERVER_URL)<br/>set Content-Type=application/json<br/>setTimeout(3000)"]
Init --> BuildJSON["Build JSON payload"]
BuildJSON --> Post["http.POST(json)"]
Post --> CodeCheck{"httpCode > 0?"}
CodeCheck --> |Yes| SuccessRange{"200 <= code < 300?"}
SuccessRange --> |Yes| SendOK["lastHTTPCode=code<br/>status=SEND SUCCESS"]
SuccessRange --> |No| HttpErr["lastHTTPCode=code<br/>status=HTTP ERROR"]
CodeCheck --> |No| NetErr["lastHTTPCode=0<br/>status=SERVER ERROR<br/>log errorToString(code)"]
SendOK --> End(["http.end()"])
HttpErr --> End
NetErr --> End
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:16-17](file://src/main.cpp#L16-L17)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### Heartbeat Mechanism
- Frequency: Every 5 seconds, the loop checks if the interval has elapsed.
- Condition: Only sends a heartbeat when WiFi is connected.
- Payload: Uses the same HTTP function with empty RFID fields to transmit a minimal status message.

```mermaid
sequenceDiagram
participant Loop as "Main Loop"
participant HB as "Heartbeat"
participant HTTP as "HTTP Client"
participant Srv as "Remote Server API"
Loop->>HB : Check HEARTBEAT_INTERVAL
HB->>Loop : WiFi.status == WL_CONNECTED?
Loop->>HTTP : sendRFIDToServer("", "", "", "")
HTTP->>Srv : POST minimal JSON
Srv-->>HTTP : Response Code
HTTP-->>Loop : Update serverStatus
```

**Diagram sources**
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:52-54](file://src/main.cpp#L52-L54)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

### RFID Frame Processing and Transmission
- Parsing: The parser reads bytes into a buffer, validates header/end markers, computes CRC, and dispatches valid frames.
- Inventory handling: For type/command matching inventory results, it extracts RSSI, PC, and EPC, updates counters, and calls the HTTP sender.
- Logging: Serial logs provide visibility into raw frames, errors, and detected tags.

```mermaid
flowchart TD
Read["readRFID()"] --> Buffer["Append to frameBuffer"]
Buffer --> Parse["parseRFIDBuffer()"]
Parse --> Header{"frameBuffer[0] == 0xBB ?"}
Header --> |No| Drop["removeBufferBytes(1)"]
Header --> |Yes| Length["Compute expectedLength"]
Length --> Enough{"bufferLength >= expectedLength ?"}
Enough --> |No| Wait["Wait more bytes"]
Enough --> |Yes| EndByte{"End byte == 0x7E ?"}
EndByte --> |No| Drop
EndByte --> |Yes| CRC{"CRC matches?"}
CRC --> |No| Drop
CRC --> |Yes| Process["processFrame()"]
Process --> Inventory{"Type==0x02 && Cmd==0x22 ?"}
Inventory --> |Yes| Extract["Extract RSSI, PC, EPC<br/>Update counters"]
Extract --> Send["sendRFIDToServer(...)"]
Inventory --> |No| Other["Handle ACK/Other"]
Send --> Done["Done"]
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### LCD Status Display
- Pages cycle through system info, WiFi status, IP address, tag count, last EPC, RSSI/PC, server status, and HTTP response code.
- Updates are throttled by an interval to avoid excessive refresh.

**Section sources**
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

## Dependency Analysis
- External libraries:
  - WiFi: Provides STA mode connection, status checks, and reconnection.
  - HTTPClient: Handles HTTP request/response lifecycle, timeouts, and JSON content-type.
  - LiquidCrystal_I2C: Drives the I2C LCD display.
- Internal coupling:
  - Main loop orchestrates RFID reading, heartbeat, scan scheduling, WiFi checks, and LCD updates.
  - RFID parsing triggers HTTP transmission upon valid inventory frames.
  - Heartbeat reuses the same HTTP sender with minimal payload.

```mermaid
graph LR
Main["main.cpp"] --> WiFiLib["WiFi Library"]
Main --> HTTPLib["HTTPClient Library"]
Main --> LCDDriver["LiquidCrystal_I2C"]
Main --> RFIDUART["HardwareSerial (UART2)"]
HTTPLib --> RemoteAPI["Remote Server API"]
```

**Diagram sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Performance Considerations
- HTTP timeout: Set to 3000 ms to prevent long blocking during network issues.
- Non-blocking timers: Use millis() intervals for heartbeat, scan, WiFi checks, and LCD updates to keep the loop responsive.
- Buffer management: RFID buffer size and reset logic prevent overflow and ensure robust parsing under high throughput.
- Connection reuse: Each HTTP call creates and destroys a client instance; consider connection pooling if server load or latency becomes a concern.
- Payload size: JSON includes raw frame bytes; ensure payloads remain within reasonable limits to avoid memory pressure.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
- WiFi not connecting:
  - Verify SSID/password constants and router availability.
  - Check initial connection timeout and subsequent reconnection attempts.
  - Observe LCD “WIFI: OFFLINE” and serial logs for connection progress.
- HTTP failures:
  - Confirm SERVER_URL is reachable and accepts POST requests with application/json.
  - Inspect lastHTTPCode and serverStatus for SEND SUCCESS, HTTP ERROR, or SERVER ERROR.
  - Review http.errorToString output for diagnostic details.
- Heartbeat not received:
  - Ensure WiFi is connected; heartbeat only sends when connected.
  - Verify HEARTBEAT_INTERVAL and loop execution timing.
- RFID parsing errors:
  - Check end byte validation and CRC mismatches in serial logs.
  - Validate parameter length and EPC length constraints.

**Section sources**
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

## Conclusion
The network communication layer integrates WiFi connectivity, periodic heartbeats, and HTTP POST transmissions of RFID data. It employs straightforward timeout and error handling, with clear status indicators on both serial and LCD. For production deployments, consider adding TLS for security, implementing persistent connections or connection pooling, and refining retry/backoff strategies for resilience.

[No sources needed since this section summarizes without analyzing specific files]