# Network Communication

<cite>
**Referenced Files in This Document**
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
This document explains the ESP32 network communication implementation for WiFi and HTTP client usage, focusing on:
- WiFi connection management in STA mode
- Connection status monitoring and automatic reconnection
- Sending RFID data to a remote server via HTTP POST with JSON payload
- Heartbeat mechanism for periodic connectivity awareness
- Timing configuration for WiFi checks and RFID scanning
- Error handling, timeouts, and fallback strategies when connectivity is lost
- JSON request format specification and expected server responses

## Project Structure
The project contains a single main sketch that implements all networking logic:
- src/main.cpp: Contains WiFi setup, HTTP client usage, heartbeat, RFID parsing, and loop scheduling.

```mermaid
graph TB
A["ESP32 Firmware<br/>src/main.cpp"] --> B["WiFi (STA)<br/>connectWiFi(), checkWiFi()"]
A --> C["HTTP Client<br/>sendRFIDToServer(), sendHeartbeat()"]
A --> D["RFID Parser<br/>parseRFIDBuffer(), processFrame()"]
A --> E["LCD I2C<br/>updateLCD()"]
C --> F["Remote Server<br/>http://192.168.1.207:3000/api/esp32"]
```

**Diagram sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Core Components
- WiFi Management
  - STA mode initialization and connection attempt with timeout
  - Periodic WiFi status check and automatic reconnection
- HTTP Client
  - POST requests with JSON payload containing device info, EPC, RSSI, PC, and raw frame
  - Timeout configuration and response code handling
- Heartbeat
  - Periodic status update to keep server aware of device presence
- RFID Data Pipeline
  - Frame parsing, validation, and extraction of EPC/RSSI/PC
  - Triggering HTTP POST upon valid inventory results
- LCD Display
  - Shows WiFi status, IP address, tag count, last EPC/RSSI/PC, server status, and HTTP response code

Key timing constants:
- SCAN_INTERVAL = 700 ms
- HEARTBEAT_INTERVAL = 5000 ms
- WIFI_CHECK_INTERVAL = 5000 ms

**Section sources**
- [main.cpp:52-54](file://src/main.cpp#L52-L54)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Architecture Overview
The system runs a non-blocking loop that:
- Reads RFID frames from UART
- Parses and validates frames
- Sends inventory results to the server via HTTP POST
- Emits heartbeats at fixed intervals
- Checks WiFi connectivity periodically and reconnects if needed
- Updates LCD with current status

```mermaid
sequenceDiagram
participant MCU as "ESP32 Main Loop"
participant RFID as "RFID Parser"
participant HTTP as "HTTP Client"
participant Srv as "Remote Server"
MCU->>RFID : readRFID()
RFID-->>MCU : parseRFIDBuffer() -> processFrame()
alt Valid Inventory Result
MCU->>HTTP : sendRFIDToServer(epc,rssi,pc,raw)
HTTP->>Srv : POST /api/esp32 application/json
Srv-->>HTTP : HTTP Status Code + Body
HTTP-->>MCU : Update serverStatus, lastHTTPCode
else No Tag or Error
Note over MCU,RFID : Skip sending
end
MCU->>MCU : Every 5000ms
MCU->>HTTP : sendHeartbeat()
HTTP->>Srv : POST /api/esp32 application/json (empty fields)
Srv-->>HTTP : Response
HTTP-->>MCU : Update serverStatus
MCU->>MCU : Every 5000ms
MCU->>MCU : checkWiFi()
alt Not Connected
MCU->>MCU : WiFi.reconnect()
end
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Detailed Component Analysis

### WiFi Connection Management
- STA Mode Operation
  - The device sets WiFi mode to STA and attempts to connect using configured SSID and password.
  - Initial connection includes a blocking wait with a timeout to establish connectivity during startup.
- Connection Status Monitoring
  - A periodic function checks WiFi status every 5 seconds. If disconnected, it triggers reconnection.
- Automatic Reconnection Handling
  - Uses the WiFi library’s reconnect method to resume connection without rebooting.

```mermaid
flowchart TD
Start(["Start"]) --> SetMode["Set WiFi Mode = STA"]
SetMode --> BeginConnect["Begin Connect with SSID/Password"]
BeginConnect --> WaitLoop{"Connected?"}
WaitLoop --> |No| Delay["Delay 500ms"]
Delay --> WaitLoop
WaitLoop --> |Yes| Success["Connected<br/>Print Local IP"]
WaitLoop --> |Timeout| Fail["Not Connected<br/>Continue Boot"]
Success --> End(["Ready"])
Fail --> End
```

**Diagram sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)

**Section sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)

### HTTP Client Usage and JSON Payload
- POST Request Construction
  - Content-Type set to application/json
  - Timeout configured to 3000 ms
  - JSON includes device identifier, status, counter, rfid (EPC), rssi, pc, and raw frame bytes
- Response Handling
  - On success (HTTP 2xx), updates server status to indicate success
  - On failure (non-2xx or error), records error state and logs error string
- Fallback Strategy
  - If WiFi is not connected, the function returns early without attempting the request and marks status as offline

```mermaid
flowchart TD
Entry(["sendRFIDToServer(epc,rssi,pc,raw)"]) --> CheckWiFi{"WiFi Connected?"}
CheckWiFi --> |No| Offline["Set serverStatus=WIFI OFFLINE<br/>Return"]
CheckWiFi --> |Yes| InitHTTP["Init HTTPClient<br/>Set URL, Header, Timeout"]
InitHTTP --> BuildJSON["Build JSON Payload"]
BuildJSON --> Post["POST to Server"]
Post --> Resp{"HTTP Code > 0?"}
Resp --> |Yes| HandleOK["Update lastHTTPCode<br/>Parse body<br/>If 2xx: SEND SUCCESS<br/>Else: HTTP ERROR"]
Resp --> |No| HandleErr["lastHTTPCode=0<br/>serverStatus=SERVER ERROR<br/>Log errorToString"]
HandleOK --> End(["End"])
HandleErr --> End
Offline --> End
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### Heartbeat Mechanism
- Purpose
  - Periodically sends a minimal payload to inform the server that the device is alive and reachable.
- Implementation
  - Invoked every 5000 ms when WiFi is connected
  - Calls the same POST endpoint with empty RFID fields; server can use this to track liveness

```mermaid
sequenceDiagram
participant MCU as "ESP32 Main Loop"
participant HTTP as "HTTP Client"
participant Srv as "Remote Server"
MCU->>MCU : Every 5000ms
MCU->>HTTP : sendHeartbeat()
HTTP->>Srv : POST /api/esp32 application/json {device,status,counter,...}
Srv-->>HTTP : HTTP Status Code
HTTP-->>MCU : Update serverStatus
```

**Diagram sources**
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:866-876](file://src/main.cpp#L866-L876)

**Section sources**
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:866-876](file://src/main.cpp#L866-L876)

### RFID Data Processing and Transmission
- Frame Parsing
  - Validates header, parameter length, end byte, and checksum
  - Extracts RSSI (1 byte), PC (2 bytes), and EPC (variable length)
- Transmission Trigger
  - Upon successful inventory result, constructs JSON and calls the HTTP POST function
- Buffer Management
  - Maintains a circular buffer-like structure to accumulate incoming bytes and extract complete frames

```mermaid
flowchart TD
Read(["readRFID()"]) --> Parse["parseRFIDBuffer()"]
Parse --> Validate["Validate Header, Length, End Byte, CRC"]
Validate --> |Valid| Process["processFrame()"]
Process --> Inventory{"Type=0x02, Cmd=0x22?"}
Inventory --> |Yes| Extract["Extract RSSI, PC, EPC<br/>Update counters"]
Extract --> Send["sendRFIDToServer(epc,rssi,pc,raw)"]
Inventory --> |No| Log["Log ACK or other frames"]
Send --> Done(["Done"])
Log --> Done
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### Timing Configuration
- SCAN_INTERVAL = 700 ms: Controls how often an inventory command is sent to the RFID reader
- HEARTBEAT_INTERVAL = 5000 ms: Controls heartbeat frequency
- WIFI_CHECK_INTERVAL = 5000 ms: Controls WiFi status check and reconnection attempts

These intervals are enforced in the main loop using millis-based non-blocking timers.

**Section sources**
- [main.cpp:52-54](file://src/main.cpp#L52-L54)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Dependency Analysis
- Internal Dependencies
  - WiFi module used by connectWiFi and checkWiFi
  - HTTPClient used by sendRFIDToServer and sendHeartbeat
  - RFID parser functions depend on buffer management and checksum calculation
- External Dependencies
  - Remote HTTP server endpoint for data ingestion and heartbeat acknowledgment

```mermaid
graph LR
WiFi["WiFi Library"] --> Conn["connectWiFi()"]
WiFi --> Check["checkWiFi()"]
HTTP["HTTPClient Library"] --> Post["sendRFIDToServer()"]
HTTP --> HB["sendHeartbeat()"]
Parser["parseRFIDBuffer()"] --> Proc["processFrame()"]
Proc --> Post
HB --> Srv["Remote Server"]
Post --> Srv
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)

## Performance Considerations
- Non-blocking Timers: All intervals use millis() to avoid blocking delays in the main loop.
- HTTP Timeout: Set to 3000 ms to prevent long hangs on network issues.
- Buffer Size: Fixed buffer limits frame size; oversized frames are rejected to protect memory.
- Scan Frequency: 700 ms interval balances throughput and power consumption.
- Heartbeat Overhead: Minimal payload reduces bandwidth and CPU usage.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
- WiFi Connectivity Issues
  - Symptom: Device shows “WIFI OFFLINE” and does not send data
  - Actions:
    - Verify SSID/password and AP availability
    - Ensure initial connection timeout completes
    - Confirm periodic check triggers reconnection
- HTTP Errors
  - Symptom: serverStatus shows “HTTP ERROR” or “SERVER ERROR”
  - Actions:
    - Check server endpoint URL and port
    - Inspect lastHTTPCode and logged error strings
    - Validate JSON payload fields and content type
- RFID Frame Errors
  - Symptom: Logs indicate invalid length, wrong end byte, or CRC mismatch
  - Actions:
    - Verify reader firmware and cable connections
    - Ensure buffer is large enough for payloads
    - Review checksum calculation ranges
- Heartbeat Not Received by Server
  - Symptom: Server does not see periodic heartbeats
  - Actions:
    - Confirm WiFi is connected before heartbeat
    - Verify server accepts minimal payloads
    - Check firewall/router rules for outbound HTTP

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)

## Conclusion
The ESP32 firmware implements robust WiFi and HTTP networking for RFID data transmission and heartbeat signaling. It uses STA mode with periodic reconnection, non-blocking timers for scan and heartbeat, and clear error handling for network failures. The JSON payload includes device identity, tag EPC, signal strength, protocol control, and raw frame data, enabling comprehensive tracking and diagnostics on the server side.

[No sources needed since this section summarizes without analyzing specific files]