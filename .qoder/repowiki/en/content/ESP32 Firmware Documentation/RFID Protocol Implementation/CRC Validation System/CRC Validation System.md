# CRC Validation System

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

This document describes the dual-layer CRC validation system implemented in the RFID reader firmware. The system provides robust integrity verification through two complementary mechanisms: frame-level checksums for protocol frames and tag-level CRC-16/CCITT checksums for EPC data, following the EPC Gen2 standard. The implementation ensures data integrity at both the communication layer (frame level) and the application layer (tag data level), providing comprehensive protection against transmission errors and corrupted data.

The system is designed for real-time processing of RFID inventory notifications from the EL-UHF-RMT01 module, with careful attention to performance constraints typical of embedded systems. It includes extensive debugging capabilities and detailed error reporting to facilitate troubleshooting and validation.

## Project Structure

The CRC validation system is implemented within a single comprehensive file that handles all aspects of RFID communication, parsing, and validation. The codebase follows a modular approach with clear separation between different functional areas:

```mermaid
graph TB
subgraph "RFID Communication Layer"
UART[UART Interface]
Parser[Frame Parser]
Buffer[Frame Buffer]
end
subgraph "CRC Validation Layer"
FrameCRC[Frame CRC Calculator]
TagCRC[Tag CRC Calculator]
Validator[Frame Validator]
end
subgraph "Processing Layer"
Processor[Frame Processor]
Telemetry[Telemetry Publisher]
Debug[Debug Reporter]
end
UART --> Parser
Parser --> Buffer
Buffer --> FrameCRC
FrameCRC --> Validator
Buffer --> TagCRC
TagCRC --> Validator
Validator --> Processor
Processor --> Telemetry
Validator --> Debug
```

**Diagram sources**
- [main.cpp:1800-1898](file://src/main.cpp#L1800-L1898)
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

**Section sources**
- [main.cpp:1-100](file://src/main.cpp#L1-L100)

## Core Components

The CRC validation system consists of several key components that work together to ensure data integrity:

### Frame-Level CRC Calculation

The `calculateFrameCRC` function implements a simple sum modulo 256 algorithm for frame integrity verification. This lightweight approach provides basic error detection for protocol frames while maintaining computational efficiency.

### Tag-Level CRC Calculation

The `calculateTagCrc` function implements the CRC-16/CCITT algorithm as required by the EPC Gen2 standard. It uses polynomial 0x1021 with initial value 0xFFFF and produces output in 1's complement format in MSB-first order.

### Frame Validation Engine

The `validateInventoryFrame` function orchestrates the complete validation process, checking frame structure, parameter consistency, EPC format, and both CRC layers.

### Debug and Reporting System

The `dumpFrameReport` function provides comprehensive debugging output including raw frame data, calculated vs received CRC values, and detailed validation status information.

**Section sources**
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

## Architecture Overview

The dual-layer CRC validation system follows a sequential processing pipeline where frame-level validation occurs first during parsing, followed by tag-level validation after EPC extraction. This layered approach ensures that only structurally valid frames proceed to more computationally expensive tag CRC calculations.

```mermaid
sequenceDiagram
participant UART as "UART Interface"
participant Parser as "Frame Parser"
participant FrameCRC as "Frame CRC Calculator"
participant Validator as "Frame Validator"
participant TagCRC as "Tag CRC Calculator"
participant Processor as "Frame Processor"
UART->>Parser : Raw bytes
Parser->>Parser : Extract header & parameters
Parser->>FrameCRC : calculateFrameCRC(data, start, end)
FrameCRC-->>Parser : Frame checksum
Parser->>Parser : Validate end byte
Parser->>Validator : validateInventoryFrame()
Validator->>Validator : Check frame structure
Validator->>TagCRC : calculateTagCrc(PC+EPC)
TagCRC-->>Validator : Tag CRC result
Validator->>Validator : Compare CRC values
Validator-->>Processor : Valid/Invalid verdict
Processor->>Processor : Process validated data
```

**Diagram sources**
- [main.cpp:1861-1887](file://src/main.cpp#L1861-L1887)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Detailed Component Analysis

### Frame-Level CRC Implementation

The frame-level CRC calculation uses a straightforward summation algorithm that computes the sum of all bytes in the frame payload and returns the least significant byte. This approach provides efficient error detection for protocol frames while minimizing computational overhead.

```mermaid
flowchart TD
Start([Function Entry]) --> Init["Initialize total = 0"]
Init --> LoopStart["Loop through bytes from start to end"]
LoopStart --> AddByte["total += data[i]"]
AddByte --> NextByte{"More bytes?"}
NextByte --> |Yes| LoopStart
NextByte --> |No| Modulo["Return total & 0xFF"]
Modulo --> End([Function Exit])
```

**Diagram sources**
- [main.cpp:443-456](file://src/main.cpp#L443-L456)

### Tag-Level CRC Implementation

The tag-level CRC implements the CRC-16/CCITT algorithm with specific parameters required by the EPC Gen2 standard. The algorithm processes data in MSB-first order and applies 1's complement to the final result.

```mermaid
flowchart TD
Start([Function Entry]) --> Init["crc = 0xFFFF"]
Init --> DataLoop["For each byte in data"]
DataLoop --> XORByte["crc ^= (data[i] << 8)"]
XORByte --> BitLoop["Process 8 bits"]
BitLoop --> CheckMSB{"MSB set?"}
CheckMSB --> |Yes| ShiftXor["crc = (crc << 1) ^ 0x1021"]
CheckMSB --> |No| ShiftOnly["crc = crc << 1"]
ShiftXor --> NextBit{"More bits?"}
ShiftOnly --> NextBit
NextBit --> |Yes| BitLoop
NextBit --> |No| Complement["Return crc ^ 0xFFFF"]
Complement --> End([Function Exit])
```

**Diagram sources**
- [main.cpp:465-487](file://src/main.cpp#L465-L487)

### Frame Validation Flow

The frame validation process follows a strict sequence of checks, ensuring data integrity at multiple levels before accepting any RFID tag data.

```mermaid
flowchart TD
Start([Validate Inventory Frame]) --> CheckLength{"Frame length >= minimum?"}
CheckLength --> |No| TooShort["Return FRAME_TOO_SHORT"]
CheckLength --> |Yes| CheckType{"Type = notification<br/>CMD = inventory?"}
CheckType --> |No| NotInventory["Return FRAME_NOT_INVENTORY"]
CheckType --> |Yes| CheckParamLen{"Parameter length consistent?"}
CheckParamLen --> |No| ParamInvalid["Return FRAME_PARAMETER_INVALID"]
CheckParamLen --> |Yes| ParseFields["Parse RSSI, PC, EPC"]
ParseFields --> CalcTagCRC["Calculate tag CRC"]
CalcTagCRC --> CheckEpcLen{"EPC length valid?"}
CheckEpcLen --> |No| EpcInvalid["Return FRAME_EPC_LENGTH_INVALID"]
CheckEpcLen --> |Yes| BuildEpc["Build EPC string"]
BuildEpc --> CheckPcMatch{"PC length matches EPC?"}
CheckPcMatch --> |No| PcMismatch["Return FRAME_PC_LENGTH_MISMATCH"]
CheckPcMatch --> |Yes| CheckEpcFormat{"EPC hex format valid?"}
CheckEpcFormat --> |No| FormatInvalid["Return FRAME_EPC_FORMAT_INVALID"]
CheckEpcFormat --> |Yes| CompareCRC{"Tag CRC match?"}
CompareCRC --> |No| CrcMismatch["Return FRAME_TAG_CRC_MISMATCH"]
CompareCRC --> |Yes| Valid["Return FRAME_VALID"]
```

**Diagram sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

### Error Handling and Debugging

The system provides comprehensive error handling with detailed diagnostic information. When CRC mismatches occur, the system logs both the received and calculated CRC values, along with alternative CRC calculations for troubleshooting different CRC conventions.

**Section sources**
- [main.cpp:1544-1583](file://src/main.cpp#L1544-L1583)

## Dependency Analysis

The CRC validation system has well-defined dependencies between its components:

```mermaid
graph LR
CalculateFrameCRC[calculateFrameCRC] --> ValidateInventoryFrame[validateInventoryFrame]
CalculateTagCrc[calculateTagCrc] --> ValidateInventoryFrame
ValidateInventoryFrame --> ProcessFrame[processFrame]
DumpFrameReport[dumpFrameReport] --> ValidateInventoryFrame
BytesToHex[bytesToHex] --> ValidateInventoryFrame
BytesToHex --> DumpFrameReport
ValidateInventoryFrame --> FrameVerdict[FrameVerdict enum]
ValidateInventoryFrame --> InventoryFrame[InventoryFrame struct]
```

**Diagram sources**
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

The system maintains low coupling between components while ensuring clear data flow and error propagation throughout the validation pipeline.

**Section sources**
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Performance Considerations

The CRC validation system is optimized for real-time embedded processing with several performance considerations:

### Computational Efficiency

- **Frame CRC**: Simple O(n) summation algorithm with minimal overhead
- **Tag CRC**: Optimized bit-by-bit processing with early termination opportunities
- **Memory Usage**: Minimal temporary storage with reusable buffers

### Processing Pipeline Optimization

- **Early Rejection**: Invalid frames are rejected before expensive tag CRC calculations
- **Rate Limiting**: Debug output is rate-limited to prevent system stalls during high-frequency multi-inventory modes
- **Buffer Management**: Efficient buffer handling prevents memory fragmentation

### Real-Time Constraints

- **Non-blocking Design**: CRC calculations complete quickly enough to maintain real-time responsiveness
- **Interrupt Safety**: All operations are safe to call from interrupt contexts
- **Predictable Timing**: Consistent execution time regardless of input data patterns

## Troubleshooting Guide

### Common CRC Mismatch Scenarios

When encountering CRC validation failures, the system provides detailed diagnostic information to help identify the root cause:

#### Frame-Level CRC Failures

Frame-level CRC mismatches typically indicate:
- Corrupted data during UART transmission
- Incorrect baud rate configuration
- Protocol version incompatibility

#### Tag-Level CRC Failures

Tag-level CRC mismatches may result from:
- EPC data corruption during tag reading
- Incompatible tag generation methods
- Different CRC implementations between reader and tags

### Debug Output Interpretation

The debug system provides structured output showing:
- Raw frame data in hexadecimal format
- Calculated vs received CRC values for both layers
- Detailed field-by-field validation status
- Alternative CRC calculations for troubleshooting

### Diagnostic Commands

The system supports runtime debugging through MQTT commands that can enable/disable frame dumping and adjust logging verbosity for different operational scenarios.

**Section sources**
- [main.cpp:706-843](file://src/main.cpp#L706-L843)
- [main.cpp:1544-1583](file://src/main.cpp#L1544-L1583)

## Conclusion

The dual-layer CRC validation system provides comprehensive data integrity protection for RFID inventory processing. By implementing both frame-level and tag-level checksums, the system ensures robust error detection at multiple levels of the communication stack. The design balances computational efficiency with thorough validation, making it suitable for real-time embedded applications.

The system's modular architecture allows for easy maintenance and extension, while the extensive debugging capabilities facilitate troubleshooting and validation of the CRC algorithms. The implementation follows established standards (EPC Gen2) while providing flexibility for different hardware configurations and operational requirements.

Key strengths of this implementation include:
- **Comprehensive Validation**: Two-layer CRC protection ensures data integrity
- **Performance Optimization**: Efficient algorithms suitable for embedded systems
- **Extensive Debugging**: Detailed diagnostic output for troubleshooting
- **Standards Compliance**: Follows EPC Gen2 specifications for tag CRC calculation
- **Robust Error Handling**: Clear error codes and recovery mechanisms