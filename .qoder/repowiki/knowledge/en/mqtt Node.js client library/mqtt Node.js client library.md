---
kind: external_dependency
name: mqtt Node.js client library
slug: mqtt-nodejs-client
category: external_dependency
scope:
    - '**'
---

### Identity
mqtt v5.17.x (`package.json` dependency), used as the server-side MQTT client.

### Role in this repo
Creates `bridgeClient` that connects to the local Aedes broker on port 1883, subscribing to `rsv/rfid/#` so commands published by the dashboard reach the device and device telemetry reaches the dashboard logic.