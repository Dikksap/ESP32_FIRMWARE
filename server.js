
const http = require("http");
const net = require("net");

const { Aedes } = require("aedes");
const mqtt = require("mqtt");

// Port bisa dioverride lewat env supaya mudah diuji atau
// dijalankan berdampingan dengan instans lain.
const PORT = Number(process.env.PORT) || 3000;

// Broker MQTT tertanam di proses yang sama dengan dashboard.
// ESP32 cukup mengarah ke IP komputer ini, port 1883.
const MQTT_PORT = Number(process.env.MQTT_PORT) || 1883;
const TOPIC_BASE = "rsv/rfid";

const OFFLINE_TIMEOUT = 15000;
const MAX_BODY_SIZE = 10000;
const MAX_ACTIVITIES = 20;
const SERVER_DEDUPE_MS = 10000;
const MAX_TRACKED_TAGS = 300;
const SSE_PING_MS = 20000;

let latestData = null;
let totalPackets = 0;
let totalReads = 0;
let duplicateReads = 0;
let activities = [];
let lastActivityAt = 0;

// INDEKS TAG UNIK (EPC -> statistik)
// Memakai Map supaya dedupe tidak hanya membandingkan
// entri terakhir: pola A-B-A-B tetap terdeteksi.

let tagIndex = new Map();
let duplicateLogCount = 0;
let lastDuplicateLogAt = 0;

// KONTROL SCAN DARI DASHBOARD

let scanMode = "idle";         // "idle" | "multi"
let singlePending = false;     // trigger single scan sekali jalan

// Nomor perintah dimulai dari detik epoch, bukan 0. Perangkat
// menolak seq yang sama dengan seq terakhirnya, sehingga seq
// yang kembali ke 0 setelah server restart bisa diabaikan.
// Nilai epoch masih muat di uint32_t sampai tahun 2106.

let commandSeq = Math.floor(Date.now() / 1000);

let commandUpdatedAt = null;
let lastCommandResult = "";

// STATE MQTT

let bridgeClient = null;           // klien MQTT milik server ini
let brokerServer = null;           // listener TCP broker MQTT

let deviceId = null;               // perangkat terakhir yang mengirim data
let deviceStatus = "offline";      // dari topik status (termasuk LWT)
let deviceAddress = "";            // IP perangkat dari koneksi MQTT

const deviceAddresses = new Map(); // clientId -> remoteAddress
const sseClients = new Set();      // klien dashboard EventSource

const dashboard = `
<!DOCTYPE html>
<html lang="id">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>RSV RFID Monitor</title>

  <style>
    body {
      font-family: Arial, sans-serif;
      background: #f5f5f5;
      color: #222;
      margin: 0;
    }

    header {
      background: white;
      padding: 20px;
      border-bottom: 1px solid #ddd;
    }

    main {
      max-width: 1000px;
      margin: 25px auto;
      padding: 0 15px;
    }

    .status {
      font-weight: bold;
    }

    .online {
      color: green;
    }

    .offline {
      color: red;
    }

    .summary {
      display: flex;
      gap: 15px;
      flex-wrap: wrap;
      margin: 20px 0;
    }

    .card {
      background: white;
      border: 1px solid #ddd;
      padding: 15px;
      flex: 1;
      min-width: 150px;
    }

    .number {
      font-size: 24px;
      font-weight: bold;
      margin-top: 10px;
    }

    section {
      background: white;
      border: 1px solid #ddd;
      padding: 18px;
      margin-bottom: 20px;
    }

    .epc {
      font-family: Consolas, monospace;
      font-size: 20px;
      font-weight: bold;
      overflow-wrap: anywhere;
      margin: 15px 0;
    }

    .info {
      margin: 10px 0;
    }

    .controls {
      display: flex;
      gap: 10px;
      flex-wrap: wrap;
      margin-top: 10px;
    }

    .controls button {
      padding: 10px 16px;
      border: 1px solid #ccc;
      background: white;
      color: #222;
      cursor: pointer;
      font-size: 14px;
    }

    .controls button:disabled {
      opacity: 0.5;
      cursor: not-allowed;
    }

    .controls button.danger {
      background: #dc2626;
      border-color: #dc2626;
      color: white;
    }

    table {
      width: 100%;
      border-collapse: collapse;
      margin-top: 15px;
    }

    th, td {
      padding: 10px;
      border: 1px solid #ddd;
      text-align: left;
      font-size: 13px;
      overflow-wrap: anywhere;
    }

    th {
      background: #eee;
    }

    footer {
      text-align: center;
      padding: 20px;
      color: #666;
      font-size: 12px;
    }

    @media (max-width: 600px) {
      .summary {
        display: block;
      }

      .card {
        margin-bottom: 10px;
      }

      table {
        font-size: 12px;
      }
    }
  </style>
</head>

<body>

<header>
  <h2>RSV RFID Monitor</h2>
  <div>ESP32 UHF RFID Monitoring - realtime MQTT</div>
</header>

<main>

  <section>
    <h3>Status Perangkat</h3>
    <div id="status" class="status offline">OFFLINE</div>
  </section>

  <div class="summary">

    <div class="card">
      Total Paket
      <div class="number" id="totalPackets">0</div>
    </div>

    <div class="card">
      Total RFID Read
      <div class="number" id="totalReads">0</div>
    </div>

    <div class="card">
      Tag Unik
      <div class="number" id="uniqueTagCount">0</div>
    </div>

    <div class="card">
      EPC Duplikat
      <div class="number" id="duplicateReads">0</div>
    </div>

    <div class="card">
      IP ESP32
      <div class="number" id="deviceIp">-</div>
    </div>

  </div>

  <div class="controls">
    <button class="danger" onclick="resetStats()">Reset Statistik</button>
  </div>

  <section>
    <h3>Kontrol Scan</h3>

    <div class="info">
      Mode Perangkat: <span id="deviceMode">-</span>
    </div>

    <div class="controls">
      <button id="singleBtn" onclick="sendCommand('single')">Single Scan</button>
      <button onclick="sendCommand('multi')">Mulai Multi Scan</button>
      <button class="danger" onclick="sendCommand('idle')">Stop</button>
    </div>

    <div class="info" id="commandInfo">-</div>
  </section>

  <section>
    <h3>RFID Terakhir Dibaca</h3>

    <div class="epc" id="rfidData">
      Belum ada tag RFID
    </div>

    <div class="info">
      RSSI: <span id="rssi">-</span>
    </div>

    <div class="info">
      PC: <span id="pc">-</span>
    </div>

    <div class="info">
      Waktu: <span id="rfidTime">-</span>
    </div>
  </section>

  <section>
    <h3>Informasi ESP32</h3>

    <div class="info">
      Device: <span id="deviceName">-</span>
    </div>

    <div class="info">
      Device ID: <span id="deviceId">-</span>
    </div>

    <div class="info">
      Broker MQTT: <span id="brokerStatus">-</span>
    </div>

    <div class="info">
      Counter: <span id="counter">-</span>
    </div>

    <div class="info">
      Status WiFi: <span id="wifiStatus">-</span>
    </div>

    <div class="info">
      Terakhir Terhubung: <span id="lastSeen">-</span>
    </div>
  </section>

  <section>
    <h3>Daftar Tag Unik</h3>

    <table>
      <thead>
        <tr>
          <th>No</th>
          <th>EPC</th>
          <th>Terbaca</th>
          <th>RSSI</th>
          <th>Terakhir</th>
        </tr>
      </thead>

      <tbody id="uniqueTags">
        <tr>
          <td colspan="5">Belum ada tag</td>
        </tr>
      </tbody>
    </table>
  </section>

  <section>
    <h3>Riwayat Pembacaan RFID</h3>

    <table>
      <thead>
        <tr>
          <th>No</th>
          <th>EPC</th>
          <th>RSSI</th>
          <th>Waktu</th>
        </tr>
      </thead>

      <tbody id="activities">
        <tr>
          <td colspan="4">Belum ada data RFID</td>
        </tr>
      </tbody>
    </table>
  </section>

</main>

<footer>
  RSV RFID Monitoring - Node.js Server
</footer>

<script>
async function updateDashboard() {
  try {
    const response = await fetch("/api/data", {
      cache: "no-store"
    });

    if (!response.ok) {
      throw new Error("Gagal mengambil data");
    }

    renderDashboard(await response.json());

  } catch (error) {
    console.error("Dashboard error:", error);
  }
}

// Snapshot yang sama dipakai endpoint /api/data dan push SSE,
// jadi tampilan tidak pernah berbeda antar kanal.
function renderDashboard(data) {

  // Jaga dashboard tetap hidup bila snapshot cacat

  try {

    const status = document.getElementById("status");

    status.textContent = data.online ? "ONLINE" : "OFFLINE";
    status.className = data.online
      ? "status online"
      : "status offline";

    document.getElementById("totalPackets").textContent =
      data.totalPackets;

    document.getElementById("totalReads").textContent =
      data.totalReads;

    document.getElementById("deviceIp").textContent =
      data.ip || "-";

    document.getElementById("uniqueTagCount").textContent =
      data.uniqueTagCount ?? 0;

    document.getElementById("duplicateReads").textContent =
      data.duplicateReads ?? 0;

    document.getElementById("deviceName").textContent =
      data.device || "-";

    document.getElementById("deviceId").textContent =
      data.deviceId || "-";

    document.getElementById("brokerStatus").textContent =
      data.brokerConnected
        ? "Connected (" + data.brokerPort + ")"
        : "Disconnected";

    document.getElementById("counter").textContent =
      data.counter ?? "-";

    document.getElementById("wifiStatus").textContent =
      data.online ? "Connected" : "Disconnected";

    document.getElementById("lastSeen").textContent =
      data.lastSeen
        ? new Date(data.lastSeen).toLocaleString("id-ID")
        : "-";

    const deviceModeLabel = document.getElementById("deviceMode");

    if (data.singlePending) {
      deviceModeLabel.textContent = "MENUNGGU SINGLE SCAN";
    } else if (data.deviceScanMode === "multi") {
      deviceModeLabel.textContent = "MULTI SCAN";
    } else {
      deviceModeLabel.textContent = "IDLE";
    }

    document.getElementById("singleBtn").disabled =
      data.scanMode === "multi";

    document.getElementById("commandInfo").textContent =
      data.lastCommandResult
        ? data.lastCommandResult + " (#" + data.commandSeq + ")"
        : "-";

    document.getElementById("rfidData").textContent =
      data.rfid || "Belum ada tag RFID";

    document.getElementById("rssi").textContent =
      data.rssi || "-";

    document.getElementById("pc").textContent =
      data.pc || "-";

    document.getElementById("rfidTime").textContent =
      data.rfidLastSeen
        ? new Date(data.rfidLastSeen).toLocaleString("id-ID")
        : "-";

    const uniqueBody = document.getElementById("uniqueTags");
    uniqueBody.replaceChildren();

    const tagList = data.tags || [];

    if (tagList.length === 0) {
      const row = document.createElement("tr");
      const cell = document.createElement("td");

      cell.colSpan = 5;
      cell.textContent = "Belum ada tag";

      row.appendChild(cell);
      uniqueBody.appendChild(row);
    } else {
      tagList.forEach((item, index) => {
        const row = document.createElement("tr");

        const values = [
          index + 1,
          item.rfid,
          item.count,
          item.rssi || "-",
          new Date(item.lastSeen).toLocaleString("id-ID")
        ];

        values.forEach(value => {
          const cell = document.createElement("td");
          cell.textContent = value;
          row.appendChild(cell);
        });

        uniqueBody.appendChild(row);
      });
    }

    const tbody = document.getElementById("activities");
    tbody.replaceChildren();

    if (!data.activities || data.activities.length === 0) {
      const row = document.createElement("tr");
      const cell = document.createElement("td");

      cell.colSpan = 4;
      cell.textContent = "Belum ada data RFID";

      row.appendChild(cell);
      tbody.appendChild(row);
      return;
    }

    data.activities.forEach((item, index) => {
      const row = document.createElement("tr");

      const values = [
        index + 1,
        item.rfid,
        item.rssi || "-",
        new Date(item.time).toLocaleString("id-ID")
      ];

      values.forEach(value => {
        const cell = document.createElement("td");
        cell.textContent = value;
        row.appendChild(cell);
      });

      tbody.appendChild(row);
    });

  } catch (error) {
    console.error("Dashboard render error:", error);
  }
}

// EventSource: server mendorong snapshot setiap ada data MQTT
// baru, jadi halaman tidak perlu polling tiap detik.
function connectEvents() {
  const source = new EventSource("/api/events");

  source.onmessage = event => {
    try {
      renderDashboard(JSON.parse(event.data));
    } catch (error) {
      console.error("SSE parse error:", error);
    }
  };

  source.onerror = () => {
    // EventSource menyambung ulang otomatis; jaga data tetap segar
    updateDashboard();
  };
}

async function sendCommand(mode) {
  try {
    const response = await fetch("/api/control", {
      method: "POST",
      headers: {
        "Content-Type": "application/json"
      },
      body: JSON.stringify({ mode })
    });

    const result = await response.json();

    document.getElementById("commandInfo").textContent =
      result.message || "-";

    updateDashboard();
  } catch (error) {
    console.error("Command error:", error);

    document.getElementById("commandInfo").textContent =
      "Gagal mengirim perintah";
  }
}

async function resetStats() {

  if (!confirm("Hapus semua statistik pembacaan RFID?")) return;

  try {
    const response = await fetch("/api/reset", {
      method: "POST"
    });

    const result = await response.json();

    document.getElementById("commandInfo").textContent =
      result.message || "-";

    updateDashboard();

  } catch (error) {
    console.error("Reset error:", error);
  }
}

updateDashboard();
connectEvents();
</script>

</body>
</html>
`;

// ==================================================
// UTILITAS HTTP
// ==================================================

function sendJson(res, statusCode, payload) {

  res.writeHead(statusCode, {
    "Content-Type": "application/json",
    "Cache-Control": "no-store"
  });

  res.end(JSON.stringify(payload));
}

// Baca body sebagai Buffer lalu decode UTF-8 sekali,
// supaya karakter multi-byte tidak terpotong antar chunk.
function readJsonBody(req, res, onBody) {

  const chunks = [];

  let size = 0;
  let finished = false;

  const fail = (statusCode, message) => {

    if (finished) return;

    finished = true;

    sendJson(res, statusCode, {
      success: false,
      message
    });
  };

  req.on("data", chunk => {

    if (finished) return;

    size += chunk.length;

    if (size > MAX_BODY_SIZE) {

      fail(413, "Payload terlalu besar");

      return;
    }

    chunks.push(chunk);
  });

  req.on("aborted", () => {

    finished = true;

    console.warn("[HTTP] Request dibatalkan klien");
  });

  req.on("error", error => {

    if (finished) return;

    finished = true;

    console.error("[HTTP] Gagal membaca body:", error.message);

    if (!res.headersSent) {

      sendJson(res, 400, {
        success: false,
        message: "Gagal membaca body request"
      });
    }
  });

  req.on("end", () => {

    if (finished) return;

    finished = true;

    let data;

    try {
      data = JSON.parse(
        Buffer.concat(chunks).toString("utf8")
      );

    } catch (error) {

      console.error("JSON ERROR:", error.message);

      sendJson(res, 400, {
        success: false,
        message: "JSON tidak valid"
      });

      return;
    }

    if (
      !data ||
      typeof data !== "object" ||
      Array.isArray(data)
    ) {

      sendJson(res, 400, {
        success: false,
        message: "Body harus berupa objek JSON"
      });

      return;
    }

    onBody(data);
  });
}

// ==================================================
// TERIMA DATA ESP32 (via MQTT)
// ==================================================

function handleEsp32Payload(data, ip) {

  const now = new Date().toISOString();

  if (
    typeof data.deviceId === "string" &&
    data.deviceId.trim().length > 0
  ) {
    deviceId = data.deviceId.trim();
  }

  // EPC dipakai apa adanya, persis seperti yang dikirim perangkat.
  const rfid = typeof data.rfid === "string"
    ? data.rfid.trim().toUpperCase()
    : "";

  let event = typeof data.event === "string"
    ? data.event.trim().toLowerCase()
    : "";

  if (rfid) {
    event = "tag";
  } else if (event !== "single_done") {
    event = "heartbeat";
  }

  const deviceCmdSeq = Number(data.cmdSeq);

  const deviceScan =
    data.scan === "multi" ? "multi" : "idle";

  latestData = {
    device: data.device || "ESP32",
    status: data.status || "online",

    counter: Number.isFinite(Number(data.counter))
      ? Number(data.counter)
      : null,

    rfid: rfid || (latestData ? latestData.rfid : ""),
    rssi: data.rssi || (latestData ? latestData.rssi : ""),
    pc: data.pc || (latestData ? latestData.pc : ""),
    raw: data.raw || (latestData ? latestData.raw : ""),

    scan: deviceScan,

    cmdSeq: Number.isFinite(deviceCmdSeq)
      ? deviceCmdSeq
      : null,

    ip,
    lastSeen: now,

    rfidLastSeen: rfid
      ? now
      : (latestData ? latestData.rfidLastSeen : null)
  };

  totalPackets++;

  if (rfid) {

    const nowMs = Date.now();
    const known = tagIndex.get(rfid) || null;

    // PENGAMAN: EPC yang sama di dalam jendela waktu diabaikan.
    // Dicek per EPC (bukan hanya entri terakhir), sehingga pola
    // A-B-A-B dari beberapa tag tidak lolos dedupe.
    const isDuplicate =
      known !== null &&
      nowMs - known.lastSeenMs < SERVER_DEDUPE_MS;

    if (known) {

      known.lastSeen = now;
      known.lastSeenMs = nowMs;

      if (data.rssi) known.rssi = data.rssi;
      if (data.pc) known.pc = data.pc;
    }

    if (isDuplicate) {

      duplicateReads++;
      duplicateLogCount++;

      if (nowMs - lastDuplicateLogAt >= 5000) {

        lastDuplicateLogAt = nowMs;

        console.log(
          "[RFID DUPLIKAT]",
          duplicateLogCount,
          "frame diabaikan (epc=" + rfid + ")"
        );

        duplicateLogCount = 0;
      }

    } else {

      totalReads++;
      lastActivityAt = nowMs;

      if (known) {

        known.count++;

      } else {

        tagIndex.set(rfid, {
          rfid,
          count: 1,
          rssi: data.rssi || "",
          pc: data.pc || "",
          firstSeen: now,
          lastSeen: now,
          lastSeenMs: nowMs
        });

        if (tagIndex.size > MAX_TRACKED_TAGS) {

          let oldestKey = null;
          let oldestTime = Infinity;

          for (const [key, value] of tagIndex) {

            if (value.lastSeenMs < oldestTime) {
              oldestTime = value.lastSeenMs;
              oldestKey = key;
            }
          }

          if (oldestKey !== null) tagIndex.delete(oldestKey);
        }
      }

      activities.unshift({
        rfid,
        rssi: data.rssi || "",
        pc: data.pc || "",
        time: now
      });

      if (activities.length > MAX_ACTIVITIES) {
        activities.pop();
      }

      console.log("[RFID DITERIMA]", rfid);
    }

  } else if (event === "single_done") {

    console.log("[SINGLE] Selesai tanpa tag");

  } else {

    console.log(
      "[ESP32]",
      latestData.device,
      ip,
      "scan=" + latestData.scan
    );
  }

  // ACK perintah single scan dari perangkat
  if (
    singlePending &&
    (event === "tag" || event === "single_done") &&
    Number.isFinite(deviceCmdSeq) &&
    deviceCmdSeq >= commandSeq
  ) {

    singlePending = false;
    commandUpdatedAt = now;

    lastCommandResult = event === "single_done"
      ? "Single scan selesai: tidak ada tag"
      : "Single scan selesai: tag diterima";

    console.log("[SINGLE]", lastCommandResult);
  }

  // Tanpa HTTP response: semua klien dashboard menerima
  // snapshot terbaru lewat SSE.
  broadcastSnapshot();
}

// ==================================================
// SNAPSHOT + PUSH SSE
// ==================================================

function buildSnapshot() {

  const online =
    deviceStatus === "online" &&
    latestData !== null &&
    Date.now() - new Date(latestData.lastSeen).getTime()
      < OFFLINE_TIMEOUT;

  return {
    online,

    device: latestData?.device || null,
    deviceId,
    counter: latestData?.counter ?? null,
    ip: latestData?.ip || null,
    lastSeen: latestData?.lastSeen || null,

    rfid: latestData?.rfid || "",
    rssi: latestData?.rssi || "",
    pc: latestData?.pc || "",
    raw: latestData?.raw || "",
    rfidLastSeen: latestData?.rfidLastSeen || null,

    scanMode,
    singlePending,
    commandSeq,
    commandUpdatedAt,
    lastCommandResult,

    deviceScanMode: latestData?.scan || null,
    deviceCmdSeq: latestData?.cmdSeq ?? null,

    brokerConnected: bridgeClient !== null && bridgeClient.connected,
    brokerPort: MQTT_PORT,

    totalPackets,
    totalReads,
    duplicateReads,
    dedupeWindowMs: SERVER_DEDUPE_MS,

    uniqueTagCount: tagIndex.size,

    tags: Array.from(tagIndex.values())
      .sort((a, b) => b.lastSeenMs - a.lastSeenMs),

    activities
  };
}

// Setiap perubahan state langsung didorong ke browser.
function broadcastSnapshot() {

  if (sseClients.size === 0) {
    return;
  }

  const frame =
    "data: " + JSON.stringify(buildSnapshot()) + "\n\n";

  for (const client of sseClients) {

    try {
      client.write(frame);
    } catch (error) {
      sseClients.delete(client);
    }
  }
}

// ==================================================
// PERINTAH MQTT KE PERANGKAT
// ==================================================

function publishCommand() {

  if (!bridgeClient || !bridgeClient.connected) {

    console.warn("[MQTT] Bridge belum siap, perintah belum terkirim");

    return false;
  }

  if (!deviceId) {

    console.warn("[MQTT] Belum ada perangkat, perintah belum terkirim");

    return false;
  }

  const topic = TOPIC_BASE + "/" + deviceId + "/cmd";

  const payload = JSON.stringify({
    mode: scanMode,
    single: singlePending,
    seq: commandSeq
  });

  // Retained: perangkat yang baru tersambung langsung
  // menerima mode terakhir; seq membuatnya idempoten.
  bridgeClient.publish(topic, payload, {
    qos: 1,
    retain: true
  });

  console.log("[MQTT] Perintah terkirim:", topic, payload);

  return true;
}

// ==================================================
// TERIMA PESAN DARI TOPIK PERANGKAT
// ==================================================

function handleMqttTelemetry(device, payload) {

  let data;

  try {

    data = JSON.parse(payload);

  } catch (error) {

    console.error("[MQTT] Payload JSON tidak valid:", error.message);

    return;
  }

  if (!data || typeof data !== "object" || Array.isArray(data)) {
    return;
  }

  data.deviceId = device;

  // Alamat klien hanya diketahui broker, bukan payload.
  const address = deviceAddresses.get(device) || "";

  handleEsp32Payload(
    data,
    address.replace("::ffff:", "")
  );
}

function handleMqttStatus(device, payload) {

  const status = payload.trim().toLowerCase();

  deviceStatus = status === "online" ? "online" : "offline";

  console.log("[MQTT] Status", device, "=" + deviceStatus);

  broadcastSnapshot();
}

// ==================================================
// BROKER MQTT TERTANAM
// ==================================================

async function startMqttBroker() {

  // Aedes 1.x: broker harus dibuat lewat factory async,
  // karena persistence dan emitter disiapkan di dalamnya.
  const broker = await Aedes.createBroker();

  brokerServer = net.createServer(broker.handle);

  brokerServer.listen(MQTT_PORT, "0.0.0.0", () => {

    console.log("[MQTT] Broker aktif di port", MQTT_PORT);
  });

  brokerServer.on("error", error => {

    console.error("[MQTT] Broker error:", error.message);
  });

  // IP perangkat hanya terlihat dari koneksi TCP yang masuk.
  broker.on("client", client => {

    const address = client.conn && client.conn.remoteAddress
      ? client.conn.remoteAddress
      : "";

    deviceAddresses.set(client.id, address);

    console.log("[MQTT] Klien masuk:", client.id, address);
  });

  broker.on("clientDisconnect", client => {

    deviceAddresses.delete(client.id);

    console.log("[MQTT] Klien keluar:", client.id);
  });
}

// ==================================================
// JEMBATAN MQTT -> STATE DASHBOARD
// ==================================================

function startMqttBridge() {

  bridgeClient = mqtt.connect(
    "mqtt://127.0.0.1:" + MQTT_PORT,
    {
      clientId: "rsv-server-bridge",
      clean: true,
      keepalive: 30,
      reconnectPeriod: 2000
    }
  );

  bridgeClient.on("connect", () => {

    console.log("[MQTT] Bridge terhubung ke broker lokal");

    bridgeClient.subscribe(
      [
        TOPIC_BASE + "/+/telemetry",
        TOPIC_BASE + "/+/status"
      ],
      { qos: 1 },
      error => {

        if (error) {

          console.error("[MQTT] Gagal subscribe:", error.message);

          return;
        }

        console.log("[MQTT] Berlangganan telemetry dan status");
      }
    );

    broadcastSnapshot();
  });

  bridgeClient.on("message", (topic, buffer) => {

    const segments = topic.split("/");

    const kind = segments.pop();
    const device = segments.pop();

    if (!device || !kind) {
      return;
    }

    const text = buffer.toString("utf8");

    if (kind === "telemetry") {

      handleMqttTelemetry(device, text);

    } else if (kind === "status") {

      handleMqttStatus(device, text);
    }
  });

  bridgeClient.on("error", error => {

    console.error("[MQTT] Bridge error:", error.message);
  });

  bridgeClient.on("offline", () => {

    console.warn("[MQTT] Bridge offline");
  });
}

const server = http.createServer((req, res) => {

  // STREAM REALTIME UNTUK DASHBOARD (SSE)
  if (req.method === "GET" && req.url === "/api/events") {

    res.writeHead(200, {
      "Content-Type": "text/event-stream",
      "Cache-Control": "no-store",
      "Connection": "keep-alive",
      "X-Accel-Buffering": "no"
    });

    res.write("retry: 2000\n\n");

    res.write(
      "data: " + JSON.stringify(buildSnapshot()) + "\n\n"
    );

    sseClients.add(res);

    req.on("close", () => {

      sseClients.delete(res);
    });

    return;
  }

  // PERINTAH DARI DASHBOARD
  if (req.method === "POST" && req.url === "/api/control") {

    readJsonBody(req, res, data => {

      const mode = typeof data.mode === "string"
        ? data.mode.trim().toLowerCase()
        : "";

      if (mode === "single") {

        if (scanMode === "multi") {

          return sendJson(res, 409, {
            success: false,
            mode: scanMode,
            single: singlePending,
            seq: commandSeq,
            message: "Hentikan multi scan sebelum single scan"
          });
        }

        singlePending = true;

        lastCommandResult =
          "Perintah single scan dikirim, menunggu perangkat...";

      } else if (mode === "multi") {

        scanMode = "multi";
        singlePending = false;

        lastCommandResult =
          "Perintah multi scan dikirim, menunggu perangkat...";

      } else if (mode === "idle") {

        scanMode = "idle";
        singlePending = false;

        lastCommandResult =
          "Perintah stop dikirim, menunggu perangkat...";

      } else {

        return sendJson(res, 400, {
          success: false,
          mode: scanMode,
          single: singlePending,
          seq: commandSeq,
          message: "Mode tidak dikenal (single/multi/idle)"
        });
      }

      commandSeq++;
      commandUpdatedAt = new Date().toISOString();

      console.log(
        "[CONTROL]",
        mode,
        "seq=" + commandSeq
      );

      publishCommand();

      broadcastSnapshot();

      return sendJson(res, 200, {
        success: true,
        mode: scanMode,
        single: singlePending,
        seq: commandSeq,
        message: lastCommandResult
      });
    });

    return;
  }

  // SNAPSHOT DASHBOARD (cadangan bila SSE terputus)
  if (req.method === "GET" && req.url === "/api/data") {

    return sendJson(res, 200, buildSnapshot());
  }

  // RESET STATISTIK PEMBACAAN
  if (req.method === "POST" && req.url === "/api/reset") {

    totalPackets = 0;
    totalReads = 0;
    duplicateReads = 0;

    activities = [];
    tagIndex = new Map();

    lastActivityAt = 0;
    duplicateLogCount = 0;
    lastDuplicateLogAt = 0;

    console.log("[RESET] Statistik pembacaan dibersihkan");

    broadcastSnapshot();

    return sendJson(res, 200, {
      success: true,
      message: "Statistik pembacaan dibersihkan"
    });
  }

  // HALAMAN DASHBOARD
  if (req.method === "GET" && req.url === "/") {

    res.writeHead(200, {
      "Content-Type": "text/html; charset=utf-8",
      "Cache-Control": "no-cache"
    });

    return res.end(dashboard);
  }

  res.writeHead(404, {
    "Content-Type": "text/plain"
  });

  res.end("Not Found");
});

// ==================================================
// JALANKAN SEMUA LAYANAN
// ==================================================

async function startServices() {

  // Broker harus siap sebelum bridge menyambung
  await startMqttBroker();

  startMqttBridge();

  // Jaga stream SSE tetap hidup saat melewati proxy
  setInterval(() => {

    for (const client of sseClients) {
      client.write(": ping\n\n");
    }

  }, SSE_PING_MS);

  server.listen(PORT, "0.0.0.0", () => {
    console.log("RSV RFID SERVER");
    console.log("Dashboard      : http://localhost:" + PORT);
    console.log("MQTT broker    : mqtt://<ip-komputer>:" + MQTT_PORT);
    console.log("Topik telemetry: " + TOPIC_BASE + "/<device>/telemetry");
    console.log("Topik status   : " + TOPIC_BASE + "/<device>/status");
    console.log("Topik perintah : " + TOPIC_BASE + "/<device>/cmd");
    console.log("Stream realtime: GET  /api/events");
    console.log("Endpoint data  : GET  /api/data");
    console.log("Endpoint ctrl  : POST /api/control");
    console.log("Endpoint reset : POST /api/reset");
  });
}

startServices().catch(error => {
  console.error("Gagal menjalankan layanan:", error.message);

  process.exit(1);
});

server.on("error", error => {
  console.error("SERVER ERROR:", error.message);

  // Tanpa dashboard proses ini tidak berguna; hentikan agar
  // bentrok port langsung terlihat alih-alih diam-diam jalan.
  process.exit(1);
});
