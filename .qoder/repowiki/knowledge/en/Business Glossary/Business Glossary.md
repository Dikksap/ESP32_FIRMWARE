---
kind: business_term
name: Business Glossary
category: business_term
scope:
    - '**'
---

### EPC
- Definition：Electronic Product Code — the unique identifier carried by each Gen2 RFID tag. In this project it is transmitted as a 24-character uppercase hex string (e.g. `E2806915000050209293C186`), derived from the PC/EPC field of the reader notification frame. It is the primary key for deduplication and the value shown on the dashboard.
- Aliases：kode EPC、EPC code

### RSSI
- Definition：Received Signal Strength Indicator reported by the reader in each notification frame. Stored as a signed hex value representing dBm (e.g. `C0` ≈ −64 dBm, `D0`–`B0` ≈ −48 to −56 dBm). Used here as a rough proximity indicator; values around `C0`/`BF` indicate weak coupling or stacked labels.
- Aliases：signal strength、RSSI dBm

### PC
- Definition：Parameter Count / EPC length word carried in the notification frame. Its upper bits encode the EPC length in words (`bits 15..11 × 2`); for the test tags `PC=3000` means 6 words = 12 bytes of EPC. The firmware cross-checks this against the actual PL-derived EPC length to reject malformed frames.
- Aliases：PC word、parameter count

### Single Scan
- Definition：Scan mode where the firmware issues one `0x22` inventory cycle and reports exactly one tag (or none, via `event:"single_done"`). Controlled from the dashboard via `POST /api/control {mode:"single"}`; the device polls `GET /api/esp32/command` every second and clears `singlePending` on the matching ack.
- Aliases：single scan、scan tunggal

### Multi Scan
- Definition：Scan mode where the firmware sends `0x27` once and lets the reader stream notifications continuously. The firmware re-sends `0x27` only after ~10 s of silence (when CNT exhausts) and issues `0x28` stop when leaving MULTI or on boot. Controlled via `POST /api/control {mode:"multi"}`.
- Aliases：multi scan、scan multi、multiple inventory

### Setup Mode
- Definition：Configuration mode where the ESP32 acts as an AP named `RSV-RFID-SETUP` (WPA2, password `rsvrfid2024`) at `http://192.168.4.1`. The captive portal accepts SSID, password, and server URL, validates them, attempts a 15 s WiFi connection, then persists to NVS and switches to Scan mode. Entered automatically on first boot or when saved config fails to connect; re-entered by holding BOOT 3 s during scan mode.
- Aliases：setup mode、config portal、hotspot mode、MODE_CONFIG

### Scan Mode
- Definition：Operational mode where the ESP32 is a STA on the office LAN, running RFID scanning and publishing telemetry/status over MQTT. Scanning stays IDLE until the dashboard pushes a command. Entered automatically when saved config exists and WiFi connects; exited by holding BOOT 3 s.
- Aliases：scan mode、MODE_SCAN

### Dedupe Window
- Definition：Time window used to suppress repeated EPC reports. On the firmware side `EPC_DUPLICATE_TTL = 5000` ms with a 10-slot round-robin cache; on the server side `SERVER_DEDUPE_MS = 10000` ms with a per-EPC Map. A tag that stays in range is re-reported only after the TTL expires.
- Aliases：dedupe window、EPC duplicate filter、filter EPC

### Tag Unik
- Definition：Dashboard metric counting distinct EPCs currently tracked in `tagIndex` (bounded at `MAX_TRACKED_TAGS = 300`). Each entry holds `count`, `rssi`, `pc`, `firstSeen`, `lastSeen`; oldest entries are evicted when the limit is exceeded.
- Aliases：unique tag count、Daftar Tag Unik

### EPC Duplikat
- Definition：Dashboard metric counting EPC reports suppressed by the server-side dedupe window. Incremented when the same EPC arrives within `SERVER_DEDUPE_MS` of its last seen time; logged as `[RFID DUPLIKAT]`.
- Aliases：duplicate reads、EPC duplikat

### LWT
- Definition：Last Will and Testament message used by the MQTT broker to mark a device `offline` when its TCP connection drops. The device publishes `online` retained on connect and `offline` retained on disconnect, which drives the dashboard ONLINE/OFFLINE badge.
- Aliases：last will、LWT offline

### SSE Push
- Definition：Server-Sent Events endpoint `GET /api/events` that streams a JSON snapshot to the browser whenever state changes, replacing the previous 1-second polling loop. The dashboard opens an `EventSource` and calls `renderDashboard()` on each message.
- Aliases：events SSE、realtime push

### frame_ditolak
- Definition：Counter of inventory notification frames rejected by the validation gate (bad checksum, tag-CRC mismatch, wrong EPC length vs PC, non-hex EPC). These frames are counted and logged but never published or deduplicated — they represent wire corruption or a module-revision CRC convention difference.
- Aliases：rejected frames、frame dibuang

### CRC TAG SALAH
- Definition：Validation verdict emitted when the tag's own CRC (1's complement CRC-16/CCITT over `PC+EPC`) does not match the two CRC bytes carried in the frame. Indicates bit errors on the serial link between reader and ESP32, typically caused by long/loose jumpers, supply sag during RF bursts, or baud-rate mismatch.
- Aliases：CRC tag tidak cocok、CRC tag salah

### Select (0x0C)
- Definition：Optional reader command discussed as a way to restrict the UHF reader to a single target EPC (mask-based select), so only one label in a batch/gulungan is reported. Not yet implemented — would require storing the target EPC in the portal or receiving it from the dashboard.
- Aliases：select command、0x0C
