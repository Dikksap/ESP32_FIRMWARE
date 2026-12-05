# ESP32 Firmware Documentation

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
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
This document explains the ESP32 firmware that integrates an EL-UHF-RMT01 RFID reader, MQTT telemetry and command handling, a captive configuration portal, and an I2C LCD display. It covers system state management between CONFIG and SCAN modes, initialization sequence, main loop architecture, RFID protocol parsing and validation, NVS-based configuration with migration from legacy HTTP to MQTT, WiFi setup via the portal, MQTT communication layer, and LCD page management.

## Project Structure
The firmware is organized into four primary source files:
- `src/main.cpp`: System entry point, mode control, RFID parser, MQTT client, LCD updates, and main loop.
- `src/app_config.h` and `src/app_config.cpp`: Configuration structure, validation, NVS storage, and migration logic.
- `src/config_portal.h` and `src/config_portal.cpp`: Captive portal server, DNS redirection, WiFi scan, broker test, save/reset handlers, and AP lifecycle.

```mermaid
graph TB
subgraph "Firmware Modules"
A["main.cpp<br/>System, RFID, MQTT, LCD"]
B["app_config.h/.cpp<br/>Config struct, NVS, Validation"]
C["config_portal.h/.cpp<br/>Portal Server, DNS, Routes"]
end
A --> B
A --> C
```

**Diagram sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)

## Core Components
- System State Management: Two top-level modes are used: CONFIG (captive portal) and SCAN (WiFi + MQTT + RFID). The device starts in CONFIG if no valid configuration exists or connection fails; otherwise it enters SCAN.
- Initialization Sequence: Serial, GPIO, LCD, RFID UART, module probe, NVS load, WiFi connect, then either SCAN or CONFIG mode.
- Main Loop Architecture: In SCAN mode, the loop drains RFID bytes, parses frames, updates LCD, sends heartbeats, runs MQTT loop, applies server commands for single or multi inventory, logs statistics, enforces single-scan timeout, checks WiFi, and handles the setup button.
- RFID Protocol: Frame header/end/checksum validation, parameter length consistency, RSSI/PC/EPC extraction, EPC length checks against PC, hex format validation, and tag CRC verification.
- Configuration Management: AppConfig holds SSID, password, MQTT host/port/user/password/topic base. Validation enforces lengths and allowed characters. NVS stores values and removes legacy HTTP URL key. Migration extracts host from legacy URL and sets default MQTT port and topic base.
- Configuration Portal: AP SSID/IP, DNS wildcard redirect, WebServer routes for root, scan, save, test, reset, status, and not-found redirect. Form fields are validated, WiFi STA tested, broker probed, and saved config triggers SCAN mode.
- MQTT Communication: Client connects with optional credentials, publishes telemetry/status, subscribes to command topic, handles JSON commands for mode/single/seq/debug, and retries connection on interval.
- LCD Display: Page cycling shows system status, IP, reader readiness, last EPC/RSSI/PC, server status, MQTT broker status, and scan mode. Separate pages exist for CONFIG mode.

**Section sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)
- [config_portal.cpp:12-27](file://src/config_portal.cpp#L12-L27)
- [config_portal.cpp:331-375](file://src/config_portal.cpp#L331-L375)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)
- [config_portal.cpp:753-784](file://src/config_portal.cpp#L753-L784)
- [config_portal.cpp:813-935](file://src/config_portal.cpp#L813-L935)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [main.cpp:2421-2469](file://src/main.cpp#L2421-L2469)

## Architecture Overview
The firmware orchestrates multiple subsystems through a central main loop. Configuration is persisted in NVS and can be migrated from legacy HTTP URLs to MQTT settings. The captive portal provides a web interface for WiFi and MQTT broker setup. Once configured, the device connects to WiFi, establishes MQTT, and waits for server commands to start single or multi RFID scanning. Validated RFID frames are published as telemetry, while status and heartbeat messages keep the server informed.

```mermaid
sequenceDiagram
participant Boot as "ESP32 Boot"
participant Config as "NVS Config"
participant Portal as "Config Portal"
participant WiFi as "WiFi STA"
participant MQTT as "MQTT Client"
participant RFID as "RFID Reader"
participant LCD as "LCD Display"
Boot->>Config : Load AppConfig
alt Valid config and WiFi connected
Boot->>WiFi : Connect
Boot->>MQTT : Setup and Connect
Boot->>RFID : Probe Module
Boot->>LCD : Initialize
Boot->>Boot : Enter SCAN Mode
else No valid config or WiFi failed
Boot->>Portal : Start AP + DNS + WebServer
Portal-->>Boot : On Saved -> Enter SCAN Mode
end
loop Main Loop (SCAN)
RFID->>Boot : Read Bytes
Boot->>Boot : Parse Frames
Boot->>MQTT : Publish Telemetry / Heartbeat
Boot->>LCD : Update Pages
Boot->>RFID : Apply Server Commands (Single/Multi)
end
```

**Diagram sources**
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)
- [config_portal.cpp:813-935](file://src/config_portal.cpp#L813-L935)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

## Detailed Component Analysis

### System State Management and Main Loop
- Modes:
  - MODE_CONFIG: Runs captive portal, displays setup hints, and allows transition to SCAN after saving configuration.
  - MODE_SCAN: Drives RFID scanning, MQTT telemetry, and LCD updates based on server commands.
- Entry points:
  - `setup()` initializes peripherals, probes RFID module, loads NVS config, attempts WiFi connection, and chooses mode.
  - `enterScanMode()` stops portal, connects WiFi, builds device identity, sets up MQTT, resets buffers and counters, and connects to broker.
  - `enterConfigMode()` disconnects broker, starts portal, and cycles configuration LCD pages.
- Main loop responsibilities:
  - Drain RFID buffer and parse frames.
  - Update LCD pages periodically.
  - Send periodic heartbeat when WiFi and MQTT are ready.
  - Run MQTT loop to handle incoming commands.
  - Manage scan modes: idle, single pending, active single, and multi continuous.
  - Log statistics and enforce single-scan timeout.
  - Check WiFi connectivity and handle setup button press.

```mermaid
flowchart TD
Start([Loop Entry]) --> ModeCheck{"Mode == CONFIG?"}
ModeCheck --> |Yes| PortalLoop["loopConfigPortal()"]
PortalLoop --> ConfigLCD["updateConfigLCD()"]
ConfigLCD --> ButtonCheck["checkSetupButton()"]
ButtonCheck --> End([Loop Exit])
ModeCheck --> |No| RFIDRead["readRFID()"]
RFIDRead --> LCDCycle["updateLCD()"]
LCDCycle --> Heartbeat{"Interval reached?"}
Heartbeat --> |Yes| SendHB["sendHeartbeat()"]
Heartbeat --> |No| MQTTLoop["mqttLoop()"]
SendHB --> MQTTLoop
MQTTLoop --> ScanControl{"serverScanMode"}
ScanControl --> |MULTI| MultiKeepalive["startMultiInventory() if idle"]
ScanControl --> |IDLE| SinglePending{"singlePending && !active?"}
SinglePending --> |Yes| StartSingle["resetEpcFilter(), requestRFIDScan()"]
SinglePending --> |No| StatsLog["Periodic stats log"]
MultiKeepalive --> StatsLog
StartSingle --> StatsLog
StatsLog --> TimeoutCheck{"Single timeout?"}
TimeoutCheck --> |Yes| FinishSingle["finishSingleScan()"]
TimeoutCheck --> |No| WiFiCheck["checkWiFi()"]
FinishSingle --> WiFiCheck
WiFiCheck --> ButtonCheck2["checkSetupButton()"]
ButtonCheck2 --> End
```

**Diagram sources**
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:2393-2415](file://src/main.cpp#L2393-L2415)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)

**Section sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:2393-2415](file://src/main.cpp#L2393-L2415)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)
- [main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)

### RFID Protocol Implementation
- Frame structure: Header (0xBB), Type, Command, Parameter Length (big-endian), Parameters, Frame CRC, End (0x7E).
- Parser behavior:
  - Synchronizes on header byte.
  - Validates type field.
  - Checks parameter length bounds.
  - Waits until full frame is available.
  - Validates end byte and frame checksum.
  - Passes valid frames to processing.
- Inventory notification validation:
  - Ensures type/notification and command/inventory.
  - Verifies parameter length consistency.
  - Extracts RSSI, PC, and EPC.
  - Computes EPC length from PC and validates range and parity.
  - Validates EPC hex format.
  - Verifies tag CRC (CRC-16/CCITT with 1's complement MSB first).
- Processing:
  - Handles error responses (no tag).
  - Filters duplicates within TTL window.
  - Updates last EPC/RSSI/PC and counter.
  - Publishes telemetry only for valid frames.
  - Manages single and multi scan states.

```mermaid
flowchart TD
In([Incoming Byte Stream]) --> Sync["Sync to Header 0xBB"]
Sync --> TypeCheck{"Type known?"}
TypeCheck --> |No| DropByte["Drop byte"]
TypeCheck --> |Yes| PLCheck{"Parameter Length <= Max?"}
PLCheck --> |No| RejectPL["Reject: PL out of range"]
PLCheck --> |Yes| WaitFrame["Wait until full frame"]
WaitFrame --> EndCheck{"End byte == 0x7E?"}
EndCheck --> |No| RejectEnd["Reject: Bad end byte"]
EndCheck --> |Yes| CRCCheck{"Frame CRC matches?"}
CRCCheck --> |No| RejectCRC["Reject: Bad frame CRC"]
CRCCheck --> |Yes| Process["processFrame()"]
Process --> InvCheck{"Notification + Inventory?"}
InvCheck --> |No| OtherFrames["Dump and ignore"]
InvCheck --> |Yes| Validate["validateInventoryFrame()"]
Validate --> Verdict{"Valid?"}
Verdict --> |No| Rejected["Reject and log"]
Verdict --> |Yes| Dedup["Duplicate filter"]
Dedup --> Publish["publishTelemetry()"]
```

**Diagram sources**
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

**Section sources**
- [main.cpp:88-117](file://src/main.cpp#L88-L117)
- [main.cpp:443-487](file://src/main.cpp#L443-L487)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

### Configuration Management and Migration
- Configuration structure:
  - Fields include SSID, WiFi password, MQTT host, port, user, password, and topic base.
  - Default MQTT port and topic base are defined.
- Validation rules:
  - SSID non-empty and within max length.
  - Password within max length.
  - Host non-empty, within max length, and free of spaces, slashes, colons, backslashes, and control characters.
  - Port must be non-zero.
  - Topic base must not start/end with slash, must not contain wildcards or control characters, and must be within max length.
- NVS storage:
  - Namespace `rfidcfg`.
  - Keys for SSID, password, MQTT host/port/user/password, and topic base.
  - Legacy HTTP URL key removed upon save.
  - Save returns false if validation fails or NVS write fails.
  - Load reads all keys, applies defaults, migrates legacy URL to MQTT host, and persists if migration produced a valid config.
- Migration:
  - Parses legacy URL by stripping scheme, path, and port, extracting host.
  - Sets default MQTT port and topic base.
  - Saves migrated config if valid.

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
+save(AppConfig) bool
+clear() void
}
AppConfig <.. ConfigStore : "validated and stored"
```

**Diagram sources**
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

**Section sources**
- [app_config.h:10-20](file://src/app_config.h#L10-L20)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)
- [app_config.cpp:93-124](file://src/app_config.cpp#L93-L124)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

### Configuration Portal Functionality
- Access Point and DNS:
  - AP SSID and password defined.
  - Fixed AP IP address.
  - DNS wildcard redirects unknown hosts to AP IP.
- WebServer routes:
  - Root: form page pre-filled from current config.
  - Scan: returns nearby WiFi networks as JSON.
  - Save: validates form, tests WiFi STA connection, saves NVS, updates in-memory config, and signals completion.
  - Test: tests WiFi STA and broker connection, returns JSON result.
  - Reset: clears NVS and resets in-memory config.
  - Status: returns AP and STA status JSON.
  - Not found: redirects to AP IP.
- Lifecycle:
  - `startConfigPortal()` enables AP_STA, disables sleep, configures AP IP, starts DNS, registers routes, and begins server.
  - `loopConfigPortal()` handles client requests, logs status, and triggers callback after successful save.
  - `stopConfigPortal()` stops server and DNS, disconnects AP.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Portal as "WebServer"
participant WiFi as "WiFi STA"
participant Broker as "MQTT Broker"
participant NVS as "NVS Store"
Browser->>Portal : GET /
Portal-->>Browser : HTML Form
Browser->>Portal : POST /scan
Portal->>WiFi : scanNetworks()
WiFi-->>Portal : Networks
Portal-->>Browser : JSON Networks
Browser->>Portal : POST /test
Portal->>WiFi : connectCandidate()
WiFi-->>Portal : Connected?
Portal->>Broker : probeBroker()
Broker-->>Portal : CONACK?
Portal-->>Browser : JSON Result
Browser->>Portal : POST /save
Portal->>WiFi : connectCandidate()
WiFi-->>Portal : Connected?
Portal->>NVS : save(AppConfig)
NVS-->>Portal : OK
Portal-->>Browser : Notice Page
Portal-->>Main : onSaved -> enterScanMode()
```

**Diagram sources**
- [config_portal.cpp:331-375](file://src/config_portal.cpp#L331-L375)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)
- [config_portal.cpp:753-784](file://src/config_portal.cpp#L753-L784)
- [config_portal.cpp:813-935](file://src/config_portal.cpp#L813-L935)

**Section sources**
- [config_portal.h:12-14](file://src/config_portal.h#L12-L14)
- [config_portal.cpp:12-27](file://src/config_portal.cpp#L12-L27)
- [config_portal.cpp:331-375](file://src/config_portal.cpp#L331-L375)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)
- [config_portal.cpp:753-784](file://src/config_portal.cpp#L753-L784)
- [config_portal.cpp:813-935](file://src/config_portal.cpp#L813-L935)

### MQTT Communication Layer
- Connection management:
  - Set server, buffer size, keep-alive, socket timeout, and callback.
  - Connect with optional username/password and Last Will message.
  - Publish online status and subscribe to command topic.
  - Retry connection at fixed interval when disconnected.
- Topics:
  - Telemetry: `<topicBase>/<deviceId>/telemetry`
  - Status: `<topicBase>/<deviceId>/status`
  - Command: `<topicBase>/<deviceId>/cmd`
- Message formats:
  - Telemetry payload includes device info, status, counter, RFID data (EPC, RSSI, PC), raw frame, event type, scan mode, command sequence, and uptime.
  - Command payload includes mode (`idle` or `multi`), single flag, sequence number, and optional debug flag.
- Handling:
  - `onMqttMessage()` parses JSON, updates debug flag, and applies server command.
  - `applyServerCommand()` transitions between idle and multi modes, manages single scan pending state, and stops multi inventory when leaving multi mode.

```mermaid
sequenceDiagram
participant Server as "MQTT Server"
participant Client as "PubSubClient"
participant App as "main.cpp"
App->>Client : setServer(), setBufferSize(), setCallback()
App->>Client : connect(deviceId, [user/pass], willTopic, QoS, retained, offline)
Client-->>App : connected?
App->>Client : publish(statusTopic, "online", retained)
App->>Client : subscribe(commandTopic, QoS 1)
Server-->>Client : PUBLISH commandTopic
Client->>App : onMqttMessage(topic, payload)
App->>App : deserializeJson(mode, single, seq, debug)
App->>App : applyServerCommand(mode, single, seq)
```

**Diagram sources**
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

**Section sources**
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

### LCD Display System
- Initialization:
  - Wire bus initialized, LCD initialized, backlight enabled, splash screen shown, then cleared.
- Page management:
  - Scans through multiple pages showing system status, IP, reader readiness, last EPC, RSSI/PC, server status, MQTT broker status, and scan mode.
  - Separate configuration pages show AP SSID, hotspot IP, and browser instructions.
- Update timing:
  - Periodic update interval prevents excessive writes and keeps loop responsive.

```mermaid
stateDiagram-v2
[*] --> Init
Init --> Splash : "initLCD()"
Splash --> Clear : "delay"
Clear --> Page0 : "updateLCD()"
Page0 --> Page1 : "cycle"
Page1 --> Page2 : "cycle"
Page2 --> Page3 : "cycle"
Page3 --> Page4 : "cycle"
Page4 --> Page5 : "cycle"
Page5 --> Page6 : "cycle"
Page6 --> Page7 : "cycle"
Page7 --> Page0 : "cycle"
```

**Diagram sources**
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [main.cpp:2421-2469](file://src/main.cpp#L2421-L2469)

**Section sources**
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [main.cpp:2421-2469](file://src/main.cpp#L2421-L2469)

## Dependency Analysis
- `main.cpp` depends on:
  - `app_config.h/.cpp` for configuration structure, validation, and NVS operations.
  - `config_portal.h/.cpp` for captive portal lifecycle and route handling.
  - Arduino libraries: WiFi, PubSubClient, Wire, LiquidCrystal_I2C, ArduinoJson.
- `app_config.cpp` depends on:
  - Preferences (NVS) for persistent storage.
  - Validation helpers for host and topic constraints.
- `config_portal.cpp` depends on:
  - DNSServer, WebServer, WiFi, PubSubClient for portal functionality and broker probing.

```mermaid
graph TB
M["main.cpp"] --> AC["app_config.h/.cpp"]
M --> CP["config_portal.h/.cpp"]
CP --> W["WiFi"]
CP --> DNS["DNSServer"]
CP --> WEB["WebServer"]
CP --> PUB["PubSubClient"]
M --> WIFI["WiFi"]
M --> PUB
M --> LCD["LiquidCrystal_I2C"]
M --> JSON["ArduinoJson"]
```

**Diagram sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)

## Performance Considerations
- RFID buffer and drain limits prevent blocking during high-frequency notifications.
- Frame parser rejects invalid frames early to avoid unnecessary processing.
- Duplicate EPC filtering reduces redundant MQTT traffic within a TTL window.
- Debug frame dumping is rate-limited to avoid overwhelming the serial output.
- LCD updates are throttled by interval to minimize I2C overhead.
- MQTT retry intervals and keep-alive settings balance responsiveness and network stability.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
- RFID module not responding:
  - Verify baud rate (115200 8N1), RX/TX wiring, and power supply.
  - Check probe results and ensure frame checksum validation passes.
- Invalid frames:
  - Inspect rejected reasons: bad end byte, bad frame checksum, parameter length mismatch, EPC length invalid, PC length mismatch, EPC format invalid, tag CRC mismatch.
  - Use debug frame dump to compare received and calculated CRCs.
- WiFi connection failures:
  - Ensure SSID and password are correct.
  - Use portal `/scan` to verify available networks.
  - Check `/test` response for broker reachability.
- MQTT issues:
  - Confirm broker host and port.
  - Validate username/password if required.
  - Monitor status topic for online/offline messages.
- Configuration problems:
  - Reset NVS via portal `/reset`.
  - Validate host and topic base constraints.
  - Ensure legacy URL migration produces a valid MQTT host.

**Section sources**
- [main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)
- [main.cpp:1764-1785](file://src/main.cpp#L1764-L1785)
- [main.cpp:1540-1583](file://src/main.cpp#L1540-L1583)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)

## Conclusion
This firmware implements a robust ESP32 solution for RFID monitoring with MQTT telemetry and remote control. It features reliable RFID frame parsing and validation, resilient configuration persistence with migration support, a user-friendly captive portal for WiFi and MQTT setup, and clear LCD feedback. The main loop coordinates all subsystems efficiently, ensuring stable operation under varying conditions.

[No sources needed since this section summarizes without analyzing specific files]