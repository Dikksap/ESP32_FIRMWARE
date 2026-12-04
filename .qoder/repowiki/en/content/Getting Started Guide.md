# Getting Started Guide

<cite>
**Referenced Files in This Document**
- [platformio.ini](file://platformio.ini)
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
This guide helps you set up and run the ESP32 RFID system that integrates an EL-UHF-RMT01 UHF RFID reader, an I2C 16x2 LCD display, and WiFi connectivity to send tag data to a server. You will learn the hardware requirements, development environment setup with PlatformIO and Arduino framework for ESP32, installation steps including library dependencies, initial flashing and configuration, and basic connectivity testing. Troubleshooting tips are included for common issues such as serial communication problems, WiFi connection failures, and LCD initialization errors.

## Project Structure
The project is a small Arduino-based firmware for ESP32:
- platformio.ini defines the target board, framework, upload/monitor speeds, and required libraries.
- src/main.cpp contains all application logic: WiFi, HTTP client, I2C LCD, UART RFID parsing, and periodic scanning and heartbeat.

```mermaid
graph TB
A["platformio.ini"] --> B["ESP32 Build Config"]
C["src/main.cpp"] --> D["WiFi + HTTP Client"]
C --> E["I2C LCD (LiquidCrystal_I2C)"]
C --> F["UART2 RFID (EL-UHF-RMT01)"]
D --> G["Server API"]
E --> H["16x2 I2C Display"]
F --> I["RFID Tags"]
```

**Diagram sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

**Section sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Core Components
- ESP32 Development Board: Runs the firmware and provides WiFi and multiple UARTs.
- EL-UHF-RMT01 RFID Reader: Communicates over UART at 115200 baud; uses a custom frame format with header 0xBB and end byte 0x7E.
- I2C LCD Display (16x2): Uses LiquidCrystal_I2C library on SDA/SCL pins.
- Push Button: Optional input for future features; not used in current firmware.
- Wiring Components: Jumper wires, breadboard, USB cable for power and programming.

Key pin mappings defined in firmware:
- I2C LCD: SDA = GPIO21, SCL = GPIO22
- RFID UART2: RX = GPIO17, TX = GPIO16

**Section sources**
- [main.cpp:23-26](file://src/main.cpp#L23-L26)
- [main.cpp:37-40](file://src/main.cpp#L37-L40)

## Architecture Overview
The firmware initializes serial, LCD, and RFID UART, connects to WiFi, then periodically scans for tags and sends results to a remote server via HTTP POST. The LCD cycles through status pages showing WiFi state, IP address, RFID readiness, last tag info, RSSI/PC, server status, and HTTP response code.

```mermaid
sequenceDiagram
participant MCU as "ESP32"
participant LCD as "I2C LCD"
participant RFID as "EL-UHF-RMT01"
participant WIFI as "WiFi"
participant SERVER as "HTTP Server"
MCU->>LCD : Initialize I2C and backlight
MCU->>WIFI : Connect to SSID/password
MCU->>RFID : Begin UART2 @ 115200
loop Every SCAN_INTERVAL
MCU->>RFID : Send Single Inventory (0x22)
RFID-->>MCU : Frame with EPC/RSSI/PC
MCU->>SERVER : POST JSON payload
SERVER-->>MCU : HTTP Response Code
MCU->>LCD : Update status page
end
```

**Diagram sources**
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:715-727](file://src/main.cpp#L715-L727)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)
- [main.cpp:160-268](file://src/main.cpp#L160-L268)

## Detailed Component Analysis

### Hardware Requirements and Wiring
- ESP32 development board (e.g., ESP32-DevKitC or similar)
- EL-UHF-RMT01 UHF RFID reader module
- I2C 16x2 LCD with backpack (default address 0x27)
- Push button (optional)
- Breadboard and jumper wires
- USB cable for programming and power

Wiring connections:
- I2C LCD:
  - VCC → 3.3V
  - GND → GND
  - SDA → GPIO21
  - SCL → GPIO22
- RFID Reader (UART2):
  - VCC → 3.3V
  - GND → GND
  - TX → ESP32 GPIO17 (RFID_RX)
  - RX → ESP32 GPIO16 (RFID_TX)
- Push Button (optional):
  - Connect one side to a GPIO and the other to GND with a pull-up resistor if needed.

Notes:
- Ensure correct polarity and voltage levels.
- Use a stable 3.3V supply for both LCD and RFID reader.

**Section sources**
- [main.cpp:23-26](file://src/main.cpp#L23-L26)
- [main.cpp:37-40](file://src/main.cpp#L37-L40)

### Development Environment Setup (PlatformIO + Arduino)
- Install PlatformIO IDE (VS Code extension or standalone).
- Create a new project targeting ESP32 with Arduino framework.
- Configure platformio.ini with:
  - platform = espressif32
  - board = esp32dev
  - framework = arduino
  - monitor_speed = 115200
  - upload_speed = 921600
  - lib_deps = marcoschwartz/LiquidCrystal_I2C@^1.1.4

Build and monitor:
- Build the project using PlatformIO build command.
- Upload firmware to ESP32 using PlatformIO upload command.
- Open Serial Monitor at 115200 baud to view logs.

Library dependency:
- LiquidCrystal_I2C ^1.1.4 is automatically resolved by PlatformIO.

**Section sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)

### Initial Setup Procedures
First-time flashing:
- Connect ESP32 via USB.
- Select the correct COM port in PlatformIO.
- Build and upload the firmware.
- Open Serial Monitor at 115200 baud.

Default configuration mode activation:
- The firmware uses hardcoded WiFi credentials and server URL. To change them, edit the constants in the source file before building.
- After flashing, the device attempts to connect to WiFi and prints its IP address when connected.

Basic connectivity testing:
- Verify LCD shows “RSV RFID SYSTEM” and cycling status pages.
- Confirm Serial Monitor shows “[WIFI] Terhubung” and the ESP32 IP address.
- Place an RFID tag near the reader; observe tag detection logs and HTTP POST attempts.
- Check server logs for incoming JSON payloads containing device info, counter, EPC, RSSI, PC, and raw frame.

Initial sequence:
- Serial starts at 115200.
- LCD initializes and displays startup text.
- RFID UART2 begins at 115200.
- WiFi connects to configured SSID/password.
- Periodic scan requests are sent to RFID reader.
- Heartbeat messages are sent every HEARTBEAT_INTERVAL when connected.

**Section sources**
- [main.cpp:805-848](file://src/main.cpp#L805-L848)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:854-894](file://src/main.cpp#L854-L894)

### RFID Communication Flow
The firmware sends a single inventory command (0x22) to the RFID reader at regular intervals. Responses are parsed into frames with header 0xBB and end byte 0x7E. Valid frames include RSSI, PC, and EPC fields. Detected tags trigger an HTTP POST to the configured server URL.

```mermaid
flowchart TD
Start(["Start Loop"]) --> ReadRFID["Read bytes from UART2"]
ReadRFID --> ParseBuffer{"Frame complete?"}
ParseBuffer --> |No| WaitMore["Wait for more bytes"]
ParseBuffer --> |Yes| ValidateHeader["Validate header 0xBB and end 0x7E"]
ValidateHeader --> CRCCheck{"CRC valid?"}
CRCCheck --> |No| Discard["Discard and shift buffer"]
CRCCheck --> |Yes| ProcessFrame["Extract RSSI, PC, EPC"]
ProcessFrame --> SendHTTP["POST JSON to server"]
SendHTTP --> UpdateLCD["Update LCD status pages"]
UpdateLCD --> NextScan["Schedule next scan"]
NextScan --> Start
```

**Diagram sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

**Section sources**
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:372-555](file://src/main.cpp#L372-L555)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Dependency Analysis
External dependencies:
- LiquidCrystal_I2C ^1.1.4 for I2C LCD control.
- Arduino core for ESP32 providing WiFi and HTTPClient.

Internal dependencies:
- main.cpp depends on:
  - WiFi and HTTPClient for network operations
  - Wire and LiquidCrystal_I2C for LCD
  - HardwareSerial for RFID UART2

```mermaid
graph LR
PIO["platformio.ini"] --> Lib["LiquidCrystal_I2C ^1.1.4"]
Main["src/main.cpp"] --> WiFi["WiFi + HTTPClient"]
Main --> LCD["LiquidCrystal_I2C"]
Main --> UART["HardwareSerial (UART2)"]
WiFi --> Server["Remote HTTP Server"]
LCD --> Display["16x2 I2C LCD"]
UART --> RFID["EL-UHF-RMT01"]
```

**Diagram sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

**Section sources**
- [platformio.ini:1-13](file://platformio.ini#L1-L13)
- [main.cpp:1-894](file://src/main.cpp#L1-L894)

## Performance Considerations
- Scan interval: Adjust SCAN_INTERVAL to balance tag throughput and CPU usage.
- Heartbeat interval: Tune HEARTBEAT_INTERVAL to reduce unnecessary network traffic.
- WiFi reconnection: checkWiFi() attempts reconnect only after disconnection; ensure router availability.
- Buffer size: BUFFER_SIZE limits maximum frame length; increase if larger frames are expected.
- LCD update throttling: LCD_INTERVAL prevents excessive refreshes.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:

- Serial communication problems:
  - Symptom: No output in Serial Monitor or garbled text.
  - Resolution: Ensure monitor speed matches 115200 baud and correct COM port is selected. Verify UART wiring between ESP32 and RFID reader.

- WiFi connection failures:
  - Symptom: Device does not print IP or stays offline.
  - Resolution: Verify SSID and password in the source file. Ensure router is reachable. Check antenna placement and signal strength. Observe “[WIFI] Belum berhasil terhubung” message and retry.

- LCD initialization errors:
  - Symptom: Blank screen or no text.
  - Resolution: Confirm I2C address is 0x27 and SDA/SCL pins match GPIO21/GPIO22. Ensure proper power and wiring. Reinitialize by resetting the device.

- RFID parser errors:
  - Symptom: “[PARSER] End byte salah” or “[PARSER] CRC salah”.
  - Resolution: Check UART wiring and baud rate. Ensure RFID reader is powered and responding. Inspect raw hex logs for malformed frames.

- HTTP server errors:
  - Symptom: “[HTTP] Gagal” or server error codes.
  - Resolution: Verify SERVER_URL and network connectivity. Check server logs for accepted payloads. Ensure Content-Type is application/json.

- Tag detection issues:
  - Symptom: No tags detected despite proximity.
  - Resolution: Confirm RFID reader is ready and receiving commands. Increase SCAN_INTERVAL temporarily. Validate frame parsing and CRC checks.

**Section sources**
- [main.cpp:136-154](file://src/main.cpp#L136-L154)
- [main.cpp:583-673](file://src/main.cpp#L583-L673)
- [main.cpp:733-773](file://src/main.cpp#L733-L773)
- [main.cpp:274-353](file://src/main.cpp#L274-L353)

## Conclusion
You now have the hardware requirements, development environment setup, installation steps, initial flashing and configuration, and basic connectivity testing procedures for the ESP32 RFID system. Use the troubleshooting guide to resolve common issues and adjust timing parameters for optimal performance. For advanced customization, modify WiFi credentials, server URL, and timing constants in the source file before building and uploading.