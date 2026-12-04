# Project Overview

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [platformio.ini](file://platformio.ini)
- [pio_fix_intellisense.py](file://scripts/pio_fix_intellisense.py)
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
This project implements an ESP32-based UHF RFID scanning solution with WiFi connectivity and a local LCD display for real-time feedback. The system periodically triggers the EL-UHF-RMT01 RFID reader, parses incoming frames, extracts tag information (EPC, RSSI, PC), and transmits structured data to a remote HTTP server over WiFi. A 16x2 I2C LCD provides status pages including WiFi state, IP address, tag count, last EPC, signal strength, and server response codes. The design targets embedded IoT use cases such as inventory tracking, asset management, and access control systems where reliable tag detection and network reporting are essential.

## Project Structure
The repository is a minimal Arduino/PlatformIO project focused on a single main sketch that integrates:
- WiFi client functionality for HTTP POST
- UART communication with the EL-UHF-RMT01 RFID reader
- Frame parsing and CRC validation
- JSON payload construction and transmission
- I2C LCD updates for user feedback
- Periodic heartbeat and scan scheduling

```mermaid
graph TB
subgraph "ESP32 Firmware"
MAIN["main.cpp<br/>System entry point"]
WIFI["WiFi Client<br/>HTTP POST"]
RFID["UART Reader<br/>EL-UHF-RMT01"]
PARSER["Frame Parser<br/>CRC + Payload"]
LCD["LCD I2C 16x2<br/>Status Pages"]
TIMER["Timers<br/>Scan / Heartbeat / WiFi Check"]
end
subgraph "External"
SERVER["Remote HTTP Server<br/>/api/esp32"]
TAGS["UHF RFID Tags"]
DISPLAY["User Display"]
end
MAIN --> WIFI
MAIN --> RFID
MAIN --> PARSER
MAIN --> LCD
MAIN --> TIMER
RFID --> PARSER
PARSER --> WIFI
WIFI --> SERVER
TIMER --> RFID
TIMER --> WIFI
LCD --> DISPLAY
```

**Diagram sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Core Components
- RFID Tag Detection: The firmware sends a single inventory command to the EL-UHF-RMT01 reader via UART and parses responses containing RSSI, PC, and EPC fields. Frames are validated using header markers, parameter length, end byte, and checksum before processing.
- HTTP Data Transmission: Detected tags are packaged into a JSON payload and sent to a configured server endpoint. The device includes device identity, status, counter, tag fields, and raw frame for diagnostics.
- LCD Display Feedback: A 16x2 I2C LCD cycles through multiple status pages showing WiFi connection state, IP address, tag count, last EPC, RSSI/PC values, server status, and HTTP response code.
- WiFi Configuration Capabilities: The device connects to a predefined SSID/password at startup and periodically checks connectivity, attempting reconnection when needed. A configuration portal module exists in the source tree but is currently empty; future enhancements can add captive portal or AP mode for on-device WiFi setup.

Key behaviors include:
- Non-blocking timers for scan requests, heartbeat, WiFi checks, and LCD updates
- Robust buffer handling for UART frames with overflow protection
- Error handling for missing tags, invalid payloads, CRC mismatches, and HTTP failures
- Heartbeat messages to keep the server aware of device presence

**Section sources**
- [main.cpp:33-88](file://src/main.cpp#L33-L88)
- [main.cpp:136-268](file://src/main.cpp#L136-L268)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-727](file://src/main.cpp#L678-L727)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:805-894](file://src/main.cpp#L805-L894)

## Architecture Overview
The ESP32 coordinates four subsystems:
- RFID Reader Interface: UART2 communicates with EL-UHF-RMT01 using a proprietary binary protocol with fixed framing and checksum.
- Network Stack: WiFi STA mode connects to an existing network; HTTPClient posts JSON payloads to a backend API.
- User Interface: I2C LCD displays rotating status pages updated at a controlled interval.
- Scheduling: Timers drive periodic scan requests, heartbeat transmissions, WiFi connectivity checks, and LCD refreshes.

```mermaid
sequenceDiagram
participant MCU as "ESP32 Main Loop"
participant RFID as "RFID Reader (UART)"
participant Parser as "Frame Parser"
participant HTTP as "HTTP Client"
participant Server as "Remote Server"
participant LCD as "LCD Display"
MCU->>RFID : Send Single Inventory Command
RFID-->>MCU : Raw Bytes (Header + Payload + CRC + End)
MCU->>Parser : parseRFIDBuffer()
Parser->>Parser : Validate Header, Length, End Byte, CRC
Parser-->>MCU : Extract RSSI, PC, EPC
MCU->>HTTP : POST JSON {device,status,counter,rfid,rssi,pc,raw}
HTTP->>Server : HTTP POST /api/esp32
Server-->>HTTP : Response Code
HTTP-->>MCU : Status Update
MCU->>LCD : updateLCD() with latest metrics
```

**Diagram sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

## Detailed Component Analysis

### RFID Reader Integration (EL-UHF-RMT01)
- Protocol Framing: Frames begin with a specific header marker, include type/command bytes, parameter length, variable-length payload, checksum, and an end marker.
- Command: A single inventory command is sent to trigger tag reads.
- Parsing: The parser locates the header, computes expected length from parameter length, verifies the end marker, validates checksum, and then extracts RSSI (1 byte), PC (2 bytes), and EPC (variable).
- Error Handling: Short frames, invalid EPC lengths, CRC mismatches, and non-inventory frames are logged and skipped safely.

```mermaid
flowchart TD
Start(["readRFID()"]) --> ReadBytes["Read bytes from UART"]
ReadBytes --> Buffer["Append to frameBuffer"]
Buffer --> HasHeader{"frameBuffer[0] == Header?"}
HasHeader --> |No| DropByte["Drop first byte"] --> Buffer
HasHeader --> |Yes| CalcLen["Compute expectedLength from parameterLength"]
CalcLen --> TooLong{"expectedLength > BUFFER_SIZE?"}
TooLong --> |Yes| Reset["Reset buffer and log"] --> Buffer
TooLong --> |No| WaitFull{"bufferLength >= expectedLength?"}
WaitFull --> |No| Return["Return and wait"]
WaitFull --> |Yes| CheckEnd{"frame[end] == EndMarker?"}
CheckEnd --> |No| DropByte
CheckEnd --> |Yes| CRC{"calculatedCRC == receivedCRC?"}
CRC --> |No| DropByte
CRC --> |Yes| Process["processFrame() extract RSSI/PC/EPC"]
Process --> Send["sendRFIDToServer()"]
Send --> Done(["Done"])
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

**Section sources**
- [main.cpp:33-88](file://src/main.cpp#L33-L88)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-727](file://src/main.cpp#L678-L727)

### HTTP Data Transmission
- Connection Check: Before sending, the firmware ensures WiFi is connected; otherwise it sets a “WIFI OFFLINE” status and returns.
- Payload Construction: JSON includes device identifier, online status, running counter, tag fields (rfid, rssi, pc), and raw frame for diagnostics.
- Server Communication: Uses HTTPClient to POST JSON to a configured URL with a timeout. Response codes are recorded and reflected in LCD status pages.
- Heartbeat: Periodically sends an empty-tag heartbeat to maintain server awareness.

```mermaid
sequenceDiagram
participant Parser as "processFrame()"
participant Sender as "sendRFIDToServer()"
participant Net as "WiFi/HTTPClient"
participant Srv as "Server"
Parser->>Sender : epc, rssi, pc, raw
Sender->>Net : check WiFi.status()
alt Connected
Net->>Srv : POST JSON {device,status,counter,rfid,rssi,pc,raw}
Srv-->>Net : HTTP Code
Net-->>Sender : Code + Response
Sender->>Sender : Update serverStatus, lastHTTPCode
else Offline
Sender->>Sender : Set serverStatus = "WIFI OFFLINE"
end
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)

### LCD Display Feedback
- Initialization: Configures I2C pins, initializes the LCD, shows boot message, and clears screen.
- Page Cycling: Displays multiple pages including WiFi status, IP address, RFID readiness and tag count, last EPC, RSSI/PC, server status, and HTTP response code.
- Refresh Control: Updates only after a defined interval to avoid excessive writes.

```mermaid
flowchart TD
Init(["initLCD()"]) --> ShowBoot["Show 'Initializing...'"]
ShowBoot --> Clear["Clear and start loop"]
Clear --> Update["updateLCD() every interval"]
Update --> Page0["Page 0: System Title + WiFi Status"]
Update --> Page1["Page 1: IP Address"]
Update --> Page2["Page 2: RFID Ready + Tag Count"]
Update --> Page3["Page 3: Last EPC"]
Update --> Page4["Page 4: RSSI + PC"]
Update --> Page5["Page 5: Server Status"]
Update --> Page6["Page 6: HTTP Response Code"]
Page6 --> Cycle["Cycle back to Page 0"]
```

**Diagram sources**
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

**Section sources**
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

### WiFi Connectivity and Configuration
- Startup Connection: Connects to a predefined SSID/password with a timeout and logs the assigned IP.
- Reconnect Logic: Periodically checks WiFi status and attempts reconnection if disconnected.
- Configuration Portal: A placeholder module exists in the source tree; currently empty. Future work can implement a captive portal or AP mode for on-device WiFi configuration without hardcoding credentials.

```mermaid
flowchart TD
Start(["setup()"]) --> Connect["connectWiFi()"]
Connect --> TryConnect{"Connected within timeout?"}
TryConnect --> |Yes| LogIP["Log IP and continue"]
TryConnect --> |No| Warn["Warn about failed connection"]
Warn --> Loop["loop(): checkWiFi() periodically"]
LogIP --> Loop
Loop --> Reconnect{"WiFi disconnected?"}
Reconnect --> |Yes| TryConnect
Reconnect --> |No| Idle["Continue operations"]
```

**Diagram sources**
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:805-894](file://src/main.cpp#L805-L894)

**Section sources**
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:805-894](file://src/main.cpp#L805-L894)

### Build and Toolchain
- PlatformIO Environment: Targets esp32dev board with Arduino framework, serial monitor speed, upload speed, and dependency on LiquidCrystal_I2C library.
- IntelliSense Fix Script: A post-processing script cleans compile_commands.json and prunes missing include paths for better IDE support.

**Section sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)

## Dependency Analysis
The firmware depends on:
- Arduino core and ESP32 WiFi stack
- HTTPClient for REST communication
- Wire and LiquidCrystal_I2C for I2C LCD
- HardwareSerial for UART communication with the RFID reader

```mermaid
graph LR
MAIN["main.cpp"] --> WIFILIB["WiFi.h"]
MAIN --> HTTPLIB["HTTPClient.h"]
MAIN --> WIRE["Wire.h"]
MAIN --> LCDLIB["LiquidCrystal_I2C.h"]
MAIN --> HARDWARE["HardwareSerial (UART2)"]
MAIN --> PLATFORM["platformio.ini"]
```

**Diagram sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

**Section sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

## Performance Considerations
- Scan Interval: The single inventory command is triggered at a fixed interval to balance throughput and power usage. Adjust this value based on environment density and required latency.
- Buffer Management: The UART frame buffer has a maximum size; overflow resets the buffer to prevent corruption. Ensure the buffer size accommodates the largest expected frame.
- LCD Refresh Rate: The LCD is updated at a controlled interval to reduce flicker and CPU overhead.
- HTTP Timeout: The HTTP client uses a timeout to avoid blocking indefinitely during network issues. Tune this based on server responsiveness.
- Heartbeat Frequency: Heartbeats inform the server of device presence; adjust frequency to match operational requirements and network load.

## Troubleshooting Guide
Common issues and resolutions:
- No Tags Detected: Verify the reader is ready and the single inventory command is being sent. Check serial output for “no tag detected” messages and ensure proper wiring on UART2.
- Invalid Frame or CRC Mismatch: Indicates corrupted data or timing issues. Inspect serial logs for CRC errors and verify cable integrity and baud rate settings.
- WiFi Not Connected: Confirm SSID/password and router availability. The device will attempt reconnection; check logs for reconnection attempts and IP assignment.
- HTTP Errors: If the server returns non-2xx codes, review server logs and endpoint configuration. The LCD will show the last HTTP response code for quick diagnosis.
- LCD Blank or Unresponsive: Ensure I2C pins are correctly defined and the LCD address matches the hardware. Reinitialize the LCD and verify backlight.

**Section sources**
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:136-268](file://src/main.cpp#L136-L268)

## Conclusion
This ESP32-based UHF RFID system provides a compact, reliable solution for tag detection, data transmission, and user feedback suitable for inventory tracking, asset management, and access control applications. The architecture cleanly separates concerns across RFID parsing, networking, UI, and scheduling, enabling straightforward maintenance and extension. Future enhancements may include a web configuration portal for dynamic WiFi setup, improved error recovery, and configurable scan intervals tailored to deployment environments.