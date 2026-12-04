# CRC Validation and Error Checking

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
This document explains the CRC validation mechanism used for RFID frame integrity checking in the ESP32-based RFID monitoring system. It focuses on:
- The checksum calculation function that computes a simple additive checksum over frame data from position 1 to the CRC position.
- The parsing and validation flow that compares the calculated checksum with the received value.
- Error handling for checksum mismatches, detection of corrupted frames, and recovery strategies.
- Practical examples of valid and corrupted frames and how their checksums are computed.
- Common communication errors and troubleshooting approaches for serial communication issues.

## Project Structure
The project is an Arduino/ESP32 application that reads RFID frames via UART, validates them using a checksum, parses inventory results, and optionally sends data to a server. The core logic for CRC validation and frame parsing resides in the main sketch file.

```mermaid
graph TB
A["UART Reader<br/>readRFID()"] --> B["Buffer Manager<br/>frameBuffer[] + bufferLength"]
B --> C["Frame Parser<br/>parseRFIDBuffer()"]
C --> D["Checksum Calculator<br/>calculateFrameCRC()"]
C --> E["Frame Processor<br/>processFrame()"]
E --> F["Server Sender<br/>sendRFIDToServer()"]
```

**Diagram sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:60-63](file://src/main.cpp#L60-L63)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Core Components
- Checksum calculator: Computes an additive checksum over a range of bytes.
- Frame parser: Validates header, length, end byte, and checksum; extracts fields; handles errors and recovers by advancing the buffer.
- Frame processor: Interprets parsed frames (e.g., inventory responses), updates counters, and forwards data to the server.
- Buffer management: Accumulates incoming bytes and supports removal of consumed or invalid bytes.

Key responsibilities:
- calculateFrameCRC(): Sum bytes from start index up to but not including end index, then mask to 8 bits.
- parseRFIDBuffer(): Locate frame boundaries, validate structure, compute and compare checksum, and route valid frames to processing.
- processFrame(): Interpret type/command, extract RSSI/PC/EPC, update state, and send to server.

**Section sources**
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)

## Architecture Overview
The data path for RFID frames flows through UART into a circular-like buffer, where each complete frame is validated before being processed.

```mermaid
sequenceDiagram
participant UART as "RFID UART"
participant Reader as "readRFID()"
participant Parser as "parseRFIDBuffer()"
participant CRC as "calculateFrameCRC()"
participant Proc as "processFrame()"
participant Server as "sendRFIDToServer()"
UART->>Reader : Bytes arrive
Reader->>Parser : Append to frameBuffer[]
Parser->>Parser : Validate header, length, end byte
Parser->>CRC : Compute checksum over [start..crcPos)
CRC-->>Parser : Calculated checksum
Parser->>Parser : Compare with received checksum
alt Valid
Parser->>Proc : Process frame
Proc->>Server : Send EPC/RSSI/PC/raw
else Invalid
Parser->>Parser : removeBufferBytes(1) and continue
end
```

**Diagram sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Detailed Component Analysis

### Checksum Calculation: calculateFrameCRC()
- Purpose: Compute an additive checksum over a specified range of bytes.
- Input parameters:
  - data: Pointer to the frame buffer.
  - start: Start index (inclusive).
  - end: End index (exclusive).
- Algorithm:
  - Initialize accumulator to zero.
  - Iterate from start to end-1, adding each byte to the accumulator.
  - Return the low 8 bits of the accumulator.
- Complexity: O(n) time, O(1) extra space.

```mermaid
flowchart TD
Start(["Function Entry"]) --> Init["Initialize total = 0"]
Init --> Loop{"For i from start to end-1"}
Loop --> |Yes| Add["total += data[i]"]
Add --> Loop
Loop --> |No| Mask["Return (uint8_t)(total & 0xFF)"]
Mask --> End(["Function Exit"])
```

**Diagram sources**
- [main.cpp:117-130](file://src/main.cpp#L117-L130)

**Section sources**
- [main.cpp:117-130](file://src/main.cpp#L117-L130)

### Frame Parsing and Validation: parseRFIDBuffer()
- Responsibilities:
  - Ensure at least 5 bytes are available.
  - Find the frame header (0xBB).
  - Read parameter length and compute expected frame length.
  - Wait until full frame is present.
  - Validate end byte (0x7E).
  - Compute checksum over bytes from index 1 to crcPosition (exclusive).
  - Compare calculated checksum with received checksum at crcPosition.
  - On mismatch, log error and advance buffer by one byte to recover.
  - On success, call processFrame() and remove the entire frame from the buffer.

```mermaid
flowchart TD
S(["Start parseRFIDBuffer()"]) --> CheckLen{"bufferLength >= 5?"}
CheckLen --> |No| Exit(["Exit"])
CheckLen --> |Yes| Header{"frameBuffer[0] == 0xBB?"}
Header --> |No| Skip1["removeBufferBytes(1)"] --> Continue["Continue loop"]
Header --> |Yes| LenCalc["parameterLength = (buf[3]<<8)|buf[4]<br/>expectedLength = 7 + parameterLength"]
LenCalc --> TooLong{"expectedLength > BUFFER_SIZE?"}
TooLong --> |Yes| LogTooLong["Log 'Frame too long'"] --> Skip1
TooLong --> |No| Enough{"bufferLength < expectedLength?"}
Enough --> |Yes| Wait["Return (wait for more bytes)"]
Enough --> |No| EndByte{"frameBuffer[end] == 0x7E?"}
EndByte --> |No| LogEnd["Log 'End byte wrong'"] --> Skip1
EndByte --> |Yes| CalcCRC["calculatedCRC = calculateFrameCRC(buf, 1, crcPos)"]
CalcCRC --> ReceivedCRC["receivedCRC = buf[crcPos]"]
ReceivedCRC --> Match{"calculatedCRC == receivedCRC?"}
Match --> |No| LogCRC["Log 'CRC mismatch'"] --> Skip1
Match --> |Yes| Process["processFrame(buf, expectedLength)"]
Process --> Remove["removeBufferBytes(expectedLength)"]
Remove --> Continue
Continue --> CheckLen
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

### Frame Processing: processFrame()
- Responsibilities:
  - Validate minimum frame size.
  - Extract type, command, and parameter length.
  - Handle “no tag” responses and other ACK frames.
  - For inventory results (type 0x02, command 0x22):
    - Validate payload length and EPC length constraints.
    - Extract RSSI (1 byte), PC (2 bytes), and EPC (variable).
    - Update last values and counter.
    - Send data to server.

```mermaid
flowchart TD
S(["processFrame(frame, frameSize)"]) --> SizeCheck{"frameSize >= 7?"}
SizeCheck --> |No| Short["Log 'Frame too short'"] --> Exit(["Exit"])
SizeCheck --> |Yes| Fields["Extract type, cmd, paramLen"]
Fields --> TypeFF{"type==0x01 && cmd==0xFF?"}
TypeFF --> |Yes| NoTag["Handle no-tag / reader error"] --> Exit
TypeFF --> |No| Type22{"type==0x02 && cmd==0x22?"}
Type22 --> |Yes| PayloadCheck{"paramLen >= 6?"}
PayloadCheck --> |No| ShortPayload["Log 'Payload too short'"] --> Exit
PayloadCheck --> |Yes| EpcLen["epcLength = paramLen - 5<br/>Validate epcLength"]
EpcLen --> Extract["Extract RSSI, PC, EPC"]
Extract --> Update["Update lastEPC/RSSI/PC, increment counter"]
Update --> Send["sendRFIDToServer(epc,rssi,pc,raw)"]
Send --> Exit
Type22 --> |No| Other["Log 'Valid frame, not inventory'"] --> Exit
```

**Diagram sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

### Buffer Management: removeBufferBytes()
- Purpose: Shift remaining bytes forward and reduce buffer length after consuming or discarding bytes.
- Behavior:
  - If count >= bufferLength, reset bufferLength to 0.
  - Otherwise, memmove remaining bytes to the beginning and adjust bufferLength.

**Section sources**
- [main.cpp:561-577](file://src/main.cpp#L561-L577)

## Dependency Analysis
- parseRFIDBuffer() depends on:
  - calculateFrameCRC() for checksum computation.
  - removeBufferBytes() for recovery and consumption.
  - processFrame() for interpreting valid frames.
- processFrame() depends on:
  - bytesToHex() for logging and raw frame representation.
  - sendRFIDToServer() for network transmission.

```mermaid
graph LR
P["parseRFIDBuffer()"] --> C["calculateFrameCRC()"]
P --> R["removeBufferBytes()"]
P --> F["processFrame()"]
F --> H["bytesToHex()"]
F --> S["sendRFIDToServer()"]
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:93-111](file://src/main.cpp#L93-L111)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:93-111](file://src/main.cpp#L93-L111)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Performance Considerations
- Checksum calculation is linear in the number of bytes covered by the range. For typical RFID frames, this is small and efficient.
- Buffer operations use memmove for shifting data, which is efficient for moderate-sized buffers.
- Avoid excessive logging in high-throughput scenarios; consider throttling debug prints if needed.
- The parser returns early when fewer than expected bytes are available, minimizing unnecessary work.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide

Common issues and remedies:
- CRC mismatch:
  - Symptom: Logs indicate calculated vs received checksum differ.
  - Causes: Serial noise, framing errors, incorrect baud rate, partial frames, or corrupted data.
  - Recovery: The parser logs the mismatch and advances the buffer by one byte to resynchronize. Verify UART settings and cable quality.
- End byte mismatch:
  - Symptom: Logs indicate end byte is wrong.
  - Causes: Misaligned frame boundaries or corrupted tail byte.
  - Recovery: The parser logs and advances the buffer by one byte. Recheck protocol framing and ensure consistent end marker.
- Frame too long:
  - Symptom: Logs indicate expected length exceeds buffer size.
  - Causes: Incorrect parameter length field or malformed frame.
  - Recovery: The parser logs and advances the buffer by one byte. Inspect sender configuration and protocol compliance.
- Buffer overflow:
  - Symptom: Buffer reset logs appear.
  - Causes: High data rate or parser lag.
  - Recovery: Increase buffer size or optimize processing. Ensure readRFID() keeps pace with incoming data.
- Serial communication errors:
  - Verify baud rate matches device specification (115200 bps).
  - Confirm correct RX/TX pins and wiring.
  - Use a logic analyzer or oscilloscope to inspect signal integrity.
  - Reduce noise by using shielded cables and proper grounding.

Operational tips:
- Monitor serial output for detailed diagnostics during debugging.
- Keep firmware updated to benefit from improved error handling.
- When testing, inject known-good frames and verify checksum calculations match expectations.

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

## Conclusion
The RFID frame integrity check relies on a simple additive checksum computed over the frame data from index 1 up to the CRC position. The parser enforces strict validation of header, length, end byte, and checksum, providing robust error handling and recovery by advancing the buffer on failures. This approach ensures reliable operation under noisy serial conditions while keeping computational overhead minimal. Proper UART configuration and cabling further enhance stability.

[No sources needed since this section summarizes without analyzing specific files]