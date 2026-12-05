# Advanced Topics

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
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

This document provides advanced, expert-level guidance for customizing and optimizing the ESP32 RFID monitoring firmware. The system reads EL-UHF-RMT01 UHF RFID frames over UART, validates inventory notifications, filters duplicates, publishes telemetry to an MQTT broker, accepts server commands, and exposes a local configuration portal. It also displays status on an I2C LCD.

The focus here is not basic usage but advanced topics:

- Memory management strategies for constrained ESP32 firmware.
- High-throughput RFID parsing and network efficiency.
- Battery life considerations for portable deployments.
- Customization paths for new RFID protocols, dashboard widgets, MQTT integrations, and hardware modifications.
- Testing strategies for firmware, integration, hardware validation, and performance benchmarking.
- Security, scalability, and enterprise architectural extensions.

## Project Structure

The firmware is organized around a single main sketch and two supporting modules:

| File | Responsibility |
|---|---|
| `src/main.cpp` | System state machine, RFID protocol handling, MQTT client, LCD display, WiFi lifecycle, scan control, and loop scheduling. |
| `src/app_config.h` | Configuration structure, maximum field sizes, default MQTT topic base, and NVS interface declaration. |
| `src/app_config.cpp` | NVS persistence, configuration validation, legacy HTTP URL migration, and configuration clearing. |
| `src/config_portal.h` | Access point constants, portal callback type, and portal lifecycle declarations. |
| `src/config_portal.cpp` | Web server routes, captive portal DNS, form rendering, WiFi scanning, broker probing, save/test/reset handlers, and portal loop. |
| `platformio.ini` | Platform, board, framework, dependencies, and IntelliSense fix script. |

```mermaid
graph TB
Main["src/main.cpp"]
AppConfigH["src/app_config.h"]
AppConfigCpp["src/app_config.cpp"]
ConfigPortalH["src/config_portal.h"]
ConfigPortalCpp["src/config_portal.cpp"]
PlatformIO["platformio.ini"]
Main --> AppConfigH
Main --> ConfigPortalH
AppConfigCpp --> AppConfigH
ConfigPortalCpp --> AppConfigH
ConfigPortalCpp --> ConfigPortalH
PlatformIO --> Main
```

**Diagram sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-20](file://src/config_portal.cpp#L1-L20)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-20](file://src/config_portal.cpp#L1-L20)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Core Components

### Firmware State Machine

The firmware runs in one of two modes:

- **Configuration mode**: AP hotspot, DNS, web portal, WiFi scan, broker probe, save, reset, and status endpoints.
- **Scan mode**: WiFi station, MQTT client, RFID reader, LCD updates, heartbeat, command processing, and telemetry publishing.

The main loop schedules RFID reading, LCD updates, heartbeat, MQTT loop, server-driven scan control, statistics logging, single-scan timeout, WiFi checks, and setup button handling.

```mermaid
stateDiagram-v2
[*] --> ConfigMode
ConfigMode --> ScanMode : "Save valid configuration"
ScanMode --> ConfigMode : "Hold setup button 3 seconds"
ScanMode --> ScanMode : "MQTT command changes scan mode"
```

**Diagram sources**
- [main.cpp:25-30](file://src/main.cpp#L25-L30)
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:2393-2415](file://src/main.cpp#L2393-L2415)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [main.cpp:2610-2717](file://src/main.cpp#L2610-L2717)

**Section sources**
- [main.cpp:25-30](file://src/main.cpp#L25-L30)
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:2393-2415](file://src/main.cpp#L2393-L2415)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [main.cpp:2610-2717](file://src/main.cpp#L2610-L2717)

### Configuration Storage

The `AppConfig` structure holds SSID, WiFi password, MQTT host, port, user, password, and topic base. Validation enforces length limits, allowed characters, non-wildcard topic prefixes, and required fields. NVS storage persists these values under a dedicated namespace. A legacy HTTP URL key is migrated into an MQTT host when no MQTT host exists yet.

```mermaid
classDiagram
class AppConfig {
+String ssid
+String wifiPassword
+String mqttHost
+uint16_t mqttPort
+String mqttUser
+String mqttPassword
+String topicBase
+isValid() bool
}
class ConfigStore {
+load(AppConfig&) bool
+save(AppConfig const&) bool
+clear() void
}
ConfigStore --> AppConfig : "persists and validates"
```

**Diagram sources**
- [app_config.h:26-54](file://src/app_config.h#L26-L54)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

**Section sources**
- [app_config.h:26-54](file://src/app_config.h#L26-L54)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

### Configuration Portal

The portal creates an access point, starts a DNS server, registers HTTP routes, renders HTML forms, scans nearby networks, tests broker connectivity, saves validated configuration, resets stored settings, and reports portal status. After saving, it triggers the main scan-mode entry callback.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Portal as "WebServer"
participant WiFi as "WiFi"
participant Broker as "PubSubClient"
participant Store as "ConfigStore"
Browser->>Portal : GET /
Portal-->>Browser : Setup form
Browser->>Portal : POST /test
Portal->>WiFi : connectCandidate(candidate)
Portal->>Broker : probeBroker(candidate)
Broker-->>Portal : connection state
Portal-->>Browser : JSON result
Browser->>Portal : POST /save
Portal->>WiFi : connectCandidate(candidate)
Portal->>Store : save(candidate)
Portal-->>Browser : Success notice
Portal->>Portal : trigger enterScanMode callback
```

**Diagram sources**
- [config_portal.cpp:16-27](file://src/config_portal.cpp#L16-L27)
- [config_portal.cpp:331-375](file://src/config_portal.cpp#L331-L375)
- [config_portal.cpp:534-591](file://src/config_portal.cpp#L534-L591)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)
- [config_portal.cpp:813-904](file://src/config_portal.cpp#L813-L904)

**Section sources**
- [config_portal.h:12-31](file://src/config_portal.h#L12-L31)
- [config_portal.cpp:56-100](file://src/config_portal.cpp#L56-L100)
- [config_portal.cpp:152-254](file://src/config_portal.cpp#L152-L254)
- [config_portal.cpp:331-375](file://src/config_portal.cpp#L331-L375)
- [config_portal.cpp:534-591](file://src/config_portal.cpp#L534-L591)
- [config_portal.cpp:597-747](file://src/config_portal.cpp#L597-L747)
- [config_portal.cpp:813-904](file://src/config_portal.cpp#L813-L904)

## Architecture Overview

The runtime architecture combines four subsystems:

1. **RFID subsystem**: UART2 reader, frame parser, CRC validation, EPC extraction, duplicate filtering, and telemetry emission.
2. **Network subsystem**: WiFi STA/AP, MQTT client with keep-alive, last will, subscription, retry, and command handling.
3. **Configuration subsystem**: NVS-backed configuration, validation, migration, and web portal.
4. **User interface subsystem**: I2C LCD pages and serial diagnostics.

```mermaid
graph TB
subgraph "Hardware"
Reader["EL-UHF-RMT01<br/>UART2"]
LCD["I2C LCD 16x2"]
Button["BOOT GPIO0"]
end
subgraph "Firmware"
RFID["RFID Parser<br/>CRC + EPC Validation"]
MQTT["MQTT Client"]
Portal["Config Portal"]
UI["LCD + Serial"]
State["System Mode<br/>Config / Scan"]
end
subgraph "External"
Broker["MQTT Broker"]
Dashboard["Dashboard Server"]
end
Reader --> RFID
RFID --> MQTT
MQTT --> Broker
Portal --> State
State --> MQTT
State --> RFID
State --> UI
Button --> State
Dashboard --> MQTT
```

**Diagram sources**
- [main.cpp:57-117](file://src/main.cpp#L57-L117)
- [main.cpp:184-191](file://src/main.cpp#L184-L191)
- [main.cpp:404-414](file://src/main.cpp#L404-L414)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)

## Detailed Component Analysis

### RFID Protocol and Frame Processing

The EL-UHF-RMT01 uses a fixed frame format with header, type, command, parameter length, parameters, frame CRC, and end byte. Inventory notifications include RSSI, PC, EPC, tag CRC, and frame CRC. The parser synchronizes on the header, validates type, parameter length, end byte, frame checksum, and then passes the frame to inventory validation.

Inventory validation checks:

- Minimum frame size.
- Notification type and inventory command.
- Parameter length consistency.
- RSSI, PC, EPC length bounds.
- EPC hex format.
- PC-derived EPC length match.
- Tag CRC calculation versus received value.

```mermaid
flowchart TD
Start(["Incoming Byte"]) --> Buffer["Append to Frame Buffer"]
Buffer --> Sync{"Header BB?"}
Sync --> |No| DropOne["Drop One Byte"]
DropOne --> Buffer
Sync --> |Yes| TypeCheck{"Known Type?"}
TypeCheck --> |No| DropOne
TypeCheck --> |Yes| PLCheck{"Parameter Length Valid?"}
PLCheck --> |No| RejectPL["Reject and Drop One Byte"]
PLCheck --> |Yes| WaitFrame{"Full Frame Available?"}
WaitFrame --> |No| Buffer
WaitFrame --> |Yes| EndByte{"End Byte Valid?"}
EndByte --> |No| RejectEnd["Reject and Drop One Byte"]
EndByte --> |Yes| FrameCRC{"Frame CRC Matches?"}
FrameCRC --> |No| RejectCRC["Reject and Drop One Byte"]
FrameCRC --> |Yes| Process["Process Frame"]
Process --> Drain["Remove Parsed Bytes"]
Drain --> Buffer
```

**Diagram sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:443-456](file://src/main.cpp#L443-L456)
- [main.cpp:465-487](file://src/main.cpp#L465-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

**Section sources**
- [main.cpp:88-117](file://src/main.cpp#L88-L117)
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

### MQTT Telemetry and Command Flow

Telemetry includes device identity, counter, EPC, RSSI, PC, raw frame, event type, scan mode, command sequence, and uptime. Commands arrive on a per-device command topic and support mode selection, optional single scan, sequence deduplication, and runtime debug toggle.

```mermaid
sequenceDiagram
participant Reader as "RFID Reader"
participant Parser as "Frame Parser"
participant Filter as "EPC Duplicate Filter"
participant MQTT as "MQTT Client"
participant Broker as "MQTT Broker"
participant Dashboard as "Dashboard"
Reader->>Parser : Inventory notification
Parser->>Parser : Validate CRC and EPC
Parser->>Filter : Check duplicate window
Filter-->>Parser : Allowed or rejected
Parser->>MQTT : publishTelemetry(epc, rssi, pc, raw, "tag")
MQTT->>Broker : QoS 0 telemetry
Dashboard->>Broker : Subscribe device/cmd
Dashboard->>Broker : Publish {"mode","single","seq"}
Broker->>MQTT : onMqttMessage(commandTopic)
MQTT->>Parser : applyServerCommand(mode, single, seq)
```

**Diagram sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [main.cpp:1645-1708](file://src/main.cpp#L1645-L1708)

**Section sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [main.cpp:1645-1708](file://src/main.cpp#L1645-L1708)

### EPC Duplicate Filtering

Duplicate filtering prevents repeated telemetry for the same EPC while the tag remains detectable. Each slot stores the EPC string and timestamp. If the same EPC appears within the TTL window, it is considered a duplicate. When all slots are full, the next slot rotates forward. New tags prefer empty slots before rotation.

```mermaid
flowchart TD
Start(["New EPC"]) --> FindSlot{"Empty Slot Found?"}
FindSlot --> |Yes| UseEmpty["Use Empty Slot"]
FindSlot --> |No| Rotate["Use Next Rotating Slot"]
UseEmpty --> Store["Store EPC and Timestamp"]
Rotate --> Store
Store --> CheckTTL{"Same EPC Within TTL?"}
CheckTTL --> |Yes| Duplicate["Return Duplicate"]
CheckTTL --> |No| Fresh["Return Fresh Tag"]
```

**Diagram sources**
- [main.cpp:241-335](file://src/main.cpp#L241-L335)

**Section sources**
- [main.cpp:241-335](file://src/main.cpp#L241-L335)

### Hardware Probing and Reader Control

At startup, the firmware sends a module information command and searches the response buffer for a valid frame. This verifies baud rate, RX/TX pin mapping, and communication path before inventory begins. Single inventory requests one tag; multiple inventory continuously streams notifications until stopped.

```mermaid
flowchart TD
Boot(["Boot"]) --> Probe["Send Get Module Info 0x03"]
Probe --> Response{"Valid Response?"}
Response --> |No| Warn["Warn About Baud, Wiring, Power"]
Response --> |Yes| Ready["Reader Ready"]
Ready --> Single["Single Inventory 0x22"]
Ready --> Multi["Multiple Inventory 0x27"]
Multi --> Stream["Notification Stream"]
Stream --> Stop["Stop Multiple Inventory 0x28"]
```

**Diagram sources**
- [main.cpp:2004-2177](file://src/main.cpp#L2004-L2177)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)

**Section sources**
- [main.cpp:2004-2177](file://src/main.cpp#L2004-L2177)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)

## Dependency Analysis

The main sketch depends on Arduino core libraries, WiFi, PubSubClient, Wire, LiquidCrystal_I2C, and ArduinoJson. Configuration and portal modules depend on the shared `AppConfig` structure and NVS preferences.

```mermaid
graph LR
Main["main.cpp"]
AppCfgH["app_config.h"]
AppCfgCpp["app_config.cpp"]
PortalH["config_portal.h"]
PortalCpp["config_portal.cpp"]
PIO["platformio.ini"]
Main --> AppCfgH
Main --> PortalH
AppCfgCpp --> AppCfgH
PortalCpp --> AppCfgH
PortalCpp --> PortalH
PIO --> Main
```

**Diagram sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-20](file://src/config_portal.cpp#L1-L20)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-20](file://src/config_portal.cpp#L1-L20)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Performance Considerations

### Memory Management Strategies

- **Fixed-size buffers**: The RFID frame buffer is statically sized to avoid heap fragmentation during high-throughput parsing.
- **Drain limit**: Reading from UART is limited per call so MQTT publishing and LCD updates do not starve the main loop.
- **String reuse**: Last EPC, RSSI, PC, and status strings are reused rather than repeatedly allocated.
- **JSON payload buffer**: Telemetry serialization uses a stack-allocated buffer sized by `MQTT_PAYLOAD_SIZE`.
- **NVS writes**: Configuration saves write once after validation, reducing flash wear.

Recommended optimizations:

- Keep `BUFFER_SIZE`, `RFID_UART_RX_BUFFER`, and `MQTT_PAYLOAD_SIZE` tuned to expected frame rates.
- Avoid dynamic allocation inside hot paths such as `parseRFIDBuffer`, `processFrame`, and `publishTelemetry`.
- Reuse temporary character buffers instead of creating many short-lived `String` objects.
- Disable frame dump logs in production builds to reduce Serial overhead.

### Processing Optimization for High-Throughput Scanning

- The parser drains incoming bytes first, then parses complete frames. This reduces partial-frame processing during busy periods.
- Duplicate filtering avoids unnecessary MQTT work for persistent tags.
- Multi-inventory refresh only restarts when the reader has been idle longer than the configured interval.
- Debug frame dumping is rate-limited and can be toggled at runtime through MQTT.

Recommended tuning:

- Increase `RFID_DRAIN_LIMIT` if frames arrive faster than the loop can process them.
- Reduce `MULTI_REFRESH_INTERVAL` only if the reader stops streaming unexpectedly.
- Enable frame debugging temporarily during throughput analysis, then disable it.

### Network Efficiency Improvements

- Telemetry uses QoS 0; reliability is handled by periodic heartbeats and retained status messages.
- MQTT retry is throttled by `MQTT_RETRY_INTERVAL`.
- WiFi reconnection is checked periodically rather than every loop iteration.
- Broker probing during portal setup fails fast with socket timeout and clear error states.

Recommended improvements:

- Batch telemetry events on the server side rather than expecting every tag to arrive instantly.
- Use retained status topics for quick device state discovery.
- Add backpressure logic if the broker cannot consume telemetry faster than the reader produces it.

### Battery Life Considerations for Portable Deployments

- The current design keeps WiFi and MQTT active in scan mode. For battery operation:
  - Sleep WiFi between scan bursts.
  - Reduce heartbeat frequency.
  - Lower LCD update frequency.
  - Disable debug Serial output.
  - Use deep sleep between multi-inventory cycles.
  - Power-gate the RFID reader when idle.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide

### Common Issues and Diagnostics

| Symptom | Likely Cause | Diagnostic Action |
|---|---|---|
| No tags published | Reader not probed, wrong baud, swapped TX/RX | Check probe output and verify UART wiring |
| Frames rejected | Bad end byte, bad frame CRC, invalid EPC length, tag CRC mismatch | Enable frame dump temporarily and inspect reported verdict |
| Duplicate tags ignored | EPC filter TTL still active | Adjust `EPC_DUPLICATE_TTL` or reset filter during single scan |
| MQTT offline | WiFi disconnected, broker unreachable, credentials invalid | Check WiFi status, broker IP/port, username/password, and last will status topic |
| Portal cannot connect to broker | Wrong host, blocked port, authentication failure | Use `/test` endpoint and read returned state message |
| Configuration lost | NVS corruption or manual clear | Clear and reconfigure via portal |

**Section sources**
- [main.cpp:154-163](file://src/main.cpp#L154-L163)
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:2004-2177](file://src/main.cpp#L2004-L2177)
- [config_portal.cpp:534-591](file://src/config_portal.cpp#L534-L591)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)

## Conclusion

The firmware provides a robust foundation for UHF RFID telemetry over MQTT with strong frame validation, duplicate filtering, and a practical configuration portal. Advanced customization should preserve the strict validation pipeline, avoid dynamic allocations in hot paths, and treat MQTT as best-effort with application-level reliability. Enterprise deployments benefit from per-device topics, retained status, command sequencing, and careful tuning of buffer sizes, drain limits, and refresh intervals.

[No sources needed since this section summarizes without analyzing specific files]

## Appendices

### Customization Guide

#### Adding a New RFID Protocol

Steps:

1. Define new frame constants for header, end byte, type, command, and parameter limits.
2. Extend the parser to recognize the new type and command.
3. Implement protocol-specific validation similar to inventory validation.
4. Add a dedicated processor function and integrate it into the frame dispatch path.
5. Update debug reporting and statistics counters.
6. Test with known-good frames and intentionally malformed frames.

**Section sources**
- [main.cpp:88-117](file://src/main.cpp#L88-L117)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)

#### Extending Dashboard Features with Custom Widgets

Recommendations:

- Use existing telemetry fields such as device ID, counter, EPC, RSSI, PC, raw frame, event, scan mode, command sequence, and uptime.
- Introduce widget-specific metrics on the server side rather than changing firmware unless necessary.
- Add optional fields through backward-compatible JSON extensions.
- Use command topics for dashboard-to-device control and retain important commands.

**Section sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

#### Implementing Custom MQTT Integrations

Approach:

- Keep per-device topic bases configurable.
- Preserve command schema compatibility by using optional fields.
- Use sequence numbers to avoid duplicate command execution.
- Handle JSON parse errors gracefully.
- Add application-level retries and dead-letter queues on the broker or server.

**Section sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)

#### Hardware Modifications

Guidelines:

- Verify UART RX/TX pin mapping before enabling inventory.
- Confirm baud rate matches the reader configuration.
- Ensure adequate power delivery to the RFID module.
- Keep debug Serial disabled in production to reduce CPU and power usage.
- Add hardware watchdog or reset handling for long-running deployments.

**Section sources**
- [main.cpp:60-86](file://src/main.cpp#L60-L86)
- [main.cpp:2004-2177](file://src/main.cpp#L2004-L2177)

### Testing Strategies

#### Unit Testing Approaches for Firmware

Focus areas:

- Frame CRC calculation.
- Tag CRC calculation.
- EPC length derivation from PC.
- EPC hex validation.
- Parameter length and minimum frame size checks.
- Duplicate filter behavior under rotation and TTL expiry.

Test inputs should include valid frames, truncated frames, wrong end bytes, incorrect checksums, out-of-range EPC lengths, and malformed PC values.

**Section sources**
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:551-580](file://src/main.cpp#L551-L580)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:241-335](file://src/main.cpp#L241-L335)

#### Integration Testing for System Components

Recommended scenarios:

- Configuration portal WiFi scan and save.
- Broker probe with correct and incorrect credentials.
- MQTT heartbeat and telemetry flow.
- Single scan followed by completion event.
- Multi-inventory stream and stop command.
- WiFi disconnect and reconnect.
- Command sequence deduplication.

**Section sources**
- [config_portal.cpp:331-375](file://src/config_portal.cpp#L331-L375)
- [config_portal.cpp:534-591](file://src/config_portal.cpp#L534-L591)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [main.cpp:2223-2282](file://src/main.cpp#L2223-L2282)

#### Hardware Testing Procedures

Validation checklist:

- Probe reader module successfully returns a valid frame.
- Single inventory returns exactly one tag or explicit no-tag error.
- Multi-inventory streams notifications and stops cleanly.
- Frame rejection counters remain low under normal conditions.
- EPC history shows unique validated tags.
- LCD pages cycle without freezing the loop.

**Section sources**
- [main.cpp:2004-2177](file://src/main.cpp#L2004-L2177)
- [main.cpp:2183-2217](file://src/main.cpp#L2183-L2217)
- [main.cpp:2681-2697](file://src/main.cpp#L2681-L2697)

#### Performance Benchmarking

Metrics to track:

- Frames accepted versus rejected.
- Parser rejections per second.
- Unique EPC count.
- Total tags sent.
- MQTT publish success rate.
- Loop latency under multi-inventory load.
- Buffer overflow occurrences.

Benchmark procedure:

1. Run single inventory and measure per-tag latency.
2. Switch to multi-inventory and measure sustained throughput.
3. Toggle debug frame dump off during production benchmarks.
4. Record Serial statistics at regular intervals.
5. Compare results across different drain limits and refresh intervals.

**Section sources**
- [main.cpp:169-181](file://src/main.cpp#L169-L181)
- [main.cpp:373-398](file://src/main.cpp#L373-L398)
- [main.cpp:2681-2697](file://src/main.cpp#L2681-L2697)

### Advanced Security and Scalability

Security recommendations:

- Enforce strong WiFi passwords.
- Use MQTT authentication where supported.
- Validate all input from the portal and MQTT commands.
- Restrict command topics to authorized publishers.
- Log failed connections and rejected frames without exposing sensitive data.
- Consider TLS on the broker if supported by the deployment environment.

Scalability patterns:

- Use per-device topic namespaces.
- Aggregate telemetry on the server side.
- Use retained status topics for device discovery.
- Apply backpressure at the broker or ingestion layer.
- Partition devices by location or function.
- Monitor parser rejection rates and adjust buffer sizes accordingly.

Architectural extensions:

- Add OTA update support with signature verification.
- Introduce a lightweight health endpoint for fleet monitoring.
- Separate diagnostic logs from telemetry streams.
- Provide feature flags for optional modules such as debug dumps or extended statistics.

[No sources needed since this section provides general guidance]