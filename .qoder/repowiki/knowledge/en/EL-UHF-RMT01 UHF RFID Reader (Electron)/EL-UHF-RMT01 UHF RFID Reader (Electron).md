---
kind: external_dependency
name: EL-UHF-RMT01 UHF RFID Reader (Electron)
slug: el-uhf-rmt01
category: external_dependency
category_hints:
    - vendor_identity
    - sdk_real_api
scope:
    - '**'
---

### Identity
UHF RFID reader manufactured by Electron (docs.electron.id), connected to the ESP32 over UART2 at 115200 8N1.

### Role in this repo

### Integration points
- Notifications are type `0x02`, command `0x22`; error response is `0x01 FF 0x15` (no tag / CRC error).
- RSSI is a signed hex dBm value; PC word encodes EPC length (`bits 15..11 × 2`).

### Durable usage model
- Multiple Inventory (`0x27`) makes the reader stream notifications on its own; the firmware only re-sends `0x27` after ~10 s of silence (when CNT exhausts). Do NOT poll `0x22` repeatedly — that was the original bug that capped throughput at ~1.4 tags/s and left the reader streaming while the device reported IDLE.
- Stop must be issued with `0x28` when leaving MULTI or on boot.
- Verify exact frame layout and command set against the official docs referenced in the conversation (https://docs.electron.id/el-uhf-rmt01/index.html and https://electron.id/protocol/el-uhf-rmt01-protocol/).