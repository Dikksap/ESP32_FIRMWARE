# Web Configuration Portal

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
This document describes the web-based configuration portal system for an ESP32 device that monitors RFID tags and reports them to a remote server. The current codebase focuses on WiFi connectivity, RFID frame parsing, LCD status display, and periodic HTTP heartbeats. A dedicated captive portal implementation is not present in the repository; however, this document explains how such a portal would integrate with the existing system, including:
- Access Point (AP) mode on 192.168.4.1
- Captive portal behavior and DNS resolution
- HTML form for entering WiFi credentials and server URL
- Route handlers for save, test, reset, and status operations
- Callback mechanism for switching between CONFIG and SCAN modes
- Security considerations, session management, and mobile UX optimization

Where applicable, we reference actual code paths from the repository to ground the discussion in the existing implementation.

## Project Structure
The project contains a single Arduino sketch that initializes hardware, connects to WiFi, reads RFID frames, displays status on an LCD, and periodically sends heartbeat data to a configured server.

```mermaid
graph TB
subgraph "ESP32 Application"
MAIN["main.cpp<br/>Setup/Loop"]
WIFI["WiFi STA Connection"]
RFID["RFID UART Parser"]
LCD["LCD I2C Display"]
HTTP["HTTP Client to Server"]
end
MAIN --> WIFI
MAIN --> RFID
MAIN --> LCD
MAIN --> HTTP
```

**Diagram sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

**Section sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Core Components
- WiFi connection manager: Connects to a preconfigured SSID/password and attempts reconnection when offline.
- RFID parser: Reads bytes from UART, validates frames (header, length, CRC, end byte), extracts EPC/RSSI/PC, and triggers server reporting.
- LCD updater: Cycles through multiple status pages (WiFi state, IP, tag count, last EPC, RSSI/PC, server status, HTTP response).
- Heartbeat sender: Periodically posts a minimal JSON payload to the configured server URL.

These components are orchestrated by setup() and loop(), which initialize peripherals, start timers, and schedule periodic tasks.

**Section sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)

## Architecture Overview
The application runs in two conceptual phases:
- Normal operation (SCAN mode): Device connects to an existing network, scans RFID tags, and sends data to the server.
- Configuration phase (CONFIG mode): Device acts as an AP to allow users to configure WiFi credentials and server URL via a captive portal.

In the current repository, only SCAN mode is implemented. The following diagram shows how a future CONFIG mode would fit into the existing architecture.

```mermaid
graph TB
subgraph "Device Modes"
CONFIG["CONFIG Mode<br/>AP + Captive Portal"]
SCAN["SCAN Mode<br/>STA + RFID + HTTP"]
end
subgraph "Network"
AP_NET["192.168.4.1 AP Network"]
EXT_NET["External WiFi Router"]
SERVER["Remote Server"]
end
subgraph "ESP32 Services"
WEB["Web Server / Routes"]
DNS["DNS Responder"]
CFG["Config Store"]
RFID["RFID Scanner"]
HTTP["HTTP Client"]
LCD["LCD UI"]
end
CONFIG --> WEB
CONFIG --> DNS
CONFIG --> CFG
SCAN --> RFID
SCAN --> HTTP
SCAN --> LCD
WEB --> CFG
DNS --> WEB
WEB --> |Save/Test/Reset/Status| CFG
HTTP --> SERVER
RFID --> HTTP
```

[No sources needed since this diagram shows conceptual workflow, not actual code structure]

## Detailed Component Analysis

### WiFi Access Point Setup on 192.168.4.1
- Purpose: Provide a local network for initial configuration when no external WiFi is available.
- Behavior: Start AP with SSID and password, assign static IP 192.168.4.1, and serve the captive portal.
- Integration point: Add AP initialization before or after connecting to external WiFi. If AP is active, route all HTTP requests to the portal.

Implementation guidance:
- Initialize AP with a fixed IP address 192.168.4.1.
- Keep STA mode disabled while in CONFIG mode to avoid conflicts.
- Use a flag to track current mode (CONFIG vs SCAN).

[No sources needed since this section provides general guidance]

### Captive Portal Functionality
- Purpose: Redirect clients to the configuration page automatically.
- Behavior: Intercept DNS queries for any domain and resolve them to 192.168.4.1. Serve the portal HTML over HTTP.
- Integration point: Start a DNS responder alongside the HTTP server. Ensure the DNS entries map to the portal’s root path.

Implementation guidance:
- Register wildcard DNS responses pointing to 192.168.4.1.
- Serve index.html at the root path.
- Handle favicon.ico and other common requests to prevent browser errors.

[No sources needed since this section provides general guidance]

### DNS Resolution
- Purpose: Transparently redirect all client DNS lookups to the portal.
- Behavior: Respond to UDP DNS requests with the AP IP address.
- Integration point: Run a lightweight DNS server that responds to all queries with 192.168.4.1.

Implementation guidance:
- Bind to UDP port 53.
- Parse DNS request headers and respond with A record set to 192.168.4.1.
- Avoid blocking the main loop; use non-blocking handling.

[No sources needed since this section provides general guidance]

### HTML Form Interface for WiFi Credentials and Server URL
- Fields:
  - SSID: Text input for the target WiFi network name.
  - Password: Password input for the target WiFi network.
  - Server URL: Text input for the remote API endpoint (e.g., http://192.168.1.207:3000/api/esp32).
- Validation:
  - SSID must be non-empty.
  - Password must meet minimum length requirements.
  - Server URL must be a valid HTTP/HTTPS URL format.
- Error handling:
  - Show inline messages for invalid inputs.
  - Persist partial inputs only after successful validation.
  - Provide clear feedback on save/test outcomes.

Mobile UX optimizations:
- Use responsive CSS and large touch targets.
- Auto-focus the first field.
- Disable submit while saving to prevent duplicate submissions.
- Show progress indicators during save/test operations.

[No sources needed since this section provides general guidance]

### HTTP Route Handlers: Save, Test, Reset, Status
- Save:
  - Validates inputs.
  - Persists SSID, password, and server URL to persistent storage.
  - Returns success/failure JSON.
- Test:
  - Attempts to connect to the provided SSID/password and reach the server URL.
  - Returns connectivity results without changing saved config.
- Reset:
  - Clears stored credentials and server URL.
  - Returns confirmation.
- Status:
  - Reports current mode (CONFIG/SCAN), WiFi status, IP address, and last operation result.

Callback mechanism for mode switching:
- After successful save, switch to SCAN mode:
  - Stop AP and DNS services.
  - Enable STA mode and connect to the new SSID.
  - Update mode flag and return status.
- On reset, remain in CONFIG mode and refresh the portal.

Implementation guidance:
- Use atomic updates to config store to avoid partial writes.
- Debounce rapid requests to prevent race conditions.
- Return consistent JSON payloads for programmatic clients.

[No sources needed since this section provides general guidance]

### Existing System Integration Points
- The current codebase already defines a default server URL and performs periodic heartbeats. A future CONFIG mode can update these values dynamically.
- The WiFi connection routine can be reused to attempt connections using saved credentials.
- The LCD UI can reflect portal status (e.g., “CONFIG MODE” vs “CONNECTED”).

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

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
CompareCRC --> |Yes| ProcessFrame["Process Frame<br/>Extract EPC/RSSI/PC"]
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

## Dependency Analysis
The application has clear separation between networking, hardware, and business logic:
- WiFi depends on the ESP32 WiFi library and uses a predefined SSID/password.
- RFID parsing depends on UART input and implements custom frame validation.
- HTTP client depends on the configured server URL and timeout settings.
- LCD display depends on I2C bus and a simple page cycling mechanism.

```mermaid
graph LR
MAIN["main.cpp"] --> WIFI["WiFi Library"]
MAIN --> RFID["UART + Parser"]
MAIN --> LCD["I2C LCD"]
MAIN --> HTTP["HTTPClient"]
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
- Non-blocking design: The loop schedules periodic tasks using millis() to avoid blocking delays.
- Buffer management: RFID buffer is bounded and resets on overflow to prevent memory issues.
- Timeout handling: HTTP requests have explicit timeouts to avoid hanging the device.
- LCD throttling: Updates are rate-limited to reduce I2C traffic.

Recommendations for CONFIG mode:
- Keep DNS and HTTP handlers lightweight and non-blocking.
- Use small, cached HTML responses to minimize memory usage.
- Debounce save/test requests to prevent repeated processing.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- No WiFi connection:
  - Verify SSID/password and router availability.
  - Check retry logic and timeout behavior.
- HTTP errors:
  - Inspect server status codes and error strings.
  - Validate server URL format and reachability.
- RFID parsing failures:
  - Confirm header/end bytes and CRC validation.
  - Ensure buffer size accommodates expected frames.
- LCD not updating:
  - Check I2C initialization and timing intervals.

Operational tips:
- Use serial logs to trace connection states and HTTP responses.
- Monitor timer intervals to ensure tasks run as expected.
- Reset the device if it enters an inconsistent state.

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)

## Conclusion
The current repository implements SCAN mode with robust RFID parsing, LCD status display, and periodic HTTP heartbeats. To enable initial device provisioning, a CONFIG mode with an AP on 192.168.4.1 and a captive portal should be added. This includes DNS redirection, an HTML form for credentials and server URL, route handlers for save/test/reset/status, and a callback mechanism to switch modes securely. Integrating these features will provide a seamless user experience for first-time setup while preserving the reliability of the existing scanning and reporting pipeline.