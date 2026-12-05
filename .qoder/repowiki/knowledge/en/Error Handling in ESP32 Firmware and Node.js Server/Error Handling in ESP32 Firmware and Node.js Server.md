---
kind: error_handling
name: Error Handling in ESP32 Firmware and Node.js Server
category: error_handling
scope:
    - '**'
source_files:
    - server.js
    - src/main.cpp
    - src/app_config.h
    - src/config_portal.cpp
---

## Overview

This repository contains two independent components — an ESP32 firmware (C++ / Arduino) and a Node.js HTTP server (`server.js`) — that communicate over HTTP. Error handling is handled informally on both sides: there are no dedicated error-type libraries, no centralized error middleware, and no `panic`/`recover` equivalents. Errors are represented as status strings, numeric HTTP codes, and console logs.

## Node.js Server (`server.js`)

### Conventions

- **No custom error classes.** The server uses plain `Error` objects only inside the embedded client-side JavaScript (the dashboard HTML), not in the Node process itself.
- **Central JSON helper** `sendJson(res, statusCode, payload)` (line 438) is the single place where HTTP responses are written. Every handler routes through it, so response shape is consistent: `{ success, message, ... }`.
- **Body parsing helper** `readJsonBody(req, res, onBody)` (line 450) centralizes input validation and error paths:
  - Enforces `MAX_BODY_SIZE = 10000` bytes → returns `413 Payload terlalu besar`.
  - Catches `JSON.parse` exceptions → returns `400 JSON tidak valid`.
  - Validates that the body is a non-null object (not an array) → returns `400 Body harus berupa objek JSON`.
  - Handles `req.on("error")` and `req.on("aborted")` with a `finished` guard to avoid double-sending responses.
- **Handler-level validation** for `/api/control` returns explicit codes:
  - `409 Conflict` when trying to start a single scan while multi scan is active.
  - `400 Bad Request` for unknown modes.
- **Global server error listener**: `server.on("error", ...)` (line 863) logs `SERVER ERROR` via `console.error`.
- **Client-side JS** (embedded in the dashboard) wraps every `fetch` call in `try/catch`, logs via `console.error`, and falls back to user-facing messages like `"Gagal mengirim perintah"` or `"Dashboard error:"`.

### Notable patterns

- No top-level `uncaughtException` / `unhandledRejection` handlers exist; uncaught errors would crash the process.
- There is no request-scoped error context or structured error envelope beyond the `success: false` + `message` pattern used by `sendJson`.

## ESP32 Firmware (`src/main.cpp`)

### Conventions

- **No exception usage.** C++ `try/catch` is not used anywhere in the firmware code path. Errors are communicated via:
  - `Serial.println(...)` log lines prefixed with tags like `[HTTP]`, `[RFID]`, `[CMD]`, `[SINGLE]`.
  - A global `String serverStatus` (line 220) holding human-readable states: `WAITING`, `WIFI OFFLINE`, `NO SERVER URL`, `SENDING`, `SEND SUCCESS`, `HTTP ERROR`, `SERVER ERROR`.
  - A global `int lastHTTPCode` (line 222) tracking the last HTTP response code, displayed on the LCD.
- **Early-return style:** functions return silently on failure rather than propagating values. Examples:
  - `sendRFIDToServer()` returns early if WiFi is disconnected or `config.serverUrl` is empty.
  - `pollServerCommand()` returns early if WiFi is disconnected or URL is empty.
  - `processFrame()` returns early for too-short frames, invalid EPC length, CRC mismatch, or inactive scan mode.
- **CRC validation** in `processFrame()` (lines 877–907) drops malformed frames and logs a throttled count of bad-tag frames per second.
- **Duplicate filtering** uses `isDuplicateEpc()` (lines 155–191) with a sliding window of 16 slots and `EPC_DUPLICATE_TTL = 5000` ms; duplicates are logged once per second.
- **Timeouts & guards:**
  - `SINGLE_SCAN_TIMEOUT = 2500` ms, `HEARTBEAT_INTERVAL = 5000`, `COMMAND_POLL_INTERVAL = 1000`, `MULTI_REFRESH_INTERVAL = 10000`.
  - `lastPollFailed` flag in `pollServerCommand()` suppresses repeated "failed to fetch command" logs.
- **NVS config validation:** `AppConfig::isValid()` (declared in `app_config.h`) enforces that SSID is present and `serverUrl` starts with `http://` or `https://`.
- **Config portal** (`config_portal.cpp`) embeds JavaScript that catches fetch failures and shows Indonesian fallback messages (`"Gagal memindai WiFi"`, `"Gagal menguji koneksi"`). It also calls `HTTPClient::errorToString(httpCode)` to render the raw error.

## Architecture Summary

| Layer | Mechanism | Example |
|-------|-----------|---------|
| Node.js server | `sendJson` helper + `readJsonBody` guard | 400/409/413 with `{success:false,message}` |
| Node.js server | `server.on("error")` listener | `console.error("SERVER ERROR:", ...)` |
| Node.js client (embedded) | `try/catch` around `fetch` | `console.error("Dashboard error:", error)` |
| ESP32 firmware | Global state flags (`serverStatus`, `lastHTTPCode`) | LCD displays status string |
| ESP32 firmware | Early return + `Serial.println` | `[HTTP] WiFi tidak terhubung` |
| ESP32 firmware | Numeric HTTP code check | `if (httpCode >= 200 && httpCode < 300)` |
| ESP32 firmware | CRC/frame-length validation | Drop malformed RFID frames |

## Constraints Observed

- Response payloads from the server consistently use `{ success, message, ... }` shape via `sendJson`; callers on the client side read `response.ok` and fall back to `console.error`.
- Input size is bounded at the server level by `MAX_BODY_SIZE = 10000` bytes; oversized bodies are rejected before parsing.
- JSON parse failures and malformed bodies are caught locally inside `readJsonBody` and converted into `400` responses rather than bubbling up.
- On the ESP32, network and protocol errors never throw; they set `serverStatus` and log via `Serial`, which is then surfaced on the LCD's "SERVER STATUS" page.
- Duplicate tag detection is enforced on both ends: the ESP32 filters within `EPC_DUPLICATE_TTL`, and the server applies `SERVER_DEDUPE_MS = 3000` deduplication in `handleEsp32Payload`.