# Main Application Logic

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
This document explains the ESP32 main application logic for an RFID monitoring system. It covers how the device switches between configuration and scan modes, initializes WiFi and MQTT, probes the EL-UHF-RMT01 RFID reader, and runs a non-blocking main loop that processes RFID frames, publishes telemetry, updates the LCD, monitors heartbeat, and handles setup button entry into configuration mode.

## Project Structure
The application is organized around a single main controller and two supporting modules:
- Main controller: state machine, initialization, main loop, RFID protocol handling, MQTT client, LCD display, and button handling.
- Configuration storage: NVS-backed configuration structure with validation and migration from legacy HTTP URL to MQTT broker settings.
- Configuration portal: captive portal web server for SSID, password, MQTT broker address, port, credentials, and topic prefix.

```mermaid
graph TB
subgraph "Main Controller"
M["main.cpp<br/>System mode, loop, RFID, MQTT, LCD"]
end
subgraph "Configuration"
C["app_config.h / app_config.cpp<br/>AppConfig + ConfigStore (NVS)"]
end
subgraph "Portal"
P["config_portal.h / config_portal.cpp<br/>WebServer + DNSServer"]
end
M --> C
M --> P
```

**Diagram sources**
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)

**Section sources**
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)

## Core Components
- System mode manager: toggles between CONFIG and SCAN modes based on configuration availability and user input.
- Configuration store: loads, validates, saves, and migrates AppConfig values using NVS.
- Configuration portal: serves a captive portal for network and MQTT broker setup; tests connectivity before saving.
- RFID subsystem: UART-based frame parser, CRC checks, EPC validation, duplicate filtering, and inventory command control.
- MQTT client: connects with Last Will, subscribes to commands, publishes telemetry and heartbeat.
- LCD UI: periodic page rotation showing connection status, IP, reader readiness, last tag, RSSI/PC, server status, and scan mode.
- Button handler: long-press detection to enter configuration mode from scan mode.

**Section sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [main.cpp:32-40](file://src/main.cpp#L32-L40)
- [main.cpp:45-55](file://src/main.cpp#L45-L55)
- [main.cpp:57-117](file://src/main.cpp#L57-L117)
- [main.cpp:169-191](file://src/main.cpp#L169-L191)
- [main.cpp:241-335](file://src/main.cpp#L241-L335)
- [main.cpp:401-414](file://src/main.cpp#L401-L414)
- [main.cpp:849-999](file://src/main.cpp#L849-L999)
- [main.cpp:1159-1288](file://src/main.cpp#L1159-L1288)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:160-270](file://src/app_config.cpp#L160-L270)
- [config_portal.h:22-31](file://src/config_portal.h#L22-L31)
- [config_portal.cpp:16-27](file://src/config_portal.cpp#L16-L27)

## Architecture Overview
The system uses a simple two-mode state machine. On boot, it attempts to load saved configuration and connect to WiFi. If valid, it enters SCAN mode and waits for server commands over MQTT. Otherwise, it starts CONFIG mode with a captive portal. The main loop performs non-blocking operations for RFID parsing, MQTT communication, LCD updates, heartbeat, WiFi checks, and button polling.

```mermaid
stateDiagram-v2
[*] --> CONFIG
CONFIG --> SCAN : "Saved config valid + WiFi connected"
SCAN --> CONFIG : "Hold BOOT 3s"
SCAN --> SCAN : "MQTT commands : idle/multi/single"
CONFIG --> CONFIG : "Portal running + LCD + button check"
```

**Diagram sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:2393-2415](file://src/main.cpp#L2393-L2415)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)
- [main.cpp:2610-2717](file://src/main.cpp#L2610-L2717)

## Detailed Component Analysis

### System State Management: CONFIG vs SCAN
- Modes are represented by an enum and a global currentMode variable.
- Boot flow:
  - Initialize Serial, LCD, RFID UART, probe reader module.
  - Load AppConfig from NVS.
  - If AppConfig is valid and WiFi connects, enter SCAN mode.
  - Otherwise, enter CONFIG mode and start the portal.
- SCAN mode:
  - Stops portal, sets STA mode, builds device identity, sets up MQTT, clears UART buffer, stops any lingering multi-inventory, resets filters and statistics, then connects to MQTT and reports online.
- CONFIG mode:
  - Disconnects MQTT, shows SETUP messages on LCD, starts portal with callback to return to SCAN mode after successful save.

```mermaid
flowchart TD
Start(["Boot"]) --> InitSerial["Init Serial + LCD"]
InitSerial --> InitRFID["Init RFID UART + Probe Module"]
InitRFID --> LoadCfg["Load AppConfig from NVS"]
LoadCfg --> Valid{"Config valid?"}
Valid --> |Yes| ConnectWiFi["Connect WiFi"]
ConnectWiFi --> WifiOk{"Connected?"}
WifiOk --> |Yes| EnterScan["Enter SCAN Mode"]
WifiOk --> |No| EnterConfig["Enter CONFIG Mode"]
Valid --> |No| EnterConfig
EnterScan --> LoopScan["Main Loop: RFID, MQTT, LCD, Heartbeat, WiFi, Button"]
EnterConfig --> LoopConfig["Main Loop: Portal, LCD, Button"]
```

**Diagram sources**
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:2393-2415](file://src/main.cpp#L2393-L2415)
- [main.cpp:2610-2717](file://src/main.cpp#L2610-L2717)

**Section sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [main.cpp:2393-2415](file://src/main.cpp#L2393-L2415)
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)

### Initialization Sequence
- Serial and LCD:
  - Serial at 115200.
  - LCD initialized with I2C pins, backlight enabled, and initial text shown.
- RFID UART:
  - RX buffer increased before begin().
  - Begin with baud rate and pin mapping.
  - Probe module by sending GET_MODULE_INFO and validating response checksum within timeout.
- Configuration:
  - Load AppConfig from NVS; if missing or invalid, remain in CONFIG mode.
- WiFi:
  - Attempt to connect using saved SSID/password; if successful, build device identity and enter SCAN mode.
- MQTT:
  - In SCAN mode, set server, buffer, keep-alive, socket timeout, and callback; connect with Last Will; subscribe to command topic; publish initial heartbeat.

```mermaid
sequenceDiagram
participant Boot as "ESP32 Boot"
participant Main as "main.cpp"
participant RFID as "RFID UART"
participant NVS as "ConfigStore"
participant WiFi as "WiFi"
participant MQTT as "PubSubClient"
Boot->>Main : setup()
Main->>Main : initLCD()
Main->>RFID : setRxBufferSize(), begin(baud, pins)
Main->>RFID : probeReaderModule()
Main->>NVS : load(AppConfig)
alt Config valid
Main->>WiFi : connectWiFi(config)
alt Connected
Main->>Main : enterScanMode()
Main->>Main : buildDeviceIdentity()
Main->>MQTT : mqttSetup()
Main->>MQTT : mqttConnect()
MQTT-->>Main : online status published
else Not connected
Main->>Main : enterConfigMode()
end
else Config invalid
Main->>Main : enterConfigMode()
end
```

**Diagram sources**
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)
- [main.cpp:2004-2177](file://src/main.cpp#L2004-L2177)
- [main.cpp:2223-2282](file://src/main.cpp#L2223-L2282)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)

**Section sources**
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)
- [main.cpp:2004-2177](file://src/main.cpp#L2004-L2177)
- [main.cpp:2223-2282](file://src/main.cpp#L2223-L2282)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)

### Main Loop Architecture and Non-Blocking Operations
The main loop executes in order:
1. If in CONFIG mode, run portal loop, update config LCD, and check setup button.
2. Read RFID bytes and parse frames.
3. Update LCD periodically.
4. Send heartbeat periodically when WiFi and MQTT are ready.
5. Run MQTT loop to handle incoming commands and maintain connection.
6. Manage scan mode:
   - MULTI: resend multi-inventory only if no reader frames received within interval.
   - SINGLE: start single scan when pending and not active; reset filter and send command.
7. Log statistics periodically.
8. Enforce single-scan timeout.
9. Check WiFi reconnection.
10. Check setup button for long press.

```mermaid
flowchart TD
LStart(["loop()"]) --> ModeCheck{"currentMode == CONFIG?"}
ModeCheck --> |Yes| PortalLoop["loopConfigPortal()"]
PortalLoop --> ConfigLCD["updateConfigLCD()"]
ConfigLCD --> ButtonCheck["checkSetupButton()"]
ButtonCheck --> LEnd([Return])
ModeCheck --> |No| RFIDRead["readRFID()"]
RFIDRead --> LCDUpdate["updateLCD()"]
LCDUpdate --> Heartbeat{"Interval reached?"}
Heartbeat --> |Yes| SendHB["sendHeartbeat()"]
Heartbeat --> |No| MQTTLp["mqttLoop()"]
SendHB --> MQTTLp
MQTTLp --> ScanLogic{"serverScanMode"}
ScanLogic --> |MULTI| MultiKeep["Resend multi if idle"]
ScanLogic --> |SINGLE| SingleStart["Start single scan"]
ScanLogic --> |IDLE| Stats["Periodic stats"]
MultiKeep --> Stats
SingleStart --> Stats
Stats --> SingleTimeout["Single scan timeout?"]
SingleTimeout --> WiFiCheck["checkWiFi()"]
WiFiCheck --> ButtonCheck2["checkSetupButton()"]
ButtonCheck2 --> LEnd
```

**Diagram sources**
- [main.cpp:2610-2717](file://src/main.cpp#L2610-L2717)
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1251-1275](file://src/main.cpp#L1251-L1275)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:2288-2308](file://src/main.cpp#L2288-L2308)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)

**Section sources**
- [main.cpp:2610-2717](file://src/main.cpp#L2610-L2717)

### RFID Processing Pipeline
- Frame reception:
  - Drain available UART bytes into a fixed-size buffer with a drain limit to avoid blocking other tasks.
  - Parse frames synchronously by searching for header, type, parameter length, end byte, and frame checksum.
- Validation:
  - Reject malformed frames early; compute and compare frame CRC.
  - For inventory notifications, validate parameter length, RSSI/PC/EPC fields, EPC length bounds, PC consistency, hex format, and tag CRC.
- Deduplication:
  - Use a slot-based filter with TTL to suppress repeated EPCs while still allowing retransmission after TTL expiry.
- Publishing:
  - Only validated frames are sent via MQTT telemetry with event type “tag”.
  - Track counters and history for diagnostics.

```mermaid
flowchart TD
RStart(["readRFID()"]) --> Drain["Drain UART bytes into buffer"]
Drain --> Parse["parseRFIDBuffer()"]
Parse --> Sync["Sync to header BB"]
Sync --> TypeCheck{"Type known?"}
TypeCheck --> |No| SkipByte["Remove 1 byte"]
TypeCheck --> |Yes| PLCheck{"PL within bounds?"}
PLCheck --> |No| RejectPL["Reject + remove 1 byte"]
PLCheck --> |Yes| WaitFrame{"Enough bytes?"}
WaitFrame --> |No| ReturnParse["Return"]
WaitFrame --> |Yes| EndCheck{"End byte OK?"}
EndCheck --> |No| RejectEnd["Reject + remove 1 byte"]
EndCheck --> |Yes| CRCCheck{"Frame CRC OK?"}
CRCCheck --> |No| RejectCRC["Reject + remove 1 byte"]
CRCCheck --> |Yes| Process["processFrame()"]
Process --> Inventory{"Inventory notification?"}
Inventory --> |Yes| Validate["validateInventoryFrame()"]
Validate --> Verdict{"Valid?"}
Verdict --> |No| Drop["Drop + log"]
Verdict --> |Yes| Filter["isDuplicateEpc()"]
Filter --> Publish["publishTelemetry(event='tag')"]
Inventory --> |No| Other["Other frame handling"]
```

**Diagram sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:275-335](file://src/main.cpp#L275-L335)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

**Section sources**
- [main.cpp:1909-1966](file://src/main.cpp#L1909-L1966)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:602-697](file://src/main.cpp#L602-L697)
- [main.cpp:275-335](file://src/main.cpp#L275-L335)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)

### MQTT Communication and Server Commands
- Connection:
  - Set server, buffer size, keep-alive, socket timeout, and message callback.
  - Connect with optional username/password and Last Will to report offline.
  - Subscribe to command topic and publish initial heartbeat.
- Retry:
  - Periodically attempt reconnect unless already connected or retry interval not elapsed.
- Commands:
  - Deserialize JSON payload containing mode, single flag, and sequence number.
  - ApplyServerCommand updates scan mode, manages single scan pending flag, stops multi-inventory when leaving MULTI, and logs changes.
  - Runtime debug toggle supported via optional field.

```mermaid
sequenceDiagram
participant Broker as "MQTT Broker"
participant Client as "PubSubClient"
participant Main as "main.cpp"
participant Cmd as "applyServerCommand()"
Broker-->>Client : Command message
Client->>Main : onMqttMessage(topic, payload)
Main->>Main : deserializeJson()
Main->>Cmd : applyServerCommand(mode, single, seq)
Cmd->>Cmd : Update serverScanMode, flags
Cmd-->>Main : Done
Main->>Broker : Telemetry / Heartbeat
```

**Diagram sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:1251-1275](file://src/main.cpp#L1251-L1275)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)

**Section sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:1251-1275](file://src/main.cpp#L1251-L1275)
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)
- [main.cpp:1351-1401](file://src/main.cpp#L1351-L1401)

### LCD Updates
- Periodic refresh controlled by interval constant.
- Multiple pages cycle through:
  - System title and WiFi status.
  - ESP32 IP address.
  - RFID readiness and tag count.
  - Last EPC.
  - RSSI and PC.
  - Server status.
  - MQTT broker connection.
  - Current scan mode.

**Section sources**
- [main.cpp:45-55](file://src/main.cpp#L45-L55)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [main.cpp:2421-2469](file://src/main.cpp#L2421-L2469)

### Button Handling for Configuration Entry
- Long-press detection on BOOT pin:
  - Debounce via hold time threshold.
  - Only effective in SCAN mode.
  - Triggers transition to CONFIG mode.

**Section sources**
- [main.cpp:32-40](file://src/main.cpp#L32-L40)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [main.cpp:2610-2717](file://src/main.cpp#L2610-L2717)

### Error Handling and Recovery
- Frame rejection:
  - Parser rejects bad end byte, bad frame checksum, too short frames, invalid parameter length, and invalid EPC fields.
  - Statistics track accepted, rejected, and parser-rejected counts.
- MQTT resilience:
  - Last Will marks device offline on abrupt disconnect.
  - Reconnect attempts throttled by retry interval.
  - Offline publish attempts are logged with limited frequency.
- WiFi recovery:
  - Periodic check triggers reconnect when disconnected.
- Reader probing:
  - Validates UART path, baud rate, and pin mapping before inventory.
  - Clears buffers and warns if module does not respond.

**Section sources**
- [main.cpp:1764-1785](file://src/main.cpp#L1764-L1785)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:1251-1275](file://src/main.cpp#L1251-L1275)
- [main.cpp:2288-2308](file://src/main.cpp#L2288-L2308)
- [main.cpp:2004-2177](file://src/main.cpp#L2004-L2177)

## Dependency Analysis
- Main controller depends on:
  - AppConfig and ConfigStore for persistent settings.
  - Config portal for interactive setup.
  - WiFi and PubSubClient for networking.
  - LiquidCrystal_I2C for display.
  - HardwareSerial for RFID communication.
- Configuration portal depends on:
  - WebServer and DNSServer for captive portal.
  - WiFi scanning and temporary STA connection for testing.
  - AppConfig validation and persistence.

```mermaid
graph LR
Main["main.cpp"] --> AppConfig["app_config.h/.cpp"]
Main --> Portal["config_portal.h/.cpp"]
Main --> WiFi["WiFi"]
Main --> MQTT["PubSubClient"]
Main --> LCD["LiquidCrystal_I2C"]
Main --> UART["HardwareSerial RFID"]
Portal --> Web["WebServer"]
Portal --> DNS["DNSServer"]
Portal --> WiFi
Portal --> AppConfig
```

**Diagram sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [main.cpp:401-414](file://src/main.cpp#L401-L414)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-27](file://src/config_portal.cpp#L1-L27)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [main.cpp:401-414](file://src/main.cpp#L401-L414)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-27](file://src/config_portal.cpp#L1-L27)

## Performance Considerations
- Non-blocking design:
  - RFID drain limit prevents long loops during high-frequency notifications.
  - LCD updates throttled by interval.
  - Heartbeat and WiFi checks use intervals.
  - Debug frame dumps rate-limited per second.
- Buffering:
  - Increased UART RX buffer reduces lost bytes under heavy load.
  - Fixed-size frame buffer with safe bounds checking avoids overflow.
- Validation efficiency:
  - Early rejection of malformed frames minimizes CPU work.
  - Slot-based EPC deduplication avoids excessive string comparisons.
- Network resilience:
  - Keep-alive and socket timeouts reduce hanging connections.
  - Retransmission of multi-inventory only after reader silence avoids redundant commands.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
- No RFID responses:
  - Verify UART RX/TX pin mapping and baud rate.
  - Confirm power supply to reader.
  - Check probe output and ensure frame checksum matches.
- Frames rejected:
  - Inspect serial logs for verdict reasons such as bad end byte, bad frame checksum, invalid parameter length, or tag CRC mismatch.
  - Ensure EPC length is even and within allowed bounds.
- MQTT issues:
  - Confirm broker reachable and credentials correct.
  - Use portal test endpoint to validate connection and receive detailed state.
  - Watch for “BROKER OFFLINE” status and retry behavior.
- WiFi problems:
  - Ensure SSID/password are correct.
  - Observe periodic reconnect attempts and AP IP in CONFIG mode.
- Button not entering CONFIG:
  - Hold BOOT for at least the configured hold time while in SCAN mode.

**Section sources**
- [main.cpp:2004-2177](file://src/main.cpp#L2004-L2177)
- [main.cpp:1764-1785](file://src/main.cpp#L1764-L1785)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [main.cpp:1437-1731](file://src/main.cpp#L1437-L1731)
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [main.cpp:2288-2308](file://src/main.cpp#L2288-L2308)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [config_portal.cpp:517-591](file://src/config_portal.cpp#L517-L591)

## Conclusion
The ESP32 application implements a robust, non-blocking main loop that coordinates RFID frame processing, MQTT telemetry and command handling, LCD updates, heartbeat monitoring, and configuration mode entry. Strong validation, deduplication, and error reporting ensure reliable operation under varying conditions. Configuration is flexible and persisted, with a captive portal enabling easy setup and verification before transitioning to SCAN mode.

[No sources needed since this section summarizes without analyzing specific files]