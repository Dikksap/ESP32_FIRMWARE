---
kind: design
name: Introduce idle/multi/single scan modes with a single-scan trigger
source: session
category: adr
---

# Introduce idle/multi/single scan modes with a single-scan trigger

_Source: coding plans from commit period 5b5afa7 → 1e21ee9 — records intent at planning time; the implementation may lag or differ._

**Status:** accepted

## Context
Previously the ESP32 scanned continuously once connected. Operators needed to be able to stop scanning, resume continuous scanning, and request exactly one inventory pass without redeploying firmware.

## Decision drivers
- operator control over scan lifecycle
- preserve existing continuous scan behavior
- single-shot inventory must not leak into activity history

## Considered options
- **Always-on scan with a remote stop flag only** _(rejected)_ — pros: simplest change; cons: cannot request a single inventory pass; no explicit idle state
- **Three-mode state machine (idle, multi, single) driven by server command** — pros: explicit idle default, continuous multi scan, one-shot single scan with timeout and ack; cons: more state on both sides, requires event, scan, and cmdSeq fields in the POST payload

## Decision
Define SCAN_IDLE and SCAN_MULTI on the ESP32 plus a singlePending and singleScanActive pair. POST /api/control accepts idle, multi, or single; single sets singlePending=true while keeping scanMode=idle and increments commandSeq. On ack (event=tag or single_done with matching cmdSeq) the server clears singlePending. A 2500 ms SINGLE_SCAN_TIMEOUT guarantees termination even if no tag is seen.

## Consequences
Boot default is IDLE, so no inventory runs until explicitly commanded. Multi scan keeps the existing 700 ms interval and 5 s EPC dedup. Single scan emits either event=tag (one activity entry) or event=single_done (logged but not added to activities). The LCD gains a SCAN MODE page showing IDLE, MULTI, or SINGLE.