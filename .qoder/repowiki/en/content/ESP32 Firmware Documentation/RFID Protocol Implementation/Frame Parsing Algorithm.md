# Frame Parsing Algorithm

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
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
This document explains the RFID frame parsing algorithm that converts incoming UART bytes from the EL-UHF-RMT01 reader into structured inventory frames. It covers buffer management, byte-by-byte parsing, header and end-byte detection, checksum validation, overflow protection, drain limiting for high-throughput multi-inventory mode, comprehensive inventory frame validation, debug dump with rate limiting, and error verdicts.

## Project Structure
The RFID parsing logic is implemented in a single Arduino sketch file. Configuration structures are defined in a separate header and implementation file used by other parts of the application.

```mermaid
graph TB
subgraph "RFID Parser"
A["readRFID()<br/>Drain UART with limit"] --> B["parseRFIDBuffer()<br/>Header/PL/End/CRC checks"]
B --> C["processFrame()<br/>Type/Command routing"]
C --> D["validateInventoryFrame()<br/>EPC/PC/CRC tag checks"]
D --> E["publishTelemetry()<br/>MQTT publish"]
B --> F["dumpFrameReport()<br/>Rate-limited debug output"]
end
subgraph "Configuration"
G["AppConfig<br/>app_config.h/.cpp"]
end
H["HardwareSerial RFID(2)<br/>UART2"] --> A
```

**Diagram sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

**Section sources**
- [main.cpp:1-120](file://src/main.cpp#L1-L120)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)

## Core Components
- Buffer management: fixed-size frameBuffer array and bufferLength tracking to accumulate bytes until a complete frame is available.
- Drain mechanism: readRFID() limits how many bytes are drained per call to keep the main loop responsive during high-throughput multi-inventory mode.
- Parser: parseRFIDBuffer() performs header detection (0xBB), type validation, parameter length bounds, end-byte recognition (0x7E), and frame CRC verification before passing valid frames to processFrame().
- Inventory validator: validateInventoryFrame() enforces size, type/command, parameter length consistency, EPC length and format, PC/EPC length match, and tag CRC integrity.
- Debugging: dumpFrameReport() provides detailed frame analysis with rate limiting to avoid blocking the loop.

Key constants and enums:
- BUFFER_SIZE = 300 bytes
- RFID_DRAIN_LIMIT = 512 bytes
- RFID_HEADER = 0xBB
- RFID_END_BYTE = 0x7E
- Frame overhead = 7 bytes (Header + Type + CMD + PL(2) + CRC + End)
- FrameVerdict enum enumerates all validation outcomes from FRAME_VALID to various error conditions.

**Section sources**
- [main.cpp:83-116](file://src/main.cpp#L83-L116)
- [main.cpp:341-344](file://src/main.cpp#L341-L344)
- [main.cpp:501-513](file://src/main.cpp#L501-L513)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)

## Architecture Overview
The data flow starts at the UART hardware, moves through a bounded buffer, and is parsed into validated frames. Valid inventory frames are published via MQTT; invalid frames are rejected and logged.

```mermaid
sequenceDiagram
participant HW as "UART Hardware"
participant Reader as "readRFID()"
participant Parser as "parseRFIDBuffer()"
participant Processor as "processFrame()"
participant Validator as "validateInventoryFrame()"
participant Debug as "dumpFrameReport()"
participant MQTT as "publishTelemetry()"
HW->>Reader : Bytes available
Reader->>Reader : Drain up to RFID_DRAIN_LIMIT
Reader->>Parser : Accumulate into frameBuffer
Parser->>Parser : Detect 0xBB header
Parser->>Parser : Validate type and PL bounds
Parser->>Parser : Wait for full frame
Parser->>Parser : Check end byte 0x7E
Parser->>Parser : Verify frame CRC
Parser->>Processor : Forward valid frame
Processor->>Validator : Validate inventory fields
Validator-->>Processor : FrameVerdict
Processor->>Debug : Dump details (rate limited)
alt Valid inventory
Processor->>MQTT : Publish telemetry
else Invalid
Processor->>Debug : Log rejection reason
end
```

**Diagram sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

## Detailed Component Analysis

### Buffer Management System
- frameBuffer[BUFFER_SIZE] holds up to 300 bytes.
- bufferLength tracks current occupancy.
- removeBufferBytes() shifts remaining bytes forward after consuming or discarding processed bytes.
- Overflow protection: when bufferLength reaches BUFFER_SIZE, parser attempts to consume complete frames first; if still full, it resets bufferLength to prevent overflow and logs a warning.

```mermaid
flowchart TD
Start(["readRFID entry"]) --> CheckAvail{"RFID.available() > 0<br/>and drained < RFID_DRAIN_LIMIT?"}
CheckAvail --> |No| Exit(["Exit"])
CheckAvail --> |Yes| CheckFull{"bufferLength >= BUFFER_SIZE?"}
CheckFull --> |Yes| TryParse["parseRFIDBuffer()"]
TryParse --> StillFull{"bufferLength >= BUFFER_SIZE?"}
StillFull --> |Yes| ResetBuf["bufferLength = 0<br/>log overflow"]
StillFull --> |No| ReadByte["Read next byte"]
CheckFull --> |No| ReadByte
ReadByte --> Append["frameBuffer[bufferLength++] = byte"]
Append --> DrainInc["drained++"]
DrainInc --> CheckAvail
Exit --> PostParse["parseRFIDBuffer()"]
```

**Diagram sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1737-1753](file://src/main.cpp#L1737-L1753)

**Section sources**
- [main.cpp:341-344](file://src/main.cpp#L341-L344)
- [main.cpp:1737-1753](file://src/main.cpp#L1737-L1753)
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)

### Byte-by-Byte Parsing and Frame Assembly
- Header detection: The parser looks for 0xBB at the start of the candidate frame.
- Type validation: The byte immediately following the header must be a known type (host command, response, notification).
- Parameter length check: PL is read from two bytes; values exceeding the maximum allowed cause rejection.
- End byte recognition: The last byte of the expected frame must be 0x7E.
- Frame CRC verification: CRC is computed over Type..last parameter and compared to the received CRC.

```mermaid
flowchart TD
S(["parseRFIDBuffer()"]) --> MinLen{"bufferLength >= 5?"}
MinLen --> |No| Exit(["Return"])
MinLen --> |Yes| Header{"frameBuffer[0] == 0xBB?"}
Header --> |No| Drop1a["removeBufferBytes(1)"] --> S
Header --> |Yes| TypeCheck{"Type in {command,response,notification}?"}
TypeCheck --> |No| Drop1b["removeBufferBytes(1)"] --> S
TypeCheck --> |Yes| PLCheck{"PL <= max?"}
PLCheck --> |No| RejectPL["reportParserRejection('PL out of range')<br/>removeBufferBytes(1)"] --> S
PLCheck --> |Yes| FullFrame{"bufferLength >= expectedLength?"}
FullFrame --> |No| ReturnWait["return (wait more bytes)"]
FullFrame --> |Yes| EndByte{"frameBuffer[end] == 0x7E?"}
EndByte --> |No| BadEnd["dumpFrameReport(..., BAD_END_BYTE)<br/>reject<br/>removeBufferBytes(1)"] --> S
EndByte --> |Yes| CRC{"calculatedCRC == receivedCRC?"}
CRC --> |No| BadCRC["dumpFrameReport(..., BAD_FRAME_CHECKSUM)<br/>reject<br/>removeBufferBytes(1)"] --> S
CRC --> |Yes| Process["processFrame(frame, expectedLength)"] --> Consume["removeBufferBytes(expectedLength)"] --> S
```

**Diagram sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

**Section sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

### readRFID Drain Limit Mechanism
- Purpose: Prevents the main loop from blocking during high-throughput multi-inventory mode by capping how many bytes are drained per call.
- Behavior: Reads up to RFID_DRAIN_LIMIT bytes, appending them to frameBuffer. If the buffer becomes full, it tries to parse complete frames first; if still full, it clears the buffer to avoid overflow. After draining, it calls parseRFIDBuffer() to process any accumulated frames.

```mermaid
flowchart TD
Entry(["readRFID()"]) --> Loop{"available > 0 && drained < 512?"}
Loop --> |No| Post["parseRFIDBuffer()"] --> Exit(["Exit"])
Loop --> |Yes| BufCheck{"bufferLength >= 300?"}
BufCheck --> |Yes| ParseTry["parseRFIDBuffer()"] --> StillFull{"bufferLength >= 300?"}
StillFull --> |Yes| Clear["bufferLength = 0<br/>log overflow"] --> ReadNext["read()"]
StillFull --> |No| ReadNext
BufCheck --> |No| ReadNext
ReadNext --> Append["append to frameBuffer"] --> Inc["drained++"] --> Loop
```

**Diagram sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)

**Section sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)

### validateInventoryFrame Comprehensive Validation
- Size checks: Ensures frameSize meets minimum overhead.
- Type/command verification: Must be notification (0x02) with inventory command (0x22).
- Parameter length consistency: PL plus overhead must equal frameSize; PL must meet minimum required size.
- Structural integrity: Extracts RSSI, PC, EPC length, and computes tag CRC over PC+EPC; compares with received tag CRC.
- EPC constraints: Length within min/max and even; hex format validated.
- PC/EPC length match: When PC indicates a non-zero length, it must match actual EPC length.

```mermaid
flowchart TD
VStart(["validateInventoryFrame(frame, size, info)"]) --> SizeOK{"size >= overhead?"}
SizeOK --> |No| TooShort["return FRAME_TOO_SHORT"]
SizeOK --> |Yes| TypeCmd{"type==notification && cmd==inventory?"}
TypeCmd --> |No| NotInv["return FRAME_NOT_INVENTORY"]
TypeCmd --> |Yes| PLConsist{"PL + overhead == size?"}
PLConsist --> |No| ParamInvalid["return FRAME_PARAMETER_INVALID"]
PLConsist --> |Yes| MinParam{"PL >= minimum?"}
MinParam --> |No| ParamInvalid
MinParam --> |Yes| Extract["Extract RSSI, PC, EPC length"]
Extract --> TagCRC["Compute tag CRC over PC+EPC"]
TagCRC --> EPCLenCheck{"EPC length in [min,max] and even?"}
EPCLenCheck --> |No| EpcLenInvalid["return FRAME_EPC_LENGTH_INVALID"]
EPCLenCheck --> |Yes| BuildEPC["Build EPC hex string"]
BuildEPC --> PcMatch{"PC length matches EPC length?"}
PcMatch --> |No| PcMismatch["return FRAME_PC_LENGTH_MISMATCH"]
PcMatch --> |Yes| HexFmt{"EPC hex valid?"}
HexFmt --> |No| EpcFormatInvalid["return FRAME_EPC_FORMAT_INVALID"]
HexFmt --> |Yes| TagCrcMatch{"tag CRC matches?"}
TagCrcMatch --> |No| TagCrcMismatch["return FRAME_TAG_CRC_MISMATCH"]
TagCrcMatch --> |Yes| Valid["return FRAME_VALID"]
```

**Diagram sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

**Section sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

### FrameVerdict Enum and Error Conditions
Possible outcomes returned by validateInventoryFrame():
- FRAME_VALID: All checks passed.
- FRAME_BAD_END_BYTE: End byte mismatch detected in parser.
- FRAME_BAD_FRAME_CHECKSUM: Frame CRC mismatch detected in parser.
- FRAME_TOO_SHORT: Frame smaller than minimum overhead.
- FRAME_NOT_INVENTORY: Type/command not matching inventory notification.
- FRAME_PARAMETER_INVALID: Parameter length inconsistent or too small.
- FRAME_EPC_LENGTH_INVALID: EPC length out of allowed range or odd.
- FRAME_PC_LENGTH_MISMATCH: PC-derived length differs from actual EPC length.
- FRAME_EPC_FORMAT_INVALID: EPC hex string invalid.
- FRAME_TAG_CRC_MISMATCH: Tag CRC does not match calculated value.

**Section sources**
- [main.cpp:501-513](file://src/main.cpp#L501-L513)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

### Debugging Support: dumpFrameReport
- Provides detailed raw frame and field analysis including type, command, parameter length, RSSI, PC, EPC lengths, EPC content, and both received and calculated CRCs.
- Rate limiting: Caps debug dumps per second to avoid blocking the loop, especially under high-throughput multi-inventory mode.
- Controlled by rfidDebugFrames flag, which can be toggled at runtime via MQTT messages.

```mermaid
flowchart TD
DStart(["dumpFrameReport(frame, size, info, verdict)"]) --> Enabled{"rfidDebugFrames?"}
Enabled --> |No| DEnd(["Return"])
Enabled --> |Yes| Window{"1s window elapsed?"}
Window --> |Yes| Reset["reset windowStart and counter"]
Window --> |No| CheckLimit{"dumpsInWindow >= limit?"}
CheckLimit --> |Yes| DEnd
CheckLimit --> |No| Count["dumpsInWindow++"]
Count --> Fields["Print type, cmd, PL, RSSI, PC, EPC, CRCs"]
Fields --> DEnd
```

**Diagram sources**
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

**Section sources**
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

## Dependency Analysis
- readRFID depends on HardwareSerial RFID(2) and uses bufferLength/frameBuffer to accumulate bytes.
- parseRFIDBuffer depends on constants (RFID_HEADER, RFID_END_BYTE, RFID_MAX_PARAMETER_LENGTH, RFID_FRAME_OVERHEAD) and helper calculateFrameCRC.
- processFrame routes frames based on type/command and delegates inventory frames to validateInventoryFrame.
- validateInventoryFrame relies on epcLengthFromPc, isValidEpcHex, and calculateTagCrc.
- dumpFrameReport uses bytesToHex and frameTypeName helpers.

```mermaid
graph LR
RFID_UART["HardwareSerial RFID(2)"] --> readRFID
readRFID --> parseRFIDBuffer
parseRFIDBuffer --> processFrame
processFrame --> validateInventoryFrame
validateInventoryFrame --> epcLengthFromPc
validateInventoryFrame --> isValidEpcHex
validateInventoryFrame --> calculateTagCrc
parseRFIDBuffer --> dumpFrameReport
dumpFrameReport --> bytesToHex
parseRFIDBuffer --> calculateFrameCRC
```

**Diagram sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

**Section sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

## Performance Considerations
- Drain limit (RFID_DRAIN_LIMIT = 512) prevents long blocking loops during multi-inventory streaming.
- Buffer overflow protection ensures system stability under bursty input by clearing the buffer when full after attempting to parse complete frames.
- Rate-limited debug output avoids performance degradation in production or high-throughput scenarios.
- Early rejections in the parser (header/type/PL/end/CRC) minimize work in downstream processing.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and diagnostics:
- No tags detected: Error responses (e.g., 0x15) are handled; single scan completion is triggered accordingly.
- Rejected frames: Logs include verdict name and counters; tag CRC alternative calculation is provided for diagnosing CRC convention differences.
- Parser rejections: Reasons such as “end byte salah” or “checksum frame salah” indicate synchronization or corruption; parser advances one byte to resynchronize.
- Buffer overflow: When bufferLength remains at capacity after parsing, the buffer is cleared to prevent memory corruption.

Recommended steps:
- Enable debug frames via MQTT {"debug":true} to inspect raw frames and verdicts.
- Verify baud rate and wiring (115200 8N1, TX/RX mapping) using module probe routine.
- Monitor Serial logs for rejection reasons and counts to identify patterns.

**Section sources**
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:1764-1785](file://src/main.cpp#L1764-L1785)
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)

## Conclusion
The RFID frame parsing algorithm robustly handles incoming UART data by combining careful buffer management, strict header/end-byte/CRC checks, and comprehensive inventory frame validation. The drain limit ensures responsiveness under high throughput, while rate-limited debugging aids diagnosis without impacting performance. Together, these mechanisms provide reliable, secure, and maintainable processing of RFID inventory notifications.

[No sources needed since this section summarizes without analyzing specific files]