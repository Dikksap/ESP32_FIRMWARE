#include "config_portal.h"

#include <DNSServer.h>
#include <PubSubClient.h>
#include <WebServer.h>
#include <WiFi.h>

// ==================================================
// PORTAL KONFIGURASI (MODE SETTING)
// ==================================================

namespace {

const unsigned long PORTAL_WIFI_TIMEOUT = 15000;

WebServer portalServer(80);
DNSServer portalDns;

AppConfig* portalConfig = nullptr;
PortalCallback portalSavedCallback = nullptr;

bool portalActive = false;
bool portalSaveCompleted = false;
bool routesRegistered = false;

unsigned long lastPortalLog = 0;

// ----------------------------------------------
// LOG REQUEST
// ----------------------------------------------

void logRequest(const char* path) {

  Serial.printf(
    "[PORTAL] %s %s dari %s\n",
    portalServer.method() == HTTP_GET ? "GET" : "POST",
    path,
    portalServer.client().remoteIP().toString().c_str()
  );
}

// Nilai form terakhir (dipakai saat render ulang / gagal simpan)

String formSsid;
String formPassword;
String formHost;
String formPort;
String formUser;
String formPass;
String formTopic;

// ----------------------------------------------
// ESCAPE
// ----------------------------------------------

String htmlEscape(const String& value) {

  String result;
  result.reserve(value.length() + 8);

  for (size_t i = 0; i < value.length(); i++) {

    const char c = value[i];

    switch (c) {

      case '&': result += F("&amp;"); break;
      case '<': result += F("&lt;"); break;
      case '>': result += F("&gt;"); break;
      case '"': result += F("&quot;"); break;
      case '\'': result += F("&#39;"); break;
      default: result += c; break;
    }
  }

  return result;
}

String jsonEscape(const String& value) {

  String result;
  result.reserve(value.length() + 8);

  for (size_t i = 0; i < value.length(); i++) {

    const char c = value[i];

    if ((uint8_t)c < 0x20) {
      continue;
    }

    if (c == '"' || c == '\\') {
      result += '\\';
    }

    result += c;
  }

  return result;
}

// ----------------------------------------------
// HALAMAN HTML
// ----------------------------------------------

String buildPageHeader(const String& title) {

  String page;
  page.reserve(2600);

  page += F("<!DOCTYPE html><html lang=\"id\"><head>");
  page += F("<meta charset=\"utf-8\">");
  page += F("<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">");
  page += F("<title>");
  page += htmlEscape(title);
  page += F("</title><style>");
  page += F("*{box-sizing:border-box}");
  page += F("body{font-family:system-ui,Arial,sans-serif;margin:0;padding:20px;background:#eef1f6;color:#1f2937}");
  page += F(".card{max-width:420px;margin:0 auto;background:#fff;border-radius:12px;padding:20px;box-shadow:0 2px 10px rgba(0,0,0,.08)}");
  page += F("h1{font-size:18px;margin:0 0 4px}.sub{margin:0 0 14px;color:#6b7280;font-size:13px}");
  page += F("label{display:block;font-size:13px;font-weight:600;margin:14px 0 6px}");
  page += F("input,select{width:100%;padding:10px;border:1px solid #d1d5db;border-radius:8px;font-size:14px}");
  page += F("button{width:100%;padding:12px;border:0;border-radius:8px;font-size:14px;font-weight:600;cursor:pointer}");
  page += F(".primary{background:#2563eb;color:#fff;margin-top:18px}");
  page += F(".secondary{background:#e5e7eb;color:#374151;margin-top:10px}");
  page += F(".row{display:flex;gap:8px}.row input{flex:1}.row button{width:auto;padding:10px 14px;background:#e5e7eb;color:#374151}");
  page += F(".msg{padding:10px 12px;border-radius:8px;font-size:13px;margin:0 0 6px}");
  page += F(".error{background:#fee2e2;color:#991b1b}.ok{background:#dcfce7;color:#166534}");
  page += F(".hint{font-size:12px;color:#6b7280;margin-top:10px}");
  page += F("</style></head><body><div class=\"card\">");

  return page;
}

void appendMessage(
  String& page,
  const String& message,
  bool isError
) {

  if (message.length() == 0) {
    return;
  }

  page += F("<div class=\"msg ");
  page += isError ? F("error") : F("ok");
  page += F("\">");
  page += htmlEscape(message);
  page += F("</div>");
}

String buildFormPage(
  const String& message,
  bool isError
) {

  String page = buildPageHeader("RSV RFID Setup");

  page += F("<h1>RSV RFID Setup</h1>");
  page += F("<p class=\"sub\">Isi WiFi dan alamat broker MQTT, lalu simpan. Setelah terhubung ESP32 otomatis masuk mode scan.</p>");

  appendMessage(page, message, isError);

  page += F("<form method=\"POST\" action=\"/save\">");

  page += F("<label for=\"ssid\">Nama WiFi (SSID)</label>");
  page += F("<div class=\"row\">");
  page += F("<input id=\"ssid\" name=\"ssid\" maxlength=\"32\" value=\"");
  page += htmlEscape(formSsid);
  page += F("\" required>");
  page += F("<button type=\"button\" onclick=\"scanWifi()\">Scan</button>");
  page += F("</div>");
  page += F("<select id=\"ssidList\" style=\"display:none;margin-top:8px\" onchange=\"pickSsid()\"></select>");

  page += F("<label for=\"password\">Password WiFi</label>");
  page += F("<input id=\"password\" name=\"password\" type=\"password\" maxlength=\"64\" value=\"");
  page += htmlEscape(formPassword);
  page += F("\">");

  page += F("<label for=\"host\">Alamat Broker MQTT</label>");
  page += F("<div class=\"row\">");
  page += F("<input id=\"host\" name=\"host\" maxlength=\"64\" placeholder=\"192.168.1.207\" value=\"");
  page += htmlEscape(formHost);
  page += F("\" required>");
  page += F("<button type=\"button\" id=\"testBtn\" onclick=\"testBroker()\">Cek</button>");
  page += F("</div>");
  page += F("<div class=\"hint\">IP komputer yang menjalankan server.js (broker MQTT port 1883)</div>");

  page += F("<label for=\"port\">Port Broker</label>");
  page += F("<input id=\"port\" name=\"port\" type=\"number\" min=\"1\" max=\"65535\" value=\"");
  page += htmlEscape(formPort);
  page += F("\">");

  page += F("<label for=\"user\">Username MQTT (opsional)</label>");
  page += F("<input id=\"user\" name=\"user\" maxlength=\"64\" value=\"");
  page += htmlEscape(formUser);
  page += F("\">");

  page += F("<label for=\"mqttpass\">Password MQTT (opsional)</label>");
  page += F("<input id=\"mqttpass\" name=\"mqttpass\" type=\"password\" maxlength=\"64\" value=\"");
  page += htmlEscape(formPass);
  page += F("\">");

  page += F("<label for=\"topic\">Prefix Topik</label>");
  page += F("<input id=\"topic\" name=\"topic\" maxlength=\"64\" placeholder=\"rsv/rfid\" value=\"");
  page += htmlEscape(formTopic);
  page += F("\" required>");
  page += F("<div class=\"hint\">Data dikirim ke prefix/&lt;device&gt;/telemetry</div>");
  page += F("<div id=\"testResult\" class=\"msg\" style=\"display:none;margin-top:10px\"></div>");

  page += F("<button class=\"primary\" type=\"submit\">Simpan &amp; Hubungkan</button>");
  page += F("</form>");

  page += F("<button class=\"secondary\" onclick=\"resetConfig()\">Hapus Konfigurasi</button>");

  page += F("<script>");
  page += F("function scanWifi(){");
  page += F("var s=document.getElementById('ssidList');");
  page += F("s.style.display='block';s.innerHTML='<option>Memindai WiFi...</option>';");
  page += F("fetch('/scan').then(function(r){return r.json()}).then(function(d){");
  page += F("s.innerHTML='';");
  page += F("if(!d.networks.length){s.innerHTML='<option>Tidak ada WiFi terdeteksi</option>';return;}");
  page += F("for(var i=0;i<d.networks.length;i++){var o=document.createElement('option');");
  page += F("o.value=d.networks[i].ssid;o.textContent=d.networks[i].ssid+' ('+d.networks[i].rssi+' dBm)';");
  page += F("s.appendChild(o);}pickSsid();");
  page += F("}).catch(function(){s.innerHTML='<option>Gagal memindai WiFi</option>';});}");
  page += F("function pickSsid(){var s=document.getElementById('ssidList');");
  page += F("if(s.value){document.getElementById('ssid').value=s.value;}}");
  page += F("function testBroker(){");
  page += F("var box=document.getElementById('testResult');");
  page += F("var btn=document.getElementById('testBtn');");
  page += F("var body='ssid='+encodeURIComponent(document.getElementById('ssid').value);");
  page += F("body+='&password='+encodeURIComponent(document.getElementById('password').value);");
  page += F("body+='&host='+encodeURIComponent(document.getElementById('host').value);");
  page += F("body+='&port='+encodeURIComponent(document.getElementById('port').value);");
  page += F("body+='&user='+encodeURIComponent(document.getElementById('user').value);");
  page += F("body+='&mqttpass='+encodeURIComponent(document.getElementById('mqttpass').value);");
  page += F("body+='&topic='+encodeURIComponent(document.getElementById('topic').value);");
  page += F("box.style.display='block';box.className='msg';box.textContent='Menguji koneksi ke broker, tunggu...';");
  page += F("btn.disabled=true;");
  page += F("fetch('/test',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body})");
  page += F(".then(function(r){return r.json()})");
  page += F(".then(function(d){box.className='msg '+(d.ok?'ok':'error');box.textContent=d.message;btn.disabled=false;})");
  page += F(".catch(function(){box.className='msg error';box.textContent='Gagal menguji koneksi';btn.disabled=false;});}");
  page += F("function resetConfig(){");
  page += F("if(!confirm('Hapus konfigurasi WiFi dan broker MQTT?')){return;}");
  page += F("var f=document.createElement('form');f.method='POST';f.action='/reset';");
  page += F("document.body.appendChild(f);f.submit();}");
  page += F("</script>");

  page += F("</div></body></html>");

  return page;
}

String buildNoticePage(
  const String& title,
  const String& message,
  bool isError,
  bool showBackButton
) {

  String page = buildPageHeader(title);

  page += F("<h1>");
  page += htmlEscape(title);
  page += F("</h1>");

  appendMessage(page, message, isError);

  if (showBackButton) {
    page += F("<button class=\"secondary\" style=\"margin-top:16px\" onclick=\"location.href='/'\">Kembali</button>");
  }

  page += F("</div></body></html>");

  return page;
}

// ----------------------------------------------
// FORM STATE
// ----------------------------------------------

void resetFormFromConfig() {

  if (portalConfig != nullptr) {

    formSsid = portalConfig->ssid;
    formPassword = portalConfig->wifiPassword;

    formHost = portalConfig->mqttHost;
    formPort = String(portalConfig->mqttPort);
    formUser = portalConfig->mqttUser;
    formPass = portalConfig->mqttPassword;
    formTopic = portalConfig->topicBase;

  } else {

    formSsid = "";
    formPassword = "";

    formHost = "";
    formPort = String(CONFIG_DEFAULT_MQTT_PORT);
    formUser = "";
    formPass = "";
    formTopic = CONFIG_DEFAULT_TOPIC_BASE;
  }
}

// ----------------------------------------------
// HANDLER: HALAMAN UTAMA
// ----------------------------------------------

void handleRoot() {

  logRequest("/");

  resetFormFromConfig();

  portalServer.send(
    200,
    "text/html",
    buildFormPage("", false)
  );
}

// ----------------------------------------------
// HANDLER: SCAN WIFI SEKITAR
// ----------------------------------------------

void handleScan() {

  logRequest("/scan");

  Serial.println("[PORTAL] Memindai WiFi");

  const int16_t count = WiFi.scanNetworks(false, true);

  String json;
  json.reserve(1024 + (count > 0 ? count * 64 : 0));

  json += F("{\"networks\":[");

  if (count > 0) {

    bool first = true;

    for (int16_t i = 0; i < count; i++) {

      const String ssid = WiFi.SSID(i);

      if (ssid.length() == 0) {
        continue;
      }

      if (!first) {
        json += ',';
      }

      first = false;

      json += F("{\"ssid\":\"");
      json += jsonEscape(ssid);
      json += F("\",\"rssi\":");
      json += String(WiFi.RSSI(i));
      json += '}';
    }
  }

  json += F("]}");

  WiFi.scanDelete();

  portalServer.send(200, "application/json", json);
}

// ----------------------------------------------
// KONEKSI STA UNTUK UJI / SIMPAN
// ----------------------------------------------

bool connectCandidate(
  const AppConfig& candidate,
  String& errorMessage
) {

  if (
    WiFi.status() == WL_CONNECTED &&
    WiFi.SSID() == candidate.ssid
  ) {

    Serial.print("[PORTAL] STA sudah terhubung, IP: ");
    Serial.println(WiFi.localIP());

    return true;
  }

  Serial.println();
  Serial.printf(
    "[PORTAL] Mencoba konek ke '%s'\n",
    candidate.ssid.c_str()
  );

  WiFi.disconnect(false, false);
  WiFi.begin(
    candidate.ssid.c_str(),
    candidate.wifiPassword.c_str()
  );

  const unsigned long startAttempt = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startAttempt < PORTAL_WIFI_TIMEOUT
  ) {

    delay(100);

    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.print("[PORTAL] WiFi terhubung, IP: ");
    Serial.println(WiFi.localIP());

    return true;
  }

  // AP tetap hidup, hanya STA yang dilepas

  WiFi.disconnect(false, false);

  Serial.println(
    "[PORTAL] Gagal terhubung, periksa SSID/password"
  );

  errorMessage = "Gagal terhubung ke WiFi ";
  errorMessage += candidate.ssid;
  errorMessage += ". Periksa SSID dan password.";

  return false;
}

// ----------------------------------------------
// BANTUAN FORM
// ----------------------------------------------

// Port kosong memakai default broker; nilai tidak valid
// dikembalikan sebagai 0 agar isValid() menolaknya.
uint16_t parsePort(const String& value) {

  String text = value;
  text.trim();

  if (text.length() == 0) {
    return CONFIG_DEFAULT_MQTT_PORT;
  }

  const long port = text.toInt();

  if (port <= 0 || port > 65535) {
    return 0;
  }

  return (uint16_t)port;
}

void readFormFields() {

  formSsid = portalServer.arg("ssid");
  formSsid.trim();

  formPassword = portalServer.arg("password");

  formHost = portalServer.arg("host");
  formHost.trim();

  formPort = portalServer.arg("port");
  formPort.trim();

  formUser = portalServer.arg("user");
  formUser.trim();

  formPass = portalServer.arg("mqttpass");

  formTopic = portalServer.arg("topic");
  formTopic.trim();
}

AppConfig candidateFromForm() {

  AppConfig candidate;

  candidate.ssid = formSsid;
  candidate.wifiPassword = formPassword;

  candidate.mqttHost = formHost;
  candidate.mqttPort = parsePort(formPort);
  candidate.mqttUser = formUser;
  candidate.mqttPassword = formPass;

  candidate.topicBase = formTopic;

  if (candidate.topicBase.length() == 0) {
    candidate.topicBase = CONFIG_DEFAULT_TOPIC_BASE;
  }

  return candidate;
}

// ----------------------------------------------
// UJI KONEKSI KE BROKER MQTT
// ----------------------------------------------

String mqttStateText(int state) {

  switch (state) {

    case -4: return "timeout";
    case -3: return "koneksi hilang";
    case -2: return "gagal konek TCP";
    case -1: return "terputus";
    case 1:  return "protokol salah";
    case 2:  return "client id ditolak";
    case 3:  return "broker tidak tersedia";
    case 4:  return "username/password salah";
    case 5:  return "tidak diizinkan";
    default: return "tidak diketahui";
  }
}

bool probeBroker(
  const AppConfig& candidate,
  int& state,
  String& message
) {

  WiFiClient net;
  PubSubClient client(net);

  client.setServer(candidate.mqttHost.c_str(), candidate.mqttPort);
  client.setSocketTimeout(5);

  String clientId = "rsv-portal-check-";
  clientId += String((uint32_t)ESP.getEfuseMac(), HEX);

  Serial.printf(
    "[PORTAL] Uji broker %s:%u\n",
    candidate.mqttHost.c_str(),
    (unsigned int)candidate.mqttPort
  );

  const bool connected = candidate.mqttUser.length() > 0
    ? client.connect(
        clientId.c_str(),
        candidate.mqttUser.c_str(),
        candidate.mqttPassword.c_str()
      )
    : client.connect(clientId.c_str());

  state = client.state();

  if (connected) {

    client.disconnect();

    message = "Broker MQTT terjangkau (";
    message += candidate.mqttHost;
    message += ":";
    message += String(candidate.mqttPort);
    message += ")";

    Serial.println("[PORTAL] Broker merespon CONNACK");

    return true;
  }

  message = "Broker tidak merespon (";
  message += mqttStateText(state);
  message += ")";

  Serial.printf(
    "[PORTAL] Broker gagal: state %d (%s)\n",
    state,
    mqttStateText(state).c_str()
  );

  return false;
}

// ----------------------------------------------
// HANDLER: SIMPAN KONFIGURASI
// ----------------------------------------------

void handleSave() {

  logRequest("/save");

  if (portalConfig == nullptr) {

    portalServer.send(503, "text/plain", "Portal belum siap");

    return;
  }

  readFormFields();

  AppConfig candidate = candidateFromForm();

  if (!candidate.isValid()) {

    portalServer.send(
      200,
      "text/html",
      buildFormPage(
        "Data belum valid. SSID wajib diisi, alamat broker berupa IP/hostname, port 1-65535, dan prefix topik tanpa wildcard.",
        true
      )
    );

    return;
  }

  String wifiError;

  if (!connectCandidate(candidate, wifiError)) {

    portalServer.send(
      200,
      "text/html",
      buildFormPage(wifiError, true)
    );

    return;
  }

  const String staIp = WiFi.localIP().toString();

  ConfigStore::save(candidate);

  *portalConfig = candidate;
  resetFormFromConfig();

  String message = "ESP32 terhubung ke ";
  message += candidate.ssid;
  message += " dengan IP ";
  message += staIp;
  message += ". Mode scan segera aktif.";

  portalServer.send(
    200,
    "text/html",
    buildNoticePage(
      "Konfigurasi Tersimpan",
      message,
      false,
      false
    )
  );

  portalSaveCompleted = true;
}

// ----------------------------------------------
// HANDLER: CEK KONEKSI KE SERVER
// ----------------------------------------------

void handleTest() {

  logRequest("/test");

  readFormFields();

  AppConfig candidate = candidateFromForm();

  String message;
  bool ok = false;
  int state = 0;

  if (!candidate.isValid()) {

    message = "Data belum lengkap. Isi SSID, alamat broker, dan port yang valid.";

  } else {

    String wifiError;

    if (!connectCandidate(candidate, wifiError)) {

      message = wifiError;

    } else {

      ok = probeBroker(
        candidate,
        state,
        message
      );
    }
  }

  String json;
  json.reserve(200 + message.length());

  json += F("{\"ok\":");
  json += ok ? F("true") : F("false");
  json += F(",\"state\":");
  json += String(state);
  json += F(",\"ip\":\"");
  json += WiFi.localIP().toString();
  json += F("\",\"message\":\"");
  json += jsonEscape(message);
  json += F("\"}");

  portalServer.send(200, "application/json", json);
}

// ----------------------------------------------
// HANDLER: HAPUS KONFIGURASI
// ----------------------------------------------

void handleReset() {

  ConfigStore::clear();

  if (portalConfig != nullptr) {

    portalConfig->ssid = "";
    portalConfig->wifiPassword = "";

    portalConfig->mqttHost = "";
    portalConfig->mqttPort = CONFIG_DEFAULT_MQTT_PORT;
    portalConfig->mqttUser = "";
    portalConfig->mqttPassword = "";
    portalConfig->topicBase = CONFIG_DEFAULT_TOPIC_BASE;
  }

  resetFormFromConfig();

  portalServer.send(
    200,
    "text/html",
    buildFormPage("Konfigurasi dihapus. Silakan isi ulang.", false)
  );
}

// ----------------------------------------------
// HANDLER: STATUS PORTAL
// ----------------------------------------------

void handleStatus() {

  String json;
  json.reserve(160);

  json += F("{\"mode\":\"config\",\"apIp\":\"");
  json += WiFi.softAPIP().toString();
  json += F("\",\"clients\":");
  json += String(WiFi.softAPgetStationNum());
  json += F(",\"staConnected\":");
  json += (WiFi.status() == WL_CONNECTED) ? F("true") : F("false");
  json += F(",\"staIp\":\"");
  json += WiFi.localIP().toString();
  json += F("\"}");

  portalServer.send(200, "application/json", json);
}

// ----------------------------------------------
// HANDLER: URL TIDAK DIKENAL (CAPTIVE PORTAL)
// ----------------------------------------------

void handleNotFound() {

  portalServer.sendHeader(
    "Location",
    String("http://") + SETUP_AP_IP + "/",
    true
  );

  portalServer.send(302, "text/plain", "");
}

// ----------------------------------------------
// ROUTE
// ----------------------------------------------

void registerRoutes() {

  if (routesRegistered) {
    return;
  }

  routesRegistered = true;

  portalServer.on("/", HTTP_GET, handleRoot);
  portalServer.on("/scan", HTTP_GET, handleScan);
  portalServer.on("/save", HTTP_POST, handleSave);
  portalServer.on("/test", HTTP_POST, handleTest);
  portalServer.on("/reset", HTTP_POST, handleReset);
  portalServer.on("/status", HTTP_GET, handleStatus);
  portalServer.onNotFound(handleNotFound);
}

}  // namespace

// ==================================================
// MULAI PORTAL
// ==================================================

void startConfigPortal(
  AppConfig& config,
  PortalCallback onSaved
) {

  portalConfig = &config;
  portalSavedCallback = onSaved;
  portalSaveCompleted = false;

  resetFormFromConfig();

  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);

  // Pastikan IP hotspot selalu 192.168.4.1

  WiFi.softAPConfig(
    IPAddress(192, 168, 4, 1),
    IPAddress(192, 168, 4, 1),
    IPAddress(255, 255, 255, 0)
  );

  const bool apStarted = WiFi.softAP(
    SETUP_AP_SSID,
    SETUP_AP_PASSWORD
  );

  Serial.printf(
    "[PORTAL] Access Point '%s' %s\n",
    SETUP_AP_SSID,
    apStarted ? "aktif" : "GAGAL"
  );

  portalDns.start(53, "*", WiFi.softAPIP());

  registerRoutes();

  portalServer.begin();

  portalActive = true;

  Serial.print("[PORTAL] Buka http://");
  Serial.print(WiFi.softAPIP());
  Serial.println(" di browser");
}

// ==================================================
// LOOP PORTAL
// ==================================================

void loopConfigPortal() {

  if (!portalActive) {
    return;
  }

  portalServer.handleClient();

  // LOG STATUS BERKALA (DIAGNOSA)

  if (millis() - lastPortalLog >= 5000) {

    lastPortalLog = millis();

    Serial.printf(
      "[PORTAL] AP '%s' IP %s | client=%u | STA=%s\n",
      SETUP_AP_SSID,
      WiFi.softAPIP().toString().c_str(),
      (unsigned int)WiFi.softAPgetStationNum(),
      WiFi.status() == WL_CONNECTED ? "connected" : "disconnected"
    );
  }

  // Koneksi berhasil: pindah mode setelah response terkirim

  if (portalSaveCompleted) {

    // Beri waktu response halaman sukses terkirim sebelum AP dimatikan

    delay(1200);

    portalSaveCompleted = false;

    PortalCallback callback = portalSavedCallback;

    portalSavedCallback = nullptr;

    if (callback != nullptr) {
      callback();
    }
  }
}

// ==================================================
// HENTIKAN PORTAL
// ==================================================

void stopConfigPortal() {

  if (!portalActive) {
    return;
  }

  portalActive = false;
  portalSavedCallback = nullptr;
  portalSaveCompleted = false;

  portalServer.stop();
  portalDns.stop();

  WiFi.softAPdisconnect(true);

  Serial.println("[PORTAL] Mode setting dimatikan");
}

// ==================================================
// STATUS PORTAL
// ==================================================

bool isConfigPortalActive() {
  return portalActive;
}
