---
kind: external_dependency
name: PubSubClient MQTT client (firmware)
slug: pubsubclient
category: external_dependency
category_hints:
    - client_constraint
scope:
    - '**'
---

### Identity
PubSubClient v2.8 (declared in `platformio.ini` as `knolleary/PubSubClient@^2.8`), the ESP32-side MQTT client.

### Role in this repo
Replaced the old HTTP transport (`POST /api/esp32` + `GET /command`) with MQTT publish/subscribe. Device publishes `rsv/rfid/<device>/telemetry` and `status`; subscribes to `rsv/rfid/<device>/cmd`.

### Stable constraint
`PubSubClient::publish` supports QoS 0 only — tag events are best-effort. Reliability comes from the 5 s heartbeat (full state) and retained commands. Upgrading to QoS 1 or TLS requires swapping the client library rather than adding retries.