# RFID Protocol Implementation

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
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
This document explains the RFID protocol implementation for the EL-UHF-RMT01 module. It covers the frame format, inventory command handling (single and multi-inventory), stop command, frame parsing with buffer management, CRC validation at both frame and tag levels, EPC extraction from PC field, RSSI handling, data validation rules, error handling, timeout management, and debugging capabilities. The implementation runs on an ESP32 using Arduino framework and communicates with the reader over UART2.

## Project Structure
The project is a small embedded application with:
- A single main firmware file implementing WiFi, MQTT, LCD, and RFID communication.
- Configuration structures and NVS persistence helpers.
- PlatformIO configuration for dependencies and board.

```mermaid
graph TB
subgraph "ESP32 Firmware"
A["main.cpp<br/>RFID parser, commands, MQTT, LCD"]
B["app_config.h/.cpp<br/>Config structure + NVS"]
C["platformio.ini<br/>Dependencies & board"]
end
subgraph "External"
D["EL-UHF-RMT01 Reader<br/>UART2 115200 8N1"]
E["MQTT Broker"]
F["LCD I2C"]
end
A --> D
A --> E
A --> F
B --> A
C --> A
```

**Diagram sources**
- [main.cpp:1-120](file://src/main.cpp#L1-L120)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

**Section sources**
- [main.cpp:1-120](file://src/main.cpp#L1-L120)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Core Components
- Frame constants and protocol definitions: header, type, command codes, parameter length limits, overhead, and EPC length bounds.
- Inventory commands: single inventory (0x22), multi-inventory (0x27), and stop multi-inventory (0x28).
- Frame parser: byte-by-byte accumulation, synchronization to header, PL-based assembly, end-byte and frame CRC checks, then dispatch to processor.
- Inventory validator: RSSI, PC, EPC extraction, tag CRC verification, and strict validation rules.
- Command sending and module probe: GET_MODULE_INFO (0x03) to verify UART wiring and baud rate.
- Telemetry publishing via MQTT with deduplication and statistics.

Key constants and enums are defined near the top of the main file, including:
- Header and end bytes
- Type codes: host command, response, notification
- Commands: inventory, multi-inventory, stop multi, error
- Parameter length limits and minimums
- EPC min/max lengths per EPC Class 1 Gen2

**Section sources**
- [main.cpp:88-148](file://src/main.cpp#L88-L148)
- [main.cpp:119-148](file://src/main.cpp#L119-L148)

## Architecture Overview
The system integrates three subsystems:
- RFID UART interface and protocol stack
- MQTT client for telemetry and remote control
- LCD display for local status

```mermaid
sequenceDiagram
participant Reader as "EL-UHF-RMT01"
participant UART as "HardwareSerial(2)"
participant Parser as "parseRFIDBuffer()"
participant Validator as "validateInventoryFrame()"
participant Processor as "processFrame()"
participant MQTT as "PubSubClient"
Note over Reader : Sends notifications (type=0x02, cmd=0x22)
Reader-->>UART : Bytes arrive
UART-->>Parser : readRFID() accumulates into frameBuffer
Parser->>Parser : Sync to header, check type, compute expected length
Parser->>Parser : Validate end byte and frame CRC
Parser->>Processor : processFrame(frame, size)
Processor->>Validator : validateInventoryFrame()
Validator-->>Processor : InventoryFrame or verdict
alt Valid
Processor->>MQTT : publishTelemetry(epc,rssi,pc,raw,event)
else Invalid
Processor->>Processor : reject and log
end
```

**Diagram sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

## Detailed Component Analysis

### Frame Format Specification
The EL-UHF-RMT01 uses a fixed framing scheme:
- Header: 0xBB
- Type: 0x00 host command, 0x01 response, 0x02 notification
- Command: varies by type
- Parameter Length (PL): 2 bytes big-endian
- Parameters: variable length
- CRC: 1 byte checksum over Type..last parameter
- End byte: 0x7E

Total overhead without parameters is 7 bytes (header + type + cmd + PL + CRC + end).

For inventory notifications:
- Type = 0x02, Command = 0x22
- Parameters include RSSI (1 byte), PC (2 bytes), EPC (n bytes), Tag CRC (2 bytes)
- PL = 1 + 2 + n + 2 = n + 5

```mermaid
flowchart TD
Start(["Start"]) --> H["Header 0xBB"]
H --> T["Type (host/response/notification)"]
T --> C["Command"]
C --> PL["Parameter Length (2B BE)"]
PL --> P["Parameters (RSSI/PC/EPC/CRC-tag)"]
P --> FC["Frame CRC (1B)"]
FC --> E["End Byte 0x7E"]
E --> End(["Frame Complete"])
```

**Diagram sources**
- [main.cpp:88-116](file://src/main.cpp#L88-L116)
- [main.cpp:493-499](file://src/main.cpp#L493-L499)

**Section sources**
- [main.cpp:88-116](file://src/main.cpp#L88-L116)
- [main.cpp:493-499](file://src/main.cpp#L493-L499)

### Inventory Command Handling
- Single inventory (0x22): one-shot scan; the reader returns a single notification if a tag is found within the timeout window.
- Multi-inventory (0x27): continuous stream of notifications until stopped.
- Stop multi-inventory (0x28): halts the continuous stream.

Commands are prebuilt frames sent via UART. The code also supports server-driven modes via MQTT:
- Mode "multi": start continuous scanning
- Mode "idle" with optional single flag: stop continuous scanning and optionally perform a single scan

```mermaid
sequenceDiagram
participant Server as "Server/MQTT"
participant App as "applyServerCommand()"
participant Reader as "EL-UHF-RMT01"
Server->>App : {"mode" : "multi","seq" : N}
App->>Reader : send MULTI_INVENTORY (0x27)
loop Until STOP
Reader-->>App : Notification frames (0x02/0x22)
end
Server->>App : {"mode" : "idle","seq" : M}
App->>Reader : send STOP_MULTI_INVENTORY (0x28)
```

**Diagram sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)

**Section sources**
- [main.cpp:119-148](file://src/main.cpp#L119-L148)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)

### Frame Parsing Algorithm and Buffer Management
The parser implements robust buffer management:
- Accumulate bytes into a fixed-size buffer with a drain limit per call to keep the main loop responsive.
- Synchronize to header 0xBB.
- Validate type against known values.
- Compute expected frame length from PL and ensure buffer has enough bytes.
- Validate end byte and frame CRC before accepting the frame.
- On rejection, discard one byte and continue searching for next valid frame.

```mermaid
flowchart TD
A["readRFID()<br/>drain UART into frameBuffer"] --> B{"bufferLength >= 5?"}
B -- No --> Z["Return"]
B -- Yes --> C{"frameBuffer[0] == 0xBB ?"}
C -- No --> D["removeBufferBytes(1)"] --> B
C -- Yes --> E{"Type in {0x00,0x01,0x02} ?"}
E -- No --> D --> B
E -- Yes --> F["PL = (frame[3]<<8)|frame[4]"]
F --> G{"PL <= MAX_PL ?"}
G -- No --> H["reportParserRejection('PL out of range')"] --> D --> B
G -- Yes --> I["expected = OVERHEAD + PL"]
I --> J{"bufferLength < expected ?"}
J -- Yes --> K["Return (wait more bytes)"]
J -- No --> L{"frame[end] == 0x7E ?"}
L -- No --> M["dumpFrameReport(BAD_END_BYTE)"] --> N["reportParserRejection('bad end byte')"] --> D --> B
L -- Yes --> O{"CRC(Type..param) == frame[crc] ?"}
O -- No --> P["dumpFrameReport(BAD_CRC)"] --> Q["reportParserRejection('bad CRC')"] --> D --> B
O -- Yes --> R["processFrame(frame, expected)"] --> S["removeBufferBytes(expected)"] --> B
```

**Diagram sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

**Section sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

### CRC Validation
Two levels of CRC are implemented:
- Frame-level CRC: sum of bytes from Type through last parameter, LSB only. Used by the parser to accept/reject frames.
- Tag-level CRC: CCITT CRC-16 (poly 0x1021, init 0xFFFF), computed over PC + EPC, with 1’s complement result MSB-first. Used to validate EPC integrity.

```mermaid
flowchart TD
Start(["Tag CRC Check"]) --> Data["Data = PC(2B) + EPC(nB)"]
Data --> Calc["calculateTagCrc(Data)"]
Calc --> Received["Read Tag CRC from frame"]
Received --> Compare{"Calculated == Received ?"}
Compare -- Yes --> OK["Accept EPC"]
Compare -- No --> Reject["Reject frame (TAG CRC MISMATCH)"]
```

**Diagram sources**
- [main.cpp:443-456](file://src/main.cpp#L443-L456)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:653-663](file://src/main.cpp#L653-L663)
- [main.cpp:692-694](file://src/main.cpp#L692-L694)

**Section sources**
- [main.cpp:443-456](file://src/main.cpp#L443-L456)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:653-663](file://src/main.cpp#L653-L663)
- [main.cpp:692-694](file://src/main.cpp#L692-L694)

### EPC Extraction and PC Field Handling
- EPC length is derived from PL minus fixed fields (RSSI + PC + Tag CRC).
- PC word encodes EPC length in words (bits 15..11); convert to bytes by multiplying by 2.
- If PC indicates zero length, comparison is skipped (reader did not fill PC).
- EPC must be even-length hex string within allowed bounds (2..62 bytes).
- Final EPC is built only after all validations pass.

```mermaid
flowchart TD
Start(["Parse Parameters"]) --> RSSI["RSSI = param[0]"]
RSSI --> PC["PC = (param[1]<<8)|param[2]"]
PC --> LEN["epcLength = PL - 5"]
LEN --> MINMAX{"MIN_EPC <= epcLength <= MAX_EPC and even?"}
MINMAX -- No --> REJ["Reject: EPC LENGTH INVALID"]
MINMAX -- Yes --> HEX["Build EPC hex from param[3..3+epcLength-1]"]
HEX --> PCLEN["pcEpcLength = epcLengthFromPc(PC)"]
PCLEN --> CMP{"pcEpcLength >= MIN && pcEpcLength != epcLength ?"}
CMP -- Yes --> REJ2["Reject: PC LENGTH MISMATCH"]
CMP -- No --> TAGCRC["Validate Tag CRC"]
TAGCRC --> PASS["Valid EPC"]
```

**Diagram sources**
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:643-697](file://src/main.cpp#L643-L697)

**Section sources**
- [main.cpp:551-554](file://src/main.cpp#L551-L554)
- [main.cpp:643-697](file://src/main.cpp#L643-L697)

### RSSI Signal Strength Handling
- RSSI is a single byte immediately following PL in the parameter block.
- It is stored and published alongside EPC and PC.
- Displayed on LCD and included in telemetry payload.

**Section sources**
- [main.cpp:647-649](file://src/main.cpp#L647-L649)
- [main.cpp:1587-1594](file://src/main.cpp#L1587-L1594)
- [main.cpp:1698-1704](file://src/main.cpp#L1698-L1704)

### Data Validation Rules
Strict validation ensures only trustworthy EPCs are published:
- Minimum frame size
- Type and command match inventory notification
- PL consistency with actual frame size
- Minimum parameter length covering RSSI, PC, minimal EPC, and tag CRC
- EPC length within EPC Class 1 Gen2 bounds and even
- PC-derived EPC length matches actual EPC length when PC is non-zero
- Hex format validation of EPC
- Tag CRC match

```mermaid
flowchart TD
VStart(["validateInventoryFrame"]) --> Size{"frameSize >= OVERHEAD ?"}
Size -- No --> TooShort["FRAME_TOO_SHORT"]
Size -- Yes --> TypeCmd{"Type==NOTIFICATION && Cmd==INVENTORY ?"}
TypeCmd -- No --> NotInv["FRAME_NOT_INVENTORY"]
TypeCmd -- Yes --> PLCheck{"PL + OVERHEAD == frameSize ?"}
PLCheck -- No --> BadPL["FRAME_PARAMETER_INVALID"]
PLCheck -- Yes --> MinParam{"PL >= min(RSSI+PC+EPCmin+CRC) ?"}
MinParam -- No --> BadPL2["FRAME_PARAMETER_INVALID"]
MinParam -- Yes --> EpcLen{"EpcLen in [MIN..MAX] and even ?"}
EpcLen -- No --> BadEpc["FRAME_EPC_LENGTH_INVALID"]
EpcLen -- Yes --> Pcmatch{"PC length matches EpcLen (if PC!=0) ?"}
Pcmatch -- No --> Pcmismatch["FRAME_PC_LENGTH_MISMATCH"]
Pcmatch -- Yes --> HexFmt{"EPC is valid hex ?"}
HexFmt -- No --> BadHex["FRAME_EPC_FORMAT_INVALID"]
HexFmt -- Yes --> TagCRC{"Tag CRC matches ?"}
TagCRC -- No --> TagCRCFail["FRAME_TAG_CRC_MISMATCH"]
TagCRC -- Yes --> Valid["FRAME_VALID"]
```

**Diagram sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

**Section sources**
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

### Error Handling and Debugging
- Malformed frames are rejected with descriptive reasons and counters.
- Parser logs rejections with throttled output to avoid flooding.
- Optional debug dump prints raw frame, type, command, PL, RSSI, PC, EPC, and both frame and tag CRCs.
- Module probe verifies UART wiring and baud rate by sending GET_MODULE_INFO (0x03) and validating response.

```mermaid
flowchart TD
Probe["probeReaderModule()"] --> Send["sendReaderCommand(GET_MODULE_INFO)"]
Send --> Wait["Wait up to PROBE_TIMEOUT for response"]
Wait --> Scan{"Find valid frame in buffer?"}
Scan -- No --> Warn["Warn: no response; check baud/pins/power"]
Scan -- Yes --> Parse["Extract version info"]
Parse --> Done["Success"]
```

**Diagram sources**
- [main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)

**Section sources**
- [main.cpp:1764-1785](file://src/main.cpp#L1764-L1785)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)
- [main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)

### Timeout Management
- Single scan timeout: if no tag arrives within SINGLE_SCAN_TIMEOUT, finishSingleScan publishes a completion event.
- Multi-inventory refresh: if no frames received for MULTI_REFRESH_INTERVAL, resend 0x27 to keep streaming alive.
- Probe timeout: waits up to RFID_PROBE_TIMEOUT for module response.

**Section sources**
- [main.cpp:169-181](file://src/main.cpp#L169-L181)
- [main.cpp:2651-2665](file://src/main.cpp#L2651-L2665)
- [main.cpp:2699-2708](file://src/main.cpp#L2699-L2708)
- [main.cpp:2033-2053](file://src/main.cpp#L2033-L2053)

## Dependency Analysis
The RFID protocol logic depends on:
- HardwareSerial for UART2 communication
- PubSubClient for MQTT
- ArduinoJson for payload serialization
- LiquidCrystal_I2C for LCD display
- Preferences/NVS for config persistence

```mermaid
graph LR
RFID["RFID Protocol Stack<br/>main.cpp"] --> HW["HardwareSerial(2)"]
RFID --> MQTT["PubSubClient"]
RFID --> JSON["ArduinoJson"]
RFID --> LCD["LiquidCrystal_I2C"]
Config["AppConfig + NVS<br/>app_config.*"] --> RFID
PIO["platformio.ini"] --> Build["Build System"]
Build --> RFID
```

**Diagram sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Performance Considerations
- UART RX buffer increased to prevent byte loss during heavy processing.
- Drain limit per readRFID() call keeps main loop responsive for MQTT/LCD tasks.
- Debug dumps are rate-limited to avoid blocking during high-throughput multi-inventory mode.
- EPC duplicate filter reduces redundant MQTT traffic while preserving new tags after TTL.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and diagnostics:
- No module response: check baud rate (115200 8N1), TX/RX wiring, and power supply.
- Repeated parser rejections: inspect debug dumps for bad end byte or frame CRC mismatch.
- Tag CRC mismatches: verify tag CRC calculation and consider alternative CRC convention logging provided.
- Single scan never completes: ensure SINGLE_SCAN_TIMEOUT behavior and that notifications are arriving.
- Multi-inventory stalls: confirm MULTI_REFRESH_INTERVAL resends 0x27 when idle.

Useful logs:
- Parser rejection counts and reasons
- Frame accepted vs rejected totals
- Unique validated EPC history count
- Raw frame dumps when debug enabled

**Section sources**
- [main.cpp:1764-1785](file://src/main.cpp#L1764-L1785)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)
- [main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)

## Conclusion
The implementation provides a robust, validated pipeline for reading EL-UHF-RMT01 inventory frames. It enforces strict frame and tag integrity checks, handles both single and continuous scanning modes, and exposes results via MQTT with deduplication and statistics. The design balances performance and reliability through careful buffer management, timeouts, and diagnostic tools.