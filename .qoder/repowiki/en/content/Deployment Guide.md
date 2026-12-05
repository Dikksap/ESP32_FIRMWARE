# Deployment Guide

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
- [server.js](file://server.js)
- [platformio.ini](file://platformio.ini)
- [package.json](file://package.json)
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
This deployment guide explains how to deploy the ESP32 UHF RFID system and its Node.js dashboard server into production. It covers environment configuration for MQTT broker settings, WiFi credentials, and security parameters; hardening measures including network isolation and access controls; monitoring and logging; scaling considerations for multiple devices and high-throughput scenarios; backup and recovery procedures; update strategies; maintenance tasks; and containerization and cloud deployment options.

The firmware publishes telemetry, status, and receives scan commands over MQTT. The Node.js server embeds an MQTT broker, exposes a dashboard with real-time updates, and forwards control commands back to the device.

## Project Structure
The repository contains:
- ESP32 Arduino firmware under `src/`, configured by `platformio.ini`.
- A Node.js server entry point `server.js` with dependencies declared in `package.json`.

```mermaid
graph TB
subgraph "ESP32 Firmware"
MAIN["src/main.cpp"]
CFGH["src/app_config.h"]
CFGC["src/app_config.cpp"]
PORTALH["src/config_portal.h"]
PORTALC["src/config_portal.cpp"]
end
subgraph "Node.js Server"
SERVER["server.js"]
PKG["package.json"]
end
subgraph "Build & Config"
PIO["platformio.ini"]
end
PIO --> MAIN
PKG --> SERVER
MAIN --> CFGH
MAIN --> CFHC
MAIN --> PORTALH
MAIN --> PORTALC
MAIN -- "MQTT telemetry/status/cmd" --> SERVER
SERVER -- "MQTT command" --> MAIN
```

**Diagram sources**
- [main.cpp:1-240](file://src/main.cpp#L1-L240)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-800](file://src/config_portal.cpp#L1-L800)
- [server.js:1-24](file://server.js#L1-L24)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)

## Core Components
- ESP32 firmware:
  - Reads WiFi and MQTT configuration from NVS via `AppConfig`.
  - Connects to the MQTT broker, publishes telemetry and status, subscribes to commands.
  - Implements frame validation, deduplication, heartbeat, and LCD display.
  - Provides a setup portal for initial configuration.
- Node.js server:
  - Embeds an MQTT broker on a configurable port.
  - Exposes HTTP endpoints for dashboard, data snapshot, control, and reset.
  - Bridges MQTT messages to in-memory state and pushes live updates via Server-Sent Events.

Key configuration surfaces:
- ESP32: SSID, WiFi password, MQTT host/port/user/password, topic base prefix.
- Node.js: HTTP port, embedded MQTT port, topic base, offline timeout, payload limits.

**Section sources**
- [app_config.h:10-42](file://src/app_config.h#L10-L42)
- [app_config.cpp:128-255](file://src/app_config.cpp#L128-L255)
- [main.cpp:183-209](file://src/main.cpp#L183-L209)
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [server.js:8-23](file://server.js#L8-L23)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Architecture Overview
The system uses MQTT as the transport between the ESP32 device and the Node.js server. The server hosts both the MQTT broker and the dashboard. Devices publish telemetry and status; the server aggregates data and serves it to browsers via HTTP and SSE. Control flows from the dashboard through HTTP to the server, which publishes commands back to the device.

```mermaid
sequenceDiagram
participant Browser as "Browser Dashboard"
participant HTTP as "Node.js HTTP Server"
participant Bridge as "MQTT Bridge Client"
participant Broker as "Embedded MQTT Broker"
participant Device as "ESP32 Firmware"
Browser->>HTTP : GET / (Dashboard HTML)
Browser->>HTTP : GET /api/data (Snapshot)
Browser->>HTTP : GET /api/events (SSE stream)
Browser->>HTTP : POST /api/control {mode}
HTTP->>Bridge : Publish command to device topic
Bridge->>Broker : Forward command
Broker-->>Device : Command message
Device->>Broker : Publish telemetry/status
Broker-->>Bridge : Telemetry/status
Bridge->>HTTP : Update in-memory state
HTTP-->>Browser : SSE push snapshot
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

## Detailed Component Analysis

### ESP32 Firmware Deployment
- Build and upload:
  - Use PlatformIO with the provided `platformio.ini`.
  - Ensure libraries are resolved before flashing.
- Initial configuration:
  - On first boot or when no valid config exists, the device starts a configuration portal.
  - Access the AP at the configured IP and enter WiFi credentials and MQTT broker details.
  - The portal validates inputs, optionally tests WiFi connectivity and broker reachability, then saves configuration to NVS.
- Runtime behavior:
  - Builds per-device topics using the configured topic base and MAC-derived device ID.
  - Publishes telemetry and status, subscribes to commands, and supports single/multi scan modes.
  - Uses Last Will and periodic heartbeats to signal online/offline status.

```mermaid
flowchart TD
Start(["Boot"]) --> LoadCfg["Load AppConfig from NVS"]
LoadCfg --> Valid{"Config valid?"}
Valid --> |No| Portal["Start Config Portal"]
Portal --> SaveCfg["Save validated config"]
SaveCfg --> ConnectWiFi["Connect to WiFi"]
Valid --> |Yes| ConnectWiFi
ConnectWiFi --> MqttSetup["Configure MQTT client"]
MqttSetup --> MqttConnect["Connect to broker with LWT"]
MqttConnect --> Subscribe["Subscribe to command topic"]
Subscribe --> Loop["Main loop: parse frames, publish telemetry, handle commands"]
```

**Diagram sources**
- [app_config.cpp:160-255](file://src/app_config.cpp#L160-L255)
- [config_portal.cpp:597-747](file://src/config_portal.cpp#L597-L747)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [config_portal.h:12-33](file://src/config_portal.h#L12-L33)
- [config_portal.cpp:1-800](file://src/config_portal.cpp#L1-L800)
- [app_config.h:10-42](file://src/app_config.h#L10-L42)
- [app_config.cpp:128-255](file://src/app_config.cpp#L128-L255)
- [main.cpp:1005-1046](file://src/main.cpp#L1005-L1046)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)

### Node.js Server Deployment
- Install dependencies and start:
  - Run the project’s start script to launch the server.
- Environment variables:
  - Set HTTP port and embedded MQTT port via environment variables.
- Topics:
  - Topic base is used to build device-specific telemetry, status, and command topics.
- Endpoints:
  - Dashboard page, data snapshot, SSE events, control commands, and statistics reset.

```mermaid
classDiagram
class Server {
+startMqttBroker()
+startMqttBridge()
+listenHttp()
}
class MqttBroker {
+handle(client)
+on(client)
+on(clientDisconnect)
}
class BridgeClient {
+connect(url)
+subscribe(topics)
+publish(topic,payload,options)
}
class HttpEndpoints {
+GET "/"
+GET "/api/data"
+GET "/api/events"
+POST "/api/control"
+POST "/api/reset"
}
Server --> MqttBroker : "creates"
Server --> BridgeClient : "uses"
Server --> HttpEndpoints : "exposes"
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

**Section sources**
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:8-23](file://server.js#L8-L23)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Dependency Analysis
- ESP32 firmware depends on:
  - WiFi stack, PubSubClient for MQTT, LiquidCrystal_I2C for LCD, ArduinoJson for JSON serialization, and Preferences for NVS storage.
- Node.js server depends on:
  - Aedes for embedded MQTT broker, mqtt client for bridging, and built-in http/net modules.

```mermaid
graph LR
ESP["ESP32 Firmware"] --> WiFi["WiFi Stack"]
ESP --> MQTT["PubSubClient"]
ESP --> LCD["LiquidCrystal_I2C"]
ESP --> JSON["ArduinoJson"]
ESP --> NVS["Preferences/NVS"]
NODE["Node.js Server"] --> AEDES["Aedes Broker"]
NODE --> MQTTC["mqtt Client"]
NODE --> HTTP["http/net"]
```

**Diagram sources**
- [platformio.ini:7-10](file://platformio.ini#L7-L10)
- [package.json:10-13](file://package.json#L10-L13)

**Section sources**
- [platformio.ini:7-10](file://platformio.ini#L7-L10)
- [package.json:10-13](file://package.json#L10-L13)

## Performance Considerations
- ESP32:
  - Frame parsing includes strict validation and CRC checks to prevent malformed data from reaching MQTT.
  - Duplicate EPC filtering reduces redundant telemetry during continuous multi-scan mode.
  - Heartbeat interval and retry intervals balance responsiveness with resource usage.
- Node.js:
  - In-memory deduplication window prevents duplicate reads from inflating counters.
  - Activity list and unique tag index are bounded to limit memory growth.
  - SSE pushes snapshots only when clients are connected; ping keeps proxies alive.

Recommendations:
- Tune MQTT keep-alive and socket timeouts according to network conditions.
- Adjust dedupe windows and activity limits based on expected throughput.
- Monitor CPU and memory usage on the server under load; consider horizontal scaling if needed.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Device cannot connect to WiFi:
  - Verify SSID and password via the configuration portal.
  - Check that the AP remains active while STA attempts connection.
- MQTT broker unreachable:
  - Use the portal’s broker test endpoint to validate host, port, and credentials.
  - Confirm firewall rules allow TCP traffic to the MQTT port.
- No telemetry received:
  - Ensure device and server share the same topic base.
  - Check device status topic and Last Will messages.
- Dashboard shows offline:
  - Confirm heartbeat frequency and offline timeout settings.
  - Validate SSE connection and proxy buffering headers.

Operational tips:
- Enable runtime debug frame dumping via MQTT command when diagnosing reader issues.
- Reset statistics from the dashboard to clear counters without rebooting the device.

**Section sources**
- [config_portal.cpp:517-591](file://src/config_portal.cpp#L517-L591)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [main.cpp:1383-1401](file://src/main.cpp#L1383-L1401)
- [server.js:1315-1337](file://server.js#L1315-L1337)

## Conclusion
Deploying this system requires careful configuration of WiFi and MQTT settings, attention to security boundaries, and ongoing monitoring. The firmware’s robust frame validation and the server’s bounded in-memory structures provide a solid foundation for production use. For scale-out, isolate networks, secure MQTT endpoints, and consider external brokers and reverse proxies. Regular backups of device configuration and server logs will simplify recovery and maintenance.

[No sources needed since this section summarizes without analyzing specific files]

## Appendices

### Production Setup Procedures

#### ESP32 Firmware
- Build and flash:
  - Use PlatformIO with `platformio.ini`.
- Initial configuration:
  - Boot into configuration portal mode.
  - Enter SSID, WiFi password, MQTT host/port, optional user/password, and topic base.
  - Optionally test WiFi and broker reachability before saving.
- Post-setup verification:
  - Confirm device connects to WiFi and MQTT.
  - Verify telemetry and status topics appear on the broker.
  - Test single and multi scan commands from the dashboard.

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [config_portal.h:12-33](file://src/config_portal.h#L12-L33)
- [config_portal.cpp:597-747](file://src/config_portal.cpp#L597-L747)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)

#### Node.js Server
- Install dependencies and start:
  - Run the project’s start script.
- Configure ports:
  - Set HTTP port and embedded MQTT port via environment variables.
- Verify endpoints:
  - Open the dashboard, confirm data snapshot and SSE stream.
  - Send control commands and observe device response.

**Section sources**
- [package.json:1-15](file://package.json#L1-L15)
- [server.js:8-23](file://server.js#L8-L23)
- [server.js:1202-1355](file://server.js#L1202-L1355)

### Environment Configuration

#### MQTT Broker Settings
- ESP32:
  - Host, port, optional username/password, and topic base prefix are stored in NVS.
  - Default topic base is used when not specified.
- Node.js:
  - Embedded broker listens on a configurable port.
  - Bridge client subscribes to telemetry and status topics.

**Section sources**
- [app_config.h:19-42](file://src/app_config.h#L19-L42)
- [app_config.cpp:128-255](file://src/app_config.cpp#L128-L255)
- [server.js:8-23](file://server.js#L8-L23)
- [server.js:1088-1200](file://server.js#L1088-L1200)

#### WiFi Credentials
- Entered via the configuration portal and saved to NVS.
- Portal validates inputs and attempts STA connection before saving.

**Section sources**
- [config_portal.cpp:470-511](file://src/config_portal.cpp#L470-L511)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)

#### Security Parameters
- MQTT authentication:
  - Optional username/password supported by the firmware.
  - Broker should enforce access control and TLS in production.
- Network isolation:
  - Place devices and servers in isolated VLANs.
  - Restrict MQTT ports to trusted subnets.
- Payload limits:
  - Server enforces maximum body size and dedupe windows.

**Section sources**
- [app_config.h:10-42](file://src/app_config.h#L10-L42)
- [server.js:18-23](file://server.js#L18-L23)

### Monitoring and Logging
- ESP32:
  - Serial logs include MQTT connection states, command handling, and frame validation results.
  - Debug frame dumping can be toggled via MQTT command.
- Node.js:
  - Console logs capture MQTT events, control actions, and errors.
  - Dashboard displays device status, counters, and recent activities.

**Section sources**
- [main.cpp:154-162](file://src/main.cpp#L154-L162)
- [main.cpp:1383-1401](file://src/main.cpp#L1383-L1401)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1361-1389](file://server.js#L1361-L1389)

### Scaling Considerations
- Multiple devices:
  - Each device uses a unique ID derived from MAC address.
  - Topic base allows grouping devices by site or function.
- High throughput:
  - Dedupe windows and bounded activity lists reduce memory pressure.
  - Consider external MQTT brokers and horizontal scaling of the server behind a load balancer.
- Backpressure:
  - MQTT QoS and retained messages ensure new devices receive current mode.

**Section sources**
- [main.cpp:1025-1046](file://src/main.cpp#L1025-L1046)
- [server.js:801-924](file://server.js#L801-L924)
- [server.js:1003-1037](file://server.js#L1003-L1037)

### Backup and Recovery
- Device configuration:
  - Stored in NVS under a dedicated namespace.
  - Clear operation resets all configuration fields.
- Server state:
  - In-memory counters and tag index are reset via the dashboard endpoint.
  - Persist logs externally for audit and troubleshooting.

**Section sources**
- [app_config.cpp:160-255](file://src/app_config.cpp#L160-L255)
- [server.js:1315-1337](file://server.js#L1315-L1337)

### Update Strategies
- Firmware updates:
  - Flash new binaries via PlatformIO or OTA if enabled.
  - Preserve NVS unless intentionally resetting configuration.
- Server updates:
  - Restart the process after updating dependencies or code.
  - Use process managers to ensure automatic restarts.

[No sources needed since this section provides general guidance]

### Maintenance Tasks
- Periodically review logs for rejected frames and connection errors.
- Monitor dedupe counts and unique tag metrics for anomalies.
- Rotate credentials and verify MQTT ACLs.
- Validate backup integrity and test recovery procedures.

[No sources needed since this section provides general guidance]

### Containerization and Cloud Deployment
- Containerize the Node.js server:
  - Include dependencies and set environment variables for ports.
  - Map HTTP and MQTT ports to the host or service mesh.
- Cloud considerations:
  - Use managed MQTT brokers with TLS and IAM-based access.
  - Place the server in a private subnet and expose the dashboard via an authenticated reverse proxy.
  - Configure health checks and auto-scaling policies.

[No sources needed since this section provides general guidance]