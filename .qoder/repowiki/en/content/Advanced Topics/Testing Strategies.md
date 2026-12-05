# Testing Strategies

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
- [platformio.ini](file://platformio.ini)
- [server.js](file://server.js)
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
This document defines a comprehensive testing strategy for the RFID monitoring system. It covers unit testing for firmware components such as RFID frame parsing, MQTT communication, and configuration management; integration testing across end-to-end workflows from tag detection to dashboard display; hardware validation procedures; performance testing under high tag density; and automated continuous integration pipelines for both embedded and server components. The guidance is grounded in the actual implementation found in the repository.

## Project Structure
The project consists of:
- ESP32 Arduino firmware with RFID protocol handling, MQTT telemetry, and a configuration portal.
- A Node.js server that embeds an MQTT broker, exposes a dashboard via HTTP and Server-Sent Events, and bridges MQTT messages into live UI state.
- PlatformIO configuration for building and flashing the ESP32 firmware.

```mermaid
graph TB
subgraph "ESP32 Firmware"
M["main.cpp"]
CfgH["app_config.h"]
CfgC["app_config.cpp"]
PortalH["config_portal.h"]
PortalC["config_portal.cpp"]
end
subgraph "Server"
Srv["server.js"]
end
subgraph "Hardware"
Reader["EL-UHF-RMT01 RFID Reader"]
LCD["I2C LCD"]
end
subgraph "Network"
WiFi["WiFi AP/STA"]
Broker["MQTT Broker (Aedes)"]
end
M --> |"UART frames"| Reader
M --> |"MQTT telemetry/status/cmd"| Broker
M --> |"I2C updates"| LCD
PortalC --> |"HTTP + DNS"| WiFi
Srv --> |"HTTP + SSE"| Browser["Dashboard Browser"]
Srv --> |"Subscribe/Publish"| Broker
Broker --> |"Client connections"| M
```

**Diagram sources**
- [main.cpp:1-200](file://src/main.cpp#L1-L200)
- [config_portal.cpp:1-120](file://src/config_portal.cpp#L1-L120)
- [server.js:1-60](file://server.js#L1-L60)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [main.cpp:1-200](file://src/main.cpp#L1-L200)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-120](file://src/config_portal.cpp#L1-L120)
- [server.js:1-60](file://server.js#L1-L60)

## Core Components
- RFID frame parser and validator: Validates header, type, command, parameter length, RSSI, PC, EPC length/format, tag CRC, and frame checksum. Rejects invalid frames and reports detailed diagnostics.
- MQTT client: Connects with optional credentials, publishes telemetry and status, subscribes to commands, handles retries, and supports heartbeat and single/multi scan control.
- Configuration store: Loads/saves/clears SSID, WiFi password, MQTT host/port/user/password/topic base, validates inputs, and migrates legacy HTTP URL to MQTT settings.
- Configuration portal: Hosts a captive portal for WiFi scanning, broker connectivity test, form validation, save/reset, and status reporting.
- Server-side dashboard: Embeds MQTT broker, bridges telemetry/status to HTTP/SSE endpoints, tracks unique tags, deduplicates reads, and exposes control APIs.

**Section sources**
- [main.cpp:440-697](file://src/main.cpp#L440-L697)
- [main.cpp:1052-1288](file://src/main.cpp#L1052-L1288)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:29-158](file://src/app_config.cpp#L29-L158)
- [config_portal.cpp:314-769](file://src/config_portal.cpp#L314-L769)
- [server.js:738-924](file://server.js#L738-L924)

## Architecture Overview
The system flows from RFID reader frames through ESP32 parsing and validation to MQTT telemetry, then to the server’s embedded broker and dashboard. Commands originate from the dashboard or portal, travel over MQTT to the device, and change scan modes.

```mermaid
sequenceDiagram
participant Tag as "RFID Tag"
participant Reader as "EL-UHF-RMT01"
participant FW as "ESP32 Firmware"
participant Broker as "MQTT Broker"
participant Srv as "Node.js Server"
participant Dash as "Dashboard UI"
Tag->>Reader : "Inventory response"
Reader-->>FW : "UART notification frame"
FW->>FW : "Parse + validate frame"
FW->>Broker : "Publish telemetry/status"
Srv->>Broker : "Subscribe telemetry/status"
Broker-->>Srv : "Telemetry payload"
Srv->>Dash : "SSE snapshot update"
Dash->>Srv : "POST /api/control"
Srv->>Broker : "Publish cmd (retained)"
Broker-->>FW : "Command topic"
FW->>Reader : "Start/stop inventory"
```

**Diagram sources**
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)
- [main.cpp:1052-1288](file://src/main.cpp#L1052-L1288)
- [server.js:1043-1189](file://server.js#L1043-L1189)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Detailed Component Analysis

### Unit Testing Strategy for Firmware

#### RFID Frame Parsing and Validation
Test cases should cover:
- Valid inventory notifications with correct RSSI, PC, EPC length, tag CRC, and frame checksum.
- Rejection paths: too short frames, wrong type/command, inconsistent parameter length, invalid EPC length or format, PC/EPC mismatch, tag CRC mismatch, bad end byte, and bad frame checksum.
- Edge conditions: minimum and maximum EPC lengths, odd-length EPC, zero PC, malformed hex EPC, oversized parameters.
- Diagnostics: ensure verdict names and debug dumps are produced when enabled.

```mermaid
flowchart TD
Start(["Input frame"]) --> CheckLen{"Frame >= overhead?"}
CheckLen --> |No| Short["Reject: TOO_SHORT"]
CheckLen --> |Yes| TypeCmd{"Type=NOTIFICATION<br/>CMD=INVENTORY?"}
TypeCmd --> |No| NotInv["Reject: NOT_INVENTORY"]
TypeCmd --> |Yes| ParamLen{"PL consistent?"}
ParamLen --> |No| BadParam["Reject: PARAMETER_INVALID"]
ParamLen --> |Yes| MinParam{"Min param satisfied?"}
MinParam --> |No| BadParam
MinParam --> |Yes| Extract["Extract RSSI, PC, EPC bytes"]
Extract --> EpcLen{"EPC len valid?"}
EpcLen --> |No| BadEpcLen["Reject: EPC_LENGTH_INVALID"]
EpcLen --> |Yes| PcMatch{"PC matches EPC len?"}
PcMatch --> |No| Pcmismatch["Reject: PC_LENGTH_MISMATCH"]
PcMatch --> |Yes| HexCheck{"EPC hex valid?"}
HexCheck --> |No| BadHex["Reject: EPC_FORMAT_INVALID"]
HexCheck --> |Yes| TagCrc{"Tag CRC match?"}
TagCrc --> |No| CrcFail["Reject: TAG_CRC_MISMATCH"]
TagCrc --> |Yes| Valid["Accept: FRAME_VALID"]
```

**Diagram sources**
- [main.cpp:490-697](file://src/main.cpp#L490-L697)

**Section sources**
- [main.cpp:440-697](file://src/main.cpp#L440-L697)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)

#### MQTT Communication
Test scenarios include:
- Connection lifecycle: connect with/without credentials, keepalive, socket timeout, retry intervals, LWT offline status.
- Publish path: build JSON payload, size limits, QoS behavior, and failure logging.
- Command handling: parse JSON, idempotent sequence numbers, mode transitions (idle/single/multi), debug toggle, and error responses.
- Heartbeat and status: periodic heartbeat, online/offline status publishing, and subscription to command topic.

```mermaid
sequenceDiagram
participant FW as "ESP32 Firmware"
participant Broker as "MQTT Broker"
participant Srv as "Node.js Server"
FW->>Broker : "CONNECT (clientId, LWT)"
Broker-->>FW : "CONNACK"
FW->>Broker : "SUBSCRIBE cmd topic"
Srv->>Broker : "PUBLISH cmd (retain)"
Broker-->>FW : "cmd message"
FW->>FW : "Deserialize JSON, applyServerCommand"
FW->>Broker : "PUBLISH telemetry/status"
Broker-->>Srv : "telemetry/status"
```

**Diagram sources**
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [server.js:1003-1037](file://server.js#L1003-L1037)

**Section sources**
- [main.cpp:1052-1288](file://src/main.cpp#L1052-L1288)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

#### Configuration Management
Validation and storage tests should verify:
- Field constraints: SSID length, password length, host allowed characters, port range, topic base rules (no wildcards, no leading/trailing slashes).
- Migration: legacy HTTP URL extraction to MQTT host, default port and topic base, auto-save after successful migration.
- Persistence: NVS load/save/clear operations, namespace usage, and error logging on failures.

```mermaid
flowchart TD
Input["AppConfig fields"] --> Validate["isValid() checks"]
Validate --> |Valid| Save["NVS save()"]
Validate --> |Invalid| Error["Return false"]
Save --> Load["NVS load()"]
Load --> Legacy{"Legacy URL present?"}
Legacy --> |Yes| Migrate["hostFromLegacyUrl()<br/>set defaults"]
Legacy --> |No| Ready["Ready"]
Migrate --> SaveAgain{"Migrated config valid?"}
SaveAgain --> |Yes| Save
SaveAgain --> |No| Ready
```

**Diagram sources**
- [app_config.cpp:29-158](file://src/app_config.cpp#L29-L158)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

**Section sources**
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:29-158](file://src/app_config.cpp#L29-L158)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

#### Configuration Portal
Portal tests should cover:
- WiFi scanning endpoint returns networks with SSID and RSSI.
- Form field parsing and validation, including empty or invalid ports.
- Broker probe flow: TCP connection attempt, CONNACK success/failure, state mapping, and user feedback.
- Save flow: candidate validation, STA connection, NVS persistence, and notice page.
- Reset flow: clearing NVS and resetting in-memory form state.
- Status endpoint: AP IP, station count, STA connected flag, and STA IP.

```mermaid
sequenceDiagram
participant User as "Browser"
participant Portal as "Config Portal"
participant WiFi as "WiFi Stack"
participant Broker as "MQTT Broker"
participant NVS as "NVS Store"
User->>Portal : "GET /scan"
Portal->>WiFi : "scanNetworks()"
WiFi-->>Portal : "network list"
Portal-->>User : "JSON networks"
User->>Portal : "POST /test"
Portal->>WiFi : "connectCandidate(candidate)"
WiFi-->>Portal : "connected or error"
Portal->>Broker : "probeBroker(candidate)"
Broker-->>Portal : "CONNACK or state"
Portal-->>User : "JSON result"
User->>Portal : "POST /save"
Portal->>NVS : "save(candidate)"
Portal-->>User : "Notice page"
```

**Diagram sources**
- [config_portal.cpp:331-375](file://src/config_portal.cpp#L331-L375)
- [config_portal.cpp:381-444](file://src/config_portal.cpp#L381-L444)
- [config_portal.cpp:517-591](file://src/config_portal.cpp#L517-L591)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:724-769](file://src/config_portal.cpp#L724-L769)

**Section sources**
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:314-769](file://src/config_portal.cpp#L314-L769)

### Integration Testing Strategy

#### End-to-End Workflow
- Trigger multi-scan from dashboard, confirm device enters MULTI mode, receive telemetry frames, and see updated dashboard tables.
- Trigger single-scan, verify acknowledgment via single_done or tag event, and confirm command sequence synchronization.
- Validate offline detection using LWT and dashboard status changes.
- Verify command retention by reconnecting device and ensuring last mode is applied.

```mermaid
sequenceDiagram
participant Dash as "Dashboard"
participant Srv as "Server"
participant Broker as "MQTT Broker"
participant FW as "ESP32 Firmware"
participant Reader as "RFID Reader"
Dash->>Srv : "POST /api/control {mode}"
Srv->>Broker : "PUBLISH cmd (retain)"
Broker-->>FW : "cmd"
FW->>Reader : "startMultiInventory()"
loop High tag density
Reader-->>FW : "notification frames"
FW->>Broker : "publish telemetry"
Broker-->>Srv : "telemetry"
Srv->>Dash : "SSE snapshot"
end
```

**Diagram sources**
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:1043-1189](file://server.js#L1043-L1189)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)

**Section sources**
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [main.cpp:1052-1288](file://src/main.cpp#L1052-L1288)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)

### Hardware Testing Procedures

#### RFID Reader Calibration
- Confirm UART pin mapping and baud rate by probing module identity and verifying expected responses.
- Validate buffer sizes and drain limits to avoid dropped frames during high throughput.
- Use debug frame dump to inspect raw frames, type/command, parameter length, RSSI, PC, EPC, and CRC values.

#### Signal Strength Validation
- Measure RSSI across different distances and orientations.
- Correlate RSSI with read reliability and rejection rates.
- Ensure duplicate filtering window does not suppress legitimate new detections.

#### Protocol Compliance Verification
- Assert all validation rules: header/end byte, frame checksum, type/command, parameter length consistency, minimum parameter size, EPC length bounds, PC/EPC length match, hex format, and tag CRC.
- Generate synthetic frames covering each rejection verdict to assert deterministic behavior.

**Section sources**
- [main.cpp:60-148](file://src/main.cpp#L60-L148)
- [main.cpp:440-697](file://src/main.cpp#L440-L697)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

### Performance Testing Methodologies

#### Throughput Measurement
- Enable multi-inventory and measure frames accepted vs rejected per second.
- Track MQTT publish frequency and payload sizes.
- Monitor dashboard activity log growth and deduplication counters.

#### Latency Analysis
- Time from frame reception to MQTT publish and dashboard update.
- Measure command round-trip time from dashboard POST to device action and telemetry acknowledgment.

#### Stress Testing Under High Tag Density
- Run sustained multi-scan with many tags in proximity.
- Observe CPU usage, memory pressure, and UART buffer saturation.
- Validate that duplicate filtering and server-side dedupe windows prevent overload while preserving unique tag tracking.

**Section sources**
- [main.cpp:169-181](file://src/main.cpp#L169-L181)
- [main.cpp:241-335](file://src/main.cpp#L241-L335)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)
- [server.js:738-924](file://server.js#L738-L924)

### Automated Testing Pipelines and CI Setup

#### Embedded Testing
- Use PlatformIO to compile firmware and generate compile commands for IDE IntelliSense.
- Add static analysis and linting steps for Arduino code.
- Include unit tests for parsing and validation functions where feasible in CI.
- Flash firmware to target boards and run smoke tests for WiFi, MQTT, and portal endpoints.

#### Server Testing
- Start embedded MQTT broker and bridge in CI environment.
- Mock HTTP requests to /api/control and /api/reset; assert JSON responses and retained command publication.
- Subscribe to telemetry/status topics and assert snapshot updates via SSE-like polling.
- Validate deduplication counters and unique tag index growth under simulated payloads.

#### Test Environment Configuration
- Configure PORT and MQTT_PORT via environment variables for parallel runs.
- Isolate NVS-backed configuration by resetting before tests.
- Use fixed device IDs or randomized client IDs to avoid collisions.

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [server.js:1361-1395](file://server.js#L1361-L1395)

## Dependency Analysis
Firmware depends on:
- WiFi stack for network connectivity.
- PubSubClient for MQTT transport.
- Preferences/NVS for persistent configuration.
- I2C and LiquidCrystal_I2C for LCD display.
- ArduinoJson for payload serialization/deserialization.

Server depends on:
- Aedes for embedded MQTT broker.
- mqtt library for bridge client.
- Node.js http/net modules for HTTP and SSE.

```mermaid
graph LR
FW["ESP32 Firmware"] --> WiFi["WiFi"]
FW --> MQTT["PubSubClient"]
FW --> NVS["Preferences/NVS"]
FW --> LCD["LiquidCrystal_I2C"]
FW --> JSON["ArduinoJson"]
Srv["server.js"] --> Aedes["Aedes Broker"]
Srv --> MqttLib["mqtt client"]
Srv --> Http["http/net"]
```

**Diagram sources**
- [platformio.ini:7-10](file://platformio.ini#L7-L10)
- [server.js:1-23](file://server.js#L1-L23)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [server.js:1-23](file://server.js#L1-L23)

## Performance Considerations
- Keep RFID debug frame dumping rate-limited to avoid blocking the main loop.
- Use appropriate UART RX buffer sizes and drain limits to handle bursts.
- Enforce MQTT payload size limits and use QoS 0 for telemetry; rely on application-level heartbeats and retained commands for reliability.
- Limit tracked tags and activities on the server to bound memory usage.
- Tune dedupe windows on both device and server to balance freshness and throughput.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and diagnostics:
- Frame rejections: check verdict names and debug dumps for specific reasons like bad checksum, invalid EPC, or tag CRC mismatch.
- MQTT connection failures: review broker state codes, username/password errors, and network reachability.
- Portal connectivity test: verify WiFi credentials, broker host/port, and firewall rules.
- Dashboard offline: confirm LWT status, bridge subscription, and SSE stream health.

**Section sources**
- [main.cpp:515-532](file://src/main.cpp#L515-L532)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [config_portal.cpp:517-591](file://src/config_portal.cpp#L517-L591)
- [server.js:1088-1124](file://server.js#L1088-L1124)

## Conclusion
This testing strategy aligns with the system’s architecture and implementation details. By validating frame parsing rigorously, exercising MQTT lifecycles and command flows, ensuring configuration integrity, and stress-testing under realistic tag densities, teams can maintain reliable operation across embedded and server components. Automated CI pipelines and clear troubleshooting guides further reduce risk and accelerate development.