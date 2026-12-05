# Statistics Engine

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
- [main.cpp](file://src/main.cpp)
- [app_config.h](file://src/app_config.h)
- [app_config.cpp](file://src/app_config.cpp)
- [config_portal.h](file://src/config_portal.h)
- [config_portal.cpp](file://src/config_portal.cpp)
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
This document explains the statistics processing and tag deduplication system for an ESP32-based UHF RFID reader with a Node.js dashboard server. It focuses on:
- The EPC-to-statistics index (Map) used to track unique tags and their counters
- Duplicate detection algorithms using a sliding time window
- Activity tracking with a bounded recent history
- Counter management for total packets, RFID reads, unique tags, and duplicate reads
- Memory management and performance optimizations for high-frequency RFID data
- Data retention policies and examples of statistics calculations

The system spans two layers:
- Server-side (Node.js): central statistics engine, deduplication, activity log, and dashboard API
- Device-side (ESP32): frame parsing, validation, local duplicate filtering, and telemetry publishing

## Project Structure
The repository contains:
- A Node.js server that hosts the dashboard, embedded MQTT broker, and statistics engine
- An ESP32 firmware that parses RFID frames, validates them, filters duplicates locally, and publishes telemetry via MQTT

```mermaid
graph TB
subgraph "ESP32 Firmware"
ESP["main.cpp<br/>RFID parser + local dedupe"]
CFG["app_config.h/.cpp<br/>NVS config"]
PORTAL["config_portal.h/.cpp<br/>Setup portal"]
end
subgraph "Node.js Server"
BRK["Embedded MQTT Broker"]
BRIDGE["MQTT Bridge"]
STATS["Statistics Engine<br/>tagIndex Map + counters"]
SSE["SSE + REST API"]
DASH["Dashboard UI"]
end
ESP --> |MQTT telemetry| BRK
BRIDGE --> STATS
STATS --> SSE
SSE --> DASH
ESP <--|MQTT commands| BRIDGE
```

**Diagram sources**
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:738-924](file://server.js#L738-L924)
- [main.cpp:490-697](file://src/main.cpp#L490-L697)

**Section sources**
- [server.js:1-22](file://server.js#L1-L22)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)

## Core Components
- Tag Index Map (EPC → statistics)
  - Stores per-tag count, RSSI, PC, first/last seen timestamps
  - Used for deduplication and unique tag counting
- Sliding Window Deduplication
  - Time-based window SERVER_DEDUPE_MS prevents re-processing same EPC within a short interval
- Activity Tracking
  - Bounded array of recent activities (MAX_ACTIVITIES), newest-first
- Counters
  - totalPackets, totalReads, duplicateReads, uniqueTagCount
- Reset Endpoint
  - Clears counters, activity list, and tag index

Key constants and structures are defined in the server file; device-side constants and parsers are in main.cpp.

**Section sources**
- [server.js:17-38](file://server.js#L17-L38)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1315-1337](file://server.js#L1315-L1337)
- [main.cpp:241-335](file://src/main.cpp#L241-L335)

## Architecture Overview
The flow from RFID frame to dashboard statistics:

```mermaid
sequenceDiagram
participant Reader as "EL-UHF-RMT01"
participant ESP as "ESP32 (main.cpp)"
participant Broker as "Aedes Broker"
participant Bridge as "MQTT Bridge"
participant Stats as "Statistics Engine"
participant SSE as "SSE / REST API"
participant Dash as "Dashboard UI"
Reader->>ESP : UART inventory notifications
ESP->>ESP : validateInventoryFrame()
ESP->>ESP : isDuplicateEpc() (local TTL filter)
ESP->>Broker : publish telemetry {rfid,rssi,pc,...}
Broker-->>Bridge : message delivery
Bridge->>Stats : handleEsp32Payload()
Stats->>Stats : deduplicate by tagIndex + SERVER_DEDUPE_MS
Stats->>Stats : update counters + activities
Stats->>SSE : broadcastSnapshot()
SSE-->>Dash : EventSource push or GET /api/data
```

**Diagram sources**
- [main.cpp:490-697](file://src/main.cpp#L490-L697)
- [main.cpp:241-335](file://src/main.cpp#L241-L335)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:738-924](file://server.js#L738-L924)
- [server.js:930-997](file://server.js#L930-L997)

## Detailed Component Analysis

### Tag Index Map Implementation (EPC → Statistics)
- Purpose: Maintain per-EPC statistics including read count, RSSI, PC, and timestamps
- Data structure: JavaScript Map keyed by uppercase EPC string
- Entry fields: rfid, count, rssi, pc, firstSeen, lastSeen, lastSeenMs
- Behavior:
  - On new EPC: create entry with count = 1
  - On repeat EPC outside dedupe window: increment count and update timestamps
  - When exceeding MAX_TRACKED_TAGS: evict oldest entry by lastSeenMs

Complexity:
- Insert/update: O(1) average for Map operations
- Eviction when full: O(N) scan to find oldest key

Memory:
- Each entry stores strings and numbers; bounded by MAX_TRACKED_TAGS

```mermaid
classDiagram
class TagEntry {
+string rfid
+number count
+string rssi
+string pc
+string firstSeen
+string lastSeen
+number lastSeenMs
}
class TagIndex {
+Map~string, TagEntry~ map
+size() : number
+set(key, value) : void
+get(key) : TagEntry
+delete(key) : boolean
}
TagIndex --> TagEntry : "stores"
```

**Diagram sources**
- [server.js:31-38](file://server.js#L31-L38)
- [server.js:848-873](file://server.js#L848-L873)

**Section sources**
- [server.js:31-38](file://server.js#L31-L38)
- [server.js:848-873](file://server.js#L848-L873)

### Duplicate Detection Algorithms
Two layers of deduplication exist:

- Device-side (ESP32):
  - Fixed-size ring buffer of slots (EPC_FILTER_SLOTS = 16)
  - Per-slot EPC string and timestamp
  - TTL-based suppression: EPC_DUPLICATE_TTL = 5000 ms
  - If EPC found within TTL: suppress transmission
  - If expired or new: update slot and allow transmission

- Server-side (Node.js):
  - Sliding time window based on lastSeenMs
  - SERVER_DEDUPE_MS = 10000 ms
  - If known tag’s lastSeenMs is within window: mark as duplicate and increment duplicateReads
  - Otherwise: treat as valid read, increment totalReads and update tagIndex

```mermaid
flowchart TD
Start(["Receive telemetry"]) --> Normalize["Normalize EPC to uppercase"]
Normalize --> CheckKnown{"Known tag?"}
CheckKnown --> |Yes| CompareTime["nowMs - lastSeenMs < SERVER_DEDUPE_MS?"]
CheckKnown --> |No| NewTag["Create TagEntry"]
CompareTime --> |Yes| MarkDup["duplicateReads++"]
CompareTime --> |No| UpdateTag["count++, lastSeenMs=nowMs"]
NewTag --> TrackLimit{"tagIndex.size > MAX_TRACKED_TAGS?"}
TrackLimit --> |Yes| EvictOldest["Find oldest by lastSeenMs and delete"]
TrackLimit --> |No| KeepAll["Keep all entries"]
UpdateTag --> AddActivity["Prepend to activities"]
NewTag --> AddActivity
AddActivity --> TrimActivities{"activities.length > MAX_ACTIVITIES?"}
TrimActivities --> |Yes| PopOld["Remove oldest"]
TrimActivities --> |No| Done(["Done"])
PopOld --> Done
MarkDup --> Done
EvictOldest --> AddActivity
```

**Diagram sources**
- [server.js:800-887](file://server.js#L800-L887)
- [main.cpp:241-335](file://src/main.cpp#L241-L335)

**Section sources**
- [server.js:800-887](file://server.js#L800-L887)
- [main.cpp:241-335](file://src/main.cpp#L241-L335)

### Activity Tracking Mechanism
- Array of recent activities, each containing EPC, RSSI, PC, and timestamp
- Newest entries inserted at front (unshift)
- Bounded by MAX_ACTIVITIES = 20; older entries removed via pop
- Exposed via snapshot for dashboard table

Complexity:
- Insertion: O(1) unshift plus O(1) pop if over limit
- Memory: Constant bounded size

**Section sources**
- [server.js:875-884](file://server.js#L875-L884)
- [server.js:970-976](file://server.js#L970-L976)

### Counter Management
- totalPackets: incremented for every telemetry payload received
- totalReads: incremented only for non-duplicate EPC reads
- duplicateReads: incremented for EPC reads suppressed by dedupe window
- uniqueTagCount: derived from tagIndex.size

Reset behavior:
- Resets totalPackets, totalReads, duplicateReads
- Clears activities and tagIndex
- Resets auxiliary counters and timestamps

**Section sources**
- [server.js:796-801](file://server.js#L796-L801)
- [server.js:819-840](file://server.js#L819-L840)
- [server.js:965-970](file://server.js#L965-L970)
- [server.js:1315-1337](file://server.js#L1315-L1337)

### Sliding Window Approach and Limits
- SERVER_DEDUPE_MS defines the dedupe window on the server side
- MAX_TRACKED_TAGS caps memory usage for unique tag index
- MAX_ACTIVITIES caps recent activity history length

These limits ensure stable memory footprint under high-frequency RFID traffic.

**Section sources**
- [server.js:17-22](file://server.js#L17-L22)
- [server.js:858-873](file://server.js#L858-L873)
- [server.js:882-884](file://server.js#L882-L884)

### Data Retention Policies
- Activities: fixed-length FIFO (MAX_ACTIVITIES)
- Tag index: bounded by MAX_TRACKED_TAGS; evicts least recently seen
- Counters: cumulative until reset via API

Retention is designed to keep dashboard responsive while preserving recent operational context.

**Section sources**
- [server.js:858-873](file://server.js#L858-L873)
- [server.js:882-884](file://server.js#L882-L884)
- [server.js:1315-1337](file://server.js#L1315-L1337)

### Examples of Statistics Calculations and Aggregation
- Unique tag count: tagIndex.size
- Total reads: totalReads
- Duplicate reads: duplicateReads
- Read ratio: totalReads / totalPackets (when totalPackets > 0)
- Most recent tag: latestData.rfid
- Latest RSSI/PC: latestData.rssi/latestData.pc
- Recent activity list: activities (sorted newest-first)

Aggregation methods exposed:
- Snapshot object includes all counters, latest values, sorted tag list, and activities
- SSE pushes updated snapshots on state changes
- REST endpoint GET /api/data returns current snapshot

**Section sources**
- [server.js:930-976](file://server.js#L930-L976)
- [server.js:1310-1313](file://server.js#L1310-L1313)

## Dependency Analysis
High-level dependencies between components:

```mermaid
graph LR
ESP["ESP32 main.cpp"] --> MQTT["MQTT Broker (Aedes)"]
MQTT --> Bridge["MQTT Bridge"]
Bridge --> Stats["Statistics Engine"]
Stats --> SSE["SSE + REST API"]
SSE --> Dashboard["Dashboard UI"]
```

- ESP32 depends on WiFi, PubSubClient, and hardware serial for RFID
- Server depends on http, net, aedes, mqtt
- Statistics engine depends on global counters, Map, and arrays

**Diagram sources**
- [server.js:1-22](file://server.js#L1-L22)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)

**Section sources**
- [server.js:1-22](file://server.js#L1-L22)
- [main.cpp:1-12](file://src/main.cpp#L1-L12)

## Performance Considerations
- High-frequency RFID handling:
  - Server-side dedupe uses constant-time Map lookups and simple arithmetic comparisons
  - Activity insertion uses unshift/pop to maintain O(1) amortized cost
  - Eviction scans O(N) only when tagIndex exceeds MAX_TRACKED_TAGS
- Memory control:
  - MAX_TRACKED_TAGS bounds unique tag storage
  - MAX_ACTIVITIES bounds recent activity list
  - Local ESP32 dedupe reduces network load via EPC_DUPLICATE_TTL and EPC_FILTER_SLOTS
- I/O throttling:
  - Debug frame dumping rate-limited on ESP32
  - SSE ping keeps connections alive without heavy payloads
- Recommendations:
  - Tune SERVER_DEDUPE_MS based on expected tag revisit frequency
  - Adjust MAX_TRACKED_TAGS according to available heap and expected tag diversity
  - Use reset endpoint periodically to prevent counter overflow in long-running sessions

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Duplicate reads not counted:
  - Verify SERVER_DEDUPE_MS is appropriate; too large may suppress legitimate repeats
  - Ensure EPC normalization (uppercase) matches across device and server
- Missing unique tags:
  - Check MAX_TRACKED_TAGS eviction policy; very diverse environments may evict older tags
- Dashboard shows stale data:
  - Confirm SSE connection and /api/events endpoint
  - Use GET /api/data fallback to refresh snapshot
- High CPU or memory usage:
  - Reduce MAX_ACTIVITIES or MAX_TRACKED_TAGS
  - Disable debug frame dumps on ESP32 in production

Operational endpoints:
- POST /api/reset clears counters, activities, and tag index
- GET /api/data returns current snapshot
- GET /api/events streams SSE updates

**Section sources**
- [server.js:1315-1337](file://server.js#L1315-L1337)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Conclusion
The statistics engine combines robust frame validation on the ESP32 with efficient server-side deduplication and bounded memory structures. The EPC-to-statistics Map enables accurate unique tag tracking, while sliding windows and fixed limits ensure predictable performance under high-frequency RFID traffic. Operators can tune dedupe windows and retention sizes to balance accuracy, responsiveness, and resource usage.

[No sources needed since this section summarizes without analyzing specific files]