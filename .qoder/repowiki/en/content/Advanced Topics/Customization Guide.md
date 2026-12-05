# Customization Guide

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [server.js](file://server.js)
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
10. [Appendices](#appendices)

## Introduction
This guide explains how to customize and extend the RFID monitoring system. It covers adding new RFID protocols, extending the dashboard with custom widgets and charts, implementing custom MQTT integrations, adapting hardware for different readers and displays, and extending configuration and API endpoints. The goal is to help you add features while keeping the core behavior stable and compatible.

The system consists of:
- An ESP32 firmware that reads UHF RFID frames, validates them, publishes telemetry over MQTT, and accepts scan control commands.
- A Node.js server that embeds an MQTT broker, bridges device messages into a dashboard state, exposes HTTP APIs, and pushes real-time updates via Server-Sent Events.
- Configuration stored in non-volatile storage on the ESP32, including WiFi credentials and MQTT broker settings.

## Project Structure
At a high level, customization spans these areas:
- Firmware protocol parsing and validation in the main ESP32 sketch.
- Configuration schema and NVS persistence.
- Dashboard HTML, JavaScript, and server-side state management.
- MQTT topic conventions and command payloads.
- Build configuration for dependencies.

```mermaid
graph TB
subgraph "ESP32 Firmware"
M["main.cpp"]
CfgH["app_config.h"]
CfgCpp["app_config.cpp"]
end
subgraph "Node.js Server"
SJS["server.js"]
end
subgraph "Hardware"
Reader["UHF RFID Reader"]
LCD["I2C LCD"]
end
Reader --> M
M --> |"MQTT telemetry"| SJS
SJS --> |"HTTP + SSE"| Browser["Browser Dashboard"]
SJS --> |"MQTT commands"| M
M --> LCD
```

**Diagram sources**
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [server.js:1-1404](file://server.js#L1-L1404)

**Section sources**
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [server.js:1-1404](file://server.js#L1-L1404)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Core Components
- RFID frame parser and validator: parses raw UART frames, checks checksums, validates EPC length and CRC, and extracts RSSI, PC, and EPC.
- MQTT client and publisher: connects to broker, publishes telemetry and heartbeat, subscribes to commands, and supports optional authentication.
- Device identity and topic builder: derives device ID from MAC address and builds telemetry/status/command topics from a base prefix.
- Dashboard server: hosts HTML/JS, runs embedded MQTT broker, bridges telemetry/status to dashboard state, exposes REST-like endpoints, and pushes live updates.
- Configuration store: loads/saves WiFi and MQTT settings to NVS, validates inputs, and migrates legacy URL-based configuration.

Key extension points:
- Protocol handler and validation logic in the main sketch.
- Topic mapping and payload transformation in both firmware and server.
- Dashboard UI and data rendering functions.
- Configuration structure and validation rules.

**Section sources**
- [main.cpp:443-697](file://src/main.cpp#L443-L697)
- [main.cpp:1005-1153](file://src/main.cpp#L1005-L1153)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:1043-1189](file://server.js#L1043-L1189)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:29-158](file://src/app_config.cpp#L29-L158)

## Architecture Overview
The runtime flow connects reader frames to validated telemetry, then to the dashboard via MQTT and SSE.

```mermaid
sequenceDiagram
participant Reader as "RFID Reader"
participant FW as "ESP32 Firmware"
participant Broker as "Embedded MQTT Broker"
participant Bridge as "Server Bridge"
participant Dash as "Dashboard UI"
Reader->>FW : Raw UART frames
FW->>FW : Parse + validate frame
FW->>Broker : Publish telemetry/status
Broker-->>Bridge : Deliver message
Bridge->>Bridge : Update snapshot state
Bridge-->>Dash : SSE event or /api/data
Dash->>Dash : Render cards, tables, controls
Dash->>Bridge : POST /api/control
Bridge->>Broker : Publish command (retained)
Broker-->>FW : Command delivery
FW->>Reader : Start/stop inventory
```

**Diagram sources**
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [server.js:1043-1189](file://server.js#L1043-L1189)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Detailed Component Analysis

### Adding New RFID Protocols
To support a new reader protocol:
- Define constants for header, end byte, type, command, and parameter layout.
- Implement a parser that fills a structured result with RSSI, PC, EPC length, tag CRC, and EPC string.
- Add validation rules for parameter length, EPC length bounds, PC-to-EPC consistency, hex format, and tag CRC.
- Integrate the parser into the frame processing path and ensure debug dumps show relevant fields.

Recommended steps:
- Create a new validation function similar to the existing inventory frame validator.
- Extend the frame verdict enum to include protocol-specific errors.
- Add a dispatch branch in the frame processor to route frames by type and command.
- Ensure deduplication and MQTT publishing use the same normalized EPC field.

```mermaid
flowchart TD
Start(["Frame Received"]) --> CheckHeader["Check Header + End Byte + Frame CRC"]
CheckHeader --> |Invalid| Reject["Reject Frame"]
CheckHeader --> |Valid| Classify["Classify Type + Command"]
Classify --> Inventory{"Inventory Notification?"}
Inventory --> |Yes| Validate["Validate Parameter Length<br/>EPC Bounds<br/>PC vs EPC<br/>Tag CRC"]
Inventory --> |No| Other["Handle Other Commands"]
Validate --> Verdict{"Valid?"}
Verdict --> |Yes| Emit["Emit Telemetry"]
Verdict --> |No| LogReject["Log Rejection Reason"]
Emit --> Dedupe["Deduplicate EPC"]
Dedupe --> Publish["Publish MQTT"]
LogReject --> End(["End"])
Reject --> End
```

**Diagram sources**
- [main.cpp:443-697](file://src/main.cpp#L443-L697)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)

Best practices:
- Keep EPC normalization consistent across parsers.
- Preserve raw frame in telemetry for diagnostics.
- Use bounded buffers and drain limits to avoid blocking MQTT/LCD tasks.
- Add per-protocol debug flags and rate-limited dumps.

**Section sources**
- [main.cpp:88-140](file://src/main.cpp#L88-L140)
- [main.cpp:443-697](file://src/main.cpp#L443-L697)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)

### Extending Dashboard Features
The dashboard is served as an HTML template embedded in the server. You can extend it by modifying the template and its inline JavaScript.

Common extensions:
- Add new summary cards by inserting DOM elements and updating the render function.
- Add charts by integrating a lightweight charting library and pushing series data through SSE events.
- Add filters for tags, RSSI thresholds, or time windows by maintaining local state and re-rendering tables.
- Add export functionality by serializing activities and tags to CSV.

Integration points:
- The snapshot object returned by the server includes fields like totalPackets, uniqueTagCount, duplicateReads, tags, and activities.
- The render function maps snapshot fields to DOM nodes.
- EventSource receives snapshots whenever state changes.

```mermaid
sequenceDiagram
participant UI as "Dashboard JS"
participant Server as "server.js"
participant State as "Snapshot State"
UI->>Server : GET /api/events
Server-->>UI : Initial snapshot
loop On telemetry/status change
State->>State : Update counters/tags/activities
State-->>UI : SSE event with snapshot
UI->>UI : renderDashboard(snapshot)
end
UI->>Server : POST /api/control {mode}
Server-->>UI : Ack with seq/message
```

**Diagram sources**
- [server.js:367-614](file://server.js#L367-L614)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1202-1355](file://server.js#L1202-L1355)

Best practices:
- Avoid heavy synchronous work inside render; batch DOM updates.
- Debounce user actions that trigger network calls.
- Keep chart libraries minimal and lazy-load if needed.
- Preserve backward compatibility by guarding against missing fields in the snapshot.

**Section sources**
- [server.js:59-614](file://server.js#L59-L614)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1202-1355](file://server.js#L1202-L1355)

### Implementing Custom MQTT Integrations
The firmware publishes telemetry and status on topics derived from a base prefix. The server bridges telemetry/status to the dashboard and sends retained commands back to devices.

Customization options:
- Change broker host, port, username, password, and topic base via configuration.
- Transform payloads by adding fields in firmware JSON or server bridge before updating snapshot.
- Map additional device metrics by extending the snapshot object and dashboard render.
- Use separate topic namespaces for multi-device deployments.

Topic conventions:
- Telemetry: `<topicBase>/<deviceId>/telemetry`
- Status: `<topicBase>/<deviceId>/status`
- Command: `<topicBase>/<deviceId>/cmd`

Command payload:
- mode: idle | single | multi
- single: boolean flag for one-shot scan
- seq: monotonically increasing sequence number for idempotent commands

```mermaid
sequenceDiagram
participant FW as "ESP32 Firmware"
participant Broker as "MQTT Broker"
participant Bridge as "Server Bridge"
participant Dash as "Dashboard"
FW->>Broker : Publish telemetry/status
Broker-->>Bridge : Deliver message
Bridge->>Bridge : Parse + update snapshot
Bridge-->>Dash : SSE event
Dash->>Bridge : POST /api/control {mode,single,seq}
Bridge->>Broker : Publish command (retain=true)
Broker-->>FW : Command delivery
```

**Diagram sources**
- [main.cpp:1005-1153](file://src/main.cpp#L1005-L1153)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [server.js:1043-1189](file://server.js#L1043-L1189)
- [server.js:1202-1355](file://server.js#L1202-L1355)

Best practices:
- Validate all configuration values before saving to NVS.
- Use retained commands so newly connected devices receive the latest mode.
- Rate-limit debug logs and frame dumps to protect loop timing.
- Handle offline conditions gracefully with retries and LWT.

**Section sources**
- [app_config.h:19-42](file://src/app_config.h#L19-L42)
- [app_config.cpp:29-158](file://src/app_config.cpp#L29-L158)
- [main.cpp:1005-1153](file://src/main.cpp#L1005-L1153)
- [server.js:1043-1189](file://server.js#L1043-L1189)

### Hardware Modifications
The firmware targets a specific UHF reader module and I2C LCD display. To adapt to other hardware:
- Adjust UART pins, baud rate, buffer sizes, and drain limits for the new reader.
- Update wiring comments and probe routines to verify pin mapping at boot.
- Modify LCD initialization and pages to match display size or controller.
- Tune intervals for heartbeat, WiFi check, and stats logging based on CPU load.

Guidelines:
- Keep RX/TX definitions explicit and document expected reader TX/RX mapping.
- Increase UART RX buffer when high throughput causes dropped bytes.
- Limit drain per read call to keep MQTT and LCD responsive.
- Provide diagnostic output for CRC mismatches and parameter length errors.

**Section sources**
- [main.cpp:57-140](file://src/main.cpp#L57-L140)
- [main.cpp:849-999](file://src/main.cpp#L849-L999)

### Configuration Extension Patterns
Configuration is defined by a structure and persisted via NVS. Validation ensures required fields are present and safe.

Extension patterns:
- Add new fields to the configuration structure.
- Add keys and migration logic in the NVS loader/saver.
- Enforce constraints in validation helpers.
- Expose new fields in the configuration portal and dashboard where applicable.

Current fields:
- WiFi SSID and password.
- MQTT host, port, username, password.
- Topic base prefix.

Validation rules:
- Host must not contain spaces, slashes, colons, or backslashes.
- Topic base must not start/end with slash, must not contain wildcards or control characters.
- Port must be non-zero.

Migration:
- Legacy HTTP URL is parsed to extract host and default to MQTT port and topic base.

**Section sources**
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:29-158](file://src/app_config.cpp#L29-L158)
- [app_config.cpp:160-270](file://src/app_config.cpp#L160-L270)

### Plugin Architecture and API Endpoints
There is no formal plugin system, but the codebase provides clear extension points:
- Protocol handlers: add new parsers and validators in the firmware.
- Message transformers: modify server bridge logic to enrich or filter telemetry.
- Dashboard plugins: extend HTML/JS to add widgets, charts, and controls.
- API endpoints: add new routes in the HTTP server for third-party integrations.

Existing endpoints:
- GET `/api/events`: Server-Sent Events stream with snapshot.
- GET `/api/data`: Snapshot JSON.
- POST `/api/control`: Control scan mode with JSON body.
- POST `/api/reset`: Reset statistics.

Third-party integration tips:
- Subscribe to telemetry/status topics directly via MQTT for external systems.
- Use `/api/data` for polling dashboards without SSE.
- Send commands via MQTT to `<topicBase>/<deviceId>/cmd`.

**Section sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1361-1395](file://server.js#L1361-L1395)

## Dependency Analysis
The firmware depends on Arduino, WiFi, PubSubClient, Wire, LiquidCrystal_I2C, and ArduinoJson. The server depends on Node.js http/net, Aedes, and mqtt. PlatformIO configures the ESP32 environment and dependencies.

```mermaid
graph LR
PIO["platformio.ini"] --> FW["ESP32 Firmware"]
FW --> MQTT["PubSubClient"]
FW --> JSON["ArduinoJson"]
FW --> LCD["LiquidCrystal_I2C"]
SJS["server.js"] --> Aedes["Aedes Broker"]
SJS --> MQTTLib["mqtt Client"]
SJS --> HTTP["http + net"]
```

**Diagram sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [server.js:1-23](file://server.js#L1-L23)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [server.js:1-23](file://server.js#L1-L23)

## Performance Considerations
- UART buffer sizing and drain limits prevent blocking during high-frequency notifications.
- Debug frame dumping is rate-limited to avoid slowing the main loop.
- Server-side deduplication window reduces redundant activity entries.
- Tag index is capped to a maximum count; oldest entries are evicted when exceeded.
- Heartbeat interval and retry intervals balance responsiveness with network overhead.

Recommendations:
- Monitor Serial logs for rejected frames and adjust validation thresholds only after diagnosing root cause.
- Reduce payload size by omitting raw frames in production unless needed.
- Use QoS 1 for commands and rely on application-level heartbeats for reliability.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- No tags detected: verify reader wiring, baud rate, and command sequences. Check error responses and “no tag” codes.
- Frame rejected: inspect frame checksum, parameter length, EPC bounds, PC/EPC mismatch, and tag CRC. Enable debug dumps temporarily.
- MQTT offline: confirm broker host/port, credentials, and WiFi connectivity. Check LWT status and retry intervals.
- Dashboard shows offline: ensure device publishes status and telemetry; verify bridge subscription and SSE connection.

Diagnostic aids:
- Frame dump reports raw bytes, type, command, parameter length, RSSI, PC, EPC, tag CRC received/calculated, and frame checksum.
- Config validation logs indicate invalid host/topic/base values.
- Server logs report duplicate suppression, bridge errors, and command results.

**Section sources**
- [main.cpp:706-843](file://src/main.cpp#L706-L843)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)
- [app_config.cpp:29-158](file://src/app_config.cpp#L29-L158)
- [server.js:800-924](file://server.js#L800-L924)

## Conclusion
You can extend this system by adding protocol parsers and validators, transforming MQTT payloads, enhancing the dashboard with new widgets and charts, and adapting hardware configurations. Maintain compatibility by preserving topic conventions, validating configuration, and keeping performance-sensitive paths efficient. Use the provided extension points and best practices to integrate third-party systems safely.

[No sources needed since this section summarizes without analyzing specific files]

## Appendices

### Common Customization Scenarios
- Add a new reader protocol:
  - Define constants and parser structures.
  - Implement validation and integrate into frame processing.
  - Add debug reporting and tests for edge cases.
- Extend dashboard with a chart:
  - Add DOM elements and update render function.
  - Push series data via SSE or poll `/api/data`.
  - Debounce updates and handle missing fields.
- Customize MQTT integration:
  - Update broker settings in configuration.
  - Transform payloads in server bridge.
  - Subscribe to telemetry/status for external consumers.
- Adapt hardware:
  - Change UART pins/baud and buffer sizes.
  - Update LCD initialization and pages.
  - Tune intervals and drains for stability.

[No sources needed since this section provides general guidance]