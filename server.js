
const http = require("http");

const PORT = 3000;
const OFFLINE_TIMEOUT = 15000;
const MAX_BODY_SIZE = 10000;
const MAX_ACTIVITIES = 20;
const SERVER_DEDUPE_MS = 3000;

let latestData = null;
let totalPackets = 0;
let totalReads = 0;
let activities = [];
let lastActivityAt = 0;

// KONTROL SCAN DARI DASHBOARD

let scanMode = "idle";         // "idle" | "multi"
let singlePending = false;     // trigger single scan sekali jalan
let commandSeq = 0;            // bertambah setiap perintah dashboard
let commandUpdatedAt = null;
let lastCommandResult = "";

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
  <div>ESP32 UHF RFID Monitoring</div>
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
      IP ESP32
      <div class="number" id="deviceIp">-</div>
    </div>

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

    const data = await response.json();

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

    document.getElementById("deviceName").textContent =
      data.device || "-";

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
    console.error("Dashboard error:", error);
  }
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

updateDashboard();
setInterval(updateDashboard, 1000);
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
// TERIMA DATA ESP32
// ==================================================

function handleEsp32Payload(data, ip, res) {

  const now = new Date().toISOString();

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

    // PENGAMAN: EPC sama dalam jendela singkat diabaikan
    const isDuplicate =
      activities.length > 0 &&
      activities[0].rfid === rfid &&
      Date.now() - lastActivityAt < SERVER_DEDUPE_MS;

    if (isDuplicate) {

      console.log(
        "[RFID DUPLIKAT]",
        rfid,
        "diabaikan"
      );

    } else {

      totalReads++;

      lastActivityAt = Date.now();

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

  sendJson(res, 200, {
    success: true,

    message: rfid
      ? "Data RFID berhasil diterima"
      : "Data ESP32 berhasil diterima",

    event,
    scan: scanMode,
    seq: commandSeq,

    rfid_received: Boolean(rfid)
  });
}

const server = http.createServer((req, res) => {

  // MENERIMA DATA ESP32
  if (req.method === "POST" && req.url === "/api/esp32") {

    const ip = (req.socket.remoteAddress || "")
      .replace("::ffff:", "");

    readJsonBody(req, res, data => {
      handleEsp32Payload(data, ip, res);
    });

    return;
  }

  // PERINTAH UNTUK ESP32 (dipolling tiap 1 detik)
  if (
    req.method === "GET" &&
    req.url === "/api/esp32/command"
  ) {

    return sendJson(res, 200, {
      mode: scanMode,
      single: singlePending,
      seq: commandSeq
    });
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

  // API DASHBOARD
  if (req.method === "GET" && req.url === "/api/data") {

    const online = latestData !== null &&
      Date.now() - new Date(latestData.lastSeen).getTime()
      < OFFLINE_TIMEOUT;

    res.writeHead(200, {
      "Content-Type": "application/json",
      "Cache-Control": "no-store"
    });

    return res.end(JSON.stringify({
      online,

      device: latestData?.device || null,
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

      totalPackets,
      totalReads,
      activities
    }));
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

// JALANKAN SERVER
server.listen(PORT, "0.0.0.0", () => {
  console.log("RSV RFID SERVER");
  console.log("Port:", PORT);
  console.log("Dashboard: http://localhost:" + PORT);
  console.log("Endpoint data : POST /api/esp32");
  console.log("Endpoint cmd  : GET  /api/esp32/command");
  console.log("Endpoint ctrl : POST /api/control");
});

server.on("error", error => {
  console.error("SERVER ERROR:", error.message);
});
