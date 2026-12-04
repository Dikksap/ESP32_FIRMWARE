# User Interface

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
This document explains the user-facing interface of the ESP32-based RFID monitoring system, focusing on:
- The multi-page LCD display that cycles through seven status pages
- Button input handling for long-press mode switching between CONFIG and SCAN modes (3-second hold)
- The web configuration portal UI for WiFi credentials, server URL, and real-time status
- Captive portal behavior that redirects users to the configuration page
- Display update timing and memory optimization techniques for embedded rendering
- Practical user guides for operating both the physical button interface and the web-based configuration portal

Note: The current repository contains a single main sketch implementing the LCD cycling, RFID scanning, HTTP reporting, and basic WiFi connectivity. The web portal and captive portal are referenced conceptually; their implementation is not present in this repository snapshot.

## Project Structure
The project is organized as a minimal Arduino sketch with all core logic in one file:
- src/main.cpp: Contains initialization, loop control, LCD management, RFID parsing, HTTP client usage, and WiFi connection checks.

```mermaid
graph TB
A["main.cpp"] --> B["LCD I2C Driver<br/>LiquidCrystal_I2C"]
A --> C["WiFi Client<br/>HTTPClient"]
A --> D["RFID UART Parser<br/>HardwareSerial"]
A --> E["System Timers<br/>millis() based"]
```

**Diagram sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Core Components
- LCD Management: Initializes an I2C 16x2 display and cycles through seven pages every 3 seconds. Pages include system status, IP address, RFID scanner readiness and tag count, last detected EPC, RSSI/PC values, server status, and HTTP response code.
- RFID Scanner Integration: Uses HardwareSerial to send inventory commands and parse frames, extracting EPC, RSSI, and PC fields, then updates global state used by the LCD and HTTP reporting.
- HTTP Reporting: Sends JSON payloads to a configured server URL and tracks response codes and status messages.
- WiFi Connectivity: Attempts STA mode connection and periodically rechecks connectivity.
- Timing Control: Uses millis() to schedule LCD updates, heartbeat, scan requests, and WiFi checks without blocking.

Key responsibilities and locations:
- LCD initialization and page cycling: [main.cpp:136-268](file://src/main.cpp#L136-L268)
- RFID frame parsing and data extraction: [main.cpp:372-555](file://src/main.cpp#L372-L555), [main.cpp:583-673](file://src/main.cpp#L583-L673)
- HTTP POST and status tracking: [main.cpp:274-353](file://src/main.cpp#L274-L353)
- WiFi connect and check: [main.cpp:733-799](file://src/main.cpp#L733-L799)
- Main loop orchestration: [main.cpp:805-894](file://src/main.cpp#L805-L894)

**Section sources**
- [main.cpp:136-268](file://src/main.cpp#L136-L268)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:805-894](file://src/main.cpp#L805-L894)

## Architecture Overview
The system runs a non-blocking loop that reads RFID frames, updates the LCD at fixed intervals, sends heartbeats and tag data to a server, and monitors WiFi connectivity.

```mermaid
sequenceDiagram
participant MCU as "ESP32"
participant RFID as "RFID Reader (UART)"
participant LCD as "LCD I2C"
participant WIFI as "WiFi Stack"
participant HTTP as "HTTPClient"
participant SERVER as "Remote Server"
MCU->>RFID : requestRFIDScan()
RFID-->>MCU : Frame bytes
MCU->>MCU : parseRFIDBuffer() + processFrame()
MCU->>WIFI : check connectivity
alt Connected
MCU->>HTTP : POST JSON {device,status,counter,rfid,rssi,pc,raw}
HTTP-->>SERVER : Request
SERVER-->>HTTP : Response Code
HTTP-->>MCU : httpCode
MCU->>LCD : Update status pages
else Not Connected
MCU->>LCD : Show offline indicators
end
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)
- [main.cpp:805-894](file://src/main.cpp#L805-L894)

## Detailed Component Analysis

### LCD Display Management System
The LCD displays seven rotating pages, each updated every 3 seconds:
- Page 0: System header and WiFi status
- Page 1: ESP32 IP address or “Not Connected”
- Page 2: RFID reader readiness and tag counter
- Page 3: Last detected EPC (first 16 characters)
- Page 4: RSSI and PC values
- Page 5: Server status message
- Page 6: HTTP response code or “NO RESPONSE”

Implementation highlights:
- Interval gating via millis() prevents flicker and reduces CPU load
- Clearing and cursor positioning per page ensures consistent layout
- Page index wraps around after the last page

```mermaid
flowchart TD
Start(["updateLCD Entry"]) --> CheckTimer{"Elapsed >= 3s?"}
CheckTimer --> |No| End(["Return"])
CheckTimer --> |Yes| Clear["Clear LCD"]
Clear --> SwitchPage{"lcdPage"}
SwitchPage --> |0| P0["Print Header + WiFi Status"]
SwitchPage --> |1| P1["Print IP Address"]
SwitchPage --> |2| P2["Print RFID Ready + Tag Count"]
SwitchPage --> |3| P3["Print Last EPC"]
SwitchPage --> |4| P4["Print RSSI + PC"]
SwitchPage --> |5| P5["Print Server Status"]
SwitchPage --> |6| P6["Print HTTP Response Code"]
P0 --> Next["lcdPage++"]
P1 --> Next
P2 --> Next
P3 --> Next
P4 --> Next
P5 --> Next
P6 --> Next
Next --> Wrap{"lcdPage > 6?"}
Wrap --> |Yes| Reset["lcdPage = 0"]
Wrap --> |No| End
Reset --> End
```

**Diagram sources**
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

**Section sources**
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

### Button Input Handling for Long-Press Mode Switching
Objective:
- Detect a 3-second button press to toggle between CONFIG and SCAN modes.

Current state:
- No physical button wiring or long-press detection is implemented in the provided sketch.
- To implement this feature, add:
  - A GPIO pin definition and INPUT_PULLUP setup
  - Debounce logic and timestamp tracking for press duration
  - A state variable for MODE (CONFIG vs SCAN)
  - Behavior changes:
    - In CONFIG mode: serve the web portal and allow credential updates
    - In SCAN mode: continue normal RFID scanning and HTTP reporting

Suggested integration points:
- Add button read and debounce in the main loop alongside existing timers
- Toggle MODE when press duration exceeds 3 seconds
- When MODE == CONFIG, start the web portal and captive portal routines
- When MODE == SCAN, ensure only RFID scanning and LCD updates run

[No sources needed since this section describes future implementation not present in the current code]

### Web Portal User Interface
Purpose:
- Provide HTML forms for entering WiFi SSID/password and configuring the server URL
- Display real-time status such as WiFi connection, IP address, RFID tag counts, RSSI/PC, and HTTP response codes

Current state:
- The web portal HTML and routing are not included in this repository snapshot.
- Conceptual UI elements should include:
  - Form fields: SSID, Password, Server URL
  - Submit action to save settings and restart networking
  - Status panel showing live metrics from the device

Recommended structure:
- Serve a simple HTML page over a local HTTP server
- Parse form submissions and persist settings to NVS or EEPROM
- Redirect to a success page or reload the same page with updated status

[No sources needed since this section provides conceptual guidance without analyzing specific files]

### Captive Portal Behavior
Behavior:
- When a client connects to the device’s access point, automatically redirect to the configuration page.

Current state:
- Captive portal redirection is not implemented in the current sketch.
- Typical approach:
  - Start AP mode and DNS server
  - Intercept DNS queries and respond with the device IP
  - Serve a lightweight HTML page that performs a redirect to the configuration endpoint

[No sources needed since this section provides conceptual guidance without analyzing specific files]

### Display Update Timing and Memory Optimization
Timing:
- LCD updates occur every 3 seconds using millis() gating to avoid blocking operations.
- Heartbeat, scan requests, and WiFi checks use separate intervals to keep the system responsive.

Memory optimization techniques:
- Use static buffers for RFID frames and clear them after processing
- Avoid excessive String concatenation; reserve capacity where possible
- Limit substring operations to necessary lengths (e.g., first 16 characters for EPC)
- Reuse global variables for lastEPC, lastRSSI, lastPC to minimize allocations
- Keep HTTP payload construction efficient and close connections promptly

Relevant areas:
- Buffer management and parser: [main.cpp:583-673](file://src/main.cpp#L583-L673)
- LCD interval gating and page rendering: [main.cpp:160-268](file://src/main.cpp#L160-L268)
- HTTP payload construction and timeout: [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:160-268](file://src/main.cpp#L160-L268)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)

## Dependency Analysis
High-level dependencies within the sketch:
- main.cpp depends on:
  - LiquidCrystal_I2C for LCD output
  - WiFi and HTTPClient for network communication
  - HardwareSerial for RFID communication
  - millis() for non-blocking scheduling

```mermaid
graph LR
MAIN["main.cpp"] --> LCD["LiquidCrystal_I2C"]
MAIN --> WIFI["WiFi"]
MAIN --> HTTP["HTTPClient"]
MAIN --> SERIAL["HardwareSerial (RFID)"]
MAIN --> TIMER["millis() Timers"]
```

**Diagram sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Performance Considerations
- Non-blocking design: All periodic tasks use millis() to avoid blocking delays.
- Efficient parsing: The RFID parser validates headers, length, CRC, and end bytes before processing, minimizing wasted work.
- Minimal allocations: Global strings store last known values; substrings limit display output size.
- Connection reuse: HTTPClient is created per request but closed immediately after use to free resources.
- Scan throttling: RFID scan requests are limited by a fixed interval to prevent overwhelming the reader.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- LCD shows “WIFI: OFFLINE”:
  - Verify WiFi credentials and router availability
  - Ensure antenna and signal strength are adequate
  - Check serial logs for connection attempts and timeouts
- HTTP responses show errors:
  - Confirm server URL and port accessibility
  - Validate Content-Type and JSON payload format
  - Inspect errorToString output for detailed diagnostics
- RFID frames rejected:
  - Check CRC validation and end byte presence
  - Ensure buffer is large enough for expected frames
  - Review raw hex logs for malformed packets
- Display flickers or updates too often:
  - Confirm LCD_INTERVAL gating is active
  - Avoid calling updateLCD() outside the scheduled path

Relevant code areas:
- WiFi connection and retry logic: [main.cpp:733-799](file://src/main.cpp#L733-L799)
- HTTP error handling and status updates: [main.cpp:274-353](file://src/main.cpp#L274-L353)
- RFID frame validation and parsing: [main.cpp:583-673](file://src/main.cpp#L583-L673)

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-799](file://src/main.cpp#L733-L799)

## Conclusion
The current implementation provides a robust foundation for RFID monitoring with a multi-page LCD interface and HTTP reporting. While the web portal and captive portal are not yet implemented, the architecture supports adding these features by introducing a configuration mode toggled via a long-press button. The non-blocking design, careful buffer management, and timed updates ensure reliable operation on resource-constrained hardware. Future enhancements should focus on persistent configuration storage, secure credential handling, and a responsive web UI for seamless device setup and monitoring.

[No sources needed since this section summarizes without analyzing specific files]