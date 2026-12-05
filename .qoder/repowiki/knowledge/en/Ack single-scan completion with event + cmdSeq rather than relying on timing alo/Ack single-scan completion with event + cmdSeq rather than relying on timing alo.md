---
kind: design
name: Ack single-scan completion with event + cmdSeq rather than relying on timing alone
source: session
category: adr
---

# Ack single-scan completion with event + cmdSeq rather than relying on timing alone

_Source: coding plans from commit period 1e21ee9 → 1de1b40 — records intent at planning time; the implementation may lag or differ._

**Status:** accepted

## Context
A single inventory must complete exactly once and then return to idle. Relying only on the 2500 ms `SINGLE_SCAN_TIMEOUT` could leave `singleScanActive` stuck if the reader never reports 'no tag', or could double-count a tag that arrives after the timeout.

## Decision drivers
- idempotent command application
- exact-once single scan guarantee
- tolerance for older firmware that lacks the new fields

## Considered options
- **Timeout-only finish** — pros: simplest implementation; cons: risk of leaving `singleScanActive` set forever if the reader stalls; no explicit completion signal to the server
- **Event-driven finish with `cmdSeq` ack** — pros: `tag` and `single_done` events let the server clear `singlePending`; `cmdSeq >= commandSeq` makes the ack idempotent and robust against retransmissions; old firmware falls through to the timeout as a safety net; cons: requires firmware and server to be updated together for full behaviour
- **Server-side timeout on `singlePending`** — pros: centralised state; cons: device would keep scanning indefinitely until the server times out

## Decision
Firmware sends `event: "tag"` or `event: "single_done"` with `cmdSeq` on every `POST /api/esp32`; the server clears `singlePending` when `cmdSeq >= commandSeq`. The 2500 ms timeout remains as a fallback guard, and `processFrame()` calls `finishSingleScan()` on both the 'no tag' frame and the first valid EPC.

## Consequences
Single scans are guaranteed to complete exactly once even across network retries. If the server is not updated, the device still times out after 2.5 s, but `singlePending` will never be cleared — the next poll re-applies the same command, which is harmless because `seq == serverCommandSeq` is ignored. A secondary server-side deduplication (reject activity if same EPC within 3000 ms) protects against duplicate entries from legacy firmware.