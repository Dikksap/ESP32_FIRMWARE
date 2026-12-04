# WiFi Connection Management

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
This document explains the WiFi connection management system implemented for the ESP32-based RFID monitoring device. It focuses on:
- Establishing a station (STA) mode connection using hardcoded SSID and password
- A 20-second connection timeout with status monitoring and IP address retrieval
- Periodic connectivity checks every 5 seconds with automatic reconnection
- Error handling, serial debugging output, and integration with the main loop
- Configuration constants, state management, and troubleshooting steps

## Project Structure
The WiFi logic is implemented within the main sketch file. The relevant sections include:
- WiFi configuration constants (SSID, password, server URL)
- connectWiFi() to establish STA mode connections
- checkWiFi() for periodic connectivity checks and reconnection
- Integration points in setup() and loop()

```mermaid
graph TB
A["main.cpp"] --> B["connectWiFi()<br/>Establishes STA mode<br/>Timeout 20s<br/>Logs IP"]
A --> C["checkWiFi()<br/>Every 5s<br/>Reconnect if disconnected"]
A --> D["setup()<br/>Calls connectWiFi()<br/>Initializes timers"]
A --> E["loop()<br/>Periodically calls checkWiFi()<br/>Heartbeat & scanning"]
```

**Diagram sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Core Components
- WiFi configuration constants:
  - SSID and password are defined as global constants used by connectWiFi().
  - Server URL constant is used for HTTP requests after successful connection.
- connectWiFi():
  - Sets ESP32 to STA mode.
  - Attempts connection with a 20-second timeout.
  - Prints progress dots during connection attempts.
  - On success, prints “Connected” and the assigned IP address.
  - On failure, logs that connection was not established.
- checkWiFi():
  - Runs every 5 seconds based on lastWiFiCheck timestamp.
  - If not connected, triggers WiFi.reconnect() and logs the attempt.
- Integration:
  - setup() initializes serial, LCD, RFID UART, calls connectWiFi(), and sets up timer baselines.
  - loop() periodically invokes checkWiFi() alongside heartbeat and RFID scanning tasks.

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Architecture Overview
The WiFi subsystem integrates with the rest of the application through simple function calls and shared global state.

```mermaid
sequenceDiagram
participant MCU as "ESP32"
participant WiFi as "WiFi Library"
participant Serial as "Serial Monitor"
participant App as "Application Loop"
Note over MCU : Boot
MCU->>App : setup()
App->>MCU : connectWiFi()
MCU->>WiFi : setMode(STA), begin(SSID, PASS)
WiFi-->>MCU : status changes
MCU->>Serial : print progress dots
alt Connected within 20s
MCU->>Serial : print "Connected" + localIP()
else Timeout
MCU->>Serial : print "Not connected"
end
loop Every 5s
App->>MCU : checkWiFi()
MCU->>WiFi : status()
alt Not connected
MCU->>WiFi : reconnect()
MCU->>Serial : print "Disconnected, retrying"
end
end
```

**Diagram sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Detailed Component Analysis

### connectWiFi()
Purpose:
- Establishes a station mode connection using hardcoded credentials.
- Implements a 20-second timeout while polling WiFi status.
- Provides feedback via serial output and retrieves the local IP upon success.

Key behaviors:
- Mode selection: STA mode is enforced before attempting connection.
- Connection attempt: Uses SSID and password constants.
- Timeout mechanism: Polls status every 500ms until WL_CONNECTED or 20 seconds elapse.
- Status monitoring: Checks WiFi.status() inside the loop.
- IP retrieval: Prints localIP() when connected.

Error handling:
- If timeout occurs without connection, logs a failure message.
- No explicit retry beyond initial call; periodic reconnection is handled by checkWiFi().

```mermaid
flowchart TD
Start(["connectWiFi Entry"]) --> SetMode["Set WiFi Mode = STA"]
SetMode --> BeginConn["Begin Connection with SSID/PASS"]
BeginConn --> InitTimer["Initialize startAttempt = millis()"]
InitTimer --> PollLoop{"Status != CONNECTED<br/>AND elapsed < 20000 ms?"}
PollLoop --> |Yes| Delay["delay(500)"]
Delay --> PrintDot["Print '.'"]
PrintDot --> PollLoop
PollLoop --> |No| CheckResult{"Status == CONNECTED?"}
CheckResult --> |Yes| LogOK["Log 'Connected' and print localIP()"]
CheckResult --> |No| LogFail["Log 'Not connected'"]
LogOK --> End(["Exit"])
LogFail --> End
```

**Diagram sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)

**Section sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)

### checkWiFi()
Purpose:
- Periodically verifies connectivity and attempts reconnection if needed.

Key behaviors:
- Interval gating: Skips work if less than WIFI_CHECK_INTERVAL (5000 ms) has passed since last check.
- Timestamp update: Updates lastWiFiCheck on each execution.
- Connectivity check: If not connected, logs a message and calls WiFi.reconnect().

Integration:
- Called from loop() to ensure ongoing network availability without blocking.

```mermaid
flowchart TD
Start(["checkWiFi Entry"]) --> Gate{"Elapsed >= 5000 ms?"}
Gate --> |No| Exit(["Return"])
Gate --> |Yes| UpdateTS["Update lastWiFiCheck = millis()"]
UpdateTS --> IsConnected{"WiFi.status() == CONNECTED?"}
IsConnected --> |Yes| Exit
IsConnected --> |No| Reconnect["WiFi.reconnect()"]
Reconnect --> LogRetry["Log 'Disconnected, retrying'"]
LogRetry --> Exit
```

**Diagram sources**
- [main.cpp:779-799](file://src/main.cpp#L779-L799)

**Section sources**
- [main.cpp:779-799](file://src/main.cpp#L779-L799)

### Integration with Main System Loop
- setup():
  - Initializes serial communication at 115200 baud.
  - Initializes LCD display.
  - Configures RFID UART and marks reader ready.
  - Calls connectWiFi() once at boot.
  - Clears any leftover buffer data and resets bufferLength.
  - Initializes timer baselines for scan, heartbeat, WiFi check, and LCD updates.
- loop():
  - Reads RFID data continuously.
  - Updates LCD display periodically.
  - Sends heartbeat messages when connected.
  - Requests RFID scans at a fixed interval.
  - Invokes checkWiFi() to maintain connectivity.

```mermaid
sequenceDiagram
participant App as "Application"
participant WiFi as "WiFi Subsystem"
participant Serial as "Serial Monitor"
App->>App : setup()
App->>WiFi : connectWiFi()
WiFi-->>Serial : Progress dots and result
App->>App : Initialize timers
loop Each iteration
App->>App : readRFID()
App->>App : updateLCD()
alt Heartbeat interval reached
App->>WiFi : status()
alt Connected
App->>App : sendHeartbeat()
end
end
alt Scan interval reached
App->>App : requestRFIDScan()
end
App->>WiFi : checkWiFi()
end
```

**Diagram sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Dependency Analysis
- Internal dependencies:
  - connectWiFi() depends on global constants for SSID and password.
  - checkWiFi() depends on global lastWiFiCheck and WIFI_CHECK_INTERVAL.
  - Both functions rely on Arduino WiFi library APIs (mode, begin, status, localIP, reconnect).
- External dependencies:
  - Serial monitor for debug output.
  - LCD I2C and RFID UART are initialized in setup but do not directly depend on WiFi functions.

```mermaid
graph LR
Constants["WIFI_SSID / WIFI_PASSWORD"] --> Connect["connectWiFi()"]
Connect --> WiFiLib["Arduino WiFi Library"]
Check["checkWiFi()"] --> WiFiLib
Setup["setup()"] --> Connect
Loop["loop()"] --> Check
```

**Diagram sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Performance Considerations
- Non-blocking design:
  - checkWiFi() uses time gating to avoid frequent operations.
  - loop() performs lightweight checks and delegates heavy tasks (HTTP, RFID parsing) to dedicated functions.
- Timing constants:
  - WIFI_CHECK_INTERVAL (5000 ms) balances responsiveness and CPU usage.
  - SCAN_INTERVAL and HEARTBEAT_INTERVAL control other periodic tasks.
- Memory and I/O:
  - Avoid excessive serial printing in tight loops; current implementation limits debug output to key events.
  - Buffer management for RFID frames prevents overflow and ensures efficient parsing.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Connection fails within 20 seconds:
  - Verify SSID and password constants match the target network.
  - Ensure the access point is reachable and broadcasting.
  - Check serial output for progress dots and final “Not connected” message.
- Intermittent disconnections:
  - confirm checkWiFi() is invoked regularly in loop().
  - Observe “Disconnected, retrying” messages and verify WiFi.reconnect() behavior.
- IP address not displayed:
  - Confirm connection succeeded; localIP() is printed only when connected.
  - Inspect router DHCP lease and network constraints.
- Serial console saturation:
  - Reduce debug verbosity if necessary by limiting print statements in high-frequency paths.

**Section sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Conclusion
The WiFi connection management system provides a straightforward yet robust approach for establishing and maintaining network connectivity on the ESP32. With a clear 20-second connection timeout, periodic checks every 5 seconds, and integrated logging, it supports reliable operation in typical IoT scenarios. Proper configuration of SSID/password and attention to common pitfalls will ensure stable connectivity and effective integration with the broader application loop.