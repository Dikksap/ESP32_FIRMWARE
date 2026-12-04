# Web Configuration Portal

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
</cite>

## Update Summary
**Changes Made**
- Updated to reflect that WiFi configuration portal functionality has been completely removed from codebase
- Removed all sections related to CONFIG mode implementation including AP setup, captive portal, DNS resolution, HTML forms, and route handlers
- Updated architecture diagrams to show only SCAN mode functionality
- Revised conclusion to reflect current implementation without CONFIG mode
- Maintained focus on existing RFID scanning, HTTP heartbeat, and LCD display functionality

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
This document describes the ESP32 device application for RFID tag monitoring and reporting to a remote server. The current codebase focuses exclusively on WiFi connectivity in Station (STA) mode, RFID frame parsing, LCD status display, and periodic HTTP heartbeats. **The WiFi configuration portal functionality has been completely removed from the codebase**, and the device now operates solely in SCAN mode with preconfigured network settings stored in NVS (Non-Volatile Storage).

The application handles:
- WiFi connection to preconfigured networks
- RFID tag scanning and frame parsing
- LCD status display with multiple information pages
- Periodic HTTP heartbeats to a configured server
- Server-controlled scan modes (idle, single, multi)

Where applicable, we reference actual code paths from the repository to ground the discussion in the existing implementation.

## Project Structure
The project contains a single Arduino sketch that initializes hardware, connects to WiFi using stored credentials, reads RFID frames, displays status on an LCD, and periodically sends heartbeat data to a configured server. Network configuration is handled through NVS storage rather than a web portal.

```mermaid
graph TB
subgraph "ESP32 Application"
MAIN["main.cpp<br/>Setup/Loop"]
WIFI["WiFi STA Connection"]
RFID["RFID UART Parser"]
LCD["LCD I2C Display"]
HTTP["HTTP Client to Server"]
NVS["NVS Config Store"]
end
MAIN --> WIFI
MAIN --> RFID
MAIN --> LCD
MAIN --> HTTP
MAIN --> NVS
WIFI --> |Uses stored SSID/password| NVS
HTTP --> SERVER["Remote Server"]
```

**Diagram sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Core Components
- **WiFi connection manager**: Connects to preconfigured SSID/password from NVS and attempts reconnection when offline.
- **RFID parser**: Reads bytes from UART, validates frames (header, length, CRC, end byte), extracts EPC/RSSI/PC, and triggers server reporting.
- **LCD updater**: Cycles through multiple status pages (WiFi state, IP, tag count, last EPC, RSSI/PC, server status, HTTP response).
- **Heartbeat sender**: Periodically posts a minimal JSON payload to the configured server URL.
- **NVS configuration store**: Loads and saves WiFi credentials and server URL in non-volatile storage.

These components are orchestrated by setup() and loop(), which initialize peripherals, start timers, and schedule periodic tasks.

**Section sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)

## Architecture Overview
The application runs exclusively in SCAN mode with no configuration portal functionality. The device connects to a preconfigured WiFi network, scans RFID tags, and sends data to the server. Network configuration is managed through NVS storage rather than a web-based interface.

```mermaid
graph TB
subgraph "Device Operation"
SCAN["SCAN Mode<br/>STA + RFID + HTTP"]
end
subgraph "Network"
EXT_NET["External WiFi Router"]
SERVER["Remote Server"]
end
subgraph "ESP32 Services"
WIFI["WiFi STA Connection"]
RFID["RFID Scanner"]
HTTP["HTTP Client"]
LCD["LCD UI"]
NVS["NVS Config Store"]
end
SCAN --> WIFI
SCAN --> RFID
SCAN --> HTTP
SCAN --> LCD
WIFI --> |Uses stored credentials| NVS
HTTP --> SERVER
RFID --> HTTP
```

[No sources needed since this diagram shows conceptual workflow, not actual code structure]

## Detailed Component Analysis

### WiFi Connection Management
- **Purpose**: Establish and maintain connection to preconfigured WiFi network.
- **Behavior**: Uses stored SSID/password from NVS, attempts reconnection when disconnected, and maintains connection status.
- **Integration point**: Called during startup if valid configuration exists, and periodically checked for reconnection.

Implementation details:
- Stores WiFi credentials in NVS under namespace "rfidcfg"
- Attempts connection with 20-second timeout
- Provides detailed serial logging for connection status
- Supports automatic reconnection when WiFi becomes available

**Section sources**
- [main.cpp:997-1056](file://src/main.cpp#L997-L1056)
- [main.cpp:1062-1082](file://src/main.cpp#L1062-L1082)

### RFID Frame Processing Flow
The parser validates incoming frames, checks CRC, extracts fields, and triggers server reporting.

```mermaid
flowchart TD
Start(["Read Bytes"]) --> CheckHeader["Check Header Byte"]
CheckHeader --> |Invalid| SkipByte["Skip Byte"]
CheckHeader --> |Valid| ReadLength["Read Parameter Length"]
ReadLength --> CheckBuffer["Buffer Enough Data?"]
CheckBuffer --> |No| WaitMore["Wait More Bytes"]
CheckBuffer --> |Yes| CheckEnd["Check End Byte"]
CheckEnd --> |Invalid| SkipByte
CheckEnd --> |Valid| ComputeCRC["Compute CRC"]
ComputeCRC --> CompareCRC{"CRC Match?"}
CompareCRC --> |No| SkipByte
ComputeCRC --> |Yes| ProcessFrame["Process Frame<br/>Extract EPC/RSSI/PC"]
ProcessFrame --> SendServer["Send to Server"]
SendServer --> Done(["Done"])
SkipByte --> Start
WaitMore --> Start
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

### HTTP Heartbeat Sequence
Periodic heartbeats send minimal data to the server when connected.

```mermaid
sequenceDiagram
participant Loop as "Main Loop"
participant Timer as "Heartbeat Timer"
participant HTTP as "HTTP Client"
participant Server as "Remote Server"
Loop->>Timer : Check interval
Timer-->>Loop : Due
Loop->>HTTP : POST heartbeat JSON
HTTP->>Server : Send request
Server-->>HTTP : Response code
HTTP-->>Loop : Update status
```

**Diagram sources**
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

### Server Command Control
The device polls the server for commands to control scanning behavior.

```mermaid
sequenceDiagram
participant Loop as "Main Loop"
participant HTTP as "HTTP Client"
participant Server as "Remote Server"
Loop->>HTTP : GET /command
HTTP->>Server : Request scan mode
Server-->>HTTP : JSON {mode, single, seq}
HTTP-->>Loop : Parse command
Loop->>Loop : Apply scan mode changes
```

**Diagram sources**
- [main.cpp:509-587](file://src/main.cpp#L509-L587)
- [main.cpp:460-503](file://src/main.cpp#L460-L503)

**Section sources**
- [main.cpp:509-587](file://src/main.cpp#L509-L587)
- [main.cpp:460-503](file://src/main.cpp#L460-L503)

### LCD Status Display
The LCD cycles through multiple status pages showing device information.

```mermaid
flowchart TD
Page0["Page 0: System Status<br/>WiFi Connected/Offline"] --> Page1["Page 1: IP Address"]
Page1 --> Page2["Page 2: RFID Status<br/>Tag Count"]
Page2 --> Page3["Page 3: Last EPC"]
Page3 --> Page4["Page 4: RSSI/PC Values"]
Page4 --> Page5["Page 5: Server Status"]
Page5 --> Page6["Page 6: HTTP Response Code"]
Page6 --> Page7["Page 7: Scan Mode"]
Page7 --> Page0
```

**Diagram sources**
- [main.cpp:206-331](file://src/main.cpp#L206-L331)

**Section sources**
- [main.cpp:206-331](file://src/main.cpp#L206-L331)

## Dependency Analysis
The application has clear separation between networking, hardware, and business logic:
- WiFi depends on the ESP32 WiFi library and uses predefined SSID/password from NVS.
- RFID parsing depends on UART input and implements custom frame validation.
- HTTP client depends on the configured server URL and timeout settings.
- LCD display depends on I2C bus and a simple page cycling mechanism.
- Configuration management depends on NVS storage for persistent settings.

```mermaid
graph LR
MAIN["main.cpp"] --> WIFI["WiFi Library"]
MAIN --> RFID["UART + Parser"]
MAIN --> LCD["I2C LCD"]
MAIN --> HTTP["HTTPClient"]
MAIN --> NVS["Preferences/NVS"]
HTTP --> SERVER["Remote Server"]
```

**Diagram sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

**Section sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

## Performance Considerations
- **Non-blocking design**: The loop schedules periodic tasks using millis() to avoid blocking delays.
- **Buffer management**: RFID buffer is bounded and resets on overflow to prevent memory issues.
- **Timeout handling**: HTTP requests have explicit timeouts to avoid hanging the device.
- **LCD throttling**: Updates are rate-limited to reduce I2C traffic.
- **Memory efficiency**: Minimal string operations and efficient buffer usage.

Recommendations for future enhancements:
- Keep all operations lightweight and non-blocking.
- Use efficient data structures to minimize memory usage.
- Debounce rapid requests to prevent repeated processing.

## Troubleshooting Guide
Common issues and resolutions:
- **No WiFi connection**:
  - Verify SSID/password in NVS storage
  - Check retry logic and timeout behavior
  - Ensure router availability and signal strength
- **HTTP errors**:
  - Inspect server status codes and error strings
  - Validate server URL format and reachability
  - Check network connectivity and firewall settings
- **RFID parsing failures**:
  - Confirm header/end bytes and CRC validation
  - Ensure buffer size accommodates expected frames
  - Verify UART communication parameters
- **LCD not updating**:
  - Check I2C initialization and timing intervals
  - Verify power supply and wiring connections

Operational tips:
- Use serial logs to trace connection states and HTTP responses
- Monitor timer intervals to ensure tasks run as expected
- Reset the device if it enters an inconsistent state
- Check NVS storage integrity if configuration issues occur

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)

## Conclusion
The current repository implements a focused SCAN mode application with robust RFID parsing, LCD status display, and periodic HTTP heartbeats. **The WiFi configuration portal functionality has been completely removed from the codebase**, and the device now operates exclusively in SCAN mode with network configuration managed through NVS storage. 

The application provides reliable RFID tag scanning and reporting capabilities without the complexity of a web-based configuration interface. Network credentials and server URLs are stored persistently in NVS, allowing the device to automatically connect to configured networks upon startup. This streamlined approach reduces memory usage and processing overhead while maintaining core functionality for RFID monitoring applications.

For initial device provisioning, network configuration must be handled through alternative methods such as direct code compilation with hardcoded credentials, external configuration tools, or other provisioning mechanisms outside the scope of this application.