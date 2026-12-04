# Configuration System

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
This document explains the configuration system for an ESP32-based RFID monitoring device. It focuses on how WiFi credentials and server URL are configured, how they are used to connect to a network, and how the device interacts with a backend server. The current implementation uses compile-time constants for configuration and does not include NVS persistence or a web configuration portal. Where relevant, this document describes what would be required to add NVS storage and a web portal, while clearly distinguishing existing behavior from proposed enhancements.

## Project Structure
The repository contains a single Arduino sketch that initializes hardware (LCD, RFID reader), connects to WiFi using hardcoded SSID and password, sends heartbeat and tag data to a server, and displays status on an LCD.

```mermaid
graph TB
A["main.cpp"] --> B["WiFi Connection<br/>connectWiFi()"]
A --> C["RFID Processing<br/>parseRFIDBuffer(), processFrame()"]
A --> D["Server Communication<br/>sendRFIDToServer(), sendHeartbeat()"]
A --> E["LCD Display<br/>initLCD(), updateLCD()"]
```

**Diagram sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Core Components
- Configuration constants:
  - WiFi SSID and password are defined as compile-time constants.
  - Server URL is defined as a compile-time constant.
- WiFi connection:
  - The device attempts to connect to the configured WiFi network during setup.
- Server communication:
  - Heartbeats and RFID tag data are sent to the configured server URL via HTTP POST.
- LCD display:
  - Shows connection status, IP address, RFID status, and server response codes.

Key behaviors:
- If WiFi is not connected, sending data to the server is skipped and status reflects offline state.
- On successful HTTP responses (2xx), server status is updated accordingly; otherwise, error states are set.

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

## Architecture Overview
At runtime, the device:
- Initializes peripherals (Serial, LCD, RFID).
- Connects to WiFi using static credentials.
- Periodically scans RFID tags and sends results to the server.
- Displays operational status on the LCD.

```mermaid
sequenceDiagram
participant MCU as "ESP32"
participant WiFi as "WiFi Module"
participant Server as "Backend Server"
participant LCD as "LCD I2C"
MCU->>MCU : setup()
MCU->>LCD : initLCD()
MCU->>WiFi : connectWiFi()
WiFi-->>MCU : Connected or Timeout
loop Main Loop
MCU->>MCU : readRFID()
MCU->>MCU : parseRFIDBuffer()
MCU->>MCU : processFrame()
alt WiFi Connected
MCU->>Server : sendRFIDToServer(...)
Server-->>MCU : HTTP Response
MCU->>LCD : updateLCD()
else Not Connected
MCU->>LCD : updateLCD()
end
end
```

**Diagram sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

## Detailed Component Analysis

### Configuration Constants and Usage
- WiFi SSID and password are declared as constants and passed to the WiFi connection routine.
- Server URL is a constant used when constructing HTTP requests.

Implications:
- Changing credentials requires recompiling the firmware.
- There is no runtime configuration UI or persistent storage in the current code.

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### WiFi Connection Flow
- The device sets WiFi mode to station and attempts to connect with a timeout.
- On success, it logs the local IP; on failure, it reports inability to connect.
- A periodic check attempts reconnection if disconnected.

```mermaid
flowchart TD
Start(["Connect WiFi"]) --> SetMode["Set WiFi Mode STA"]
SetMode --> Begin["Begin Connection with SSID/Password"]
Begin --> Wait{"Connected within timeout?"}
Wait --> |Yes| Success["Log IP and Continue"]
Wait --> |No| Fail["Report Not Connected"]
Success --> End(["Done"])
Fail --> End
```

**Diagram sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)

**Section sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)

### Server Communication and Status Handling
- Data is posted as JSON with fields including device identity, status, counters, RFID details, and raw frame.
- HTTP response codes determine server status updates.
- If WiFi is not connected, transmission is skipped and status reflects offline.

```mermaid
flowchart TD
Entry(["sendRFIDToServer"]) --> CheckWiFi{"WiFi Connected?"}
CheckWiFi --> |No| Offline["Set Status 'WIFI OFFLINE'"]
CheckWiFi --> |Yes| BuildJSON["Build JSON Payload"]
BuildJSON --> Post["HTTP POST to SERVER_URL"]
Post --> CodeCheck{"HTTP Code >= 200 && < 300?"}
CodeCheck --> |Yes| Success["Set Status 'SEND SUCCESS'"]
CodeCheck --> |No| Error["Set Status 'HTTP ERROR' or 'SERVER ERROR'"]
Offline --> Exit(["Exit"])
Success --> Exit
Error --> Exit
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### RFID Parsing and Validation
- Incoming bytes are buffered and parsed into frames with header, length, payload, CRC, and end marker checks.
- Invalid frames are discarded; valid inventory frames extract RSSI, PC, and EPC.
- Validated data is then sent to the server if WiFi is available.

```mermaid
flowchart TD
Read(["readRFID"]) --> Buffer["Append Bytes to Buffer"]
Buffer --> Parse["parseRFIDBuffer()"]
Parse --> Header{"Header == 0xBB?"}
Header --> |No| DropByte["Drop Byte and Continue"]
Header --> |Yes| Length["Compute Expected Length"]
Length --> Enough{"Enough Bytes?"}
Enough --> |No| Wait["Wait for More Bytes"]
Enough --> |Yes| EndMarker{"End Marker Valid?"}
EndMarker --> |No| DropByte
EndMarker --> |Yes| CRC{"CRC Matches?"}
CRC --> |No| DropByte
CRC --> |Yes| Process["processFrame()"]
Process --> Send["sendRFIDToServer() if WiFi OK"]
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

### LCD Status Updates
- The LCD cycles through pages showing system name, WiFi status, IP address, RFID readiness, last EPC, RSSI/PC, server status, and HTTP response code.

**Section sources**
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

## Dependency Analysis
- main.cpp depends on:
  - Arduino core and WiFi library for connectivity.
  - HTTPClient for server communication.
  - LiquidCrystal_I2C for LCD output.
  - HardwareSerial for RFID communication.

```mermaid
graph LR
Main["main.cpp"] --> WiFiLib["WiFi Library"]
Main --> HTTP["HTTPClient"]
Main --> LCD["LiquidCrystal_I2C"]
Main --> SerialHW["HardwareSerial (UART2)"]
```

**Diagram sources**
- [main.cpp:1-7](file://src/main.cpp#L1-L7)

**Section sources**
- [main.cpp:1-7](file://src/main.cpp#L1-L7)

## Performance Considerations
- Avoid blocking delays in loops; use millis() for non-blocking timing (already used for scan, heartbeat, WiFi check, and LCD updates).
- Keep JSON payloads minimal to reduce memory usage and transmission time.
- Ensure buffer sizes accommodate maximum expected frame lengths to prevent overflows.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Cannot connect to WiFi:
  - Verify SSID and password constants match the target network.
  - Check router settings and signal strength.
  - Observe serial logs for connection attempts and timeouts.
- No data sent to server:
  - Confirm WiFi is connected before sending.
  - Validate SERVER_URL and ensure the server is reachable.
  - Inspect HTTP response codes and error messages.
- RFID parsing errors:
  - Check cable connections and UART baud rate.
  - Review CRC validation logs for mismatches.
  - Ensure frame boundaries and end markers are correct.

**Section sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

## Conclusion
The current configuration approach relies on compile-time constants for WiFi credentials and server URL. There is no NVS persistence or web configuration portal implemented in the provided codebase. To enable runtime configuration and persistence, consider adding:
- An AppConfig structure to hold SSID, password, and server URL.
- NVS functions to save and load configuration across reboots.
- A web portal with access point setup, captive portal handling, and HTML forms for saving, testing, resetting, and checking status.
- Validation routines to ensure data integrity before writing to NVS.
- Mode transition callbacks to switch between CONFIG and SCAN modes based on user actions.

These enhancements would improve usability and flexibility without altering the existing core functionality.

[No sources needed since this section summarizes without analyzing specific files]