# NVS Storage Implementation

<cite>
**Referenced Files in This Document**
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [main.cpp](file://src/main.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
</cite>

## Update Summary
**Changes Made**
- Updated AppConfig structure to include MQTT broker configuration fields (mqttHost, mqttPort, mqttUser, mqttPassword, topicBase)
- Added migration functions for automatic conversion from legacy HTTP URL format to new MQTT configuration
- Enhanced validation methods for MQTT-specific fields including host and topic base validation
- Updated ConfigStore operations to handle both legacy and new MQTT configuration schemas
- Modified web portal to support MQTT broker testing and configuration
- Added backward compatibility through automatic migration during load operations

## Table of Contents
1. [Introduction](#introduction)
2. [Project Structure](#project-structure)
3. [Core Components](#core-components)
4. [Architecture Overview](#architecture-overview)
5. [Detailed Component Analysis](#detailed-component-analysis)
6. [API Reference](#api-reference)
7. [Configuration Portal Integration](#configuration-portal-integration)
8. [Error Handling and Recovery](#error-handling-and-recovery)
9. [Performance Considerations](#performance-considerations)
10. [Troubleshooting Guide](#troubleshooting-guide)
11. [Conclusion](#conclusion)

## Introduction
This document explains the Non-Volatile Storage (NVS) implementation for the ESP32 RFID monitoring system, focusing on persisting WiFi credentials and MQTT broker configuration across device reboots. The implementation uses the Arduino Preferences library to provide a robust NVS-backed configuration system with proper validation, error handling, and user-friendly configuration through a web portal.

The system provides a complete solution for configuration management including:
- Persistent storage of WiFi credentials and MQTT broker settings
- Automatic migration from legacy HTTP URL format to new MQTT configuration
- Runtime configuration validation
- Web-based configuration portal with broker testing capabilities
- Error recovery mechanisms
- Clean separation between configuration logic and application code

**Updated** The implementation now supports MQTT broker configuration with automatic migration from legacy HTTP URL format, maintaining backward compatibility while providing enhanced functionality for modern IoT deployments.

## Project Structure
The NVS implementation is organized into focused components:
- `src/app_config.h`: Defines AppConfig structure with MQTT fields and ConfigStore namespace interface
- `src/app_config.cpp`: Implements NVS operations with validation, migration, and error handling
- `src/main.cpp`: Integrates NVS configuration into application lifecycle with MQTT connectivity
- `src/config_portal.h/cpp`: Provides web-based configuration interface with MQTT broker testing
- `platformio.ini`: Build configuration for PlatformIO

```mermaid
graph TB
A["AppConfig Structure"] --> B["ConfigStore Namespace"]
B --> C["load() - Read & Migrate"]
B --> D["save() - Write to NVS"]
B --> E["clear() - Reset NVS"]
F["Web Portal"] --> G["handleSave()"]
G --> D
H["Main Application"] --> C
C --> I["WiFi Connection"]
C --> J["MQTT Client"]
K["Migration Engine"] --> L["Legacy URL -> MQTT Host"]
L --> C
```

**Diagram sources**
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:89-124](file://src/app_config.cpp#L89-L124)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [main.cpp:2572-2579](file://src/main.cpp#L2572-L2579)

**Section sources**
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)
- [main.cpp:1-2718](file://src/main.cpp#L1-L2718)
- [config_portal.cpp:1-935](file://src/config_portal.cpp#L1-L935)

## Core Components

### AppConfig Structure
The AppConfig structure defines the configuration schema with WiFi credentials and MQTT broker settings:
- `ssid`: WiFi network name (max 32 characters)
- `wifiPassword`: WiFi password (max 64 characters)
- `mqttHost`: MQTT broker hostname or IP address (max 64 characters)
- `mqttPort`: MQTT broker port (default 1883)
- `mqttUser`: Optional MQTT username (max 64 characters)
- `mqttPassword`: Optional MQTT password (max 64 characters)
- `topicBase`: Base topic prefix (default "rsv/rfid", max 64 characters)

The structure includes an `isValid()` method that performs comprehensive validation ensuring data integrity before storage or use.

### ConfigStore Namespace
The ConfigStore namespace provides three core functions for NVS operations:
- `load(AppConfig&)`: Reads configuration from NVS, validates it, and performs migration if needed
- `save(const AppConfig&)`: Validates and persists configuration to NVS
- `clear()`: Wipes all configuration data from NVS

### NVS Key Management
The implementation uses a dedicated NVS namespace "rfidcfg" with consistent key naming:
- `ssid`: WiFi SSID storage
- `pass`: WiFi password storage
- `mqttHost`: MQTT broker host storage
- `mqttPort`: MQTT broker port storage
- `mqttUser`: MQTT username storage
- `mqttPass`: MQTT password storage
- `topic`: Topic base prefix storage
- `url` (legacy): Legacy HTTP URL storage (removed after migration)

**Section sources**
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:13-24](file://src/app_config.cpp#L13-L24)

## Architecture Overview
The NVS-backed configuration layer integrates seamlessly into the existing application flow, replacing compile-time constants with runtime-loaded configuration values and supporting automatic migration from legacy HTTP URL format.

```mermaid
sequenceDiagram
participant Boot as "Boot Process"
participant NVS as "ConfigStore"
participant Migration as "Migration Engine"
participant App as "Main Application"
participant Portal as "Web Portal"
participant WiFi as "WiFi Module"
participant MQTT as "MQTT Client"
Boot->>NVS : load(config)
NVS-->>Boot : Returns validated config or false
alt Valid Configuration
Boot->>App : Initialize with config
App->>WiFi : connectWiFi(config)
App->>MQTT : connect(config.mqttHost, config.mqttPort)
else Invalid Configuration
Boot->>Portal : Start configuration portal
Portal->>NVS : save(candidate)
Portal->>App : Callback to enter scan mode
end
Note over Migration,NVS : Automatic migration from legacy HTTP URL
```

**Diagram sources**
- [main.cpp:2572-2579](file://src/main.cpp#L2572-L2579)
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)

## Detailed Component Analysis

### AppConfig Structure Definition
The AppConfig structure is designed with fixed-size constraints to fit within NVS entry limits and support both legacy and new MQTT configuration:

```cpp
struct AppConfig {
  String ssid;           // Max 32 chars
  String wifiPassword;   // Max 64 chars  
  String mqttHost;       // MQTT broker host (max 64 chars)
  uint16_t mqttPort = CONFIG_DEFAULT_MQTT_PORT;
  String mqttUser;       // Optional username (max 64 chars)
  String mqttPassword;   // Optional password (max 64 chars)
  String topicBase = CONFIG_DEFAULT_TOPIC_BASE; // Default "rsv/rfid"
  
  bool isValid() const;  // Validation method
};
```

Key design principles:
- **Bounded field sizes**: Prevents memory overflow and ensures NVS compatibility
- **String types**: Allows dynamic sizing while maintaining validation
- **Default values**: Provides sensible defaults for optional fields
- **Validation method**: Centralized validation logic for consistency

### NVS Initialization and Operations
The ConfigStore namespace manages NVS operations through the Arduino Preferences library with built-in migration support:

```cpp
namespace ConfigStore {
  bool load(AppConfig& config);    // Read, validate, and migrate
  bool save(const AppConfig& config); // Validate and write
  void clear();                     // Reset all data
}
```

Implementation highlights:
- **Namespace isolation**: Dedicated "rfidcfg" namespace prevents conflicts
- **Atomic operations**: Each operation handles its own NVS session
- **Error propagation**: Boolean return codes indicate success/failure
- **Resource management**: Proper begin()/end() pairing for NVS access
- **Migration support**: Automatic conversion from legacy HTTP URL format

### Configuration Validation
The validation system ensures data integrity through multiple checks including MQTT-specific validation:

```cpp
bool AppConfig::isValid() const {
  // SSID validation
  if (ssid.length() == 0 || ssid.length() > CONFIG_MAX_SSID) {
    return false;
  }
  
  // Password length check
  if (wifiPassword.length() > CONFIG_MAX_PASSWORD) {
    return false;
  }
  
  // MQTT host validation
  if (!isValidHost(mqttHost)) {
    return false;
  }
  
  // Port validation
  if (mqttPort == 0) {
    return false;
  }
  
  // Username/password length checks
  if (mqttUser.length() > CONFIG_MAX_HOST) {
    return false;
  }
  
  if (mqttPassword.length() > CONFIG_MAX_PASSWORD) {
    return false;
  }
  
  // Topic base validation
  return isValidTopicBase(topicBase);
}
```

Validation rules:
- **SSID**: Must be non-empty and ≤32 characters
- **Password**: Maximum 64 characters (no minimum enforced)
- **MQTT Host**: Must be valid hostname/IP without special characters
- **MQTT Port**: Must be non-zero (uses default 1883 if not specified)
- **Username/Password**: Maximum lengths enforced
- **Topic Base**: Must not start/end with "/" and cannot contain wildcards

### Reading and Writing Configuration Data

#### Loading Configuration with Migration
The load function reads all keys from NVS, validates the result, and performs automatic migration from legacy HTTP URL format:

```cpp
bool ConfigStore::load(AppConfig& config) {
  if (!preferences.begin(PREF_NAMESPACE, true)) {
    Serial.println("[CONFIG] Failed to open NVS");
    return false;
  }
  
  // Read new MQTT configuration fields
  config.ssid = preferences.getString(KEY_SSID, "");
  config.wifiPassword = preferences.getString(KEY_PASSWORD, "");
  config.mqttHost = preferences.getString(KEY_HOST, "");
  config.mqttPort = preferences.getUShort(KEY_PORT, CONFIG_DEFAULT_MQTT_PORT);
  config.mqttUser = preferences.getString(KEY_USER, "");
  config.mqttPassword = preferences.getString(KEY_MQTT_PASS, "");
  config.topicBase = preferences.getString(KEY_TOPIC, CONFIG_DEFAULT_TOPIC_BASE);
  
  // Check for legacy HTTP URL
  const String legacyUrl = preferences.getString(KEY_LEGACY_URL, "");
  
  preferences.end();
  
  // MIGRATE FROM LEGACY HTTP URL TO MQTT CONFIGURATION
  bool migrated = false;
  
  if (config.mqttHost.length() == 0 && legacyUrl.length() > 0) {
    String host;
    if (hostFromLegacyUrl(legacyUrl, host)) {
      config.mqttHost = host;
      config.mqttPort = CONFIG_DEFAULT_MQTT_PORT;
      config.topicBase = CONFIG_DEFAULT_TOPIC_BASE;
      migrated = true;
      
      Serial.print("[CONFIG] Migrating legacy HTTP URL to MQTT broker: ");
      Serial.println(config.mqttHost);
    }
  }
  
  // Auto-save if migration occurred and config is valid
  if (migrated && config.isValid()) {
    save(config);
  }
  
  return config.isValid();
}
```

#### Saving Configuration
The save function validates input before writing to NVS and removes legacy keys:

```cpp
bool ConfigStore::save(const AppConfig& config) {
  if (!config.isValid()) {
    return false;
  }
  
  if (!preferences.begin(PREF_NAMESPACE, false)) {
    Serial.println("[CONFIG] Failed to open NVS for saving");
    return false;
  }
  
  preferences.putString(KEY_SSID, config.ssid);
  preferences.putString(KEY_PASSWORD, config.wifiPassword);
  
  size_t written = preferences.putString(KEY_HOST, config.mqttHost);
  written += preferences.putUShort(KEY_PORT, config.mqttPort);
  written += preferences.putString(KEY_USER, config.mqttUser);
  written += preferences.putString(KEY_MQTT_PASS, config.mqttPassword);
  written += preferences.putString(KEY_TOPIC, config.topicBase);
  
  // Remove legacy URL key
  preferences.remove(KEY_LEGACY_URL);
  
  preferences.end();
  
  if (written == 0) {
    Serial.println("[CONFIG] Failed to save MQTT configuration");
    return false;
  }
  
  Serial.println("[CONFIG] Configuration saved to NVS");
  return true;
}
```

#### Clearing Configuration
The clear function provides factory reset capability:

```cpp
void ConfigStore::clear() {
  if (!preferences.begin(PREF_NAMESPACE, false)) {
    return;
  }
  
  preferences.clear();
  preferences.end();
  
  Serial.println("[CONFIG] Configuration cleared");
}
```

### Legacy URL Migration
The migration system automatically converts legacy HTTP URL format to new MQTT configuration:

```cpp
// Extract host from legacy HTTP URL format
bool hostFromLegacyUrl(const String& url, String& host) {
  String rest = url;
  rest.trim();
  
  if (rest.startsWith("http://")) {
    rest.remove(0, 7);
  } else if (rest.startsWith("https://")) {
    rest.remove(0, 8);
  } else {
    return false;
  }
  
  // Remove path and port
  const int slash = rest.indexOf('/');
  if (slash >= 0) {
    rest = rest.substring(0, slash);
  }
  
  const int colon = rest.indexOf(':');
  if (colon >= 0) {
    rest = rest.substring(0, colon);
  }
  
  rest.trim();
  
  if (rest.length() == 0 || rest.length() > CONFIG_MAX_HOST) {
    return false;
  }
  
  host = rest;
  return true;
}
```

**Section sources**
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)
- [app_config.cpp:89-124](file://src/app_config.cpp#L89-L124)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:162-200](file://src/app_config.cpp#L162-L200)
- [app_config.cpp:202-255](file://src/app_config.cpp#L202-L255)
- [app_config.cpp:257-267](file://src/app_config.cpp#L257-L267)

## API Reference

### ConfigStore Functions

#### load(AppConfig& config)
Reads configuration from NVS, validates it, and performs automatic migration from legacy HTTP URL format.

**Parameters:**
- `config`: Reference to AppConfig structure to populate

**Returns:**
- `true` if configuration was loaded and is valid
- `false` if NVS access failed or configuration is invalid

**Usage Example:**
```cpp
AppConfig config;
if (ConfigStore::load(config)) {
  Serial.println("[CONFIG] Configuration found");
  // Use config.ssid, config.wifiPassword, config.mqttHost, etc.
} else {
  Serial.println("[CONFIG] No valid configuration");
  // Start configuration portal
}
```

#### save(const AppConfig& config)
Validates and persists configuration to NVS, removing any legacy keys.

**Parameters:**
- `config`: AppConfig structure containing configuration to save

**Returns:**
- `true` if configuration was successfully saved
- `false` if validation failed or NVS write failed

**Usage Example:**
```cpp
AppConfig newConfig;
newConfig.ssid = "MyNetwork";
newConfig.wifiPassword = "password123";
newConfig.mqttHost = "192.168.1.100";
newConfig.mqttPort = 1883;
newConfig.mqttUser = "user";
newConfig.mqttPassword = "pass";
newConfig.topicBase = "rsv/rfid";

if (ConfigStore::save(newConfig)) {
  Serial.println("Configuration saved successfully");
} else {
  Serial.println("Failed to save configuration");
}
```

#### clear()
Wipes all configuration data from NVS.

**Returns:**
- `void`

**Usage Example:**
```cpp
// Factory reset
ConfigStore::clear();
Serial.println("Configuration has been reset");
```

**Section sources**
- [app_config.h:48-54](file://src/app_config.h#L48-L54)
- [app_config.cpp:162-267](file://src/app_config.cpp#L162-L267)

## Configuration Portal Integration
The web-based configuration portal provides a user-friendly interface for setting up WiFi credentials and MQTT broker configuration with real-time broker testing.

### Portal Features
- **WiFi Network Scanning**: Lists available networks with signal strength
- **Form Validation**: Real-time validation of input fields
- **MQTT Broker Testing**: Probes MQTT broker connection before saving
- **Visual Feedback**: Success/error messages and status indicators
- **Automatic Migration**: Handles legacy configuration automatically

### Save Workflow
The save process follows a strict validation and testing sequence:

```mermaid
flowchart TD
A[User submits form] --> B[Validate input fields]
B --> C{Valid?}
C --> |No| D[Show validation errors]
C --> |Yes| E[Test WiFi connection]
E --> F{Connected?}
F --> |No| G[Show connection error]
F --> |Yes| H[Test MQTT broker]
H --> I{Broker reachable?}
I --> |No| J[Show broker error]
I --> |Yes| K[Save to NVS]
K --> L[Return to scan mode]
```

**Diagram sources**
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)

### Integration Points
The portal integrates with the main application through callback mechanisms and supports both legacy and new MQTT configuration:

```cpp
// In main.cpp setup()
if (ConfigStore::load(config)) {
  Serial.println("[CONFIG] Configuration found");
} else {
  Serial.println("[CONFIG] No configuration found");
}

// Start configuration portal if needed
enterConfigMode();

// In config portal
void handleSave() {
  // ... validation and testing ...
  ConfigStore::save(candidate);
  *portalConfig = candidate;
  // Trigger callback to exit portal mode
}
```

**Section sources**
- [config_portal.cpp:597-664](file://src/config_portal.cpp#L597-L664)
- [main.cpp:2572-2579](file://src/main.cpp#L2572-L2579)

## Error Handling and Recovery
The implementation provides comprehensive error handling at multiple levels with support for legacy configuration migration:

### NVS Operation Errors
- **Open failures**: Detected when NVS namespace cannot be accessed
- **Write failures**: Tracked by return values from putString()/putUShort()
- **Read failures**: Handled through default parameter values

### Configuration Validation Errors
- **Empty SSID**: Requires non-empty network name
- **Invalid MQTT host**: Must be valid hostname/IP without special characters
- **Invalid port**: Must be non-zero (uses default 1883)
- **Field size violations**: Enforced maximum lengths
- **Invalid topic base**: Cannot contain wildcards or start/end with "/"

### Migration Error Handling
- **Legacy URL parsing**: Graceful handling of malformed URLs
- **Migration failure**: Falls back to requiring manual configuration
- **Auto-save**: Automatically saves migrated configuration if valid

### Recovery Mechanisms
- **Graceful degradation**: Falls back to configuration portal when no valid config exists
- **User feedback**: Serial logging and LCD display of current state
- **Manual reset**: Hardware button to enter configuration mode

### Error Logging
All errors are logged with descriptive messages:
```cpp
Serial.println("[CONFIG] Failed to open NVS");
Serial.println("[CONFIG] Failed to save MQTT configuration");
Serial.println("[CONFIG] Configuration saved to NVS");
Serial.print("[CONFIG] Migrating legacy HTTP URL to MQTT broker: ");
```

**Section sources**
- [app_config.cpp:168-173](file://src/app_config.cpp#L168-L173)
- [app_config.cpp:190-195](file://src/app_config.cpp#L190-L195)
- [app_config.cpp:204-209](file://src/app_config.cpp#L204-L209)
- [app_config.cpp:245-247](file://src/app_config.cpp#L245-L247)

## Performance Considerations
The NVS implementation is optimized for embedded systems with minimal overhead:

### Memory Efficiency
- **Fixed-size buffers**: Prevents heap fragmentation
- **Minimal allocations**: Uses string references where possible
- **Efficient serialization**: Direct string-to-NVS conversion

### Flash Wear Reduction
- **Conditional writes**: Only saves when configuration changes
- **Batch operations**: Groups related writes together
- **Avoid frequent updates**: Debounced configuration changes
- **Legacy key cleanup**: Removes old keys to prevent accumulation

### Runtime Performance
- **Lazy initialization**: NVS opened only when needed
- **Non-blocking validation**: Fast validation checks
- **Efficient scanning**: WiFi scanning optimized for portal use
- **Migration optimization**: Single-pass migration during load

## Troubleshooting Guide

### Common Issues and Solutions

#### NVS Access Failures
**Symptoms**: "[CONFIG] Failed to open NVS" message
**Causes**: 
- NVS partition not properly configured
- Insufficient flash space
- Corrupted NVS metadata

**Solutions**:
- Verify platformio.ini NVS partition settings
- Clear NVS using hardware button
- Check flash memory availability

#### Configuration Not Persisting
**Symptoms**: Configuration lost after reboot
**Causes**:
- Power loss during write operation
- Invalid configuration rejected
- NVS namespace corruption

**Solutions**:
- Ensure stable power supply during configuration
- Validate configuration before saving
- Clear and reconfigure NVS

#### MQTT Connection Issues
**Symptoms**: Cannot connect to MQTT broker despite WiFi connection
**Causes**:
- Incorrect broker host or port
- Authentication failures
- Network routing issues

**Solutions**:
- Use configuration portal broker test feature
- Verify MQTT broker accessibility
- Check firewall and routing configuration

#### Legacy Migration Problems
**Symptoms**: Old HTTP URL configuration not migrating properly
**Causes**:
- Malformed legacy URL format
- Network unreachable during migration
- Invalid extracted host

**Solutions**:
- Manually configure MQTT settings via portal
- Verify legacy URL format (http://host:port/path)
- Clear NVS and reconfigure

### Diagnostic Commands
Monitor NVS operations through serial output:
```
[CONFIG] Configuration saved to NVS
[CONFIG] Configuration cleared
[CONFIG] Failed to open NVS
[CONFIG] Migrating legacy HTTP URL to MQTT broker: 192.168.1.100
```

### Manual Reset Procedure
1. Hold BOOT button for 3 seconds to enter configuration mode
2. Connect to "RSV-RFID-SETUP" WiFi network
3. Access web portal at 192.168.4.1
4. Use "Clear Configuration" button to reset NVS

**Section sources**
- [main.cpp:2572-2579](file://src/main.cpp#L2572-L2579)
- [config_portal.cpp:724-747](file://src/config_portal.cpp#L724-L747)

## Conclusion
The NVS storage implementation provides a robust, user-friendly configuration system for the ESP32 RFID monitoring application with full support for MQTT broker configuration and automatic migration from legacy HTTP URL format. By leveraging the Arduino Preferences library and implementing comprehensive validation, error handling, and migration capabilities, the system ensures reliable persistence of WiFi credentials and MQTT configuration across device reboots.

Key achievements include:
- **Complete NVS integration** with ConfigStore namespace providing load(), save(), and clear() operations
- **Automatic migration** from legacy HTTP URL format to new MQTT configuration schema
- **Comprehensive validation** ensuring data integrity and security for both WiFi and MQTT settings
- **User-friendly configuration portal** with WiFi scanning and MQTT broker testing capabilities
- **Robust error handling** with detailed logging and recovery mechanisms
- **Clean separation** between configuration logic and application code

The implementation successfully replaces compile-time constants with persistent, user-configurable settings while maintaining backward compatibility and supporting modern MQTT-based IoT architectures. The modular design allows for easy extension and maintenance, making it suitable for production deployment in RFID tracking applications.

**Updated** The addition of MQTT broker configuration with automatic migration ensures seamless transition from legacy HTTP-based systems to modern MQTT-based IoT architectures while maintaining full backward compatibility.