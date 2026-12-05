# Web Configuration Portal

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
</cite>

## Update Summary
**Changes Made**
- Updated to reflect that WiFi configuration portal functionality has been fully implemented (previously documented as removed)
- Added comprehensive documentation for AP/STA mode operation with hotspot 'RSV-RFID-SETUP' at 192.168.4.1
- Documented responsive HTML interface with WiFi network scanning and form validation
- Added detailed HTTP route handlers for save, test, reset, and status operations
- Included callback mechanism for mode switching between CONFIG and SCAN modes
- Addressed security considerations, session management, and mobile device optimization

## Table of Contents
1. [Introduction](#introduction)
2. [Project Structure](#project-structure)
3. [Core Components](#core-components)
4. [Architecture Overview](#architecture-overview)
5. [Detailed Component Analysis](#detailed-component-analysis)
6. [HTTP Route Handlers](#http-route-handlers)
7. [HTML Interface and Form Handling](#html-interface-and-form-handling)
8. [WiFi Network Scanning](#wifi-network-scanning)
9. [Security Considerations](#security-considerations)
10. [Session Management](#session-management)
11. [Mobile Device Optimization](#mobile-device-optimization)
12. [Troubleshooting Guide](#troubleshooting-guide)
13. [Conclusion](#conclusion)

## Introduction
This document describes the ESP32 device application for RFID tag monitoring with a fully implemented web-based configuration portal. The system supports dual-mode operation: **CONFIG mode** for initial setup via a captive portal, and **SCAN mode** for RFID monitoring and server communication. The device automatically starts in CONFIG mode when no valid configuration exists, creating an Access Point named 'RSV-RFID-SETUP' at IP address 192.168.4.1 where users can configure WiFi credentials and server URL through a responsive web interface.

The application handles:
- Automatic AP/STA mode switching based on configuration state
- Captive portal with WiFi network scanning capabilities
- Responsive HTML form interface with real-time validation
- Persistent configuration storage in NVS (Non-Volatile Storage)
- RFID frame parsing and server reporting
- LCD status display with multiple information pages
- Periodic HTTP heartbeats to configured server

Where applicable, we reference actual code paths from the repository to ground the discussion in the existing implementation.

## Project Structure
The project consists of multiple coordinated components that work together to provide both configuration and operational functionality:

```mermaid
graph TB
subgraph "ESP32 Application"
MAIN["main.cpp<br/>Setup/Loop"]
PORTAL["config_portal.cpp<br/>Web Server & Routes"]
CONFIG["app_config.cpp<br/>NVS Storage"]
WIFI["WiFi Manager"]
RFID["RFID UART Parser"]
LCD["LCD I2C Display"]
HTTP["HTTP Client to Server"]
end
MAIN --> PORTAL
MAIN --> CONFIG
MAIN --> WIFI
MAIN --> RFID
MAIN --> LCD
MAIN --> HTTP
PORTAL --> |Handles requests| WEB["Web Browser"]
PORTAL --> |Saves config| CONFIG
CONFIG --> |Stores data| NVS["NVS Storage"]
WIFI --> |AP: RSV-RFID-SETUP<br/>STA: User Network| ROUTER["External Router"]
HTTP --> SERVER["Remote Server"]
```

**Diagram sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [config_portal.cpp:1-7](file://src/config_portal.cpp#L1-L7)
- [app_config.cpp:1-4](file://src/app_config.cpp#L1-L4)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [config_portal.cpp:1-7](file://src/config_portal.cpp#L1-L7)
- [app_config.cpp:1-4](file://src/app_config.cpp#L1-L4)

## Core Components
- **Configuration Portal Manager**: Handles AP/STA mode switching, web server operations, and route handling for the captive portal interface.
- **App Configuration Store**: Manages persistent storage of WiFi credentials and server URL using NVS (Non-Volatile Storage).
- **WiFi Connection Manager**: Supports both Access Point mode (for configuration) and Station mode (for connecting to user networks).
- **RFID parser**: Reads bytes from UART, validates frames (header, length, CRC, end byte), extracts EPC/RSSI/PC, and triggers server reporting.
- **LCD updater**: Cycles through multiple status pages showing device information, configuration status, and operational metrics.
- **Heartbeat sender**: Periodically posts minimal JSON payload to the configured server URL.

These components are orchestrated by setup() and loop(), which initialize peripherals, manage mode transitions, and schedule periodic tasks.

**Section sources**
- [main.cpp:1554-1613](file://src/main.cpp#L1554-L1613)
- [main.cpp:1619-1707](file://src/main.cpp#L1619-L1707)
- [config_portal.cpp:698-742](file://src/config_portal.cpp#L698-L742)
- [app_config.cpp:57-123](file://src/app_config.cpp#L57-L123)

## Architecture Overview
The application implements a sophisticated dual-mode architecture that seamlessly transitions between configuration and operational states:

```mermaid
stateDiagram-v2
[*] --> CONFIG_MODE
CONFIG_MODE : AP Mode (RSV-RFID-SETUP)<br/>Web Portal Active<br/>IP : 192.168.4.1
CONFIG_MODE --> SCAN_MODE : Valid Config Saved<br/>Button Held 3s
SCAN_MODE : STA Mode<br/>RFID Scanning<br/>Server Communication
SCAN_MODE --> CONFIG_MODE : Button Held 3s
SCAN_MODE --> SCAN_MODE : Server Commands<br/>Mode Changes
CONFIG_MODE --> CONFIG_MODE : WiFi Scan<br/>Form Validation
```

**Diagram sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [main.cpp:1363-1438](file://src/main.cpp#L1363-L1438)
- [config_portal.cpp:698-742](file://src/config_portal.cpp#L698-L742)

The system operates in two primary modes:

### CONFIG Mode (Configuration)
- Creates Access Point 'RSV-RFID-SETUP' with password 'rsvrfid2024'
- Hosts web server on port 80 at IP 192.168.4.1
- Provides captive portal for WiFi and server configuration
- Includes WiFi network scanning functionality
- Validates and saves configuration to NVS

### SCAN Mode (Operational)
- Connects to configured WiFi network as Station
- Performs RFID tag scanning and processing
- Sends heartbeat and tag data to remote server
- Responds to server commands for scan control
- Displays status on LCD interface

**Section sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [main.cpp:1363-1438](file://src/main.cpp#L1363-L1438)
- [config_portal.cpp:12-14](file://src/config_portal.cpp#L12-L14)

## Detailed Component Analysis

### Configuration Portal System
The configuration portal is the core component that enables user-friendly device setup without requiring code compilation or external tools.

```mermaid
flowchart TD
Start(["Device Boot"]) --> CheckConfig{"Valid Config?"}
CheckConfig --> |Yes| ConnectWiFi["Connect to WiFi"]
CheckConfig --> |No| StartAP["Start AP Mode"]
StartAP --> CreatePortal["Create Web Portal"]
CreatePortal --> HandleRequests["Handle Web Requests"]
HandleRequests --> SaveConfig{"Save Successful?"}
SaveConfig --> |Yes| EnterScan["Enter SCAN Mode"]
SaveConfig --> |No| ShowError["Show Error Message"]
ConnectWiFi --> Operational["Operational Mode"]
EnterScan --> Operational
ShowError --> HandleRequests
```

**Diagram sources**
- [main.cpp:1554-1613](file://src/main.cpp#L1554-L1613)
- [config_portal.cpp:698-742](file://src/config_portal.cpp#L698-L742)

**Key Features:**
- **Access Point Creation**: Automatically creates 'RSV-RFID-SETUP' hotspot at 192.168.4.1
- **Captive Portal**: Redirects all DNS queries to the configuration page
- **Responsive Design**: Mobile-friendly HTML interface with modern styling
- **Real-time Validation**: JavaScript-based form validation and error feedback
- **WiFi Scanning**: Built-in network discovery for easy SSID selection

**Section sources**
- [config_portal.cpp:698-742](file://src/config_portal.cpp#L698-L742)
- [config_portal.cpp:102-225](file://src/config_portal.cpp#L102-L225)

### App Configuration Storage
The configuration system provides secure, persistent storage for WiFi credentials and server settings using ESP32's NVS (Non-Volatile Storage).

```mermaid
sequenceDiagram
participant User as "User Browser"
participant Portal as "Config Portal"
participant Store as "ConfigStore"
participant NVS as "NVS Storage"
User->>Portal : POST /save (SSID, Password, URL)
Portal->>Portal : Validate Input
Portal->>Store : save(AppConfig)
Store->>NVS : Write Keys
NVS-->>Store : Success/Failure
Store-->>Portal : Result
Portal-->>User : Success Page
Note over Store,NVS : Data persists across reboots
```

**Diagram sources**
- [app_config.cpp:77-108](file://src/app_config.cpp#L77-L108)
- [config_portal.cpp:470-546](file://src/config_portal.cpp#L470-L546)

**Validation Rules:**
- SSID: Maximum 32 characters, must not be empty
- Password: Maximum 64 characters
- Server URL: Must start with http:// or https://, maximum 128 characters

**Section sources**
- [app_config.cpp:34-55](file://src/app_config.cpp#L34-L55)
- [app_config.cpp:77-108](file://src/app_config.cpp#L77-L108)

### WiFi Connection Management
The system manages complex WiFi scenarios including AP/STA dual mode operation and automatic reconnection.

```mermaid
flowchart TD
AP_Start["Start AP Mode"] --> STA_Check{"STA Connected?"}
STA_Check --> |No| AP_Only["AP Only Mode"]
STA_Check --> |Yes| Dual_Mode["AP + STA Mode"]
AP_Only --> Config_Page["Config Page Available"]
Dual_Mode --> Config_Page
Config_Page --> Save_Request{"Save Request?"}
Save_Request --> |Yes| Test_Connection["Test WiFi Connection"]
Save_Request --> |No| Wait_Request["Wait for Request"]
Test_Connection --> Success{"Connection OK?"}
Success --> |Yes| Save_NVS["Save to NVS"]
Success --> |No| Show_Error["Show Error"]
Save_NVS --> Switch_Mode["Switch to SCAN Mode"]
Show_Error --> Config_Page
```

**Diagram sources**
- [config_portal.cpp:342-405](file://src/config_portal.cpp#L342-L405)
- [main.cpp:1272-1331](file://src/main.cpp#L1272-L1331)

**Features:**
- **Dual Mode Support**: Simultaneous AP and STA operation during configuration
- **Connection Testing**: Real-time WiFi connectivity verification before saving
- **Automatic Reconnection**: Maintains connection with retry logic
- **Timeout Handling**: Prevents indefinite blocking during connection attempts

**Section sources**
- [config_portal.cpp:342-405](file://src/config_portal.cpp#L342-L405)
- [main.cpp:1272-1331](file://src/main.cpp#L1272-L1331)

## HTTP Route Handlers
The configuration portal exposes several HTTP endpoints to handle different configuration operations:

### Root Handler (/)
Displays the main configuration form with current values pre-filled and WiFi scanning capability.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Portal as "Web Server"
participant Config as "AppConfig"
Browser->>Portal : GET /
Portal->>Config : Load Current Values
Config-->>Portal : SSID, Password, URL
Portal->>Portal : Build HTML Form
Portal-->>Browser : HTML Response
```

**Section sources**
- [config_portal.cpp:275-286](file://src/config_portal.cpp#L275-L286)

### WiFi Scanner (/scan)
Performs WiFi network scanning and returns available networks as JSON.

```mermaid
flowchart TD
ScanRequest["GET /scan"] --> ScanNetworks["WiFi.scanNetworks()"]
ScanNetworks --> BuildJSON["Build JSON Response"]
BuildJSON --> SendResponse["Send JSON Data"]
SendResponse --> Cleanup["WiFi.scanDelete()"]
```

**Section sources**
- [config_portal.cpp:292-336](file://src/config_portal.cpp#L292-L336)

### Save Handler (/save)
Processes form submission, validates input, tests connection, and saves configuration.

```mermaid
flowchart TD
SaveRequest["POST /save"] --> ValidateInput["Validate Form Data"]
ValidateInput --> IsValid{"Valid Input?"}
IsValid --> |No| ShowError["Show Validation Error"]
IsValid --> |Yes| TestConnection["Test WiFi Connection"]
TestConnection --> Connected{"Connected?"}
Connected --> |No| ShowWifiError["Show WiFi Error"]
Connected --> |Yes| SaveToNVS["Save to NVS"]
SaveToNVS --> SetFlag["Set Save Complete Flag"]
SetFlag --> ShowSuccess["Show Success Page"]
```

**Section sources**
- [config_portal.cpp:470-546](file://src/config_portal.cpp#L470-L546)

### Test Handler (/test)
Tests WiFi connectivity and server reachability without saving configuration.

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant Portal as "Web Server"
participant WiFi as "WiFi Module"
participant Server as "Remote Server"
Browser->>Portal : POST /test (form data)
Portal->>WiFi : Connect to SSID
WiFi-->>Portal : Connection Status
alt Connection Successful
Portal->>Server : HTTP GET request
Server-->>Portal : Response Code
Portal-->>Browser : JSON result
else Connection Failed
Portal-->>Browser : Error JSON
end
```

**Section sources**
- [config_portal.cpp:552-609](file://src/config_portal.cpp#L552-L609)

### Reset Handler (/reset)
Clears all stored configuration and resets the form.

**Section sources**
- [config_portal.cpp:615-632](file://src/config_portal.cpp#L615-L632)

### Status Handler (/status)
Returns current portal status and connection information as JSON.

**Section sources**
- [config_portal.cpp:638-654](file://src/config_portal.cpp#L638-L654)

## HTML Interface and Form Handling
The web interface provides a modern, responsive design optimized for mobile devices while maintaining full functionality on desktop browsers.

### Form Structure
The configuration form includes three primary input fields:

1. **WiFi SSID**: Text input with WiFi scanning integration
2. **WiFi Password**: Secure password field with character masking
3. **Server URL**: URL input with validation and testing capability

### JavaScript Functionality
The interface includes several client-side functions for enhanced user experience:

```javascript
// WiFi Network Scanning
function scanWifi() {
    // Fetches available networks from /scan endpoint
    // Populates dropdown with SSID and RSSI information
}

// Server Connectivity Testing  
function testServer() {
    // Tests WiFi connection and server reachability
    // Shows real-time feedback with success/error messages
}

// Configuration Reset
function resetConfig() {
    // Confirms with user before clearing all settings
    // Submits POST request to /reset endpoint
}
```

### CSS Styling
The interface uses modern CSS with:
- Responsive design for mobile devices
- Card-based layout with shadows and rounded corners
- Color-coded success and error messages
- Touch-friendly button sizes and spacing

**Section sources**
- [config_portal.cpp:102-225](file://src/config_portal.cpp#L102-L225)

## WiFi Network Scanning
The portal includes built-in WiFi network scanning functionality that allows users to easily discover and select nearby networks.

### Scanning Process
```mermaid
flowchart TD
UserClick["User Clicks 'Scan' Button"] --> APIRequest["GET /scan"]
APIRequest --> ScanAPI["WiFi.scanNetworks()"]
ScanAPI --> FilterResults["Filter Empty SSIDs"]
FilterResults --> BuildJSON["Build JSON Response"]
BuildJSON --> SendResponse["Return to Browser"]
SendResponse --> PopulateDropdown["Populate SSID Dropdown"]
PopulateDropdown --> UserSelect["User Selects Network"]
UserSelect --> AutoFill["Auto-fill SSID Field"]
```

**Diagram sources**
- [config_portal.cpp:292-336](file://src/config_portal.cpp#L292-L336)

### Features
- **Real-time Discovery**: Scans for all visible WiFi networks
- **RSSI Information**: Displays signal strength for each network
- **Empty SSID Filtering**: Hides networks with no name
- **Auto-completion**: Automatically fills SSID field when selected
- **Error Handling**: Graceful handling of scan failures

**Section sources**
- [config_portal.cpp:292-336](file://src/config_portal.cpp#L292-L336)

## Security Considerations
The configuration portal implements several security measures to protect device configuration and user data:

### Input Validation
- **Server-side Validation**: All form inputs are validated before processing
- **Length Limits**: Prevents buffer overflow with maximum string lengths
- **URL Protocol Validation**: Ensures server URLs use http:// or https:// schemes
- **XSS Prevention**: HTML escaping prevents script injection attacks

### Network Security
- **Temporary AP**: Access Point only active during configuration mode
- **Password Protection**: Default AP password 'rsvrfid2024' (should be changed)
- **Connection Testing**: Verifies WiFi credentials before saving
- **Timeout Protection**: Prevents indefinite connection attempts

### Data Persistence
- **NVS Storage**: Credentials stored in non-volatile memory
- **Secure Clearing**: Configuration can be completely reset
- **Memory Management**: Proper cleanup of temporary data

**Section sources**
- [app_config.cpp:34-55](file://src/app_config.cpp#L34-L55)
- [config_portal.cpp:52-96](file://src/config_portal.cpp#L52-L96)

## Session Management
The configuration portal maintains session state throughout the user interaction flow:

### State Variables
- **portalActive**: Tracks whether portal is currently running
- **portalSaveCompleted**: Indicates successful configuration save
- **routesRegistered**: Prevents duplicate route registration
- **formState**: Maintains current form values for error recovery

### Callback Mechanism
The system uses a callback pattern for mode transitions:

```mermaid
sequenceDiagram
participant Portal as "Config Portal"
participant Main as "Main Loop"
participant Callback as "Mode Callback"
Portal->>Main : startConfigPortal(config, callback)
Main->>Portal : Initialize AP and routes
Portal->>Portal : Handle user requests
Portal->>Callback : onSaved() when config saved
Callback->>Main : enterScanMode()
Main->>Portal : stopConfigPortal()
```

**Diagram sources**
- [config_portal.cpp:698-742](file://src/config_portal.cpp#L698-L742)
- [main.cpp:1420-1438](file://src/main.cpp#L1420-L1438)

### Lifecycle Management
- **Initialization**: Sets up web server, DNS, and routes
- **Operation**: Handles client requests and maintains state
- **Cleanup**: Properly stops services and releases resources

**Section sources**
- [config_portal.cpp:698-820](file://src/config_portal.cpp#L698-L820)

## Mobile Device Optimization
The web interface is specifically designed for optimal mobile device experience:

### Responsive Design Features
- **Viewport Meta Tag**: Ensures proper scaling on mobile devices
- **Touch-friendly Controls**: Minimum 44px touch targets
- **Flexible Layout**: Adapts to various screen sizes
- **System Fonts**: Uses native fonts for better performance

### Mobile-specific Optimizations
- **Reduced Payload**: Minimal CSS and JavaScript for faster loading
- **Progressive Enhancement**: Works on basic browsers
- **Offline Capability**: Local form validation reduces server calls
- **Haptic Feedback**: Visual feedback for user interactions

### Performance Considerations
- **CSS Minification**: Inline styles reduce HTTP requests
- **JavaScript Efficiency**: Lightweight DOM manipulation
- **Image Optimization**: No images required for basic functionality
- **Memory Usage**: Efficient string handling and buffer management

**Section sources**
- [config_portal.cpp:102-129](file://src/config_portal.cpp#L102-L129)

## Troubleshooting Guide
Common issues and their resolutions for the web configuration portal:

### Portal Not Accessible
- **Check AP Status**: Verify 'RSV-RFID-SETUP' network is broadcasting
- **IP Address**: Ensure connecting to 192.168.4.1
- **DNS Resolution**: Confirm captive portal redirect is working
- **Firewall**: Check device firewall settings

### WiFi Connection Failures
- **SSID Verification**: Ensure SSID matches exactly (case-sensitive)
- **Password Check**: Verify password correctness
- **Signal Strength**: Check RSSI value from network scanner
- **Router Compatibility**: Some routers may have compatibility issues

### Server Connection Issues
- **URL Format**: Ensure URL starts with http:// or https://
- **Network Reachability**: Verify server is accessible from device network
- **Timeout Settings**: Adjust timeout values if needed
- **Firewall Rules**: Check server firewall configuration

### Configuration Problems
- **NVS Corruption**: Use reset function to clear corrupted data
- **Invalid Credentials**: Re-enter WiFi credentials through portal
- **Memory Issues**: Monitor device memory usage
- **Boot Loop**: Check serial logs for initialization errors

**Section sources**
- [config_portal.cpp:342-405](file://src/config_portal.cpp#L342-L405)
- [app_config.cpp:57-123](file://src/app_config.cpp#L57-L123)

## Conclusion
The ESP32 RFID monitoring system now features a comprehensive web-based configuration portal that eliminates the need for code compilation or external configuration tools. The system provides seamless AP/STA mode switching, allowing devices to operate in either configuration mode (with hotspot 'RSV-RFID-SETUP' at 192.168.4.1) or operational SCAN mode for RFID monitoring.

Key achievements include:
- **Complete Implementation**: Full web portal functionality with responsive HTML interface
- **User-Friendly Setup**: Intuitive form interface with WiFi scanning and real-time validation
- **Robust Error Handling**: Comprehensive error detection and user feedback
- **Security Measures**: Input validation, XSS prevention, and secure credential storage
- **Mobile Optimization**: Touch-friendly interface optimized for smartphones and tablets
- **Persistent Configuration**: Reliable NVS storage for WiFi credentials and server settings

The dual-mode architecture ensures that devices can be easily provisioned in the field while maintaining reliable operational performance once configured. The system automatically transitions between CONFIG and SCAN modes based on configuration state and user interaction, providing a seamless user experience from initial setup through ongoing operation.

For production deployments, consider implementing additional security measures such as custom AP passwords, HTTPS support, and authentication mechanisms to further enhance the security posture of the configuration interface.