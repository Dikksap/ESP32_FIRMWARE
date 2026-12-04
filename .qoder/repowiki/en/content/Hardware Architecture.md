# Hardware Architecture

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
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
This document describes the hardware architecture for an ESP32-based UHF RFID monitoring system that integrates:
- EL-UHF-RMT01 UHF RFID reader via UART (HardwareSerial2)
- I2C 16x2 LCD display
- WiFi connectivity to a remote server
- System status and heartbeat reporting

The focus is on pinout configuration, wiring, protocol details, power considerations, memory constraints, and performance characteristics specific to embedded ESP32 deployment.

## Project Structure
The firmware is implemented as a single Arduino sketch with PlatformIO configuration:
- src/main.cpp: Main application logic including initialization, RFID parsing, LCD updates, WiFi, and HTTP client usage
- platformio.ini: Build environment, board selection, framework, library dependencies, and monitor/upload speeds

```mermaid
graph TB
subgraph "ESP32 Board"
MCU["ESP32 MCU"]
UART2["UART2 (RFID RX/TX)"]
I2C["I2C Bus (SDA/SCL)"]
WIFI["WiFi Module"]
end
subgraph "Peripherals"
RFID["EL-UHF-RMT01 Reader"]
LCD["16x2 I2C LCD (0x27)"]
SERVER["Remote HTTP Server"]
end
MCU --> UART2
UART2 --> RFID
MCU --> I2C
I2C --> LCD
MCU --> WIFI
WIFI --> SERVER
```

**Diagram sources**
- [main.cpp:23-40](file://src/main.cpp#L23-L40)
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Core Components
- ESP32 microcontroller running Arduino framework
- EL-UHF-RMT01 UHF RFID reader connected via UART2 at 115200 baud
- 16x2 I2C LCD display at address 0x27 using SDA=21, SCL=22
- WiFi client sending JSON payloads to a remote server
- Serial monitor for debugging at 115200 baud

Key implementation references:
- Pin definitions and peripherals: [main.cpp:23-40](file://src/main.cpp#L23-L40), [main.cpp:805-848](file://src/main.cpp#L805-L848)
- I2C LCD initialization and update: [main.cpp:136-154](file://src/main.cpp#L136-L154), [main.cpp:160-268](file://src/main.cpp#L160-L268)
- RFID frame parsing and processing: [main.cpp:372-555](file://src/main.cpp#L372-L555), [main.cpp:583-673](file://src/main.cpp#L583-L673)
- WiFi connection and HTTP POST: [main.cpp:733-773](file://src/main.cpp#L733-L773), [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:23-40](file://src/main.cpp#L23-L40)
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)

## Architecture Overview
The system performs periodic UHF RFID inventory scans, parses incoming frames, displays status on the LCD, and sends tag data to a remote server over HTTP when WiFi is available. A heartbeat mechanism periodically reports device status.

```mermaid
sequenceDiagram
participant User as "User"
participant ESP as "ESP32 Firmware"
participant RFID as "EL-UHF-RMT01"
participant LCD as "16x2 I2C LCD"
participant WiFi as "WiFi Stack"
participant Server as "HTTP Server"
User->>ESP : Power On
ESP->>LCD : initLCD()
ESP->>RFID : begin(115200, RX=17, TX=16)
ESP->>WiFi : connectWiFi()
loop Every SCAN_INTERVAL
ESP->>RFID : requestRFIDScan()
RFID-->>ESP : Frame bytes
ESP->>ESP : parseRFIDBuffer()
ESP->>ESP : processFrame()
alt Tag detected
ESP->>Server : POST JSON (EPC, RSSI, PC)
Server-->>ESP : HTTP Response
ESP->>LCD : updateLCD()
else No tag
ESP->>LCD : updateLCD()
end
end
loop Every HEARTBEAT_INTERVAL
ESP->>Server : sendHeartbeat()
end
```

**Diagram sources**
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Detailed Component Analysis

### ESP32 Pinout Configuration
- RFID reader UART2:
  - RX: GPIO 17
  - TX: GPIO 16
  - Baud rate: 115200, 8N1
- I2C LCD:
  - SDA: GPIO 21
  - SCL: GPIO 22
  - Address: 0x27
- Serial Monitor:
  - Baud rate: 115200

Implementation references:
- Pin macros and HardwareSerial2 instance: [main.cpp:23-40](file://src/main.cpp#L23-L40)
- UART2 begin call: [main.cpp:819-824](file://src/main.cpp#L819-L824)
- I2C Wire.begin with SDA/SCL: [main.cpp:136-138](file://src/main.cpp#L136-L138)
- Serial.begin: [main.cpp:807](file://src/main.cpp#L807)

Wiring diagram:

```mermaid
graph LR
ESP["ESP32 DevKit"]
RFID["EL-UHF-RMT01"]
LCD["16x2 I2C LCD"]
ESP -- "GPIO16 (TX)" --> RFID
ESP -- "GPIO17 (RX)" --> RFID
ESP -- "GPIO21 (SDA)" --> LCD
ESP -- "GPIO22 (SCL)" --> LCD
```

**Diagram sources**
- [main.cpp:23-40](file://src/main.cpp#L23-L40)
- [main.cpp:136-138](file://src/main.cpp#L136-L138)
- [main.cpp:819-824](file://src/main.cpp#L819-L824)

**Section sources**
- [main.cpp:23-40](file://src/main.cpp#L23-L40)
- [main.cpp:136-138](file://src/main.cpp#L136-L138)
- [main.cpp:807](file://src/main.cpp#L807)
- [main.cpp:819-824](file://src/main.cpp#L819-L824)

### RFID Communication Protocol (EL-UHF-RMT01)
- Interface: UART2 at 115200 baud
- Command: Single Inventory (0x22)
- Frame structure:
  - Header: 0xBB
  - Type byte
  - Command byte
  - Parameter length (big-endian)
  - Parameters (RSSI, PC, EPC)
  - CRC checksum
  - End marker: 0x7E

Parsing and processing flow:

```mermaid
flowchart TD
Start(["readRFID()"]) --> ReadByte["Read byte from UART2"]
ReadByte --> Append["Append to frameBuffer"]
Append --> ParseLoop{"bufferLength >= 5?"}
ParseLoop --> |No| WaitMore["Wait for more bytes"]
ParseLoop --> |Yes| CheckHeader{"frameBuffer[0] == 0xBB?"}
CheckHeader --> |No| Shift["removeBufferBytes(1)"]
CheckHeader --> |Yes| CalcLen["Compute expectedLength = 7 + parameterLength"]
CalcLen --> LenCheck{"expectedLength <= BUFFER_SIZE?"}
LenCheck --> |No| Shift
LenCheck --> |Yes| FullFrame{"bufferLength >= expectedLength?"}
FullFrame --> |No| WaitMore
FullFrame --> |Yes| CheckEnd{"frameBuffer[end] == 0x7E?"}
CheckEnd --> |No| Shift
CheckEnd --> |Yes| CRC["calculateFrameCRC() vs received CRC"]
CRC --> CRCCheck{"CRC match?"}
CRCCheck --> |No| Shift
CRCCheck --> |Yes| Process["processFrame()"]
Process --> Remove["removeBufferBytes(expectedLength)"]
Remove --> ParseLoop
Shift --> ParseLoop
WaitMore --> ParseLoop
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)

Command transmission:
- Sends SINGLE_INVENTORY command buffer and flushes UART2: [main.cpp:715-727](file://src/main.cpp#L715-L727)

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)

### I2C LCD Display (16x2, Address 0x27)
- Initialization:
  - Wire.begin(SDA=21, SCL=22)
  - LiquidCrystal_I2C lcd(0x27, 16, 2)
  - Backlight on, clear screen, initial messages
- Update routine:
  - Pages cycle through system status, IP address, RFID readiness, last EPC, RSSI/PC, server status, HTTP response code
  - Throttled by LCD_INTERVAL to avoid excessive refresh

References:
- I2C init and LCD setup: [main.cpp:136-154](file://src/main.cpp#L136-L154)
- LCD update pages and timing: [main.cpp:160-268](file://src/main.cpp#L160-L268)

**Section sources**
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

### WiFi and HTTP Client Integration
- Connects to configured SSID/password with timeout
- Periodically checks connection and reconnects if needed
- Sends JSON payload containing device info, counters, EPC, RSSI, PC, and raw frame
- Updates serverStatus based on HTTP response codes

References:
- WiFi connection and check: [main.cpp:733-773](file://src/main.cpp#L733-L773)
- HTTP POST and response handling: [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)

## Dependency Analysis
External libraries and build configuration:
- LiquidCrystal_I2C library used for I2C LCD control
- Arduino core includes for WiFi, HTTPClient, Wire, and HardwareSerial

Build settings:
- Platform: espressif32
- Board: esp32dev
- Framework: arduino
- Monitor speed: 115200
- Upload speed: 921600

```mermaid
graph TB
App["main.cpp"]
Lib1["LiquidCrystal_I2C"]
Lib2["Arduino WiFi"]
Lib3["HTTPClient"]
Lib4["Wire (I2C)"]
Lib5["HardwareSerial"]
App --> Lib1
App --> Lib2
App --> Lib3
App --> Lib4
App --> Lib5
```

**Diagram sources**
- [main.cpp:1-7](file://src/main.cpp#L1-L7)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

**Section sources**
- [main.cpp:1-7](file://src/main.cpp#L1-L7)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Performance Considerations
- Timing intervals:
  - SCAN_INTERVAL: triggers RFID inventory requests
  - HEARTBEAT_INTERVAL: periodic server status updates
  - WIFI_CHECK_INTERVAL: reconnection checks
  - LCD_INTERVAL: throttles LCD refresh to reduce bus traffic
- Buffering:
  - frameBuffer size limits maximum frame length; oversized frames are discarded
  - Parser shifts buffer on invalid headers or CRC mismatches
- Network:
  - HTTP timeout set to prevent blocking indefinitely
  - WiFi reconnection logic ensures resilience
- Memory:
  - String concatenation for JSON may fragment heap; consider preallocating buffers for large payloads
  - Avoid excessive Serial prints in production to reduce CPU overhead

References:
- Intervals and timers: [main.cpp:52-55](file://src/main.cpp#L52-L55), [main.cpp:842-846](file://src/main.cpp#L842-L846)
- Buffer management: [main.cpp:60-63](file://src/main.cpp#L60-L63), [main.cpp:561-577](file://src/main.cpp#L561-L577)
- HTTP timeout: [main.cpp:299](file://src/main.cpp#L299)

**Section sources**
- [main.cpp:52-55](file://src/main.cpp#L52-L55)
- [main.cpp:60-63](file://src/main.cpp#L60-L63)
- [main.cpp:299](file://src/main.cpp#L299)
- [main.cpp:561-577](file://src/main.cpp#L561-L577)
- [main.cpp:842-846](file://src/main.cpp#L842-L846)

## Troubleshooting Guide
Common issues and diagnostics:
- No tags detected:
  - Verify UART2 wiring (TX/RX cross-connected) and baud rate matches reader
  - Ensure SINGLE_INVENTORY command is sent and parser receives frames
  - Check serial output for “no tag” responses
- CRC errors:
  - Inspect calculated vs received CRC in parser logs
  - Validate frame boundaries and ensure complete frames before parsing
- WiFi connectivity:
  - Confirm SSID/password and router availability
  - Monitor reconnection attempts and IP assignment
- LCD not updating:
  - Confirm I2C address 0x27 and correct SDA/SCL pins
  - Check Wire.begin parameters and backlight initialization

References:
- Parser error paths and logging: [main.cpp:583-673](file://src/main.cpp#L583-L673)
- WiFi connection and check: [main.cpp:733-773](file://src/main.cpp#L733-L773)
- LCD initialization and update: [main.cpp:136-154](file://src/main.cpp#L136-L154), [main.cpp:160-268](file://src/main.cpp#L160-L268)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

## Conclusion
The ESP32 RFID system integrates a UHF RFID reader via UART2, an I2C LCD for local status, and WiFi for remote data submission. The firmware implements robust frame parsing, CRC validation, and periodic scanning with heartbeat reporting. Proper wiring, voltage levels, and timing intervals are critical for reliable operation. For production deployments, consider optimizing string handling and minimizing debug output to improve performance and memory stability.