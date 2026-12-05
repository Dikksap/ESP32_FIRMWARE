# Frame Format Specification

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
This document specifies the RFID frame format used by the EL-UHF-RMT01 module as implemented in the project. It covers the complete frame structure, checksum rules, inventory notification layout, and concrete command examples including single inventory, multi-inventory, and stop commands with their exact byte sequences and calculated CRC values.

## Project Structure
The RFID protocol implementation is contained within a single source file that defines constants for the frame format, precomputed command frames, CRC helpers, parser logic, and frame processing.

```mermaid
graph TB
A["src/main.cpp"] --> B["Frame Constants<br/>Header, Type, CMD, PL, Overhead, Max PL"]
A --> C["Command Frames<br/>Single Inventory, Multi Inventory, Stop"]
A --> D["CRC Helpers<br/>Frame CRC, Tag CRC"]
A --> E["Parser<br/>Buffer, Validate End/CRC, Parse"]
A --> F["Processor<br/>Type/CMD dispatch, Inventory validation"]
```

**Diagram sources**
- [main.cpp:88-116](file://src/main.cpp#L88-L116)
- [main.cpp:119-148](file://src/main.cpp#L119-L148)
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:1800-1897](file://src/main.cpp#L1800-L1897)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

**Section sources**
- [main.cpp:88-116](file://src/main.cpp#L88-L116)
- [main.cpp:119-148](file://src/main.cpp#L119-L148)

## Core Components
- Frame constants define Header (0xBB), Type field (0x00 host command, 0x01 response, 0x02 notification), Command field, Parameter Length (PL) as 2-byte big-endian value, Parameter data, CRC checksum (1 byte), and End byte (0x7E).
- Frame overhead is defined as 7 bytes: Header + Type + CMD + PL(2) + CRC + End.
- Maximum parameter length is constrained to 251 bytes, ensuring total frame size fits within the internal buffer.

Key constants and constraints:
- Header = 0xBB
- End byte = 0x7E
- Type: 0x00 host command, 0x01 response, 0x02 notification
- Commands: 0x22 inventory, 0x27 multi-inventory, 0x28 stop multi, 0xFF error
- RFID_FRAME_OVERHEAD = 7
- RFID_MAX_PARAMETER_LENGTH = 251

**Section sources**
- [main.cpp:88-116](file://src/main.cpp#L88-L116)

## Architecture Overview
The system reads raw bytes from UART into a buffer, validates each candidate frame by checking type, end byte, and frame checksum, then dispatches to a processor based on Type and Command. Inventory notifications are further validated for parameter consistency, EPC length/format, and tag CRC before being accepted.

```mermaid
sequenceDiagram
participant UART as "UART Reader"
participant Parser as "parseRFIDBuffer()"
participant Proc as "processFrame()"
participant Inv as "validateInventoryFrame()"
UART->>Parser : Bytes arrive
Parser->>Parser : Check Type in {0x00,0x01,0x02}
Parser->>Parser : Compute expectedLength = Overhead + PL
Parser->>Parser : Wait until full frame available
Parser->>Parser : Validate End Byte == 0x7E
Parser->>Parser : Validate Frame CRC
Parser->>Proc : Valid frame
alt Type==0x02 and CMD==0x22
Proc->>Inv : validateInventoryFrame()
Inv-->>Proc : Verdict (VALID or reason)
Proc->>Proc : Accept only if VALID
else Other types/commands
Proc->>Proc : Handle ACK/error/config responses
end
```

**Diagram sources**
- [main.cpp:1800-1897](file://src/main.cpp#L1800-L1897)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Detailed Component Analysis

### Frame Layout and Constraints
- Header: 1 byte = 0xBB
- Type: 1 byte = 0x00 (host command), 0x01 (response), 0x02 (notification)
- Command: 1 byte
- Parameter Length (PL): 2 bytes, big-endian
- Parameter: variable length
- CRC: 1 byte (frame checksum)
- End: 1 byte = 0x7E
- Frame overhead = 7 bytes (Header + Type + CMD + PL + CRC + End)
- Maximum parameter length = 251 bytes; total frame size = overhead + PL ≤ 258 bytes

```mermaid
flowchart TD
Start(["Start"]) --> H["Header = 0xBB"]
H --> T["Type ∈ {0x00,0x01,0x02}"]
T --> C["Command"]
C --> PLEN["Parameter Length (2B BE)"]
PLEN --> PARAM["Parameter Data"]
PARAM --> CRC["Frame CRC (1B)"]
CRC --> END["End = 0x7E"]
END --> Done(["Frame Complete"])
```

**Diagram sources**
- [main.cpp:88-116](file://src/main.cpp#L88-L116)

**Section sources**
- [main.cpp:88-116](file://src/main.cpp#L88-L116)

### Inventory Notification Frame Layout
An inventory notification (Type = 0x02, Command = 0x22) has the following parameter fields:
- RSSI: 1 byte
- PC: 2 bytes
- EPC: variable length (n bytes)
- Tag CRC: 2 bytes (covers PC + EPC, CRC-16/CCITT, 1’s complement, MSB first)
- Frame CRC: 1 byte (sum of Type..last parameter byte, LSB)
- End: 0x7E

Parameter Length (PL) calculation:
- PL = 1 (RSSI) + 2 (PC) + n (EPC) + 2 (Tag CRC) = n + 5
- Therefore, EPC length n = PL - 5

Validation rules:
- Minimum parameter length must include at least RSSI + PC + minimum EPC (2 bytes) + Tag CRC (2 bytes).
- EPC length must be even and within [2, 62] bytes.
- EPC length derived from PC must match actual EPC length when PC indicates a valid length.
- Tag CRC must match computed CRC over PC + EPC.

```mermaid
flowchart TD
S(["Validate Inventory Frame"]) --> O["Check frameSize >= Overhead"]
O --> |No| TooShort["Return FRAME_TOO_SHORT"]
O --> |Yes| TC["Check Type=0x02 and CMD=0x22"]
TC --> |No| NotInv["Return FRAME_NOT_INVENTORY"]
TC --> |Yes| PL["Read PL (2B BE)"]
PL --> Cons{"parameterLength + Overhead == frameSize?"}
Cons --> |No| BadPL["Return FRAME_PARAMETER_INVALID"]
Cons --> |Yes| Min{"parameterLength >= min(RSSI+PC+EPCmin+TagCRC)?"}
Min --> |No| BadPL
Min --> |Yes| Fields["Extract RSSI, PC, EPC(n=PL-5)"]
Fields --> Len{"EPC len even and in [2,62]?"}
Len --> |No| EpcLen["Return FRAME_EPC_LENGTH_INVALID"]
Len --> |Yes| PCMatch{"PC-derived length matches EPC len?"}
PCMatch --> |No| PCLen["Return FRAME_PC_LENGTH_MISMATCH"]
PCMatch --> |Yes| Hex{"EPC hex valid?"}
Hex --> |No| EpcFmt["Return FRAME_EPC_FORMAT_INVALID"]
Hex --> |Yes| TagCRC{"Tag CRC matches?"}
TagCRC --> |No| TagCRCFail["Return FRAME_TAG_CRC_MISMATCH"]
TagCRC --> |Yes| Valid["Return FRAME_VALID"]
```

**Diagram sources**
- [main.cpp:493-513](file://src/main.cpp#L493-L513)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

**Section sources**
- [main.cpp:493-513](file://src/main.cpp#L493-L513)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

### Command Examples and Calculated CRCs
All example frames use:
- Header = 0xBB
- Type = 0x00 (host command)
- Command and Parameter Length as specified per command
- Frame CRC = sum of bytes from Type through last parameter byte, take LSB
- End = 0x7E

1) Single Inventory Command (0x22)
- Sequence: BB 00 22 00 00 22 7E
- Explanation:
  - Type = 0x00
  - CMD = 0x22
  - PL = 0x0000
  - Parameter = none
  - Frame CRC = sum(Type..last param) = 0x00 + 0x22 + 0x00 + 0x00 = 0x22
  - End = 0x7E

2) Multiple Inventory Command (0x27)
- Sequence: BB 00 27 00 03 22 FF FF 4A 7E
- Explanation:
  - Type = 0x00
  - CMD = 0x27
  - PL = 0x0003
  - Parameter = 22 FF FF
  - Frame CRC = sum(0x00 + 0x27 + 0x00 + 0x03 + 0x22 + 0xFF + 0xFF) = 0x14A → LSB = 0x4A
  - End = 0x7E

3) Stop Multiple Inventory Command (0x28)
- Sequence: BB 00 28 00 00 28 7E
- Explanation:
  - Type = 0x00
  - CMD = 0x28
  - PL = 0x0000
  - Parameter = none
  - Frame CRC = sum(0x00 + 0x28 + 0x00 + 0x00) = 0x28
  - End = 0x7E

These sequences are defined as constant arrays in the source.

**Section sources**
- [main.cpp:119-148](file://src/main.cpp#L119-L148)

### CRC Algorithms
- Frame CRC: Sum all bytes from Type through the last parameter byte, return the low 8 bits.
- Tag CRC: CRC-16/CCITT (polynomial 0x1021, init 0xFFFF), applied to PC + EPC, result is 1’s complement, transmitted MSB first.

```mermaid
flowchart TD
FCRC["Frame CRC"] --> SUM["Sum bytes from Type to last parameter"]
SUM --> LSB["Take LSB (uint8_t)"]
TCR["Tag CRC"] --> INIT["Init = 0xFFFF"]
INIT --> LOOP["For each byte: shift and XOR poly if needed"]
LOOP --> COMP["Final = crc ^ 0xFFFF"]
```

**Diagram sources**
- [main.cpp:443-487](file://src/main.cpp#L443-L487)

**Section sources**
- [main.cpp:443-487](file://src/main.cpp#L443-L487)

## Dependency Analysis
The RFID frame handling depends on:
- HardwareSerial for UART I/O
- Buffer management for accumulating incoming bytes
- CRC functions for validation
- Parser and processor for frame lifecycle

```mermaid
graph TB
HW["HardwareSerial"] --> BUF["frameBuffer[]"]
BUF --> PARSE["parseRFIDBuffer()"]
PARSE --> PROC["processFrame()"]
PROC --> INV["validateInventoryFrame()"]
PARSE --> CRC["calculateFrameCRC()"]
INV --> TAGCRC["calculateTagCrc()"]
```

**Diagram sources**
- [main.cpp:117-117](file://src/main.cpp#L117-L117)
- [main.cpp:341-344](file://src/main.cpp#L341-L344)
- [main.cpp:1800-1897](file://src/main.cpp#L1800-L1897)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:443-487](file://src/main.cpp#L443-L487)

**Section sources**
- [main.cpp:117-117](file://src/main.cpp#L117-L117)
- [main.cpp:341-344](file://src/main.cpp#L341-L344)
- [main.cpp:1800-1897](file://src/main.cpp#L1800-L1897)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:443-487](file://src/main.cpp#L443-L487)

## Performance Considerations
- The UART RX buffer is sized to avoid dropping notification bytes while other tasks run.
- Each read drains up to a limit to keep the main loop responsive.
- Debug dumps are rate-limited to prevent blocking during high-frequency multi-inventory modes.
- Frame parsing waits for complete frames before processing to avoid partial-frame errors.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common rejection reasons and where they originate:
- Bad end byte: End byte not equal to 0x7E.
- Bad frame checksum: Frame CRC mismatch.
- Too short: Frame smaller than overhead.
- Not inventory: Type or Command not matching inventory notification.
- Parameter invalid: PL inconsistent with frame size or below minimum.
- EPC length invalid: EPC length not even or outside allowed range.
- PC length mismatch: EPC length does not match PC-derived length.
- EPC format invalid: EPC contains non-hex characters or odd length.
- Tag CRC mismatch: Computed tag CRC differs from received.

Diagnostic outputs include raw frame bytes, parsed fields (RSSI, PC, EPC lengths, EPC), and both received and calculated CRCs for debugging.

**Section sources**
- [main.cpp:501-532](file://src/main.cpp#L501-L532)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:706-835](file://src/main.cpp#L706-L835)
- [main.cpp:1843-1887](file://src/main.cpp#L1843-L1887)

## Conclusion
The EL-UHF-RMT01 frame format is well-defined with clear boundaries, checksums, and validation rules. The implementation enforces strict checks on frame integrity, parameter consistency, EPC validity, and tag CRC to ensure reliable tag reading. The provided command examples demonstrate correct framing and CRC computation for single inventory, multi-inventory, and stop operations.

[No sources needed since this section summarizes without analyzing specific files]