# RFID Processing Module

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
This document explains the RFID processing module for the EL-UHF-RMT01 reader, focusing on binary frame parsing and protocol handling. It covers header detection (0xBB), command type identification, parameter length calculation, CRC validation, single inventory command (0x22) implementation, response processing for tag detection results, RSSI signal strength extraction, PC (Protocol Control) field parsing, EPC (Electronic Product Code) extraction from variable-length payloads, error handling for malformed frames, timeout conditions, and reader communication failures. The analysis is grounded in the actual codebase.

## Project Structure
The project is a minimal ESP32 Arduino application with a single source file containing all RFID logic, networking, and display utilities.

```mermaid
graph TB
A["ESP32 App<br/>src/main.cpp"] --> B["UART2 (RFID RX/TX)<br/>HardwareSerial RFID(2)"]
A --> C["WiFi + HTTP Client<br/>HTTP POST to server"]
A --> D["LCD I2C Display<br/>LiquidCrystal_I2C"]
A --> E["Timers & Buffers<br/>frameBuffer, counters"]
```

**Diagram sources**
- [main.cpp:37-46](file://src/main.cpp#L37-L46)
- [main.cpp:57-87](file://src/main.cpp#L57-L87)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Core Components
- UART interface to EL-UHF-RMT01 reader over HardwareSerial on pins 17/16 at 115200 baud.
- Frame parser that detects 0xBB header, validates end byte 0x7E, computes checksum, and dispatches to frame processor.
- Single inventory command sender (0x22) sent periodically.
- Response processor that extracts RSSI, PC, and EPC from inventory responses.
- Network client that posts JSON payload including device info, counter, EPC, RSSI, PC, and raw frame.
- LCD display showing system status, IP, tag count, last EPC/RSSI/PC, and HTTP status.

Key responsibilities are implemented within a single translation unit; there are no separate configuration files beyond platformio settings.

**Section sources**
- [main.cpp:37-46](file://src/main.cpp#L37-L46)
- [main.cpp:57-87](file://src/main.cpp#L57-L87)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-727](file://src/main.cpp#L678-L727)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Architecture Overview
The runtime flow reads bytes from the RFID reader into a circular buffer, parses complete frames, validates them, processes inventory responses, and optionally sends data to a remote server.

```mermaid
sequenceDiagram
participant U as "User Loop"
participant R as "readRFID()"
participant P as "parseRFIDBuffer()"
participant V as "processFrame()"
participant S as "sendRFIDToServer()"
U->>R : loop() calls readRFID()
R->>R : read bytes into frameBuffer
R->>P : parseRFIDBuffer()
P->>P : detect 0xBB header
P->>P : compute expectedLength = 7 + paramLen
P->>P : validate end byte 0x7E
P->>P : verify checksum
P->>V : processFrame(frame, expectedLength)
V->>V : handle type/cmd == 0x02/0x22
V->>S : sendRFIDToServer(epc,rssi,pc,raw)
S-->>U : update serverStatus / lastHTTPCode
```

**Diagram sources**
- [main.cpp:678-727](file://src/main.cpp#L678-L727)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Detailed Component Analysis

### Binary Frame Structure and Parsing
The reader uses a fixed framing format:
- Header: 0xBB
- Type: 1 byte
- Command: 1 byte
- Parameter Length: 2 bytes (big-endian)
- Parameters: N bytes
- Checksum: 1 byte (sum of bytes from Type to just before checksum)
- End marker: 0x7E

Parsing steps:
- Detect header 0xBB.
- Read parameter length from bytes 3–4 (big-endian).
- Compute expectedLength = 7 + parameterLength.
- Ensure expectedLength fits in buffer and not larger than BUFFER_SIZE.
- Wait until full frame is available.
- Validate end byte 0x7E.
- Verify checksum by summing bytes from index 1 to crcPosition-1 and comparing with received checksum.

```mermaid
flowchart TD
Start(["Start parseRFIDBuffer"]) --> CheckHdr["Check frameBuffer[0] == 0xBB"]
CheckHdr --> |No| DropOne["removeBufferBytes(1)"]
DropOne --> Loop["Loop again"]
CheckHdr --> |Yes| CalcLen["paramLen = (buf[3]<<8)|buf[4]<br/>expectedLength = 7 + paramLen"]
CalcLen --> SizeOK{"expectedLength <= BUFFER_SIZE?"}
SizeOK --> |No| DropOne
SizeOK --> |Yes| Enough{"bufferLength >= expectedLength?"}
Enough --> |No| ReturnWait["Return (wait more bytes)"]
Enough --> |Yes| EndByte["Validate buf[end] == 0x7E"]
EndByte --> |No| DropOne
EndByte --> |Yes| CRC["Calculate checksum over [1..crcPos)"]
CRC --> Match{"calculated == received?"}
Match --> |No| DropOne
Match --> |Yes| Dispatch["processFrame(frame, expectedLength)"]
Dispatch --> Remove["removeBufferBytes(expectedLength)"]
Remove --> Loop
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)

### Single Inventory Command (0x22) Implementation
- The application periodically sends a single inventory request using a predefined byte array targeting command 0x22.
- The request is written to the RFID serial port and flushed.

```mermaid
sequenceDiagram
participant L as "loop()"
participant Q as "requestRFIDScan()"
participant U as "RFID Serial"
L->>Q : every SCAN_INTERVAL
Q->>U : write SINGLE_INVENTORY[]
Q->>U : flush()
Note over U : Reader responds with inventory frames
```

**Diagram sources**
- [main.cpp:42-46](file://src/main.cpp#L42-L46)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:42-46](file://src/main.cpp#L42-L46)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

### Response Processing for Tag Detection Results
When the reader returns an inventory result:
- Type 0x02 and Command 0x22 indicate a single inventory result.
- Payload structure:
  - RSSI: 1 byte
  - PC: 2 bytes
  - EPC: variable length (must be even number of bytes)
  - Tag CRC: 2 bytes (not parsed further)
- Validation ensures minimum payload size and valid EPC length.

```mermaid
flowchart TD
In(["processFrame(type=0x02, cmd=0x22)"]) --> MinLen{"parameterLength >= 6?"}
MinLen --> |No| ErrShort["Log 'payload too short'"]
MinLen --> |Yes| CalcEPC["epcLength = parameterLength - 5"]
CalcEPC --> ValidEPC{"epcLength > 0 && <= 250 && even?"}
ValidEPC --> |No| ErrEPC["Log 'invalid EPC length'"]
ValidEPC --> |Yes| Extract["RSSI = parameter[0]<br/>PC = parameter[1..2]<br/>EPC = parameter[3..end]"]
Extract --> Update["Update lastEPC/RSSI/PC, increment counter"]
Update --> Send["sendRFIDToServer(epc,rssi,pc,raw)"]
```

**Diagram sources**
- [main.cpp:434-526](file://src/main.cpp#L434-L526)

**Section sources**
- [main.cpp:434-526](file://src/main.cpp#L434-L526)

### RSSI Signal Strength Extraction
- RSSI is a single byte located at the first position of the inventory payload.
- Converted to hex string for logging and transmission.

**Section sources**
- [main.cpp:470-475](file://src/main.cpp#L470-L475)

### PC (Protocol Control) Field Parsing
- PC occupies the next two bytes after RSSI.
- Extracted and converted to hex string.

**Section sources**
- [main.cpp:477-480](file://src/main.cpp#L477-L480)

### EPC (Electronic Product Code) Data Extraction
- EPC starts immediately after PC and extends to the end of the payload minus the tag CRC.
- Length must be even and within allowed bounds.
- Extracted as a hex string.

**Section sources**
- [main.cpp:452-485](file://src/main.cpp#L452-L485)

### Duplicate EPC Filtering Algorithm
- The current implementation does not implement TTL-based deduplication or a circular buffer for EPCs.
- It maintains only the last EPC, RSSI, and PC values and a global counter.
- To add duplicate filtering, you would need to introduce a time-windowed set or circular buffer keyed by EPC with timestamps.

Note: No changes are made here; this section documents the absence of the requested feature in the current codebase.

**Section sources**
- [main.cpp:79-81](file://src/main.cpp#L79-L81)
- [main.cpp:494-498](file://src/main.cpp#L494-L498)

### Error Handling Mechanisms
- Malformed frames:
  - Too short frames are rejected early.
  - Invalid header or end byte triggers buffer discard and continues scanning.
  - Mismatched checksum logs both calculated and received values and discards one byte to resynchronize.
- Timeout conditions:
  - No explicit reader timeout is implemented; the parser waits for enough bytes before processing.
  - Buffer overflow resets the buffer when it reaches BUFFER_SIZE.
- Reader communication failures:
  - If WiFi is offline, sending to server is skipped and status updated accordingly.
  - HTTP errors update lastHTTPCode and serverStatus.

```mermaid
flowchart TD
A["Incoming byte"] --> B["Append to frameBuffer"]
B --> C{"Header == 0xBB?"}
C --> |No| D["Drop 1 byte"]
C --> |Yes| E["Compute expectedLength"]
E --> F{"expectedLength <= BUFFER_SIZE?"}
F --> |No| D
F --> |Yes| G{"bufferLength >= expectedLength?"}
G --> |No| H["Wait for more bytes"]
G --> |Yes| I["Validate end byte 0x7E"]
I --> |No| D
I --> |Yes| J["Verify checksum"]
J --> |No| D
J --> |Yes| K["processFrame()"]
K --> L["Remove processed bytes"]
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

**Section sources**
- [main.cpp:372-380](file://src/main.cpp#L372-L380)
- [main.cpp:603-612](file://src/main.cpp#L603-L612)
- [main.cpp:628-662](file://src/main.cpp#L628-L662)
- [main.cpp:691-698](file://src/main.cpp#L691-L698)
- [main.cpp:281-288](file://src/main.cpp#L281-L288)
- [main.cpp:321-350](file://src/main.cpp#L321-L350)

### Concrete Examples of Frame Structures and Parsing Logic
- Single inventory request frame (command 0x22):
  - Bytes: 0xBB, 0x00, 0x22, 0x00, 0x00, 0x22, 0x7E
  - Sent via requestRFIDScan().
- Inventory response frame (type 0x02, command 0x22):
  - Bytes: 0xBB, 0x02, 0x22, <paramLen high>, <paramLen low>, RSSI, PC[2], EPC[n], TagCRC[2], 0x7E
  - Parsed by processFrame() and fields extracted as described above.

These examples correspond directly to the constants and parsing logic in the code.

**Section sources**
- [main.cpp:42-46](file://src/main.cpp#L42-L46)
- [main.cpp:434-526](file://src/main.cpp#L434-L526)

## Dependency Analysis
The RFID module depends on:
- HardwareSerial for UART communication with the reader.
- WiFi and HTTPClient for network operations.
- LiquidCrystal_I2C for local display.
- Timers based on millis() for periodic actions.

```mermaid
graph LR
RFID["RFID Serial (HardwareSerial)"] --> Parser["parseRFIDBuffer()"]
Parser --> Processor["processFrame()"]
Processor --> Server["sendRFIDToServer()"]
Server --> Net["WiFi + HTTPClient"]
Processor --> LCD["updateLCD()"]
```

**Diagram sources**
- [main.cpp:37-46](file://src/main.cpp#L37-L46)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Performance Considerations
- Buffer management:
  - Fixed-size buffer (BUFFER_SIZE = 300) prevents unbounded growth; overflow resets the buffer.
  - memmove is used to shift buffer contents when discarding bytes.
- Parsing efficiency:
  - Early rejection of invalid headers and end bytes minimizes unnecessary work.
  - Checksum verification occurs only after full frame availability.
- Networking:
  - HTTP POST includes a 3-second timeout; ensure server responsiveness to avoid blocking.
- Timing:
  - SCAN_INTERVAL controls how often inventory requests are sent; adjust based on environment density.
  - Heartbeat interval and WiFi check interval throttle background tasks.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- No tags detected:
  - Verify reader readiness and that requestRFIDScan() is called periodically.
  - Check for “no tag detected” messages in the frame processor path.
- CRC errors:
  - Logs show both calculated and received checksums; inspect raw frames for corruption.
- Buffer reset warnings:
  - Indicates incoming stream exceeded BUFFER_SIZE; consider increasing buffer size or investigating reader behavior.
- WiFi offline:
  - sendRFIDToServer() skips transmission and updates serverStatus; ensure connectWiFi() succeeds and checkWiFi() reconnects.
- HTTP errors:
  - lastHTTPCode and serverStatus reflect outcomes; use errorToString() output for diagnostics.

**Section sources**
- [main.cpp:404-428](file://src/main.cpp#L404-L428)
- [main.cpp:651-662](file://src/main.cpp#L651-L662)
- [main.cpp:691-698](file://src/main.cpp#L691-L698)
- [main.cpp:281-288](file://src/main.cpp#L281-L288)
- [main.cpp:321-350](file://src/main.cpp#L321-L350)

## Conclusion
The RFID processing module implements robust frame parsing for the EL-UHF-RMT01 reader, including header detection, parameter length handling, end-byte validation, and checksum verification. It correctly handles single inventory responses, extracting RSSI, PC, and EPC fields, and forwards relevant data to a remote server. While duplicate EPC filtering with TTL and a circular buffer is not currently implemented, the existing architecture can be extended to support such features. Error handling addresses malformed frames, buffer overflow, and connectivity issues, providing clear diagnostic outputs for troubleshooting.

[No sources needed since this section summarizes without analyzing specific files]