# API Reference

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
10. [Appendices](#appendices)

## Introduction
This document describes the HTTP and serial communication interfaces implemented by the ESP32 RFID monitoring firmware. It focuses on:
- The outbound RESTful endpoint used to transmit RFID data and heartbeat status to a remote server.
- The JSON payload format for RFID data and heartbeat messages.
- The serial protocol used to communicate with the EL-UHF-RMT01 RFID reader.
- Security considerations, rate limiting recommendations, and versioning guidance for API evolution.
- Client implementation examples and debugging tools for testing endpoints.

Note: The device does not implement an inbound web configuration portal or authentication endpoints in this codebase. All documented HTTP behavior is client-side (device-to-server).

## Project Structure
The project contains a single firmware source file that implements:
- WiFi connection management
- Serial communication with the RFID reader
- Frame parsing and validation
- Outbound HTTP POST requests for RFID data and heartbeat
- LCD display updates

```mermaid
graph TB
A["ESP32 Firmware<br/>src/main.cpp"] --> B["WiFi Module"]
A --> C["HTTP Client<br/>POST to SERVER_URL"]
A --> D["Serial Port<br/>RFID Reader"]
A --> E["LCD I2C Display"]
C --> F["Remote Server<br/>(API Endpoint)"]
D --> G["EL-UHF-RMT01 RFID Reader"]
```

**Diagram sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

**Section sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Core Components
- WiFi connectivity and reconnection handling
- RFID serial protocol framing and parsing
- Outbound HTTP POST for RFID data and heartbeat
- LCD status display

Key responsibilities:
- Establish and maintain WiFi connectivity.
- Send periodic inventory commands to the RFID reader over UART.
- Parse incoming frames, validate checksums, and extract tag data.
- Transmit tag data and heartbeat to the configured server URL via HTTP POST.
- Update LCD pages with system status, IP address, tag count, last EPC/RSSI/PC, and HTTP response codes.

**Section sources**
- [main.cpp:13-18](file://src/main.cpp#L13-L18)
- [main.cpp:37-46](file://src/main.cpp#L37-L46)
- [main.cpp:52-55](file://src/main.cpp#L52-L55)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Architecture Overview
The firmware runs on an ESP32 and communicates with two external systems:
- Remote server via HTTP POST to a configurable URL.
- RFID reader via UART using a proprietary frame format.

```mermaid
sequenceDiagram
participant FW as "ESP32 Firmware"
participant WIFI as "WiFi Stack"
participant HTTP as "HTTPClient"
participant SRV as "Remote Server"
participant UART as "UART2"
participant RFID as "EL-UHF-RMT01"
FW->>WIFI : connect()
loop Every SCAN_INTERVAL
FW->>UART : send SINGLE_INVENTORY(0x22)
UART-->>FW : raw bytes
FW->>FW : parseRFIDBuffer() + processFrame()
alt Tag detected
FW->>HTTP : POST /api/esp32 (JSON)
HTTP-->>SRV : request
SRV-->>HTTP : 2xx/4xx/5xx
HTTP-->>FW : response code + body
else No tag
FW->>FW : update counters/status only
end
end
loop Every HEARTBEAT_INTERVAL
FW->>HTTP : POST /api/esp32 (heartbeat JSON)
HTTP-->>SRV : request
SRV-->>HTTP : 2xx/4xx/5xx
HTTP-->>FW : response code + body
end
```

**Diagram sources**
- [main.cpp:52-55](file://src/main.cpp#L52-L55)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

## Detailed Component Analysis

### HTTP API: Device-to-Server Endpoints
The firmware sends HTTP POST requests to a server URL defined at compile time. There are no inbound routes or authentication implemented in this firmware.

- Endpoint
  - Method: POST
  - Path: /api/esp32
  - Base URL: Defined by SERVER_URL constant
  - Content-Type: application/json

- Authentication
  - Not implemented in firmware.
  - Recommended: Implement token-based authentication on the server side.

- Rate Limiting
  - Not implemented in firmware.
  - Recommended: Enforce server-side rate limits per device identifier.

- Versioning
  - Not implemented in firmware.
  - Recommended: Use a path prefix such as /api/v1/... or a header like X-API-Version.

- Request Payloads
  - RFID Data POST
    - Fields:
      - device: string (device identifier)
      - status: string ("online")
      - counter: number (cumulative tag count)
      - rfid: string (EPC code in hex)
      - rssi: string (RSSI value in hex)
      - pc: string (PC value in hex)
      - raw: string (entire frame in hex)
  - Heartbeat POST
    - Same schema as RFID Data POST, but rfid, rssi, pc, and raw may be empty strings.

- Response Handling
  - Success: HTTP 2xx sets internal status to success.
  - Failure: Non-2xx or network error sets internal status to error states.
  - Last HTTP code is stored and displayed on LCD.

- Example Requests
  - RFID Data:
    - POST {SERVER_URL}/api/esp32
    - Headers: Content-Type: application/json
    - Body: JSON object with fields listed above
  - Heartbeat:
    - POST {SERVER_URL}/api/esp32
    - Headers: Content-Type: application/json
    - Body: JSON object with fields listed above (empty tag fields)

- Example Responses
  - 200 OK: Indicates successful processing.
  - 4xx/5xx: Indicates client/server errors; firmware logs and updates status.

```mermaid
flowchart TD
Start(["sendRFIDToServer(epc,rssi,pc,raw)"]) --> CheckWiFi{"WiFi Connected?"}
CheckWiFi --> |No| Offline["Set status=WIFI OFFLINE<br/>Return"]
CheckWiFi --> |Yes| BuildJSON["Build JSON payload"]
BuildJSON --> Post["HTTP.POST(json)"]
Post --> Code{"httpCode > 0?"}
Code --> |No| NetErr["lastHTTPCode=0<br/>status=SERVER ERROR"]
Code --> |Yes| Store["lastHTTPCode=httpCode"]
Store --> Range{"200 <= httpCode < 300?"}
Range --> |Yes| Ok["status=SEND SUCCESS"]
Range --> |No| HttpErr["status=HTTP ERROR"]
NetErr --> End(["End"])
Ok --> End
HttpErr --> End
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:13-18](file://src/main.cpp#L13-L18)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)

### Serial Communication Protocol: EL-UHF-RMT01
The firmware uses UART2 to communicate with the RFID reader.

- Physical Layer
  - Baud rate: 115200
  - Data bits: 8
  - Parity: None
  - Stop bits: 1
  - Pins: RX=17, TX=16

- Command Frames
  - Single Inventory Command:
    - Type: 0x02
    - Command: 0x22
    - Parameter Length: variable
    - Ends with CRC byte and 0x7E terminator

- Response Formats
  - Type 0x01: ACK/response from reader
  - Type 0x02: Inventory result containing RSSI (1 byte), PC (2 bytes), EPC (variable), CRC (2 bytes)
  - Error cases:
    - Type 0x01, Command 0xFF with parameter 0x15 indicates no tag detected
    - Other parameters indicate reader errors

- Validation
  - Header must start with 0xBB
  - Parameter length parsed from bytes 3–4
  - Expected frame length = 7 + parameterLength
  - End byte must be 0x7E
  - CRC computed over bytes 1..CRC_position-1 and compared to received CRC

- Processing Flow
  - Read bytes into buffer
  - Find header 0xBB
  - Validate expected length and end byte
  - Validate CRC
  - Dispatch to processFrame based on type/command
  - For inventory results, extract RSSI, PC, EPC, increment counter, and send to server

```mermaid
flowchart TD
RStart(["readRFID()"]) --> Avail{"RFID.available()?"}
Avail --> |No| REnd(["Exit"])
Avail --> |Yes| ReadByte["Read byte<br/>append to buffer"]
ReadByte --> Parse["parseRFIDBuffer()"]
Parse --> Header{"frame[0] == 0xBB?"}
Header --> |No| Drop1["removeBufferBytes(1)"] --> Parse
Header --> |Yes| Len["parameterLength = bytes[3..4]<br/>expected = 7 + parameterLength"]
Len --> TooLong{"expected > BUFFER_SIZE?"}
TooLong --> |Yes| Drop1
TooLong --> |No| Enough{"bufferLength >= expected?"}
Enough --> |No| Wait["Wait more bytes"] --> REnd
Enough --> |Yes| EndByte{"frame[end] == 0x7E?"}
EndByte --> |No| Drop1
EndByte --> |Yes| CRC["calculateCRC vs received CRC"]
CRC --> Match{"CRC match?"}
Match --> |No| Drop1
Match --> |Yes| Process["processFrame()"]
Process --> Remove["removeBufferBytes(expected)"] --> Parse
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)

**Section sources**
- [main.cpp:37-46](file://src/main.cpp#L37-L46)
- [main.cpp:117-130](file://src/main.cpp#L117-L130)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:678-709](file://src/main.cpp#L678-L709)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:819-824](file://src/main.cpp#L819-L824)

### Heartbeat Protocol
- Purpose: Maintain server connectivity awareness.
- Trigger: Every HEARTBEAT_INTERVAL (5000 ms).
- Behavior:
  - If WiFi connected, send POST to SERVER_URL with same JSON schema as RFID data but with empty tag fields.
  - Updates serverStatus based on HTTP response.

```mermaid
sequenceDiagram
participant FW as "ESP32 Firmware"
participant HTTP as "HTTPClient"
participant SRV as "Remote Server"
loop Every 5000 ms
FW->>FW : check WiFi
alt Connected
FW->>HTTP : POST /api/esp32 (heartbeat JSON)
HTTP-->>SRV : request
SRV-->>HTTP : 2xx/4xx/5xx
HTTP-->>FW : response code
FW->>FW : update serverStatus
else Disconnected
FW->>FW : skip heartbeat
end
end
```

**Diagram sources**
- [main.cpp:52-55](file://src/main.cpp#L52-L55)
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:866-876](file://src/main.cpp#L866-L876)

**Section sources**
- [main.cpp:359-366](file://src/main.cpp#L359-L366)
- [main.cpp:866-876](file://src/main.cpp#L866-L876)

### Web Configuration Portal
- Status: Not implemented in this firmware.
- Implication:
  - WiFi SSID/password and SERVER_URL are compiled constants.
  - To change credentials or server URL, rebuild firmware with updated constants.

Recommendations for future implementation:
- Add captive portal with HTML forms for WiFi credentials and server URL.
- Implement basic authentication or token exchange.
- Persist configuration to non-volatile storage.
- Provide GET endpoints for status and configuration retrieval.

[No sources needed since this section doesn't analyze specific source files]

## Dependency Analysis
The firmware depends on:
- Arduino core and ESP32 WiFi stack
- HTTPClient for outbound requests
- HardwareSerial for UART communication
- LiquidCrystal_I2C for LCD display

```mermaid
graph LR
Main["main.cpp"] --> WiFi["WiFi.h"]
Main --> HTTP["HTTPClient.h"]
Main --> Wire["Wire.h"]
Main --> LCD["LiquidCrystal_I2C.h"]
Main --> Serial["HardwareSerial"]
```

**Diagram sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)

**Section sources**
- [main.cpp:1-8](file://src/main.cpp#L1-L8)

## Performance Considerations
- Scan interval: 700 ms between inventory requests.
- Heartbeat interval: 5000 ms.
- WiFi check interval: 5000 ms.
- Buffer size: 300 bytes for RFID frames.
- HTTP timeout: 3000 ms.
- Recommendations:
  - Tune SCAN_INTERVAL based on tag density and throughput needs.
  - Consider batching multiple tags per HTTP request if supported by the server.
  - Implement exponential backoff on network errors.
  - Monitor memory usage and avoid excessive String allocations.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and diagnostics:
- WiFi offline:
  - Symptom: serverStatus shows "WIFI OFFLINE".
  - Action: Verify SSID/password and router availability; firmware attempts reconnect every WIFI_CHECK_INTERVAL.
- Network errors:
  - Symptom: serverStatus shows "SERVER ERROR" or "HTTP ERROR"; lastHTTPCode reflects failure.
  - Action: Check SERVER_URL, firewall rules, and server health.
- RFID frame errors:
  - Symptom: Logs indicate short frames, invalid EPC length, wrong end byte, or CRC mismatch.
  - Action: Verify reader wiring, baud rate, and command sequence.
- LCD status:
  - Use LCD pages to view IP address, tag count, last EPC/RSSI/PC, and HTTP response code.

Operational tips:
- Inspect serial output for detailed logs of frames, HTTP payloads, and errors.
- Confirm expected frame structure and CRC calculation.
- Validate server endpoint accepts the JSON schema and returns 2xx for success.

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:779-799](file://src/main.cpp#L779-L799)

## Conclusion
This firmware implements robust outbound HTTP communication for RFID data and heartbeat, along with reliable serial framing and parsing for the EL-UHF-RMT01 reader. While there is no built-in web configuration portal or authentication, the design allows straightforward extension to include secure configuration endpoints and versioned APIs. Adopting server-side authentication, rate limiting, and versioning will improve security and maintainability.

[No sources needed since this section summarizes without analyzing specific files]

## Appendices

### HTTP Request/Response Schemas
- RFID Data POST
  - Endpoint: POST {SERVER_URL}/api/esp32
  - Headers: Content-Type: application/json
  - Body:
    - device: string
    - status: string ("online")
    - counter: number
    - rfid: string (hex EPC)
    - rssi: string (hex)
    - pc: string (hex)
    - raw: string (hex frame)
- Heartbeat POST
  - Endpoint: POST {SERVER_URL}/api/esp32
  - Headers: Content-Type: application/json
  - Body: Same as RFID Data POST with empty tag fields

Expected responses:
- 200 OK: Success
- 4xx/5xx: Client/server error; firmware logs and updates status

[No sources needed since this section documents schemas derived from implementation]

### Client Implementation Examples
- cURL
  - RFID data: curl -X POST -H "Content-Type: application/json" -d '{"device":"ESP32-DEVKIT-V1","status":"online","counter":1,"rfid":"A1B2C3D4","rssi":"FF","pc":"0000","raw":"BB0022..."}' https://your.server/api/esp32
  - Heartbeat: curl -X POST -H "Content-Type: application/json" -d '{"device":"ESP32-DEVKIT-V1","status":"online","counter":1,"rfid":"","rssi":"","pc":"","raw":""}' https://your.server/api/esp32

- Python (requests)
  - import requests
  - url = "https://your.server/api/esp32"
  - headers = {"Content-Type": "application/json"}
  - payload = {"device": "ESP32-DEVKIT-V1", "status": "online", "counter": 1, "rfid": "A1B2C3D4", "rssi": "FF", "pc": "0000", "raw": "BB0022..."}
  - resp = requests.post(url, json=payload, headers=headers)

[No sources needed since this section provides general examples]

### Debugging Tools
- Serial monitor:
  - Enable at 115200 baud to observe frame parsing, HTTP payloads, and errors.
- Network capture:
  - Use Wireshark or browser devtools to inspect outbound POST requests.
- Server logs:
  - Log incoming JSON payloads and response codes for correlation with device logs.

[No sources needed since this section provides general guidance]