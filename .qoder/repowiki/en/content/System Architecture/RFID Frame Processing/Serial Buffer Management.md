# Serial Buffer Management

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
This document explains the circular buffer implementation used to process RFID serial data on an ESP32-based system. It focuses on the 300-byte frameBuffer array, bufferLength tracking, memory management strategies, and the efficient removal of consumed bytes using memmove. It also documents the readRFID() function that handles UART input, protects against buffer overflow, and integrates with real-time parsing logic. The goal is to provide clear guidance for embedded developers working with limited RAM and high-throughput serial streams.

## Project Structure
The RFID serial handling is implemented within a single Arduino sketch file. Key elements include:
- Global buffer and length variables for framing
- Functions to remove consumed bytes from the buffer
- A parser that validates frames and delegates processing
- A UART reader that accumulates bytes into the buffer and triggers parsing
- Integration points with WiFi, LCD, and HTTP client (outside the scope of this document)

```mermaid
graph TB
subgraph "ESP32 Sketch"
A["readRFID()<br/>UART input + overflow protection"] --> B["parseRFIDBuffer()<br/>Frame discovery + validation"]
B --> C["removeBufferBytes()<br/>memmove + length update"]
B --> D["processFrame()<br/>Extract EPC/RSSI/PC<br/>Send to server"]
end
subgraph "Hardware"
H["RFID Reader (UART2)"]
end
H --> A
```

**Diagram sources**
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

**Section sources**
- [main.cpp:56-63](file://src/main.cpp#L56-L63)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

## Core Components
- Frame buffer: A fixed-size uint8_t array sized to 300 bytes, used to accumulate incoming RFID frames.
- Buffer length: A size_t counter tracking how many valid bytes are currently held in the buffer.
- Byte removal: A helper that shifts remaining bytes forward using memmove and updates the length.
- Parser: A loop that locates frame headers, validates checksums and terminators, and calls the frame processor.
- UART reader: Reads bytes from the RFID hardware serial port, appends them to the buffer, and invokes the parser.

Key responsibilities:
- Maintain buffer integrity under continuous streaming
- Detect complete frames and validate them before processing
- Efficiently discard consumed bytes without dynamic allocation
- Protect against overflow by resetting when necessary

**Section sources**
- [main.cpp:56-63](file://src/main.cpp#L56-L63)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

## Architecture Overview
The RFID data path is designed for low overhead and deterministic behavior:
- Incoming bytes arrive via UART2 from the RFID reader.
- Each byte is appended to the frameBuffer if space exists; otherwise, the buffer is reset to avoid corruption.
- The parser scans for the frame header, computes expected length, checks terminator and CRC, then processes the frame.
- Consumed bytes are removed efficiently using memmove to keep the buffer compact.

```mermaid
sequenceDiagram
participant UART as "RFID UART2"
participant Reader as "readRFID()"
participant Parser as "parseRFIDBuffer()"
participant Remove as "removeBufferBytes()"
participant Proc as "processFrame()"
UART->>Reader : Bytes available
Reader->>Reader : Append to frameBuffer<br/>Update bufferLength
Reader->>Parser : parseRFIDBuffer()
Parser->>Parser : Find header BB<br/>Compute expectedLength
alt Incomplete frame
Parser-->>Reader : Wait for more bytes
else Complete frame
Parser->>Parser : Validate terminator 0x7E
Parser->>Parser : Validate CRC
alt Valid
Parser->>Proc : processFrame(frame, expectedLength)
Parser->>Remove : removeBufferBytes(expectedLength)
else Invalid
Parser->>Remove : removeBufferBytes(1)
end
end
```

**Diagram sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

## Detailed Component Analysis

### Circular Buffer Design and Memory Management
- Fixed-size array: frameBuffer is declared as a 300-byte static array to minimize heap usage and fragmentation.
- Length tracking: bufferLength tracks the number of valid bytes at the start of the array.
- Overflow protection: When appending a new byte would exceed BUFFER_SIZE, the buffer is reset to zero length to prevent overwrites beyond bounds.
- Compactness: After processing a frame, consumed bytes are removed by shifting remaining data to the front using memmove, keeping the buffer contiguous.

Complexity considerations:
- Appending a byte: O(1).
- Removing n bytes: O(N - n) due to memmove, where N is current bufferLength.
- Parsing loop: Typically O(N) per call, but amortized cost is low because each byte is processed once and discarded promptly.

Memory optimization techniques:
- Avoid dynamic allocation during hot paths.
- Use fixed-size buffers to guarantee predictable RAM usage.
- Reset buffer on overflow rather than attempting complex wrap-around logic, simplifying code and reducing bugs.

**Section sources**
- [main.cpp:56-63](file://src/main.cpp#L56-L63)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

### removeBufferBytes(): Efficient Data Removal
Purpose:
- Discard consumed bytes from the front of the buffer while preserving subsequent data.

Behavior:
- If count is greater than or equal to bufferLength, reset bufferLength to zero.
- Otherwise, shift remaining bytes to the beginning using memmove and decrement bufferLength by count.

Algorithm flow:
```mermaid
flowchart TD
Start(["removeBufferBytes(count)"]) --> Check{"count >= bufferLength?"}
Check --> |Yes| Reset["bufferLength = 0"]
Reset --> End(["Return"])
Check --> |No| Move["memmove(frameBuffer,<br/>frameBuffer + count,<br/>bufferLength - count)"]
Move --> Update["bufferLength -= count"]
Update --> End
```

**Diagram sources**
- [main.cpp:561-577](file://src/main.cpp#L561-L577)

**Section sources**
- [main.cpp:561-577](file://src/main.cpp#L561-L577)

### parseRFIDBuffer(): Real-Time Parsing Integration
Responsibilities:
- Continuously scan the buffer for valid frames starting with header 0xBB.
- Compute expected frame length from parameter length field.
- Ensure the full frame is present before validation.
- Validate terminator byte 0x7E and compute/check CRC over the payload.
- On success, delegate to processFrame() and remove the consumed bytes.
- On failure, advance past one byte and continue scanning.

Parsing flow:
```mermaid
flowchart TD
Start(["parseRFIDBuffer()"]) --> Loop{"bufferLength >= 5?"}
Loop --> |No| Exit(["Return"])
Loop --> |Yes| Header{"frameBuffer[0] == 0xBB?"}
Header --> |No| Skip1["removeBufferBytes(1)"] --> Loop
Header --> |Yes| Calc["parameterLength = fields[3..4]<br/>expectedLength = 7 + parameterLength"]
Calc --> TooLong{"expectedLength > BUFFER_SIZE?"}
TooLong --> |Yes| Skip2["removeBufferBytes(1)"] --> Loop
TooLong --> |No| Enough{"bufferLength >= expectedLength?"}
Enough --> |No| Exit
Enough --> |Yes| Term{"frameBuffer[end] == 0x7E?"}
Term --> |No| Skip3["removeBufferBytes(1)"] --> Loop
Term --> |Yes| CRC{"CRC matches?"}
CRC --> |No| Skip4["removeBufferBytes(1)"] --> Loop
CRC --> |Yes| Process["processFrame(frame, expectedLength)"]
Process --> Consume["removeBufferBytes(expectedLength)"]
Consume --> Loop
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

### readRFID(): UART Input Handling and Overflow Protection
Responsibilities:
- Read all available bytes from the RFID UART2 port.
- Print received bytes for debugging.
- Append each byte to frameBuffer, updating bufferLength.
- If bufferLength reaches BUFFER_SIZE, reset it to zero to protect against overflow.
- Invoke parseRFIDBuffer() after each append to attempt frame extraction.

Overflow protection strategy:
- Hard cap at BUFFER_SIZE; when reached, reset bufferLength to zero to discard partial data and start fresh.

Debugging aid:
- Tracks last debug timestamp to print a newline after a burst of bytes, improving readability in serial logs.

```mermaid
flowchart TD
Start(["readRFID()"]) --> Avail{"RFID.available()?"}
Avail --> |No| DebugCheck["If idle > 100ms<br/>print newline"] --> End(["Return"])
Avail --> |Yes| Read["incomingByte = RFID.read()"]
Read --> Log["Serial.printf('%02X ', incomingByte)"]
Log --> Append["Append to frameBuffer<br/>bufferLength++"]
Append --> Overflow{"bufferLength >= BUFFER_SIZE?"}
Overflow --> |Yes| Reset["bufferLength = 0<br/>log 'Buffer reset'"]
Overflow --> |No| Parse["parseRFIDBuffer()"]
Reset --> Parse
Parse --> Avail
```

**Diagram sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

**Section sources**
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

### processFrame(): Frame Processing and Server Integration
Responsibilities:
- Validate minimum frame size.
- Extract type, command, and parameter length.
- Handle “no tag” responses and error conditions.
- For inventory results, extract RSSI, PC, and EPC, update global state, increment counter, and send data to the server.

Integration points:
- Uses bytesToHex() for display and logging.
- Calls calculateFrameCRC() for checksum verification in the parser.
- Sends JSON payloads via HTTPClient to the configured server URL.

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

## Dependency Analysis
The buffer-related functions depend on each other and on supporting utilities:
- readRFID() depends on HardwareSerial (RFID), frameBuffer, bufferLength, and parseRFIDBuffer().
- parseRFIDBuffer() depends on removeBufferBytes(), calculateFrameCRC(), and processFrame().
- removeBufferBytes() operates directly on frameBuffer and bufferLength.
- processFrame() uses bytesToHex() and may trigger network I/O.

```mermaid
graph LR
RF["readRFID()"] --> PB["parseRFIDBuffer()"]
PB --> RB["removeBufferBytes()"]
PB --> PF["processFrame()"]
PB --> CC["calculateFrameCRC()"]
PF --> BH["bytesToHex()"]
```

**Diagram sources**
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:93-130](file://src/main.cpp#L93-L130)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

**Section sources**
- [main.cpp:93-130](file://src/main.cpp#L93-L130)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

## Performance Considerations
- Time complexity:
  - Appending bytes is O(1).
  - Removing n bytes is O(N - n) due to memmove; frequent small removals can be costly under heavy traffic.
  - Parsing is O(N) per call; however, each byte is typically processed once and discarded promptly.
- Space complexity:
  - Fixed 300-byte buffer ensures constant RAM usage.
  - No dynamic allocations in the hot path reduce fragmentation risk.
- Embedded constraints:
  - Avoid String concatenation in tight loops; use preallocated buffers where possible.
  - Keep debug prints minimal in production to reduce CPU overhead.
  - Consider increasing BUFFER_SIZE only if typical frames approach the limit; otherwise, prefer robust parsing and early discard.

Optimization opportunities:
- Batch removal: Instead of removing one byte on every invalid case, consider skipping ahead to the next potential header to reduce memmove frequency.
- Early termination: Break out of parsing loops when no more bytes are available to avoid unnecessary iterations.
- Minimize logging: Use conditional compilation flags to disable verbose serial output in production builds.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Buffer resets frequently: Indicates sustained overflow. Increase BUFFER_SIZE or ensure frames are being parsed and removed promptly.
- Frames not detected: Verify header 0xBB presence, correct parameter length encoding, and terminator 0x7E.
- CRC mismatches: Confirm calculateFrameCRC() range and that the receiver’s CRC algorithm matches the sender’s.
- Stuck parser: Ensure removeBufferBytes() is called on both valid and invalid paths to prevent infinite loops.

Diagnostic steps:
- Enable verbose serial output in readRFID() to inspect raw bytes.
- Add counters for buffer resets and CRC failures to quantify error rates.
- Validate expectedLength against BUFFER_SIZE to catch malformed frames early.

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

## Conclusion
The RFID serial buffer implementation uses a simple yet effective design tailored for embedded systems with limited RAM. The fixed 300-byte frameBuffer, combined with bufferLength tracking and memmove-based removal, provides predictable memory usage and efficient data handling. The parser enforces strict frame validation, ensuring only well-formed frames are processed. While the approach is straightforward and robust, careful attention to overflow handling, CRC validation, and logging overhead will help maintain performance and reliability in resource-constrained environments.