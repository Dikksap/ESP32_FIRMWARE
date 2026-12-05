# Configuration Reference

<cite>
**Referenced Files in This Document**
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
- [main.cpp](file://src/main.cpp)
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
This document is a comprehensive configuration reference for the ESP32 RFID monitoring system. It covers all system parameters and settings, including WiFi credentials, MQTT broker settings, device identification, scan mode parameters, NVS storage layout, migration from legacy HTTP to MQTT configuration, backup/restore operations, runtime configuration changes, hot-reload capabilities, validation mechanisms, examples, and security best practices.

The configuration model centers on an AppConfig structure that holds WiFi SSID/password, MQTT host/port/user/password, and a topic base prefix. The configuration is persisted in NVS using the Preferences library under a dedicated namespace. A captive portal provides a web UI for scanning WiFi networks, testing MQTT connectivity, saving configuration, and resetting stored settings.

## Project Structure
Configuration-related code is organized into two main modules:
- app_config: Defines the configuration data model, validation, and NVS persistence (load/save/clear).
- config_portal: Implements the captive portal, web routes, WiFi scanning, MQTT probe, save/test/reset handlers, and portal lifecycle management.
- main: Integrates configuration loading, mode transitions between configuration and scan modes, WiFi connection, and MQTT setup.

```mermaid
graph TB
subgraph "Configuration Layer"
AC["AppConfig<br/>Validation & Defaults"]
CS["ConfigStore<br/>NVS Load/Save/Clear"]
end
subgraph "Portal Layer"
CP["Config Portal<br/>Web Server + Routes"]
DNS["DNS Captive Portal"]
WIFISCAN["WiFi Scan API"]
MQTTPROBE["MQTT Probe API"]
end
subgraph "Application Layer"
MAIN["Main App<br/>Mode Switching"]
WIFI["WiFi Connection"]
MQTT["MQTT Setup & Loop"]
end
MAIN --> AC
MAIN --> CS
MAIN --> CP
CP --> AC
CP --> CS
CP --> WIFISCAN
CP --> MQTTPROBE
CP --> DNS
MAIN --> WIFI
MAIN --> MQTT
```

**Diagram sources**
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)
- [config_portal.cpp:790-805](file://src/config_portal.cpp#L790-L805)
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)

**Section sources**
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)

## Core Components
- AppConfig: Holds WiFi SSID/password, MQTT host/port/user/password, and topicBase. Includes isValid() for validation.
- ConfigStore: Namespace providing load(), save(), and clear() functions backed by NVS Preferences.
- Config Portal: Web server with routes for root form, WiFi scan, save, test, reset, and status. Handles WiFi STA connection attempts and MQTT probing.
- Main Integration: Loads configuration at boot, decides between CONFIG and SCAN modes, connects WiFi, builds device identity, sets up MQTT, and manages runtime loops.

Key default values and constraints:
- Default MQTT port: 1883
- Default topic base: rsv/rfid
- Max lengths: SSID 32, password 64, host 64, topic 64
- Topic validation disallows leading/trailing slashes, wildcards (+/#), spaces, dollar sign, and control characters.
- Host validation disallows spaces, slashes, colons, backslashes, and control characters.
- Port parsing accepts empty as default; invalid or out-of-range returns 0 to trigger validation failure.

**Section sources**
- [app_config.h:10-42](file://src/app_config.h#L10-L42)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [config_portal.cpp:452-468](file://src/config_portal.cpp#L452-L468)

## Architecture Overview
The configuration architecture follows a layered approach:
- Data Model and Validation: AppConfig defines fields and validation rules.
- Persistence: ConfigStore uses NVS Preferences for durable storage.
- User Interface: Config Portal exposes web endpoints for interactive configuration.
- Application Flow: Main loads configuration, validates it, and transitions to SCAN mode if valid; otherwise enters CONFIG mode.

```mermaid
sequenceDiagram
participant Boot as "Boot/Main"
participant Store as "ConfigStore"
participant Portal as "Config Portal"
participant WiFi as "WiFi"
participant MQTT as "MQTT"
Boot->>Store : load(config)
Store-->>Boot : config (with migration if needed)
alt config.isValid() && WiFi connected
Boot->>WiFi : connectWiFi(config)
Boot->>MQTT : mqttSetup()
Boot->>Boot : enterScanMode()
else invalid or no WiFi
Boot->>Portal : startConfigPortal(config, enterScanMode)
Portal->>WiFi : connectCandidate(candidate)
Portal->>Store : save(candidate)
Portal-->>Boot : callback enterScanMode()
end
```

**Diagram sources**
- [main.cpp:2531-2604](file://src/main.cpp#L2531-L2604)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)

## Detailed Component Analysis

### Configuration Data Model and Validation
AppConfig contains:
- ssid: WiFi network name (max 32 chars)
- wifiPassword: WiFi password (max 64 chars)
- mqttHost: Broker hostname/IP (max 64 chars)
- mqttPort: Broker port (default 1883)
- mqttUser: Optional username (max 64 chars)
- mqttPassword: Optional password (max 64 chars)
- topicBase: Prefix for telemetry topics (default rsv/rfid, max 64 chars)

Validation rules enforced by isValid():
- SSID must be non-empty and within length limit.
- Password must not exceed length limit.
- Host must be non-empty, within length limit, and free of forbidden characters.
- Port must not be zero.
- Username and password must not exceed length limits.
- Topic base must pass isValidTopicBase().

Topic base validation:
- Non-empty and within length limit.
- No leading or trailing slash.
- No wildcard characters (+, #), space, dollar sign ($), or control characters (< 0x20).

Host validation:
- Non-empty and within length limit.
- No spaces, slashes, colons, backslashes, or control characters.

```mermaid
flowchart TD
Start(["isValid() Entry"]) --> CheckSSID["Check SSID length"]
CheckSSID --> SSIDOK{"SSID OK?"}
SSIDOK --> |No| Fail["Return false"]
SSIDOK --> |Yes| CheckPass["Check password length"]
CheckPass --> PassOK{"Password OK?"}
PassOK --> |No| Fail
PassOK --> |Yes| CheckHost["Validate host"]
CheckHost --> HostOK{"Host OK?"}
HostOK --> |No| Fail
HostOK --> |Yes| CheckPort["Check port != 0"]
CheckPort --> PortOK{"Port OK?"}
PortOK --> |No| Fail
PortOK --> |Yes| CheckUser["Check user length"]
CheckUser --> UserOK{"User OK?"}
UserOK --> |No| Fail
UserOK --> |Yes| CheckTopic["Validate topic base"]
CheckTopic --> TopicOK{"Topic OK?"}
TopicOK --> |No| Fail
TopicOK --> |Yes| Success["Return true"]
```

**Diagram sources**
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)

**Section sources**
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)

### NVS Storage Layout and Migration
NVS keys are stored under the namespace "rfidcfg":
- ssid: String
- pass: String
- mqttHost: String
- mqttPort: UShort
- mqttUser: String
- mqttPass: String
- topic: String
- url: Legacy key (removed after save)

Migration procedure:
- On load, if mqttHost is empty and legacy URL exists, extract host from HTTP/HTTPS URL.
- Set mqttPort to default and topicBase to default.
- If migrated config is valid, save it to NVS, removing the legacy URL key.

```mermaid
flowchart TD
LoadStart(["load() Entry"]) --> BeginPrefs["Begin NVS read-only"]
BeginPrefs --> ReadFields["Read all fields with defaults"]
ReadFields --> CheckLegacy{"mqttHost empty AND legacy URL present?"}
CheckLegacy --> |No| EndLoad["End NVS, return isValid()"]
CheckLegacy --> |Yes| ExtractHost["Extract host from legacy URL"]
ExtractHost --> SetDefaults["Set mqttPort=default, topicBase=default"]
SetDefaults --> ValidateMigrated{"isValid()?"}
ValidateMigrated --> |Yes| SaveMigrated["save(migrated)"]
SaveMigrated --> EndLoad
ValidateMigrated --> |No| EndLoad
```

**Diagram sources**
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)
- [app_config.cpp:93-124](file://src/app_config.cpp#L93-L124)

**Section sources**
- [app_config.cpp:13-24](file://src/app_config.cpp#L13-L24)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)

### Configuration Portal and Runtime Changes
The portal provides:
- Root page: Form pre-filled with current config or defaults.
- WiFi scan: GET /scan returns JSON list of nearby networks with RSSI.
- Save: POST /save validates candidate, attempts WiFi STA connection, saves to NVS, updates in-memory config, and triggers callback to exit portal.
- Test: POST /test validates candidate, connects WiFi, probes MQTT broker, returns JSON with state and message.
- Reset: POST /reset clears NVS and resets in-memory config to defaults.
- Status: GET /status returns AP IP, client count, STA connected flag, and STA IP.

Hot-reload behavior:
- Saving via portal updates in-memory AppConfig immediately and persists to NVS.
- After successful save, portal waits briefly then invokes the saved callback to transition to SCAN mode.
- Running in SCAN mode, pressing BOOT button for 3 seconds re-enters CONFIG mode without reboot.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Portal as "Config Portal"
participant WiFi as "WiFi"
participant Store as "ConfigStore"
participant Main as "Main Callback"
Browser->>Portal : POST /save (form fields)
Portal->>Portal : readFormFields()
Portal->>Portal : candidateFromForm()
Portal->>Portal : candidate.isValid()
alt Valid
Portal->>WiFi : connectCandidate(candidate)
alt Connected
Portal->>Store : save(candidate)
Portal->>Portal : update in-memory config
Portal-->>Browser : Notice page
Portal->>Main : callback enterScanMode()
else Not Connected
Portal-->>Browser : Error notice
end
else Invalid
Portal-->>Browser : Validation error notice
end
```

**Diagram sources**
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:470-511](file://src/config_portal.cpp#L470-L511)
- [config_portal.cpp:813-904](file://src/config_portal.cpp#L813-L904)

**Section sources**
- [config_portal.cpp:331-375](file://src/config_portal.cpp#L331-L375)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)
- [config_portal.cpp:753-769](file://src/config_portal.cpp#L753-L769)
- [config_portal.cpp:813-904](file://src/config_portal.cpp#L813-L904)

### Device Identification and Topics
Device identity is built using the ESP32 MAC address and used to construct MQTT topics:
- Telemetry topic: <topicBase>/<deviceId>/telemetry
- Status topic: <topicBase>/<deviceId>/status
- Command topic: <topicBase>/<deviceId>/command

The deviceId is derived from the MAC address during SCAN mode entry.

**Section sources**
- [main.cpp:407-412](file://src/main.cpp#L407-L412)
- [main.cpp:2314-2331](file://src/main.cpp#L2314-L2331)

### Scan Mode Parameters
Scan mode is controlled by server commands over MQTT:
- Modes: SCAN_IDLE, SCAN_MULTI
- Single scan: Pending flag, active flag, timeout (2500 ms)
- Multi scan: Refresh interval (10000 ms), last reader frame time tracking
- Duplicate EPC filter: TTL 5000 ms, slots 16

These parameters ensure efficient scanning and prevent duplicate transmissions while respecting reader notification streams.

**Section sources**
- [main.cpp:197-211](file://src/main.cpp#L197-L211)
- [main.cpp:254-273](file://src/main.cpp#L254-L273)
- [main.cpp:2651-2677](file://src/main.cpp#L2651-L2677)

## Dependency Analysis
Configuration dependencies:
- app_config depends on Arduino.h and Preferences.h.
- config_portal depends on DNSServer, PubSubClient, WebServer, and WiFi.
- main integrates both modules and handles system mode transitions.

External libraries:
- LiquidCrystal_I2C for LCD display.
- ArduinoJson for JSON handling.
- PubSubClient for MQTT communication.

Build configuration:
- PlatformIO environment targets esp32dev with Arduino framework.
- Monitor speed 115200, upload speed 921600.

```mermaid
graph LR
AC["app_config.h/.cpp"] --> PREF["Preferences.h"]
CP["config_portal.h/.cpp"] --> WEB["WebServer.h"]
CP --> DNS["DNSServer.h"]
CP --> MQTT["PubSubClient.h"]
CP --> WIFI["WiFi.h"]
MAIN["main.cpp"] --> AC
MAIN --> CP
MAIN --> MQTT
MAIN --> WIFI
```

**Diagram sources**
- [app_config.cpp:1-4](file://src/app_config.cpp#L1-L4)
- [config_portal.cpp:1-7](file://src/config_portal.cpp#L1-L7)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Performance Considerations
- WiFi connection attempts use timeouts to avoid blocking indefinitely.
- MQTT probe uses socket timeout to prevent long hangs during connectivity checks.
- Debug frame dumping is rate-limited to avoid overwhelming the loop.
- EPC duplicate filtering reduces redundant MQTT messages.
- NVS operations are minimal and validated before write to reduce wear.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Invalid configuration: Ensure SSID is non-empty, host is valid, port is within range, and topic base has no forbidden characters.
- WiFi connection failures: Verify SSID/password and signal strength; portal logs errors and retries.
- MQTT probe failures: Check broker availability, credentials, and port; portal returns detailed state codes.
- Legacy URL migration: Confirm old "url" key exists; migration extracts host and sets defaults.
- Reset configuration: Use POST /reset to clear NVS and revert to defaults.

Error codes from MQTT probe:
- -4: timeout
- -3: connection lost
- -2: TCP connect failed
- -1: disconnected
- 1: wrong protocol
- 2: client id rejected
- 3: broker unavailable
- 4: username/password wrong
- 5: not authorized

**Section sources**
- [config_portal.cpp:517-531](file://src/config_portal.cpp#L517-L531)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [app_config.cpp:226-255](file://src/app_config.cpp#L226-L255)

## Conclusion
This configuration reference outlines the complete set of parameters, validation rules, storage layout, migration procedures, and runtime behaviors for the ESP32 RFID system. By leveraging the AppConfig model, ConfigStore persistence, and the Config Portal interface, users can securely configure WiFi and MQTT settings, migrate from legacy HTTP URLs, and manage device operation modes effectively. Adhering to the validation rules and security best practices ensures reliable operation and protection of sensitive credentials.

[No sources needed since this section summarizes without analyzing specific files]

## Appendices

### Configuration Parameters Summary
- WiFi SSID: Required, max 32 characters.
- WiFi Password: Optional but recommended, max 64 characters.
- MQTT Host: Required, max 64 characters, no spaces/slashes/colons/backslashes.
- MQTT Port: Required, 1–65535, default 1883.
- MQTT User: Optional, max 64 characters.
- MQTT Password: Optional, max 64 characters.
- Topic Base: Required, max 64 characters, no leading/trailing slashes, no wildcards or control characters.

### NVS Keys
- Namespace: rfidcfg
- Keys: ssid, pass, mqttHost, mqttPort, mqttUser, mqttPass, topic, url (legacy)

### Web API Endpoints
- GET /: Configuration form
- GET /scan: WiFi scan JSON
- POST /save: Save configuration
- POST /test: Test MQTT connectivity
- POST /reset: Clear configuration
- GET /status: Portal status JSON

### Security Best Practices
- Avoid hardcoding credentials; use portal or programmatic methods.
- Validate all inputs before saving to NVS.
- Use strong passwords for WiFi and MQTT.
- Restrict access to the portal by connecting only to the device’s AP when configuring.
- Regularly reset configuration if credentials are compromised.

[No sources needed since this section provides general guidance]