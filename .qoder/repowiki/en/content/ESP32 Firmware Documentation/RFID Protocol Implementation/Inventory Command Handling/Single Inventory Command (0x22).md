# Single Inventory Command (0x22)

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
This document explains the Single Inventory command implementation for the EL-UHF-RMT01 RFID reader. The focus is on the fixed byte sequence for command 0x22, one-shot tag reading behavior, requestRFIDScan() execution flow, buffer and UART handling, timeout logic with SINGLE_SCAN_TIMEOUT, MQTT telemetry integration, and coordination with the main scan loop. Practical examples describe how the command is invoked and what responses are expected.

## Project Structure
The implementation lives in a single Arduino sketch:
- src/main.cpp contains all RFID protocol constants, frame parsing, MQTT publishing, and the scanning workflow.

```mermaid
graph TB
A["src/main.cpp"] --> B["RFID Protocol Constants<br/>Header, Type, CMD, Frame Overhead"]
A --> C["SINGLE_INVENTORY Byte Array"]
A --> D["requestRFIDScan()"]
A --> E["sendReaderCommand()"]
A --> F["readRFID() / parseRFIDBuffer()"]
A --> G["processFrame()"]
A --> H["validateInventoryFrame()"]
A --> I["publishTelemetry()"]
A --> J["applyServerCommand()"]
A --> K["loop() Scan Coordination"]
```

**Diagram sources**
- [main.cpp:88-140](file://src/main.cpp#L88-L140)
- [main.cpp:119-124](file://src/main.cpp#L119-L124)
- [main.cpp:2183-2190](file://src/main.cpp#L2183-L2190)
- [main.cpp:1972-2020](file://src/main.cpp#L1972-L2020)
- [main.cpp:1437-1720](file://src/main.cpp#L1437-L1720)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)

**Section sources**
- [main.cpp:88-140](file://src/main.cpp#L88-L140)
- [main.cpp:119-124](file://src/main.cpp#L119-L124)

## Core Components
- Fixed command frame for Single Inventory (0x22):
  - Header: 0xBB
  - Type: 0x00 (host command)
  - Command: 0x22
  - Parameter Length: 0x00
  - CRC: 0x22
  - End: 0x7E
- SINGLE_INVENTORY constant defines this exact byte sequence.
- requestRFIDScan() sends the precomputed frame to the reader via sendReaderCommand().
- readRFID() drains the hardware RX buffer and parses frames into processFrame().
- processFrame() handles error responses and inventory notifications.
- validateInventoryFrame() validates RSSI, PC, EPC length, format, and tag CRC.
- publishTelemetry() publishes validated tags or lifecycle events to MQTT.
- applyServerCommand() transitions between idle, single, and multi modes based on server commands.
- loop() coordinates pending single scans, timeouts, and mode refresh.

**Section sources**
- [main.cpp:88-140](file://src/main.cpp#L88-L140)
- [main.cpp:119-124](file://src/main.cpp#L119-L124)
- [main.cpp:2183-2190](file://src/main.cpp#L2183-L2190)
- [main.cpp:1437-1720](file://src/main.cpp#L1437-L1720)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)

## Architecture Overview
The Single Inventory flow starts from an MQTT command that sets singlePending=true. The main loop then triggers requestRFIDScan(), which transmits the fixed 0x22 frame. The reader responds either with an error response (no tag) or an inventory notification. Valid notifications are published as telemetry; otherwise, the scan ends by timeout or error.

```mermaid
sequenceDiagram
participant Server as "MQTT Broker"
participant App as "ESP32 Application"
participant Reader as "EL-UHF-RMT01"
participant MQTT as "PubSubClient"
Server->>App : {"mode" : "idle","single" : true,"seq" : N}
App->>App : applyServerCommand()<br/>set singlePending=true
App->>App : loop() detects singlePending
App->>App : resetEpcFilter(), set singleScanActive=true
App->>Reader : sendReaderCommand(SINGLE_INVENTORY)
alt Error Response (No Tag)
Reader-->>App : Type=0x01, CMD=0xFF, Code=0x15
App->>App : finishSingleScan()
App->>MQTT : publishTelemetry(event="single_done")
else Inventory Notification
Reader-->>App : Type=0x02, CMD=0x22, RSSI/PC/EPC/CRC
App->>App : validateInventoryFrame()
alt Valid
App->>MQTT : publishTelemetry(event="tag")
App->>App : singleScanActive=false
else Invalid
App->>App : reject frame, continue waiting
end
end
Note over App : If no result within SINGLE_SCAN_TIMEOUT,<br/>finishSingleScan() is called
```

**Diagram sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2667-2677](file://src/main.cpp#L2667-L2677)
- [main.cpp:2183-2190](file://src/main.cpp#L2183-L2190)
- [main.cpp:1437-1720](file://src/main.cpp#L1437-L1720)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1407-1418](file://src/main.cpp#L1407-L1418)
- [main.cpp:2701-2708](file://src/main.cpp#L2701-L2708)

## Detailed Component Analysis

### Fixed Byte Sequence for Single Inventory (0x22)
- Header: 0xBB
- Type: 0x00 (host command)
- Command: 0x22
- Parameter Length: 0x00
- CRC: 0x22
- End: 0x7E

These bytes are defined in the SINGLE_INVENTORY array and used directly when sending the command.

```mermaid
flowchart TD
Start(["Build Command"]) --> Header["Header = 0xBB"]
Header --> Type["Type = 0x00"]
Type --> Cmd["Command = 0x22"]
Cmd --> PL["Parameter Length = 0x00"]
PL --> CRC["CRC = 0x22"]
CRC --> End["End = 0x7E"]
End --> Send["Transmit Frame"]
```

**Diagram sources**
- [main.cpp:119-124](file://src/main.cpp#L119-L124)

**Section sources**
- [main.cpp:119-124](file://src/main.cpp#L119-L124)

### requestRFIDScan() Execution Flow
- requestRFIDScan() calls sendReaderCommand() with the SINGLE_INVENTORY array and its size.
- sendReaderCommand() writes the frame to the HardwareSerial instance configured for the RFID module.
- After transmission, the main loop waits for reader responses until a valid tag is received or the timeout expires.

```mermaid
sequenceDiagram
participant Loop as "loop()"
participant API as "requestRFIDScan()"
participant UART as "sendReaderCommand()"
participant HW as "HardwareSerial RFID(2)"
Loop->>API : requestRFIDScan()
API->>UART : sendReaderCommand(SINGLE_INVENTORY, sizeof(SINGLE_INVENTORY), label)
UART->>HW : write(frame)
HW-->>UART : bytes sent
UART-->>Loop : return
```

**Diagram sources**
- [main.cpp:2183-2190](file://src/main.cpp#L2183-L2190)
- [main.cpp:1972-2020](file://src/main.cpp#L1972-L2020)

**Section sources**
- [main.cpp:2183-2190](file://src/main.cpp#L2183-L2190)
- [main.cpp:1972-2020](file://src/main.cpp#L1972-L2020)

### Buffer Management and UART Transmission
- Hardware RX buffer is increased before begin() to avoid dropping bytes during heavy MQTT/LCD workloads.
- readRFID() drains up to a per-call limit to keep the main loop responsive.
- Frames are accumulated into frameBuffer[] and parsed once header, end byte, and checksum are verified.

Key behaviors:
- setRxBufferSize(RFID_UART_RX_BUFFER) ensures enough space for incoming frames.
- RFID_DRAIN_LIMIT caps bytes processed per call to prevent blocking.
- parseRFIDBuffer() validates header/end/checksum and forwards complete frames to processFrame().

**Section sources**
- [main.cpp:78-86](file://src/main.cpp#L78-L86)
- [main.cpp:2549-2556](file://src/main.cpp#L2549-L2556)
- [main.cpp:1437-1450](file://src/main.cpp#L1437-L1450)

### Response Handling and Validation
- processFrame() distinguishes error responses and inventory notifications.
- For error type 0x01 with command 0xFF and code 0x15, it indicates no tag detected.
- For notification type 0x02 with command 0x22, validateInventoryFrame() checks:
  - Parameter length consistency
  - Minimum parameter size
  - RSSI, PC, EPC length bounds
  - EPC hex format
  - Tag CRC match
- On valid tag, publishTelemetry() publishes event "tag", updates last fields, and clears singleScanActive.
- On invalid frame, counters increment and debug logs may be emitted.

```mermaid
flowchart TD
In(["processFrame()"]) --> CheckType{"Type=0x01 & CMD=0xFF?"}
CheckType --> |Yes| ErrorCode{"Code=0x15?"}
ErrorCode --> |Yes| Finish["finishSingleScan()"]
ErrorCode --> |No| LogErr["Log error code"]
CheckType --> |No| IsInv{"Type=0x02 & CMD=0x22?"}
IsInv --> |Yes| Validate["validateInventoryFrame()"]
Validate --> Valid{"Valid?"}
Valid --> |Yes| Publish["publishTelemetry(event='tag')"]
Publish --> Clear["singleScanActive=false"]
Valid --> |No| Reject["frameRejectedTotal++"]
IsInv --> |No| Other["Other frame handled"]
```

**Diagram sources**
- [main.cpp:1437-1720](file://src/main.cpp#L1437-L1720)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

**Section sources**
- [main.cpp:1437-1720](file://src/main.cpp#L1437-L1720)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

### Timeout Handling with SINGLE_SCAN_TIMEOUT
- singleScanStart is set when a single scan begins.
- Each loop iteration checks if millis() - singleScanStart >= SINGLE_SCAN_TIMEOUT (2500 ms).
- If exceeded, finishSingleScan() is called, clearing singleScanActive and publishing event "single_done".
- An early exit also occurs if the reader returns error code 0x15 (no tag).

```mermaid
stateDiagram-v2
[*] --> Idle
Idle --> Active : "singlePending && !singleScanActive"
Active --> Published : "valid tag received"
Active --> Done : "error 0x15 or timeout"
Published --> Idle : "singleScanActive=false"
Done --> Idle : "singleScanActive=false"
```

**Diagram sources**
- [main.cpp:2667-2677](file://src/main.cpp#L2667-L2677)
- [main.cpp:2701-2708](file://src/main.cpp#L2701-L2708)
- [main.cpp:1407-1418](file://src/main.cpp#L1407-L1418)
- [main.cpp:1490-1492](file://src/main.cpp#L1490-L1492)

**Section sources**
- [main.cpp:173](file://src/main.cpp#L173)
- [main.cpp:2667-2677](file://src/main.cpp#L2667-L2677)
- [main.cpp:2701-2708](file://src/main.cpp#L2701-L2708)
- [main.cpp:1407-1418](file://src/main.cpp#L1407-L1418)
- [main.cpp:1490-1492](file://src/main.cpp#L1490-L1492)

### Integration with MQTT Telemetry Publishing
- publishTelemetry() builds a JSON payload including device info, counter, rfid, rssi, pc, raw frame, event, scan mode, cmdSeq, and uptime.
- It checks WiFi and MQTT connectivity, serializes JSON, and publishes to telemetryTopic.
- Events include "tag" for valid detections and "single_done"/"heartbeat" for lifecycle status.

```mermaid
flowchart TD
Start(["publishTelemetry(epc,rssi,pc,raw,event)"]) --> Wifi{"WiFi connected?"}
Wifi --> |No| Fail1["serverStatus=WIFI OFFLINE"]
Wifi --> |Yes| MqttConn{"mqtt.connected()?"}
MqttConn --> |No| Fail2["serverStatus=BROKER OFFLINE"]
MqttConn --> |Yes| Build["Build JSON doc"]
Build --> Serialize["serializeJson(payload)"]
Serialize --> Pub{"mqtt.publish()"}
Pub --> |Success| Ok["serverStatus=MQTT SENT"]
Pub --> |Fail| Fail3["serverStatus=PUBLISH FAILED"]
```

**Diagram sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

**Section sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

### Coordination with Main Scan Loop
- enterScanMode() initializes state: SCAN_IDLE, singlePending=false, singleScanActive=false.
- loop() performs:
  - readRFID()
  - updateLCD()
  - heartbeat
  - mqttLoop()
  - Multi-mode refresh if SCAN_MULTI
  - Single-scan trigger when singlePending && !singleScanActive
  - Timeout check for SINGLE_SCAN_TIMEOUT
  - WiFi check and setup button handling

```mermaid
flowchart TD
LStart(["loop()"]) --> Read["readRFID()"]
Read --> LCD["updateLCD()"]
LCD --> HB{"Heartbeat interval?"}
HB --> |Yes| Heartbeat["sendHeartbeat()"]
HB --> |No| MQTT["mqttLoop()"]
Heartbeat --> MQTT
MQTT --> Mode{"serverScanMode == SCAN_MULTI?"}
Mode --> |Yes| Multi["startMultiInventory() if idle"]
Mode --> |No| SingleCheck{"singlePending && !singleScanActive?"}
SingleCheck --> |Yes| Trigger["resetEpcFilter()<br/>singleScanActive=true<br/>requestRFIDScan()"]
SingleCheck --> |No| Timeout["Timeout check"]
Multi --> Timeout
Timeout --> WiFi["checkWiFi()"]
WiFi --> Button["checkSetupButton()"]
Button --> LStart
```

**Diagram sources**
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)

**Section sources**
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)

### Practical Examples

#### Command Invocation
- Server sends MQTT command:
  - Topic: <base>/<deviceId>/cmd
  - Payload: {"mode":"idle","single":true,"seq":N}
- Application applies command via applyServerCommand(), sets singlePending=true.
- Main loop triggers requestRFIDScan(), which sends SINGLE_INVENTORY frame.

Expected outcomes:
- If a tag is detected:
  - Event "tag" published with epc, rssi, pc, raw frame.
  - singleScanActive cleared immediately after successful publish.
- If no tag detected:
  - Error response 0x15 triggers finishSingleScan().
  - Event "single_done" published.
- If timeout reached:
  - finishSingleScan() called due to SINGLE_SCAN_TIMEOUT.
  - Event "single_done" published.

#### Expected Response Formats
- Error response:
  - Type: 0x01
  - Command: 0xFF
  - Parameter: 0x15 (no tag)
- Inventory notification:
  - Type: 0x02
  - Command: 0x22
  - Parameters: RSSI(1), PC(2), EPC(n), Tag CRC(2)
  - Frame checksum and end byte validated by parser.

**Section sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2667-2677](file://src/main.cpp#L2667-L2677)
- [main.cpp:1437-1720](file://src/main.cpp#L1437-L1720)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1407-1418](file://src/main.cpp#L1407-L1418)
- [main.cpp:2701-2708](file://src/main.cpp#L2701-L2708)

## Dependency Analysis
The Single Inventory feature depends on several components:
- Protocol constants define frame structure and command codes.
- SINGLE_INVENTORY provides the exact byte sequence.
- requestRFIDScan() depends on sendReaderCommand() and HardwareSerial.
- readRFID() and parseRFIDBuffer() depend on buffer management and checksum validation.
- processFrame() depends on validateInventoryFrame() and publishTelemetry().
- applyServerCommand() controls mode transitions and interacts with start/stop multi-inventory.
- loop() orchestrates timing, timeouts, and state transitions.

```mermaid
graph LR
Const["Protocol Constants"] --> SI["SINGLE_INVENTORY"]
SI --> Req["requestRFIDScan()"]
Req --> Send["sendReaderCommand()"]
Send --> HW["HardwareSerial RFID(2)"]
HW --> Read["readRFID()"]
Read --> Parse["parseRFIDBuffer()"]
Parse --> Proc["processFrame()"]
Proc --> Val["validateInventoryFrame()"]
Proc --> Pub["publishTelemetry()"]
AppCmd["applyServerCommand()"] --> Mode["serverScanMode"]
Mode --> Loop["loop()"]
Loop --> Req
Loop --> Timeout["SINGLE_SCAN_TIMEOUT"]
```

**Diagram sources**
- [main.cpp:88-140](file://src/main.cpp#L88-L140)
- [main.cpp:119-124](file://src/main.cpp#L119-L124)
- [main.cpp:2183-2190](file://src/main.cpp#L2183-L2190)
- [main.cpp:1972-2020](file://src/main.cpp#L1972-L2020)
- [main.cpp:1437-1720](file://src/main.cpp#L1437-L1720)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)

**Section sources**
- [main.cpp:88-140](file://src/main.cpp#L88-L140)
- [main.cpp:119-124](file://src/main.cpp#L119-L124)
- [main.cpp:2183-2190](file://src/main.cpp#L2183-L2190)
- [main.cpp:1972-2020](file://src/main.cpp#L1972-L2020)
- [main.cpp:1437-1720](file://src/main.cpp#L1437-L1720)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)

## Performance Considerations
- Increased RX buffer prevents dropped bytes under high load.
- Per-call drain limit keeps the main loop responsive for MQTT and LCD tasks.
- Debug frame dumping is rate-limited to avoid blocking during multi-inventory streams.
- Duplicate EPC filtering reduces redundant MQTT traffic while preserving detection accuracy.
- Timeouts ensure single scans do not hang indefinitely.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and diagnostics:
- No tag detected:
  - Reader returns error response with code 0x15.
  - finishSingleScan() publishes "single_done".
- Invalid frames:
  - Frame rejected reasons include bad end byte, bad checksum, too short, not inventory, invalid parameter length, invalid EPC length, PC mismatch, invalid EPC format, tag CRC mismatch.
  - Logs include verdict name and optional EPC and CRC values.
- MQTT failures:
  - WiFi offline or broker offline states are reported.
  - Payload serialization or publish failures update serverStatus accordingly.
- Timeout:
  - If no valid tag arrives within 2500 ms, finishSingleScan() is triggered.

**Section sources**
- [main.cpp:1474-1507](file://src/main.cpp#L1474-L1507)
- [main.cpp:1540-1583](file://src/main.cpp#L1540-L1583)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1407-1418](file://src/main.cpp#L1407-L1418)
- [main.cpp:2701-2708](file://src/main.cpp#L2701-L2708)

## Conclusion
The Single Inventory command (0x22) is implemented as a fixed byte sequence that triggers a one-shot tag read. The workflow integrates UART transmission, robust frame validation, MQTT telemetry, and clear timeout handling. By coordinating with the main scan loop and applying server commands, the system reliably reports tags or completion events, ensuring predictable behavior even under network or hardware constraints.

[No sources needed since this section summarizes without analyzing specific files]