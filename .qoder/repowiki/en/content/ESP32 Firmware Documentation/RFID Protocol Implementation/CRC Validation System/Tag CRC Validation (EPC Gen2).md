# Tag CRC Validation (EPC Gen2)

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
This document explains the EPC Class 1 Gen2 tag CRC validation implemented in the project. It focuses on the CRC-16/CCITT algorithm with polynomial 0x1021 and initial value 0xFFFF, as used to validate the tag’s CRC field that covers PC + EPC data. The documentation details:
- How calculateTagCrc processes input bytes bit-by-bit using XOR and polynomial multiplication
- How the computed CRC is compared against the received tag CRC field
- The error handling path returning FRAME_TAG_CRC_MISMATCH on mismatch
- Examples of CRC calculation steps for sample EPC data
- Performance optimization techniques suitable for embedded RFID processing
- The relationship between the PC field length and EPC data boundaries during CRC calculation

## Project Structure
The relevant implementation resides in a single source file that contains:
- Frame parsing constants and helpers
- Frame-level checksum calculation
- EPC Gen2 tag CRC calculation
- Inventory frame validation logic that invokes the tag CRC function and compares results

```mermaid
graph TB
A["main.cpp"] --> B["calculateFrameCRC()"]
A --> C["calculateTagCrc()"]
A --> D["validateInventoryFrame()"]
D --> C
D --> E["epcLengthFromPc()"]
D --> F["bytesToHex()"]
```

**Diagram sources**
- [main.cpp:443-456](file://src/main.cpp#L443-L456)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:419-437](file://src/main.cpp#L419-L437)

**Section sources**
- [main.cpp:419-437](file://src/main.cpp#L419-L437)
- [main.cpp:443-456](file://src/main.cpp#L443-L456)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Core Components
- calculateTagCrc(data, length): Computes CRC-16/CCITT over the provided byte array using polynomial 0x1021, initial value 0xFFFF, and returns the 1’s complement result.
- epcLengthFromPc(pc): Derives the expected EPC byte length from the PC field bits 15..11 (word count × 2).
- validateInventoryFrame(frame, frameSize, info): Parses the inventory notification frame, computes the tag CRC over PC + EPC, compares it with the received tag CRC, and returns FRAME_TAG_CRC_MISMATCH on mismatch.

Key responsibilities:
- Bitwise CRC computation with MSB-first processing
- Boundary determination for PC + EPC based on parameter length and PC field
- Strict validation before constructing EPC string or accepting the frame

**Section sources**
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Architecture Overview
The validation pipeline for an inventory notification frame is:
1. Parse header, type, command, and parameter length
2. Extract RSSI, PC, EPC, and received tag CRC
3. Compute expected EPC length from PC
4. Validate EPC length bounds and parity
5. Compute tag CRC over PC + EPC using calculateTagCrc
6. Compare calculated CRC with received tag CRC; return FRAME_TAG_CRC_MISMATCH if they differ

```mermaid
flowchart TD
Start(["Start validateInventoryFrame"]) --> CheckOverhead["Check frame overhead and type/command"]
CheckOverhead --> PLConsistent{"Parameter length consistent?"}
PLConsistent --> |No| ErrParam["Return FRAME_PARAMETER_INVALID"]
PLConsistent --> |Yes| ExtractFields["Extract RSSI, PC, EPC length"]
ExtractFields --> CalcEpcLen["Compute EPC length from PC"]
CalcEpcLen --> BoundsCheck{"EPC length within bounds and even?"}
BoundsCheck --> |No| ErrEpcLen["Return FRAME_EPC_LENGTH_INVALID"]
BoundsCheck --> |Yes| BuildEpc["Build EPC hex string"]
BuildEpc --> PCLenMatch{"PC-derived length matches frame EPC length?"}
PCLenMatch --> |No| ErrPcLen["Return FRAME_PC_LENGTH_MISMATCH"]
PCLenMatch --> |Yes| FormatCheck{"EPC hex format valid?"}
FormatCheck --> |No| ErrFormat["Return FRAME_EPC_FORMAT_INVALID"]
FormatCheck --> |Yes| ComputeCrc["computeTagCrc(PC+EPC)"]
ComputeCrc --> CompareCrc{"Calculated == Received?"}
CompareCrc --> |No| ErrTagCrc["Return FRAME_TAG_CRC_MISMATCH"]
CompareCrc --> |Yes| Valid["Return FRAME_VALID"]
```

**Diagram sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Detailed Component Analysis

### calculateTagCrc(data, length)
Purpose:
- Implements CRC-16/CCITT with polynomial 0x1021 and initial value 0xFFFF
- Processes each byte by shifting into the high byte of the CRC register
- For each bit, performs XOR with polynomial when the MSB is set
- Returns the 1’s complement of the final CRC register

Algorithm highlights:
- Initialization: crc = 0xFFFF
- Per-byte: crc ^= (data[i] << 8)
- Per-bit loop (8 iterations):
  - If MSB set: crc = (crc << 1) ^ 0x1021
  - Else: crc = (crc << 1)
- Finalization: return crc ^ 0xFFFF

Complexity:
- Time: O(8 × N) where N is the number of input bytes
- Space: O(1)

```mermaid
flowchart TD
S(["Entry: data[], length"]) --> Init["crc = 0xFFFF"]
Init --> LoopByte["For each byte i in [0..length-1]"]
LoopByte --> XorHigh["crc ^= (data[i] << 8)"]
XorHigh --> LoopBit["For bit in 0..7"]
LoopBit --> CheckMSB{"crc & 0x8000 ?"}
CheckMSB --> |Yes| Poly["crc = (crc << 1) ^ 0x1021"]
CheckMSB --> |No| Shift["crc = crc << 1"]
Poly --> NextBit["Next bit"]
Shift --> NextBit
NextBit --> |bits done| NextByte["Next byte"]
NextByte --> |more bytes| LoopByte
NextByte --> |done| Finalize["return crc ^ 0xFFFF"]
```

**Diagram sources**
- [main.cpp:465-487](file://src/main.cpp#L465-L487)

**Section sources**
- [main.cpp:465-487](file://src/main.cpp#L465-L487)

### validateInventoryFrame(frame, frameSize, info)
Responsibilities:
- Validates frame structure and type
- Ensures parameter length consistency
- Extracts RSSI, PC, EPC, and received tag CRC
- Computes expected EPC length from PC
- Validates EPC length bounds and parity
- Builds EPC hex string only after passing length checks
- Compares calculated tag CRC with received tag CRC
- Returns FRAME_TAG_CRC_MISMATCH on mismatch

Critical relationships:
- Parameter layout: RSSI(1) + PC(2) + EPC(n) + CRC_tag(2)
- EPC length derived from parameter length minus 5
- PC field bits 15..11 indicate EPC word count; multiply by 2 to get bytes
- Tag CRC covers PC + EPC starting at parameter[1] with length 2 + epcLength

```mermaid
sequenceDiagram
participant Caller as "Caller"
participant Parser as "validateInventoryFrame"
participant Helper as "epcLengthFromPc"
participant CRC as "calculateTagCrc"
Caller->>Parser : validateInventoryFrame(frame, size, info)
Parser->>Parser : parse header/type/cmd/PL
Parser->>Parser : extract RSSI, PC, EPC length
Parser->>Helper : epcLengthFromPc(PC)
Helper-->>Parser : pcEpcLength
Parser->>Parser : validate EPC length bounds and parity
Parser->>Parser : build EPC hex string
Parser->>CRC : calculateTagCrc(&parameter[1], 2+epcLength)
CRC-->>Parser : tagCrcCalculated
Parser->>Parser : read tagCrcReceived from parameter
Parser->>Parser : compare calculated vs received
alt mismatch
Parser-->>Caller : FRAME_TAG_CRC_MISMATCH
else match
Parser-->>Caller : FRAME_VALID
end
```

**Diagram sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)

**Section sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

### Example: CRC Calculation Steps for Sample EPC Data
Note: The following example illustrates the step-by-step process without embedding code. Use these values to trace through calculateTagCrc and validateInventoryFrame.

Example inputs:
- PC = 0x1234
- EPC = 0xDEADBEEFCAFE (6 bytes)
- Input to CRC: PC + EPC = 0x1234DEADBEEFCAFE

Step-by-step:
1. Initialize crc = 0xFFFF
2. Process first byte 0x12:
   - crc ^= 0x12 << 8 → crc = 0xFFFF ^ 0x1200 = 0xEDFF
   - Run 8 bit iterations:
     - Iteration 1: MSB set → crc = (0xEDFF << 1) ^ 0x1021 = 0xDBFE ^ 0x1021 = 0xCBDF
     - Iteration 2: MSB clear → crc = 0x97BE
     - Iteration 3: MSB set → crc = 0x2F7D
     - Iteration 4: MSB clear → crc = 0x5EFB
     - Iteration 5: MSB clear → crc = 0xBDF6
     - Iteration 6: MSB clear → crc = 0x7BEC
     - Iteration 7: MSB clear → crc = 0xF7D8
     - Iteration 8: MSB set → crc = 0x9FA9
3. Continue similarly for remaining bytes 0x34, 0xDE, 0xAD, 0xBE, 0xEF, 0xCA, 0xFE
4. After all bytes, finalize: return crc ^ 0xFFFF

Validation flow:
- computeTagCrc(PC + EPC) yields tagCrcCalculated
- Read tagCrcReceived from parameter[3 + epcLength .. 4 + epcLength]
- If tagCrcCalculated != tagCrcReceived → return FRAME_TAG_CRC_MISMATCH

Boundary notes:
- EPC length must be even and within [2, 62] bytes
- PC-derived length should match frame EPC length; otherwise return FRAME_PC_LENGTH_MISMATCH

**Section sources**
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

### Error Handling Scenarios
Common failure modes and their outcomes:
- Too short frame: FRAME_TOO_SHORT
- Not an inventory notification: FRAME_NOT_INVENTORY
- Parameter length inconsistent with frame size: FRAME_PARAMETER_INVALID
- EPC length out of bounds or odd: FRAME_EPC_LENGTH_INVALID
- PC-derived length does not match frame EPC length: FRAME_PC_LENGTH_MISMATCH
- EPC hex format invalid: FRAME_EPC_FORMAT_INVALID
- Calculated tag CRC differs from received: FRAME_TAG_CRC_MISMATCH

These are returned explicitly by validateInventoryFrame and mapped to human-readable names for diagnostics.

**Section sources**
- [main.cpp:501-532](file://src/main.cpp#L501-L532)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Dependency Analysis
Internal dependencies:
- validateInventoryFrame depends on:
  - epcLengthFromPc for deriving EPC length from PC
  - calculateTagCrc for computing tag CRC over PC + EPC
  - bytesToHex for building EPC string after validation
- calculateTagCrc has no internal dependencies beyond bitwise operations

External dependencies:
- Arduino core types and utilities (uint8_t, uint16_t, size_t)
- Serial I/O for debug output (not part of CRC logic)

Coupling:
- Low coupling between CRC computation and frame parsing; CRC is a pure function
- Strong cohesion within validateInventoryFrame for end-to-end validation

```mermaid
graph LR
V["validateInventoryFrame"] --> C["calculateTagCrc"]
V --> P["epcLengthFromPc"]
V --> H["bytesToHex"]
```

**Diagram sources**
- [main.cpp:419-437](file://src/main.cpp#L419-L437)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

**Section sources**
- [main.cpp:419-437](file://src/main.cpp#L419-L437)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Performance Considerations
Optimization techniques for embedded RFID processing:
- Precomputed lookup table:
  - Replace per-bit loops with a 256-entry table precomputed for CRC-16/CCITT
  - Reduces inner loop from 8 iterations to a constant-time table lookup per byte
  - Trade-off: ~512 bytes ROM/RAM for table vs significant CPU savings
- Unroll loops:
  - Process multiple bytes per iteration to reduce branch overhead
- Avoid unnecessary allocations:
  - Reuse buffers and avoid dynamic memory during hot paths
- Early exits:
  - Validate lengths and parity before computing CRC to avoid wasted work
- Minimize conversions:
  - Defer bytesToHex until after CRC validation to save CPU cycles

These optimizations maintain correctness while improving throughput under high-frequency multi-tag inventory scenarios.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Symptoms and resolutions:
- Frequent FRAME_TAG_CRC_MISMATCH:
  - Verify reader firmware and configuration produce correct tag CRC
  - Ensure PC field is populated; if PC = 0, length comparison is skipped but CRC still required
  - Confirm EPC length parity and bounds
- FRAME_PC_LENGTH_MISMATCH:
  - Reader may send inconsistent PC field; check module settings and calibration
- FRAME_EPC_LENGTH_INVALID:
  - EPC length outside [2, 62] or odd; inspect raw frames via debug dump
- Debugging tips:
  - Enable frame dumps to inspect raw bytes, PC, EPC length, and CRC fields
  - Use verdict names to quickly identify failure categories

**Section sources**
- [main.cpp:501-532](file://src/main.cpp#L501-L532)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Conclusion
The EPC Gen2 tag CRC validation in this project implements a robust CRC-16/CCITT algorithm over PC + EPC data, adhering to the standard’s 1’s complement and MSB-first requirements. The validation pipeline enforces strict structural and semantic checks before comparing the computed and received tag CRC, returning FRAME_TAG_CRC_MISMATCH on any mismatch. With careful attention to PC-derived boundaries and performance optimizations like lookup tables, the solution remains reliable and efficient for embedded RFID applications.

[No sources needed since this section summarizes without analyzing specific files]