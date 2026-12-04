# System Architecture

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
This document describes the ESP32 RFID system architecture implemented in the repository. The system integrates an UHF RFID reader, WiFi connectivity, HTTP client operations to a backend server, and an I2C LCD display. It uses a non-blocking main loop to coordinate periodic tasks: reading RFID frames from serial, parsing and validating frames, sending data to a server, updating the LCD, and maintaining heartbeat messages for server connectivity monitoring.

The current implementation focuses on SCAN_MODE behavior (continuous RFID scanning and reporting). A CONFIG_MODE with web-based setup is not present in the codebase; therefore, this document does not describe mode switching or NVS configuration persistence beyond what is actually implemented. Where relevant, we note that these features are not included in the current source files.

## Project Structure
The project consists of a single Arduino sketch and a PlatformIO configuration file:
- src/main.cpp: Contains all application logic including WiFi connection, RFID frame parsing, HTTP client usage, LCD updates, and the main loop scheduling.
- platformio.ini: Defines the ESP32 environment, framework, dependencies, and build scripts.

```mermaid
graph TB
subgraph "ESP32 Application"
A["main.cpp<br/>WiFi, RFID Parser, HTTP Client, LCD"]
end
subgraph "External Hardware"
H1["RFID Reader (UART2)<br/>EL-UHF-RMT01"]
H2["I2C LCD 16x2"]
end
subgraph "Network"
N1["WiFi AP/Router"]
N2["Backend Server<br/>http://192.168.1.207:3000/api/esp32"]
end
A --> H1
A --> H2
A --> N1
A --> N2
```

**Diagram sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Core Components
- RFID Serial Interface and Buffering
  - Uses HardwareSerial on UART2 to read bytes from the RFID reader into a fixed-size buffer.
  - Implements a parser that locates frame headers, validates length, checks end byte, verifies checksum, and dispatches valid frames to processing logic.
- Frame Processing
  - Parses inventory responses, extracts RSSI, PC, and EPC fields, updates counters, and triggers HTTP transmission.
- HTTP Client and Heartbeat
  - Sends JSON payloads to the configured server URL when WiFi is connected.
  - Periodically sends heartbeat messages to indicate device status.
- WiFi Management
  - Connects to a predefined SSID/password at startup and periodically rechecks connectivity.
- LCD Display Updates
  - Cycles through multiple pages showing system status, IP address, tag count, last EPC, RSSI/PC, server status, and HTTP response codes.
- Main Loop Scheduling
  - Non-blocking timing controls for RFID reads, scan requests, heartbeat, WiFi checks, and LCD updates.

**Section sources**
- [main.cpp:57-74](file://src/main.cpp#L57-L74)
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:561-673](file://src/main.cpp#L561-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:805-894](file://src/main.cpp#L805-L894)

## Architecture Overview
The system follows a modular design within a single sketch, separating concerns by functional areas:
- Input path: RFID serial input -> buffer -> parser -> frame processor
- Output path: frame processor -> HTTP client -> server
- Status path: WiFi manager -> status variables -> LCD updater
- Control path: main loop timers -> periodic actions (scan request, heartbeat, WiFi check)

```mermaid
sequenceDiagram
participant RFID as "RFID Reader (UART2)"
participant Main as "main.cpp Loop"
participant Parser as "parseRFIDBuffer()"
participant Proc as "processFrame()"
participant Net as "HTTPClient"
participant Server as "Backend Server"
participant LCD as "LCD Update"
Main->>RFID : readRFID()
RFID-->>Main : bytes available
Main->>Parser : parseRFIDBuffer()
Parser->>Proc : processFrame(valid frame)
Proc->>Net : sendRFIDToServer(epc,rssi,pc,raw)
Net->>Server : POST JSON
Server-->>Net : HTTP Response
Net-->>Proc : status code
Proc-->>Main : update counters/status
Main->>LCD : updateLCD()
Note over Main,Server : Heartbeat sent periodically if WiFi connected
```

**Diagram sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Detailed Component Analysis

### RFID Frame Parsing and Buffer Management
The buffer management strategy uses a fixed-size array to accumulate incoming bytes from the RFID reader. The parser performs:
- Header detection (start marker)
- Length calculation based on parameter length field
- End byte validation
- Checksum verification
- Dispatch to frame processing upon validity

```mermaid
flowchart TD
Start(["readRFID()"]) --> ReadByte["Read next byte"]
ReadByte --> Append["Append to frameBuffer"]
Append --> ParseLoop{"bufferLength >= 5?"}
ParseLoop --> |No| WaitMore["Wait for more bytes"]
ParseLoop --> |Yes| FindHeader{"frameBuffer[0] == 0xBB?"}
FindHeader --> |No| ShiftOne["removeBufferBytes(1)"]
ShiftOne --> ParseLoop
FindHeader --> |Yes| CalcLen["Compute expectedLength = 7 + paramLen"]
CalcLen --> TooLong{"expectedLength > BUFFER_SIZE?"}
TooLong --> |Yes| DropOne["removeBufferBytes(1)"]
DropOne --> ParseLoop
TooLong --> |No| Enough{"bufferLength < expectedLength?"}
Enough --> |Yes| WaitMore
Enough --> |No| CheckEnd{"frameBuffer[end] == 0x7E?"}
CheckEnd --> |No| DropOne
CheckEnd --> |Yes| CRC{"calculatedCRC == receivedCRC?"}
CRC --> |No| DropOne
CRC --> |Yes| Process["processFrame(frame, expectedLength)"]
Process --> Remove["removeBufferBytes(expectedLength)"]
Remove --> ParseLoop
```

**Diagram sources**
- [main.cpp:561-673](file://src/main.cpp#L561-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

**Section sources**
- [main.cpp:57-74](file://src/main.cpp#L57-L74)
- [main.cpp:561-673](file://src/main.cpp#L561-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

### Frame Processing Logic
Frame processing validates payload lengths, extracts RSSI, PC, and EPC, updates global counters and last values, and triggers HTTP transmission. It also handles error frames and ACK responses from the reader.

```mermaid
flowchart TD
Entry(["processFrame(frame, size)"]) --> MinSize{"size < 7?"}
MinSize --> |Yes| LogShort["Log short frame"] --> Exit
MinSize --> |No| TypeCmd["Parse type/command and paramLen"]
TypeCmd --> NoTag{"type==0x01 && cmd==0xFF?"}
NoTag --> |Yes| HandleNoTag["Handle no-tag/error case"] --> Exit
NoTag --> |No| Inventory{"type==0x02 && cmd==0x22?"}
Inventory --> |Yes| ValidatePayload["Validate paramLen >= 6"]
ValidatePayload --> Valid{"Valid?"}
Valid --> |No| LogInvalid["Log invalid payload"] --> Exit
Valid --> |Yes| Extract["Extract RSSI, PC, EPC"]
Extract --> UpdateState["Update lastEPC/RSSI/PC, counter++"]
UpdateState --> Send["sendRFIDToServer(...)"]
Send --> Exit
Inventory --> |No| OtherType{"type==0x01?"}
OtherType --> |Yes| HandleACK["Log ACK/response"] --> Exit
OtherType --> |No| Unknown["Log unknown frame"] --> Exit
```

**Diagram sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

### HTTP Client and Heartbeat Mechanism
The HTTP client constructs a JSON payload containing device info, counters, RFID fields, and raw frame data. It sets content-type and timeout, posts to the server, and updates status variables based on response codes. The heartbeat function sends a minimal payload periodically when WiFi is connected.

```mermaid
sequenceDiagram
participant Main as "main.cpp Loop"
participant HB as "sendHeartbeat()"
participant HTTP as "sendRFIDToServer()"
participant NET as "HTTPClient"
participant SRV as "Backend Server"
Main->>HB : every HEARTBEAT_INTERVAL
HB->>HTTP : sendRFIDToServer("", "", "", "")
HTTP->>NET : begin(SERVER_URL), addHeader, setTimeout
NET->>SRV : POST JSON
SRV-->>NET : HTTP Code
NET-->>HTTP : code, body
HTTP->>HTTP : update serverStatus, lastHTTPCode
HTTP-->>Main : done
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

### WiFi Management
At startup, the system connects to a predefined SSID and password. During operation, it periodically checks connectivity and attempts reconnection if disconnected.

```mermaid
flowchart TD
Init(["connectWiFi()"]) --> Mode["Set WIFI_STA"]
Mode --> Begin["WiFi.begin(SSID, PASSWORD)"]
Begin --> Wait{"Connected within timeout?"}
Wait --> |Yes| Success["Log IP and continue"]
Wait --> |No| Fail["Log failure"]
MainLoop["checkWiFi()"] --> Interval{"Interval elapsed?"}
Interval --> |No| Skip["Return"]
Interval --> |Yes| Status{"WiFi.status() == WL_CONNECTED?"}
Status --> |Yes| Done["No action"]
Status --> |No| Reconnect["WiFi.reconnect()"]
```

**Diagram sources**
- [main.cpp:733-799](file://src/main.cpp#L733-L799)

**Section sources**
- [main.cpp:733-799](file://src/main.cpp#L733-L799)

### LCD Display Updates
The LCD updater cycles through multiple pages with a time interval, displaying system status, IP address, tag count, last EPC, RSSI/PC, server status, and HTTP response codes.

```mermaid
flowchart TD
Start(["updateLCD()"]) --> Elapsed{"Elapsed since last update?"}
Elapsed --> |No| Return["Return"]
Elapsed --> |Yes| Clear["Clear LCD"]
Clear --> Page{"lcdPage"}
Page --> P0["System header + WiFi status"]
Page --> P1["IP Address"]
Page --> P2["Reader ready + Tag count"]
Page --> P3["Last EPC"]
Page --> P4["RSSI + PC"]
Page --> P5["Server status"]
Page --> P6["HTTP response code"]
P0 --> Next["Increment page"]
P1 --> Next
P2 --> Next
P3 --> Next
P4 --> Next
P5 --> Next
P6 --> Next
Next --> Wrap{"page > 6?"}
Wrap --> |Yes| Reset["Reset to 0"]
Wrap --> |No| Done["Done"]
```

**Diagram sources**
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

**Section sources**
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

### Main Loop and Task Scheduling
The main loop coordinates periodic tasks using non-blocking timers:
- Read RFID serial data
- Update LCD
- Send heartbeat if interval elapsed and WiFi connected
- Request RFID scan if interval elapsed
- Check WiFi connectivity

```mermaid
flowchart TD
LoopStart(["loop()"]) --> ReadRFID["readRFID()"]
ReadRFID --> UpdateLCD["updateLCD()"]
UpdateLCD --> HeartbeatCheck{"HEARTBEAT_INTERVAL elapsed?"}
HeartbeatCheck --> |Yes| SendHB["sendHeartbeat() if connected"]
HeartbeatCheck --> |No| ScanCheck
SendHB --> ScanCheck{"SCAN_INTERVAL elapsed?"}
ScanCheck --> |Yes| RequestScan["requestRFIDScan()"]
ScanCheck --> |No| WiFiCheck
RequestScan --> WiFiCheck{"WIFI_CHECK_INTERVAL elapsed?"}
WiFiCheck --> |Yes| CheckWiFi["checkWiFi()"]
WiFiCheck --> |No| LoopStart
CheckWiFi --> LoopStart
```

**Diagram sources**
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

### Dual-Mode Operation and State Machine Pattern
The documentation objective mentions dual-mode operation (CONFIG_MODE for web-based setup and SCAN_MODE for RFID scanning) with state machine pattern triggered by long button press. In the current codebase:
- There is no CONFIG_MODE or web portal implementation.
- There is no button handling or state machine for mode switching.
- The system operates continuously in SCAN_MODE behavior.

Therefore, this section clarifies that the described dual-mode and state machine are not implemented in the provided files.

[No sources needed since this section summarizes absence of features not present in the codebase]

### Configuration Persistence Using NVS Storage
The documentation objective mentions configuration persistence via NVS storage. In the current codebase:
- There is no NVS usage or persistent configuration module.
- WiFi credentials are defined as constants in the sketch.

Therefore, this section clarifies that NVS persistence is not implemented in the provided files.

[No sources needed since this section summarizes absence of features not present in the codebase]

## Dependency Analysis
The application depends on:
- Arduino core and ESP32 WiFi stack
- LiquidCrystal_I2C library for LCD
- HTTPClient for server communication
- HardwareSerial for RFID UART

```mermaid
graph TB
App["main.cpp"] --> WiFi["WiFi.h"]
App --> HTTP["HTTPClient.h"]
App --> Wire["Wire.h"]
App --> LCD["LiquidCrystal_I2C.h"]
App --> Serial["HardwareSerial (UART2)"]
App --> Server["Backend Server"]
```

**Diagram sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

**Section sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Performance Considerations
- Non-blocking timers prevent blocking delays in the main loop, improving responsiveness.
- Fixed-size buffer avoids dynamic allocation overhead but requires careful handling of overflow conditions.
- HTTPClient is created per request; ensure timeouts are appropriate to avoid long stalls.
- LCD updates are throttled to reduce I/O load.
- Checksum validation ensures robustness against corrupted frames.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and diagnostics:
- Short frames or invalid payloads: The parser logs errors and shifts buffer to recover synchronization.
- CRC mismatch: Indicates corruption; parser logs details and continues scanning.
- WiFi disconnection: The system attempts reconnection; LCD shows offline status.
- Server errors: HTTP response codes are logged and displayed; serverStatus reflects outcomes.

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:561-673](file://src/main.cpp#L561-L673)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Conclusion
The ESP32 RFID system implements a cohesive set of components within a single sketch: RFID serial input buffering and parsing, frame processing, HTTP client communication, WiFi management, and LCD display updates coordinated by a non-blocking main loop. While the documentation objective references dual-mode operation, state machine patterns, and NVS configuration persistence, these features are not present in the current codebase. The system reliably scans RFID tags, validates frames, reports to a backend server, and provides real-time feedback via the LCD. Future enhancements could introduce configurable modes and persistent settings, but such changes would require additional modules and UI components not included here.