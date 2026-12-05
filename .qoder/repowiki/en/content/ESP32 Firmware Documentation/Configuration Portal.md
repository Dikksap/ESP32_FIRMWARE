# Configuration Portal

<cite>
**Referenced Files in This Document**
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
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
This document explains the WiFi configuration portal system that allows a user to configure device WiFi credentials and MQTT broker settings through a captive web interface. It covers access point creation, web server setup, HTML form rendering, credential collection and validation, persistence via NVS, portal lifecycle management, and security considerations for the open AP network, IP assignment, and DNS resolution.

## Project Structure
The portal is implemented across three core files:
- config_portal.h and config_portal.cpp define the portal API, HTTP routes, DNS handling, and AP lifecycle.
- app_config.h and app_config.cpp define the configuration structure, validation rules, and NVS persistence.
- main.cpp integrates the portal with the application mode machine and button-triggered behavior.

```mermaid
graph TB
subgraph "Portal Layer"
CP_H["config_portal.h"]
CP_CPP["config_portal.cpp"]
end
subgraph "Configuration Layer"
AC_H["app_config.h"]
AC_CPP["app_config.cpp"]
end
subgraph "Application Layer"
MAIN["main.cpp"]
end
MAIN --> CP_H
MAIN --> AC_H
CP_CPP --> AC_H
CP_CPP --> AC_CPP
```

**Diagram sources**
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [main.cpp:1-800](file://src/main.cpp#L1-L800)

**Section sources**
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [main.cpp:1-800](file://src/main.cpp#L1-L800)

## Core Components
- Access Point and DNS: The portal creates an ESP32 softAP with a fixed IP and starts a DNS server that redirects all hostnames to the portal IP.
- Web Server: A lightweight HTTP server serves the configuration page, scan results, save/test/reset handlers, and status endpoint.
- Form Rendering and Validation: The HTML form collects SSID, password, MQTT host/port/user/password, and topic prefix. Input is escaped and validated before saving.
- Persistence: Validated configuration is saved to NVS using a dedicated namespace and keys.
- Lifecycle: The portal can be started when no WiFi is configured or manually triggered by a long button press. After successful save, it triggers a callback to transition out of configuration mode.

Key responsibilities are split between:
- config_portal.cpp: HTTP routing, DNS, AP control, form state, save/test/reset logic, and lifecycle helpers.
- app_config.cpp: AppConfig validation, NVS load/save/clear, and legacy migration.
- main.cpp: System mode machine, button detection, and integration points to start/stop the portal.

**Section sources**
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [main.cpp:1-800](file://src/main.cpp#L1-L800)

## Architecture Overview
The portal runs in AP+STA mode. The AP provides local web access; STA attempts connection to the configured WiFi. A DNS server ensures any domain resolves to the AP IP so browsers trigger the captive portal experience.

```mermaid
sequenceDiagram
participant Browser as "Browser on Client"
participant DNS as "DNSServer"
participant Web as "WebServer (port 80)"
participant Portal as "config_portal.cpp"
participant Config as "ConfigStore (NVS)"
participant WiFi as "WiFi (AP+STA)"
Browser->>DNS : Resolve any hostname
DNS-->>Browser : Redirect to http : //192.168.4.1/
Browser->>Web : GET /
Web->>Portal : handleRoot()
Portal-->>Browser : HTML form
Browser->>Web : POST /save {ssid,password,host,port,user,mqttpass,topic}
Web->>Portal : handleSave()
Portal->>WiFi : connectCandidate(candidate)
WiFi-->>Portal : connected or error
alt Connected
Portal->>Config : save(candidate)
Config-->>Portal : success
Portal-->>Browser : Notice page + set save-completed flag
else Error
Portal-->>Browser : Form with error message
end
Note over Portal,Browser : loopConfigPortal() detects save-completed and calls onSaved()
```

**Diagram sources**
- [config_portal.cpp:790-805](file://src/config_portal.cpp#L790-L805)
- [config_portal.cpp:813-857](file://src/config_portal.cpp#L813-L857)
- [config_portal.cpp:863-904](file://src/config_portal.cpp#L863-L904)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [app_config.cpp:162-200](file://src/app_config.cpp#L162-L200)

## Detailed Component Analysis

### Access Point Creation and DNS Resolution
- The portal sets WiFi mode to AP+STA, disables sleep, and configures a static AP IP at 192.168.4.1 with subnet mask 255.255.255.0.
- It starts a DNS server that maps all hostnames to the AP IP, enabling captive portal redirection.
- The AP SSID and password are defined constants.

```mermaid
flowchart TD
Start(["startConfigPortal"]) --> Mode["Set WiFi.mode(AP_STA)<br/>Disable sleep"]
Mode --> SoftAP["softAPConfig(192.168.4.1)<br/>softAP(SSID, Password)"]
SoftAP --> DNS["DNSServer.start(53, '*', AP_IP)"]
DNS --> Routes["registerRoutes()"]
Routes --> Begin["portalServer.begin()"]
Begin --> Active["portalActive = true"]
Active --> End(["Ready for clients"])
```

**Diagram sources**
- [config_portal.cpp:813-857](file://src/config_portal.cpp#L813-L857)
- [config_portal.h:12-15](file://src/config_portal.h#L12-L15)

**Section sources**
- [config_portal.cpp:813-857](file://src/config_portal.cpp#L813-L857)
- [config_portal.h:12-15](file://src/config_portal.h#L12-L15)

### Web Server Setup and Routes
- The HTTP server listens on port 80 and registers routes for root, scan, save, test, reset, and status endpoints.
- Unknown URLs return a redirect to the portal IP to support captive portal behavior.

```mermaid
graph LR
Root["GET /"] --> HandleRoot["handleRoot()"]
Scan["GET /scan"] --> HandleScan["handleScan()"]
Save["POST /save"] --> HandleSave["handleSave()"]
Test["POST /test"] --> HandleTest["handleTest()"]
Reset["POST /reset"] --> HandleReset["handleReset()"]
Status["GET /status"] --> HandleStatus["handleStatus()"]
NotFound["Any other URL"] --> HandleNotFound["handleNotFound() -> 302 to AP IP"]
```

**Diagram sources**
- [config_portal.cpp:790-805](file://src/config_portal.cpp#L790-L805)
- [config_portal.cpp:775-784](file://src/config_portal.cpp#L775-L784)

**Section sources**
- [config_portal.cpp:790-805](file://src/config_portal.cpp#L790-L805)
- [config_portal.cpp:775-784](file://src/config_portal.cpp#L775-L784)

### HTML Form Rendering and User Feedback
- The form includes fields for SSID, password, MQTT host, port, optional username/password, and topic prefix.
- Inputs are HTML-escaped before insertion into the page to prevent injection.
- Messages are rendered as styled blocks indicating success or error.
- JavaScript functions allow scanning nearby WiFi networks, testing broker connectivity, and resetting configuration.

Key behaviors:
- Scanning sends a request to /scan and populates a dropdown with detected SSIDs and RSSI values.
- Testing sends a POST to /test with current form data and displays result messages.
- Reset clears stored configuration and refreshes the form.

**Section sources**
- [config_portal.cpp:106-254](file://src/config_portal.cpp#L106-L254)
- [config_portal.cpp:331-375](file://src/config_portal.cpp#L331-L375)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)

### WiFi Credential Collection, Validation, and Persistence
- Form fields are read and trimmed, then mapped into an AppConfig candidate.
- Validation checks:
  - SSID length and presence.
  - Password length limit.
  - Host format and allowed characters.
  - Port range and non-zero value.
  - Topic base restrictions (no wildcards, leading/trailing slashes, control characters).
- If valid, the portal attempts to connect to the target WiFi with a timeout. On success, it saves the configuration to NVS and updates the in-memory AppConfig.

Persistence details:
- NVS namespace and keys store SSID, password, MQTT host/port/user/password, and topic base.
- Legacy HTTP URL key is removed after migration.
- Clearing removes all keys from the namespace.

```mermaid
flowchart TD
Read["readFormFields()"] --> Candidate["candidateFromForm()"]
Candidate --> Validate{"AppConfig.isValid()"}
Validate --> |No| ShowError["Return form with validation error"]
Validate --> |Yes| Connect{"connectCandidate()"}
Connect --> |Fail| ShowWifiError["Return form with WiFi error"]
Connect --> |Success| Save["ConfigStore::save(candidate)"]
Save --> Update["Update in-memory config<br/>resetFormFromConfig()"]
Update --> Notice["Send notice page<br/>set portalSaveCompleted"]
```

**Diagram sources**
- [config_portal.cpp:470-511](file://src/config_portal.cpp#L470-L511)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:162-200](file://src/app_config.cpp#L162-L200)

**Section sources**
- [config_portal.cpp:470-511](file://src/config_portal.cpp#L470-L511)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:162-200](file://src/app_config.cpp#L162-L200)

### Broker Connectivity Test
- The test handler constructs a temporary PubSubClient connection to the configured MQTT host and port.
- It reports success if CONNACK is received, otherwise returns a descriptive state message.
- The response includes the current STA IP and a JSON payload with ok, state, ip, and message fields.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Web as "WebServer"
participant Portal as "handleTest()"
participant WiFi as "WiFi STA"
participant MQTT as "PubSubClient"
Browser->>Web : POST /test {form fields}
Web->>Portal : handleTest()
Portal->>WiFi : connectCandidate(candidate)
WiFi-->>Portal : connected or error
alt Connected
Portal->>MQTT : connect(clientId[,user,password])
MQTT-->>Portal : state
Portal-->>Browser : JSON {ok,state,ip,message}
else Error
Portal-->>Browser : JSON {ok : false,message}
end
```

**Diagram sources**
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:517-591](file://src/config_portal.cpp#L517-L591)

**Section sources**
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:517-591](file://src/config_portal.cpp#L517-L591)

### Portal Lifecycle Management
- Starting the portal:
  - Sets AP+STA mode, configures static AP IP, starts DNS, registers routes, and begins the web server.
  - Marks the portal active and logs the AP IP for browser access.
- Loop processing:
  - Handles incoming client requests.
  - Periodically logs AP status and client count.
  - Detects save completion and invokes the registered callback after a short delay to ensure the success response is sent.
- Stopping the portal:
  - Stops the web server and DNS, disconnects the AP, and resets internal flags.

Automatic startup and manual triggering:
- The application defines two modes: CONFIG and SCAN.
- A long press on the BOOT button can force entry into CONFIG mode.
- When connected to WiFi, the application transitions out of CONFIG mode, which stops the portal.

```mermaid
stateDiagram-v2
[*] --> MODE_CONFIG
MODE_CONFIG --> MODE_SCAN : "WiFi connected & save completed"
MODE_SCAN --> MODE_CONFIG : "Button held >= 3 seconds"
MODE_CONFIG --> MODE_CONFIG : "loopConfigPortal() handles requests"
MODE_CONFIG --> MODE_CONFIG : "save completed -> onSaved()"
```

**Diagram sources**
- [main.cpp:25-30](file://src/main.cpp#L25-L30)
- [main.cpp:32-40](file://src/main.cpp#L32-L40)
- [config_portal.cpp:863-904](file://src/config_portal.cpp#L863-L904)
- [config_portal.cpp:910-926](file://src/config_portal.cpp#L910-L926)

**Section sources**
- [config_portal.cpp:813-857](file://src/config_portal.cpp#L813-L857)
- [config_portal.cpp:863-904](file://src/config_portal.cpp#L863-L904)
- [config_portal.cpp:910-926](file://src/config_portal.cpp#L910-L926)
- [main.cpp:25-40](file://src/main.cpp#L25-L40)

### Security Considerations
- Open AP Network:
  - The AP uses a default SSID and password. These should be changed for production deployments.
  - The AP exposes HTTP services without authentication; restrict physical access and consider disabling the portal once configured.
- IP Address Assignment:
  - The AP uses a fixed IP address (192.168.4.1) with a standard private subnet. Ensure this does not conflict with existing networks.
- DNS Resolution:
  - The DNS server redirects all hostnames to the AP IP, enabling captive portal behavior. This is convenient but means any domain will resolve locally while the portal is active.
- Input Sanitization:
  - Form inputs are HTML-escaped before rendering to prevent XSS.
  - Topic base validation disallows wildcards and control characters to avoid unsafe MQTT topics.
- Credentials Handling:
  - Passwords are stored in NVS. Avoid logging sensitive values. The code trims and validates inputs but does not encrypt stored credentials.

[No sources needed since this section provides general guidance]

## Dependency Analysis
The portal depends on Arduino WiFi, WebServer, DNSServer, and PubSubClient libraries. Configuration persistence relies on Preferences (NVS). The application layer controls the portal lifecycle and button input.

```mermaid
graph TB
CP_CPP["config_portal.cpp"] --> WiFiLib["WiFi"]
CP_CPP --> WebLib["WebServer"]
CP_CPP --> DNSLib["DNSServer"]
CP_CPP --> MQTTLib["PubSubClient"]
CP_CPP --> AC_H["app_config.h"]
CP_CPP --> AC_CPP["app_config.cpp"]
MAIN["main.cpp"] --> CP_H["config_portal.h"]
MAIN --> AC_H
```

**Diagram sources**
- [config_portal.cpp:1-7](file://src/config_portal.cpp#L1-L7)
- [config_portal.cpp:790-805](file://src/config_portal.cpp#L790-L805)
- [app_config.cpp:1-4](file://src/app_config.cpp#L1-L4)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)

**Section sources**
- [config_portal.cpp:1-7](file://src/config_portal.cpp#L1-L7)
- [config_portal.cpp:790-805](file://src/config_portal.cpp#L790-L805)
- [app_config.cpp:1-4](file://src/app_config.cpp#L1-L4)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)

## Performance Considerations
- WiFi Connection Timeout:
  - The connection attempt uses a fixed timeout to avoid blocking indefinitely. Adjust the timeout constant if networks are slow to respond.
- DNS and Web Server Load:
  - The DNS server and web server run continuously while the portal is active. Limit concurrent clients and avoid heavy operations in request handlers.
- Form Rendering:
  - HTML strings are built incrementally; keep payloads small to reduce memory usage on constrained devices.
- Logging:
  - Periodic status logs help diagnose issues but may impact performance if enabled excessively. Use them during setup and troubleshooting.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Cannot reach the portal:
  - Confirm the device is connected to the AP SSID and the AP IP is reachable. Check the serial log for AP activation and IP address.
- Invalid configuration:
  - Ensure SSID is present, password length is within limits, MQTT host contains only allowed characters, port is within 1–65535, and topic base has no wildcards or leading/trailing slashes.
- WiFi connection failure:
  - Verify SSID and password. The portal attempts connection with a timeout and returns an error message if it fails.
- Broker test failure:
  - Confirm the MQTT host and port are correct and reachable from the device’s STA interface. The test handler returns detailed state information.
- Persistent configuration problems:
  - Use the reset endpoint to clear stored configuration. Then re-enter settings via the portal.

**Section sources**
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [config_portal.cpp:670-718](file://src/config_portal.cpp#L670-L718)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:257-267](file://src/app_config.cpp#L257-L267)

## Conclusion
The configuration portal provides a robust, self-contained way to set up WiFi and MQTT parameters on the device. It combines AP/DNS-based captive portal behavior, secure input handling, strict validation, and persistent storage. The lifecycle management supports automatic startup when no configuration exists and graceful shutdown upon successful connection. For production use, update default AP credentials, restrict access to the open network, and monitor DNS and web server activity to maintain security and performance.

[No sources needed since this section summarizes without analyzing specific files]