---
kind: design
name: Extend ESP32 POST payload with event/scan/cmdSeq while keeping backward compatibility
source: session
category: adr
---

# Extend ESP32 POST payload with event/scan/cmdSeq while keeping backward compatibility

_Source: coding plans from commit period 5b5afa7 → 1e21ee9 — records intent at planning time; the implementation may lag or differ._

**Status:** accepted

## Context
Adding scan control requires the device to report its current scan mode and acknowledge which command it acted on, but old firmware must still be accepted by the server.

## Decision drivers
- backward-compatible wire format
- idempotent command application
- robust body parsing for non-ASCII payloads

## Considered options
- **New separate endpoint for control plus a new payload schema** _(rejected)_ — pros: clean separation; cons: breaks the existing POST /api/esp32 contract; requires portal URL changes
- **Augment existing POST /api/esp32 with optional event, scan, and cmdSeq fields** — pros: keeps the same path used by the portal setup, ignores unknown fields on the server side; cons: payload grows; server must tolerate legacy JSON

## Decision
Keep POST /api/esp32 unchanged in path. Add event (heartbeat, tag, or single_done), scan (idle or multi), and cmdSeq to the JSON body. The server reads the body as a Buffer to avoid truncating non-ASCII characters, enforces MAX_BODY_SIZE (413), handles aborted and error events, and ignores unknown fields so legacy firmware continues to work.

## Consequences
Legacy firmware is accepted verbatim; new features require both server and firmware updated. Server-side deduplication rejects duplicate EPC within 3000 ms as a safety net against older firmware. Command sequencing via cmdSeq makes apply-idempotent across retries and server restarts.