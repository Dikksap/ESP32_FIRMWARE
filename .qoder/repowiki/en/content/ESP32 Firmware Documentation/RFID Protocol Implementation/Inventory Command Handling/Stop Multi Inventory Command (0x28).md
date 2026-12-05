# Stop Multi Inventory Command (0x28)

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [server.js](file://server.js)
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
This document explains the Stop Multi Inventory command (0x28) implementation that terminates continuous scanning initiated by the multi-inventory command. It covers the command frame structure, execution flow, state transitions from SCAN_MULTI to SCAN_IDLE, cleanup and resource release, integration with server command processing and MQTT handling, coordination with the main application state machine, error handling for edge cases, timeout management, and expected system behavior after execution.

## Project Structure
The Stop Multi Inventory feature is implemented primarily in the ESP32 firmware file and coordinated with a Node.js server that publishes commands via MQTT.

```mermaid
graph TB
subgraph "ESP32 Firmware"
A["main.cpp<br/>RFID protocol, scan modes,<br/>MQTT handler, loop"]
end
subgraph "Node.js Server"
B["server.js<br/>Dashboard API,<br/>MQTT publish"]
end
C["MQTT Broker"]
B --> |publish cmd| C
C --> |subscribe cmd| A
A --> |UART frames| D["EL-UHF-RMT01 Reader"]
```

**Diagram sources**
- [main.cpp:90-140](file://src/main.cpp#L90-L140)
- [main.cpp:1294-1400](file://src/main.cpp#L1294-L1400)
- [main.cpp:2194-2217](file://src/main.cpp#L2194-L2217)
- [server.js:1003-1037](file://server.js#L1003-L1037)

**Section sources**
- [main.cpp:90-140](file://src/main.cpp#L90-L140)
- [main.cpp:1294-1400](file://src/main.cpp#L1294-L1400)
- [main.cpp:2194-2217](file://src/main.cpp#L2194-L2217)
- [server.js:1003-1037](file://server.js#L1003-L1037)

## Core Components
- RFID protocol constants and STOP_MULTI_INVENTORY frame definition
- stopMultiInventory() function that sends the stop command
- applyServerCommand() which transitions states and calls stopMultiInventory() when switching from multi to idle
- onMqttMessage() which parses incoming commands and delegates to applyServerCommand()
- sendReaderCommand() which writes the command bytes to UART and logs results
- Main loop logic that manages multi-inventory refresh timing and single-scan timeouts

Key responsibilities:
- Construct and transmit the correct 0x28 frame
- Ensure SCAN_MULTI transitions to SCAN_IDLE safely
- Clear buffers and reset reader activity timestamps
- Coordinate with MQTT and dashboard server

**Section sources**
- [main.cpp:90-140](file://src/main.cpp#L90-L140)
- [main.cpp:1294-1400](file://src/main.cpp#L1294-L1400)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)
- [main.cpp:2194-2217](file://src/main.cpp#L2194-L2217)
- [main.cpp:2651-2708](file://src/main.cpp#L2651-L2708)

## Architecture Overview
The Stop Multi Inventory command is part of a server-driven control flow:

- The dashboard server publishes a command payload {"mode":"idle","single":false,"seq":N} over MQTT.
- The ESP32 receives it via onMqttMessage(), validates JSON, and calls applyServerCommand().
- applyServerCommand() detects a transition from SCAN_MULTI to idle, sets serverScanMode = SCAN_IDLE, clears pending flags, and calls stopMultiInventory().
- stopMultiInventory() sends the STOP_MULTI_INVENTORY frame (0x28) to the reader via sendReaderCommand().
- The main loop stops sending new multi-inventory commands once serverScanMode is not SCAN_MULTI; existing notifications are still processed until the reader stops.

```mermaid
sequenceDiagram
participant UI as "Dashboard UI"
participant Srv as "server.js"
participant MQTT as "MQTT Broker"
participant ESP as "ESP32 main.cpp"
participant Rdr as "EL-UHF-RMT01"
UI->>Srv : POST /api/control {mode : "idle", seq : N}
Srv->>MQTT : publish cmd topic {mode : "idle", single : false, seq : N}
MQTT-->>ESP : onMqttMessage(topic,payload)
ESP->>ESP : applyServerCommand(mode="idle", single=false, seq=N)
ESP->>ESP : serverScanMode=SCAN_IDLE
ESP->>Rdr : stopMultiInventory() -> sendReaderCommand(STOP_MULTI_INVENTORY)
Note over ESP,Rdr : Frame 0xBB 0x00 0x28 0x00 0x00 0x28 0x7E sent
ESP-->>Srv : heartbeat/telemetry updates
```

**Diagram sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [main.cpp:1351-1400](file://src/main.cpp#L1351-L1400)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2194-2217](file://src/main.cpp#L2194-L2217)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)

## Detailed Component Analysis

### Command Frame Structure (0x28)
The STOP_MULTI_INVENTORY frame follows the EL-UHF-RMT01 protocol:

- Header: 0xBB
- Type: 0x00 (host command)
- Command: 0x28 (stop multi inventory)
- Parameter Length: 0x00
- CRC: calculated over type+cmd+pl fields; equals 0x28 for this frame
- End byte: 0x7E

The constant array defines the exact byte sequence used by stopMultiInventory().

```mermaid
flowchart TD
Start(["Stop Multi Inventory"]) --> Build["Build frame:<br/>Header=0xBB<br/>Type=0x00<br/>Cmd=0x28<br/>PL=0x00"]
Build --> CRC["Compute CRC over Type..PL<br/>Result=0x28"]
CRC --> Append["Append CRC=0x28 and End=0x7E"]
Append --> Send["sendReaderCommand(frame)"]
Send --> Done(["Done"])
```

**Diagram sources**
- [main.cpp:135-140](file://src/main.cpp#L135-L140)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)

**Section sources**
- [main.cpp:90-140](file://src/main.cpp#L90-L140)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)

### stopMultiInventory() Execution Flow
- Invokes sendReaderCommand() with the precomputed STOP_MULTI_INVENTORY frame.
- sendReaderCommand() writes bytes to UART, flushes TX, and returns success/failure based on written length.
- No explicit state change occurs inside stopMultiInventory(); state transitions are handled by applyServerCommand() and the main loop.

```mermaid
flowchart TD
Entry(["stopMultiInventory()"]) --> Call["sendReaderCommand(STOP_MULTI_INVENTORY)"]
Call --> Write["RFID.write(bytes)"]
Write --> Flush["RFID.flush()"]
Flush --> Check{"written == length?"}
Check --> |Yes| Log["Log success and return true"]
Check --> |No| Err["Log failure and return false"]
Log --> Exit(["Exit"])
Err --> Exit
```

**Diagram sources**
- [main.cpp:2194-2217](file://src/main.cpp#L2194-L2217)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)

**Section sources**
- [main.cpp:2194-2217](file://src/main.cpp#L2194-L2217)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)

### State Transition: SCAN_MULTI to SCAN_IDLE
When the server issues an idle command while the device is in SCAN_MULTI:

- applyServerCommand() records wasMulti = true.
- Sets serverScanMode = SCAN_IDLE and clears singlePending/singleScanActive.
- Calls stopMultiInventory() to halt the reader’s notification stream.
- Clears bufferLength to discard any partial or leftover data.

```mermaid
stateDiagram-v2
[*] --> SCAN_IDLE
SCAN_IDLE --> SCAN_MULTI : "applyServerCommand(mode='multi')"
SCAN_MULTI --> SCAN_IDLE : "applyServerCommand(mode='idle')<br/>stopMultiInventory()<br/>bufferLength=0"
SCAN_IDLE --> SCAN_IDLE : "single scan path"
```

**Diagram sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

**Section sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

### Integration with Server Command Processing and MQTT
- onMqttMessage() parses JSON and extracts mode, single, and seq fields.
- Delegates to applyServerCommand() with parsed values.
- If mode is "idle" and previously in SCAN_MULTI, the transition triggers stopMultiInventory() and buffer cleanup.

```mermaid
sequenceDiagram
participant MQTT as "onMqttMessage()"
participant Parser as "JSON parse"
participant Cmd as "applyServerCommand()"
participant Stop as "stopMultiInventory()"
MQTT->>Parser : deserializeJson(payload)
Parser-->>MQTT : mode, single, seq
MQTT->>Cmd : applyServerCommand(mode,single,seq)
Cmd->>Cmd : if wasMulti => set SCAN_IDLE
Cmd->>Stop : stopMultiInventory()
Stop-->>Cmd : sendReaderCommand(STOP_MULTI_INVENTORY)
```

**Diagram sources**
- [main.cpp:1351-1400](file://src/main.cpp#L1351-L1400)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

**Section sources**
- [main.cpp:1351-1400](file://src/main.cpp#L1351-L1400)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

### Coordination with Main Application State Machine
- In the main loop, when serverScanMode == SCAN_MULTI, the code periodically re-sends the multi-inventory command only if no reader frames have been received within MULTI_REFRESH_INTERVAL.
- When serverScanMode becomes SCAN_IDLE, the loop stops scheduling new multi-inventory commands.
- Single-scan paths use separate flags and timeouts, unaffected by stopMultiInventory().

```mermaid
flowchart TD
LoopStart(["loop()"]) --> Read["readRFID()"]
Read --> ModeCheck{"serverScanMode == SCAN_MULTI?"}
ModeCheck --> |Yes| Refresh{"millis()-lastReaderFrameTime >= MULTI_REFRESH_INTERVAL?"}
Refresh --> |Yes| StartMulti["startMultiInventory()"]
Refresh --> |No| Skip["skip"]
ModeCheck --> |No| SingleCheck{"singlePending && !singleScanActive?"}
SingleCheck --> |Yes| DoSingle["requestRFIDScan()"]
SingleCheck --> |No| Idle["no action"]
StartMulti --> Stats["stats/heartbeat/WiFi checks"]
Skip --> Stats
DoSingle --> Stats
Idle --> Stats
```

**Diagram sources**
- [main.cpp:2651-2708](file://src/main.cpp#L2651-L2708)

**Section sources**
- [main.cpp:2651-2708](file://src/main.cpp#L2651-L2708)

### Error Handling and Edge Cases
- Sending failures: sendReaderCommand() logs a failure message when written bytes differ from expected length and returns false.
- Stopping when not in multi-inventory mode: applyServerCommand() guards against redundant work by checking wasMulti before calling stopMultiInventory().
- Buffer cleanup: when transitioning out of SCAN_MULTI, bufferLength is cleared to avoid stale data being misinterpreted.
- Timeout management:
  - Multi-inventory refresh uses lastReaderFrameTime and MULTI_REFRESH_INTERVAL to avoid flooding the reader during active notification streams.
  - Single-scan timeout uses SINGLE_SCAN_TIMEOUT and finishSingleScan() to ensure completion even without tags.

```mermaid
flowchart TD
Start(["Transition to IDLE"]) --> WasMulti{"wasMulti?"}
WasMulti --> |Yes| Stop["stopMultiInventory()"]
Stop --> ClearBuf["bufferLength = 0"]
WasMulti --> |No| Skip["no-op"]
ClearBuf --> End(["State updated"])
Skip --> End
```

**Diagram sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)

**Section sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)
- [main.cpp:2651-2708](file://src/main.cpp#L2651-L2708)

### Examples of Command Invocation Patterns and Expected Behavior
- Dashboard initiates multi scan:
  - Server publishes {"mode":"multi","single":false,"seq":N}.
  - Device sets SCAN_MULTI and starts continuous notifications.
- Dashboard switches to idle:
  - Server publishes {"mode":"idle","single":false,"seq":N+1}.
  - Device transitions to SCAN_IDLE, calls stopMultiInventory(), clears buffer, and stops scheduling further multi-inventory commands.
- Expected behavior after execution:
  - Reader stops streaming notifications.
  - No new multi-inventory commands are sent by the loop.
  - Telemetry and heartbeat continue normally.
  - Single-scan operations remain independent and can be started separately.

[No sources needed since this section summarizes behavior patterns already analyzed above]

## Dependency Analysis
- stopMultiInventory() depends on:
  - STOP_MULTI_INVENTORY frame constant
  - sendReaderCommand() for UART transmission
- applyServerCommand() depends on:
  - serverScanMode state
  - stopMultiInventory()
  - bufferLength cleanup
- onMqttMessage() depends on:
  - JSON parsing
  - applyServerCommand()
- Main loop depends on:
  - serverScanMode
  - lastReaderFrameTime and MULTI_REFRESH_INTERVAL
  - single-scan flags and timeouts

```mermaid
graph LR
Stop["stopMultiInventory()"] --> Frame["STOP_MULTI_INVENTORY[]"]
Stop --> Send["sendReaderCommand()"]
Apply["applyServerCommand()"] --> Stop
Apply --> State["serverScanMode"]
Mqtt["onMqttMessage()"] --> Apply
Loop["loop()"] --> State
Loop --> Timer["lastReaderFrameTime + MULTI_REFRESH_INTERVAL"]
```

**Diagram sources**
- [main.cpp:135-140](file://src/main.cpp#L135-L140)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:1351-1400](file://src/main.cpp#L1351-L1400)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)
- [main.cpp:2651-2708](file://src/main.cpp#L2651-L2708)

**Section sources**
- [main.cpp:135-140](file://src/main.cpp#L135-L140)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:1351-1400](file://src/main.cpp#L1351-L1400)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)
- [main.cpp:2651-2708](file://src/main.cpp#L2651-L2708)

## Performance Considerations
- Avoids flooding the reader by only resending multi-inventory when no frames are received within MULTI_REFRESH_INTERVAL.
- Uses a drain limit and buffer size to prevent blocking the main loop under high notification rates.
- Debug frame dumping is rate-limited to reduce overhead.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Stop command not taking effect:
  - Verify serverScanMode is SCAN_MULTI before issuing idle; applyServerCommand() only calls stopMultiInventory() when wasMulti is true.
  - Confirm sendReaderCommand() reports success; check Serial logs for write length mismatches.
- Stale data after stopping:
  - Ensure bufferLength is cleared when transitioning out of SCAN_MULTI; verify applyServerCommand() path is executed.
- Unexpected re-entry into multi-inventory:
  - Confirm the main loop does not schedule startMultiInventory() when serverScanMode != SCAN_MULTI.
  - Validate lastReaderFrameTime updates occur on valid frames; otherwise, the refresh timer may trigger a resend.

**Section sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:1972-2002](file://src/main.cpp#L1972-L2002)
- [main.cpp:2651-2708](file://src/main.cpp#L2651-L2708)

## Conclusion
The Stop Multi Inventory command (0x28) cleanly halts continuous scanning by transmitting a well-formed protocol frame and coordinating state transitions through applyServerCommand(). It integrates seamlessly with MQTT command handling and the main loop’s timing mechanisms, ensuring robust resource cleanup and predictable behavior across edge cases such as stopping when not in multi-inventory mode and managing timeouts for both multi and single scans.

[No sources needed since this section summarizes without analyzing specific files]