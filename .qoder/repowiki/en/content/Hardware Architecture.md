# Hardware Architecture

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [platformio.ini](file://platformio.ini)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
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
This document describes the hardware architecture for the RSV RFID Monitoring System built on an ESP32 development board. It focuses on:
- ESP32 pin mapping for UART2 and I2C
- EL-UHF-RMT01 UHF RFID reader connection, baud rate, and protocol frame format
- 16x2 LCD display integration using LiquidCrystal_I2C with I2C address 0x27
- Button input handling to enter configuration mode
- Power considerations, wiring guidance, and hardware testing procedures

The firmware uses Arduino framework on ESP-IDF platform via PlatformIO, integrates MQTT telemetry, and provides a local configuration portal when no valid WiFi credentials are stored.

## Project Structure
The project contains application source files under `src/`, build configuration in `platformio.ini`, and helper scripts. The main firmware file implements system initialization, RFID parsing, MQTT communication, LCD updates, and button handling.

```mermaid
graph TB
A["ESP32 DevKit<br/>GPIOs"] --> B["UART2 RX/TX<br/>RFID Reader"]
A --> C["I2C SDA/SCL<br/>LCD Display"]
A --> D["BOOT Button<br/>GPIO0"]
A --> E["WiFi + MQTT<br/>PubSubClient"]
A --> F["NVS Config<br/>AppConfig"]
B --> G["EL-UHF-RMT01<br/>115200 bps"]
C --> H["16x2 LCD<br/>I2C 0x27"]
D --> I["Configuration Mode<br/>Hold 3 seconds"]
E --> J["MQTT Broker"]
F --> K["SSID / Password / MQTT Host"]
```

**Diagram sources**
- [main.cpp:32-76](file://src/main.cpp#L32-L76)
- [main.cpp:45-48](file://src/main.cpp#L45-L48)
- [main.cpp:2531-2568](file://src/main.cpp#L2531-L2568)
- [platformio.ini:1-11](file://platformio.ini#L1-L11)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)

## Core Components
- ESP32 microcontroller running Arduino framework
- EL-UHF-RMT01 UHF RFID reader over UART2
- 16x2 I2C LCD display (address 0x27)
- BOOT button on GPIO0 for entering configuration mode
- WiFi and MQTT client for telemetry and remote control
- NVS-backed configuration storage

Key responsibilities:
- Initialize UART2 at 115200 bps for RFID communication
- Initialize I2C bus and LCD
- Parse RFID inventory frames, validate CRC, filter duplicates
- Publish telemetry to MQTT broker
- Cycle LCD pages showing status, IP, tag count, last EPC, RSSI, PC, server status, scan mode
- Enter configuration mode by holding the BOOT button for 3 seconds

**Section sources**
- [main.cpp:32-76](file://src/main.cpp#L32-L76)
- [main.cpp:45-48](file://src/main.cpp#L45-L48)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [main.cpp:2531-2568](file://src/main.cpp#L2531-L2568)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)

## Architecture Overview
The system boots into either configuration mode or scan mode based on stored credentials. In scan mode, it connects to WiFi, optionally connects to an MQTT broker, initializes the RFID reader, and continuously parses inventory notifications. Valid tags are published as telemetry and shown on the LCD.

```mermaid
sequenceDiagram
participant Boot as "ESP32 Boot"
participant Serial as "Serial Monitor"
participant LCD as "LCD I2C"
participant RFID as "UART2 RFID"
participant WiFi as "WiFi"
participant MQTT as "MQTT Broker"
Boot->>Serial : "Initialize serial 115200"
Boot->>LCD : "Wire.begin(SDA,SCL), init, backlight"
Boot->>RFID : "setRxBufferSize(2048), begin(115200, 8N1)"
Boot->>RFID : "probeReaderModule()"
alt Valid config and WiFi connected
Boot->>WiFi : "connect(config.ssid, config.wifiPassword)"
WiFi-->>Boot : "connected"
Boot->>MQTT : "connect(host,port,deviceId)"
MQTT-->>Boot : "connected"
loop Main loop
Boot->>RFID : "readRFID()"
RFID-->>Boot : "inventory notification"
Boot->>Boot : "validateInventoryFrame()"
Boot->>MQTT : "publish telemetry"
Boot->>LCD : "updateLCD() every 3s"
end
else No valid config
Boot->>LCD : "show AP IP"
Boot->>Boot : "enterConfigMode()"
end
```

**Diagram sources**
- [main.cpp:2531-2568](file://src/main.cpp#L2531-L2568)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [main.cpp:1052-1153](file://src/main.cpp#L1052-L1153)

## Detailed Component Analysis

### ESP32 Pin Mapping
- UART2 for RFID:
  - RX: GPIO17 (receives from RFID TX)
  - TX: GPIO16 (sends commands to RFID RX)
  - Baud: 115200, 8N1
- I2C for LCD:
  - SDA: GPIO21
  - SCL: GPIO22
  - Address: 0x27
- Button:
  - BOOT: GPIO0, internal pull-up, held for 3 seconds to enter configuration mode

These mappings are defined in the firmware and used during initialization.

```mermaid
flowchart TD
Start(["System Init"]) --> UART["Init UART2<br/>RX=GPIO17, TX=GPIO16<br/>115200 8N1"]
Start --> I2C["Init I2C<br/>SDA=GPIO21, SCL=GPIO22"]
Start --> BTN["Setup Button<br/>GPIO0 INPUT_PULLUP"]
UART --> Probe["Probe RFID Module"]
I2C --> LCD["Init LCD 16x2 @ 0x27"]
BTN --> Check["Check Setup Button"]
Probe --> Ready{"Reader OK?"}
Ready --> |Yes| Scan["Scan Mode"]
Ready --> |No| Config["Config Mode"]
```

**Diagram sources**
- [main.cpp:32-76](file://src/main.cpp#L32-L76)
- [main.cpp:45-48](file://src/main.cpp#L45-L48)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [main.cpp:2531-2568](file://src/main.cpp#L2531-L2568)

**Section sources**
- [main.cpp:32-76](file://src/main.cpp#L32-L76)
- [main.cpp:45-48](file://src/main.cpp#L45-L48)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)
- [main.cpp:2531-2568](file://src/main.cpp#L2531-L2568)

### RFID Reader Connection Specifications
- Module: EL-UHF-RMT01
- Interface: UART2 on ESP32
- Wiring:
  - Reader TX → ESP32 GPIO17
  - Reader RX → ESP32 GPIO16
  - VCC and GND per module datasheet
- Communication:
  - Baud rate: 115200
  - Data format: 8N1
  - Protocol frame structure: Header | Type | CMD | Parameter Length(2) | Parameter | Frame CRC | End
  - Header: 0xBB
  - End byte: 0x7E
  - Types: host command (0x00), response (0x01), notification (0x02)
  - Commands: inventory (0x22), multi-inventory (0x27), stop-multi (0x28), error (0xFF)
  - Error code for no tag: 0x15
- Buffering:
  - Hardware RX buffer set to 2048 bytes before begin()
  - Drain limit per read call to keep loop responsive

```mermaid
flowchart TD
FrameStart["Header 0xBB"] --> Type["Type: 0x00/0x01/0x02"]
Type --> Cmd["CMD: 0x22/0x27/0x28/0xFF"]
Cmd --> PL["Parameter Length (2 bytes)"]
PL --> Param["Parameter Bytes"]
Param --> CRC["Frame CRC (1 byte)"]
CRC --> End["End Byte 0x7E"]
```

**Diagram sources**
- [main.cpp:88-110](file://src/main.cpp#L88-L110)
- [main.cpp:117-148](file://src/main.cpp#L117-L148)

**Section sources**
- [main.cpp:56-110](file://src/main.cpp#L56-L110)
- [main.cpp:117-148](file://src/main.cpp#L117-L148)
- [main.cpp:2545-2568](file://src/main.cpp#L2545-L2568)

### LCD Display Integration
- Library: LiquidCrystal_I2C
- I2C address: 0x27
- Size: 16x2
- Initialization:
  - Wire.begin(LCD_SDA, LCD_SCL)
  - lcd.init(), lcd.backlight(), clear
- Update cycle:
  - Every 3 seconds
  - Pages include system title, WiFi status, IP address, RFID readiness and tag count, last EPC, RSSI and PC, server status, MQTT broker status, and scan mode

```mermaid
classDiagram
class LCD {
+init()
+backlight()
+clear()
+setCursor(col,row)
+print(text)
}
class I2CBus {
+begin(sda,scl)
}
LCD --> I2CBus : "uses"
```

**Diagram sources**
- [main.cpp:45-48](file://src/main.cpp#L45-L48)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)

**Section sources**
- [main.cpp:45-48](file://src/main.cpp#L45-L48)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)

### Button Input Handling
- Button: BOOT on GPIO0
- Configuration:
  - pinMode(BUTTON_PIN, INPUT_PULLUP)
  - Debounce logic ignores short presses
  - Hold time: 3000 ms
- Behavior:
  - When held for 3 seconds in scan mode, enters configuration mode
  - Logs button events to Serial

```mermaid
flowchart TD
Read["Read GPIO0"] --> Pressed{"Pressed?"}
Pressed --> |No| Reset["Reset hold state"]
Pressed --> |Yes| StartHold["Record start time"]
StartHold --> StillHeld{"Still pressed?"}
StillHeld --> |No| Ignore["Ignore short press"]
StillHeld --> |Yes| Duration{"Elapsed >= 3s?"}
Duration --> |No| Wait["Wait"]
Duration --> |Yes| Enter["Enter Config Mode"]
```

**Diagram sources**
- [main.cpp:32-39](file://src/main.cpp#L32-L39)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)

**Section sources**
- [main.cpp:32-39](file://src/main.cpp#L32-L39)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)

### Power Requirements
- ESP32 devkit typically powered via USB or VIN; ensure stable 3.3V rail for peripherals
- EL-UHF-RMT01 requires its own supply per module datasheet; connect VCC and GND appropriately
- Avoid sharing noisy power lines between RF and digital components
- Use decoupling capacitors near ESP32 and RFID module if building custom PCB

[No sources needed since this section provides general guidance]

### Circuit Diagrams
Conceptual wiring overview:

```mermaid
graph TB
ESP["ESP32 DevKit"]
RFID["EL-UHF-RMT01"]
LCD["16x2 LCD I2C 0x27"]
BTN["BOOT Button GPIO0"]
ESP --> |TX GPIO16| RFID
ESP --> |RX GPIO17| RFID
ESP --> |SDA GPIO21| LCD
ESP --> |SCL GPIO22| LCD
ESP --> |GPIO0| BTN
ESP --> |GND| RFID
ESP --> |GND| LCD
RFID --> |VCC| PWR["Power Supply"]
LCD --> |VCC| PWR
```

[No sources needed since this diagram shows conceptual wiring, not actual code structure]

### Hardware Testing Procedures
- Verify UART wiring:
  - Ensure reader TX → GPIO17 and reader RX → GPIO16
  - Confirm 115200 bps and 8N1 settings
- Probe reader module:
  - On boot, firmware probes the reader and reports path status
- Validate frames:
  - Enable debug frames via MQTT payload {"debug":true}
  - Observe raw frame dump and validation verdicts in Serial Monitor
- Test LCD:
  - Confirm I2C address 0x27 and pages update every 3 seconds
- Test button:
  - Hold BOOT for 3 seconds to enter configuration mode
- MQTT connectivity:
  - Ensure WiFi and broker settings are correct
  - Check telemetry topic and heartbeat messages

**Section sources**
- [main.cpp:2545-2568](file://src/main.cpp#L2545-L2568)
- [main.cpp:1383-1394](file://src/main.cpp#L1383-L1394)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)

## Dependency Analysis
The firmware depends on:
- Arduino core and ESP32 WiFi
- PubSubClient for MQTT
- LiquidCrystal_I2C for display
- ArduinoJson for payload serialization
- Preferences for NVS storage

```mermaid
graph LR
Main["main.cpp"] --> WiFi["WiFi"]
Main --> MQTT["PubSubClient"]
Main --> LCDLib["LiquidCrystal_I2C"]
Main --> JSON["ArduinoJson"]
Main --> Pref["Preferences"]
Main --> AppConfig["app_config.h/.cpp"]
```

**Diagram sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [platformio.ini:7-11](file://platformio.ini#L7-L11)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)

**Section sources**
- [main.cpp:1-12](file://src/main.cpp#L1-L12)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:1-270](file://src/app_config.cpp#L1-L270)

## Performance Considerations
- Increase UART RX buffer to prevent dropped bytes during high-frequency notifications
- Limit bytes drained per read call to keep loop responsive for MQTT and LCD updates
- Throttle debug frame dumps to avoid blocking the main loop
- Use duplicate EPC filtering to reduce redundant MQTT publishes
- Periodic LCD updates minimize flicker and CPU usage

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and checks:
- No RFID data:
  - Verify UART wiring and baud rate
  - Check probe result and Serial logs
  - Enable debug frames to inspect raw frames and validation verdicts
- Invalid frames:
  - Inspect parameter length, EPC length, PC field, and tag CRC mismatches
- LCD not responding:
  - Confirm I2C address 0x27 and SDA/SCL pins
  - Ensure Wire.begin is called before lcd.init
- Button not entering config mode:
  - Confirm GPIO0 is configured as INPUT_PULLUP
  - Ensure hold time is at least 3 seconds
- MQTT failures:
  - Check WiFi connection and broker host/port
  - Review publish errors and offline logs

**Section sources**
- [main.cpp:1383-1394](file://src/main.cpp#L1383-L1394)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)
- [main.cpp:2475-2525](file://src/main.cpp#L2475-L2525)

## Conclusion
The RSV RFID Monitoring System integrates an ESP32 with an EL-UHF-RMT01 reader and a 16x2 I2C LCD. Correct pin mapping, baud rate configuration, and frame validation are essential for reliable operation. The system supports configuration via a local portal triggered by a long-press on the BOOT button and publishes validated tag telemetry to an MQTT broker. Proper power and wiring practices, along with the provided testing steps, help ensure robust deployment.