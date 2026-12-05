---
kind: design
name: Use server-polling for ESP32 scan control instead of push
source: session
category: adr
---

# Use server-polling for ESP32 scan control instead of push

_Source: coding plans from commit period 1e21ee9 → 1de1b40 — records intent at planning time; the implementation may lag or differ._

**Status:** accepted

## Context
The existing architecture is one-way: the ESP32 only POSTs to `server.js`, so there was no way to stop or trigger scans from the dashboard. The ESP32 does not run a web server while scanning, so it cannot accept inbound connections.

## Decision drivers
- ESP32 has no inbound listener during scan mode
- keep latency under ~1 s without adding a reverse-proxy or WebSocket layer
- avoid changing the existing `POST /api/esp32` path used by portal setup

## Considered options
- **Server pushes commands to ESP32 (WebSocket / long-poll)** _(rejected)_ — pros: lower command latency, true push semantics; cons: ESP32 would need an inbound HTTP/WebSocket server; adds complexity and a new failure mode on the device
- **Polling `GET /api/esp32/command` every 1 s** — pros: no changes to ESP32 networking model, reuses existing outbound-only connection, simple idempotent seq-based sync; cons: up to ~1 s command latency; extra GET per second per device
- **No remote control at all** — pros: no code change; cons: cannot stop runaway scans or request single inventories from the UI

## Decision
Add `GET /api/esp32/command` polled every 1 s from `src/main.cpp` (`pollServerCommand()`), with `scanMode` (`idle`/`multi`) and a one-shot `single` flag plus an incrementing `commandSeq`. Commands are applied idempotently in `applyServerCommand()` and acknowledged via the `cmdSeq` field carried on every `POST /api/esp32` payload.

## Consequences
Command latency is bounded by the poll interval (~1 s) rather than being instant. Server restart resets `commandSeq` to 0, so devices fall back to IDLE until they re-sync — acceptable because idle is the safe default. Backward compatibility is preserved: old firmware payloads without `event`/`scan`/`cmdSeq` are still accepted, and the server ignores unknown fields. A 409 rejects `single` when already in `multi`, preventing conflicting states.