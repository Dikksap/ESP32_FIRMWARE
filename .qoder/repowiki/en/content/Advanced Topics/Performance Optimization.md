# Performance Optimization

<cite>
**Referenced Files in This Document**
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [server.js](file://server.js)
- [platformio.ini](file://platformio.ini)
- [package.json](file://package.json)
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
10. [Appendices](#appendices)

## Introduction
This document provides performance optimization guidance for the RFID monitoring system composed of an ESP32 firmware and a Node.js dashboard server with an embedded MQTT broker. It focuses on memory management, frame parsing efficiency, MQTT handling, real-time dashboard updates, network efficiency, battery life for portable deployments, benchmarking, and profiling techniques specific to ESP32 and Node.js environments. The recommendations are grounded in the current implementation and highlight where existing optimizations already exist and where further improvements can be applied safely.

## Project Structure
The project consists of:
- ESP32 firmware under src/, including main application logic, configuration, and optional configuration portal files.
- A Node.js server that hosts the dashboard, runs an embedded MQTT broker, bridges MQTT messages into dashboard state, and exposes HTTP endpoints for control and data retrieval.
- Build and dependency manifests for PlatformIO and Node.js.

```mermaid
graph TB
subgraph "ESP32 Firmware"
M["src/main.cpp"]
CfgH["src/app_config.h"]
CfgCpp["src/app_config.cpp"]
PIO["platformio.ini"]
end
subgraph "Node.js Server"
S["server.js"]
Pkg["package.json"]
end
M --> |"MQTT telemetry/status/cmd"| S
S --> |"HTTP dashboard + SSE"| Browser["Web Dashboard"]
PIO --> M
Pkg --> S
```

**Diagram sources**
- [main.cpp:1-20](file://src/main.cpp#L1-L20)
- [server.js:1-25](file://server.js#L1-L25)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)

**Section sources**
- [main.cpp:1-20](file://src/main.cpp#L1-L20)
- [server.js:1-25](file://server.js#L1-L25)
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)

## Core Components
- ESP32 firmware handles WiFi, MQTT client, RFID reader protocol parsing, LCD display, heartbeat, and command processing.
- Node.js server embeds an MQTT broker, bridges telemetry and status topics, maintains dashboard state, and serves a real-time dashboard via HTTP and Server-Sent Events (SSE).

Key responsibilities:
- ESP32: buffer management, frame validation, deduplication, MQTT publish/subscribe, scan mode control, debug logging throttling.
- Node.js: JSON body parsing, MQTT message handling, tag index deduplication, snapshot building, SSE broadcasting, command publishing.

**Section sources**
- [main.cpp:240-345](file://src/main.cpp#L240-L345)
- [main.cpp:1048-1153](file://src/main.cpp#L1048-L1153)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1088-1200](file://server.js#L1088-L1200)

## Architecture Overview
The system uses MQTT as the transport between ESP32 and the Node.js server. The server hosts an embedded broker and exposes HTTP endpoints for dashboard access and control commands. Real-time updates are delivered via SSE from the server to the browser.

```mermaid
sequenceDiagram
participant Reader as "EL-UHF-RMT01"
participant ESP as "ESP32 Firmware"
participant Broker as "Embedded MQTT Broker"
participant Bridge as "MQTT Bridge"
participant State as "Dashboard State"
participant Web as "Web Dashboard"
Reader->>ESP : UART inventory notifications
ESP->>ESP : Parse frames, validate CRC, deduplicate EPC
ESP->>Broker : Publish telemetry/status (QoS 0)
Broker-->>Bridge : Deliver messages
Bridge->>State : Update latestData, tagIndex, activities
State-->>Web : SSE push snapshot
Web->>Server : GET /api/data (fallback)
Web->>Server : POST /api/control
Server->>Broker : Publish cmd (QoS 1, retain)
Broker-->>ESP : Command delivery
ESP->>Reader : Start/stop multi/single scan
```

**Diagram sources**
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)
- [main.cpp:1048-1153](file://src/main.cpp#L1048-L1153)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Detailed Component Analysis

### ESP32 Memory Management and Buffer Optimization
- Hardware RX buffer is sized to avoid dropping bytes during heavy MQTT/LCD workloads.
- Drain limit per read call prevents long blocking loops when the reader streams frames rapidly.
- Frame buffer size accommodates maximum parameter length plus overhead.
- Duplicate EPC filter uses fixed-size slots with TTL-based refresh to reduce heap churn.

Optimization highlights:
- Use fixed-size arrays for frame buffers and counters to minimize dynamic allocation.
- Keep drain limits conservative to maintain responsiveness for MQTT and LCD tasks.
- Reuse static buffers and pre-reserve String capacity where possible.

```mermaid
flowchart TD
Start(["UART Data Available"]) --> Drain["Drain up to limit bytes"]
Drain --> Parse["Parse header/type/CMD/PL"]
Parse --> Validate{"Frame valid?"}
Validate --> |No| Reject["Reject and log (throttled)"]
Validate --> |Yes| Dedup{"EPC duplicate within TTL?"}
Dedup --> |Yes| Drop["Drop packet"]
Dedup --> |No| Publish["Publish telemetry"]
Publish --> End(["Loop continues"])
Reject --> End
Drop --> End
```

**Diagram sources**
- [main.cpp:78-86](file://src/main.cpp#L78-L86)
- [main.cpp:337-345](file://src/main.cpp#L337-L345)
- [main.cpp:240-335](file://src/main.cpp#L240-L335)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)

**Section sources**
- [main.cpp:78-86](file://src/main.cpp#L78-L86)
- [main.cpp:337-345](file://src/main.cpp#L337-L345)
- [main.cpp:240-335](file://src/main.cpp#L240-L335)

### ESP32 Frame Parsing and Validation Efficiency
- Inventory notification frames are validated against type, command, parameter length, RSSI/PC/EPC fields, and tag CRC.
- Early returns on invalid frames prevent unnecessary string construction and memory allocation.
- Debug frame dumps are rate-limited to avoid blocking the loop during high-throughput multi-inventory modes.

Optimization highlights:
- Validate minimal fields first to reject malformed frames quickly.
- Avoid constructing Strings until after successful validation.
- Throttle debug output to keep CPU cycles available for MQTT and scanning.

```mermaid
flowchart TD
Entry(["validateInventoryFrame(frame, size)"]) --> CheckSize{"size >= overhead?"}
CheckSize --> |No| Short["Return TOO_SHORT"]
CheckSize --> |Yes| TypeCmd{"Type=notification AND CMD=inventory?"}
TypeCmd --> |No| NotInv["Return NOT_INVENTORY"]
TypeCmd --> |Yes| PLCheck{"Parameter length consistent?"}
PLCheck --> |No| BadPL["Return PARAMETER_INVALID"]
PLCheck --> |Yes| MinParam{"Min param satisfied?"}
MinParam --> |No| BadPL
MinParam --> |Yes| Extract["Extract RSSI, PC, EPC length"]
Extract --> EpcLen{"EPC length valid?"}
EpcLen --> |No| BadEpc["Return EPC_LENGTH_INVALID"]
EpcLen --> |Yes| BuildEpc["Build EPC hex only if valid"]
BuildEpc --> PcMatch{"PC length matches?"}
PcMatch --> |No| PcMismatch["Return PC_LENGTH_MISMATCH"]
PcMatch --> |Yes| HexValid{"EPC hex valid?"}
HexValid --> |No| FormatInvalid["Return EPC_FORMAT_INVALID"]
HexValid --> |Yes| TagCrc{"Tag CRC match?"}
TagCrc --> |No| CrcMismatch["Return TAG_CRC_MISMATCH"]
TagCrc --> |Yes| Valid["Return VALID"]
```

**Diagram sources**
- [main.cpp:490-697](file://src/main.cpp#L490-L697)

**Section sources**
- [main.cpp:490-697](file://src/main.cpp#L490-L697)
- [main.cpp:1437-1599](file://src/main.cpp#L1437-L1599)

### ESP32 MQTT Handling and Heartbeat Strategy
- MQTT connection uses keep-alive, socket timeout, and buffer sizing tuned for small payloads.
- QoS 0 is used for telemetry; reliability is ensured by periodic heartbeats and retained commands.
- Connection retry interval prevents tight reconnect loops.

Optimization highlights:
- Keep payload size within configured limits to avoid fragmentation.
- Use retained commands for idempotent device control.
- Periodic heartbeat ensures server detects device liveness even if telemetry pauses.

```mermaid
sequenceDiagram
participant ESP as "ESP32"
participant MQTT as "PubSubClient"
participant Broker as "MQTT Broker"
ESP->>MQTT : setBufferSize/setKeepAlive/setSocketTimeout
ESP->>Broker : connect(deviceId, statusTopic, LWT)
alt connected
ESP->>Broker : subscribe(commandTopic, QoS 1)
ESP->>Broker : publish(statusTopic, "online", retained)
ESP->>Broker : publish(telemetryTopic, JSON, QoS 0)
loop every HEARTBEAT_INTERVAL
ESP->>Broker : publish(telemetryTopic, heartbeat, QoS 0)
end
else not connected
ESP->>ESP : wait MQTT_RETRY_INTERVAL
ESP->>Broker : retry connect()
end
```

**Diagram sources**
- [main.cpp:184-191](file://src/main.cpp#L184-L191)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [main.cpp:1048-1153](file://src/main.cpp#L1048-L1153)

**Section sources**
- [main.cpp:184-191](file://src/main.cpp#L184-L191)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [main.cpp:1048-1153](file://src/main.cpp#L1048-L1153)

### Node.js Server Memory Management and Deduplication
- Tag index uses Map keyed by EPC to support efficient lookups and deduplication across all known tags.
- Duplicate window prevents repeated events within a time threshold.
- Activity list is bounded to a fixed maximum to cap memory growth.
- Snapshot building creates a single object and pushes it over SSE, minimizing per-client serialization overhead.

Optimization highlights:
- Cap tracked tags and activities to bound memory usage.
- Use Map for O(1) average lookup and iteration.
- Broadcast a shared snapshot to all SSE clients to avoid redundant computation.

```mermaid
flowchart TD
Msg(["MQTT telemetry"]) --> Parse["JSON parse payload"]
Parse --> Normalize["Normalize deviceId/rfid/event"]
Normalize --> Index["Lookup tagIndex[rfid]"]
Index --> Dup{"Within dedupe window?"}
Dup --> |Yes| IncDup["Increment duplicateReads"]
Dup --> |No| Update["Update or create tag entry"]
Update --> AddAct["Prepend activity (bounded)"]
AddAct --> Snap["buildSnapshot()"]
Snap --> Push["broadcastSnapshot()"]
IncDup --> Snap
```

**Diagram sources**
- [server.js:31-37](file://server.js#L31-L37)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)

**Section sources**
- [server.js:31-37](file://server.js#L31-L37)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)

### Node.js Network Efficiency and SSE Updates
- Embedded broker listens on a configurable port; bridge subscribes to telemetry and status topics with QoS 1.
- Commands are published with QoS 1 and retained so new devices receive the last mode immediately.
- SSE endpoint pushes snapshots on every state change; fallback polling endpoint exists for robustness.
- Body parsing reads chunks into a buffer and decodes once to avoid multi-byte truncation issues.

Optimization highlights:
- Use retained messages for command consistency.
- Limit request body size to protect server resources.
- SSE ping keeps proxies alive and reduces reconnection overhead.

```mermaid
sequenceDiagram
participant Dash as "Dashboard UI"
participant HTTP as "HTTP Server"
participant Bridge as "MQTT Bridge"
participant Broker as "Embedded Broker"
participant ESP as "ESP32"
Dash->>HTTP : GET /api/events
HTTP-->>Dash : SSE stream (initial snapshot)
ESP->>Broker : telemetry/status (QoS 0)
Broker-->>Bridge : deliver messages
Bridge->>HTTP : update state
HTTP-->>Dash : SSE push snapshot
Dash->>HTTP : POST /api/control
HTTP->>Bridge : publish cmd (QoS 1, retain)
Bridge->>Broker : send command
Broker-->>ESP : command delivery
```

**Diagram sources**
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

**Section sources**
- [server.js:1003-1037](file://server.js#L1003-L1037)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

### Configuration Storage and Migration
- NVS stores SSID, Wi-Fi password, MQTT host/port/user/password, and topic base.
- Topic and host validation prevent invalid configurations.
- Legacy HTTP URL migration extracts host and defaults to MQTT broker port.

Optimization highlights:
- Validate inputs before saving to NVS to avoid corrupt entries.
- Remove legacy keys after migration to free NVS space.

**Section sources**
- [app_config.h:1-57](file://src/app_config.h#L1-L57)
- [app_config.cpp:29-83](file://src/app_config.cpp#L29-L83)
- [app_config.cpp:128-158](file://src/app_config.cpp#L128-L158)
- [app_config.cpp:160-200](file://src/app_config.cpp#L160-L200)
- [app_config.cpp:202-270](file://src/app_config.cpp#L202-L270)

## Dependency Analysis
- ESP32 depends on Arduino core, WiFi, PubSubClient, LiquidCrystal_I2C, and ArduinoJson.
- Node.js server depends on Aedes (embedded broker), mqtt (client), and standard http/net modules.
- PlatformIO configures framework and libraries; package.json defines server dependencies.

```mermaid
graph LR
ESP["ESP32 Firmware"] --> WiFi["WiFi"]
ESP --> MQTT["PubSubClient"]
ESP --> LCD["LiquidCrystal_I2C"]
ESP --> JSON["ArduinoJson"]
Server["Node.js Server"] --> Aedes["Aedes"]
Server --> MqttLib["mqtt"]
Server --> Http["http/net"]
```

**Diagram sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)

**Section sources**
- [platformio.ini:1-15](file://platformio.ini#L1-L15)
- [package.json:1-15](file://package.json#L1-L15)

## Performance Considerations

### Memory Management Strategies
- ESP32:
  - Use fixed-size buffers for frame parsing and statistics to avoid heap fragmentation.
  - Pre-reserve String capacity for hex conversion to reduce allocations.
  - Keep EPC duplicate filter slot count modest; TTL-based rotation avoids unbounded growth.
  - Throttle debug dumps to prevent Serial I/O stalls.
- Node.js:
  - Bound tag index and activity list sizes to cap memory.
  - Use Map for efficient deduplication and iteration.
  - Serialize a single snapshot object and broadcast to all SSE clients.

Recommendations:
- Monitor heap usage on ESP32 using built-in diagnostics; adjust buffer sizes based on observed peak usage.
- On Node.js, track process memory and GC pressure; tune MAX_TRACKED_TAGS and MAX_ACTIVITIES according to expected throughput.

[No sources needed since this section provides general guidance]

### Processing Optimization Techniques
- ESP32:
  - Validate minimal fields early to reject bad frames quickly.
  - Defer String construction until after validation succeeds.
  - Rate-limit debug output and no-tag logs to preserve loop responsiveness.
- Node.js:
  - Parse JSON once per message and normalize fields efficiently.
  - Use bounded lists and Map operations to keep CPU time predictable.
  - Broadcast a shared snapshot to minimize per-client work.

Recommendations:
- Profile hot paths in frame parsing and MQTT message handling; ensure critical sections remain short.
- Consider batching telemetry updates on the server side if dashboard rendering becomes a bottleneck.

[No sources needed since this section provides general guidance]

### Network Efficiency Improvements
- ESP32:
  - Use QoS 0 for telemetry; rely on heartbeat and retained commands for reliability.
  - Tune keep-alive and socket timeouts to balance responsiveness and bandwidth.
  - Retain commands to ensure idempotent device control.
- Node.js:
  - Use QoS 1 for commands and subscriptions to guarantee delivery.
  - Retained messages simplify device state synchronization.
  - SSE pings keep proxies alive and reduce reconnection overhead.

Recommendations:
- Evaluate MQTT broker load and consider external brokers for scale-out scenarios.
- Monitor publish/subscribe latency and adjust intervals accordingly.

[No sources needed since this section provides general guidance]

### Battery Life Considerations for Portable Deployments
- Reduce scan frequency by adjusting multi-refresh intervals and heartbeat intervals.
- Put WiFi/MQTT into sleep or low-power modes when idle; wake on button or timer.
- Limit debug output and LCD updates to conserve power.
- Use single-scan mode for event-driven reads instead of continuous multi-inventory.

Recommendations:
- Implement deep sleep between scans; wake on RTC or GPIO interrupt.
- Lower transmit power on the RFID reader if supported by the module.
- Optimize duty cycle: scan briefly, then sleep; publish only meaningful events.

[No sources needed since this section provides general guidance]

### Benchmarking Methodologies
- ESP32:
  - Measure frame acceptance/rejection rates and parser CPU time using millis() deltas around critical sections.
  - Track MQTT publish success/failure and retry intervals.
  - Log histogram of frame sizes and parameter lengths to identify outliers.
- Node.js:
  - Count total packets, reads, duplicates, and unique tags over time.
  - Measure SSE push latency and HTTP endpoint response times.
  - Monitor memory usage and GC events under sustained load.

Recommendations:
- Create controlled test scenarios with known tag volumes and RSSI distributions.
- Use platform-specific tools (ESP-IDF profiler, Node.js --prof) to capture detailed traces.

[No sources needed since this section provides general guidance]

### Performance Monitoring Tools and Profiling Techniques
- ESP32:
  - Use Serial Monitor with throttled debug output to observe throughput and errors.
  - Enable compile-time flags to toggle debug dumps at runtime via MQTT commands.
  - Use PlatformIO monitor speed and upload speed settings for stable serial communication.
- Node.js:
  - Use Node.js built-in profiler (--prof) and v8-profiler for CPU and memory analysis.
  - Monitor broker connections and client disconnects; log errors for troubleshooting.
  - Inspect SSE ping intervals and HTTP headers for proxy compatibility.

Recommendations:
- Integrate lightweight metrics endpoints on the server to expose counters without heavy instrumentation.
- On ESP32, add non-blocking timers for stats reporting to avoid blocking the main loop.

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Frame rejection due to checksum or CRC mismatch:
  - Verify baud rate and pin mapping for the RFID reader.
  - Ensure parameter length matches frame size and EPC length constraints.
- MQTT connectivity problems:
  - Confirm broker host/port and credentials; check LWT status topic.
  - Adjust retry intervals and keep-alive values for unstable networks.
- Dashboard not updating:
  - Ensure SSE endpoint is reachable and proxies allow keep-alive.
  - Verify bridge subscription to telemetry and status topics.

Actionable checks:
- Review debug dumps (rate-limited) for frame structure and verdicts.
- Inspect server logs for MQTT errors and client disconnects.
- Validate configuration stored in NVS and migrate legacy URLs if present.

**Section sources**
- [main.cpp:706-843](file://src/main.cpp#L706-L843)
- [main.cpp:1159-1275](file://src/main.cpp#L1159-L1275)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [app_config.cpp:202-270](file://src/app_config.cpp#L202-L270)

## Conclusion
The RFID monitoring system already implements several performance-oriented practices, including bounded buffers, early validation, deduplication windows, throttled debug output, and efficient server-side state management. Further optimizations should focus on power-aware scanning patterns, careful tuning of MQTT parameters, and robust benchmarking to validate changes under realistic loads. By adhering to these guidelines, the system can achieve high throughput, low latency, and reliable operation in both stationary and portable deployments.

[No sources needed since this section summarizes without analyzing specific files]

## Appendices

### Key Constants and Limits
- ESP32:
  - RFID UART RX buffer size, drain limit, frame overhead, max parameter length, EPC length bounds.
  - MQTT buffer size, payload size, keep-alive, socket timeout, retry interval.
  - Scan intervals, heartbeat interval, WiFi check interval, stats interval.
- Node.js:
  - Offline timeout, max body size, max activities, dedupe window, max tracked tags, SSE ping interval.

These constants directly influence throughput, memory usage, and responsiveness. Adjust them conservatively and measure impact with the benchmarking methods described above.

**Section sources**
- [main.cpp:78-86](file://src/main.cpp#L78-L86)
- [main.cpp:169-181](file://src/main.cpp#L169-L181)
- [main.cpp:184-191](file://src/main.cpp#L184-L191)
- [server.js:17-23](file://server.js#L17-L23)