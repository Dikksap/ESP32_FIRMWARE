# Configuration System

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

## Update Summary
**Changes Made**
- Updated dependency analysis to reflect ArduinoJson library integration (^7.0.4)
- Added detailed documentation for complete NVS storage implementation with Preferences API
- Enhanced web portal functionality documentation with captive portal, WiFi scanning, form validation, and server connectivity testing
- Updated architecture diagrams to show JSON communication protocol and mode transitions
- Added comprehensive troubleshooting guide for configuration issues
- Documented route handlers for save, test, reset, and status operations with proper validation and error handling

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
This document explains the comprehensive configuration system for an ESP32-based RFID monitoring device. The system includes persistent configuration storage using NVS (Non-Volatile Storage), a sophisticated web-based configuration portal with captive portal functionality, WiFi scanning capabilities, real-time form validation, and robust JSON communication protocol between the ESP32 firmware and Node.js server. The current implementation provides runtime configuration through a web interface with all settings persisted across device reboots using ESP32's Preferences API.

## Project Structure
The repository contains a complete ESP32 firmware implementation with modular configuration management:

```mermaid
graph TB
A["main.cpp"] --> B["AppConfig<br/>Configuration Structure"]
A --> C["ConfigPortal<br/>Web Interface"]
A --> D["WiFi Connection<br/>connectWiFi()"]
A --> E["RFID Processing<br/>parseRFIDBuffer(), processFrame()"]
A --> F["Server Communication<br/>sendRFIDToServer(), sendHeartbeat()"]
B --> G["NVS Storage<br/>Preferences API"]
C --> H["HTTP Routes<br/>/save, /test, /reset, /status, /scan"]
F --> I["ArduinoJson<br/>JSON Parsing/Serialization"]
J["platformio.ini"] --> K["ArduinoJson@^7.0.4<br/>Library Dependency"]
L["server.js"] --> M["Node.js Server<br/>API Endpoints"]
```

**Diagram sources**
- [main.cpp:1-1707](file://src/main.cpp#L1-L1707)
- [app_config.h:1-41](file://src/app_config.h#L1-L41)
- [config_portal.h:1-34](file://src/config_portal.h#L1-L34)
- [platformio.ini:1-14](file://platformio.ini#L1-L14)
- [server.js:1-866](file://server.js#L1-L866)

**Section sources**
- [main.cpp:1-1707](file://src/main.cpp#L1-L1707)

## Core Components

### Configuration Structure (AppConfig)
The `AppConfig` structure serves as the central configuration container holding WiFi credentials and server URL:

- **SSID**: WiFi network name (max 32 characters)
- **WiFi Password**: Network password (max 64 characters)  
- **Server URL**: Backend API endpoint (max 128 characters, must start with http:// or https://)

### NVS Storage Implementation
Persistent configuration storage using ESP32's Non-Volatile Storage via Preferences API:

- **Namespace**: "rfidcfg" for isolated configuration data
- **Keys**: ssid, pass, url for individual configuration parameters
- **Validation**: Built-in validation ensures data integrity before saving
- **Persistence**: Survives device reboots and power cycles
- **Error Handling**: Comprehensive error reporting for storage failures

### Web Configuration Portal
Interactive web interface for runtime configuration with advanced features:

- **Access Point**: Creates hotspot "RSV-RFID-SETUP" at 192.168.4.1
- **Captive Portal**: Automatic redirection to configuration page
- **Route Handlers**: /save, /test, /reset, /status, /scan endpoints
- **Form Validation**: Real-time validation with user feedback
- **WiFi Scanner**: AJAX-powered network discovery
- **Server Testing**: Live connectivity testing before saving

### JSON Communication Protocol
Robust JSON-based communication between ESP32 and server:

- **ESP32 → Server**: Heartbeats, RFID data, status updates
- **Server → ESP32**: Scan commands, mode control, sequence numbers
- **Error Handling**: Comprehensive error codes and retry logic

**Section sources**
- [app_config.h:18-26](file://src/app_config.h#L18-L26)
- [app_config.cpp:34-55](file://src/app_config.cpp#L34-L55)
- [config_portal.h:12-33](file://src/config_portal.h#L12-L33)

## Architecture Overview

The configuration system operates in two primary modes with seamless transitions:

```mermaid
sequenceDiagram
participant User as "User Browser"
participant AP as "ESP32 Access Point"
participant Portal as "Web Portal"
participant NVS as "NVS Storage"
participant Server as "Backend Server"
Note over User,Server : Initial Setup Phase
User->>AP : Connect to RSV-RFID-SETUP
AP->>Portal : Serve configuration page
User->>Portal : Submit WiFi credentials & server URL
Portal->>Portal : Validate configuration
Portal->>NVS : Save to NVS storage
Portal->>AP : Disconnect from AP
User->>Server : Device connects and sends heartbeat
Note over User,Server : Normal Operation
Server->>Portal : Send scan commands via HTTP GET
Portal->>Server : Acknowledge with sequence number
Server->>Portal : RFID data via HTTP POST
Portal->>NVS : Update status counters
```

**Diagram sources**
- [main.cpp:1554-1613](file://src/main.cpp#L1554-L1613)
- [config_portal.cpp:698-742](file://src/config_portal.cpp#L698-L742)
- [app_config.cpp:59-75](file://src/app_config.cpp#L59-L75)

### Mode Transition Flow

```mermaid
flowchart TD
Start(["Device Boot"]) --> LoadConfig{"Load from NVS?"}
LoadConfig --> |Yes| Validate{"Valid Config?"}
LoadConfig --> |No| EnterConfig["Enter CONFIG Mode"]
Validate --> |Yes| ConnectWiFi["Connect to WiFi"]
Validate --> |No| EnterConfig
ConnectWiFi --> |Success| EnterScan["Enter SCAN Mode"]
ConnectWiFi --> |Failed| EnterConfig
EnterScan --> Running["Normal Operation"]
EnterConfig --> Portal["Web Portal Active"]
Portal --> SaveConfig{"Save Successful?"}
SaveConfig --> |Yes| ConnectWiFi
SaveConfig --> |No| Portal
```

**Diagram sources**
- [main.cpp:1554-1613](file://src/main.cpp#L1554-L1613)
- [main.cpp:1363-1414](file://src/main.cpp#L1363-L1414)

## Detailed Component Analysis

### Configuration Constants and Structure
The AppConfig structure provides type-safe configuration management with built-in validation:

```cpp
struct AppConfig {
  String ssid;           // WiFi network name
  String wifiPassword;   // WiFi password  
  String serverUrl;      // Backend API endpoint
  
  bool isValid() const;  // Validation method
};
```

Key features:
- **Length Constraints**: SSID ≤ 32 chars, Password ≤ 64 chars, URL ≤ 128 chars
- **URL Validation**: Must start with http:// or https://
- **Type Safety**: String-based for flexibility with proper bounds checking

**Section sources**
- [app_config.h:18-26](file://src/app_config.h#L18-L26)
- [app_config.cpp:34-55](file://src/app_config.cpp#L34-L55)

### NVS Storage Implementation
The NVS layer provides reliable persistent storage using ESP32's Preferences API:

```cpp
namespace ConfigStore {
  bool load(AppConfig& config);    // Read from NVS
  bool save(const AppConfig& config); // Write to NVS
  void clear();                    // Clear all config
}
```

Storage characteristics:
- **Namespace Isolation**: Dedicated "rfidcfg" namespace prevents conflicts
- **Atomic Operations**: All-or-nothing save operations ensure consistency
- **Error Handling**: Comprehensive error reporting for storage failures
- **Memory Management**: Efficient string storage with proper cleanup

**Section sources**
- [app_config.cpp:57-122](file://src/app_config.cpp#L57-L122)

### Web Configuration Portal
The web portal provides a user-friendly interface for configuration management with advanced features:

#### Route Handlers
- **GET /**: Main configuration form with pre-filled values
- **POST /save**: Validates and saves configuration to NVS
- **POST /test**: Tests WiFi connection and server reachability
- **POST /reset**: Clears all stored configuration
- **GET /status**: Returns portal and connection status
- **GET /scan**: Scans available WiFi networks

#### Form Features
- **Real-time Validation**: Client-side validation with visual feedback
- **WiFi Scanner**: AJAX-powered network discovery
- **Server Testing**: Live connectivity testing before saving
- **Responsive Design**: Mobile-friendly interface
- **HTML Escaping**: Security measures against XSS attacks

#### Captive Portal Functionality
- **DNS Interception**: Redirects all domains to configuration page
- **Automatic Redirection**: Seamless user experience
- **Status Monitoring**: Periodic logging of connection status

**Section sources**
- [config_portal.cpp:275-689](file://src/config_portal.cpp#L275-L689)

### JSON Communication Protocol
The system uses ArduinoJson library (^7.0.4) for efficient JSON parsing and serialization:

#### ESP32 → Server Messages
```json
{
  "device": "ESP32-DEVKIT-V1",
  "status": "online",
  "counter": 42,
  "rfid": "E200000000000000",
  "rssi": "FF",
  "pc": "0000",
  "raw": "BB0022...",
  "event": "tag",
  "scan": "multi",
  "cmdSeq": 123
}
```

#### Server → ESP32 Commands
```json
{
  "mode": "multi",
  "single": false,
  "seq": 124
}
```

#### Error Handling
- **Deserialization Errors**: Graceful handling of malformed JSON
- **Network Timeouts**: Configurable timeout values for reliability
- **Retry Logic**: Automatic reconnection attempts
- **Status Codes**: HTTP status codes indicate success/failure

**Section sources**
- [main.cpp:337-439](file://src/main.cpp#L337-L439)
- [main.cpp:509-587](file://src/main.cpp#L509-L587)

### WiFi Connection Management
Robust WiFi connection handling with automatic reconnection:

```cpp
bool connectWiFi(const AppConfig& cfg) {
  // Check existing connection
  // Set STA mode
  // Begin connection with credentials
  // Timeout handling (20 seconds)
  // Status logging and IP assignment
}
```

Features:
- **Connection Caching**: Avoids reconnection if already connected
- **Timeout Protection**: Prevents indefinite blocking
- **Status Monitoring**: Periodic connection health checks
- **Recovery Logic**: Automatic reconnection on disconnection

**Section sources**
- [main.cpp:1273-1332](file://src/main.cpp#L1273-L1332)
- [main.cpp:1337-1357](file://src/main.cpp#L1337-L1357)

## Dependency Analysis

### PlatformIO Dependencies
The project uses PlatformIO for build management with specific library dependencies:

```ini
lib_deps =
    marcoschwartz/LiquidCrystal_I2C@^1.1.4
    bblanchon/ArduinoJson@^7.0.4
```

#### Core Dependencies
- **ArduinoJson (^7.0.4)**: JSON parsing and serialization for ESP32-server communication
- **LiquidCrystal_I2C (^1.1.4)**: LCD display driver for status information
- **ESP32 Core Libraries**: WiFi, HTTPClient, WebServer, Preferences APIs

#### Library Integration
- **JSON Serialization**: Used for both outgoing messages and incoming command parsing
- **Memory Optimization**: ArduinoJson v7 provides improved memory efficiency
- **Type Safety**: Compile-time type checking for JSON fields

```mermaid
graph LR
Main["main.cpp"] --> WiFiLib["WiFi Library"]
Main --> HTTP["HTTPClient"]
Main --> LCD["LiquidCrystal_I2C"]
Main --> SerialHW["HardwareSerial (UART2)"]
Main --> JsonLib["ArduinoJson"]
Main --> PrefLib["Preferences (NVS)"]
ConfigPortal["config_portal.cpp"] --> WebServer["WebServer"]
ConfigPortal --> DNS["DNSServer"]
ConfigPortal --> JsonLib
```

**Diagram sources**
- [main.cpp:1-11](file://src/main.cpp#L1-L11)
- [config_portal.cpp:1-6](file://src/config_portal.cpp#L1-L6)
- [platformio.ini:7-9](file://platformio.ini#L7-L9)

**Section sources**
- [platformio.ini:1-14](file://platformio.ini#L1-L14)
- [main.cpp:1-11](file://src/main.cpp#L1-L11)

## Performance Considerations

### Memory Management
- **String Optimization**: Use `reserve()` for string building to minimize allocations
- **JSON Buffer Sizing**: Pre-allocate JSON buffers based on expected payload size
- **NVS Usage**: Minimize write operations by batching configuration changes
- **WiFi Scanning**: Limit scan frequency to reduce power consumption

### Network Efficiency
- **Connection Reuse**: Maintain persistent HTTP connections where possible
- **Payload Minimization**: Only send essential data in JSON payloads
- **Polling Intervals**: Optimize polling intervals based on operational requirements
- **Error Recovery**: Implement exponential backoff for failed requests

### CPU Optimization
- **Non-blocking Operations**: Use millis() instead of delay() for time-sensitive operations
- **Interrupt Handling**: Proper interrupt service routines for RFID data processing
- **LCD Updates**: Throttle LCD refresh rates to prevent excessive updates
- **Button Debouncing**: Hardware debouncing for setup button input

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

#### Server Connection Failures
**Symptoms**: HTTP errors when sending data to server
**Causes**:
- Invalid server URL format
- Network unreachable from WiFi network
- Firewall blocking outbound connections
- Server authentication required

**Resolution**:
1. Validate URL format: `http://ip:port/api/esp32`
2. Test server accessibility from same network
3. Check firewall rules and port availability
4. Verify server authentication requirements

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

#### Web Portal Access Issues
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

### JSON Communication Errors

#### Parsing Failures
**Symptoms**: JSON deserialization errors in serial monitor
**Causes**:
- Malformed JSON from server
- Incomplete data transmission
- Version incompatibility
- Encoding issues

**Resolution**:
1. Validate JSON structure on server side
2. Check for incomplete transmissions
3. Ensure consistent ArduinoJson versions
4. Verify UTF-8 encoding throughout pipeline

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
- [main.cpp:1273-1332](file://src/main.cpp#L1273-L1332)
- [app_config.cpp:57-122](file://src/app_config.cpp#L57-L122)
- [config_portal.cpp:470-632](file://src/config_portal.cpp#L470-L632)

## Conclusion

The configuration system provides a comprehensive solution for ESP32-based RFID monitoring devices with persistent storage, web-based configuration, and robust JSON communication. The integration of ArduinoJson library (^7.0.4) enables efficient JSON parsing and serialization for reliable ESP32-server communication.

Key achievements:
- **Persistent Configuration**: NVS storage ensures settings survive reboots
- **User-Friendly Interface**: Web portal simplifies configuration management
- **Robust Communication**: JSON protocol with error handling and retry logic
- **Modular Architecture**: Clean separation of concerns across components
- **Advanced Features**: WiFi scanning, server connectivity testing, captive portal functionality

Future enhancements could include:
- OTA firmware updates through the web portal
- Multi-device management capabilities
- Advanced analytics and reporting features
- Enhanced security with authentication and encryption

The system demonstrates best practices for embedded IoT applications with attention to memory efficiency, error handling, and user experience.