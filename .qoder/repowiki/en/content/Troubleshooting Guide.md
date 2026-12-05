# Troubleshooting Guide

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
- [server.js](file://server.js)
- [platformio.ini](file://platformio.ini)
</cite>

## Table of Contents
1. [Introduction](#introduction)
2. [System Overview](#system-overview)
3. [Diagnostic Tools and Serial Monitor](#diagnostic-tools-and-serial-monitor)
4. [Common Issues and Solutions](#common-issues-and-solutions)
5. [Hardware Troubleshooting](#hardware-troubleshooting)
6. [Network and MQTT Debugging](#network-and-mqtt-debugging)
7. [RFID Reader Communication Issues](#rfid-reader-communication-issues)
8. [Dashboard and Server Problems](#dashboard-and-server-problems)
9. [Performance Optimization](#performance-optimization)
10. [Preventive Measures and Best Practices](#preventive-measures-and-best-practices)

## Introduction

This troubleshooting guide provides comprehensive solutions for common issues encountered with the ESP32-based RFID monitoring system. The system consists of an ESP32 microcontroller connected to an EL-UHF-RMT01 RFID reader, communicating via MQTT protocol with a Node.js server that provides a real-time dashboard interface.

The guide covers hardware connectivity issues, WiFi configuration problems, MQTT broker connectivity, RFID reader communication errors, and dashboard loading problems. Each section includes step-by-step resolution procedures, diagnostic tools usage, and preventive measures to avoid common pitfalls.

## System Overview

The RFID monitoring system operates through several interconnected components:

```mermaid
graph TB
subgraph "ESP32 Device"
ESP32[ESP32 Microcontroller]
RFID[EL-UHF-RMT01 Reader]
LCD[LCD Display]
Button[Setup Button]
end
subgraph "Network Layer"
WiFi[WIFI Network]
MQTT[MQTT Broker]
end
subgraph "Server Side"
NodeJS[Node.js Server]
Dashboard[Web Dashboard]
Aedes[Aedes MQTT Broker]
end
ESP32 --> RFID
ESP32 --> LCD
ESP32 --> WiFi
WiFi --> MQTT
MQTT --> NodeJS
NodeJS --> Dashboard
NodeJS --> Aedes
Aedes --> MQTT
```

**Diagram sources**
- [main.cpp:1-50](file://src/main.cpp#L1-L50)
- [server.js:1-30](file://server.js#L1-L30)

The system has two primary modes: **Configuration Mode** (for initial setup) and **Scan Mode** (for RFID operations). Configuration is stored in NVS memory and can be modified through a web portal accessible via the device's AP hotspot.

**Section sources**
- [main.cpp:25-31](file://src/main.cpp#L25-L31)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)

## Diagnostic Tools and Serial Monitor

### Serial Monitor Setup

The system uses serial communication at 115200 baud rate for debugging and diagnostics. Configure your serial monitor with these settings:

- **Baud Rate**: 115200
- **Data Bits**: 8
- **Parity**: None
- **Stop Bits**: 1
- **Line Ending**: Both NL & CR

### Key Serial Messages

The system provides extensive logging through various message prefixes:

| Message Prefix | Purpose | Example |
|----------------|---------|---------|
| `[WIFI]` | WiFi connection status | `[WIFI] Menghubungkan ke OfficeWiFi` |
| `[MQTT]` | MQTT broker communication | `[MQTT] Terhubung ke broker` |
| `[RFID]` | RFID reader operations | `[RFID] TAG TERDETEKSI` |
| `[CMD]` | Command processing | `[CMD] seq=1 mode=multi single=0` |
| `[CONFIG]` | Configuration management | `[CONFIG] Konfigurasi tersimpan di NVS` |
| `[PORTAL]` | Web portal operations | `[PORTAL] Memindai WiFi` |
| `[STATS]` | Performance statistics | `[STATS] frame_valid=100 frame_ditolak=5` |

### Frame Debugging

Enable frame-level debugging by sending MQTT commands or modifying the `RFID_DEBUG_FRAMES` constant. When enabled, the system outputs detailed frame information including:

- Raw hex data
- Frame type and command
- Parameter length
- RSSI and PC values
- EPC data
- CRC validation results

**Section sources**
- [main.cpp:154-162](file://src/main.cpp#L154-L162)
- [main.cpp:706-843](file://src/main.cpp#L706-L843)

## Common Issues and Solutions

### Issue 1: WiFi Connection Failures

**Symptoms:**
- Device stays in configuration mode indefinitely
- Serial shows repeated WiFi connection attempts
- LCD displays "WIFI: OFFLINE"

**Diagnosis Steps:**

1. Check if the SSID exists in the environment using the portal's WiFi scan feature
2. Verify WiFi credentials are correct
3. Test network connectivity from another device

**Resolution Procedures:**

1. **Reset Configuration**: Use the reset button in the configuration portal to clear saved WiFi credentials
2. **Manual Configuration**: Enter WiFi details directly through the web portal at `http://192.168.4.1`
3. **Network Verification**: Ensure the target network allows new device connections

**Code Reference:**
```cpp
// WiFi connection logic with timeout handling
bool connectWiFi(const AppConfig& cfg) {
    // ... connection implementation with 20-second timeout
}
```

**Section sources**
- [main.cpp:2223-2282](file://src/main.cpp#L2223-L2282)
- [config_portal.cpp:381-444](file://src/config_portal.cpp#L381-L444)

### Issue 2: MQTT Broker Connectivity Issues

**Symptoms:**
- Dashboard shows "Broker Disconnected"
- No RFID data appears in the dashboard
- Serial logs show "BROKER OFFLINE" messages

**Diagnosis Steps:**

1. Verify the MQTT broker is running on the expected port (default 1883)
2. Check firewall settings allowing incoming connections
3. Confirm the ESP32 has network access to the broker

**Resolution Procedures:**

1. **Start the Server**: Ensure `node server.js` is running
2. **Port Configuration**: Verify the MQTT_PORT environment variable matches the ESP32 configuration
3. **Network Testing**: Use the portal's broker test function to validate connectivity

**Code Reference:**
```javascript
// MQTT broker startup and error handling
async function startMqttBroker() {
    const broker = await Aedes.createBroker();
    brokerServer = net.createServer(broker.handle);
    brokerServer.listen(MQTT_PORT, "0.0.0.0", () => {
        console.log("[MQTT] Broker aktif di port", MQTT_PORT);
    });
}
```

**Section sources**
- [server.js:1088-1124](file://server.js#L1088-L1124)
- [main.cpp:1169-1249](file://src/main.cpp#L1169-L1249)

### Issue 3: RFID Reader Communication Errors

**Symptoms:**
- Serial shows "PERINGATAN: modul tidak menjawab perintah 0x03"
- No RFID tags are detected despite valid WiFi/MQTT connection
- LCD shows "RFID: CHECK" instead of "READY"

**Diagnosis Steps:**

1. **Physical Connection**: Verify UART wiring between ESP32 and RFID reader
2. **Pin Mapping**: Confirm GPIO pins match the expected configuration
3. **Power Supply**: Ensure adequate power supply for the RFID reader

**Resolution Procedures:**

1. **Check Wiring**: 
   - RFID TX → ESP32 GPIO17 (RX)
   - RFID RX → ESP32 GPIO16 (TX)
   - GND → Common ground
   - VCC → 3.3V or 5V (depending on reader requirements)

2. **Verify Baud Rate**: Ensure both devices use 115200 baud, 8N1 configuration

3. **Test Reader Module**: The system automatically probes the reader during startup

**Code Reference:**
```cpp
// RFID pin mapping and initialization
#define RFID_RX 17
#define RFID_TX 16
const uint32_t RFID_BAUD = 115200;

// HardwareSerial initialization
HardwareSerial RFID(2);
RFID.setRxBufferSize(RFID_UART_RX_BUFFER);
RFID.begin(RFID_BAUD, SERIAL_8N1, RFID_RX, RFID_TX);
```

**Section sources**
- [main.cpp:60-87](file://src/main.cpp#L60-L87)
- [main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)

## Hardware Troubleshooting

### Pin Mapping Problems

**Critical Pin Assignments:**

| Component | ESP32 Pin | Function | Notes |
|-----------|-----------|----------|-------|
| RFID TX | GPIO17 | Receive data from reader | Must connect to reader TX |
| RFID RX | GPIO16 | Send commands to reader | Must connect to reader RX |
| LCD SDA | GPIO21 | I2C data line | For 16x2 LCD display |
| LCD SCL | GPIO22 | I2C clock line | For 16x2 LCD display |
| Setup Button | GPIO0 | Configuration trigger | Active low, pull-up resistor |

**Troubleshooting Steps:**

1. **Verify Connections**: Use a multimeter to check continuity between ESP32 pins and component connectors
2. **Swap RX/TX**: If communication fails, try swapping the RX and TX connections
3. **Check Voltage Levels**: Ensure all components operate at compatible voltage levels

**Section sources**
- [main.cpp:45-48](file://src/main.cpp#L45-L48)
- [main.cpp:70-71](file://src/main.cpp#L70-L71)

### Power Supply Issues

**Power Requirements:**

- **ESP32 DevKit**: 3.3V, ~80mA active, ~200mA peak
- **RFID Reader**: 3.3V-5V, depends on antenna and range
- **LCD Display**: 3.3V-5V, minimal current draw

**Symptoms of Power Issues:**

- Random resets or reboots
- WiFi connection drops
- RFID reader not responding
- Brown-out detector triggers

**Resolution:**

1. **Use External Power**: Provide stable 3.3V/5V power supply
2. **Add Capacitors**: Place 100µF capacitors near power inputs
3. **Check Current Draw**: Measure actual current consumption

**Section sources**
- [main.cpp:2531-2568](file://src/main.cpp#L2531-L2568)

### Component Failures

**Testing Individual Components:**

1. **WiFi Module**: Check antenna connection and signal strength
2. **RFID Reader**: Use the built-in probe function to verify communication
3. **LCD Display**: Verify I2C address (typically 0x27) and connections

**Diagnostic Commands:**

Send these MQTT commands to test specific functionality:
- `{"debug":true}` - Enable frame debugging
- `{"mode":"single","seq":1}` - Trigger single scan
- `{"mode":"multi","seq":2}` - Start continuous scanning

**Section sources**
- [main.cpp:2013-2177](file://src/main.cpp#L2013-L2177)

## Network and MQTT Debugging

### WiFi Network Diagnostics

**Network Status Monitoring:**

The system continuously monitors WiFi connection status and provides feedback through:
- Serial output with connection attempts
- LCD display showing connection state
- Dashboard status indicators

**Common WiFi Issues:**

1. **Authentication Failures**: Incorrect password or network restrictions
2. **Signal Strength**: Weak signal causing intermittent connections
3. **IP Conflicts**: Duplicate IP addresses on the network

**Resolution Strategies:**

1. **Static IP Assignment**: Configure static IP in router settings
2. **Signal Boosting**: Move closer to access point or use WiFi extender
3. **Network Isolation**: Create separate VLAN for IoT devices

**Section sources**
- [main.cpp:2288-2308](file://src/main.cpp#L2288-L2308)

### MQTT Protocol Debugging

**MQTT Connection States:**

The system handles various MQTT connection states:
- State -4: Timeout
- State -3: Connection lost
- State -2: TCP connection failed
- State -1: Disconnected
- State 1: Wrong protocol
- State 2: Client ID rejected
- State 3: Broker unavailable
- State 4: Username/password wrong
- State 5: Not authorized

**Debugging Techniques:**

1. **Broker Logging**: Enable verbose logging on the MQTT broker
2. **Packet Capture**: Use Wireshark to capture MQTT traffic
3. **Client Testing**: Test MQTT client independently before integrating

**Code Reference:**
```cpp
// MQTT connection with retry logic
void mqttLoop() {
    if (mqtt.connected()) {
        mqtt.loop();
        return;
    }
    
    if (millis() - lastMqttAttempt < MQTT_RETRY_INTERVAL) {
        return;
    }
    
    lastMqttAttempt = millis();
    mqttConnect();
}
```

**Section sources**
- [main.cpp:1251-1275](file://src/main.cpp#L1251-L1275)
- [config_portal.cpp:517-532](file://src/config_portal.cpp#L517-L532)

## RFID Reader Communication Issues

### Frame Validation Errors

**Frame Structure:**

The EL-UHF-RMT01 reader uses a specific frame format:
- Header: 0xBB
- Type: 0x00 (command), 0x01 (response), 0x02 (notification)
- Command: Specific operation code
- Parameter Length: 2 bytes
- Parameters: Variable length data
- CRC: 1 byte checksum
- End: 0x7E

**Common Validation Failures:**

| Error Code | Description | Solution |
|------------|-------------|----------|
| FRAME_BAD_END_BYTE | Missing or incorrect end byte | Check wiring and baud rate |
| FRAME_BAD_FRAME_CHECKSUM | CRC mismatch | Verify data integrity |
| FRAME_TOO_SHORT | Incomplete frame | Increase buffer size |
| FRAME_NOT_INVENTORY | Wrong frame type | Check reader mode |
| FRAME_EPC_LENGTH_INVALID | Invalid EPC length | Verify tag compatibility |
| FRAME_TAG_CRC_MISMATCH | Tag CRC error | Check tag quality |

**Buffer Management:**

The system uses a 300-byte buffer with intelligent parsing to handle high-frequency RFID notifications:

```cpp
#define BUFFER_SIZE 300
uint8_t frameBuffer[BUFFER_SIZE];
size_t bufferLength = 0;

// Drain limit prevents main loop blocking
const size_t RFID_DRAIN_LIMIT = 512;
```

**Section sources**
- [main.cpp:341-344](file://src/main.cpp#L341-L344)
- [main.cpp:1787-1898](file://src/main.cpp#L1787-L1898)

### Inventory Mode Issues

**Single vs Multi Scan Modes:**

1. **Single Scan**: One-time inventory request, useful for spot checking
2. **Multi Scan**: Continuous notification stream, requires stop command

**Mode Switching Problems:**

If the reader gets stuck in multi-scan mode:
1. Send stop command explicitly
2. Clear the UART buffer
3. Reset the scan state

**Code Reference:**
```cpp
void applyServerCommand(const String& mode, bool single, uint32_t seq) {
    if (mode == "multi") {
        serverScanMode = SCAN_MULTI;
        if (!alreadyMulti) {
            startMultiInventory();
        }
    } else {
        serverScanMode = SCAN_IDLE;
        if (wasMulti) {
            stopMultiInventory();
            bufferLength = 0;
        }
    }
}
```

**Section sources**
- [main.cpp:1294-1345](file://src/main.cpp#L1294-L1345)

## Dashboard and Server Problems

### Server Startup Issues

**Common Server Problems:**

1. **Port Conflicts**: Port 3000 or 1883 already in use
2. **Missing Dependencies**: npm packages not installed
3. **Permission Issues**: Cannot bind to privileged ports

**Resolution Steps:**

1. **Check Ports**: `netstat -an | grep :3000` and `netstat -an | grep :1883`
2. **Install Dependencies**: `npm install`
3. **Run as Root**: Use sudo if binding to port 1883

**Code Reference:**
```javascript
// Server startup with error handling
const PORT = Number(process.env.PORT) || 3000;
const MQTT_PORT = Number(process.env.MQTT_PORT) || 1883;

server.listen(PORT, "0.0.0.0", () => {
    console.log("RSV RFID SERVER");
    console.log("Dashboard      : http://localhost:" + PORT);
    console.log("MQTT broker    : mqtt://<ip-komputer>:" + MQTT_PORT);
});
```

**Section sources**
- [server.js:10-23](file://server.js#L10-L23)
- [server.js:1377-1389](file://server.js#L1377-L1389)

### Dashboard Loading Problems

**Frontend Issues:**

1. **CORS Errors**: Browser security blocking API calls
2. **EventSource Connection**: SSE stream not establishing
3. **JSON Parsing**: Malformed data from ESP32

**Troubleshooting Steps:**

1. **Browser Console**: Check for JavaScript errors
2. **Network Tab**: Inspect HTTP requests and responses
3. **API Endpoints**: Test `/api/data` endpoint directly

**Real-time Updates:**

The dashboard uses Server-Sent Events (SSE) for real-time updates:
- Automatic reconnection on failure
- Fallback polling every few seconds
- Efficient JSON payload compression

**Section sources**
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:544-561](file://server.js#L544-L561)

## Performance Optimization

### Memory Management

**Critical Memory Considerations:**

1. **String Allocation**: Minimize dynamic string creation in hot loops
2. **Buffer Sizes**: Optimize RFID buffer for expected data rates
3. **JSON Payloads**: Keep telemetry payloads under 768 bytes

**Optimization Techniques:**

```cpp
// Pre-allocate buffers where possible
char rssiText[3];
char pcText[5];
snprintf(rssiText, sizeof(rssiText), "%02X", info.rssi);
snprintf(pcText, sizeof(pcText), "%04X", (unsigned int)info.pc);
```

### Processing Efficiency

**Main Loop Optimization:**

The system prioritizes critical operations in this order:
1. RFID data reading (highest priority)
2. LCD updates (throttled to 3-second intervals)
3. Heartbeat transmission (5-second intervals)
4. MQTT message processing
5. WiFi connection checks (5-second intervals)

**Statistics and Monitoring:**

```cpp
// Periodic statistics logging
if (millis() - lastStatsLog >= RFID_STATS_INTERVAL) {
    Serial.printf("[STATS] frame_valid=%lu frame_ditolak=%lu "
                  "parser_ditolak=%lu tag_unik=%u tag_terkirim=%lu\n",
                  frameAcceptedTotal, frameRejectedTotal,
                  parserRejectedTotal, epcHistoryCount, counter);
}
```

**Section sources**
- [main.cpp:2679-2697](file://src/main.cpp#L2679-L2697)

## Preventive Measures and Best Practices

### Configuration Management

**Best Practices:**

1. **Validate Input**: Always validate user input before saving to NVS
2. **Backup Config**: Maintain backup of working configurations
3. **Version Control**: Track configuration changes over time

**Configuration Validation:**

```cpp
bool AppConfig::isValid() const {
    if (ssid.length() == 0 || ssid.length() > CONFIG_MAX_SSID) {
        return false;
    }
    if (!isValidHost(mqttHost)) {
        return false;
    }
    // Additional validation rules...
    return isValidTopicBase(topicBase);
}
```

**Section sources**
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)

### Error Handling Strategies

**Robust Error Recovery:**

1. **Graceful Degradation**: Continue operating with reduced functionality
2. **State Restoration**: Save and restore operational state
3. **User Feedback**: Provide clear error messages and recovery steps

**Retry Logic:**

Implement exponential backoff for network operations:
- Initial delay: 1 second
- Maximum delay: 60 seconds
- Jitter: Random variation to prevent thundering herd

### Security Considerations

**Security Best Practices:**

1. **Input Sanitization**: Validate all user inputs
2. **Access Control**: Restrict configuration portal access
3. **Secure Defaults**: Use secure default configurations

**Network Security:**

- Use WPA2 encryption for WiFi
- Implement MQTT authentication when possible
- Validate all incoming MQTT messages

### Maintenance Procedures

**Regular Maintenance Tasks:**

1. **Log Rotation**: Manage serial log output volume
2. **Memory Monitoring**: Track heap usage and fragmentation
3. **Performance Profiling**: Identify bottlenecks regularly

**Update Procedures:**

1. **Firmware Updates**: Use OTA updates when available
2. **Configuration Migration**: Handle config format changes gracefully
3. **Backward Compatibility**: Support older device versions

**Section sources**
- [app_config.cpp:230-255](file://src/app_config.cpp#L230-L255)

This troubleshooting guide provides comprehensive coverage of the most common issues encountered with the ESP32 RFID monitoring system. By following these diagnostic procedures and implementing the recommended solutions, users can effectively resolve problems and maintain optimal system performance.