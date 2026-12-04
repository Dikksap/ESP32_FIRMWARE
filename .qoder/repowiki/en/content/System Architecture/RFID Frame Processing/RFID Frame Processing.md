# RFID Frame Processing

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [platformio.ini](file://platformio.ini)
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
This document explains the RFID frame processing pipeline for an ESP32-based system that communicates with an EL-UHF-RMT01 UHF RFID reader over UART. It covers:
- The EL-UHF-RMT01 protocol framing, CRC validation, and command handling
- A 300-byte serial buffer used to accumulate incoming bytes and parse complete frames
- Inventory command (0x22) processing, including RSSI and PC extraction and EPC parsing
- Error handling for malformed frames, timeouts, and reader communication failures
- Duplicate EPC filtering using a 5-second TTL and a 10-slot circular buffer

The implementation is primarily contained in a single Arduino sketch, with a companion Node.js server for dashboarding and telemetry.

## Project Structure
The project consists of:
- An ESP32 Arduino sketch implementing RFID reading, frame parsing, and HTTP reporting
- A PlatformIO configuration for build settings
- A Node.js server providing a web dashboard and API endpoints

```mermaid
graph TB
subgraph "ESP32 Device"
RFID["EL-UHF-RMT01 Reader"]
UART["UART2 (115200)"]
Buffer["300-byte Serial Buffer"]
Parser["Frame Parser<br/>CRC + End Byte"]
Processor["Inventory Handler<br/>RSSI/PC/EPC"]
WiFi["WiFi Client"]
HTTP["HTTP POST /api/esp32"]
LCD["LCD I2C Display"]
end
subgraph "Server"
Server["Node.js HTTP Server"]
API["POST /api/esp32"]
Dashboard["GET / and GET /api/data"]
end
RFID --> UART
UART --> Buffer
Buffer --> Parser
Parser --> Processor
Processor --> HTTP
HTTP --> Server
Server --> API
API --> Dashboard
WiFi --> HTTP
LCD --> |"Updates"| Processor
```

**Diagram sources**
- [main.cpp:37-46](file://src/main.cpp#L37-L46)
- [main.cpp:58-63](file://src/main.cpp#L58-L63)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)
- [server.js:339-513](file://server.js#L339-L513)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [server.js:1-513](file://server.js#L1-L513)

## Core Components
- UART interface to the EL-UHF-RMT01 reader on HardwareSerial2 at 115200 baud
- 300-byte linear buffer for accumulating raw serial data
- Frame parser that locates header 0xBB, validates end byte 0x7E, and verifies checksum
- Inventory handler for type 0x02, command 0x22, extracting RSSI (1 byte), PC (2 bytes), and variable-length EPC
- HTTP client sending JSON payloads to a remote server
- LCD display updates for status and last read values

Key responsibilities are implemented within the main sketch file.

**Section sources**
- [main.cpp:37-46](file://src/main.cpp#L37-L46)
- [main.cpp:58-63](file://src/main.cpp#L58-L63)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:805-894](file://src/main.cpp#L805-L894)

## Architecture Overview
The system runs on an ESP32 device that periodically issues a single inventory command to the reader, parses responses, and reports detected tags to a remote server via HTTP. A Node.js server exposes a dashboard and API for monitoring.

```mermaid
sequenceDiagram
participant Loop as "Arduino loop()"
participant UART as "HardwareSerial2"
participant Buf as "frameBuffer[300]"
participant Parse as "parseRFIDBuffer()"
participant Proc as "processFrame()"
participant HTTP as "sendRFIDToServer()"
participant Srv as "Node.js server.js"
Loop->>UART : readRFID()
UART-->>Buf : append bytes
Loop->>Parse : parseRFIDBuffer()
Parse->>Parse : find 0xBB header
Parse->>Parse : check end byte 0x7E
Parse->>Parse : validate CRC
Parse->>Proc : processFrame(frame)
Proc->>Proc : handle type=0x02 cmd=0x22
Proc->>HTTP : send(epc,rssi,pc,raw)
HTTP->>Srv : POST /api/esp32
Srv-->>HTTP : 200 OK
```

**Diagram sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [server.js:339-449](file://server.js#L339-L449)

## Detailed Component Analysis

### EL-UHF-RMT01 Protocol Framing
- Header: 0xBB
- Type: frame[1]
- Command: frame[2]
- Parameter Length: big-endian 16-bit from frame[3..4]
- Parameters: frame[5..(5+PL-1)]
- Checksum: frame[(expectedLength-2)]
- End Byte: 0x7E at frame[(expectedLength-1)]

The parser enforces these rules and rejects frames that do not match.

```mermaid
flowchart TD
Start(["Start parseRFIDBuffer"]) --> HasHeader{"frameBuffer[0] == 0xBB?"}
HasHeader --> |No| DropOne["removeBufferBytes(1)"]
DropOne --> LoopCheck{"bufferLength >= 5?"}
HasHeader --> |Yes| CalcLen["expectedLength = 7 + PL"]
CalcLen --> TooLong{"expectedLength > BUFFER_SIZE?"}
TooLong --> |Yes| DropOne
TooLong --> |No| Enough{"bufferLength >= expectedLength?"}
Enough --> |No| Wait["Return until more bytes arrive"]
Enough --> |Yes| CheckEnd{"frame[end] == 0x7E?"}
CheckEnd --> |No| DropOne
CheckEnd --> |Yes| CRC{"calculatedCRC == receivedCRC?"}
CRC --> |No| DropOne
CRC --> |Yes| Process["processFrame(frame, expectedLength)"]
Process --> Remove["removeBufferBytes(expectedLength)"]
Remove --> LoopCheck
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)

### Buffer Management System
- A fixed-size array of 300 bytes accumulates incoming serial data
- When full, it resets to avoid overflow
- Bytes are removed from the front after successful parsing or when misaligned
- The parser advances by one byte on errors to resynchronize

```mermaid
flowchart TD
In(["Incoming byte"]) --> Full{"bufferLength >= 300?"}
Full --> |Yes| Reset["bufferLength = 0"]
Full --> |No| Append["frameBuffer[bufferLength++] = byte"]
Append --> ParseCall["parseRFIDBuffer()"]
ParseCall --> Done([Next iteration])
```

**Diagram sources**
- [main.cpp:58-63](file://src/main.cpp#L58-L63)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)

**Section sources**
- [main.cpp:58-63](file://src/main.cpp#L58-L63)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

### Inventory Command (0x22) Processing
- The device sends a single inventory command packet to the reader every SCAN_INTERVAL
- Responses with type 0x02 and command 0x22 are parsed as tag reads
- Payload structure:
  - RSSI: 1 byte at parameter[0]
  - PC: 2 bytes at parameter[1..2]
  - EPC: variable length at parameter[3..], length = parameterLength - 5
  - Tag CRC: 2 bytes following EPC (not validated here)

Validation ensures minimum payload size and even EPC length.

```mermaid
flowchart TD
Start(["processFrame(type=0x02, cmd=0x22)"]) --> MinLen{"parameterLength >= 6?"}
MinLen --> |No| ErrShort["Log error and return"]
MinLen --> |Yes| EPClen["epcLength = parameterLength - 5"]
EPClen --> ValidEPC{"epcLength > 0 && <= 250 && even?"}
ValidEPC --> |No| ErrEPC["Log invalid EPC length and return"]
ValidEPC --> |Yes| Extract["Extract RSSI, PC, EPC"]
Extract --> Update["Update lastEPC/RSSI/PC and counter"]
Update --> Send["sendRFIDToServer(epc,rssi,pc,raw)"]
Send --> End([Done])
```

**Diagram sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)

### RSSI and PC Extraction, EPC Parsing
- RSSI is converted to a hex string from a single byte
- PC is converted to a hex string from two bytes
- EPC is converted to a hex string from the remaining parameter bytes
- These values are stored for display and transmitted to the server

**Section sources**
- [main.cpp:470-490](file://src/main.cpp#L470-L490)
- [main.cpp:492-524](file://src/main.cpp#L492-L524)

### Error Handling for Malformed Frames, Timeouts, and Reader Failures
- Short frames (< 7 bytes) are rejected
- Invalid end byte (not 0x7E) causes desynchronization by dropping one byte
- CRC mismatch triggers logging and resynchronization
- Excessively long frames (> 300 bytes) are rejected
- No-tag responses (type 0x01, command 0xFF with specific parameter) are handled
- Unknown commands are logged but not processed as inventory
- HTTP timeout and connection errors update server status accordingly

```mermaid
flowchart TD
Start(["parse/process"]) --> Short{"frameSize < 7?"}
Short --> |Yes| Reject["Reject short frame"]
Short --> |No| EndByte{"end byte == 0x7E?"}
EndByte --> |No| Resync["Drop 1 byte and continue"]
EndByte --> |Yes| CRCOK{"CRC matches?"}
CRCOK --> |No| LogCRC["Log CRC mismatch"]
LogCRC --> Resync
CRCOK --> |Yes| HandleType{"type==0x01 && cmd==0xFF?"}
HandleType --> |Yes| NoTag["Handle no-tag response"]
HandleType --> |No| Inventory{"type==0x02 && cmd==0x22?"}
Inventory --> |Yes| ParseInv["Parse inventory fields"]
Inventory --> |No| Other["Log non-inventory frame"]
ParseInv --> Send["Send to server"]
Send --> Status{"HTTP success?"}
Status --> |Yes| Success["serverStatus = SEND SUCCESS"]
Status --> |No| Failure["serverStatus = SERVER ERROR"]
```

**Diagram sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### Duplicate EPC Filtering Algorithm (5s TTL, 10-slot Circular Buffer)
Note: The current repository does not implement duplicate EPC filtering. The following describes the intended algorithm to meet the objective.

- Maintain a circular buffer of 10 slots, each storing an EPC and a timestamp
- On receiving a new EPC:
  - If present within the last 5 seconds, discard as duplicate
  - Otherwise, insert into the next slot, updating its timestamp
  - Evict entries older than 5 seconds during insertion or periodic cleanup
- Complexity: O(1) per insertion; O(10) worst-case scan for duplicates

```mermaid
flowchart TD
Start(["New EPC received"]) --> Scan["Scan 10-slot buffer"]
Scan --> Found{"Found same EPC within 5s?"}
Found --> |Yes| Discard["Discard duplicate"]
Found --> |No| Insert["Insert EPC with timestamp"]
Insert --> Cleanup["Remove entries older than 5s"]
Cleanup --> End([Done])
```

[No sources needed since this diagram shows conceptual workflow, not actual code structure]

## Dependency Analysis
- The ESP32 sketch depends on:
  - Arduino core and ESP32-specific libraries (WiFi, HTTPClient, Wire, LiquidCrystal_I2C)
  - HardwareSerial2 for UART communication with the RFID reader
- The Node.js server depends on:
  - Node.js http module
  - Provides REST endpoints for ingestion and dashboard data

```mermaid
graph LR
Sketch["main.cpp"] --> Arduino["Arduino/ESP32 SDK"]
Sketch --> WiFi["WiFi & HTTPClient"]
Sketch --> UART["HardwareSerial2"]
Sketch --> LCD["LiquidCrystal_I2C"]
Server["server.js"] --> Node["Node.js http"]
Sketch --> |"POST /api/esp32"| Server
```

**Diagram sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [main.cpp:37-46](file://src/main.cpp#L37-L46)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [server.js:1-12](file://server.js#L1-L12)
- [server.js:339-513](file://server.js#L339-L513)

**Section sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [main.cpp:37-46](file://src/main.cpp#L37-L46)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [server.js:1-12](file://server.js#L1-L12)
- [server.js:339-513](file://server.js#L339-L513)

## Performance Considerations
- The 300-byte buffer is sufficient for typical EL-UHF-RMT01 frames; ensure parameter lengths remain within bounds
- Avoid excessive Serial printing in production to reduce CPU overhead
- HTTP requests include a 3-second timeout; network latency can affect throughput
- Periodic scanning interval (SCAN_INTERVAL) controls reader polling frequency; adjust based on tag density and power constraints
- The Node.js server limits body size and activity history to prevent memory growth

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- CRC mismatches: Indicates corrupted frames; verify wiring and baud rate (115200)
- End byte errors: Desynchronization due to noise; the parser automatically drops one byte to recover
- Buffer reset messages: Occur when input exceeds 300 bytes; inspect reader output and parameter lengths
- No-tag responses: Expected under low tag presence; confirm reader operation and antenna placement
- HTTP errors: Check WiFi connectivity and server availability; monitor serverStatus and lastHTTPCode
- Dashboard offline: Ensure server is running and ESP32 can reach the endpoint

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [server.js:339-449](file://server.js#L339-L449)

## Conclusion
The ESP32 sketch implements a robust pipeline for EL-UHF-RMT01 RFID frame processing:
- Accurate framing with header/end-byte checks and CRC validation
- Correct parsing of inventory responses, including RSSI, PC, and EPC
- Reliable error handling for malformed frames and communication issues
- Integration with a Node.js server for real-time monitoring

To fully satisfy the duplicate EPC filtering requirement, add a 10-slot circular buffer with 5-second TTL as described in the conceptual overview.

[No sources needed since this section summarizes without analyzing specific files]