---
kind: business_term
name: Business Glossary
category: business_term
scope:
    - '**'
---

### EPC
- Definition：Electronic Product Code — the unique identifier extracted from an RFID tag payload; this project parses it from the EL-UHF-RMT01 inventory frame (parameter bytes starting at offset 3) and POSTs it as the `rfid` field of the JSON heartbeat/report.

### RSV-RFID-SETUP
- Definition：The AP SSID broadcast by the ESP32 while in configuration mode; devices connect to it (password `rsvrfid2024`) to reach the captive-portal setup page at `http://192.168.4.1`.
- Aliases：hotspot SSID

### Mode Setting
- Definition：Configuration mode (`MODE_CONFIG`) in which the ESP32 runs its own AP `RSV-RFID-SETUP` and serves the setup portal; RFID scanning and server POSTs are paused until a valid config is saved, at which point the device switches to Mode Scan.
- Aliases：setup mode、config mode

### Mode Scan
- Definition：Operational mode (`MODE_SCAN`) in which the ESP32 connects to the configured office WiFi, performs RFID inventory every ~700 ms, filters duplicate EPCs within a 5 s TTL, and POSTs results to the configured server URL; the built-in hotspot is disconnected once this mode starts.
- Aliases：scan mode

### NVS
- Definition：Non-volatile storage on the ESP32 used via the Arduino `Preferences` API under the namespace `rfidcfg` to persist SSID, password, and server URL across power cycles; wiped with `pio run -t erase`.
- Aliases：NVS store、Preferences

### EPC duplikat diabaikan
- Definition：Serial log emitted when an already-seen EPC arrives within the 5-second deduplication window; such readings are dropped without incrementing the counter or sending an HTTP POST.

### SEND SUCCESS
- Definition：`serverStatus` value set when the HTTP POST to the configured server returns a 2xx code; displayed on the LCD's SERVER STATUS page as proof that the tag was accepted by the backend.

### SIMPAN & HUBUNGKAN
- Definition：Label of the submit button on the setup portal; validates SSID/password/server URL, attempts a 15-second WiFi connection test, persists the result to NVS, then automatically switches to scan mode about 1.2 s later so the success page reaches the phone.

### Hapus Konfigurasi
- Definition：Button on the setup portal that erases the stored NVS configuration, forcing the device back into configuration mode on next boot.

### Cek
- Definition：Button placed next to the server URL field on the setup portal; triggers `POST /test`, which temporarily connects to the candidate WiFi (max 15 s) and probes the server URL with a GET (5 s timeout), returning `{ok, httpCode, ip, message}` rendered in a colored box.
