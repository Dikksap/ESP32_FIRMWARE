---
kind: external_dependency
name: Aedes embedded MQTT broker
slug: aedes
category: external_dependency
category_hints:
    - framework_behavior
    - auth_protocol
scope:
    - '**'
---

### Identity
Aedes v1.x — an in-process MQTT broker used instead of an external broker.

### Role in this repo

### Integration points
- Broker listener created in `server.js`; `bridgeClient` connects back to it so commands published on `rsv/rfid/<device>/cmd` reach the device.
- LWT topic marks devices `offline` when they disconnect; `online` retained on connect.
- Topics follow `rsv/rfid/<deviceId>/<telemetry|status|cmd>`.

### Durable usage model
- The broker is process-scoped — state (devices, stats) is lost on restart; there is no persistence layer.
- Auth is optional; if credentials are configured on the ESP32 side, the broker must be started with matching `allowUnauthenticated` settings.