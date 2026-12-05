# Dashboard Interface

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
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
This document describes the embedded web dashboard interface for real-time ESP32 UHF RFID monitoring. The dashboard is served by a Node.js HTTP server that also hosts an embedded MQTT broker and bridges telemetry from ESP32 devices to the browser via Server-Sent Events (SSE). It provides:
- Status sections showing device online/offline state and connection details
- Statistics cards with counters for packets, reads, unique tags, duplicates, and device IP
- RFID display areas for the last read tag, RSSI, PC, and timestamp
- Control panels for scan modes (single, multi, idle) and statistics reset
- Tables for unique tag listings and recent RFID activity history

The implementation uses a single JavaScript file that embeds HTML, CSS, and client-side JavaScript. The server exposes endpoints for serving the dashboard, pushing real-time updates, accepting control commands, and resetting statistics.

## Project Structure
The project contains a single runtime entry point that serves both the HTTP dashboard and the MQTT broker:
- server.js: Contains the embedded HTML/CSS/JS dashboard, HTTP routes, SSE streaming, MQTT broker integration, and command handling.

```mermaid
graph TB
A["Browser"] --> B["HTTP Server<br/>GET /"]
B --> C["Embedded HTML/CSS/JS"]
A --> D["SSE Stream<br/>GET /api/events"]
A --> E["Control API<br/>POST /api/control"]
A --> F["Data Snapshot<br/>GET /api/data"]
A --> G["Reset Stats<br/>POST /api/reset"]
H["MQTT Broker<br/>Aedes on port 1883"] < --> I["Bridge Client<br/>Subscribes telemetry/status"]
I --> J["In-Memory State<br/>latestData, tagIndex, activities"]
J --> D
E --> I
F --> J
G --> J
```

**Diagram sources**
- [server.js:59-614](file://server.js#L59-L614)
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:1088-1200](file://server.js#L1088-L1200)

**Section sources**
- [server.js:59-614](file://server.js#L59-L614)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Core Components
- Embedded HTML structure:
  - Header with title and description
  - Device status section with online/offline indicator
  - Summary cards for total packets, total RFID reads, unique tags, duplicate reads, and ESP32 IP
  - Control panel with buttons for single scan, start multi scan, stop, and reset statistics
  - Last RFID read area with EPC, RSSI, PC, and time fields
  - ESP32 information section including device name, ID, broker status, counter, WiFi status, and last seen
  - Unique tag listing table
  - RFID activity history table
- CSS styling system:
  - Card-based layout using flexbox with responsive wrapping
  - Color coding for online/offline states
  - Mobile-friendly media queries for smaller screens
  - Monospace font for EPC values and readable table styles
- JavaScript functionality:
  - Dashboard rendering engine updating DOM elements from snapshot data
  - Real-time updates via EventSource SSE
  - Command sending mechanisms to control scan modes
  - User interaction handlers for buttons and confirmation dialogs

**Section sources**
- [server.js:59-614](file://server.js#L59-L614)

## Architecture Overview
The dashboard architecture integrates HTTP, SSE, and MQTT to provide real-time visibility and control:
- The HTTP server serves the dashboard HTML at root path
- The browser connects to SSE endpoint to receive live snapshots
- Control commands are sent via POST to update scan mode
- MQTT broker runs locally; bridge subscribes to telemetry and status topics
- In-memory state holds latest data, tag index, and activity log
- Broadcast function pushes snapshots to all connected SSE clients

```mermaid
sequenceDiagram
participant Browser as "Browser"
participant HTTP as "HTTP Server"
participant SSE as "SSE Stream"
participant MQTT as "MQTT Bridge"
participant State as "In-Memory State"
Browser->>HTTP : GET "/"
HTTP-->>Browser : Embedded HTML/CSS/JS
Browser->>SSE : GET "/api/events"
SSE-->>Browser : Initial snapshot + ongoing events
Browser->>HTTP : POST "/api/control" {mode}
HTTP->>MQTT : Publish command topic
MQTT-->>State : Telemetry/status messages
State->>SSE : broadcastSnapshot()
SSE-->>Browser : JSON snapshot
Browser->>HTTP : GET "/api/data" (fallback)
HTTP-->>Browser : JSON snapshot
Browser->>HTTP : POST "/api/reset"
HTTP->>State : Reset counters/tags/activities
State->>SSE : broadcastSnapshot()
```

**Diagram sources**
- [server.js:1202-1355](file://server.js#L1202-L1355)
- [server.js:930-997](file://server.js#L930-L997)
- [server.js:1088-1200](file://server.js#L1088-L1200)

## Detailed Component Analysis

### HTML Structure
- Status section: Displays ONLINE/OFFLINE with color-coded class names
- Summary cards: Five cards showing key metrics and device IP
- Controls: Buttons for reset statistics and scan control
- RFID display: Shows last EPC, RSSI, PC, and timestamp
- ESP32 info: Device name, ID, broker status, counter, WiFi status, last seen
- Tables: Unique tags and activity history with headers and dynamic rows

Key element IDs used by JavaScript:
- status, totalPackets, totalReads, uniqueTagCount, duplicateReads, deviceIp
- deviceMode, singleBtn, commandInfo
- rfidData, rssi, pc, rfidTime
- deviceName, deviceId, brokerStatus, counter, wifiStatus, lastSeen
- uniqueTags, activities

**Section sources**
- [server.js:207-365](file://server.js#L207-L365)

### CSS Styling System
- Body and header styles define base typography and background
- Status classes for online/offline colors
- Summary container uses flexbox with wrap for responsive layout
- Cards have white backgrounds, borders, padding, and minimum width
- Number styling for large metric values
- Section containers with borders and spacing
- EPC monospace font with overflow handling
- Info text margins
- Controls container with wrapped buttons and disabled states
- Danger button style for destructive actions
- Table styles with borders, padding, and header background
- Media query for mobile: stack summary cards vertically, reduce font sizes

Responsive behavior:
- On small screens, summary cards stack vertically
- Table font size reduces for readability

Accessibility considerations:
- Semantic headings and sections
- Clear labels for controls
- Contrast provided by dark text on light backgrounds
- No custom focus styles defined; rely on default browser focus indicators

**Section sources**
- [server.js:67-204](file://server.js#L67-L204)

### JavaScript Functionality

#### Dashboard Rendering Engine
- updateDashboard fetches snapshot from /api/data and calls renderDashboard
- renderDashboard updates DOM elements based on snapshot fields:
  - Status text and class toggles
  - Counters and device IP
  - Device info and broker status
  - Scan mode label and button disabled state
  - Command info message
  - RFID display fields
  - Unique tags table rows
  - Activities table rows
- Uses replaceChildren to clear tables before re-rendering
- Handles empty lists with placeholder rows

Complexity:
- O(n) for building table rows where n is number of tags or activities
- Efficient DOM updates via replaceChildren

Error handling:
- try/catch around fetch and JSON parsing
- Console logging for errors

**Section sources**
- [server.js:367-542](file://server.js#L367-L542)

#### Real-Time Data Updates via SSE
- connectEvents creates EventSource to /api/events
- onmessage parses JSON and calls renderDashboard
- onerror triggers fallback updateDashboard to refresh snapshot
- Server sends retry hint and initial snapshot on SSE connect
- Periodic ping keeps stream alive through proxies

Robustness:
- Automatic reconnect handled by browser
- Fallback polling ensures data freshness if SSE fails

**Section sources**
- [server.js:544-561](file://server.js#L544-L561)
- [server.js:1202-1228](file://server.js#L1202-L1228)
- [server.js:1369-1375](file://server.js#L1369-L1375)

#### Command Sending Mechanisms
- sendCommand posts JSON {mode} to /api/control
- Updates commandInfo with result message
- Calls updateDashboard to refresh UI
- Error handling logs error and sets commandInfo to failure message

Server-side validation:
- Accepts modes: single, multi, idle
- Enforces single scan only when not in multi mode
- Increments command sequence and publishes MQTT command
- Broadcasts snapshot after command

Idempotency:
- Sequence numbers ensure commands are processed once per device

**Section sources**
- [server.js:563-585](file://server.js#L563-L585)
- [server.js:1231-1307](file://server.js#L1231-L1307)
- [server.js:1003-1037](file://server.js#L1003-L1037)

#### User Interaction Handlers
- Reset stats button confirms action and resets counters/tags/activities
- Single scan button disabled while multi scan is active
- Mode label reflects device scan mode and pending single scan state

Confirmation dialog prevents accidental resets.

**Section sources**
- [server.js:587-606](file://server.js#L587-L606)
- [server.js:437-448](file://server.js#L437-L448)

### UI Components
- Buttons:
  - Reset statistics
  - Single scan
  - Start multi scan
  - Stop
- Tables:
  - Unique tags with columns: No, EPC, Read count, RSSI, Last seen
  - Activity history with columns: No, EPC, RSSI, Time
- Status indicators:
  - Online/offline text and color classes
  - Broker connected/disconnected status
  - WiFi connected/disconnected status

**Section sources**
- [server.js:216-359](file://server.js#L216-L359)
- [server.js:387-542](file://server.js#L387-L542)

## Dependency Analysis
- Client dependencies:
  - Fetch API for HTTP requests
  - EventSource for SSE
- Server dependencies:
  - http module for HTTP server
  - net module for TCP listener
  - aedes for MQTT broker
  - mqtt for bridge client

Runtime dependencies:
- Embedded HTML/CSS/JS depend on DOM APIs
- Server depends on in-memory state for snapshot building
- MQTT bridge depends on broker availability

Potential circular dependencies:
- None observed; SSE push relies on state updates triggered by MQTT messages

External integrations:
- ESP32 devices publish telemetry and status to MQTT topics
- Dashboard consumes these via bridge and broadcasts to browsers

```mermaid
graph LR
JS["Client JS"] --> FETCH["Fetch API"]
JS --> EVENTSOURCE["EventSource"]
SERVER["Node Server"] --> HTTP["http"]
SERVER --> NET["net"]
SERVER --> Aedes["aedes"]
SERVER --> MQTT["mqtt"]
MQTT --> BROKER["Local MQTT Broker"]
BROKER --> STATE["In-Memory State"]
STATE --> SSE["SSE Push"]
SSE --> JS
```

**Diagram sources**
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

**Section sources**
- [server.js:1-23](file://server.js#L1-L23)
- [server.js:1088-1200](file://server.js#L1088-L1200)
- [server.js:1202-1355](file://server.js#L1202-L1355)

## Performance Considerations
- Large tag lists:
  - Tag index capped at MAX_TRACKED_TAGS; oldest entries evicted when exceeded
  - Activities list capped at MAX_ACTIVITIES; newest entries kept
  - Sorting by lastSeenMs ensures most recent tags appear first
- Deduplication window:
  - SERVER_DEDUPE_MS prevents counting repeated EPCs within a time window
  - Duplicate counts tracked separately to avoid inflating total reads
- SSE efficiency:
  - Single snapshot object reused across endpoints and SSE push
  - Ping interval keeps connections alive without heavy payloads
- DOM updates:
  - replaceChildren clears tables efficiently before rebuilding rows
  - Avoids unnecessary reflows by batching row creation

Optimization opportunities:
- Virtualize long tables if tag/activity counts grow beyond current caps
- Debounce rapid updates during high-frequency telemetry bursts
- Use requestAnimationFrame for batched DOM writes if needed

[No sources needed since this section provides general guidance]

## Troubleshooting Guide
Common issues and resolutions:
- Dashboard shows OFFLINE:
  - Check MQTT status topic and device heartbeat
  - Verify bridge subscription and broker connectivity
- Commands not applied:
  - Ensure device discovered and deviceId set
  - Confirm MQTT bridge connected and published command
  - Validate mode value (single/multi/idle) and conflict resolution
- SSE disconnected:
  - Browser automatically reconnects; fallback fetch refreshes data
  - Proxy buffering disabled via headers; ensure no intermediary caches responses
- High memory usage:
  - Monitor tagIndex and activities caps
  - Reset statistics to clear counters and arrays

Error handling paths:
- JSON parse errors logged with context
- Network errors caught and logged
- MQTT errors and offline events logged

**Section sources**
- [server.js:632-732](file://server.js#L632-L732)
- [server.js:1191-1200](file://server.js#L1191-L1200)
- [server.js:1397-1404](file://server.js#L1397-L1404)

## Conclusion
The embedded dashboard provides a comprehensive, real-time view of ESP32 RFID operations with robust control capabilities. Its design emphasizes clarity through card-based layouts, responsive CSS, and color-coded status indicators. The JavaScript layer ensures efficient rendering and reliable updates via SSE, while server-side logic enforces deduplication, caps memory usage, and maintains idempotent command processing. For production use, consider virtualization for large datasets and additional accessibility enhancements such as explicit focus management and ARIA attributes.

[No sources needed since this section summarizes without analyzing specific files]