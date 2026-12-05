# POST /api/reset

<cite>
**Referenced Files in This Document**
- [server.js](file://server.js)
</cite>

## Table of Contents
1. [Introduction](#introduction)
2. [Endpoint Summary](#endpoint-summary)
3. [Request](#request)
4. [Response](#response)
5. [Statistics Reset Behavior](#statistics-reset-behavior)
6. [Safety and Impact](#safety-and-impact)
7. [Client Implementation Examples](#client-implementation-examples)
8. [Error Handling](#error-handling)
9. [Operational Notes](#operational-notes)
10. [Conclusion](#conclusion)

## Introduction
The `POST /api/reset` endpoint clears RFID reading statistics and counters maintained by the Node.js server. It is intended for dashboard operators who want to reset monitoring metrics without restarting the process. The operation affects in-memory counters, tag index state, and recent activity history exposed through other endpoints such as `/api/data` and `/api/events`.

## Endpoint Summary
- HTTP method: `POST`
- URL pattern: `/api/reset`
- Authentication: Not implemented in this server; treat as a privileged administrative action
- Request body: None required
- Response format: JSON object with `success` and `message` fields

This endpoint is registered inside the main HTTP request handler and returns an immediate success response after resetting internal state.

**Section sources**
- [server.js:1315-1337](file://server.js#L1315-L1337)

## Request
- Method: `POST`
- Path: `/api/reset`
- Headers: No special headers are required
- Body: Empty or omitted

The client should send a simple POST request without a JSON payload. The server does not parse a body for this route.

```mermaid
sequenceDiagram
participant Client as "Dashboard Client"
participant Server as "Node.js HTTP Server"
participant State as "In-Memory Statistics"
Client->>Server : "POST /api/reset"
Server->>State : "Reset totalPackets, totalReads, duplicateReads"
Server->>State : "Clear activities array"
Server->>State : "Replace tagIndex Map"
Server->>State : "Reset duplicate counters and timestamps"
Server-->>Client : "200 OK { success : true, message }"
```

**Diagram sources**
- [server.js:1315-1337](file://server.js#L1315-L1337)

**Section sources**
- [server.js:1315-1337](file://server.js#L1315-L1337)

## Response
On success, the server responds with HTTP status `200` and a JSON body containing:
- `success`: boolean indicating whether the reset completed
- `message`: human-readable confirmation string

Example response shape:
```json
{
  "success": true,
  "message": "Statistik pembacaan dibersihkan"
}
```

The dashboard uses this `message` field to update its command information area and then refreshes the dashboard view.

**Section sources**
- [server.js:1333-1336](file://server.js#L1333-L1336)
- [server.js:587-606](file://server.js#L587-L606)

## Statistics Reset Behavior
The endpoint resets the following in-memory state:
- `totalPackets`: Total number of packets received from the device
- `totalReads`: Total number of unique RFID reads accepted after deduplication
- `duplicateReads`: Count of frames rejected as duplicates within the deduplication window
- `activities`: Array of recent RFID read events shown in the dashboard
- `tagIndex`: Map of EPC to per-tag statistics used for deduplication and unique tag tracking
- Duplicate-related counters and timestamps:
  - `duplicateLogCount`
  - `lastDuplicateLogAt`
  - `lastActivityAt`

After resetting, the server broadcasts a new snapshot so connected dashboards immediately reflect cleared values.

```mermaid
flowchart TD
Start(["POST /api/reset"]) --> ClearCounters["Reset totalPackets<br/>totalReads<br/>duplicateReads"]
ClearCounters --> ClearActivities["Clear activities array"]
ClearActivities --> ReplaceTagIndex["Replace tagIndex Map"]
ReplaceTagIndex --> ResetDuplicateState["Reset duplicateLogCount<br/>lastDuplicateLogAt<br/>lastActivityAt"]
ResetDuplicateState --> Broadcast["Broadcast updated snapshot"]
Broadcast --> Respond["Return 200 with success and message"]
```

**Diagram sources**
- [server.js:1315-1337](file://server.js#L1315-L1337)

**Section sources**
- [server.js:24-37](file://server.js#L24-L37)
- [server.js:800-887](file://server.js#L800-L887)
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1315-1337](file://server.js#L1315-L1337)

## Safety and Impact
- Irreversible during runtime: There is no undo mechanism. Once statistics are reset, historical counts and activity logs are lost until new data arrives.
- Ongoing monitoring continues: The MQTT bridge and SSE stream remain active. New readings will repopulate counters and the activity list.
- Dashboard consistency: Because the same snapshot is used by both `/api/data` and SSE, clients receive consistent views after reset.
- Risk of accidental loss: Since there is no authentication, any client that can reach the server can trigger a reset. Treat this endpoint as administrative-only and restrict network access accordingly.
- Deduplication window remains unchanged: The server-side deduplication window (`SERVER_DEDUPE_MS`) is not reset; only counters and indexes are cleared.

**Section sources**
- [server.js:17-22](file://server.js#L17-L22)
- [server.js:930-977](file://server.js#L930-L977)
- [server.js:1315-1337](file://server.js#L1315-L1337)

## Client Implementation Examples
Use a confirmation dialog before calling the endpoint. After receiving the response, display the message and refresh the dashboard.

Recommended flow:
1. Show a confirmation dialog explaining that all RFID statistics will be deleted.
2. If confirmed, send `POST /api/reset` with no body.
3. Parse the JSON response.
4. Display `result.message` in the UI.
5. Refresh the dashboard via polling or SSE.

```mermaid
sequenceDiagram
participant User as "Operator"
participant UI as "Dashboard UI"
participant API as "POST /api/reset"
participant Server as "Server State"
User->>UI : "Click Reset Statistics"
UI->>User : "Confirm deletion of RFID statistics?"
User-->>UI : "Confirm"
UI->>API : "POST /api/reset (no body)"
API->>Server : "Reset counters and indexes"
Server-->>API : "200 { success : true, message }"
API-->>UI : "JSON result"
UI->>UI : "Show message and refresh dashboard"
```

**Diagram sources**
- [server.js:587-606](file://server.js#L587-L606)
- [server.js:1315-1337](file://server.js#L1315-L1337)

**Section sources**
- [server.js:587-606](file://server.js#L587-L606)

## Error Handling
- Network errors: Catch fetch failures and show a user-friendly error message.
- Non-JSON responses: Validate that the response contains `success` and `message`.
- Unexpected status codes: Treat anything other than `200` as a failure and surface the status code and message if available.
- Idempotency: Calling the endpoint multiple times is safe; it simply resets already-cleared state.

Suggested client behavior:
- Always wrap the call in try/catch.
- Check `response.ok` before parsing JSON.
- Update the UI with either the success message or an error notification.
- Avoid rapid repeated calls without user intent.

**Section sources**
- [server.js:587-606](file://server.js#L587-L606)

## Operational Notes
- Use this endpoint when starting a new monitoring session or after troubleshooting.
- Do not rely on it for audit trails; consider logging reset events externally if needed.
- Restrict access to trusted networks or add authentication at a reverse proxy layer.
- Monitor dashboard updates after reset to confirm that counters begin incrementing again.

[No sources needed since this section provides general guidance]

## Conclusion
`POST /api/reset` provides a straightforward way to clear RFID monitoring statistics and recent activity history. It is irreversible at runtime and should be protected by operational controls. Clients should confirm intent, handle errors gracefully, and refresh the dashboard after a successful reset.

[No sources needed since this section summarizes without analyzing specific files]