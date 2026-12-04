# Configuration Management

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [platformio.ini](file://platformio.ini)
- [server.js](file://server.js)
</cite>

## Table of Contents
1. [Introduction](#introduction)
2. [Current Implementation Analysis](#current-implementation-analysis)
3. [Configuration Structure](#configuration-structure)
4. [WiFi Connection Management](#wifi-connection-management)
5. [Server Communication](#server-communication)
6. [System Architecture](#system-architecture)
7. [Recommended Configuration Management Implementation](#recommended-configuration-management-implementation)
8. [NVS Storage Implementation](#nvs-storage-implementation)
9. [Web-Based Configuration Portal](#web-based-configuration-portal)
10. [Captive Portal Functionality](#captive-portal-functionality)
11. [Configuration Validation Rules](#configuration-validation-rules)
12. [Migration Procedures](#migration-procedures)
13. [Troubleshooting Guide](#troubleshooting-guide)
14. [Conclusion](#conclusion)

## Introduction

This document provides comprehensive documentation for the configuration management system of the ESP32 RFID monitoring project. The current implementation uses hardcoded configuration values, while the recommended approach includes a complete configuration management system with NVS storage, web-based configuration portal, and captive portal functionality.

The project consists of an ESP32 device that monitors UHF RFID tags and sends data to a Node.js server. The current configuration is embedded directly in the source code, requiring recompilation for any changes to WiFi credentials or server settings.

## Current Implementation Analysis

The current configuration management is minimal and consists of hardcoded constants defined at the top of the main.cpp file. This approach lacks flexibility and persistence across reboots.

### Current Configuration Constants

The system currently defines configuration as compile-time constants:

- **WiFi SSID**: Hardcoded network name
- **WiFi Password**: Hardcoded network password  
- **Server URL**: Hardcoded API endpoint address

These values are used throughout the application but cannot be modified without recompiling the firmware.

**Section sources**
- [main.cpp:13-17](file://src/main.cpp#L13-L17)

## Configuration Structure

### Current Configuration Schema

The existing configuration structure is simple and consists of three primary fields:

| Field | Type | Current Value | Purpose |
|-------|------|---------------|---------|
| WIFI_SSID | const char* | "Good Assembly" | WiFi network identifier |
| WIFI_PASSWORD | const char* | "rsvjuara2025" | WiFi network authentication |
| SERVER_URL | const char* | "http://192.168.1.207:3000/api/esp32" | Backend API endpoint |

### Recommended Configuration Structure

A more robust configuration structure should include:

```cpp
struct AppConfig {
    // WiFi Configuration
    char ssid[32];           // Network name (max 32 chars)
    char password[64];       // Network password (max 64 chars)
    
    // Server Configuration  
    char server_url[128];    // Full API endpoint URL
    
    // System Settings
    uint8_t config_version;  // Configuration schema version
    bool ap_mode_enabled;    // Enable access point mode
    char ap_ssid[32];        // AP network name
    char ap_password[64];    // AP network password
    
    // Metadata
    unsigned long last_updated; // Timestamp of last update
};
```

## WiFi Connection Management

### Current WiFi Implementation

The WiFi connection is managed through a simple `connectWiFi()` function that attempts to connect using hardcoded credentials:

```mermaid
flowchart TD
Start([Start WiFi Connection]) --> SetMode["Set WiFi Mode to STA"]
SetMode --> BeginConnect["Begin WiFi Connection<br/>with hardcoded SSID & Password"]
BeginConnect --> CheckStatus{"Connection Status?"}
CheckStatus --> |Connected| Success["Connection Successful"]
CheckStatus --> |Not Connected| Timeout{"Timeout Reached?<br/>(20 seconds)"}
Timeout --> |No| ContinueWait["Continue Waiting"]
ContinueWait --> CheckStatus
Timeout --> |Yes| Fail["Connection Failed"]
Success --> End([End])
Fail --> End
```

**Diagram sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)

### WiFi Connection Flow

The current implementation follows this sequence:

1. **Initialization**: Sets WiFi mode to station (STA)
2. **Connection Attempt**: Attempts to connect with hardcoded credentials
3. **Timeout Handling**: Waits up to 20 seconds for connection
4. **Status Reporting**: Logs connection status to serial monitor
5. **IP Address Display**: Shows assigned IP address if connected

### WiFi Reconnection Logic

The system includes automatic reconnection capabilities through the `checkWiFi()` function:

- **Interval Monitoring**: Checks WiFi status every 5 seconds
- **Automatic Reconnection**: Attempts reconnection when disconnected
- **Status Tracking**: Maintains connection state for other functions

**Section sources**
- [main.cpp:779-799](file://src/main.cpp#L779-L799)

## Server Communication

### HTTP Client Implementation

The server communication is handled by the `sendRFIDToServer()` function, which creates JSON payloads and sends them via HTTP POST requests:

```mermaid
sequenceDiagram
participant RFID as RFID Reader
participant Main as Main Loop
participant HTTP as HTTP Client
participant Server as Node.js Server
RFID->>Main : RFID Tag Data
Main->>Main : Process Frame Data
Main->>HTTP : sendRFIDToServer(epc, rssi, pc, raw)
HTTP->>HTTP : Create JSON Payload
HTTP->>Server : POST /api/esp32
Server-->>HTTP : HTTP Response Code
HTTP->>Main : Update Status
Main->>Main : Update LCD Display
```

**Diagram sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [server.js:342-450](file://server.js#L342-L450)

### Request Format

The system sends JSON data containing:

| Field | Type | Description |
|-------|------|-------------|
| device | string | Device identifier ("ESP32-DEVKIT-V1") |
| status | string | Connection status ("online") |
| counter | number | Total tag count |
| rfid | string | EPC code of detected tag |
| rssi | string | Signal strength indicator |
| pc | string | Protocol control information |
| raw | string | Raw frame data in hex format |

### Error Handling

The implementation includes comprehensive error handling:

- **WiFi Disconnection**: Checks connection status before sending
- **HTTP Errors**: Captures and logs HTTP response codes
- **Timeout Management**: Sets 3-second timeout for requests
- **Status Updates**: Updates server status indicators

**Section sources**
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## System Architecture

### Current System Components

```mermaid
graph TB
subgraph "ESP32 Hardware"
RFID[UHF RFID Reader]
LCD[LCD Display]
MCU[ESP32 Microcontroller]
end
subgraph "Firmware"
Config[Hardcoded Config]
WiFi[Wifi Manager]
RFIDProc[RFID Processor]
HTTPClient[HTTP Client]
LCDUpdate[LCD Updater]
end
subgraph "Network"
Router[WiFi Router]
Server[Node.js Server]
end
RFID --> RFIDProc
RFIDProc --> HTTPClient
RFIDProc --> LCDUpdate
Config --> WiFi
WiFi --> Router
HTTPClient --> Server
MCU --> RFID
MCU --> LCD
```

**Diagram sources**
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

### Component Relationships

The system architecture consists of several interconnected components:

1. **Hardware Layer**: ESP32 microcontroller with RFID reader and LCD display
2. **Firmware Layer**: Core processing logic including WiFi, RFID parsing, and HTTP communication
3. **Network Layer**: WiFi connectivity and server communication
4. **Application Layer**: RFID monitoring and data transmission

## Recommended Configuration Management Implementation

### NVS Storage Integration

The recommended approach implements Non-Volatile Storage (NVS) for persistent configuration:

```mermaid
flowchart TD
Boot[Device Boot] --> CheckConfig{Check NVS<br/>for Config?}
CheckConfig --> |Found| LoadConfig[Load from NVS]
CheckConfig --> |Not Found| UseDefaults[Use Default Config]
LoadConfig --> ValidateConfig{Validate Config?}
UseDefaults --> ValidateConfig
ValidateConfig --> |Valid| ApplyConfig[Apply Configuration]
ValidateConfig --> |Invalid| UseDefaults
ApplyConfig --> ConnectWiFi[Connect to WiFi]
ConnectWiFi --> RunApp[Run Application]
```

**Diagram sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)

### Configuration Storage Functions

Key NVS operations should include:

- **Save Configuration**: Store updated settings to NVS
- **Load Configuration**: Retrieve settings from NVS on boot
- **Initialize Defaults**: Set default values if NVS is empty
- **Version Migration**: Handle configuration schema updates

### Configuration Validation

Implement validation rules to ensure configuration integrity:

- **SSID Length**: Maximum 32 characters
- **Password Requirements**: Minimum 8 characters, alphanumeric
- **URL Validation**: Proper HTTP/HTTPS format
- **AP Mode Settings**: Valid network names and passwords

## Web-Based Configuration Portal

### Access Point Mode Setup

The configuration portal should operate in Access Point (AP) mode:

| Setting | Value | Purpose |
|---------|-------|---------|
| AP SSID | "ESP32-Config" | Network name for configuration |
| AP Password | "config123" | AP network password |
| AP IP | 192.168.4.1 | Configuration portal address |
| DNS Server | 192.168.4.1 | Captive portal DNS resolution |

### Portal Features

The web-based configuration portal should provide:

1. **WiFi Credentials Form**: SSID and password input fields
2. **Server Configuration**: API endpoint URL setting
3. **AP Mode Toggle**: Enable/disable access point mode
4. **Validation Feedback**: Real-time form validation
5. **Save/Reset Operations**: Persist or clear configuration

### Form Validation Rules

Implement client-side and server-side validation:

```mermaid
flowchart TD
Submit[Form Submitted] --> ValidateFields{Validate All Fields}
ValidateFields --> |Valid| SaveConfig[Save to NVS]
ValidateFields --> |Invalid| ShowErrors[Display Validation Errors]
SaveConfig --> RestartRequired{Restart Required?}
RestartRequired --> |Yes| PromptRestart[Show Restart Prompt]
RestartRequired --> |No| Success[Show Success Message]
PromptRestart --> Success
ShowErrors --> EditForm[Allow User to Correct]
```

**Diagram sources**
- [main.cpp:733-773](file://src/main.cpp#L733-L773)

## Captive Portal Functionality

### DNS Resolution Setup

The captive portal requires proper DNS configuration:

- **DNS Server**: Configure ESP32 as DNS server for AP network
- **DNS Redirect**: Redirect all domains to configuration portal
- **Captive Portal Detection**: Support standard captive portal protocols

### Network Flow

```mermaid
sequenceDiagram
participant Device as Mobile Device
participant AP as ESP32 AP
participant DNS as DNS Server
participant Portal as Config Portal
Device->>AP : Connect to WiFi
AP->>Device : Assign IP 192.168.4.x
Device->>DNS : Any DNS Query
DNS->>Portal : Redirect to 192.168.4.1
Portal->>Device : Show Config Form
Device->>Portal : Submit Configuration
Portal->>AP : Update WiFi Settings
AP->>Device : Disconnect from AP
Device->>Router : Connect to configured WiFi
```

### Captive Portal Detection

Support multiple captive portal detection methods:

- **HTTP Redirect**: Redirect to configuration page
- **ICMP Ping**: Respond to ping requests
- **DNS Hijacking**: Resolve all domains to AP IP
- **Standard Protocols**: Support Apple, Google, and Android captive portal APIs

## Configuration Validation Rules

### WiFi Credential Validation

| Rule | Field | Constraint | Error Message |
|------|-------|------------|---------------|
| SSID Length | ssid | 1-32 characters | "SSID must be 1-32 characters" |
| Password Strength | password | 8-64 characters | "Password must be 8-64 characters" |
| Special Characters | password | Allow alphanumeric + special | "Invalid password format" |

### Server URL Validation

| Rule | Field | Constraint | Error Message |
|------|-------|------------|---------------|
| URL Format | server_url | Valid HTTP/HTTPS URL | "Invalid URL format" |
| Domain Resolution | server_url | Resolvable domain | "Cannot resolve server address" |
| Port Range | server_url | 1-65535 | "Invalid port number" |

### AP Mode Validation

| Rule | Field | Constraint | Error Message |
|------|-------|------------|---------------|
| AP SSID | ap_ssid | 1-32 characters | "AP SSID too long" |
| AP Password | ap_password | 8-64 characters | "AP password too weak" |
| Channel Selection | ap_channel | 1-13 | "Invalid channel number" |

## Migration Procedures

### Version Management

Implement configuration versioning to handle schema changes:

```mermaid
flowchart TD
LoadConfig[Load Configuration] --> CheckVersion{Check Version}
CheckVersion --> |v1| MigrateV1[Migrate v1 to v2]
CheckVersion --> |v2| MigrateV2[Migrate v2 to v3]
CheckVersion --> |Latest| UseConfig[Use Configuration]
MigrateV1 --> MigrateV2
MigrateV2 --> UseConfig
UseConfig --> SaveConfig[Save Updated Config]
```

### Migration Steps

1. **Backup Current Configuration**: Preserve existing settings
2. **Schema Validation**: Verify configuration compatibility
3. **Field Mapping**: Map old fields to new structure
4. **Default Values**: Apply defaults for missing fields
5. **Data Conversion**: Convert data types as needed
6. **Validation**: Ensure migrated configuration is valid
7. **Persistence**: Save migrated configuration to NVS

### Rollback Procedures

Implement rollback capabilities for failed migrations:

- **Pre-migration Backup**: Create backup before migration
- **Atomic Updates**: Complete migration or revert entirely
- **Error Logging**: Log migration failures for debugging
- **Manual Recovery**: Provide recovery options for corrupted configs

## Troubleshooting Guide

### Common Configuration Issues

| Issue | Symptoms | Solution |
|-------|----------|----------|
| WiFi Connection Failure | No network connectivity | Verify SSID/password, check router settings |
| Server Communication Error | HTTP 404/500 errors | Verify server URL, check network connectivity |
| Configuration Lost | Reset to defaults after reboot | Check NVS storage, verify save operations |
| AP Mode Not Working | Cannot access config portal | Verify AP settings, check firewall rules |

### Debugging Tools

Enable debug logging for configuration issues:

- **Serial Output**: Print configuration loading/saving operations
- **NVS Inspection**: Dump NVS contents for analysis
- **Network Diagnostics**: Test WiFi and server connectivity
- **Configuration Validation**: Validate settings before applying

### Recovery Procedures

For devices with corrupted configuration:

1. **Factory Reset**: Clear NVS and restore defaults
2. **AP Mode Recovery**: Force AP mode for configuration access
3. **OTA Updates**: Push corrected configuration over-the-air
4. **Manual Programming**: Use programming tools to set configuration

## Conclusion

The current ESP32 RFID monitoring system uses a simple hardcoded configuration approach that lacks flexibility and persistence. While functional for basic operations, it requires recompilation for any configuration changes.

The recommended configuration management system would provide:

- **Persistent Storage**: NVS-based configuration that survives reboots
- **Web Interface**: Browser-based configuration portal for easy setup
- **Validation**: Comprehensive input validation and error handling
- **Migration**: Versioned configuration schema with upgrade procedures
- **Captive Portal**: Seamless device setup experience

This enhanced system would significantly improve the user experience and maintainability of the RFID monitoring solution, making it suitable for deployment in various environments without requiring technical expertise for configuration changes.

The implementation should prioritize security considerations, including encrypted configuration storage, secure WiFi credentials handling, and protection against unauthorized configuration changes.