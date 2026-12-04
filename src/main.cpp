
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <string.h>

#include "app_config.h"
#include "config_portal.h"

// ==================================================
// KONFIGURASI (DARI NVS / MODE SETTING)
// ==================================================

AppConfig config;

// ==================================================
// MODE SISTEM
// ==================================================

enum SystemMode {
  MODE_CONFIG,
  MODE_SCAN
};

SystemMode currentMode = MODE_CONFIG;

// ==================================================
// TOMBOL MASUK MODE SETTING (LONG PRESS)
// ==================================================

#define BUTTON_PIN 0

const unsigned long BUTTON_HOLD_TIME = 3000;

bool buttonHeld = false;
unsigned long buttonHoldStart = 0;

// ==================================================
// LCD I2C 16x2
// ==================================================

#define LCD_SDA 21
#define LCD_SCL 22

LiquidCrystal_I2C lcd(0x27, 16, 2);

const unsigned long LCD_INTERVAL = 3000;

unsigned long lastLCDUpdate = 0;
uint8_t lcdPage = 0;
uint8_t configLcdPage = 0;

// ==================================================
// RFID EL-UHF-RMT01
// ==================================================

#define RFID_RX 17
#define RFID_TX 16

HardwareSerial RFID(2);

// Single Inventory Command (0x22)
const uint8_t SINGLE_INVENTORY[] = {
  0xBB, 0x00, 0x22, 0x00,
  0x00, 0x22, 0x7E
};

// ==================================================
// INTERVAL
// ==================================================

const unsigned long SCAN_INTERVAL = 700;
const unsigned long HEARTBEAT_INTERVAL = 5000;
const unsigned long WIFI_CHECK_INTERVAL = 5000;

// ==================================================
// BUFFER RFID
// ==================================================

#define BUFFER_SIZE 300

uint8_t frameBuffer[BUFFER_SIZE];
size_t bufferLength = 0;

// ==================================================
// COUNTER DAN TIMER
// ==================================================

unsigned long counter = 0;

unsigned long lastScanRequest = 0;
unsigned long lastHeartbeat = 0;
unsigned long lastWiFiCheck = 0;

// ==================================================
// STATUS
// ==================================================

String lastEPC = "-";
String lastRSSI = "-";
String lastPC = "-";

String serverStatus = "WAITING";

int lastHTTPCode = 0;

bool readerReady = false;

// ==================================================
// FILTER EPC DUPLIKAT
// ==================================================

// EPC yang sama tidak dikirim ulang sebelum TTL habis (ms)

const unsigned long EPC_DUPLICATE_TTL = 5000;

#define EPC_FILTER_SLOTS 10

String epcFilterTag[EPC_FILTER_SLOTS];
unsigned long epcFilterTime[EPC_FILTER_SLOTS];

uint8_t epcFilterNext = 0;

void resetEpcFilter() {

  for (uint8_t i = 0; i < EPC_FILTER_SLOTS; i++) {

    epcFilterTag[i] = "";
    epcFilterTime[i] = 0;
  }

  epcFilterNext = 0;
}

// true = EPC masih dalam masa TTL, jangan dikirim

bool isDuplicateEpc(const String& epc) {

  const unsigned long now = millis();

  for (uint8_t i = 0; i < EPC_FILTER_SLOTS; i++) {

    if (
      epcFilterTag[i].length() == 0 ||
      epcFilterTag[i] != epc
    ) {
      continue;
    }

    const unsigned long elapsed =
      now - epcFilterTime[i];

    if (elapsed < EPC_DUPLICATE_TTL) {

      Serial.printf(
        "[RFID] EPC duplikat diabaikan (%lu ms)\n",
        elapsed
      );

      return true;
    }

    // TTL habis: EPC boleh dikirim lagi

    epcFilterTime[i] = now;

    return false;
  }

  // EPC baru: pakai slot berikutnya secara bergilir

  epcFilterTag[epcFilterNext] = epc;
  epcFilterTime[epcFilterNext] = now;

  epcFilterNext++;

  if (epcFilterNext >= EPC_FILTER_SLOTS) {
    epcFilterNext = 0;
  }

  return false;
}

// ==================================================
// BYTE TO HEX
// ==================================================

String bytesToHex(
  const uint8_t* data,
  size_t length
) {

  const char hexChars[] = "0123456789ABCDEF";

  String result;
  result.reserve(length * 2);

  for (size_t i = 0; i < length; i++) {

    result += hexChars[(data[i] >> 4) & 0x0F];
    result += hexChars[data[i] & 0x0F];

  }

  return result;
}

// ==================================================
// CHECKSUM FRAME
// ==================================================

uint8_t calculateFrameCRC(
  const uint8_t* data,
  size_t start,
  size_t end
) {

  uint16_t total = 0;

  for (size_t i = start; i < end; i++) {
    total += data[i];
  }

  return (uint8_t)(total & 0xFF);
}

// ==================================================
// LCD INITIALIZATION
// ==================================================

void initLCD() {

  Wire.begin(LCD_SDA, LCD_SCL);

  lcd.init();
  lcd.backlight();

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("RSV RFID SYSTEM");

  lcd.setCursor(0, 1);
  lcd.print("Initializing...");

  delay(1500);

  lcd.clear();
}

// ==================================================
// LCD DISPLAY
// ==================================================

void updateLCD() {

  if (millis() - lastLCDUpdate < LCD_INTERVAL) {
    return;
  }

  lastLCDUpdate = millis();

  lcd.clear();

  switch (lcdPage) {

    case 0:

      lcd.setCursor(0, 0);
      lcd.print("RSV RFID SYSTEM");

      lcd.setCursor(0, 1);

      if (WiFi.status() == WL_CONNECTED) {
        lcd.print("WIFI: CONNECTED");
      } else {
        lcd.print("WIFI: OFFLINE");
      }

      break;

    case 1:

      lcd.setCursor(0, 0);
      lcd.print("ESP32 IP ADDRESS");

      lcd.setCursor(0, 1);

      if (WiFi.status() == WL_CONNECTED) {
        lcd.print(WiFi.localIP().toString());
      } else {
        lcd.print("Not Connected");
      }

      break;

    case 2:

      lcd.setCursor(0, 0);
      lcd.print("RFID: ");
      lcd.print(readerReady ? "READY" : "CHECK");

      lcd.setCursor(0, 1);
      lcd.print("TAG COUNT: ");
      lcd.print(counter);

      break;

    case 3:

      lcd.setCursor(0, 0);
      lcd.print("LAST EPC:");

      lcd.setCursor(0, 1);
      lcd.print(lastEPC.substring(0, 16));

      break;

    case 4:

      lcd.setCursor(0, 0);
      lcd.print("RSSI: ");
      lcd.print(lastRSSI);

      lcd.setCursor(0, 1);
      lcd.print("PC: ");
      lcd.print(lastPC);

      break;

    case 5:

      lcd.setCursor(0, 0);
      lcd.print("SERVER STATUS");

      lcd.setCursor(0, 1);
      lcd.print(serverStatus.substring(0, 16));

      break;

    case 6:

      lcd.setCursor(0, 0);
      lcd.print("HTTP RESPONSE");

      lcd.setCursor(0, 1);

      if (lastHTTPCode > 0) {
        lcd.print("CODE: ");
        lcd.print(lastHTTPCode);
      } else {
        lcd.print("NO RESPONSE");
      }

      break;
  }

  lcdPage++;

  if (lcdPage > 6) {
    lcdPage = 0;
  }
}

// ==================================================
// LCD MODE SETTING
// ==================================================

void updateConfigLCD() {

  if (millis() - lastLCDUpdate < LCD_INTERVAL) {
    return;
  }

  lastLCDUpdate = millis();

  lcd.clear();

  switch (configLcdPage) {

    case 0:

      lcd.setCursor(0, 0);
      lcd.print("SETUP MODE");

      lcd.setCursor(0, 1);
      lcd.print(SETUP_AP_SSID);

      break;

    case 1:

      lcd.setCursor(0, 0);
      lcd.print("HOTSPOT IP");

      lcd.setCursor(0, 1);
      lcd.print(WiFi.softAPIP().toString());

      break;

    case 2:

      lcd.setCursor(0, 0);
      lcd.print("BUKA BROWSER");

      lcd.setCursor(0, 1);
      lcd.print(SETUP_AP_IP);

      break;
  }

  configLcdPage++;

  if (configLcdPage > 2) {
    configLcdPage = 0;
  }
}

// ==================================================
// KIRIM DATA RFID KE SERVER
// ==================================================

void sendRFIDToServer(
  String epc,
  String rssi,
  String pc,
  String rawFrame
) {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("[HTTP] WiFi tidak terhubung");

    serverStatus = "WIFI OFFLINE";

    return;
  }

  if (config.serverUrl.length() == 0) {

    Serial.println("[HTTP] URL server belum diatur");

    serverStatus = "NO SERVER URL";

    return;
  }

  HTTPClient http;

  http.begin(config.serverUrl);

  http.addHeader(
    "Content-Type",
    "application/json"
  );

  http.setTimeout(3000);

  String json = "{";

  json += "\"device\":\"ESP32-DEVKIT-V1\",";
  json += "\"status\":\"online\",";
  json += "\"counter\":" + String(counter) + ",";
  json += "\"rfid\":\"" + epc + "\",";
  json += "\"rssi\":\"" + rssi + "\",";
  json += "\"pc\":\"" + pc + "\",";
  json += "\"raw\":\"" + rawFrame + "\"";

  json += "}";

  Serial.println();
  Serial.println("[HTTP] Mengirim data:");
  Serial.println(json);

  serverStatus = "SENDING";

  int httpCode = http.POST(json);

  if (httpCode > 0) {

    lastHTTPCode = httpCode;

    Serial.printf(
      "[HTTP] Response: %d\n",
      httpCode
    );

    Serial.println(http.getString());

    if (httpCode >= 200 && httpCode < 300) {
      serverStatus = "SEND SUCCESS";
    } else {
      serverStatus = "HTTP ERROR";
    }

  } else {

    lastHTTPCode = 0;

    serverStatus = "SERVER ERROR";

    Serial.print("[HTTP] Gagal: ");

    Serial.println(
      http.errorToString(httpCode)
    );

  }

  http.end();
}

// ==================================================
// HEARTBEAT
// ==================================================

void sendHeartbeat() {

  Serial.println(
    "[HEARTBEAT] Mengirim status ESP32"
  );

  sendRFIDToServer("", "", "", "");
}

// ==================================================
// PROSES FRAME RFID
// ==================================================

void processFrame(
  const uint8_t* frame,
  size_t frameSize
) {

  if (frameSize < 7) {
    Serial.println("[RFID] Frame terlalu pendek");
    return;
  }

  const uint8_t type = frame[1];
  const uint8_t command = frame[2];

  const uint16_t parameterLength =
    ((uint16_t)frame[3] << 8) | frame[4];

  const uint8_t* parameter = &frame[5];

  Serial.println();
  Serial.println("========== RFID FRAME ==========");

  Serial.print("RAW: ");
  Serial.println(bytesToHex(frame, frameSize));

  Serial.printf("TYPE: %02X\n", type);
  Serial.printf("CMD : %02X\n", command);
  Serial.printf("PL  : %u\n", parameterLength);

  // ----------------------------------------------
  // TIDAK ADA TAG
  // ----------------------------------------------

  if (type == 0x01 && command == 0xFF) {

    if (
      parameterLength >= 1 &&
      parameter[0] == 0x15
    ) {

      Serial.println(
        "[RFID] Tidak ada tag terdeteksi"
      );

    } else {

      Serial.print("[RFID] Error reader: ");

      Serial.println(
        bytesToHex(parameter, parameterLength)
      );

    }

    Serial.println("================================");

    return;
  }

  // ----------------------------------------------
  // HASIL SINGLE INVENTORY
  // ----------------------------------------------

  if (type == 0x02 && command == 0x22) {

    // RSSI 1 byte
    // PC 2 byte
    // EPC variabel
    // CRC tag 2 byte

    if (parameterLength < 6) {

      Serial.println(
        "[RFID] Payload inventory terlalu pendek"
      );

      Serial.println("================================");

      return;
    }

    const size_t epcLength =
      parameterLength - 5;

    if (
      epcLength == 0 ||
      epcLength > 250 ||
      (epcLength % 2) != 0
    ) {

      Serial.println(
        "[RFID] Panjang EPC tidak valid"
      );

      Serial.println("================================");

      return;
    }

    const uint8_t rssiByte = parameter[0];

    String rssi = bytesToHex(
      &rssiByte,
      1
    );

    String pc = bytesToHex(
      &parameter[1],
      2
    );

    String epc = bytesToHex(
      &parameter[3],
      epcLength
    );

    String rawFrame = bytesToHex(
      frame,
      frameSize
    );

    // SIMPAN DATA TERAKHIR

    lastEPC = epc;
    lastRSSI = rssi;
    lastPC = pc;

    // FILTER EPC DUPLIKAT

    if (isDuplicateEpc(epc)) {

      Serial.println("================================");

      return;
    }

    counter++;

    // SERIAL MONITOR

    Serial.println("--------------------------------");

    Serial.println("[RFID] TAG TERDETEKSI");

    Serial.println("RSSI: " + rssi);
    Serial.println("PC  : " + pc);
    Serial.println("EPC : " + epc);

    Serial.printf(
      "EPC LENGTH: %u byte\n",
      (unsigned int)epcLength
    );

    Serial.println("--------------------------------");

    // KIRIM KE SERVER

    sendRFIDToServer(
      epc,
      rssi,
      pc,
      rawFrame
    );

  }

  else if (type == 0x01) {

    Serial.println(
      "[RFID] Response / ACK dari reader"
    );

    if (parameterLength > 0) {

      Serial.print("DATA: ");

      Serial.println(
        bytesToHex(parameter, parameterLength)
      );

    }

  }

  else {

    Serial.println(
      "[RFID] Frame valid, bukan hasil inventory"
    );

  }

  Serial.println("================================");
}

// ==================================================
// HAPUS BYTE BUFFER
// ==================================================

void removeBufferBytes(size_t count) {

  if (count >= bufferLength) {

    bufferLength = 0;

    return;
  }

  memmove(
    frameBuffer,
    frameBuffer + count,
    bufferLength - count
  );

  bufferLength -= count;
}

// ==================================================
// PARSER RFID
// ==================================================

void parseRFIDBuffer() {

  while (bufferLength >= 5) {

    // Cari HEADER BB

    if (frameBuffer[0] != 0xBB) {

      removeBufferBytes(1);

      continue;
    }

    uint16_t parameterLength =
      ((uint16_t)frameBuffer[3] << 8) |
      frameBuffer[4];

    size_t expectedLength =
      7 + parameterLength;

    if (expectedLength > BUFFER_SIZE) {

      Serial.println(
        "[PARSER] Frame terlalu panjang"
      );

      removeBufferBytes(1);

      continue;
    }

    // Tunggu seluruh frame

    if (bufferLength < expectedLength) {
      return;
    }

    size_t crcPosition =
      expectedLength - 2;

    size_t endPosition =
      expectedLength - 1;

    // VALIDASI END BYTE

    if (frameBuffer[endPosition] != 0x7E) {

      Serial.println(
        "[PARSER] End byte salah"
      );

      removeBufferBytes(1);

      continue;
    }

    // VALIDASI CHECKSUM

    uint8_t calculatedCRC =
      calculateFrameCRC(
        frameBuffer,
        1,
        crcPosition
      );

    uint8_t receivedCRC =
      frameBuffer[crcPosition];

    if (calculatedCRC != receivedCRC) {

      Serial.printf(
        "[PARSER] CRC salah: hitung %02X, terima %02X\n",
        calculatedCRC,
        receivedCRC
      );

      removeBufferBytes(1);

      continue;
    }

    // FRAME VALID

    processFrame(
      frameBuffer,
      expectedLength
    );

    removeBufferBytes(expectedLength);
  }
}

// ==================================================
// BACA UART RFID
// ==================================================
void readRFID() {

  static unsigned long lastDebug = 0;

  while (RFID.available()) {

    uint8_t incomingByte = RFID.read();

    // Tampilkan setiap byte yang diterima
    Serial.printf("%02X ", incomingByte);

    lastDebug = millis();

    if (bufferLength >= BUFFER_SIZE) {
      bufferLength = 0;
      Serial.println("\n[PARSER] Buffer reset");
    }

    frameBuffer[bufferLength++] = incomingByte;

    parseRFIDBuffer();
  }

  // Baris baru setelah data selesai diterima
  if (
    lastDebug != 0 &&
    millis() - lastDebug > 100
  ) {
    Serial.println();
    lastDebug = 0;
  }
}

// ==================================================
// PERINTAH SINGLE INVENTORY
// ==================================================

void requestRFIDScan() {

  RFID.write(
    SINGLE_INVENTORY,
    sizeof(SINGLE_INVENTORY)
  );

  RFID.flush();

  Serial.println(
    "[RFID] Single Inventory (0x22) dikirim"
  );
}

// ==================================================
// KONEKSI WIFI
// ==================================================

bool connectWiFi(const AppConfig& cfg) {

  if (!cfg.isValid()) {

    Serial.println("[WIFI] Konfigurasi belum valid");

    return false;
  }

  WiFi.mode(WIFI_STA);

  if (
    WiFi.status() == WL_CONNECTED &&
    WiFi.SSID() == cfg.ssid
  ) {

    Serial.print("[WIFI] Sudah terhubung, IP: ");

    Serial.println(WiFi.localIP());

    return true;
  }

  WiFi.begin(
    cfg.ssid.c_str(),
    cfg.wifiPassword.c_str()
  );

  Serial.print("[WIFI] Menghubungkan ke ");
  Serial.print(cfg.ssid);

  unsigned long startAttempt = millis();

  while (
    WiFi.status() != WL_CONNECTED &&
    millis() - startAttempt < 20000
  ) {

    delay(500);

    Serial.print(".");
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {

    Serial.println("[WIFI] Terhubung");

    Serial.print("[WIFI] IP ESP32: ");

    Serial.println(WiFi.localIP());

    return true;
  }

  Serial.println(
    "[WIFI] Belum berhasil terhubung"
  );

  return false;
}

// ==================================================
// CEK WIFI
// ==================================================

void checkWiFi() {

  if (
    millis() - lastWiFiCheck <
    WIFI_CHECK_INTERVAL
  ) {

    return;
  }

  lastWiFiCheck = millis();

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println(
      "[WIFI] Koneksi terputus, mencoba ulang"
    );

    WiFi.reconnect();
  }
}

// ==================================================
// MASUK MODE SCAN
// ==================================================

void enterScanMode() {

  currentMode = MODE_SCAN;

  stopConfigPortal();

  WiFi.mode(WIFI_STA);

  if (!connectWiFi(config)) {

    Serial.println(
      "[MODE] WiFi belum terhubung, mode scan tetap jalan"
    );
  }

  // BERSIHKAN BUFFER RFID

  while (RFID.available()) {
    RFID.read();
  }

  bufferLength = 0;

  resetEpcFilter();

  // RESET TIMER

  lcdPage = 0;

  lastScanRequest = millis();
  lastHeartbeat = millis();
  lastWiFiCheck = millis();
  lastLCDUpdate = millis() - LCD_INTERVAL;

  lcd.clear();

  Serial.println("[MODE] Mode scan aktif");
}

// ==================================================
// MASUK MODE SETTING
// ==================================================

void enterConfigMode() {

  currentMode = MODE_CONFIG;

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("SETUP MODE");

  lcd.setCursor(0, 1);
  lcd.print("Menyalakan AP..");

  startConfigPortal(config, enterScanMode);

  configLcdPage = 0;
  lastLCDUpdate = millis() - LCD_INTERVAL;

  Serial.println("[MODE] Mode setting aktif");
}

// ==================================================
// DETEKSI LONG PRESS TOMBOL SETUP
// ==================================================

void checkSetupButton() {

  const bool pressed = digitalRead(BUTTON_PIN) == LOW;

  if (!pressed) {

    buttonHeld = false;

    return;
  }

  if (!buttonHeld) {

    buttonHeld = true;
    buttonHoldStart = millis();

    Serial.println("[BUTTON] Tombol ditekan");

    return;
  }

  if (millis() - buttonHoldStart < BUTTON_HOLD_TIME) {
    return;
  }

  buttonHeld = false;

  Serial.println(
    "[BUTTON] Long press, pindah ke mode setting"
  );

  enterConfigMode();
}

// ==================================================
// SETUP
// ==================================================

void setup() {

  Serial.begin(115200);

  pinMode(BUTTON_PIN, INPUT_PULLUP);

  initLCD();

  Serial.println();
  Serial.println("================================");
  Serial.println(" ESP32 EL-UHF-RMT01");
  Serial.println(" RFID MONITORING + LCD I2C");
  Serial.println("================================");

  // UART2 RFID

  RFID.begin(
    115200,
    SERIAL_8N1,
    RFID_RX,
    RFID_TX
  );

  readerReady = true;

  // BACA KONFIGURASI DARI NVS

  if (ConfigStore::load(config)) {

    Serial.println("[CONFIG] Konfigurasi ditemukan");

    Serial.print("[CONFIG] SSID: ");
    Serial.println(config.ssid);

    Serial.print("[CONFIG] URL : ");
    Serial.println(config.serverUrl);

  } else {

    Serial.println(
      "[CONFIG] Belum ada konfigurasi valid"
    );
  }

  // TENTUKAN MODE AWAL

  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("CONNECTING WIFI");

  if (
    config.isValid() &&
    connectWiFi(config)
  ) {

    enterScanMode();

  } else {

    enterConfigMode();
  }

  Serial.println("[SYSTEM] ESP32 siap");
}

// ==================================================
// LOOP
// ==================================================

void loop() {

  // MODE SETTING: HANYA LAYANI WEB PORTAL

  if (currentMode == MODE_CONFIG) {

    loopConfigPortal();

    updateConfigLCD();

    return;
  }

  // MODE SCAN

  // 1. BACA RFID

  readRFID();

  // 2. UPDATE LCD

  updateLCD();

  // 3. HEARTBEAT

  if (
    millis() - lastHeartbeat >=
    HEARTBEAT_INTERVAL
  ) {

    lastHeartbeat = millis();

    if (WiFi.status() == WL_CONNECTED) {
      sendHeartbeat();
    }
  }

  // 4. SCAN RFID

  if (
    millis() - lastScanRequest >=
    SCAN_INTERVAL
  ) {

    lastScanRequest = millis();

    requestRFIDScan();
  }

  // 5. CEK WIFI

  checkWiFi();

  // 6. TOMBOL SETUP (LONG PRESS)

  checkSetupButton();
}
