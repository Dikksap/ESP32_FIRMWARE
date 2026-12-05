# EPC Extraction and Parsing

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
This document explains how the system extracts and parses Electronic Product Code (EPC) data from RFID inventory notifications. It focuses on the InventoryFrame structure, PC-derived EPC length calculation, hexadecimal conversion, validation rules, CRC verification, and integration with the frame validation pipeline. The goal is to make the parsing logic clear for both developers and non-technical readers.

## Project Structure
The EPC extraction and parsing logic lives in a single Arduino sketch file that handles:
- Low-level byte-to-hex conversion
- Tag CRC computation
- Inventory notification parsing and validation
- Debug reporting and telemetry publishing

```mermaid
graph TB
A["RFID Reader UART"] --> B["parseRFIDBuffer()"]
B --> C["processFrame()"]
C --> D["validateInventoryFrame()"]
D --> E["epcLengthFromPc()"]
D --> F["bytesToHex()"]
D --> G["calculateTagCrc()"]
D --> H["isValidEpcHex()"]
C --> I["dumpFrameReport()"]
C --> J["publishTelemetry()"]
```

[No sources needed since this diagram shows conceptual workflow, not actual code structure]

## Core Components
- InventoryFrame: Holds parsed fields including RSSI, PC word, EPC length, PC-derived EPC length, tag CRC values, and the extracted EPC string.
- epcLengthFromPc(): Computes expected EPC length from PC bits 15–11 as word count multiplied by two bytes.
- bytesToHex(): Converts raw EPC bytes into an uppercase hexadecimal string.
- isValidEpcHex(): Validates EPC string format (even length, hexadecimal characters).
- calculateTagCrc(): Computes CRC-16/CCITT over PC + EPC and compares with received tag CRC.
- validateInventoryFrame(): Orchestrates all checks and returns a FrameVerdict.

Key constants:
- Minimum EPC length: 2 bytes
- Maximum EPC length: 62 bytes
- Even-length requirement enforced before building EPC string

**Section sources**
- [main.cpp:419-437](file://src/main.cpp#L419-L437)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:551-580](file://src/main.cpp#L551-L580)
- [main.cpp:582-595](file://src/main.cpp#L582-L595)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Architecture Overview
The parser receives a complete inventory notification frame and validates it step-by-step. Only frames returning FRAME_VALID proceed to deduplication and MQTT telemetry.

```mermaid
sequenceDiagram
participant UART as "UART Buffer"
participant Parser as "processFrame()"
participant Validator as "validateInventoryFrame()"
participant Helper as "epcLengthFromPc()/bytesToHex()/calculateTagCrc()"
participant Reporter as "dumpFrameReport()"
participant Telemetry as "publishTelemetry()"
UART->>Parser : "frame, frameSize"
Parser->>Validator : "validate(frame, frameSize, info)"
Validator->>Helper : "epcLengthFromPc(pc)"
Validator->>Helper : "calculateTagCrc(PC+EPC)"
Validator->>Helper : "bytesToHex(EPC bytes)"
Validator-->>Parser : "FrameVerdict, info"
Parser->>Reporter : "debug dump"
alt "FRAME_VALID"
Parser->>Telemetry : "publish validated EPC, RSSI, PC, raw"
else "Rejected"
Parser->>Reporter : "log rejection reason"
end
```

**Diagram sources**
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:419-437](file://src/main.cpp#L419-L437)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:551-580](file://src/main.cpp#L551-L580)

## Detailed Component Analysis

### InventoryFrame Structure
InventoryFrame stores the result of parsing one inventory notification:
- parsed: Indicates whether the frame was successfully mapped to an inventory notification.
- rssi: Received signal strength indicator byte.
- pc: Product Class word (16-bit).
- epcLength: Actual EPC length derived from parameter length minus fixed overhead.
- pcEpcLength: Expected EPC length computed from PC bits 15–11.
- tagCrcReceived: Tag CRC sent by the reader.
- tagCrcCalculated: Tag CRC computed over PC + EPC.
- epc: Extracted EPC as an uppercase hexadecimal string.

```mermaid
classDiagram
class InventoryFrame {
+bool parsed
+uint8_t rssi
+uint16_t pc
+size_t epcLength
+size_t pcEpcLength
+uint16_t tagCrcReceived
+uint16_t tagCrcCalculated
+String epc
}
```

**Diagram sources**
- [main.cpp:582-595](file://src/main.cpp#L582-L595)

**Section sources**
- [main.cpp:582-595](file://src/main.cpp#L582-L595)

### epcLengthFromPc Function
Purpose:
- Extracts EPC length from PC bits 15–11.
- Interprets the value as number of 16-bit words; multiplies by two to get bytes.
- Returns zero when PC does not populate a valid length (e.g., PC = 0), which signals that the reader did not set PC.

Behavior:
- Shifts PC right by 11 and masks lower 5 bits to obtain word count.
- Multiplies by two to convert words to bytes.

Integration:
- Called during validation to compute pcEpcLength for comparison against epcLength.
- When pcEpcLength is below minimum or equals zero, the mismatch check is skipped so PC=0 does not cause false failures.

Complexity:
- O(1) time and space.

**Section sources**
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:677-686](file://src/main.cpp#L677-L686)

### bytesToHex Conversion Function
Purpose:
- Converts raw EPC bytes to an uppercase hexadecimal string representation used for display and telemetry.

Behavior:
- Iterates over input bytes.
- Emits two hex digits per byte using a lookup table.
- Reserves output buffer size to avoid repeated reallocations.

Complexity:
- O(n) time where n is the number of bytes.
- O(n) space for the resulting string.

Usage:
- Builds the EPC string after length and bounds checks pass.
- Also used for debug dumps of full frames.

**Section sources**
- [main.cpp:419-437](file://src/main.cpp#L419-L437)
- [main.cpp:675-675](file://src/main.cpp#L675-L675)

### EPC Validation Rules
Rules enforced by the validation pipeline:
- Minimum length: At least 2 bytes.
- Maximum length: No more than 62 bytes.
- Even-length requirement: Length must be divisible by two.
- Hexadecimal format: All characters must be valid hexadecimal digits (0–9, A–F).

Additional checks:
- Parameter length consistency with frame size.
- Tag CRC match between received and calculated values.
- PC-derived length vs actual length comparison, with special handling for PC=0.

Flowchart of validation steps:

```mermaid
flowchart TD
Start(["Start validateInventoryFrame"]) --> CheckOverhead["Check frame overhead and type/command"]
CheckOverhead --> PLConsistent{"Parameter length consistent?"}
PLConsistent --> |No| RejectPL["Return FRAME_PARAMETER_INVALID"]
PLConsistent --> |Yes| ComputeEpcLen["Compute epcLength = PL - 5"]
ComputeEpcLen --> Bounds{"2 <= epcLength <= 62 and even?"}
Bounds --> |No| RejectLen["Return FRAME_EPC_LENGTH_INVALID"]
Bounds --> |Yes| BuildEpc["Build EPC via bytesToHex()"]
BuildEpc --> Pcmatch{"pcEpcLength >= min and != epcLength?"}
Pcmatch --> |Yes| RejectPc["Return FRAME_PC_LENGTH_MISMATCH"]
Pcmatch --> |No| HexValid{"isValidEpcHex(epc)?"}
HexValid --> |No| RejectHex["Return FRAME_EPC_FORMAT_INVALID"]
HexValid --> |Yes| CrcCheck{"tagCrcCalculated == tagCrcReceived?"}
CrcCheck --> |No| RejectCrc["Return FRAME_TAG_CRC_MISMATCH"]
CrcCheck --> |Yes| Accept["Return FRAME_VALID"]
```

**Diagram sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:556-580](file://src/main.cpp#L556-L580)

**Section sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:556-580](file://src/main.cpp#L556-L580)

### Relationship Between PC Field and Actual EPC Length
- PC bits 15–11 encode the EPC length in 16-bit words. Multiplying by two yields the expected byte length.
- If PC = 0, the reader did not populate the PC field. In this case, the code treats pcEpcLength as unusable for comparison and skips the mismatch check rather than rejecting the frame.
- For non-zero PC, if pcEpcLength differs from the actual epcLength, the frame is rejected with a PC length mismatch verdict.

Practical implications:
- Frames with PC = 0 can still be accepted if they satisfy other checks (bounds, even length, hex format, CRC).
- Frames with populated PC must agree with the actual EPC length.

**Section sources**
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:677-686](file://src/main.cpp#L677-L686)

### Error Handling and Integration With the Frame Validation Pipeline
Error handling strategy:
- Early returns with descriptive FrameVerdict codes for each failure mode.
- Verdict names are human-readable for debugging.
- Rejected frames increment rejection counters and optionally log details such as EPC and CRC values.

Integration points:
- processFrame() calls validateInventoryFrame() and routes results to either telemetry or rejection logging.
- dumpFrameReport() prints raw frame, parsed fields, and verdict for diagnostics.
- publishTelemetry() only receives validated EPC, RSSI, PC, and raw frame when verdict is FRAME_VALID.

```mermaid
sequenceDiagram
participant Caller as "processFrame()"
participant Validator as "validateInventoryFrame()"
participant Verdict as "FrameVerdict"
participant Logger as "dumpFrameReport()"
participant Pub as "publishTelemetry()"
Caller->>Validator : "Validate frame"
Validator-->>Caller : "Verdict + InventoryFrame"
Caller->>Logger : "Debug report"
alt "Verdict == FRAME_VALID"
Caller->>Pub : "Publish telemetry"
else "Other verdict"
Caller->>Logger : "Log rejection reason"
end
```

**Diagram sources**
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

**Section sources**
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

## Dependency Analysis
Key dependencies within the parsing module:
- validateInventoryFrame() depends on:
  - epcLengthFromPc()
  - bytesToHex()
  - calculateTagCrc()
  - isValidEpcHex()
- processFrame() orchestrates validation and dispatches to debug/reporting and telemetry.

Coupling and cohesion:
- High cohesion around inventory notification parsing.
- Low coupling through explicit FrameVerdict return values and structured InventoryFrame.

Potential circular dependencies:
- None observed; functions are unidirectional helpers called by the validator.

External integration points:
- Serial debug output via dumpFrameReport().
- MQTT telemetry via publishTelemetry().

```mermaid
graph LR
V["validateInventoryFrame()"] --> L["epcLengthFromPc()"]
V --> H["bytesToHex()"]
V --> C["calculateTagCrc()"]
V --> X["isValidEpcHex()"]
P["processFrame()"] --> V
P --> R["dumpFrameReport()"]
P --> T["publishTelemetry()"]
```

**Diagram sources**
- [main.cpp:419-437](file://src/main.cpp#L419-L437)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:551-580](file://src/main.cpp#L551-L580)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)

**Section sources**
- [main.cpp:419-437](file://src/main.cpp#L419-L437)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:551-580](file://src/main.cpp#L551-L580)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)

## Performance Considerations
- epcLengthFromPc() is constant-time and avoids allocations.
- bytesToHex() pre-reserves string capacity to reduce memory churn.
- Validation short-circuits on early failures to minimize work.
- Tag CRC computation is linear in EPC length but bounded by maximum 62 bytes.
- Debug dumping is rate-limited to prevent blocking the main loop under high throughput.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common rejection reasons and their meanings:
- FRAME_TOO_SHORT: Frame smaller than header plus minimal overhead.
- FRAME_NOT_INVENTORY: Type or command is not an inventory notification.
- FRAME_PARAMETER_INVALID: Parameter length inconsistent with frame size or too small.
- FRAME_EPC_LENGTH_INVALID: EPC length outside 2–62 bytes or odd.
- FRAME_PC_LENGTH_MISMATCH: PC-derived length differs from actual EPC length (only when PC indicates a valid length).
- FRAME_EPC_FORMAT_INVALID: EPC string contains invalid hexadecimal characters or has wrong length.
- FRAME_TAG_CRC_MISMATCH: Computed tag CRC does not match received tag CRC.

Diagnostic tips:
- Enable debug frame dumps to inspect raw bytes, parsed fields, and verdict.
- Compare tagCrcReceived and tagCrcCalculated to identify CRC issues.
- Verify PC value; PC = 0 means reader did not populate PC, so PC-based length cannot be used for comparison.

**Section sources**
- [main.cpp:501-532](file://src/main.cpp#L501-L532)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

## Conclusion
The EPC extraction and parsing system enforces strict validation rules to ensure data integrity. It derives EPC length from the PC field when available, falls back gracefully when PC is not populated, and verifies both format and CRC. The modular design separates concerns across helper functions and a central validator, making the pipeline robust and easy to diagnose.

[No sources needed since this section summarizes without analyzing specific files]