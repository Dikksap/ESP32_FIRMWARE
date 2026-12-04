# Frame Parsing and Protocol Handling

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
This document explains the RFID frame parsing implementation for the EL-UHF-RMT01 protocol used by the ESP32 application. It covers the frame structure (header, type, command, parameter length, CRC, end marker), the continuous stream parser parseRFIDBuffer(), and the frame processor processFrame(). It also includes error handling strategies, timeout considerations, and examples of valid and invalid frames with hex dumps.

## Project Structure
The RFID parsing logic is implemented in a single source file that contains:
- UART read loop to accumulate bytes into a buffer
- Stream parser to detect frame boundaries and validate frames
- Frame processor to extract fields and handle inventory results
- Helper utilities for checksum calculation and hex conversion

```mermaid
graph TB
A["readRFID()<br/>Accumulate bytes"] --> B["parseRFIDBuffer()<br/>Find header, compute length,<br/>validate end byte & CRC"]
B --> C["processFrame()<br/>Validate payload,<br/>extract RSSI/PC/EPC"]
C --> D["sendRFIDToServer()<br/>HTTP POST JSON"]
```

**Diagram sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Core Components
- Frame constants and buffers
  - Header marker: 0xBB
  - End marker: 0x7E
  - Parameter length field at offset 3–4 (big-endian)
  - Fixed overhead: 7 bytes (header + type + command + PLH + PLL + CRC + end)
  - Buffer size: 300 bytes
- Parser state
  - Circular-free ring buffer using memmove to discard processed bytes
  - Timeout-like behavior via lastDebug timestamp for serial output formatting
- Frame processor
  - Validates minimum frame size
  - Extracts type/command and parameter length
  - Handles “no tag” responses and inventory results
  - Extracts RSSI (1 byte), PC (2 bytes), EPC (variable length)
  - Computes and validates CRC over bytes from offset 1 up to CRC position

Key responsibilities:
- parseRFIDBuffer(): boundary detection, partial frame assembly, validation
- processFrame(): semantic validation and field extraction
- calculateFrameCRC(): checksum computation
- bytesToHex(): debug logging helper

**Section sources**
- [main.cpp:57-64](file://src/main.cpp#L57-L64)
- [main.cpp:93-111](file://src/main.cpp#L93-L111)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

## Architecture Overview
The data flow from serial input to server reporting is as follows:

```mermaid
sequenceDiagram
participant UART as "HardwareSerial RFID"
participant Read as "readRFID()"
participant Parse as "parseRFIDBuffer()"
participant Proc as "processFrame()"
participant Server as "sendRFIDToServer()"
UART->>Read : incoming bytes
Read->>Read : append to frameBuffer
Read->>Parse : parseRFIDBuffer()
Parse->>Parse : find 0xBB, compute expectedLength
Parse->>Parse : wait until full frame available
Parse->>Parse : check end byte 0x7E
Parse->>Parse : verify CRC
Parse->>Proc : processFrame(frame, expectedLength)
Proc-->>Parse : extracted fields or error
Parse->>Parse : removeBufferBytes(expectedLength)
Proc->>Server : sendRFIDToServer(epc,rssi,pc,raw)
```

**Diagram sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Detailed Component Analysis

### EL-UHF-RMT01 Frame Structure
- Header: 0xBB at offset 0
- Type: 1 byte at offset 1
- Command: 1 byte at offset 2
- Parameter Length: 2 bytes big-endian at offsets 3–4
- Parameters: variable starting at offset 5
- CRC: 1 byte at offset (expectedLength - 2)
- End Marker: 0x7E at offset (expectedLength - 1)
- Expected total length: 7 + parameterLength

Notes:
- The parser computes expectedLength = 7 + parameterLength.
- CRC is computed over bytes from offset 1 to (expectedLength - 2).
- Inventory result frames use type 0x02 and command 0x22.

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

### parseRFIDBuffer(): Continuous Stream Parsing
Responsibilities:
- Scan for header 0xBB; skip non-matching bytes one at a time
- Compute expectedLength from parameter length field
- Reject frames exceeding BUFFER_SIZE
- Wait until enough bytes are present to form a complete frame
- Validate end marker 0x7E
- Validate CRC against calculated value
- Call processFrame() on success and remove consumed bytes

Partial frame handling:
- If bufferLength < expectedLength, return early and wait for more bytes
- On mismatched end byte or CRC, drop only the first byte and continue scanning

Boundary detection:
- Discards leading garbage by advancing one byte when header does not match
- After successful processing, removes exactly expectedLength bytes

```mermaid
flowchart TD
Start(["Start parseRFIDBuffer"]) --> CheckHeader{"frameBuffer[0] == 0xBB?"}
CheckHeader --> |No| SkipOne["removeBufferBytes(1)"]
SkipOne --> LoopCheck{"bufferLength >= 5?"}
CheckHeader --> |Yes| CalcLen["Compute expectedLength = 7 + PL"]
CalcLen --> SizeOK{"expectedLength <= BUFFER_SIZE?"}
SizeOK --> |No| DropOne["removeBufferBytes(1)"]
DropOne --> LoopCheck
SizeOK --> |Yes| Enough{"bufferLength >= expectedLength?"}
Enough --> |No| ReturnWait["return (wait for more bytes)"]
Enough --> |Yes| EndByte{"frame[end] == 0x7E?"}
EndByte --> |No| DropOne
EndByte --> |Yes| CRC{"CRC matches?"}
CRC --> |No| DropOne
CRC --> |Yes| Process["processFrame(frame, expectedLength)"]
Process --> Remove["removeBufferBytes(expectedLength)"]
Remove --> LoopCheck
LoopCheck --> |Yes| Start
LoopCheck --> |No| End(["Exit"])
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

### processFrame(): Validation and Field Extraction
Responsibilities:
- Enforce minimum frame size (>= 7)
- Read type and command
- Compute parameter length and pointer to parameters
- Handle “no tag” response (type 0x01, command 0xFF)
- For inventory results (type 0x02, command 0x22):
  - Validate parameterLength >= 6
  - Derive epcLength = parameterLength - 5
  - Validate epcLength > 0, <= 250, and even
  - Extract RSSI (1 byte), PC (2 bytes), EPC (epcLength bytes)
  - Update global counters and strings
  - Send data to server

Error handling:
- Too short frames
- Invalid payload length for inventory
- Invalid EPC length (zero, too large, odd)
- Non-inventory frames are logged but ignored

```mermaid
flowchart TD
S(["processFrame(frame, frameSize)"]) --> MinSize{"frameSize >= 7?"}
MinSize --> |No| ErrShort["Log 'too short' and return"]
MinSize --> |Yes| Fields["Read type, command, PL"]
Fields --> NoTag{"type==0x01 && cmd==0xFF?"}
NoTag --> |Yes| NoTagBody["Handle no-tag / reader error"]
NoTag --> |No| Inv{"type==0x02 && cmd==0x22?"}
Inv --> |Yes| InvValid{"parameterLength >= 6?"}
InvValid --> |No| ErrPayload["Log 'payload too short' and return"]
InvValid --> |Yes| EpcLen["epcLength = parameterLength - 5"]
EpcLen --> EpcCheck{"0 < epcLength <= 250 && even?"}
EpcCheck --> |No| ErrEpc["Log 'invalid EPC length' and return"]
EpcCheck --> |Yes| Extract["Extract RSSI(1), PC(2), EPC(epcLength)"]
Extract --> Update["Update counters/strings"]
Update --> Send["sendRFIDToServer(...)"]
Inv --> |No| Other["Log 'valid but not inventory'"]
NoTagBody --> Done(["Done"])
ErrShort --> Done
ErrPayload --> Done
ErrEpc --> Done
Send --> Done
Other --> Done
```

**Diagram sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

### Example Frames (Hex Dumps)
Note: These examples illustrate the documented structure and validation rules. They are derived from the protocol description and parser logic.

- Valid inventory result frame (example)
  - Header: BB
  - Type: 02
  - Command: 22
  - Parameter Length: 00 0A (10 bytes)
  - Parameters:
    - RSSI: XX
    - PC: YY ZZ
    - EPC: AA BB CC DD EE FF GG HH II JJ (10 bytes, even length)
  - CRC: CC
  - End: 7E
  - Total length: 7 + 10 = 17 bytes
  - CRC is computed over bytes from offset 1 to offset 14 (inclusive)

- Invalid frames
  - Missing end marker: ends with any byte other than 0x7E
  - CRC mismatch: computed CRC differs from received CRC
  - EPC length odd: epcLength % 2 != 0
  - EPC length zero: epcLength == 0
  - EPC length too large: epcLength > 250
  - Payload too short: parameterLength < 6 for inventory frames

These examples align with the checks performed in the parser and frame processor.

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

## Dependency Analysis
Internal dependencies:
- readRFID() depends on HardwareSerial RFID and writes to frameBuffer
- parseRFIDBuffer() depends on frameBuffer, BUFFER_SIZE, calculateFrameCRC(), and processFrame()
- processFrame() depends on bytesToHex() and sendRFIDToServer()
- sendRFIDToServer() depends on WiFi connectivity and HTTPClient

External dependencies:
- Arduino core (HardwareSerial, String, millis)
- WiFi and HTTPClient for server communication

Coupling:
- Low coupling between parsing and networking; parsed fields are passed explicitly
- Shared globals (lastEPC, lastRSSI, lastPC, counter) are updated by processFrame()

Potential issues:
- Global mutable state can complicate testing
- Buffer overflow protection exists via BUFFER_SIZE check

```mermaid
graph LR
RFID_UART["HardwareSerial RFID"] --> readRFID
readRFID --> parseRFIDBuffer
parseRFIDBuffer --> processFrame
processFrame --> sendRFIDToServer
parseRFIDBuffer --> calculateFrameCRC
processFrame --> bytesToHex
```

**Diagram sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:93-111](file://src/main.cpp#L93-L111)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:93-111](file://src/main.cpp#L93-L111)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Performance Considerations
- Buffer management uses memmove to shift data; frequent small shifts are acceptable given typical frame sizes and BUFFER_SIZE.
- Early returns when insufficient bytes reduce unnecessary work.
- CRC computation is linear in frame size; frames are small, so cost is minimal.
- Network I/O is throttled by heartbeat intervals and scan intervals; avoid sending per-frame if needed by batching.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common symptoms and causes:
- “Frame terlalu pendek”: frameSize < 7; indicates truncated or malformed frame
- “Payload inventory terlalu pendek”: parameterLength < 6 for inventory frames
- “Panjang EPC tidak valid”: epcLength out of range or odd
- “End byte salah”: last byte not 0x7E
- “CRC salah”: checksum mismatch; possible corruption or misalignment
- “Buffer reset”: buffer overflow due to missing valid frames; parser resets to recover

Mitigations:
- Ensure correct baud rate and wiring for RFID UART
- Verify device firmware sends frames with proper header, length, CRC, and end marker
- Inspect raw hex logs to confirm alignment and lengths
- Add timeouts around network operations if server is unreachable

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

## Conclusion
The implementation provides robust parsing of the EL-UHF-RMT01 protocol over a continuous serial stream. It detects frame boundaries, validates structure and integrity, extracts key fields, and forwards results to a remote server. Error handling covers malformed frames, invalid payloads, and checksum failures. With clear separation between parsing and processing, the code remains maintainable and testable.

[No sources needed since this section summarizes without analyzing specific files]