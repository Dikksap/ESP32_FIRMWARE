# Inventory Command Handling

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
This document explains the RFID inventory command handling system that supports both single-shot and continuous scanning modes. It covers:
- The SINGLE_INVENTORY command for one-shot tag reading, including its fixed byte sequence and CRC calculation.
- The MULTI_INVENTORY command for continuous scanning with an unlimited cycle count.
- The STOP_MULTI_INVENTORY command to terminate continuous scanning.
- Command state management using serverScanMode, single scan pending flags, and timing controls.
- Execution flow and error handling for requestRFIDScan, startMultiInventory, and stopMultiInventory.
- Integration with MQTT command processing and server-controlled scanning modes.

## Project Structure
The implementation is contained in a single Arduino sketch file that defines protocol constants, frame parsing, MQTT integration, and RFID command control.

```mermaid
graph TB
A["main.cpp<br/>Protocol constants,<br/>frame parser,<br/>MQTT handler,<br/>scan control"] --> B["HardwareSerial RFID(2)<br/>UART communication"]
A --> C["PubSubClient mqtt<br/>MQTT broker"]
A --> D["LCD I2C<br/>Status display"]
A --> E["WiFi client<br/>Network connectivity"]
```

**Diagram sources**
- [main.cpp:117-140](file://src/main.cpp#L117-L140)
- [main.cpp:404-411](file://src/main.cpp#L404-L411)
- [main.cpp:48-48](file://src/main.cpp#L48-L48)

**Section sources**
- [main.cpp:1-140](file://src/main.cpp#L1-L140)

## Core Components
- Protocol constants define header, end byte, types, commands, and precomputed frames for SINGLE_INVENTORY (0x22), MULTI_INVENTORY (0x27), and STOP_MULTI_INVENTORY (0x28).
- Frame validation parses notification inventory frames, validates parameter length, PC/EPC consistency, and tag CRC.
- Server scan mode controls whether the device is idle, running multi-scan, or waiting for a single scan.
- MQTT message handler parses JSON commands and applies them via applyServerCommand.
- Scan control functions send reader commands and manage timing to avoid duplicate sends during active notifications.

Key elements include:
- Fixed command frames and CRC values for reliable UART transmission.
- State variables: serverScanMode, singlePending, singleScanActive, lastReaderFrameTime, singleScanStart.
- Functions: requestRFIDScan, startMultiInventory, stopMultiInventory, applyServerCommand, onMqttMessage.

**Section sources**
- [main.cpp:88-140](file://src/main.cpp#L88-L140)
- [main.cpp:197-211](file://src/main.cpp#L197-L211)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)

## Architecture Overview
The system integrates WiFi, MQTT, and UART to control an EL-UHF-RMT01 RFID reader. Commands are sent over UART; responses and notifications are parsed and published to the MQTT broker. Server-driven scanning toggles between idle, single-shot, and continuous modes.

```mermaid
sequenceDiagram
participant Server as "MQTT Broker"
participant Device as "ESP32 main.cpp"
participant Reader as "EL-UHF-RMT01"
Server->>Device : "commandTopic JSON {mode,single,seq}"
Device->>Device : "onMqttMessage() parse JSON"
Device->>Device : "applyServerCommand(mode,single,seq)"
alt mode == "multi"
Device->>Reader : "MULTI_INVENTORY (0x27)"
loop Continuous until stopped
Reader-->>Device : "Notification inventory (0x02/0x22)"
Device->>Device : "validateInventoryFrame()"
Device->>Server : "publishTelemetry(tag)"
end
Device->>Reader : "STOP_MULTI_INVENTORY (0x28)"
else mode != "multi"
Device->>Device : "singlePending = true"
Device->>Reader : "SINGLE_INVENTORY (0x22)"
Reader-->>Device : "Response or Notification"
Device->>Server : "publishTelemetry(single_done or tag)"
end
```

**Diagram sources**
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

## Detailed Component Analysis

### RFID Protocol Constants and Precomputed Frames
- Header and end bytes define frame boundaries.
- Types distinguish host commands, reader responses, and notifications.
- Commands:
  - 0x22: Single Inventory
  - 0x27: Multi Inventory
  - 0x28: Stop Multi Inventory
  - 0xFF: Error response
- Precomputed frames include correct CRC bytes for each command.

```mermaid
flowchart TD
Start(["Define Protocol"]) --> Header["Header = 0xBB"]
Header --> EndByte["End = 0x7E"]
EndByte --> Types["Type: Host=0x00, Response=0x01, Notification=0x02"]
Types --> Commands["Commands: 0x22, 0x27, 0x28, 0xFF"]
Commands --> Frames["Precompute frames with CRC"]
Frames --> Send["Send via UART"]
```

**Diagram sources**
- [main.cpp:88-140](file://src/main.cpp#L88-L140)

**Section sources**
- [main.cpp:88-140](file://src/main.cpp#L88-L140)

### SINGLE_INVENTORY Command (0x22)
- Purpose: One-shot tag read.
- Fixed byte sequence includes header, type, command, parameter length, parameters, CRC, and end byte.
- CRC is computed by summing relevant bytes and taking the low byte.

Execution flow:
- requestRFIDScan sends the precomputed SINGLE_INVENTORY frame.
- The main loop triggers it when singlePending is set and no scan is active.
- On timeout or error, finishSingleScan publishes a completion event.

```mermaid
sequenceDiagram
participant Loop as "Main Loop"
participant Control as "applyServerCommand"
participant Scanner as "requestRFIDScan"
participant Reader as "RFID Reader"
Control->>Loop : "singlePending = true"
Loop->>Scanner : "requestRFIDScan()"
Scanner->>Reader : "Send SINGLE_INVENTORY (0x22)"
Reader-->>Loop : "Response or Notification"
Loop->>Control : "finishSingleScan() on timeout/error"
```

**Diagram sources**
- [main.cpp:2183-2190](file://src/main.cpp#L2183-L2190)
- [main.cpp:1407-1418](file://src/main.cpp#L1407-L1418)
- [main.cpp:2667-2677](file://src/main.cpp#L2667-L2677)

**Section sources**
- [main.cpp:119-124](file://src/main.cpp#L119-L124)
- [main.cpp:2183-2190](file://src/main.cpp#L2183-L2190)
- [main.cpp:1407-1418](file://src/main.cpp#L1407-L1418)

### MULTI_INVENTORY Command (0x27)
- Purpose: Continuous scanning until explicitly stopped.
- Parameter structure includes command type and cycle count CNT = 0xFFFF for unlimited cycles.
- The reader streams notification frames automatically; the device must not resend the command while notifications are active.

Execution flow:
- startMultiInventory sends the precomputed MULTI_INVENTORY frame.
- lastReaderFrameTime is updated to prevent redundant sends.
- In the main loop, if serverScanMode is SCAN_MULTI and no frames have been received for MULTI_REFRESH_INTERVAL, the command is resent.

```mermaid
flowchart TD
Start(["startMultiInventory"]) --> Send["Send MULTI_INVENTORY (0x27)"]
Send --> Update["Update lastReaderFrameTime"]
Update --> Wait{"No frames for interval?"}
Wait --> |Yes| Resend["Resend MULTI_INVENTORY"]
Wait --> |No| Idle["Wait for notifications"]
Idle --> Receive["Receive notification frames"]
Receive --> Validate["Validate frame and publish telemetry"]
Validate --> Idle
```

**Diagram sources**
- [main.cpp:2194-2208](file://src/main.cpp#L2194-L2208)
- [main.cpp:2651-2665](file://src/main.cpp#L2651-L2665)

**Section sources**
- [main.cpp:126-133](file://src/main.cpp#L126-L133)
- [main.cpp:2194-2208](file://src/main.cpp#L2194-L2208)
- [main.cpp:2651-2665](file://src/main.cpp#L2651-L2665)

### STOP_MULTI_INVENTORY Command (0x28)
- Purpose: Terminate continuous scanning.
- Sends a fixed frame with CRC calculated similarly to other commands.

Execution flow:
- stopMultiInventory sends the STOP_MULTI_INVENTORY frame.
- Called when switching from multi mode to idle or when entering scan mode to ensure no leftover streaming.

```mermaid
sequenceDiagram
participant Control as "applyServerCommand"
participant Stopper as "stopMultiInventory"
participant Reader as "RFID Reader"
Control->>Stopper : "stopMultiInventory()"
Stopper->>Reader : "Send STOP_MULTI_INVENTORY (0x28)"
Reader-->>Control : "Streaming stops"
```

**Diagram sources**
- [main.cpp:2210-2217](file://src/main.cpp#L2210-L2217)
- [main.cpp:1331-1336](file://src/main.cpp#L1331-L1336)

**Section sources**
- [main.cpp:135-140](file://src/main.cpp#L135-L140)
- [main.cpp:2210-2217](file://src/main.cpp#L2210-L2217)

### Command State Management
- serverScanMode enumerates SCAN_IDLE and SCAN_MULTI.
- singlePending indicates a queued single scan request.
- singleScanActive tracks an ongoing single scan.
- Timing controls:
  - SINGLE_SCAN_TIMEOUT for single scan duration.
  - MULTI_REFRESH_INTERVAL to guard against resending multi command during active notifications.
  - lastReaderFrameTime prevents duplicate sends while notifications stream.

State transitions:
- applyServerCommand sets serverScanMode and updates singlePending based on mode.
- Main loop executes single scan when pending and not active.
- Multi mode continuously refreshes unless frames are being received.

```mermaid
stateDiagram-v2
[*] --> Idle
Idle --> Multi : "serverScanMode = SCAN_MULTI"
Idle --> SinglePending : "singlePending = true"
SinglePending --> Active : "singleScanActive = true"
Active --> Idle : "finishSingleScan()"
Multi --> Idle : "applyServerCommand(mode != multi)"
Multi --> Multi : "refresh if idle"
```

**Diagram sources**
- [main.cpp:197-211](file://src/main.cpp#L197-L211)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2651-2677](file://src/main.cpp#L2651-L2677)

**Section sources**
- [main.cpp:197-211](file://src/main.cpp#L197-L211)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2651-2677](file://src/main.cpp#L2651-L2677)

### MQTT Command Processing Integration
- onMqttMessage parses JSON payloads containing mode, single, seq, and optional debug flag.
- applyServerCommand enforces idempotency via seq and commandSynced.
- Mode "multi" starts continuous scanning; any other mode switches to idle and optionally queues a single scan.

```mermaid
sequenceDiagram
participant Broker as "MQTT Broker"
participant Handler as "onMqttMessage"
participant Applier as "applyServerCommand"
participant Scanner as "startMultiInventory / stopMultiInventory"
Broker->>Handler : "commandTopic JSON"
Handler->>Handler : "deserializeJson"
Handler->>Applier : "applyServerCommand(mode,single,seq)"
alt mode == "multi"
Applier->>Scanner : "startMultiInventory()"
else mode != "multi"
Applier->>Scanner : "stopMultiInventory() if was multi"
Applier->>Applier : "singlePending = single"
end
```

**Diagram sources**
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

**Section sources**
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

### Request, Start, and Stop Functions
- requestRFIDScan:
  - Sends SINGLE_INVENTORY frame.
  - Used by main loop when singlePending is set.
- startMultiInventory:
  - Sends MULTI_INVENTORY frame.
  - Updates lastReaderFrameTime to coordinate refresh logic.
- stopMultiInventory:
  - Sends STOP_MULTI_INVENTORY frame.
  - Ensures clean transition out of multi mode.

Error handling:
- No-tag errors trigger finishSingleScan and publish single_done telemetry.
- Invalid frames increment rejection counters and are logged when debugging is enabled.

```mermaid
flowchart TD
Req(["requestRFIDScan"]) --> SendSingle["Send SINGLE_INVENTORY"]
Start(["startMultiInventory"]) --> SendMulti["Send MULTI_INVENTORY"]
Stop(["stopMultiInventory"]) --> SendStop["Send STOP_MULTI_INVENTORY"]
SendSingle --> HandleResp["Handle response/notification"]
SendMulti --> StreamNotif["Stream notifications"]
SendStop --> EndStream["Stop streaming"]
HandleResp --> Publish["Publish telemetry"]
StreamNotif --> Validate["Validate frames"]
Validate --> Publish
```

**Diagram sources**
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)
- [main.cpp:1466-1510](file://src/main.cpp#L1466-L1510)
- [main.cpp:1698-1708](file://src/main.cpp#L1698-L1708)

**Section sources**
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)
- [main.cpp:1466-1510](file://src/main.cpp#L1466-L1510)
- [main.cpp:1698-1708](file://src/main.cpp#L1698-L1708)

## Dependency Analysis
The inventory command handling depends on:
- HardwareSerial for UART communication with the RFID reader.
- PubSubClient for MQTT messaging.
- WiFi for network connectivity.
- LCD for status display.

```mermaid
graph TB
RFID["RFID UART (HardwareSerial)"] --> Parser["Frame Parser"]
Parser --> Validator["Inventory Frame Validator"]
Validator --> Telemetry["publishTelemetry"]
MQTT["PubSubClient"] --> Handler["onMqttMessage"]
Handler --> Applier["applyServerCommand"]
Applier --> Scanner["requestRFIDScan/startMultiInventory/stopMultiInventory"]
Scanner --> RFID
```

**Diagram sources**
- [main.cpp:117-140](file://src/main.cpp#L117-L140)
- [main.cpp:404-411](file://src/main.cpp#L404-L411)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)

**Section sources**
- [main.cpp:117-140](file://src/main.cpp#L117-L140)
- [main.cpp:404-411](file://src/main.cpp#L404-L411)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)

## Performance Considerations
- Frame drain limits prevent blocking the main loop during high-frequency notifications.
- Debug frame dumping is rate-limited to avoid overwhelming Serial output.
- Duplicate EPC filtering reduces redundant MQTT traffic while preserving detection of new tags.
- Timing guards (lastReaderFrameTime, MULTI_REFRESH_INTERVAL) prevent unnecessary command resends.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- No tag detected:
  - Reader returns error code 0x15; finishSingleScan publishes single_done telemetry.
- Invalid frames:
  - Rejection counters increment; verbose logs available when debug is enabled.
- Stuck in multi mode:
  - Ensure stopMultiInventory is called when switching to idle; bufferLength is cleared to discard partial frames.
- MQTT command ignored:
  - Verify JSON payload fields (mode, single, seq); check commandSynced and serverCommandSeq behavior.

**Section sources**
- [main.cpp:1466-1510](file://src/main.cpp#L1466-L1510)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [main.cpp:1331-1336](file://src/main.cpp#L1331-L1336)

## Conclusion
The RFID inventory command handling system provides robust support for both single-shot and continuous scanning modes. It uses well-defined protocol frames with correct CRC calculations, validates incoming frames thoroughly, and integrates seamlessly with MQTT for server-controlled operation. Proper state management and timing controls ensure reliable operation under varying conditions.

[No sources needed since this section summarizes without analyzing specific files]