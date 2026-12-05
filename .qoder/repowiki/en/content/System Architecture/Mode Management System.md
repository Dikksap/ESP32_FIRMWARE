# Mode Management System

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
- Updated to reflect fully implemented dual-mode operation system
- Added documentation for SystemMode enumeration and state management
- Documented 3-second button hold gesture mechanism
- Added web portal activation and configuration interface details
- Updated LCD display differentiation between modes
- Enhanced resource management and cleanup procedures

## Table of Contents
1. [Introduction](#introduction)
2. [Project Structure](#project-structure)
3. [Dual-Mode System Architecture](#dual-mode-system-architecture)
4. [System Components Analysis](#system-components-analysis)
5. [Mode State Management](#mode-state-management)
6. [Button Input Handling](#button-input-handling)
7. [Web Portal Configuration](#web-portal-configuration)
8. [LCD Display Differentiation](#lcd-display-differentiation)
9. [Resource Management](#resource-management)
10. [Performance Considerations](#performance-considerations)
11. [Troubleshooting Guide](#troubleshooting-guide)
12. [Conclusion](#conclusion)

## Introduction

This document provides comprehensive documentation for the ESP32-based RFID monitoring system's dual-mode operation capabilities. The system implements a sophisticated mode management system with two distinct operational modes: CONFIG_MODE (configuration mode) and SCAN_MODE (scanning mode). The architecture supports automatic mode transitions based on configuration availability and manual mode switching through a 3-second button hold gesture.

The system operates as an RFID tag reader that can function in either configuration mode (with web portal setup) or scanning mode (continuous RFID scanning with server communication), providing flexible deployment options for different use cases.

## Project Structure

The project consists of multiple modular files implementing the dual-mode operation system:

```mermaid
graph TB
subgraph "ESP32 Dual-Mode RFID System"
A[main.cpp] --> B[SystemMode Manager]
A --> C[Button Handler]
A --> D[LCD Controller]
A --> E[RFID Scanner]
A --> F[WiFi Manager]
B --> G[CONFIG_MODE]
B --> H[SCAN_MODE]
C --> I[3-Second Hold Detection]
D --> J[Mode-Specific Display]
E --> K[Frame Parser]
F --> L[AP/STA Mode Switching]
M[config_portal.cpp] --> N[Web Server]
M --> O[Captive Portal]
P[app_config.cpp] --> Q[NVS Storage]
Q --> R[Configuration Data]
end
S[platformio.ini] --> A
```

**Diagram sources**
- [main.cpp:25-30](file://src/main.cpp#L25-L30)
- [config_portal.cpp:698-742](file://src/config_portal.cpp#L698-L742)
- [app_config.cpp:57-75](file://src/app_config.cpp#L57-L75)

**Section sources**
- [main.cpp:1-1707](file://src/main.cpp#L1-L1707)
- [platformio.ini:1-14](file://platformio.ini#L1-L14)

## Dual-Mode System Architecture

The dual-mode system is built around a state machine that manages two primary operational modes with automatic transitions and manual override capabilities.

### Mode State Machine

```mermaid
stateDiagram-v2
[*] --> CONFIG_MODE : Power On (No Valid Config)
[*] --> SCAN_MODE : Power On (Valid Config + WiFi)
CONFIG_MODE : Web Portal Active<br/>AP Mode + Configuration Interface<br/>LCD Setup Display
SCAN_MODE : Continuous RFID Scanning<br/>Server Communication<br/>LCD Status Display
SCAN_MODE --> CONFIG_MODE : Long Press (3s)
CONFIG_MODE --> SCAN_MODE : Save Config + Auto Transition
```

### Core Mode Definitions

The system defines two primary operational modes through the `SystemMode` enumeration:

- **MODE_CONFIG**: Configuration mode with active web portal, access point, and setup interface
- **MODE_SCAN**: Scanning mode with continuous RFID operations and server communication

**Section sources**
- [main.cpp:25-30](file://src/main.cpp#L25-L30)

## System Components Analysis

### Initialization Sequence

The system initialization follows intelligent logic to determine the appropriate starting mode:

```mermaid
sequenceDiagram
participant MCU as "ESP32 MCU"
participant Serial as "Serial Monitor"
participant LCD as "LCD Display"
participant Config as "Config Store"
participant WiFi as "WiFi Module"
MCU->>Serial : Initialize Serial (115200 baud)
MCU->>LCD : initLCD()
LCD-->>MCU : Display "Initializing..."
MCU->>Config : load(config)
Config-->>MCU : Configuration status
MCU->>WiFi : Check connection
WiFi-->>MCU : Connection status
alt Valid Config + Connected
MCU->>MCU : enterScanMode()
else No Valid Config
MCU->>MCU : enterConfigMode()
end
```

**Diagram sources**
- [main.cpp:1554-1613](file://src/main.cpp#L1554-L1613)

### Hardware Abstraction Layer

The system manages several hardware components with mode-specific behavior:

#### WiFi Module Management
- **SCAN_MODE**: Station mode (STA) for client connectivity
- **CONFIG_MODE**: Access Point (AP) + Station (STA) dual mode for captive portal

#### RFID Scanner Control
- **SCAN_MODE**: Active scanning with frame processing
- **CONFIG_MODE**: Idle state with buffer clearing

#### LCD Display System
- **SCAN_MODE**: Multi-page status display (8 pages)
- **CONFIG_MODE**: Setup information display (3 pages)

**Section sources**
- [main.cpp:328-453](file://src/main.cpp#L328-L453)
- [main.cpp:1444-1492](file://src/main.cpp#L1444-L1492)

## Mode State Management

### SystemMode Enumeration

The core mode management uses a simple but effective enumeration:

```cpp
enum SystemMode {
  MODE_CONFIG,   // hotspot + portal setup
  MODE_SCAN      // WiFi kantor + menunggu perintah scan
};

SystemMode currentMode = MODE_CONFIG;
```

### Mode Transition Functions

#### Enter Scan Mode
The `enterScanMode()` function handles all necessary cleanup and initialization for scanning operations:

- Stops config portal and WiFi AP
- Sets WiFi to station mode
- Clears RFID buffers and stops any active inventory
- Resets EPC filter and scan state variables
- Initializes timing variables for heartbeat and polling

#### Enter Config Mode
The `enterConfigMode()` function prepares the system for configuration:

- Sets mode to CONFIG_MODE
- Updates LCD to show setup information
- Starts the web portal with callback for automatic transition

**Section sources**
- [main.cpp:1363-1438](file://src/main.cpp#L1363-L1438)

## Button Input Handling

### 3-Second Hold Gesture Detection

The system implements debounced long-press detection for reliable mode switching:

```cpp
#define BUTTON_PIN 0
const unsigned long BUTTON_HOLD_TIME = 3000;

bool buttonHeld = false;
unsigned long buttonHoldStart = 0;
```

### Button State Machine

The button handling implements a finite state machine:

```mermaid
flowchart TD
A[Button Press] --> B{In SCAN_MODE?}
B --> |No| C[Reset buttonHeld]
B --> |Yes| D[Record Start Time]
D --> E{Still Held?}
E --> |No| F[Ignore Short Press]
E --> |Yes| G{Hold > 3s?}
G --> |No| H[Continue Holding]
G --> |Yes| I[Switch to CONFIG_MODE]
I --> J[Call enterConfigMode()]
```

### Debouncing Logic

The implementation includes proper debouncing to prevent accidental triggers:

- Only responds to button presses in SCAN_MODE
- Ignores short presses (< 3 seconds)
- Requires continuous hold for 3 seconds
- Resets state when button is released before timeout

**Section sources**
- [main.cpp:1498-1548](file://src/main.cpp#L1498-L1548)

## Web Portal Configuration

### Captive Portal Implementation

The system includes a full-featured web portal for configuration:

#### Access Point Configuration
- **SSID**: "RSV-RFID-SETUP"
- **Password**: "rsvrfid2024"  
- **IP Address**: 192.168.4.1

#### Web Interface Features
- WiFi network scanning and selection
- Password input with validation
- Server URL testing functionality
- Configuration save and reset options
- Real-time status monitoring

### Portal Lifecycle Management

```mermaid
sequenceDiagram
participant User as "User Browser"
participant Portal as "Web Portal"
participant Config as "Config Store"
participant Main as "Main System"
User->>Portal : Connect to AP
Portal->>User : Serve Setup Page
User->>Portal : Submit Configuration
Portal->>Config : Validate & Save
Portal->>Main : Trigger Callback
Main->>Main : enterScanMode()
Portal->>Portal : Stop Portal
```

### Configuration Validation

The system validates all configuration inputs:

- SSID length and format validation
- Password length constraints
- Server URL format verification (http:// or https://)
- Network connectivity testing
- Server reachability probing

**Section sources**
- [config_portal.cpp:698-820](file://src/config_portal.cpp#L698-L820)
- [app_config.cpp:34-55](file://src/app_config.cpp#L34-L55)

## LCD Display Differentiation

### SCAN_MODE Display Pages

The scanning mode displays 8 different pages cycling through system information:

| Page | Content | Description |
|------|---------|-------------|
| 0 | System Status | Shows "RSV RFID SYSTEM" and WiFi connection status |
| 1 | Network Info | Displays ESP32 IP address or connection status |
| 2 | Scanner Status | Shows RFID reader readiness and tag count |
| 3 | Last Tag | Displays last detected EPC code |
| 4 | Signal Info | Shows RSSI and PC values |
| 5 | Server Status | Displays HTTP server communication status |
| 6 | HTTP Response | Shows HTTP response codes |
| 7 | Scan Mode | Shows current scan mode (SINGLE/MULTI/IDLE) |

### CONFIG_MODE Display Pages

The configuration mode shows 3 focused pages:

| Page | Content | Description |
|------|---------|-------------|
| 0 | Setup Header | Shows "SETUP MODE" and AP SSID |
| 1 | Hotspot Info | Displays AP IP address |
| 2 | Browser Instructions | Shows how to access web portal |

### Display Update Mechanism

Both modes use timed updates with 3-second intervals to conserve resources while providing responsive feedback.

**Section sources**
- [main.cpp:328-453](file://src/main.cpp#L328-L453)
- [main.cpp:1444-1492](file://src/main.cpp#L1444-L1492)

## Resource Management

### SCAN_MODE Resources

When operating in scanning mode, the system allocates and manages:

#### Active Components
- **RFID Scanner**: Continuous frame processing and parsing
- **WiFi Client**: Station mode for server communication
- **HTTP Client**: Heartbeat and data transmission
- **LCD Display**: Multi-page status cycling
- **Memory Buffers**: Frame buffering and EPC filtering

#### Memory Usage Patterns
- **Buffer Size**: 300 bytes for RFID frame processing
- **EPC Filter**: 16-slot circular buffer for duplicate detection
- **String Management**: Dynamic allocation for network responses

### CONFIG_MODE Resources

Configuration mode optimizes resources for web serving:

#### Active Components
- **Web Server**: HTTP server for configuration portal
- **DNS Server**: Captive portal DNS resolution
- **WiFi AP**: Access point for device connections
- **LCD Display**: Simplified setup information
- **Preferences**: NVS storage for configuration

#### Resource Optimization
- **Reduced Processing**: No RFID scanning overhead
- **Focused Memory**: Web server and portal only
- **Power Efficiency**: Lower CPU utilization during setup

### Cleanup Procedures

#### Mode Transition Cleanup
When switching between modes, the system performs thorough cleanup:

1. **Stop RFID Operations**: Clear buffers and stop inventory commands
2. **Reset Network State**: Disconnect and reconfigure WiFi
3. **Clear Timers**: Reset all timing variables
4. **Update Display**: Clear and refresh LCD content
5. **Release Resources**: Free temporary allocations

**Section sources**
- [main.cpp:1363-1414](file://src/main.cpp#L1363-L1414)

## Performance Considerations

### Current System Performance Characteristics

The dual-mode system maintains efficient performance across both operational modes:

#### SCAN_MODE Performance
- **Scan Interval**: 10 seconds for multi-inventory refresh
- **Heartbeat Interval**: 5 seconds for server status updates
- **LCD Update Interval**: 3 seconds for display refresh
- **WiFi Check Interval**: 5 seconds for connection monitoring
- **Command Poll Interval**: 1 second for server command checking

#### CONFIG_MODE Performance
- **Web Server**: Non-blocking client handling
- **DNS Resolution**: Efficient captive portal routing
- **AP Management**: Optimized for concurrent connections
- **Memory Usage**: Minimal footprint for web operations

### Optimization Strategies

#### Mode-Specific Optimizations
- **SCAN_MODE**: Prioritizes RFID processing and network communication
- **CONFIG_MODE**: Focuses on web server responsiveness and user experience

#### Resource Sharing
- **LCD Controller**: Shared between modes with context switching
- **WiFi Stack**: Reconfigured per mode without full restart
- **Serial Output**: Consistent logging across all modes

### Potential Performance Issues

#### Mode Switching Overhead
- **Network Reconfiguration**: WiFi mode changes require brief interruption
- **Resource Reallocation**: Buffer management during transitions
- **Display Flicker**: LCD content replacement during mode changes

#### Button Debouncing Impact
- **Processing Overhead**: Continuous button state monitoring
- **Timing Precision**: Millisecond-level timing requirements
- **State Management**: Additional memory for button state tracking

## Troubleshooting Guide

### Common Issues and Solutions

#### Mode Not Switching
- **Symptom**: Device stuck in one mode despite button press
- **Solution**: Verify button wiring, check GPIO pin configuration, ensure pull-up resistor
- **Debug Output**: Serial monitor shows "[BUTTON]" messages

#### WiFi Connection Problems
- **Symptom**: Cannot connect to WiFi in SCAN_MODE
- **Solution**: Verify SSID and password in configuration, check signal strength
- **Debug Output**: Serial monitor shows "[WIFI]" connection attempts

#### Web Portal Issues
- **Symptom**: Cannot access configuration portal
- **Solution**: Verify AP SSID/password, check IP address, ensure browser compatibility
- **Debug Output**: Serial monitor shows "[PORTAL]" activity logs

#### RFID Communication Problems
- **Symptom**: No RFID data received in SCAN_MODE
- **Solution**: Check UART connections, verify RFID reader firmware, validate frame format
- **Debug Output**: Serial monitor shows raw bytes and parsing status

#### LCD Display Problems
- **Symptom**: Blank or garbled display output
- **Solution**: Verify I2C connections, check LCD address, confirm backlight settings
- **Debug Output**: Serial monitor shows initialization status

### Diagnostic Functions

The system includes comprehensive diagnostic capabilities:

- **Serial Debug Output**: Detailed logging of all system operations
- **LCD Status Display**: Visual feedback of current mode and status
- **Error Handling**: Graceful degradation and recovery mechanisms
- **Buffer Management**: Automatic cleanup of corrupted data
- **Mode Monitoring**: Runtime mode state verification

**Section sources**
- [main.cpp:748-755](file://src/main.cpp#L748-L755)
- [main.cpp:1337-1357](file://src/main.cpp#L1337-L1357)

## Conclusion

The ESP32 RFID monitoring system successfully implements a robust dual-mode operation system with comprehensive mode management capabilities. The system provides seamless transitions between CONFIG_MODE and SCAN_MODE through both automatic configuration-based switching and manual 3-second button hold gestures.

### Key Implementation Features

1. **Complete Mode State Management**: Full implementation of SystemMode enumeration with MODE_CONFIG and MODE_SCAN states
2. **Intelligent Mode Transitions**: Automatic switching based on configuration availability and manual override via button input
3. **Comprehensive Web Portal**: Full-featured captive portal for WiFi and server configuration
4. **Mode-Specific Resource Management**: Optimized resource allocation and cleanup procedures for each mode
5. **Enhanced LCD Display**: Differentiated display content and behavior for each operational mode
6. **Robust Button Handling**: Debounced 3-second hold detection for reliable mode switching

### System Benefits

The dual-mode architecture provides significant advantages:

- **Flexible Deployment**: Supports both automated production environments and manual setup scenarios
- **Power Efficiency**: Reduced power consumption in configuration mode by disabling RFID scanning
- **User-Friendly Setup**: Intuitive web portal eliminates need for complex configuration procedures
- **Reliable Operation**: Comprehensive error handling and recovery mechanisms
- **Scalable Design**: Modular architecture supports future enhancements and additional modes

### Future Enhancement Opportunities

While the current implementation is complete and functional, potential enhancements include:

- **Additional Operational Modes**: Support for test mode, maintenance mode, or other specialized modes
- **Advanced Button Gestures**: Multiple gesture recognition for different actions
- **OTA Updates**: Over-the-air firmware update capabilities
- **Enhanced Security**: Authentication and encryption for configuration portal
- **Advanced Analytics**: Performance monitoring and usage statistics

The current system's modular architecture and comprehensive mode management foundation make it well-suited for these future enhancements while maintaining backward compatibility and operational reliability.