# Configuration System

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
- [platformio.ini](file://platformio.ini)
</cite>

## Update Summary
**Changes Made**
- Updated configuration structure to support MQTT broker settings (host, port, username, password, topic base)
- Added comprehensive migration system for converting legacy HTTP URL configurations to MQTT settings
- Enhanced validation methods for MQTT-specific parameters including host, port, username, and topic validation
- Updated web portal form fields and validation for MQTT broker configuration
- Integrated PubSubClient library dependency for MQTT communication
- Improved error handling and status reporting for MQTT connection testing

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
This document explains the comprehensive configuration system for an ESP32-based RFID monitoring device with enhanced MQTT broker support. The system includes persistent configuration storage using NVS (Non-Volatile Storage), a sophisticated web-based configuration portal with captive portal functionality, WiFi scanning capabilities, real-time form validation, and robust MQTT communication protocol between the ESP32 firmware and MQTT broker. The current implementation provides runtime configuration through a web interface with all settings persisted across device reboots using ESP32's Preferences API, now supporting both WiFi credentials and MQTT broker configuration.

## Project Structure
The repository contains a complete ESP32 firmware implementation with modular configuration management that has been enhanced with MQTT broker support:

```mermaid
graph TB
A["main.cpp"] --> B["AppConfig<br/>MQTT Configuration Structure"]
A --> C["ConfigPortal<br/>Web Interface"]
A --> D["WiFi Connection<br/>connectWiFi()"]
A --> E["RFID Processing<br/>parseRFIDBuffer(), processFrame()"]
A --> F["MQTT Communication<br/>mqttConnect(), publishTelemetry()"]
B --> G["NVS Storage<br/>Preferences API"]
C --> H["HTTP Routes<br/>/save, /test, /reset, /status, /scan"]
F --> I["PubSubClient<br/>MQTT Client Library"]
J["platformio.ini"] --> K["PubSubClient@^2.8<br/>MQTT Dependency"]
L["Legacy Migration"] --> M["HTTP URL → MQTT Broker<br/>Automatic Conversion"]
```

**Diagram sources**
- [main.cpp:1-200](file://src/main.cpp#L1-L200)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [config_portal.h:22-33](file://src/config_portal.h#L22-L33)
- [platformio.ini:7-10](file://platformio.ini#L7-L10)

**Section sources**
- [main.cpp:1-200](file://src/main.cpp#L1-L200)

## Core Components

### Enhanced Configuration Structure (AppConfig)
The `AppConfig` structure has been significantly enhanced to support MQTT broker configuration while maintaining backward compatibility:

- **SSID**: WiFi network name (max 32 characters)
- **WiFi Password**: Network password (max 64 characters)
- **MQTT Host**: Broker hostname or IP address (max 64 characters)
- **MQTT Port**: Broker port number (default 1883, range 1-65535)
- **MQTT Username**: Optional authentication username (max 64 characters)
- **MQTT Password**: Optional authentication password (max 64 characters)
- **Topic Base**: Base topic prefix (default "rsv/rfid", max 64 characters)

### NVS Storage Implementation with Migration Support
Persistent configuration storage using ESP32's Non-Volatile Storage via Preferences API with automatic migration from legacy HTTP URL configurations:

- **Namespace**: "rfidcfg" for isolated configuration data
- **Keys**: ssid, pass, mqttHost, mqttPort, mqttUser, mqttPass, topic
- **Legacy Support**: Automatic conversion from old "url" key to new MQTT fields
- **Validation**: Enhanced validation ensures data integrity before saving
- **Persistence**: Survives device reboots and power cycles
- **Error Handling**: Comprehensive error reporting for storage failures

### Web Configuration Portal with MQTT Testing
Interactive web interface for runtime configuration with advanced MQTT broker testing features:

- **Access Point**: Creates hotspot "RSV-RFID-SETUP" at 192.168.4.1
- **Captive Portal**: Automatic redirection to configuration page
- **Route Handlers**: /save, /test, /reset, /status, /scan endpoints
- **Form Validation**: Real-time validation with user feedback for MQTT parameters
- **WiFi Scanner**: AJAX-powered network discovery
- **Broker Testing**: Live MQTT connectivity testing before saving
- **MQTT Form Fields**: Dedicated fields for host, port, username, password, and topic base

### MQTT Communication Protocol
Robust MQTT-based communication between ESP32 and broker using PubSubClient library:

- **ESP32 → Broker**: Telemetry data, heartbeat messages, status updates
- **Broker → ESP32**: Scan commands, mode control, sequence numbers
- **Authentication**: Optional username/password support
- **Last Will**: Automatic offline status notification on disconnection
- **Error Handling**: Comprehensive error codes and retry logic

**Section sources**
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [config_portal.cpp:152-254](file://src/config_portal.cpp#L152-L254)

## Architecture Overview

The configuration system operates in two primary modes with seamless transitions and enhanced MQTT broker support:

```mermaid
sequenceDiagram
participant User as "User Browser"
participant AP as "ESP32 Access Point"
participant Portal as "Web Portal"
participant NVS as "NVS Storage"
participant Broker as "MQTT Broker"
Note over User,Broker : Initial Setup Phase
User->>AP : Connect to RSV-RFID-SETUP
AP->>Portal : Serve configuration page
User->>Portal : Submit WiFi credentials & MQTT broker settings
Portal->>Portal : Validate MQTT configuration
Portal->>NVS : Save to NVS storage
Portal->>AP : Disconnect from AP
User->>Broker : Device connects and publishes heartbeat
Note over User,Broker : Normal Operation
Broker->>Portal : Send scan commands via MQTT
Portal->>Broker : Acknowledge with sequence number
Broker->>Portal : RFID telemetry data via MQTT
Portal->>NVS : Update status counters
```

**Diagram sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)

### Mode Transition Flow with MQTT Migration

```mermaid
flowchart TD
Start(["Device Boot"]) --> LoadConfig{"Load from NVS?"}
LoadConfig --> |Yes| CheckMigration{"Legacy URL Found?"}
LoadConfig --> |No| EnterConfig["Enter CONFIG Mode"]
CheckMigration --> |Yes| Migrate["Migrate to MQTT Settings"]
CheckMigration --> |No| Validate{"Valid Config?"}
Migrate --> SetDefaults["Set Default MQTT Port & Topic"]
SetDefaults --> Validate
Validate --> |Yes| ConnectWiFi["Connect to WiFi"]
Validate --> |No| EnterConfig
ConnectWiFi --> |Success| ConnectMQTT["Connect to MQTT Broker"]
ConnectWiFi --> |Failed| EnterConfig
ConnectMQTT --> |Success| EnterScan["Enter SCAN Mode"]
ConnectMQTT --> |Failed| EnterConfig
EnterScan --> Running["Normal Operation"]
EnterConfig --> Portal["Web Portal Active"]
Portal --> SaveConfig{"Save Successful?"}
SaveConfig --> |Yes| ConnectWiFi
SaveConfig --> |No| Portal
```

**Diagram sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [app_config.cpp:230-255](file://src/app_config.cpp#L230-L255)

## Detailed Component Analysis

### Enhanced Configuration Constants and Structure
The AppConfig structure provides type-safe configuration management with built-in validation for both WiFi and MQTT settings:

```cpp
struct AppConfig {
  String ssid;           // WiFi network name
  String wifiPassword;   // WiFi password  
  String mqttHost;       // MQTT broker hostname/IP
  uint16_t mqttPort = 1883; // MQTT broker port
  String mqttUser;       // Optional username
  String mqttPassword;   // Optional password
  String topicBase = "rsv/rfid"; // Base topic prefix
  
  bool isValid() const;  // Enhanced validation method
};
```

Key features:
- **Length Constraints**: SSID ≤ 32 chars, Password ≤ 64 chars, Host ≤ 64 chars, Topic ≤ 64 chars
- **URL Validation**: Replaced HTTP URL validation with MQTT host validation
- **Type Safety**: String-based for flexibility with proper bounds checking
- **Default Values**: MQTT port defaults to 1883, topic base defaults to "rsv/rfid"

**Section sources**
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)

### NVS Storage Implementation with Legacy Migration
The NVS layer provides reliable persistent storage using ESP32's Preferences API with automatic migration from legacy HTTP URL configurations:

```cpp
namespace ConfigStore {
  bool load(AppConfig& config);    // Read from NVS with migration
  bool save(const AppConfig& config); // Write to NVS
  void clear();                    // Clear all config
}
```

Storage characteristics:
- **Namespace Isolation**: Dedicated "rfidcfg" namespace prevents conflicts
- **Atomic Operations**: All-or-nothing save operations ensure consistency
- **Legacy Migration**: Automatic conversion from old "url" key to new MQTT fields
- **Error Handling**: Comprehensive error reporting for storage failures
- **Memory Management**: Efficient string storage with proper cleanup

#### Legacy Migration System
The migration system automatically converts existing HTTP URL configurations to MQTT settings:

```cpp
bool hostFromLegacyUrl(const String& url, String& host) {
  // Extracts hostname from http://host:port/api/path format
  // Sets default MQTT port (1883) and topic base ("rsv/rfid")
}
```

Migration process:
1. **Detection**: Checks for legacy "url" key during NVS load
2. **Extraction**: Parses hostname from HTTP URL format
3. **Conversion**: Sets MQTT host, default port, and topic base
4. **Persistence**: Automatically saves migrated configuration
5. **Logging**: Provides detailed migration status information

**Section sources**
- [app_config.cpp:89-124](file://src/app_config.cpp#L89-L124)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)

### Enhanced Web Configuration Portal
The web portal provides a user-friendly interface for configuration management with advanced MQTT broker testing features:

#### Route Handlers
- **GET /**: Main configuration form with pre-filled MQTT values
- **POST /save**: Validates and saves configuration to NVS
- **POST /test**: Tests WiFi connection and MQTT broker reachability
- **POST /reset**: Clears all stored configuration
- **GET /status**: Returns portal and connection status
- **GET /scan**: Scans available WiFi networks

#### Enhanced Form Features
- **Real-time Validation**: Client-side validation with visual feedback for MQTT parameters
- **WiFi Scanner**: AJAX-powered network discovery
- **Broker Testing**: Live MQTT connectivity testing using PubSubClient
- **Responsive Design**: Mobile-friendly interface
- **HTML Escaping**: Security measures against XSS attacks
- **MQTT Field Validation**: Host, port, username, password, and topic base validation

#### MQTT Broker Testing
The portal includes comprehensive MQTT broker testing functionality:

```cpp
bool probeBroker(const AppConfig& candidate, int& state, String& message) {
  // Attempts temporary MQTT connection to validate settings
  // Returns detailed error messages for troubleshooting
}
```

Testing capabilities:
- **Connection Validation**: Verifies broker accessibility
- **Authentication Testing**: Tests username/password if provided
- **Error Reporting**: Detailed state codes and human-readable messages
- **Timeout Handling**: Configurable timeout for connection attempts

**Section sources**
- [config_portal.cpp:517-591](file://src/config_portal.cpp#L517-L591)
- [config_portal.cpp:597-718](file://src/config_portal.cpp#L597-L718)

### MQTT Communication Integration
The system integrates PubSubClient library (^2.8) for efficient MQTT communication:

#### MQTT Connection Management
```cpp
void mqttSetup() {
  mqtt.setServer(config.mqttHost.c_str(), config.mqttPort);
  mqtt.setBufferSize(MQTT_BUFFER_SIZE);
  mqtt.setKeepAlive(MQTT_KEEP_ALIVE_SEC);
  mqtt.setSocketTimeout(MQTT_SOCKET_TIMEOUT_SEC);
  mqtt.setCallback(onMqttMessage);
}

bool mqttConnect() {
  // Handles optional authentication
  // Implements Last Will messaging
  // Manages subscription to command topics
}
```

Features:
- **Optional Authentication**: Supports username/password when configured
- **Last Will Messaging**: Automatic offline status notification
- **Reconnection Logic**: Automatic retry with configurable intervals
- **Command Subscription**: Subscribes to control topics for remote management
- **Status Publishing**: Publishes online/offline status messages

#### Message Format
The system uses JSON-based messaging for both telemetry and control:

**ESP32 → Broker Messages**:
```json
{
  "device": "ESP32-DEVKIT-V1",
  "status": "online",
  "counter": 42,
  "rfid": "E200000000000000",
  "event": "tag",
  "scan": "multi",
  "cmdSeq": 123
}
```

**Broker → ESP32 Commands**:
```json
{
  "mode": "multi",
  "single": false,
  "seq": 124
}
```

**Section sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)

### WiFi Connection Management
Robust WiFi connection handling with automatic reconnection remains unchanged but now supports MQTT broker connectivity:

```cpp
bool connectCandidate(const AppConfig& candidate, String& errorMessage) {
  // WiFi connection logic with timeout handling
  // Maintains AP mode during configuration
}
```

Features:
- **Connection Caching**: Avoids reconnection if already connected
- **Timeout Protection**: Prevents indefinite blocking
- **Status Monitoring**: Periodic connection health checks
- **Recovery Logic**: Automatic reconnection on disconnection

**Section sources**
- [config_portal.cpp:381-444](file://src/config_portal.cpp#L381-L444)

## Dependency Analysis

### PlatformIO Dependencies
The project uses PlatformIO for build management with specific library dependencies including MQTT support:

```ini
lib_deps =
    marcoschwartz/LiquidCrystal_I2C@^1.1.4
    bblanchon/ArduinoJson@^7.0.4
    knolleary/PubSubClient@^2.8
```

#### Core Dependencies
- **PubSubClient (^2.8)**: MQTT client library for broker communication
- **ArduinoJson (^7.0.4)**: JSON parsing and serialization for ESP32-broker communication
- **LiquidCrystal_I2C (^1.1.4)**: LCD display driver for status information
- **ESP32 Core Libraries**: WiFi, HTTPClient, WebServer, Preferences APIs

#### Library Integration
- **MQTT Communication**: PubSubClient handles broker connections, authentication, and message routing
- **JSON Serialization**: Used for both outgoing telemetry messages and incoming command parsing
- **Memory Optimization**: ArduinoJson v7 provides improved memory efficiency
- **Type Safety**: Compile-time type checking for JSON fields

```mermaid
graph LR
Main["main.cpp"] --> WiFiLib["WiFi Library"]
Main --> MQTT["PubSubClient"]
Main --> LCD["LiquidCrystal_I2C"]
Main --> SerialHW["HardwareSerial (UART2)"]
Main --> JsonLib["ArduinoJson"]
Main --> PrefLib["Preferences (NVS)"]
ConfigPortal["config_portal.cpp"] --> WebServer["WebServer"]
ConfigPortal --> DNS["DNSServer"]
ConfigPortal --> MQTT
ConfigPortal --> JsonLib
```

**Diagram sources**
- [main.cpp:1-11](file://src/main.cpp#L1-L11)
- [config_portal.cpp:1-6](file://src/config_portal.cpp#L1-L6)
- [platformio.ini:7-10](file://platformio.ini#L7-L10)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [main.cpp:1-11](file://src/main.cpp#L1-L11)

## Performance Considerations

### Memory Management
- **String Optimization**: Use `reserve()` for string building to minimize allocations
- **JSON Buffer Sizing**: Pre-allocate JSON buffers based on expected payload size
- **NVS Usage**: Minimize write operations by batching configuration changes
- **WiFi Scanning**: Limit scan frequency to reduce power consumption
- **MQTT Buffer Management**: Configure appropriate buffer sizes for telemetry data

### Network Efficiency
- **Connection Reuse**: Maintain persistent MQTT connections where possible
- **Payload Minimization**: Only send essential data in JSON payloads
- **Polling Intervals**: Optimize polling intervals based on operational requirements
- **Error Recovery**: Implement exponential backoff for failed requests
- **MQTT Keep-Alive**: Configure appropriate keep-alive intervals for connection stability

### CPU Optimization
- **Non-blocking Operations**: Use millis() instead of delay() for time-sensitive operations
- **Interrupt Handling**: Proper interrupt service routines for RFID data processing
- **LCD Updates**: Throttle LCD refresh rates to prevent excessive updates
- **Button Debouncing**: Hardware debouncing for setup button input
- **MQTT Loop Management**: Efficient MQTT loop integration with main application loop

## Troubleshooting Guide

### Configuration Issues

#### Cannot Connect to WiFi
**Symptoms**: Device stays in CONFIG mode indefinitely
**Causes**:
- Incorrect SSID or password
- WiFi network not broadcasting
- Signal strength too weak
- Router security settings incompatible

**Resolution**:
1. Verify SSID spelling and case sensitivity
2. Check WiFi signal strength (RSSI)
3. Ensure router allows WPA2/WPA3 connections
4. Test credentials manually on another device

#### MQTT Broker Connection Failures
**Symptoms**: Device cannot connect to MQTT broker
**Causes**:
- Invalid broker hostname or IP address
- Wrong port number (default 1883)
- Incorrect username/password
- Firewall blocking MQTT traffic
- Broker server down or unreachable

**Resolution**:
1. Validate broker address format (hostname or IP)
2. Verify port number is within valid range (1-65535)
3. Test broker connectivity using the portal's test function
4. Check firewall rules and port availability
5. Verify broker authentication credentials

### NVS Storage Problems

#### Configuration Not Persisting
**Symptoms**: Settings lost after reboot
**Causes**:
- NVS partition corruption
- Insufficient flash space
- Invalid configuration data

**Resolution**:
1. Clear NVS using reset function
2. Verify sufficient flash space
3. Validate configuration constraints
4. Check serial logs for NVS errors

#### Legacy Migration Issues
**Symptoms**: Old HTTP URL configurations not migrating properly
**Causes**:
- Malformed legacy URL format
- Unsupported URL patterns
- NVS storage corruption

**Resolution**:
1. Clear NVS storage completely
2. Re-enter configuration through web portal
3. Verify migration logs in serial output
4. Check for proper URL format in legacy configurations

### Web Portal Access Issues
**Symptoms**: Cannot access configuration page
**Causes**:
- Wrong IP address
- Browser caching issues
- DNS resolution problems
- Captive portal interference

**Resolution**:
1. Connect directly to AP IP: 192.168.4.1
2. Clear browser cache and cookies
3. Try different browser or incognito mode
4. Disable captive portal detection temporarily

### MQTT Communication Errors

#### Connection State Issues
**Symptoms**: MQTT connection fails with various error states
**Causes**:
- Broker unavailable (state 3)
- Authentication failure (state 4)
- Protocol errors (state 1)
- Timeout issues (state -4)

**Resolution**:
1. Check broker server status and accessibility
2. Verify username/password credentials
3. Confirm port configuration matches broker settings
4. Check network connectivity and firewall rules
5. Review detailed error messages from portal test function

#### Command Execution Issues
**Symptoms**: Commands not executed or wrong behavior
**Causes**:
- Sequence number mismatch
- Invalid command format
- Timing issues
- State synchronization problems

**Resolution**:
1. Verify sequence number incrementation
2. Validate command JSON structure
3. Check timing intervals
4. Implement state machine debugging

### Hardware Issues

#### RFID Reader Problems
**Symptoms**: No RFID data received
**Causes**:
- UART connection issues
- Power supply problems
- Antenna positioning
- Reader initialization failure

**Resolution**:
1. Check UART wiring and baud rate
2. Verify adequate power supply
3. Reposition antenna for optimal reception
4. Monitor serial output for reader errors

#### LCD Display Issues
**Symptoms**: Blank or garbled display
**Causes**:
- I2C address mismatch
- Wiring problems
- Power issues
- Library version conflicts

**Resolution**:
1. Verify I2C address (0x27)
2. Check SDA/SCL wiring
3. Ensure stable 5V power
4. Update LiquidCrystal_I2C library

**Section sources**
- [main.cpp:1159-1249](file://src/main.cpp#L1159-L1249)
- [app_config.cpp:89-124](file://src/app_config.cpp#L89-L124)
- [config_portal.cpp:517-591](file://src/config_portal.cpp#L517-L591)

## Conclusion

The configuration system provides a comprehensive solution for ESP32-based RFID monitoring devices with persistent storage, web-based configuration, and robust MQTT communication. The integration of PubSubClient library (^2.8) enables reliable MQTT broker communication with optional authentication and Last Will messaging capabilities.

Key achievements:
- **Enhanced Persistent Configuration**: NVS storage ensures settings survive reboots with automatic migration from legacy HTTP URL configurations
- **User-Friendly Interface**: Web portal simplifies configuration management with live MQTT broker testing
- **Robust Communication**: MQTT protocol with error handling, authentication, and reconnection logic
- **Modular Architecture**: Clean separation of concerns across components
- **Advanced Features**: WiFi scanning, broker connectivity testing, captive portal functionality, and automatic configuration migration

Future enhancements could include:
- OTA firmware updates through the web portal
- Multi-device management capabilities
- Advanced analytics and reporting features
- Enhanced security with certificate-based authentication
- MQTT TLS/SSL support for secure communications

The system demonstrates best practices for embedded IoT applications with attention to memory efficiency, error handling, user experience, and seamless migration from legacy configurations.