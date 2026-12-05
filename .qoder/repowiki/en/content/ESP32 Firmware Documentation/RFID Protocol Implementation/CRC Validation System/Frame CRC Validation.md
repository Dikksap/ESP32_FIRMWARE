# Frame CRC Validation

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
This document explains the frame-level CRC validation system used to verify data transmission integrity before further processing. The core algorithm is a simple sum modulo 256 checksum computed over selected bytes of each RFID frame. The implementation validates frames early in the parser pipeline and rejects invalid frames with a specific verdict, ensuring only trustworthy data proceeds to higher layers such as inventory parsing and telemetry publishing.

## Project Structure
The frame CRC logic lives within the main application file that handles UART reading, frame parsing, and inventory validation for an EL-UHF-RMT01 RFID reader. Key responsibilities:
- Compute frame checksum using a simple byte-sum modulo 256
- Validate end byte and frame checksum during parsing
- Reject frames with bad checksums and continue synchronization
- Pass validated frames to inventory validation and telemetry

```mermaid
graph TB
A["UART Reader<br/>readRFID()"] --> B["Frame Parser<br/>parseRFIDBuffer()"]
B --> C{"End Byte Valid?"}
C --> |No| D["Reject + Sync"]
C --> |Yes| E{"Frame Checksum Valid?"}
E --> |No| F["FRAME_BAD_FRAME_CHECKSUM<br/>Reject + Sync"]
E --> |Yes| G["processFrame()"]
G --> H["validateInventoryFrame()"]
H --> I["Telemetry / Dedup"]
```

**Diagram sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

**Section sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

## Core Components
- calculateFrameCRC: Computes a simple sum modulo 256 over a range of bytes.
- parseRFIDBuffer: Synchronizes on header, checks end byte, computes and compares frame checksum, then forwards valid frames.
- validateInventoryFrame: Performs deeper inventory-specific validation after frame-level checks pass.
- dumpFrameReport: Emits diagnostic output including received vs calculated frame checksums.

Key behaviors:
- Frame checksum covers bytes from index 1 up to (but not including) the checksum position.
- The checksum byte is at expectedLength - 2; the end byte is at expectedLength - 1.
- On mismatch, the parser reports FRAME_BAD_FRAME_CHECKSUM and discards one byte to resynchronize.

**Section sources**
- [main.cpp:443-456](file://src/main.cpp#L443-L456)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

## Architecture Overview
The frame CRC validation integrates into the real-time UART parsing pipeline. The flow ensures minimal CPU overhead and immediate rejection of corrupted frames.

```mermaid
sequenceDiagram
participant UART as "UART"
participant Read as "readRFID()"
participant Parse as "parseRFIDBuffer()"
participant CRC as "calculateFrameCRC()"
participant Proc as "processFrame()"
participant Inv as "validateInventoryFrame()"
UART->>Read : Bytes available
Read->>Parse : Accumulate into frameBuffer
Parse->>Parse : Sync to header BB
Parse->>Parse : Check type and parameter length
Parse->>Parse : Wait until full frame
Parse->>Parse : Validate end byte
Parse->>CRC : Sum bytes[1..crcPos) mod 256
CRC-->>Parse : Calculated CRC
Parse->>Parse : Compare with received CRC
alt Mismatch
Parse->>Parse : Report FRAME_BAD_FRAME_CHECKSUM
Parse->>Parse : Discard 1 byte, continue
else Match
Parse->>Proc : Forward frame
Proc->>Inv : Validate inventory fields
Inv-->>Proc : Verdict
Proc->>Proc : Publish telemetry if valid
end
```

**Diagram sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:443-456](file://src/main.cpp#L443-L456)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Detailed Component Analysis

### calculateFrameCRC: Simple Sum Modulo 256
- Input: pointer to data, start index, end index (exclusive).
- Algorithm: accumulate all bytes in range into a 16-bit accumulator, then return lower 8 bits.
- Complexity: O(n) time, O(1) space.
- Usage: Called by the parser to compute checksum over Type..Parameter bytes, excluding the checksum and end bytes.

```mermaid
flowchart TD
Start(["Function Entry"]) --> Init["total = 0"]
Init --> Loop{"i < end?"}
Loop --> |Yes| Add["total += data[i]"]
Add --> Inc["i++"]
Inc --> Loop
Loop --> |No| Trunc["return total & 0xFF"]
Trunc --> End(["Function Exit"])
```

**Diagram sources**
- [main.cpp:443-456](file://src/main.cpp#L443-L456)

**Section sources**
- [main.cpp:443-456](file://src/main.cpp#L443-L456)

### parseRFIDBuffer: Frame Parsing and CRC Check
- Synchronizes on header byte 0xBB.
- Validates frame type and parameter length bounds.
- Waits until the full frame is present.
- Checks end byte equals 0x7E.
- Computes frame checksum over bytes[1..crcPos), compares with received checksum at crcPos.
- On mismatch:
  - Emits diagnostic report with received vs calculated checksum.
  - Increments parser rejection counter.
  - Discards one byte and continues loop to resynchronize.
- On success:
  - Calls processFrame to handle the validated frame.
  - Removes processed bytes from buffer.

```mermaid
flowchart TD
PStart(["parseRFIDBuffer()"]) --> Sync["Sync to header 0xBB"]
Sync --> TypeCheck{"Type valid?"}
TypeCheck --> |No| Drop1a["Drop 1 byte"]
TypeCheck --> |Yes| PLCheck["Compute expectedLength"]
PLCheck --> Full{"bufferLength >= expectedLength?"}
Full --> |No| ReturnEarly["Return (wait more bytes)"]
Full --> |Yes| EndByte{"frame[end] == 0x7E?"}
EndByte --> |No| ReportBadEnd["Report BAD_END_BYTE"]
ReportBadEnd --> Drop1b["Drop 1 byte"]
EndByte --> |Yes| CalcCRC["calculatedCRC = calculateFrameCRC(data, 1, crcPos)"]
CalcCRC --> Compare{"calculatedCRC == receivedCRC?"}
Compare --> |No| ReportBadCrc["Report FRAME_BAD_FRAME_CHECKSUM"]
ReportBadCrc --> Drop1c["Drop 1 byte"]
Compare --> |Yes| Process["processFrame(frame, expectedLength)"]
Process --> Remove["removeBufferBytes(expectedLength)"]
Remove --> PStart
```

**Diagram sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

**Section sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

### validateInventoryFrame: Inventory-Specific Validation
- Ensures minimum frame size and correct notification/inventory type/command.
- Validates parameter length consistency with frame size.
- Parses RSSI, PC, EPC length, and tag CRC.
- Validates EPC length bounds and hex format.
- Compares calculated tag CRC with received tag CRC.
- Returns FRAME_VALID only when all checks pass.

Note: Frame-level checksum is already verified earlier in parseRFIDBuffer; this function focuses on payload integrity.

**Section sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

### Diagnostic Reporting: dumpFrameReport
- Prints raw frame, type, command, parameter length.
- Shows received and calculated frame checksums.
- Displays parsed inventory fields when available.
- Includes validation verdict string.

**Section sources**
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

## Dependency Analysis
- calculateFrameCRC is called from:
  - parseRFIDBuffer during frame checksum verification.
  - dumpFrameReport for diagnostic display.
  - probeReaderModule to validate module info responses.
- parseRFIDBuffer depends on:
  - Header/end-byte constants.
  - Parameter length bounds.
  - removeBufferBytes for buffer management.
- processFrame depends on:
  - validateInventoryFrame for inventory payloads.
  - publishTelemetry for MQTT reporting.

```mermaid
graph LR
CRC["calculateFrameCRC()"] --> PARSE["parseRFIDBuffer()"]
CRC --> DUMP["dumpFrameReport()"]
CRC --> PROBE["probeReaderModule()"]
PARSE --> PROC["processFrame()"]
PROC --> INV["validateInventoryFrame()"]
PROC --> PUB["publishTelemetry()"]
```

**Diagram sources**
- [main.cpp:443-456](file://src/main.cpp#L443-L456)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)

**Section sources**
- [main.cpp:443-456](file://src/main.cpp#L443-L456)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)

## Performance Considerations
- Time complexity:
  - calculateFrameCRC is O(n) per frame where n is the number of bytes covered by the checksum. For typical small frames, this is negligible.
- Memory efficiency:
  - Uses a fixed-size frame buffer and avoids dynamic allocations during parsing.
  - Buffer management uses memmove to shift data efficiently.
- Real-time constraints:
  - readRFID drains UART with a limit per call to keep the main loop responsive.
  - Parser returns early when frames are incomplete, avoiding busy-waiting.
  - Debug dumps are rate-limited to prevent blocking under high throughput.
- Embedded suitability:
  - Simple arithmetic avoids heavy libraries or large tables.
  - Early rejection minimizes downstream work for corrupted frames.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and diagnostics:
- FRAME_BAD_FRAME_CHECKSUM:
  - Indicates mismatch between calculated and received frame checksum.
  - The parser logs received vs calculated checksum values via dumpFrameReport.
  - Action: Verify reader firmware, wiring, baud rate, and power supply. Confirm that the sender computes checksum over Type..Parameter bytes and stores LSB at the checksum position.
- Bad end byte:
  - If the last byte is not 0x7E, the parser reports BAD_END_BYTE and drops one byte to resynchronize.
- Parameter length inconsistency:
  - If parameter length does not match frame size, the parser rejects the frame. Ensure the sender sets parameter length correctly.
- Tag CRC mismatch:
  - Occurs inside validateInventoryFrame when tag CRC does not match. This is separate from frame checksum but indicates payload corruption.

Useful counters and logs:
- parserRejectedTotal tracks frames rejected by the parser (including checksum failures).
- frameRejectedTotal tracks frames rejected during inventory validation.
- Serial logs include detailed diagnostics when debug mode is enabled.

**Section sources**
- [main.cpp:1764-1785](file://src/main.cpp#L1764-L1785)
- [main.cpp:1861-1887](file://src/main.cpp#L1861-L1887)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Conclusion
The frame-level CRC validation system uses a lightweight, efficient simple sum modulo 256 algorithm integrated directly into the UART parsing pipeline. It ensures that only frames with correct headers, end bytes, and checksums proceed to inventory validation and telemetry. The design prioritizes low CPU overhead, deterministic behavior, and robust error handling suitable for embedded environments. When checksums fail, the system immediately rejects frames and resynchronizes, maintaining reliable operation under noisy conditions.

[No sources needed since this section summarizes without analyzing specific files]