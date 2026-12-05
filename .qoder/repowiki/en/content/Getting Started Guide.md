# Getting Started Guide

<cite>
**Referenced Files in This Document**
- [platformio.ini](file://platformio.ini)
- [server.js](file://server.js)
- [package.json](file://package.json)
- [src/main.cpp](file://src/main.cpp)
- [src/app_config.h](file://src/app_config.h)
- [src/app_config.cpp](file://src/app_config.cpp)
- [src/config_portal.h](file://src/config_portal.h)
- [scripts/pio_fix_intellisense.py](file://scripts/pio_fix_intellisense.py)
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
This guide helps you set up and run the RSV RFID Monitoring System end-to-end. It covers hardware requirements, wiring, firmware installation with PlatformIO, server deployment with Node.js, initial WiFi provisioning via a captive portal, MQTT broker configuration, and first-run usage including tag detection, dashboard access, and device control. The system consists of an ESP32 firmware that reads UHF RFID tags from an EL-UHF-RMT01 module and publishes telemetry over MQTT, and a Node.js server that hosts a real-time dashboard and an embedded MQTT broker.

## Project Structure
The repository contains:
- ESP32 Arduino firmware under src/
- A Node.js server (server.js) with package metadata (package.json)
- PlatformIO configuration (platformio.ini)
- Helper scripts for IntelliSense support

```mermaid
graph TB
subgraph "ESP32 Firmware"
A["src/main.cpp"]
B["src/app_config.h"]
C["src/app_config.cpp"]
D["src/config_portal.h"]
end
subgraph "Server"
E["server.js"]
F["package.json"]
end
subgraph "Build Tools"
G["platformio.ini"]
H["scripts/pio_fix_intellisense.py"]
end
A --> B
A --> C
A --> D
E --> F
G --> H
```

**Diagram sources**
- [src/main.cpp:1-12](file://src/main.cpp#L1-L12)
- [src/app_config.h:1-57](file://src/app_config.h#L1-L57)
- [src/app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [src/config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [server.js:1-23](file://server.js#L1-L23)
- [package.json:1-15](file://package.json#L1-L15)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [scripts/pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:1-23](file://server.js#L1-L23)
- [src/main.cpp:1-12](file://src/main.cpp#L1-L12)

## Core Components
- ESP32 firmware: Handles WiFi, MQTT client, I2C LCD display, and serial communication with the EL-UHF-RMT01 RFID reader. It validates incoming frames, filters duplicates, and publishes telemetry to an MQTT broker.
- Node.js server: Hosts an embedded MQTT broker, serves a web dashboard, receives telemetry, and exposes control endpoints to start/stop scanning on the device.
- Configuration: Stored in ESP32 NVS; configured via a captive portal when no valid config exists.

Key responsibilities:
- Firmware: parse RFID frames, validate CRC, deduplicate EPCs, publish telemetry, handle commands from the server, update LCD, manage WiFi and MQTT lifecycle.
- Server: accept MQTT messages, maintain state, serve dashboard UI, expose REST-like endpoints for control and data, push updates via Server-Sent Events.

**Section sources**
- [src/main.cpp:1-12](file://src/main.cpp#L1-L12)
- [src/main.cpp:404-412](file://src/main.cpp#L404-L412)
- [src/main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [src/main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [src/main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [src/main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)
- [src/main.cpp:2223-2282](file://src/main.cpp#L2223-L2282)
- [src/main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)
- [src/main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)
- [src/app_config.h:1-57](file://src/app_config.h#L1-L57)
- [src/app_config.cpp:128-255](file://src/app_config.cpp#L128-L255)
- [src/config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:59-614](file://server.js#L59-L614)
- [server.js:620-732](file://server.js#L620-L732)
- [server.js:738-800](file://server.js#L738-L800)

## Architecture Overview
The system uses MQTT as the transport between the ESP32 and the Node.js server. The server embeds an MQTT broker and serves a dashboard that displays live telemetry and allows remote control of scan modes.

```mermaid
graph TB
subgraph "Hardware"
ESP["ESP32 DevKit"]
RFID["EL-UHF-RMT01 Reader"]
LCD["I2C LCD 16x2"]
end
subgraph "Network"
BROKER["MQTT Broker (embedded in server)"]
end
subgraph "Server"
NODE["Node.js server.js"]
WEB["Dashboard UI"]
end
ESP --> |WiFi| BROKER
RFID --> |UART| ESP
ESP --> |I2C| LCD
BROKER --> NODE
NODE --> WEB
```

**Diagram sources**
- [src/main.cpp:404-412](file://src/main.cpp#L404-L412)
- [src/main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [src/main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:59-614](file://server.js#L59-L614)

## Detailed Component Analysis

### Hardware Requirements and Wiring
- ESP32 development board
- EL-UHF-RMT01 UHF RFID reader module
- I2C LCD display (16x2)
- Power supply for ESP32 and RFID reader
- Jumper wires

Wiring notes derived from firmware:
- UART2 for RFID: TX/RX mapped to specific GPIOs; ensure correct RX/TX cross connection and baud rate 115200 8N1.
- I2C LCD: SDA/SCL connected to specified GPIOs; address 0x27.

```mermaid
flowchart TD
Start(["Power On"]) --> Init["Init UART2<br/>RFID_BAUD=115200<br/>RX=GPIO17, TX=GPIO16"]
Init --> Probe["Probe Reader Module (0x03)"]
Probe --> OK{"Reader Responded?"}
OK -- Yes --> Ready["Reader Ready"]
OK -- No --> Fix["Check wiring, baud, power"]
Ready --> Scan["Start Inventory Commands"]
Scan --> Parse["Parse Frames & Validate CRC"]
Parse --> Publish["Publish Telemetry via MQTT"]
```

**Diagram sources**
- [src/main.cpp:60-87](file://src/main.cpp#L60-L87)
- [src/main.cpp:178-182](file://src/main.cpp#L178-L182)
- [src/main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)
- [src/main.cpp:2545-2568](file://src/main.cpp#L2545-L2568)

**Section sources**
- [src/main.cpp:45-48](file://src/main.cpp#L45-L48)
- [src/main.cpp:60-87](file://src/main.cpp#L60-L87)
- [src/main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)
- [src/main.cpp:2545-2568](file://src/main.cpp#L2545-L2568)

### Installation Steps

#### Install PlatformIO for ESP32 Firmware
- Use PlatformIO with the espressif32 platform and Arduino framework.
- Required libraries are declared in the project configuration.
- Optional script fixes IntelliSense by pruning missing include paths after compile database generation.

Steps:
1. Install PlatformIO IDE or CLI.
2. Open the project directory.
3. Build and upload the firmware to your ESP32 dev board.
4. Monitor serial output at 115200 baud.

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [scripts/pio_fix_intellisense.py:1-67](file://scripts/pio_fix_intellisense.py#L1-L67)

#### Install Node.js Environment for Server Deployment
- The server requires Node.js and installs dependencies defined in package.json.
- Default HTTP port is 3000; default MQTT broker port is 1883.

Steps:
1. Ensure Node.js is installed.
2. In the project directory, install dependencies.
3. Start the server using the provided script.

**Section sources**
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:1-23](file://server.js#L1-L23)

### Initial Setup Procedure

#### WiFi Provisioning Through Captive Portal
- If no valid configuration is found, the device starts a setup AP and shows instructions on the LCD.
- Connect to the AP SSID shown on the LCD, open the browser to the displayed IP, and enter WiFi credentials and MQTT settings.
- After saving, the device reconnects to your WiFi and enters scan mode.

```mermaid
sequenceDiagram
participant User as "User Browser"
participant ESP as "ESP32 Config Portal"
participant Store as "NVS ConfigStore"
participant WiFi as "WiFi Manager"
participant MQTT as "MQTT Client"
User->>ESP : Open http : //192.168.4.1
ESP-->>User : Show setup form
User->>ESP : Submit SSID, Password, MQTT host/port/user/password/topic
ESP->>Store : Save AppConfig
ESP->>WiFi : Connect to SSID
WiFi-->>ESP : Connected
ESP->>MQTT : Connect to broker
MQTT-->>ESP : Connected
ESP-->>User : Redirect to dashboard
```

**Diagram sources**
- [src/config_portal.h:12-15](file://src/config_portal.h#L12-L15)
- [src/app_config.cpp:160-255](file://src/app_config.cpp#L160-L255)
- [src/main.cpp:2393-2415](file://src/main.cpp#L2393-L2415)
- [src/main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)

**Section sources**
- [src/config_portal.h:12-15](file://src/config_portal.h#L12-L15)
- [src/app_config.cpp:160-255](file://src/app_config.cpp#L160-L255)
- [src/main.cpp:2393-2415](file://src/main.cpp#L2393-L2415)
- [src/main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)

#### MQTT Broker Configuration
- The server embeds an MQTT broker on port 1883.
- Configure the ESP32 with the server’s hostname/IP and port 1883.
- Topics follow the pattern base/deviceId/telemetry, status, and cmd.

Notes:
- Topic base defaults to rsv/rfid.
- Device ID is derived from MAC address.
- Status topic publishes online/offline with Last Will.

**Section sources**
- [src/app_config.h:19-21](file://src/app_config.h#L19-L21)
- [src/app_config.h:26-42](file://src/app_config.h#L26-L42)
- [src/app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [src/main.cpp:1025-1046](file://src/main.cpp#L1025-L1046)
- [src/main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)

#### First Run Instructions
- After successful WiFi and MQTT connection, the device enters IDLE mode and waits for commands from the dashboard.
- Use the dashboard to trigger Single Scan or Multi Scan.
- Observe telemetry on the dashboard and Serial Monitor.

**Section sources**
- [src/main.cpp:2314-2387](file://src/main.cpp#L2314-L2387)
- [src/main.cpp:2610-2718](file://src/main.cpp#L2610-L2718)

### Basic Usage Examples

#### Tag Detection
- Place a UHF RFID tag within range.
- Start Multi Scan from the dashboard or send a command via MQTT.
- Validated frames are published as telemetry events with EPC, RSSI, PC, and raw frame.

```mermaid
sequenceDiagram
participant Dash as "Dashboard"
participant Server as "Node.js server.js"
participant Broker as "MQTT Broker"
participant ESP as "ESP32 Firmware"
Dash->>Server : POST /api/control {mode : "multi"}
Server->>Broker : Publish command to esp32/cmd
Broker-->>ESP : Command received
ESP->>ESP : startMultiInventory()
ESP->>Broker : Publish telemetry event "tag"
Broker-->>Server : Telemetry message
Server-->>Dash : SSE push updated dashboard
```

**Diagram sources**
- [server.js:563-585](file://server.js#L563-L585)
- [server.js:738-800](file://server.js#L738-L800)
- [src/main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)
- [src/main.cpp:1696-1704](file://src/main.cpp#L1696-L1704)

**Section sources**
- [src/main.cpp:1696-1704](file://src/main.cpp#L1696-L1704)
- [src/main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

#### Dashboard Access
- Open the server’s HTTP endpoint in a browser.
- The dashboard polls /api/data and subscribes to /api/events for live updates.
- View total packets, unique tags, duplicate reads, last EPC, RSSI, PC, and device info.

**Section sources**
- [server.js:59-614](file://server.js#L59-L614)
- [server.js:620-732](file://server.js#L620-L732)

#### Device Control
- From the dashboard, click Single Scan, Start Multi Scan, or Stop.
- Commands are sent to the server, which publishes them to the device’s command topic.
- The device applies commands, manages scan states, and reports results.

**Section sources**
- [server.js:563-585](file://server.js#L563-L585)
- [src/main.cpp:1294-1401](file://src/main.cpp#L1294-L1401)

## Dependency Analysis
- ESP32 firmware depends on:
  - WiFi and PubSubClient for MQTT
  - LiquidCrystal_I2C for display
  - ArduinoJson for payload serialization
  - Preferences for NVS storage
- Server depends on:
  - aedes for embedded MQTT broker
  - mqtt client for publishing commands
  - Express-less HTTP server for dashboard and API

```mermaid
graph LR
FW["ESP32 Firmware"] --> WIFI["WiFi"]
FW --> MQTT["PubSubClient"]
FW --> LCD["LiquidCrystal_I2C"]
FW --> JSON["ArduinoJson"]
FW --> NVS["Preferences (NVS)"]
SRV["Node.js Server"] --> BROKER["aedes (MQTT)"]
SRV --> CLIENT["mqtt client"]
SRV --> HTTP["HTTP + SSE"]
```

**Diagram sources**
- [platformio.ini:7-10](file://platformio.ini#L7-L10)
- [src/main.cpp:1-12](file://src/main.cpp#L1-L12)
- [src/app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [server.js:1-23](file://server.js#L1-L23)
- [package.json:10-13](file://package.json#L10-L13)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)

## Performance Considerations
- Frame parsing limits and buffer sizes prevent overflow and dropped bytes during high-throughput multi-inventory.
- Duplicate EPC filtering reduces redundant MQTT traffic while still allowing re-detection after TTL expiry.
- Debug frame dumping is rate-limited to avoid blocking the main loop.
- Heartbeat intervals and retry logic keep connections healthy without flooding the broker.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide

Common issues and resolutions:
- No response from RFID reader:
  - Verify UART wiring (TX/RX cross), baud rate 115200 8N1, and adequate power.
  - Check probe result logs indicating whether the module responded.
- MQTT not connecting:
  - Confirm broker host/IP and port 1883.
  - Ensure WiFi is connected and credentials are correct.
  - Check status topic for offline/online signals.
- Dashboard shows OFFLINE:
  - Ensure server is running and ESP32 has connected to the broker.
  - Verify network connectivity between ESP32 and server machine.
- Duplicate or missing tags:
  - Review duplicate filter TTL and ensure tags are moving out of range to reset detection.
  - Enable debug frames temporarily to inspect raw frames and CRC validation.

Operational tips:
- Use the setup button (hold ~3 seconds) to re-enter configuration mode if needed.
- Monitor Serial output for detailed diagnostics and statistics.
- Reset statistics from the dashboard when necessary.

**Section sources**
- [src/main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)
- [src/main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [src/main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [src/main.cpp:2681-2697](file://src/main.cpp#L2681-L2697)

## Conclusion
You now have the essentials to assemble, configure, and operate the RSV RFID Monitoring System. With the ESP32 firmware reading UHF tags and publishing validated telemetry over MQTT, and the Node.js server providing a real-time dashboard and embedded broker, you can monitor tags, control scan modes, and troubleshoot effectively. For advanced tuning, adjust duplicate filtering, heartbeat intervals, and debug frame logging based on your environment.

[No sources needed since this section summarizes without analyzing specific files]