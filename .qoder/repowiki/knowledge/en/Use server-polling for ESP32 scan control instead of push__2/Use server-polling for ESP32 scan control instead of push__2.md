---
kind: design
name: Use server-polling for ESP32 scan control instead of push
source: session
category: adr
---

# Use server-polling for ESP32 scan control instead of push

_Source: coding plans from commit period 5b5afa7 → 1e21ee9 — records intent at planning time; the implementation may lag or differ._

**Status:** accepted

## Context
The existing architecture is one-way: the ESP32 only POSTs to server.js, so there was no way to tell a running device to start, stop, or do a single inventory. The ESP32 does not run a web server while scanning, so the server cannot push commands to it.

## Decision drivers
- ESP32 has no inbound listener during scan
- command latency under 1 s acceptable
- no new network topology required

## Considered options
- **Server pushes commands to ESP32 (e.g. WebSocket or long-poll from server)** _(rejected)_ — pros: lower command latency, event-driven; cons: requires ESP32 to open an inbound connection and hold state; adds a second persistent channel and a new failure mode
- **Polling on GET /api/esp32/command every 1 s** — pros: works with outbound-only ESP32, trivial to implement, fits existing WiFi setup; cons: up to ~1 s command latency, extra HTTP request per second

## Decision
Add GET /api/esp32/command polled by src/main.cpp every COMMAND_POLL_INTERVAL (1000 ms); the endpoint returns mode, single, and seq without mutating state. Commands are applied idempotently via cmdSeq so a stale poll never re-applies an older command.

## Consequences
Command latency is bounded by the poll interval (~1 s). If the server restarts, in-memory scanMode, singlePending, and commandSeq are lost and devices fall back to IDLE, which is accepted as safe because the default boot state is IDLE. Deploy order matters: update server.js before flashing firmware, otherwise /command is missing and devices stay idle.