# LCD Display System

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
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
This document explains the I2C LCD display system integrated with an ESP32-based RFID monitoring application. It covers LiquidCrystal_I2C library integration, I2C bus configuration, display addressing, page management for switching between different display modes (connection status, RFID activity, and configuration information), update mechanisms (refresh intervals, screen clearing, cursor positioning), and status information shown on the display (WiFi state, MQTT connectivity, RFID reader status, and current scan mode). It also includes power management considerations, brightness optimization guidance, and troubleshooting common I2C communication issues.

## Project Structure
The LCD functionality is implemented within the main sketch file alongside RFID, WiFi, and MQTT logic. Configuration structures are defined in separate header and source files.

```mermaid
graph TB
A["main.cpp<br/>LCD init/update, pages, loop"] --> B["LiquidCrystal_I2C<br/>I2C 0x27, 16x2"]
A --> C["Wire.h<br/>SDA=GPIO21, SCL=GPIO22"]
A --> D["WiFi.h<br/>Connection status"]
A --> E["PubSubClient.h<br/>MQTT connected()"]
A --> F["app_config.h/.cpp<br/>Config structure & NVS"]
```

**Diagram sources**
- [main.cpp:45-54](file://src/main.cpp#L45-L54)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

**Section sources**
- [main.cpp:45-54](file://src/main.cpp#L45-L54)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

## Core Components
- I2C Bus and Addressing
  - SDA and SCL pins are configured via Wire.begin using GPIO21 and GPIO22.
  - The LCD instance uses address 0x27 with a 16x2 character matrix.
- Initialization
  - initLCD sets up Wire, initializes the LCD, enables backlight, clears the screen, shows startup text, and waits briefly before clearing again.
- Update Mechanism
  - updateLCD enforces a refresh interval (every 3000 ms), clears the screen each cycle, and cycles through multiple pages using lcd.setCursor to position text.
- Page Management
  - Normal operation has eight pages showing system status, IP address, RFID readiness and tag count, last EPC, RSSI/PC values, server status, MQTT broker status, and scan mode.
  - Configuration mode has three pages showing setup SSID, hotspot IP, and instructions to open a browser.

**Section sources**
- [main.cpp:45-54](file://src/main.cpp#L45-L54)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [main.cpp:2421-2469](file://src/main.cpp#L2421-L2469)

## Architecture Overview
The LCD subsystem integrates with the main control flow to provide periodic status updates while sharing the I2C bus with other peripherals.

```mermaid
sequenceDiagram
participant Main as "main.cpp loop"
participant LCD as "initLCD/updateLCD"
participant Wire as "Wire I2C"
participant LcdLib as "LiquidCrystal_I2C"
participant WiFi as "WiFi.status()"
participant MQTT as "PubSubClient.connected()"
Main->>LCD : initLCD()
LCD->>Wire : begin(SDA,SCL)
LCD->>LcdLib : init(), backlight(), clear()
Note over LCD,LcdLib : Startup message displayed briefly
loop Every 3s
Main->>LCD : updateLCD()
LCD->>LcdLib : clear()
LCD->>WiFi : check connection
LCD->>MQTT : check broker connection
LCD->>LcdLib : setCursor(row,col), print(text)
LCD->>LcdLib : advance to next page
end
```

**Diagram sources**
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)

## Detailed Component Analysis

### I2C Bus Configuration and Display Addressing
- Pins: SDA = GPIO21, SCL = GPIO22.
- Address: 0x27.
- Matrix: 16 columns x 2 rows.
- Initialization sequence:
  - Wire.begin(LCD_SDA, LCD_SCL)
  - lcd.init()
  - lcd.backlight()
  - lcd.clear()
  - Show startup text and delay, then clear again.

These steps ensure the I2C bus is ready and the LCD is initialized before any further operations.

**Section sources**
- [main.cpp:45-54](file://src/main.cpp#L45-L54)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)

### Page Management System
- Two independent page counters:
  - lcdPage for normal operation (8 pages).
  - configLcdPage for configuration mode (3 pages).
- Each update function:
  - Checks elapsed time against LCD_INTERVAL.
  - Clears the screen.
  - Uses switch-case to render content per page.
  - Increments the page counter and wraps around at the maximum.

Pages include:
- System title and WiFi status.
- ESP32 IP address or “Not Connected”.
- RFID readiness and tag count.
- Last EPC (truncated to fit 16 chars).
- RSSI and PC values.
- Server status string.
- MQTT broker status (WIFI OFFLINE / CONNECTED / DISCONNECTED).
- Scan mode (SINGLE / MULTI SCAN / IDLE).

Configuration pages include:
- SETUP MODE with AP SSID.
- HOTSPOT IP.
- Instructions to open a browser with AP IP.

**Section sources**
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [main.cpp:2421-2469](file://src/main.cpp#L2421-L2469)

### Update Mechanisms: Refresh Interval, Screen Clearing, Cursor Positioning
- Refresh interval:
  - Controlled by LCD_INTERVAL (3000 ms).
  - updateLCD and updateConfigLCD both gate updates based on millis() difference from lastLCDUpdate.
- Screen clearing:
  - lcd.clear() is called at the start of each page render to avoid ghosting.
- Cursor positioning:
  - lcd.setCursor(0, row) positions the cursor at column 0 and the specified row.
  - Text is printed immediately after setting the cursor.

This approach ensures consistent timing and avoids flicker or partial redraw artifacts.

**Section sources**
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [main.cpp:2421-2469](file://src/main.cpp#L2421-L2469)

### Status Information Display
- WiFi connection state:
  - Page 0 shows “WIFI: CONNECTED” or “WIFI: OFFLINE”.
  - Page 1 shows the local IP when connected; otherwise “Not Connected”.
- MQTT connectivity:
  - Page 6 shows “CONNECTED” if mqtt.connected() is true; otherwise “DISCONNECTED”.
  - If WiFi is not connected, it shows “WIFI OFFLINE”.
- RFID reader status:
  - Page 2 shows “READY” when readerReady is true; otherwise “CHECK”.
  - Also displays the tag counter.
- Current scan mode:
  - Page 7 shows “SINGLE”, “MULTI SCAN”, or “IDLE” based on singleScanActive and serverScanMode.

These statuses reflect real-time conditions and are updated every 3 seconds.

**Section sources**
- [main.cpp:873-999](file://src/main.cpp#L873-L999)

### Power Management and Brightness Optimization
- Backlight control:
  - The code calls lcd.backlight() during initialization to enable the backlight.
  - There is no runtime dimming or automatic off logic in the provided implementation.
- Recommendations:
  - Add a brightness level variable and call lcd.setBacklight(level) periodically or conditionally (e.g., lower brightness when idle).
  - Implement sleep/idle detection to turn off backlight after a period of inactivity.
  - Use hardware PWM or I2C backlight control if supported by the specific LCD module to reduce power consumption.

[No sources needed since this section provides general guidance]

### Troubleshooting Common I2C Communication Issues
- No display output:
  - Verify SDA/SCL pin assignments match the hardware (GPIO21/22).
  - Confirm the LCD address is correct (0x27). Some modules use 0x3F.
  - Ensure Wire.begin is called before lcd.init().
- Flickering or partial text:
  - Ensure lcd.clear() is called before printing new content.
  - Keep the refresh interval reasonable (3000 ms) to avoid excessive I2C traffic.
- Intermittent characters or garbled text:
  - Check wiring quality and pull-up resistors on SDA/SCL lines.
  - Reduce baud rate or increase refresh interval if other I2C devices share the bus.
- Backlight not turning on:
  - Confirm lcd.backlight() is executed.
  - Some modules require explicit backlight control; verify library support.

**Section sources**
- [main.cpp:45-54](file://src/main.cpp#L45-L54)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)

## Dependency Analysis
The LCD subsystem depends on several core libraries and global states:

```mermaid
graph LR
LCD["updateLCD/initLCD"] --> W["Wire.h"]
LCD --> L["LiquidCrystal_I2C.h"]
LCD --> WiFi["WiFi.h"]
LCD --> MQTT["PubSubClient.h"]
LCD --> CFG["app_config.h/.cpp"]
```

- Wire.h provides I2C bus access.
- LiquidCrystal_I2C.h provides LCD control functions.
- WiFi.h provides connection status used in display pages.
- PubSubClient.h provides MQTT connection status used in display pages.
- app_config.h/.cpp define configuration structures and NVS persistence used elsewhere in the system.

**Diagram sources**
- [main.cpp:45-54](file://src/main.cpp#L45-L54)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

**Section sources**
- [main.cpp:45-54](file://src/main.cpp#L45-L54)
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)
- [app_config.h:26-42](file://src/app_config.h#L26-L42)
- [app_config.cpp:160-269](file://src/app_config.cpp#L160-L269)

## Performance Considerations
- Refresh interval:
  - 3000 ms balances responsiveness and CPU/I2C load.
- Screen clearing:
  - Clearing the entire screen each cycle prevents ghosting but adds overhead; consider updating only changed regions if performance becomes critical.
- String operations:
  - Substring and concatenation occur during display updates; keep strings short and reuse buffers where possible.
- I2C bus contention:
  - If other I2C devices are present, ensure their refresh rates do not conflict with LCD updates.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
- Display does not initialize:
  - Confirm Wire.begin(LCD_SDA, LCD_SCL) is called.
  - Verify LCD address (0x27) matches the hardware.
  - Ensure lcd.init() and lcd.backlight() are executed.
- Incorrect or missing status:
  - Check WiFi.status() and mqtt.connected() logic in the relevant pages.
  - Ensure readerReady flag reflects actual RFID UART probe results.
- Garbled or truncated text:
  - Ensure lcd.setCursor is called before printing.
  - Truncate long strings to fit 16-character width.
- High power usage:
  - Implement backlight dimming or auto-off strategies.
  - Reduce update frequency if real-time feedback is not required.

**Section sources**
- [main.cpp:849-867](file://src/main.cpp#L849-L867)
- [main.cpp:873-999](file://src/main.cpp#L873-L999)

## Conclusion
The LCD display system provides a robust, periodic status interface for the ESP32 RFID monitoring application. It integrates cleanly with the I2C bus, manages multiple display pages for different operational contexts, and reflects key system states including WiFi, MQTT, RFID readiness, and scan mode. While the current implementation focuses on clarity and reliability, additional power management features such as dynamic brightness control can be added to optimize energy usage in battery-powered deployments.

[No sources needed since this section summarizes without analyzing specific files]