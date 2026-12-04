# Inventory Command Processing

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
This document explains the inventory command (0x22) processing pipeline for RFID tag detection on an ESP32 device communicating with an EL-UHF-RMT01 RFID reader over UART. It covers:
- The SINGLE_INVENTORY command structure and how it is sent via requestRFIDScan()
- Frame parsing, validation, and response handling for type 0x02, command 0x22 frames
- Extraction of RSSI, PC, and EPC fields with length validation
- Data flow from frame reception through validation to server transmission
- Error handling for short payloads, invalid EPC lengths, and reader communication issues
- Examples of expected inventory responses and data extraction patterns

## Project Structure
The project is a single-file Arduino sketch targeting ESP32 using PlatformIO. All RFID logic, UART I/O, frame parsing, and HTTP client usage are implemented in one main file.

```mermaid
graph TB
A["ESP32 Sketch<br/>src/main.cpp"] --> B["UART2 (RFID RX/TX)"]
A --> C["WiFi + HTTPClient"]
A --> D["LCD I2C Display"]
B --> E["EL-UHF-RMT01 Reader"]
C --> F["Server API<br/>http://192.168.1.207:3000/api/esp32"]
```

**Diagram sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Core Components
- SINGLE_INVENTORY command: A fixed byte sequence that triggers a single-tag inventory scan on the reader.
- requestRFIDScan(): Sends the SINGLE_INVENTORY command over UART and flushes the buffer.
- readRFID(): Reads incoming bytes from UART into a circular buffer and triggers parsing.
- parseRFIDBuffer(): Synchronizes on frame header 0xBB, validates end marker 0x7E and checksum, then dispatches to processFrame().
- processFrame(): Validates minimum size, extracts type/command, handles no-tag/error frames, and parses type 0x02, command 0x22 inventory results (RSSI, PC, EPC).
- sendRFIDToServer(): Builds JSON payload and POSTs to the remote server; updates status and logs errors.

Key constants and buffers:
- BUFFER_SIZE = 300
- SCAN_INTERVAL = 700 ms
- HEARTBEAT_INTERVAL = 5000 ms
- WIFI_CHECK_INTERVAL = 5000 ms

**Section sources**
- [main.cpp:42-46](file://src/main.cpp#L42-L46)
- [main.cpp:52-63](file://src/main.cpp#L52-L63)
- [main.cpp:678-727](file://src/main.cpp#L678-L727)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Architecture Overview
The system runs a continuous loop that reads RFID frames, parses them, and sends valid inventory results to a server. Timing controls trigger periodic scans and heartbeats.

```mermaid
sequenceDiagram
participant Loop as "loop()"
participant UART as "readRFID()"
participant Parser as "parseRFIDBuffer()"
participant Proc as "processFrame()"
participant Server as "sendRFIDToServer()"
participant Reader as "EL-UHF-RMT01"
Loop->>UART : Read available bytes
UART->>Parser : Append to buffer
Parser->>Parser : Sync on 0xBB, validate 0x7E and CRC
Parser->>Proc : Valid frame -> processFrame(frame)
Proc->>Proc : Validate type=0x02, cmd=0x22
Proc->>Proc : Extract RSSI(1), PC(2), EPC(n)
Proc->>Server : POST JSON {device,status,counter,rfid,rssi,pc,raw}
Note over Reader,Parser : requestRFIDScan() periodically sends 0x22 inventory
```

**Diagram sources**
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Detailed Component Analysis

### SINGLE_INVENTORY Command Structure
The SINGLE_INVENTORY command is a fixed-length frame used to request a single-tag inventory from the reader.

- Header: 0xBB
- Type: 0x00
- Command: 0x22
- Parameter Length: 0x00 0x00
- Payload: none
- Checksum: computed sum of bytes from index 1 to end-2
- End marker: 0x7E

The command is defined as a constant array and transmitted via requestRFIDScan(), which writes the bytes to the UART and flushes the buffer.

**Section sources**
- [main.cpp:42-46](file://src/main.cpp#L42-L46)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)

### Requesting Scans: requestRFIDScan()
- Writes the SINGLE_INVENTORY array to the RFID UART port
- Flushes the UART to ensure the command is sent immediately
- Logs a message indicating the 0x22 inventory was sent

Scans are triggered every SCAN_INTERVAL milliseconds by the main loop.

**Section sources**
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:880-888](file://src/main.cpp#L880-L888)

### Frame Reception and Parsing: readRFID() and parseRFIDBuffer()
- readRFID():
  - Reads bytes from UART into a global buffer
  - Resets buffer if full
  - Calls parseRFIDBuffer() after each byte
- parseRFIDBuffer():
  - Looks for header 0xBB
  - Computes expectedLength = 7 + parameterLength
  - Ensures expectedLength <= BUFFER_SIZE
  - Waits until full frame is available
  - Validates end marker 0x7E
  - Validates checksum using calculateFrameCRC()
  - Dispatches to processFrame() when valid
  - Removes processed bytes from the buffer

```mermaid
flowchart TD
Start(["Start parseRFIDBuffer"]) --> CheckHeader{"frameBuffer[0] == 0xBB?"}
CheckHeader --> |No| ShiftOne["removeBufferBytes(1)"]
ShiftOne --> Continue["Continue loop"]
CheckHeader --> |Yes| CalcLen["expectedLength = 7 + parameterLength"]
CalcLen --> SizeOK{"expectedLength <= BUFFER_SIZE?"}
SizeOK --> |No| LogLong["Log 'Frame too long'"] --> ShiftOne
SizeOK --> |Yes| WaitFull{"bufferLength >= expectedLength?"}
WaitFull --> |No| ReturnWait["Return and wait for more bytes"]
WaitFull --> |Yes| CheckEnd{"frameBuffer[end] == 0x7E?"}
CheckEnd --> |No| LogEnd["Log 'End byte wrong'"] --> ShiftOne
CheckEnd --> |Yes| CheckCRC{"calculatedCRC == receivedCRC?"}
CheckCRC --> |No| LogCRC["Log 'CRC mismatch'"] --> ShiftOne
CheckCRC --> |Yes| Process["processFrame(frame, expectedLength)"]
Process --> Remove["removeBufferBytes(expectedLength)"]
Remove --> Continue
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

**Section sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

### Response Parsing for Type 0x02, Command 0x22
When a frame has type 0x02 and command 0x22, the parser treats it as an inventory result:

- Minimum payload check: parameterLength must be at least 6
- EPC length calculation: epcLength = parameterLength - 5
- EPC length validation:
  - Must be non-zero
  - Must not exceed 250
  - Must be even (byte-aligned)
- Field extraction:
  - RSSI: 1 byte at parameter[0]
  - PC: 2 bytes at parameter[1..2]
  - EPC: epcLength bytes starting at parameter[3]
- Updates lastEPC, lastRSSI, lastPC, increments counter
- Serial logging of extracted values and EPC length
- Transmits to server via sendRFIDToServer()

```mermaid
flowchart TD
Entry(["processFrame(type=0x02, cmd=0x22)"]) --> MinCheck{"parameterLength >= 6?"}
MinCheck --> |No| ErrShort["Log 'Payload too short'"] --> Exit
MinCheck --> |Yes| CalcEPC["epcLength = parameterLength - 5"]
CalcEPC --> Validate{"epcLength > 0 AND <= 250 AND even?"}
Validate --> |No| ErrEPC["Log 'Invalid EPC length'"] --> Exit
Validate --> |Yes| Extract["Extract RSSI(1), PC(2), EPC(epcLength)"]
Extract --> Update["Update lastEPC/RSSI/PC, counter++"]
Update --> Log["Serial log: TAG DETECTED, RSSI, PC, EPC"]
Log --> Send["sendRFIDToServer(epc, rssi, pc, raw)"]
Send --> Exit(["Exit"])
```

**Diagram sources**
- [main.cpp:434-526](file://src/main.cpp#L434-L526)

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

### Data Flow to Server: sendRFIDToServer()
- Checks WiFi connection; sets serverStatus to "WIFI OFFLINE" and returns if disconnected
- Builds JSON payload including device name, status, counter, rfid (EPC), rssi, pc, and raw frame
- Sets Content-Type to application/json and timeout to 3000 ms
- Performs HTTP POST to SERVER_URL
- On success:
  - Records lastHTTPCode
  - Prints response body
  - Sets serverStatus to "SEND SUCCESS" if status code is 2xx
  - Otherwise sets serverStatus to "HTTP ERROR"
- On failure:
  - Sets lastHTTPCode to 0
  - Sets serverStatus to "SERVER ERROR"
  - Logs error string

```mermaid
sequenceDiagram
participant Proc as "processFrame()"
participant HTTP as "sendRFIDToServer()"
participant NET as "WiFi/HTTPClient"
participant API as "Server API"
Proc->>HTTP : POST {device,status,counter,rfid,rssi,pc,raw}
HTTP->>NET : begin(SERVER_URL), addHeader, setTimeout
NET-->>HTTP : Connection established?
alt Connected
HTTP->>API : POST JSON
API-->>HTTP : HTTP status + body
HTTP->>HTTP : Update lastHTTPCode, serverStatus
else Not connected
HTTP->>HTTP : Set serverStatus="WIFI OFFLINE"
end
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### Error Handling Summary
- Short frame: processFrame() rejects frames smaller than 7 bytes
- Short inventory payload: processFrame() rejects when parameterLength < 6
- Invalid EPC length: processFrame() rejects when epcLength is zero, greater than 250, or odd
- Buffer overflow: parseRFIDBuffer() resets buffer if full
- Too-long frame: parseRFIDBuffer() logs and shifts past header
- Wrong end marker: parseRFIDBuffer() logs and shifts past header
- CRC mismatch: parseRFIDBuffer() logs and shifts past header
- No tag / reader error: type 0x01, command 0xFF handled; distinguishes “no tag” vs other errors
- WiFi/server errors: sendRFIDToServer() sets appropriate statuses and logs errors

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### Examples of Inventory Responses and Data Extraction Patterns
- Expected inventory frame layout for type 0x02, command 0x22:
  - Header: 0xBB
  - Type: 0x02
  - Command: 0x22
  - Parameter Length: N (big-endian)
  - Parameters:
    - RSSI: 1 byte
    - PC: 2 bytes
    - EPC: N - 5 bytes (must be even)
  - Checksum: sum of bytes from index 1 to end-2
  - End marker: 0x7E
- Example pattern (illustrative):
  - If parameterLength = 13, then epcLength = 13 - 5 = 8 bytes (valid)
  - RSSI at parameter[0], PC at parameter[1..2], EPC at parameter[3..10]
- Validation rules applied:
  - parameterLength >= 6
  - epcLength > 0, <= 250, and even
- After extraction:
  - lastEPC, lastRSSI, lastPC updated
  - counter incremented
  - JSON posted to server with fields: device, status, counter, rfid (EPC), rssi, pc, raw

Note: These examples describe the structure and validation steps; actual byte sequences depend on the reader’s output.

**Section sources**
- [main.cpp:434-526](file://src/main.cpp#L434-L526)

## Dependency Analysis
- Hardware dependencies:
  - UART2 pins for RFID RX/TX
  - LCD I2C pins
- Library dependencies:
  - Arduino core, WiFi, HTTPClient, Wire, LiquidCrystal_I2C
- Internal dependencies:
  - requestRFIDScan() depends on SINGLE_INVENTORY array
  - readRFID() feeds parseRFIDBuffer()
  - parseRFIDBuffer() calls calculateFrameCRC() and processFrame()
  - processFrame() calls sendRFIDToServer()

```mermaid
graph LR
SI["SINGLE_INVENTORY[]"] --> RS["requestRFIDScan()"]
RS --> UART["RFID.write()"]
UART --> RB["readRFID()"]
RB --> PB["parseRFIDBuffer()"]
PB --> CF["calculateFrameCRC()"]
PB --> PF["processFrame()"]
PF --> SR["sendRFIDToServer()"]
SR --> HTTP["HTTPClient.POST()"]
```

**Diagram sources**
- [main.cpp:42-46](file://src/main.cpp#L42-L46)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Performance Considerations
- Scan interval: 700 ms balances throughput and power use
- Heartbeat interval: 5000 ms reduces network overhead
- Buffer size: 300 bytes accommodates typical frames; larger frames will be rejected
- HTTP timeout: 3000 ms prevents blocking on slow servers
- Avoid excessive serial printing in production paths to reduce CPU load

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and where they are handled:
- No frames detected:
  - Ensure requestRFIDScan() is called periodically (SCAN_INTERVAL)
  - Verify UART wiring and baud rate (115200)
- Frames rejected:
  - Check for correct header 0xBB and end marker 0x7E
  - Validate checksum mismatches logged by parseRFIDBuffer()
  - Confirm parameterLength >= 6 for inventory frames
- Invalid EPC:
  - Ensure epcLength > 0, <= 250, and even
- Reader reports no tags:
  - Type 0x01, command 0xFF with parameter[0] == 0x15 indicates no tag
- Server connectivity:
  - sendRFIDToServer() sets serverStatus to "WIFI OFFLINE", "SERVER ERROR", or "HTTP ERROR"
  - Check lastHTTPCode and serial logs for details

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Conclusion
The inventory command (0x22) pipeline reliably detects RFID tags by sending a single-inventory request, parsing validated frames, extracting RSSI/PC/EPC fields with strict length checks, and transmitting structured data to a server. Robust error handling ensures resilience against malformed frames, short payloads, invalid EPC lengths, and connectivity issues. The design keeps timing simple and predictable while providing clear diagnostics for troubleshooting.

[No sources needed since this section summarizes without analyzing specific files]