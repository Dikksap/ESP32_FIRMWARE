# Configuration Management

<cite>
**Referenced Files in This Document**
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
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
This document explains the ESP32 configuration management system used to persist and apply device settings for WiFi, MQTT broker connectivity, topic base, and device identification. It covers:
- Configuration structure and validation rules
- NVS-based persistent storage with key naming conventions and data serialization
- Migration from legacy HTTP-based configuration to MQTT-based configuration
- Default values and error handling
- Configuration reset procedures and factory defaults restoration
- Security considerations for sensitive data storage

The system is designed to be robust, backward-compatible, and easy to configure via an on-device web portal.

## Project Structure
The configuration subsystem spans three main files:
- app_config.h/cpp: Defines the AppConfig structure, validation, and NVS persistence (ConfigStore).
- config_portal.h/cpp: Implements a captive portal for interactive configuration, including WiFi scanning, broker probing, saving, and resetting.
- main.cpp: Integrates configuration into the application lifecycle, including mode switching and usage of AppConfig across the system.

```mermaid
graph TB
subgraph "Configuration Layer"
AC["AppConfig<br/>Validation + NVS"]
CS["ConfigStore<br/>NVS I/O"]
end
subgraph "Portal Layer"
CP["Config Portal<br/>Web UI + Routes"]
end
subgraph "Application"
MAIN["Main Loop<br/>Mode & Integration"]
end
MAIN --> CP
CP --> AC
AC --> CS
```

**Diagram sources**
- [app_config.h:26-54](file://src/app_config.h#L26-L54)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)
- [config_portal.cpp:790-805](file://src/config_portal.cpp#L790-L805)
- [main.cpp:1-20](file://src/main.cpp#L1-L20)

**Section sources**
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)
- [main.cpp:1-20](file://src/main.cpp#L1-L20)

## Core Components
- AppConfig: Holds WiFi credentials, MQTT broker host/port/user/password, and topic base. Includes an isValid() method that enforces validation rules.
- ConfigStore: Namespace providing load(), save(), and clear() functions backed by ESP32 Preferences (NVS).
- Config Portal: Web interface exposing routes for scanning WiFi, testing broker connectivity, saving configuration, and resetting to defaults.
- Main integration: Declares AppConfig instance and coordinates startup modes and portal lifecycle.

Key responsibilities:
- Validation ensures required fields are present and within allowed lengths and formats.
- NVS stores all fields under a dedicated namespace and removes legacy keys after migration.
- Portal provides user-friendly operations and immediate feedback.

**Section sources**
- [app_config.h:26-54](file://src/app_config.h#L26-L54)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)
- [config_portal.cpp:790-805](file://src/config_portal.cpp#L790-L805)

## Architecture Overview
The configuration flow integrates three layers:
- Application layer uses AppConfig and ConfigStore to read/write settings.
- Portal layer exposes HTTP endpoints to collect, validate, test, and persist configuration.
- Storage layer uses NVS for durable persistence across reboots.

```mermaid
sequenceDiagram
participant User as "User Browser"
participant Portal as "Config Portal"
participant Store as "ConfigStore (NVS)"
participant App as "AppConfig / Main"
User->>Portal : GET "/"
Portal-->>User : HTML form pre-filled from AppConfig
User->>Portal : POST "/save" {ssid,password,host,port,user,mqttpass,topic}
Portal->>App : candidateFromForm() -> isValid()
alt Valid
Portal->>Portal : connectCandidate(candidate)
Portal->>Store : save(candidate)
Store-->>Portal : success/failure
Portal-->>User : Notice page + STA IP
Portal->>App : notify saved (callback)
else Invalid
Portal-->>User : Form with error message
end
```

**Diagram sources**
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [app_config.cpp:160-200](file://src/app_config.cpp#L160-L200)

## Detailed Component Analysis

### Configuration Data Model and Validation
- Fields:
  - ssid: WiFi SSID (max length enforced)
  - wifiPassword: WiFi password (max length enforced)
  - mqttHost: Broker hostname or IP (no spaces, slashes, colons, backslashes; printable ASCII)
  - mqttPort: Broker port (non-zero; default provided if missing)
  - mqttUser: Optional username
  - mqttPassword: Optional password
  - topicBase: Topic prefix (no leading/trailing slash, no wildcards, no control characters)
- Validation rules:
  - Required fields checked for non-empty and max length constraints.
  - Host must not contain invalid characters and must be non-empty.
  - Port must be non-zero.
  - Topic base must pass strict formatting checks.

```mermaid
flowchart TD
Start(["isValid() Entry"]) --> CheckSSID["Check SSID length > 0 and <= MAX"]
CheckSSID --> |Fail| ReturnFalse["Return false"]
CheckSSID --> CheckPass["Check password length <= MAX"]
CheckPass --> |Fail| ReturnFalse
CheckPass --> CheckHost["Validate host format"]
CheckHost --> |Fail| ReturnFalse
CheckHost --> CheckPort["Check port != 0"]
CheckPort --> |Fail| ReturnFalse
CheckPort --> CheckUser["Check user length <= MAX"]
CheckUser --> |Fail| ReturnFalse
CheckUser --> CheckTopic["Validate topic base"]
CheckTopic --> |Fail| ReturnFalse
CheckTopic --> ReturnTrue["Return true"]
```

**Diagram sources**
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)

**Section sources**
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)

### NVS Persistence and Key Naming
- Namespace: A dedicated NVS namespace groups all configuration keys.
- Keys:
  - ssid
  - pass
  - mqttHost
  - mqttPort
  - mqttUser
  - mqttPass
  - topic
  - url (legacy, removed after successful save)
- Serialization:
  - Strings stored using putString/getString.
  - Port stored as unsigned short via putUShort/getUShort.
- Behavior:
  - save() validates before writing and removes legacy URL key.
  - load() reads all keys, applies defaults where missing, and triggers migration if needed.
  - clear() wipes the entire namespace.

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
+bool isValid() const
}
class ConfigStore {
+load(AppConfig&) bool
+save(const AppConfig&) bool
+clear() void
}
class Preferences {
+begin(namespace, rw) bool
+putString(key, value) size_t
+getString(key, default) String
+putUShort(key, value) size_t
+getUShort(key, default) uint16_t
+remove(key) bool
+clear() void
+end() void
}
ConfigStore --> Preferences : "uses"
ConfigStore --> AppConfig : "reads/writes"
```

**Diagram sources**
- [app_config.h:26-54](file://src/app_config.h#L26-L54)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

**Section sources**
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)

### Migration from Legacy HTTP to MQTT
- Legacy key: url stored as full HTTP(S) server URL.
- Migration logic:
  - On load, if mqttHost is empty but legacy url exists, parse host from url.
  - Strip scheme, path, and optional port to extract host.
  - Set mqttPort to default and topicBase to default.
  - If migrated config is valid, immediately save it to NVS.

```mermaid
flowchart TD
LoadStart(["load() Entry"]) --> ReadKeys["Read all keys from NVS"]
ReadKeys --> HasLegacy{"mqttHost empty AND legacy url present?"}
HasLegacy --> |No| Validate["Validate config"]
HasLegacy --> |Yes| ParseHost["Parse host from legacy url"]
ParseHost --> ParseOk{"Host parsed OK?"}
ParseOk --> |No| Validate
ParseOk --> ApplyDefaults["Set mqttPort=default, topicBase=default"]
ApplyDefaults --> SaveMigrated["save(migrated config)"]
SaveMigrated --> Validate
Validate --> ReturnResult["Return isValid()"]
```

**Diagram sources**
- [app_config.cpp:89-124](file://src/app_config.cpp#L89-L124)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)

**Section sources**
- [app_config.cpp:89-124](file://src/app_config.cpp#L89-L124)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)

### Configuration Portal Operations
- AP setup:
  - Starts AP with fixed IP and DNS catch-all.
  - Serves a responsive HTML form pre-filled from current AppConfig.
- Routes:
  - GET "/" renders configuration form.
  - GET "/scan" returns nearby WiFi networks as JSON.
  - POST "/save" validates, connects to WiFi, persists config, and notifies callback.
  - POST "/test" tests WiFi connection and probes MQTT broker connectivity.
  - POST "/reset" clears NVS and resets in-memory config.
  - GET "/status" returns portal status JSON.
  - Not found redirects to AP IP root.
- Form handling:
  - Reads fields, trims whitespace, parses port with default fallback.
  - Builds AppConfig candidate and validates.
  - Connects to WiFi with timeout, then saves and updates UI.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Portal as "Config Portal"
participant WiFi as "WiFi Stack"
participant Store as "ConfigStore"
Browser->>Portal : POST "/save"
Portal->>Portal : readFormFields()
Portal->>Portal : candidateFromForm()
Portal->>Portal : candidate.isValid()
alt Valid
Portal->>WiFi : begin(ssid, password)
WiFi-->>Portal : connected/disconnected
alt Connected
Portal->>Store : save(candidate)
Store-->>Portal : ok
Portal-->>Browser : Notice page
else Disconnected
Portal-->>Browser : Form with error
end
else Invalid
Portal-->>Browser : Form with validation error
end
```

**Diagram sources**
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:470-511](file://src/config_portal.cpp#L470-L511)
- [config_portal.cpp:381-444](file://src/config_portal.cpp#L381-L444)

**Section sources**
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)

### Device Identification and Topics
- Device ID:
  - Defined as a string constant used to build unique client IDs and topics.
- Topic construction:
  - Telemetry, status, and command topics are derived from a base topic plus device identifier segments.
  - The topic base is configured via AppConfig.topicBase and validated to avoid wildcards and unsafe characters.

```mermaid
flowchart TD
Base["topicBase = 'rsv/rfid'"] --> BuildTelemetry["Build telemetry topic:<br/>base/device/telemetry"]
Base --> BuildStatus["Build status topic:<br/>base/device/status"]
Base --> BuildCommand["Build command topic:<br/>base/device/command"]
```

[No sources needed since this diagram shows conceptual workflow, not actual code structure]

**Section sources**
- [main.cpp:407-412](file://src/main.cpp#L407-L412)
- [app_config.h:37-42](file://src/app_config.h#L37-L42)

## Dependency Analysis
- app_config.cpp depends on Arduino Preferences for NVS access.
- config_portal.cpp depends on WebServer, DNSServer, WiFi, and PubSubClient for portal and broker probing.
- main.cpp includes both headers and uses AppConfig globally.

```mermaid
graph LR
MAIN["main.cpp"] --> AC["app_config.h/.cpp"]
MAIN --> CP["config_portal.h/.cpp"]
AC --> PREF["Preferences (NVS)"]
CP --> WEB["WebServer/DNSServer/WiFi"]
CP --> PUB["PubSubClient"]
```

**Diagram sources**
- [app_config.cpp:1-4](file://src/app_config.cpp#L1-L4)
- [config_portal.cpp:1-7](file://src/config_portal.cpp#L1-L7)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)

**Section sources**
- [app_config.cpp:1-4](file://src/app_config.cpp#L1-L4)
- [config_portal.cpp:1-7](file://src/config_portal.cpp#L1-L7)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)

## Performance Considerations
- NVS writes are limited to necessary fields; legacy key removal happens only during save.
- WiFi connection attempts in the portal use a bounded timeout to prevent blocking indefinitely.
- Broker probe uses a socket timeout and disconnects promptly after CONACK to minimize resource usage.
- Topic and host validation avoids expensive parsing and rejects malformed inputs early.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Invalid configuration:
  - Ensure SSID is non-empty and within length limits.
  - Ensure host contains only allowed characters and is non-empty.
  - Ensure port is between 1 and 65535.
  - Ensure topic base has no leading/trailing slash and no wildcard/control characters.
- WiFi connection failure:
  - Verify SSID and password; the portal will report failure and retain AP mode.
- Broker probe failure:
  - Check host and port; verify credentials if required.
  - Use the portal’s “Cek” button to get detailed state messages.
- Resetting configuration:
  - Use the portal’s reset button to wipe NVS and restore defaults.
  - After reset, the device will boot into configuration mode.

**Section sources**
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)

## Conclusion
The configuration management system provides a secure, validated, and persistent way to manage WiFi and MQTT settings on the ESP32. It supports seamless migration from legacy HTTP configurations, offers a user-friendly portal for setup and diagnostics, and enforces strict validation to ensure reliable operation. By leveraging NVS and careful key management, the system maintains compatibility while preparing for future enhancements.

[No sources needed since this section summarizes without analyzing specific files]