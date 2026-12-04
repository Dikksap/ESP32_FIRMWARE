# Development Guide

<cite>
**Referenced Files in This Document**
- [platformio.ini](file://platformio.ini)
- [main.cpp](file://src/main.cpp)
- [pio_fix_intellisense.py](file://scripts/pio_fix_intellisense.py)
- [fix_compile_commands.py](file://scripts/fix_compile_commands.py)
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
10. [Appendices](#appendices)

## Introduction
This guide explains how to extend and modify the ESP32 RFID system built with PlatformIO and the Arduino framework. It covers build configuration, development workflow for IntelliSense and compile database generation, debugging techniques for embedded systems, testing procedures for RFID parsing, WiFi connectivity, and HTTP communication, as well as code organization patterns and best practices for embedded C++ on ESP32.

## Project Structure
The project is a small embedded application with:
- A single PlatformIO environment targeting an ESP32 dev board using the Arduino framework.
- One main application file containing initialization, loop logic, RFID frame parsing, LCD display updates, WiFi management, and HTTP client usage.
- Two Python scripts that improve IDE IntelliSense by rewriting the generated compile database.

```mermaid
graph TB
A["platformio.ini"] --> B["ESP32 Build<br/>Arduino Framework"]
B --> C["src/main.cpp"]
C --> D["WiFi + HTTPClient"]
C --> E["HardwareSerial (RFID)"]
C --> F["LiquidCrystal_I2C"]
A --> G["scripts/pio_fix_intellisense.py"]
G --> H["scripts/fix_compile_commands.py"]
H --> I[".vscode / compile_commands.json"]
```

**Diagram sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)
- [fix_compile_commands.py:1-166](file://scripts/fix_compile_commands.py#L1-L166)

**Section sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Core Components
- Build configuration: ESP32 platform, esp32dev board, Arduino framework, serial monitor speed, upload speed, library dependency, and post-build script integration.
- Application entry point: setup initializes Serial, LCD, RFID UART, WiFi connection, and timers; loop orchestrates RFID reading, LCD updates, heartbeat, periodic scan requests, and WiFi checks.
- RFID protocol: buffer accumulation, header/CRC/end-byte validation, inventory result parsing, and server reporting.
- Connectivity: WiFi station mode with reconnection, JSON POST to a remote API endpoint.
- Display: I2C LCD page cycling showing status, IP, tag count, last EPC/RSSI/PC, server status, and HTTP response code.
- IDE support: Post-build script expands response files and normalizes include paths for VS Code IntelliSense.

Key responsibilities are implemented within the main application file and configured via the PlatformIO environment.

**Section sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Architecture Overview
The runtime architecture centers around a non-blocking loop that reads from the RFID UART, parses frames, updates the LCD, sends heartbeats and data to a server over HTTP, and monitors WiFi connectivity. The build pipeline integrates a post-build script to fix the compile database for better IDE experience.

```mermaid
sequenceDiagram
participant MCU as "ESP32"
participant RFID as "RFID Reader (UART)"
participant LCD as "I2C LCD"
participant NET as "WiFi + HTTPClient"
participant SRV as "Remote Server"
MCU->>MCU : setup() initialize Serial, LCD, RFID, WiFi
loop every loop()
MCU->>RFID : read bytes into buffer
MCU->>MCU : parseRFIDBuffer() validate header/CRC/end byte
alt valid inventory frame
MCU->>NET : sendHeartbeat() or sendRFIDToServer()
NET-->>SRV : POST JSON
SRV-->>NET : HTTP response
NET-->>MCU : update status & lastHTTPCode
end
MCU->>LCD : updateLCD() cycle pages
MCU->>NET : checkWiFi() reconnect if needed
end
```

**Diagram sources**
- [main.cpp:805-894](file://src/main.cpp#L805-L894)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Detailed Component Analysis

### Build System and IDE Workflow
- Environment targets ESP32 with Arduino framework, sets monitor and upload speeds, includes the LiquidCrystal_I2C library, and registers a post-build script to fix IntelliSense.
- The post-build script hooks into the CompilationDatabase builder to run a converter after compile_commands.json is generated. It also prunes missing include directories when generating IDE metadata.
- The converter expands response files, converts ESP-IDF prefix flags to standard -I includes, absolutizes include paths, and stores commands as arrays for reliable VS Code indexing.

```mermaid
flowchart TD
Start(["PIO Build"]) --> GenDB["Generate compile_commands.json"]
GenDB --> Hook["Post-build hook runs"]
Hook --> Convert["Run fix_compile_commands.py"]
Convert --> Expand["@file expansion"]
Expand --> Prefix["Convert -iprefix/-iwithprefixbefore to -I"]
Prefix --> Absolutize["Absolutize -I paths"]
Absolutize --> Write["Write updated compile_commands.json"]
Write --> IDE["VS Code IntelliSense reads entries"]
```

**Diagram sources**
- [platformio.ini:10-13](file://platformio.ini#L10-L13)
- [pio_fix_intellisense.py:15-66](file://scripts/pio_fix_intellisense.py#L15-L66)
- [fix_compile_commands.py:37-136](file://scripts/fix_compile_commands.py#L37-L136)

Practical steps:
- Configure your IDE to use PlatformIO’s toolchain and open the project root so compile_commands.json is found.
- Run the PIO build target that generates the compile database. The post-build hook will automatically rewrite the database for IntelliSense.
- If you need to regenerate only the database, invoke the PIO target that triggers CompilationDatabase; the hook will still run.

**Section sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)
- [fix_compile_commands.py:1-166](file://scripts/fix_compile_commands.py#L1-L166)

### Main Application Flow
- Initialization:
  - Serial at 115200 baud.
  - LCD initialized on I2C pins and shows startup text.
  - RFID HardwareSerial on UART2 with RX/TX pins configured.
  - WiFi connects in station mode with SSID/password and prints local IP.
  - Buffers and timers are reset before entering the loop.
- Loop:
  - Reads incoming RFID bytes and feeds them to the parser.
  - Updates LCD pages periodically.
  - Sends heartbeat periodically when connected.
  - Requests RFID scans periodically.
  - Checks WiFi connectivity and reconnects if needed.

```mermaid
flowchart TD
S(["setup()"]) --> InitSerial["Serial.begin(115200)"]
InitSerial --> InitLCD["initLCD()"]
InitLCD --> InitRFID["RFID.begin(115200, SERIAL_8N1, RX, TX)"]
InitRFID --> ConnectWiFi["connectWiFi()"]
ConnectWiFi --> ResetTimers["Reset counters and intervals"]
ResetTimers --> L(["loop()"])
L --> ReadRFID["readRFID()"]
ReadRFID --> Parse["parseRFIDBuffer()"]
Parse --> UpdateLCD["updateLCD()"]
UpdateLCD --> Heartbeat{"HEARTBEAT_INTERVAL elapsed?"}
Heartbeat --> |Yes| SendHB["sendHeartbeat()"]
Heartbeat --> |No| ScanCheck{"SCAN_INTERVAL elapsed?"}
SendHB --> ScanCheck
ScanCheck --> |Yes| RequestScan["requestRFIDScan()"]
ScanCheck --> |No| WiFiCheck{"WIFI_CHECK_INTERVAL elapsed?"}
RequestScan --> WiFiCheck
WiFiCheck --> |Yes| CheckWiFi["checkWiFi()"]
WiFiCheck --> |No| L
CheckWiFi --> L
```

**Diagram sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)

**Section sources**
- [main.cpp:805-894](file://src/main.cpp#L805-L894)

### RFID Frame Parsing and Protocol Handling
- Buffering: Incoming bytes are appended to a fixed-size buffer. If full, it resets and logs.
- Parser:
  - Requires minimum length and looks for header byte.
  - Computes expected length from parameter length field.
  - Validates end byte and checksum.
  - On success, delegates to frame processor and removes consumed bytes.
- Processor:
  - Handles “no tag” responses and error payloads.
  - Parses inventory results: RSSI, PC, and variable-length EPC.
  - Updates global state and sends data to the server.

```mermaid
flowchart TD
In(["Incoming Bytes"]) --> Append["Append to frameBuffer"]
Append --> Enough{"bufferLength >= 5?"}
Enough --> |No| Wait["Wait for more bytes"]
Enough --> |Yes| Header{"frameBuffer[0] == 0xBB?"}
Header --> |No| Drop1["removeBufferBytes(1)"] --> Enough
Header --> |Yes| CalcLen["expectedLength = 7 + paramLen"]
CalcLen --> TooLong{"expectedLength > BUFFER_SIZE?"}
TooLong --> |Yes| Drop1
TooLong --> |No| FullFrame{"bufferLength >= expectedLength?"}
FullFrame --> |No| Wait
FullFrame --> |Yes| EndByte{"frameBuffer[end] == 0x7E?"}
EndByte --> |No| Drop1
EndByte --> |Yes| CRC{"calculatedCRC == receivedCRC?"}
CRC --> |No| Drop1
CRC --> |Yes| Process["processFrame(frame, expectedLength)"]
Process --> Consume["removeBufferBytes(expectedLength)"] --> Enough
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

### WiFi and HTTP Communication
- WiFi:
  - Station mode with SSID/password.
  - Blocking connect attempt with timeout during setup.
  - Periodic reconnection check in loop.
- HTTP:
  - Builds JSON payload including device info, counter, RFID fields, and raw frame.
  - Sets Content-Type header and timeout.
  - Posts to a configured URL and updates status based on HTTP code.
  - Logs errors and response strings for debugging.

```mermaid
sequenceDiagram
participant App as "Application"
participant WiFi as "WiFi"
participant HTTP as "HTTPClient"
participant Server as "Remote API"
App->>WiFi : status()
alt Connected
App->>HTTP : begin(SERVER_URL), addHeader("application/json"), setTimeout()
App->>HTTP : POST(JSON)
HTTP->>Server : HTTP POST
Server-->>HTTP : Response Code + Body
HTTP-->>App : httpCode, getString()
App->>App : update serverStatus, lastHTTPCode
else Not Connected
App->>App : set serverStatus = "WIFI OFFLINE"
end
```

**Diagram sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

### LCD Display Pages
- Page cycling displays:
  - System title and WiFi status.
  - Local IP address.
  - RFID reader readiness and tag count.
  - Last EPC snippet.
  - RSSI and PC values.
  - Server status message.
  - HTTP response code or no response.

```mermaid
stateDiagram-v2
[*] --> Page0
Page0 --> Page1 : "interval elapsed"
Page1 --> Page2
Page2 --> Page3
Page3 --> Page4
Page4 --> Page5
Page5 --> Page6
Page6 --> Page0
```

**Diagram sources**
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

**Section sources**
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

## Dependency Analysis
- External libraries:
  - Arduino core (WiFi, HTTPClient, Wire).
  - LiquidCrystal_I2C for I2C LCD control.
- Internal dependencies:
  - main.cpp depends on all subsystems: WiFi, HTTP, Serial, I2C, and RFID UART.
  - Build scripts depend on PlatformIO’s SCons environment and Python standard libraries.

```mermaid
graph LR
PIO["platformio.ini"] --> ARD["Arduino Framework"]
PIO --> LIB["marcoschwartz/LiquidCrystal_I2C"]
APP["src/main.cpp"] --> ARD
APP --> LIB
PIO --> PYS["scripts/pio_fix_intellisense.py"]
PYS --> PYC["scripts/fix_compile_commands.py"]
```

**Diagram sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [main.cpp:1-894](file://src/main.cpp#L1-L894)
- [pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)
- [fix_compile_commands.py:1-166](file://scripts/fix_compile_commands.py#L1-L166)

**Section sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Performance Considerations
- Avoid blocking delays in the loop; use millis-based intervals already present for scanning, heartbeat, WiFi checks, and LCD updates.
- Keep JSON string construction minimal; consider preallocating buffers or using efficient formatting to reduce heap fragmentation.
- Limit Serial logging frequency during high-throughput RFID scenarios to avoid UART bottlenecks.
- Ensure buffer size accommodates maximum expected frame lengths; guard against oversized frames to prevent memory pressure.
- Reuse HTTPClient where possible; close connections promptly to free resources.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:

- IntelliSense cannot find headers:
  - Ensure the post-build script runs after compile_commands.json generation.
  - Verify the converter script path and that it can access the generated database.
  - Confirm that missing include directories are pruned by the hook.

- Compilation errors related to include paths:
  - The converter expands response files and converts ESP-IDF prefix flags to standard -I options.
  - If paths remain relative, the converter absolutizes them for better IDE resolution.

- WiFi not connecting:
  - Check SSID/password and router availability.
  - Observe Serial output for connection attempts and timeouts.
  - Use the periodic WiFi check to trigger reconnection.

- HTTP failures:
  - Validate SERVER_URL and network reachability.
  - Inspect lastHTTPCode and serverStatus messages.
  - Increase timeout if the server is slow; ensure Content-Type is set.

- RFID parsing errors:
  - Look for CRC mismatches, wrong end bytes, or too-short frames.
  - Verify UART RX/TX pins and baud rate match the reader.
  - Reduce Serial debug verbosity if it interferes with timing.

- LCD not updating:
  - Confirm I2C pins and device address.
  - Ensure Wire is initialized and backlight enabled.
  - Check interval thresholds for page updates.

**Section sources**
- [platformio.ini:10-13](file://platformio.ini#L10-L13)
- [pio_fix_intellisense.py:24-44](file://scripts/pio_fix_intellisense.py#L24-L44)
- [fix_compile_commands.py:37-136](file://scripts/fix_compile_commands.py#L37-L136)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:136-154](file://src/main.cpp#L136-L154)

## Conclusion
This guide provided a comprehensive view of the ESP32 RFID system’s build configuration, runtime architecture, and development workflow. With the PlatformIO environment, Arduino framework, and IDE-support scripts, you can efficiently develop, debug, and extend the application. Follow the recommended patterns for organizing code, handling RFID frames, managing connectivity, and integrating peripherals to maintain reliability and performance.

[No sources needed since this section summarizes without analyzing specific files]

## Appendices

### Best Practices for Embedded C++ on ESP32
- Prefer non-blocking loops with millis-based scheduling.
- Centralize configuration constants at the top of files or in dedicated config modules.
- Use clear naming conventions for functions, variables, and macros.
- Validate inputs and bounds before processing buffers.
- Log selectively; avoid heavy Serial I/O in hot paths.
- Handle errors gracefully and expose status through readable states.

[No sources needed since this section provides general guidance]

### Adding New Features
- New sensors or actuators:
  - Initialize hardware in setup.
  - Add periodic tasks in loop using millis intervals.
  - Expose readings via existing LCD pages or new pages.
  - Optionally include sensor data in HTTP payloads.
- Extending LCD pages:
  - Increment the page index and add a case for the new page.
  - Ensure content fits within the 16-character width per line.
- Custom RFID protocols:
  - Extend the parser to recognize new command types.
  - Validate frame structure and checksums.
  - Map parameters to structured fields before sending to the server.

[No sources needed since this section provides general guidance]