
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ArduinoJson.h>
#include <string.h>

#include "app_config.h"
#include "config_portal.h"

// ==================================================
// KONFIGURASI (SSID / PASSWORD / URL SERVER)
// ==================================================
// Tidak lagi hardcoded: dibaca dari NVS yang diisi
// lewat portal setup pada mode konfigurasi.

AppConfig config;

// ==================================================
// MODE SISTEM
// ==================================================

enum SystemMode {
  MODE_CONFIG,   // hotspot + portal setup
  MODE_SCAN      // WiFi kantor + menunggu perintah scan
};

SystemMode currentMode = MODE_CONFIG;

// Tombol BOOT (GPIO0) untuk membuka mode konfigurasi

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

// Pemetaan pin UART2. Nilai di bawah adalah nomor GPIO
// ESP32, BUKAN label silkscreen:
//   RFID_RX = GPIO yang menerima data DARI reader (TX reader)
//   RFID_TX = GPIO yang mengirim perintah KE reader (RX reader)
//
// Wiring yang terbukti bekerja pada unit ini:
//   reader TX -> GPIO17, reader RX -> GPIO16
// Bila reader TX justru terpasang di GPIO16, tukar kedua
// nilai ini. probeReaderModule() saat boot akan langsung
// melaporkan bila pemetaan pin atau baud rate salah.
#define RFID_RX 17
#define RFID_TX 16

// Modul EL-UHF-RMT01 memakai format UART 8N1. Nilai ini
// harus sama dengan baud rate yang tersimpan di modul
// (dapat diubah lewat perintah 0x11).
const uint32_t RFID_BAUD = 115200;

// Buffer RX hardware UART2 diperbesar agar byte notification
// tidak hilang ketika loop sedang mengerjakan MQTT/LCD.
// Harus dipasang sebelum RFID.begin().
const size_t RFID_UART_RX_BUFFER = 2048;

// Jumlah byte maksimum yang dikuras dari UART per
// pemanggilan readRFID() agar loop utama tetap berjalan
// (MQTT, LCD, heartbeat) saat reader mengalirkan frame.
const size_t RFID_DRAIN_LIMIT = 512;

// Konstanta protokol frame EL-UHF-RMT01
// Header | Type | CMD | PL(2) | Parameter | CRC | End
const uint8_t RFID_HEADER = 0xBB;
const uint8_t RFID_END_BYTE = 0x7E;

const uint8_t RFID_TYPE_HOST_COMMAND = 0x00;
const uint8_t RFID_TYPE_RESPONSE = 0x01;
const uint8_t RFID_TYPE_NOTIFICATION = 0x02;

const uint8_t RFID_CMD_INVENTORY = 0x22;
const uint8_t RFID_CMD_MULTI_INVENTORY = 0x27;
const uint8_t RFID_CMD_STOP_MULTI = 0x28;
const uint8_t RFID_CMD_ERROR = 0xFF;

// Parameter error response: tidak ada tag / CRC tag salah
const uint8_t RFID_ERROR_NO_TAG = 0x15;

// Header + Type + CMD + PL + CRC + End
const size_t RFID_FRAME_OVERHEAD = 7;

// PL terbesar yang diterima parser. 7 + 251 = 258 byte
// sehingga masih muat di BUFFER_SIZE (300 byte).
const uint16_t RFID_MAX_PARAMETER_LENGTH = 251;

// Batas panjang EPC menurut EPC Class 1 Gen2:
// 1..31 word, yaitu 2..62 byte.
const size_t RFID_MIN_EPC_LENGTH = 2;
const size_t RFID_MAX_EPC_LENGTH = 62;

HardwareSerial RFID(2);

// Single Inventory Command (0x22)
// CRC = 00 + 22 + 00 + 00 = 0x22
const uint8_t SINGLE_INVENTORY[] = {
  0xBB, 0x00, 0x22, 0x00,
  0x00, 0x22, 0x7E
};

// Multiple Inventory (0x27), CNT = 0xFFFF putaran
// CRC = 00+27+00+03+22+FF+FF = 0x14A -> 0x4A
// BB 00 27 00 03 22 FF FF 4A 7E
const uint8_t MULTI_INVENTORY[] = {
  0xBB, 0x00, 0x27, 0x00,
  0x03, 0x22, 0xFF, 0xFF,
  0x4A, 0x7E
};

// Stop Multiple Inventory (0x28)
// CRC = 00 + 28 + 00 + 00 = 0x28
const uint8_t STOP_MULTI_INVENTORY[] = {
  0xBB, 0x00, 0x28, 0x00,
  0x00, 0x28, 0x7E
};

// Get Interrogator module information (0x03)
// Parameter 0x00 = hardware version
// CRC = 00 + 03 + 00 + 01 + 00 = 0x04
const uint8_t GET_MODULE_INFO[] = {
  0xBB, 0x00, 0x03, 0x00,
  0x01, 0x00, 0x04, 0x7E
};

// ==================================================
// DEBUG FRAME RFID
// ==================================================

// Set 0 untuk mematikan dump frame di produksi.
// Dump juga bisa diubah saat runtime lewat perintah MQTT
// {"debug":true} / {"debug":false}.
#define RFID_DEBUG_FRAMES 1

// Batas dump per detik agar loop tidak tersendat, terutama
// pada mode MULTI yang mengalirkan frame sangat cepat.
#define RFID_DEBUG_DUMP_PER_SEC 10

bool rfidDebugFrames = (RFID_DEBUG_FRAMES != 0);

// ==================================================
// INTERVAL
// ==================================================

const unsigned long MULTI_REFRESH_INTERVAL = 10000;
const unsigned long HEARTBEAT_INTERVAL = 5000;
const unsigned long WIFI_CHECK_INTERVAL = 5000;

const unsigned long SINGLE_SCAN_TIMEOUT = 2500;

// Interval ringkasan statistik parser di Serial Monitor
const unsigned long RFID_STATS_INTERVAL = 30000;

// Timeout jawaban modul saat probe identitas (0x03)
const unsigned long RFID_PROBE_TIMEOUT = 800;

const size_t RFID_PROBE_BUFFER = 96;

// ==================================================
// MQTT
// ==================================================

const unsigned long MQTT_RETRY_INTERVAL = 5000;
const uint16_t MQTT_KEEP_ALIVE_SEC = 15;
const uint16_t MQTT_SOCKET_TIMEOUT_SEC = 2;
const uint16_t MQTT_BUFFER_SIZE = 768;
const uint16_t MQTT_PAYLOAD_SIZE = 768;

// ==================================================
// MODE SCAN YANG DIKENDALIKAN SERVER
// ==================================================

enum ServerScanMode {
  SCAN_IDLE,
  SCAN_MULTI
};

ServerScanMode serverScanMode = SCAN_IDLE;

bool singlePending = false;
bool singleScanActive = false;

uint32_t serverCommandSeq = 0;
bool commandSynced = false;

unsigned long singleScanStart = 0;

// ==================================================
// PERINTAH KE READER
// ==================================================

void requestRFIDScan();
void startMultiInventory();
void stopMultiInventory();

void applyServerCommand(
  const String& mode,
  bool single,
  uint32_t seq
);

void onMqttMessage(
  char* topic,
  byte* payload,
  unsigned int length
);

bool publishTelemetry(
  String epc,
  String rssi,
  String pc,
  String rawFrame,
  const char* event
);

// ==================================================
// FILTER EPC DUPLIKAT
// ==================================================

// EPC yang sama tidak dikirim ulang selama masih
// terdeteksi. Timer di-refresh setiap kali tag yang
// sama terbaca lagi, jadi tag baru dikirim kembali
// setelah hilang lebih lama dari TTL ini.
//
// Catatan: filter ini HANYA meredam pengiriman ulang.
// Ia tidak pernah dipakai untuk memperbaiki EPC yang
// tidak konsisten, karena EPC sudah divalidasi (CRC tag,
// PC, dan format) sebelum sampai ke sini.

const unsigned long EPC_DUPLICATE_TTL = 5000;

#define EPC_FILTER_SLOTS 16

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

// Mengeluarkan satu EPC dari filter tanpa menyentuh slot
// lain. Dipakai saat publish gagal agar tag yang masih
// berada di depan reader dicoba kirim lagi pada frame
// berikutnya, bukan ditahan sampai TTL habis.

void forgetEpc(const String& epc) {

  for (uint8_t i = 0; i < EPC_FILTER_SLOTS; i++) {

    if (epcFilterTag[i] == epc) {

      epcFilterTag[i] = "";

      epcFilterTime[i] = 0;
    }
  }
}

bool isDuplicateEpc(const String& epc) {

  const unsigned long now = millis();

  int16_t emptySlot = -1;

  for (uint8_t i = 0; i < EPC_FILTER_SLOTS; i++) {

    if (epcFilterTag[i].length() == 0) {

      if (emptySlot < 0) {
        emptySlot = (int16_t)i;
      }

      continue;
    }

    if (epcFilterTag[i] != epc) {
      continue;
    }

    // Masih dalam jendela filter
    if (now - epcFilterTime[i] < EPC_DUPLICATE_TTL) {

      epcFilterTime[i] = now;

      return true;
    }

    // Kedaluwarsa: izinkan kirim lagi
    epcFilterTime[i] = now;

    return false;
  }

  // EPC baru: pakai slot kosong lebih dulu agar tag yang
  // masih aktif tidak tergusur oleh rotasi slot

  uint8_t slot = 0;

  if (emptySlot >= 0) {

    slot = (uint8_t)emptySlot;

  } else {

    slot = epcFilterNext;

    epcFilterNext++;

    if (epcFilterNext >= EPC_FILTER_SLOTS) {
      epcFilterNext = 0;
    }
  }

  epcFilterTag[slot] = epc;

  epcFilterTime[slot] = now;

  return false;
}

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

unsigned long lastHeartbeat = 0;
unsigned long lastWiFiCheck = 0;
unsigned long lastStatsLog = 0;

// ==================================================
// STATUS
// ==================================================

String lastEPC = "-";
String lastRSSI = "-";
String lastPC = "-";

String serverStatus = "WAITING";

bool readerReady = false;

// Waktu frame valid terakhir diterima dari reader. Dipakai
// agar perintah 0x27 tidak dikirim ulang saat reader masih
// mengalirkan notification.
unsigned long lastReaderFrameTime = 0;

// Statistik untuk pengujian (hanya tampil di Serial)
unsigned long frameAcceptedTotal = 0;
unsigned long frameRejectedTotal = 0;
unsigned long parserRejectedTotal = 0;

// Statistik parser: jumlah EPC berbeda yang pernah lolos validasi
#define EPC_HISTORY_SLOTS 32

String epcHistory[EPC_HISTORY_SLOTS];
uint8_t epcHistoryCount = 0;

void rememberValidatedEpc(const String& epc) {

  for (uint8_t i = 0; i < epcHistoryCount; i++) {

    if (epcHistory[i] == epc) {
      return;
    }
  }

  if (epcHistoryCount < EPC_HISTORY_SLOTS) {

    epcHistory[epcHistoryCount] = epc;
    epcHistoryCount++;
  }
}

// ==================================================
// MQTT
// ==================================================

WiFiClient mqttNet;
PubSubClient mqtt(mqttNet);

String deviceId = "esp32";

String telemetryTopic;
String statusTopic;
String commandTopic;

unsigned long lastMqttAttempt = 0;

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
// CRC TAG EPC GEN2
// ==================================================

// CRC-16/CCITT (poly 0x1021, init 0xFFFF), dikirim
// oleh tag dalam bentuk 1's complement, MSB first.

uint16_t calculateTagCrc(
  const uint8_t* data,
  size_t length
) {

  uint16_t crc = 0xFFFF;

  for (size_t i = 0; i < length; i++) {

    crc ^= (uint16_t)data[i] << 8;

    for (uint8_t bit = 0; bit < 8; bit++) {

      if (crc & 0x8000) {
        crc = (uint16_t)((crc << 1) ^ 0x1021);
      } else {
        crc = (uint16_t)(crc << 1);
      }
    }
  }

  return (uint16_t)(crc ^ 0xFFFF);
}

// ==================================================
// VALIDASI FRAME INVENTORY
// ==================================================

// Notification inventory dari EL-UHF-RMT01:
//
// Header | Type | CMD | PL | RSSI | PC | EPC | CRC tag | CRC frame | End
// BB     | 02   | 22  | 2B | 1B   | 2B | nB  | 2B      | 1B        | 7E
//
// PL = 1 (RSSI) + 2 (PC) + n (EPC) + 2 (CRC tag) = n + 5
// Sehingga jumlah byte EPC = PL - 5.

enum FrameVerdict {

  FRAME_VALID,
  FRAME_BAD_END_BYTE,
  FRAME_BAD_FRAME_CHECKSUM,
  FRAME_TOO_SHORT,
  FRAME_NOT_INVENTORY,
  FRAME_PARAMETER_INVALID,
  FRAME_EPC_LENGTH_INVALID,
  FRAME_PC_LENGTH_MISMATCH,
  FRAME_EPC_FORMAT_INVALID,
  FRAME_TAG_CRC_MISMATCH
};

const char* verdictName(FrameVerdict verdict) {

  switch (verdict) {

    case FRAME_VALID:              return "VALID";
    case FRAME_BAD_END_BYTE:       return "END BYTE SALAH";
    case FRAME_BAD_FRAME_CHECKSUM: return "CHECKSUM FRAME SALAH";
    case FRAME_TOO_SHORT:          return "FRAME TERLALU PENDEK";
    case FRAME_NOT_INVENTORY:      return "BUKAN NOTIFICATION INVENTORY";
    case FRAME_PARAMETER_INVALID:  return "PARAMETER LENGTH TIDAK KONSISTEN";
    case FRAME_EPC_LENGTH_INVALID: return "PANJANG EPC TIDAK VALID";
    case FRAME_PC_LENGTH_MISMATCH: return "PANJANG EPC != PC";
    case FRAME_EPC_FORMAT_INVALID: return "FORMAT EPC TIDAK VALID";
    case FRAME_TAG_CRC_MISMATCH:   return "CRC TAG SALAH";
  }

  return "TIDAK DIKETAHUI";
}

const char* frameTypeName(uint8_t type) {

  switch (type) {

    case RFID_TYPE_HOST_COMMAND: return "command host";
    case RFID_TYPE_RESPONSE:     return "response reader";
    case RFID_TYPE_NOTIFICATION: return "notification reader";
  }

  return "unknown";
}

// Panjang EPC dari PC word EPC Gen2.
// Bit 15..11 PC = panjang EPC dalam satuan word (16 bit).
// Nilai 0 berarti reader tidak mengisi PC sehingga hasil
// tidak dapat dipakai sebagai pembanding.

size_t epcLengthFromPc(uint16_t pc) {

  return (size_t)((pc >> 11) & 0x1F) * 2;
}

bool isValidEpcHex(const String& epc) {

  if (epc.length() == 0) {
    return false;
  }

  if ((epc.length() % 2) != 0) {
    return false;
  }

  for (size_t i = 0; i < epc.length(); i++) {

    const char c = epc[i];

    const bool isHex =
      (c >= '0' && c <= '9') ||
      (c >= 'A' && c <= 'F');

    if (!isHex) {
      return false;
    }
  }

  return true;
}

struct InventoryFrame {

  bool parsed = false;

  uint8_t rssi = 0;
  uint16_t pc = 0;
  size_t epcLength = 0;
  size_t pcEpcLength = 0;

  uint16_t tagCrcReceived = 0;
  uint16_t tagCrcCalculated = 0;

  String epc;
};

// Memvalidasi satu frame notification inventory. Frame hanya
// boleh masuk ke deduplikasi dan MQTT bila hasilnya
// FRAME_VALID. CRC tidak boleh dilemahkan untuk membuat
// pembacaan terlihat berhasil.

FrameVerdict validateInventoryFrame(
  const uint8_t* frame,
  size_t frameSize,
  InventoryFrame& info
) {

  info = InventoryFrame();

  if (frameSize < RFID_FRAME_OVERHEAD) {
    return FRAME_TOO_SHORT;
  }

  if (
    frame[1] != RFID_TYPE_NOTIFICATION ||
    frame[2] != RFID_CMD_INVENTORY
  ) {
    return FRAME_NOT_INVENTORY;
  }

  const uint16_t parameterLength =
    ((uint16_t)frame[3] << 8) | frame[4];

  // PL harus konsisten dengan ukuran frame yang sudah
  // lolos validasi checksum di parser

  if (
    (size_t)parameterLength + RFID_FRAME_OVERHEAD !=
    frameSize
  ) {
    return FRAME_PARAMETER_INVALID;
  }

  // Minimal: RSSI(1) + PC(2) + EPC(2) + CRC tag(2)

  const size_t minimumParameter =
    1 + 2 + RFID_MIN_EPC_LENGTH + 2;

  if (parameterLength < minimumParameter) {
    return FRAME_PARAMETER_INVALID;
  }

  const uint8_t* parameter = &frame[5];

  const size_t epcLength = (size_t)parameterLength - 5;

  info.parsed = true;
  info.rssi = parameter[0];
  info.pc = ((uint16_t)parameter[1] << 8) | parameter[2];
  info.epcLength = epcLength;
  info.pcEpcLength = epcLengthFromPc(info.pc);

  // CRC tag menutupi PC + EPC, dikirim 1's complement MSB first

  info.tagCrcCalculated = calculateTagCrc(
    &parameter[1],
    2 + epcLength
  );

  info.tagCrcReceived =
    ((uint16_t)parameter[3 + epcLength] << 8) |
    parameter[4 + epcLength];

  // EPC hanya dibangun bila panjangnya masuk akal, sisanya
  // ditolak sebelum menyentuh memori di luar parameter.

  if (
    epcLength < RFID_MIN_EPC_LENGTH ||
    epcLength > RFID_MAX_EPC_LENGTH ||
    (epcLength % 2) != 0
  ) {
    return FRAME_EPC_LENGTH_INVALID;
  }

  info.epc = bytesToHex(&parameter[3], epcLength);

  // Panjang EPC harus cocok dengan field panjang di PC.
  // PC = 0 berarti reader tidak mengisi PC, jadi pembanding
  // dilewati (bukan dianggap gagal).

  if (
    info.pcEpcLength >= RFID_MIN_EPC_LENGTH &&
    info.pcEpcLength != epcLength
  ) {
    return FRAME_PC_LENGTH_MISMATCH;
  }

  if (!isValidEpcHex(info.epc)) {
    return FRAME_EPC_FORMAT_INVALID;
  }

  if (info.tagCrcCalculated != info.tagCrcReceived) {
    return FRAME_TAG_CRC_MISMATCH;
  }

  return FRAME_VALID;
}

// ==================================================
// DUMP FRAME UNTUK DEBUG
// ==================================================

// info = nullptr untuk frame yang belum/tidak dapat dipetakan
// sebagai notification inventory (mis. checksum frame salah).

void dumpFrameReport(
  const uint8_t* frame,
  size_t frameSize,
  const InventoryFrame* info,
  FrameVerdict verdict
) {

  if (!rfidDebugFrames) {
    return;
  }

  // Batasi laju dump agar loop tidak tersendat

  static unsigned long windowStart = 0;
  static uint16_t dumpsInWindow = 0;

  const unsigned long now = millis();

  if (now - windowStart >= 1000) {

    windowStart = now;
    dumpsInWindow = 0;
  }

  if (dumpsInWindow >= RFID_DEBUG_DUMP_PER_SEC) {
    return;
  }

  dumpsInWindow++;

  const uint8_t type = (frameSize > 1) ? frame[1] : 0;
  const uint8_t command = (frameSize > 2) ? frame[2] : 0;

  const uint16_t parameterLength = (frameSize > 4)
    ? (((uint16_t)frame[3] << 8) | frame[4])
    : 0;

  uint8_t frameCrcReceived = 0;
  uint8_t frameCrcCalculated = 0;

  if (frameSize >= RFID_FRAME_OVERHEAD) {

    frameCrcReceived = frame[frameSize - 2];

    frameCrcCalculated = calculateFrameCRC(
      frame,
      1,
      frameSize - 2
    );
  }

  Serial.println();
  Serial.println("========== RFID RAW FRAME ==========");

  Serial.print("RAW                      : ");
  Serial.println(bytesToHex(frame, frameSize));

  Serial.printf(
    "TYPE                     : %02X (%s)\n",
    type,
    frameTypeName(type)
  );

  Serial.printf("CMD                      : %02X\n", command);

  Serial.printf(
    "PARAMETER LENGTH         : %u\n",
    (unsigned int)parameterLength
  );

  if (info != nullptr && info->parsed) {

    Serial.printf(
      "RSSI                     : %02X\n",
      info->rssi
    );

    Serial.printf(
      "PC                       : %04X\n",
      (unsigned int)info->pc
    );

    Serial.printf(
      "EPC LENGTH (PC)          : %u byte\n",
      (unsigned int)info->pcEpcLength
    );

    Serial.printf(
      "EPC LENGTH (FRAME)       : %u byte\n",
      (unsigned int)info->epcLength
    );

    Serial.print("EPC                      : ");

    if (info->epc.length() > 0) {
      Serial.println(info->epc);
    } else {
      Serial.println("-");
    }

    Serial.printf(
      "TAG CRC RECEIVED         : %04X\n",
      (unsigned int)info->tagCrcReceived
    );

    Serial.printf(
      "TAG CRC CALCULATED       : %04X\n",
      (unsigned int)info->tagCrcCalculated
    );

  } else {

    Serial.println("RSSI                     : -");
    Serial.println("PC                       : -");
    Serial.println("EPC LENGTH (PC)          : -");
    Serial.println("EPC LENGTH (FRAME)       : -");
    Serial.println("EPC                      : -");
    Serial.println("TAG CRC RECEIVED         : -");
    Serial.println("TAG CRC CALCULATED       : -");
  }

  Serial.printf(
    "FRAME CHECKSUM RECEIVED  : %02X\n",
    frameCrcReceived
  );

  Serial.printf(
    "FRAME CHECKSUM CALCULATED: %02X\n",
    frameCrcCalculated
  );

  Serial.printf(
    "VALIDATION               : %s\n",
    verdictName(verdict)
  );

  Serial.println("====================================");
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

      // EPC ditampilkan utuh: 16 karakter pertama di baris
      // atas, sisanya di baris bawah. Label "LAST EPC"
      // dilepas agar EPC 24 karakter tetap terbaca penuh.

      lcd.setCursor(0, 0);
      lcd.print(lastEPC.substring(0, 16));

      lcd.setCursor(0, 1);
      lcd.print(
        lastEPC.substring(min(16, (int)lastEPC.length()))
      );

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
      lcd.print("MQTT BROKER");

      lcd.setCursor(0, 1);

      if (WiFi.status() != WL_CONNECTED) {
        lcd.print("WIFI OFFLINE");
      } else if (mqtt.connected()) {
        lcd.print("CONNECTED");
      } else {
        lcd.print("DISCONNECTED");
      }

      break;

    case 7:

      lcd.setCursor(0, 0);
      lcd.print("SCAN MODE");

      lcd.setCursor(0, 1);

      if (singleScanActive) {
        lcd.print("SINGLE");
      } else if (serverScanMode == SCAN_MULTI) {
        lcd.print("MULTI SCAN");
      } else {
        lcd.print("IDLE");
      }

      break;
  }

  lcdPage++;

  if (lcdPage > 7) {
    lcdPage = 0;
  }
}

// ==================================================
// IDENTITAS PERANGKAT DAN TOPIK MQTT
// ==================================================

String normalizeTopicBase(const String& base) {

  String result = base;
  result.trim();

  while (result.startsWith("/")) {
    result.remove(0, 1);
  }

  while (result.endsWith("/")) {
    result.remove(result.length() - 1);
  }

  if (result.length() == 0) {
    result = CONFIG_DEFAULT_TOPIC_BASE;
  }

  return result;
}

void buildDeviceIdentity() {

  String mac = WiFi.macAddress();
  mac.replace(":", "");
  mac.toUpperCase();

  if (mac.length() >= 6) {
    deviceId = "esp32-" + mac.substring(mac.length() - 6);
  } else {
    deviceId = "esp32-devkit";
  }

  const String base = normalizeTopicBase(config.topicBase);

  telemetryTopic = base + "/" + deviceId + "/telemetry";
  statusTopic = base + "/" + deviceId + "/status";
  commandTopic = base + "/" + deviceId + "/cmd";

  Serial.printf("[MQTT] Device   : %s\n", deviceId.c_str());
  Serial.printf("[MQTT] Telemetry: %s\n", telemetryTopic.c_str());
  Serial.printf("[MQTT] Command  : %s\n", commandTopic.c_str());
}

// ==================================================
// KIRIM DATA RFID KE BROKER MQTT
// ==================================================

bool publishTelemetry(
  String epc,
  String rssi,
  String pc,
  String rawFrame,
  const char* event
) {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("[MQTT] WiFi tidak terhubung");

    serverStatus = "WIFI OFFLINE";

    return false;
  }

  if (!mqtt.connected()) {

    static unsigned long lastOfflineLog = 0;

    if (millis() - lastOfflineLog >= 2000) {

      lastOfflineLog = millis();

      Serial.println("[MQTT] Broker belum terhubung, data ditahan");
    }

    serverStatus = "BROKER OFFLINE";

    return false;
  }

  JsonDocument doc;

  doc["device"] = "ESP32-DEVKIT-V1";
  doc["deviceId"] = deviceId;

  // Alamat IP dipakai halaman device di aplikasi web.
  // Baris ini hanya tercapai saat WiFi terhubung, jadi
  // nilainya adalah IP station yang sedang aktif.

  doc["ip"] = WiFi.localIP().toString();

  doc["status"] = "online";
  doc["counter"] = counter;
  doc["rfid"] = epc;
  doc["rssi"] = rssi;
  doc["pc"] = pc;
  doc["raw"] = rawFrame;
  doc["event"] = event;

  doc["scan"] = (serverScanMode == SCAN_MULTI)
    ? "multi"
    : "idle";

  doc["cmdSeq"] = (unsigned long)serverCommandSeq;
  doc["uptime"] = (unsigned long)(millis() / 1000);

  char payload[MQTT_PAYLOAD_SIZE];

  const size_t length = serializeJson(
    doc,
    payload,
    sizeof(payload)
  );

  if (length == 0) {

    Serial.println("[MQTT] Gagal membuat payload JSON");

    serverStatus = "PAYLOAD ERROR";

    return false;
  }

  // PubSubClient hanya mengirim QoS 0. Keandalan dijaga di
  // level aplikasi: heartbeat berkala mengirim ulang status
  // penuh, dan perintah server dikirim retained.

  const bool published = mqtt.publish(
    telemetryTopic.c_str(),
    (const uint8_t*)payload,
    length,
    false
  );

  if (!published) {

    Serial.printf(
      "[MQTT] Publish gagal (%u byte)\n",
      (unsigned int)length
    );

    serverStatus = "PUBLISH FAILED";

    return false;
  }

  serverStatus = "MQTT SENT";

  Serial.printf(
    "[MQTT] Event '%s' terkirim (%u byte)\n",
    event,
    (unsigned int)length
  );

  return true;
}

// ==================================================
// KONEKSI BROKER MQTT
// ==================================================

void mqttSetup() {

  mqtt.setServer(config.mqttHost.c_str(), config.mqttPort);

  mqtt.setBufferSize(MQTT_BUFFER_SIZE);
  mqtt.setKeepAlive(MQTT_KEEP_ALIVE_SEC);
  mqtt.setSocketTimeout(MQTT_SOCKET_TIMEOUT_SEC);
  mqtt.setCallback(onMqttMessage);
}

bool mqttConnect() {

  if (WiFi.status() != WL_CONNECTED) {
    return false;
  }

  if (config.mqttHost.length() == 0) {

    serverStatus = "NO BROKER";

    return false;
  }

  Serial.printf(
    "[MQTT] Menghubungkan ke %s:%u sebagai %s\n",
    config.mqttHost.c_str(),
    (unsigned int)config.mqttPort,
    deviceId.c_str()
  );

  bool connected = false;

  // Last Will: broker menandai perangkat offline bila
  // koneksi putus tanpa DISCONNECT yang rapi.

  if (config.mqttUser.length() > 0) {

    connected = mqtt.connect(
      deviceId.c_str(),
      config.mqttUser.c_str(),
      config.mqttPassword.c_str(),
      statusTopic.c_str(),
      1,
      true,
      "offline"
    );

  } else {

    connected = mqtt.connect(
      deviceId.c_str(),
      statusTopic.c_str(),
      1,
      true,
      "offline"
    );
  }

  if (!connected) {

    serverStatus = "BROKER OFFLINE";

    Serial.printf(
      "[MQTT] Gagal terhubung, state=%d\n",
      mqtt.state()
    );

    return false;
  }

  serverStatus = "MQTT CONNECTED";

  Serial.println("[MQTT] Terhubung ke broker");

  mqtt.publish(statusTopic.c_str(), "online", true);

  if (mqtt.subscribe(commandTopic.c_str(), 1)) {

    Serial.println("[MQTT] Berlangganan topik perintah");

  } else {

    Serial.println("[MQTT] Gagal berlangganan topik perintah");
  }

  // Laporkan status terbaru tepat setelah terhubung

  publishTelemetry("", "", "", "", "heartbeat");

  return true;
}

void mqttLoop() {

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (mqtt.connected()) {

    mqtt.loop();

    return;
  }

  if (
    millis() - lastMqttAttempt <
    MQTT_RETRY_INTERVAL
  ) {

    return;
  }

  lastMqttAttempt = millis();

  mqttConnect();
}

void mqttDisconnect() {

  if (!mqtt.connected()) {
    return;
  }

  mqtt.publish(statusTopic.c_str(), "offline", true);

  mqtt.disconnect();

  Serial.println("[MQTT] Terputus dari broker");
}

// ==================================================
// TERAPKAN PERINTAH DARI SERVER
// ==================================================

void applyServerCommand(
  const String& mode,
  bool single,
  uint32_t seq
) {

  // Nomor perintah sama = tidak ada perubahan
  if (seq == serverCommandSeq && commandSynced) {
    return;
  }

  serverCommandSeq = seq;
  commandSynced = true;

  const bool wasMulti =
    (serverScanMode == SCAN_MULTI);

  if (mode == "multi") {

    const bool alreadyMulti =
      (serverScanMode == SCAN_MULTI);

    serverScanMode = SCAN_MULTI;
    singlePending = false;
    singleScanActive = false;

    // Perintah baru dengan seq baru selalu memulai sesi
    // multi scan baru, sehingga EPC yang masih tercatat dari
    // sesi sebelumnya harus dilupakan agar terkirim lagi.

    resetEpcFilter();

    if (!alreadyMulti) {
      startMultiInventory();
    }

  } else {

    serverScanMode = SCAN_IDLE;
    singlePending = single;
    singleScanActive = false;

    // Hentikan aliran notification dari reader
    if (wasMulti) {

      stopMultiInventory();

      bufferLength = 0;
    }
  }

  Serial.printf(
    "[CMD] seq=%lu mode=%s single=%u\n",
    (unsigned long)serverCommandSeq,
    mode.c_str(),
    (unsigned int)singlePending
  );
}

// ==================================================
// PERINTAH DARI BROKER MQTT
// ==================================================

void onMqttMessage(
  char* topic,
  byte* payload,
  unsigned int length
) {

  if (strcmp(topic, commandTopic.c_str()) != 0) {
    return;
  }

  JsonDocument doc;

  DeserializationError error = deserializeJson(
    doc,
    payload,
    length
  );

  if (error) {

    Serial.printf(
      "[CMD] JSON error: %s\n",
      error.c_str()
    );

    return;
  }

  const char* mode = doc["mode"] | "idle";
  const bool single = doc["single"] | false;
  const uint32_t seq = doc["seq"] | 0;

  // Opsi debug runtime: {"debug":true} / {"debug":false}.
  // Field ini opsional sehingga payload lama tetap berlaku.

  if (doc["debug"].is<bool>()) {

    rfidDebugFrames = doc["debug"].as<bool>();

    Serial.printf(
      "[DEBUG] Dump frame RFID: %s\n",
      rfidDebugFrames ? "AKTIF" : "NONAKTIF"
    );
  }

  applyServerCommand(
    String(mode),
    single,
    seq
  );
}

// ==================================================
// SELESAIKAN SINGLE SCAN
// ==================================================

void finishSingleScan() {

  if (!singleScanActive) {
    return;
  }

  singleScanActive = false;

  Serial.println("[SINGLE] Selesai tanpa tag");

  publishTelemetry("", "", "", "", "single_done");
}

// ==================================================
// HEARTBEAT
// ==================================================

void sendHeartbeat() {

  Serial.println(
    "[HEARTBEAT] Mengirim status ESP32"
  );

  publishTelemetry("", "", "", "", "heartbeat");
}

// ==================================================
// PROSES FRAME RFID
// ==================================================

void processFrame(
  const uint8_t* frame,
  size_t frameSize
) {

  if (frameSize < RFID_FRAME_OVERHEAD) {

    Serial.println("[RFID] Frame terlalu pendek");

    return;
  }

  // Frame yang sampai ke sini sudah lolos pemeriksaan header,
  // end byte, dan checksum frame di parseRFIDBuffer().

  lastReaderFrameTime = millis();

  const uint8_t type = frame[1];
  const uint8_t command = frame[2];

  const uint16_t parameterLength =
    ((uint16_t)frame[3] << 8) | frame[4];

  const uint8_t* parameter = &frame[5];

  // ----------------------------------------------
  // TIDAK ADA TAG / ERROR INVENTORY (0x01 / 0xFF)
  // ----------------------------------------------

  if (
    type == RFID_TYPE_RESPONSE &&
    command == RFID_CMD_ERROR
  ) {

    const uint8_t errorCode =
      (parameterLength >= 1) ? parameter[0] : 0;

    if (errorCode == RFID_ERROR_NO_TAG) {

      static unsigned long lastNoTagLog = 0;

      if (
        rfidDebugFrames &&
        millis() - lastNoTagLog >= 1000
      ) {

        lastNoTagLog = millis();

        Serial.println(
          "[RFID] Tidak ada tag terdeteksi (0x15)"
        );
      }

      if (singleScanActive) {
        finishSingleScan();
      }

    } else {

      dumpFrameReport(
        frame,
        frameSize,
        nullptr,
        FRAME_NOT_INVENTORY
      );

      Serial.printf(
        "[RFID] Error reader: 0x%02X\n",
        errorCode
      );
    }

    return;
  }

  // ----------------------------------------------
  // NOTIFICATION INVENTORY (0x02 / 0x22)
  // ----------------------------------------------

  if (
    type == RFID_TYPE_NOTIFICATION &&
    command == RFID_CMD_INVENTORY
  ) {

    InventoryFrame info;

    const FrameVerdict verdict =
      validateInventoryFrame(
        frame,
        frameSize,
        info
      );

    // RAW frame dan seluruh field ditampilkan sebelum
    // keputusan valid/tidak diambil.

    dumpFrameReport(
      frame,
      frameSize,
      &info,
      verdict
    );

    if (verdict != FRAME_VALID) {

      frameRejectedTotal++;

      static unsigned long lastRejectLog = 0;

      if (millis() - lastRejectLog >= 1000) {

        lastRejectLog = millis();

        Serial.printf(
          "[RFID] Frame ditolak: %s (total %lu)\n",
          verdictName(verdict),
          frameRejectedTotal
        );

        if (info.parsed) {

          Serial.print("[RFID] EPC ditolak : ");

          if (info.epc.length() > 0) {
            Serial.println(info.epc);
          } else {
            Serial.println("-");
          }

          Serial.printf(
            "[RFID] CRC tag      : terima %04X, hitung %04X\n",
            (unsigned int)info.tagCrcReceived,
            (unsigned int)info.tagCrcCalculated
          );

          // Diagnosis bila modul memakai konvensi CRC berbeda:
          // nilai ini adalah CRC-16 tanpa 1's complement.

          Serial.printf(
            "[RFID] CRC tag (alt) : %04X (tanpa complement)\n",
            (unsigned int)(info.tagCrcCalculated ^ 0xFFFF)
          );
        }
      }

      return;
    }

    frameAcceptedTotal++;

    char rssiText[3];
    char pcText[5];

    snprintf(rssiText, sizeof(rssiText), "%02X", info.rssi);
    snprintf(pcText, sizeof(pcText), "%04X", (unsigned int)info.pc);

    const String rssi = String(rssiText);
    const String pc = String(pcText);

    // EPC diambil dari field yang sudah divalidasi.
    // Tidak ada pemotongan atau penambahan byte.

    const String epc = info.epc;

    const size_t epcLength = info.epcLength;

    // Catat EPC valid untuk statistik pengujian

    rememberValidatedEpc(epc);

    String rawFrame = bytesToHex(
      frame,
      frameSize
    );

    // SIMPAN DATA TERAKHIR

    lastEPC = epc;
    lastRSSI = rssi;
    lastPC = pc;

    // EPC DUPLIKAT / SCAN TIDAK AKTIF

    if (
      serverScanMode != SCAN_MULTI &&
      !singleScanActive
    ) {

      static unsigned long lastIdleLog = 0;
      static unsigned long idleCount = 0;

      idleCount++;

      if (millis() - lastIdleLog >= 1000) {

        lastIdleLog = millis();

        Serial.printf(
          "[RFID] %lu tag diabaikan (scan tidak aktif)\n",
          idleCount
        );

        idleCount = 0;
      }

      return;
    }

    if (isDuplicateEpc(epc)) {

      static unsigned long lastDuplicateLog = 0;
      static unsigned long duplicateCount = 0;

      duplicateCount++;

      if (millis() - lastDuplicateLog >= 1000) {

        lastDuplicateLog = millis();

        Serial.printf(
          "[RFID] %lu EPC duplikat diabaikan\n",
          duplicateCount
        );

        duplicateCount = 0;
      }

      return;
    }

    counter++;

    // SERIAL MONITOR

    Serial.println("--------------------------------");

    Serial.println("[RFID] TAG TERDETEKSI");

    Serial.print("MODE: ");

    if (singleScanActive) {
      Serial.println("SINGLE");
    } else if (serverScanMode == SCAN_MULTI) {
      Serial.println("MULTI");
    } else {
      Serial.println("IDLE");
    }

    Serial.println("RSSI: " + rssi);
    Serial.println("PC  : " + pc);
    Serial.println("EPC : " + epc);

    Serial.printf(
      "EPC LENGTH: %u byte\n",
      (unsigned int)epcLength
    );

    Serial.println("--------------------------------");

    // KIRIM KE SERVER (hanya EPC yang sudah lolos validasi)

    // Bila publish gagal (broker/WiFi putus), EPC dikeluarkan
    // dari filter duplikat dan counter dikembalikan supaya tag
    // yang masih terbaca dikirim ulang di frame berikutnya.

    if (!publishTelemetry(
          epc,
          rssi,
          pc,
          rawFrame,
          "tag"
        )) {

      forgetEpc(epc);

      counter--;
    }

    singleScanActive = false;

    return;
  }

  // ----------------------------------------------
  // FRAME LAIN (ACK perintah, response konfigurasi)
  // ----------------------------------------------

  dumpFrameReport(
    frame,
    frameSize,
    nullptr,
    FRAME_NOT_INVENTORY
  );

  if (serverScanMode != SCAN_MULTI) {

    Serial.printf(
      "[RFID] Frame type=%02X cmd=%02X "
      "(bukan notification inventory)\n",
      type,
      command
    );
  }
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

// Parser hanya menangani bingkai yang valid menurut
// dokumentasi EL-UHF-RMT01. Setiap bingkai yang gagal
// header/end byte/checksum dibuang dan parser melakukan
// sinkronisasi ulang ke 0xBB berikutnya.

void reportParserRejection(const char* reason) {

  parserRejectedTotal++;

  static unsigned long lastLog = 0;
  static unsigned long count = 0;

  count++;

  if (millis() - lastLog >= 2000) {

    lastLog = millis();

    Serial.printf(
      "[PARSER] %lu frame dibuang (%s)\n",
      count,
      reason
    );

    count = 0;
  }
}

void parseRFIDBuffer() {

  while (bufferLength >= 5) {

    // Sinkronisasi ke HEADER BB

    if (frameBuffer[0] != RFID_HEADER) {

      removeBufferBytes(1);

      continue;
    }

    // Byte setelah header harus tipe frame yang dikenal.
    // Pemeriksaan ini mencegah byte 0xBB yang kebetulan ada
    // di dalam data (mis. EPC) dianggap awal frame.

    const uint8_t candidateType = frameBuffer[1];

    if (
      candidateType != RFID_TYPE_HOST_COMMAND &&
      candidateType != RFID_TYPE_RESPONSE &&
      candidateType != RFID_TYPE_NOTIFICATION
    ) {

      removeBufferBytes(1);

      continue;
    }

    const uint16_t parameterLength =
      ((uint16_t)frameBuffer[3] << 8) | frameBuffer[4];

    // PL di luar batas wajar berarti header palsu atau noise

    if (parameterLength > RFID_MAX_PARAMETER_LENGTH) {

      reportParserRejection("panjang parameter di luar batas");

      removeBufferBytes(1);

      continue;
    }

    const size_t expectedLength =
      RFID_FRAME_OVERHEAD + parameterLength;

    // Tunggu seluruh frame terkumpul

    if (bufferLength < expectedLength) {
      return;
    }

    const size_t crcPosition = expectedLength - 2;
    const size_t endPosition = expectedLength - 1;

    // VALIDASI END BYTE

    if (frameBuffer[endPosition] != RFID_END_BYTE) {

      dumpFrameReport(
        frameBuffer,
        expectedLength,
        nullptr,
        FRAME_BAD_END_BYTE
      );

      reportParserRejection("end byte salah");

      removeBufferBytes(1);

      continue;
    }

    // VALIDASI CHECKSUM FRAME
    // CRC = jumlah byte Type..parameter terakhir, ambil LSB

    const uint8_t calculatedCRC =
      calculateFrameCRC(
        frameBuffer,
        1,
        crcPosition
      );

    const uint8_t receivedCRC = frameBuffer[crcPosition];

    if (calculatedCRC != receivedCRC) {

      dumpFrameReport(
        frameBuffer,
        expectedLength,
        nullptr,
        FRAME_BAD_FRAME_CHECKSUM
      );

      reportParserRejection("checksum frame salah");

      removeBufferBytes(1);

      continue;
    }

    // FRAME VALID: teruskan ke pemroses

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

// Seluruh byte yang tersedia dikuras dulu ke frameBuffer,
// baru di-parse. Dengan begitu proses publish MQTT atau
// update LCD tidak memotong pembacaan satu frame di
// tengah jalan.

void readRFID() {

  size_t drained = 0;

  while (
    RFID.available() > 0 &&
    drained < RFID_DRAIN_LIMIT
  ) {

    if (bufferLength >= BUFFER_SIZE) {

      // Coba kosongkan frame yang sudah lengkap dahulu

      parseRFIDBuffer();

      if (bufferLength >= BUFFER_SIZE) {

        Serial.println(
          "[PARSER] Buffer penuh, data UART dibuang"
        );

        bufferLength = 0;
      }
    }

    const int incoming = RFID.read();

    if (incoming < 0) {
      break;
    }

    const uint8_t incomingByte = (uint8_t)incoming;

    if (
      rfidDebugFrames &&
      serverScanMode != SCAN_MULTI
    ) {

      Serial.printf("%02X ", incomingByte);
    }

    frameBuffer[bufferLength++] = incomingByte;

    drained++;
  }

  if (
    rfidDebugFrames &&
    drained > 0 &&
    RFID.available() == 0 &&
    serverScanMode != SCAN_MULTI
  ) {

    Serial.println();
  }

  parseRFIDBuffer();
}

// ==================================================
// KIRIM PERINTAH KE READER
// ==================================================

bool sendReaderCommand(
  const uint8_t* command,
  size_t length,
  const char* label
) {

  const size_t written = RFID.write(command, length);

  // flush() hanya menunggu TX selesai, bukan membuang RX
  RFID.flush();

  if (written != length) {

    Serial.printf(
      "[RFID] Gagal mengirim %s (%u/%u byte)\n",
      label,
      (unsigned int)written,
      (unsigned int)length
    );

    return false;
  }

  Serial.printf(
    "[RFID] %s dikirim: %s\n",
    label,
    bytesToHex(command, length).c_str()
  );

  return true;
}

// ==================================================
// PROBE IDENTITAS MODUL (0x03)
// ==================================================

// Mengirim permintaan informasi modul dan memvalidasi
// jawabannya dengan checksum frame. Keberhasilan probe
// membuktikan baud rate, pemetaan pin RX/TX, dan jalur
// UART bekerja sebelum inventory dijalankan.

bool probeReaderModule() {

  uint8_t response[RFID_PROBE_BUFFER];
  size_t responseLength = 0;

  // Buang sisa byte agar jawaban lama tidak terbaca

  while (RFID.available() > 0) {
    RFID.read();
  }

  if (!sendReaderCommand(
        GET_MODULE_INFO,
        sizeof(GET_MODULE_INFO),
        "Get module info (0x03)"
      )) {

    return false;
  }

  const unsigned long start = millis();

  while (
    millis() - start < RFID_PROBE_TIMEOUT &&
    responseLength < sizeof(response)
  ) {

    while (
      RFID.available() > 0 &&
      responseLength < sizeof(response)
    ) {

      response[responseLength++] = (uint8_t)RFID.read();
    }

    if (responseLength >= RFID_FRAME_OVERHEAD) {
      break;
    }

    delay(2);
  }

  // Cari frame valid di dalam buffer (abaikan byte sampah)

  bool found = false;
  size_t frameStart = 0;
  uint16_t parameterLength = 0;

  for (
    size_t offset = 0;
    offset + RFID_FRAME_OVERHEAD <= responseLength;
    offset++
  ) {

    if (response[offset] != RFID_HEADER) {
      continue;
    }

    const uint8_t type = response[offset + 1];

    if (
      type != RFID_TYPE_RESPONSE &&
      type != RFID_TYPE_NOTIFICATION
    ) {
      continue;
    }

    const uint16_t pl =
      ((uint16_t)response[offset + 3] << 8) |
      response[offset + 4];

    if (pl > RFID_MAX_PARAMETER_LENGTH) {
      continue;
    }

    const size_t frameLength =
      RFID_FRAME_OVERHEAD + pl;

    if (offset + frameLength > responseLength) {
      continue;
    }

    if (response[offset + frameLength - 1] != RFID_END_BYTE) {
      continue;
    }

    if (
      calculateFrameCRC(
        response + offset,
        1,
        frameLength - 2
      ) != response[offset + frameLength - 2]
    ) {
      continue;
    }

    found = true;
    frameStart = offset;
    parameterLength = pl;
    break;
  }

  if (!found) {

    Serial.println(
      "[RFID] PERINGATAN: modul tidak menjawab perintah 0x03"
    );

    Serial.println(
      "[RFID] Periksa baud rate (115200 8N1), kabel TX/RX "
      "reader, dan catu daya reader"
    );

    while (RFID.available() > 0) {
      RFID.read();
    }

    bufferLength = 0;

    return false;
  }

  Serial.printf(
    "[RFID] Modul menjawab: type=%02X cmd=%02X PL=%u\n",
    response[frameStart + 1],
    response[frameStart + 2],
    (unsigned int)parameterLength
  );

  if (
    response[frameStart + 2] == 0x03 &&
    parameterLength > 1
  ) {

    const uint8_t* parameter = &response[frameStart + 5];

    char info[48];
    size_t infoLength = parameterLength - 1;

    if (infoLength > sizeof(info) - 1) {
      infoLength = sizeof(info) - 1;
    }

    for (size_t i = 0; i < infoLength; i++) {

      const uint8_t c = parameter[i + 1];

      info[i] = (c >= 0x20 && c < 0x7F)
        ? (char)c
        : '.';
    }

    info[infoLength] = '\0';

    Serial.printf("[RFID] Versi modul: %s\n", info);
  }

  while (RFID.available() > 0) {
    RFID.read();
  }

  bufferLength = 0;

  return true;
}

// ==================================================
// PERINTAH INVENTORY
// ==================================================

void requestRFIDScan() {

  sendReaderCommand(
    SINGLE_INVENTORY,
    sizeof(SINGLE_INVENTORY),
    "Single Inventory (0x22)"
  );
}

// Multiple inventory: notification (type 0x02)
// dialirkan sendiri oleh reader sampai dihentikan 0x28
void startMultiInventory() {

  const bool sent = sendReaderCommand(
    MULTI_INVENTORY,
    sizeof(MULTI_INVENTORY),
    "Multiple Inventory (0x27)"
  );

  // Beri waktu reader mulai bekerja sebelum keep-alive
  // berikutnya dihitung

  if (sent) {
    lastReaderFrameTime = millis();
  }
}

void stopMultiInventory() {

  sendReaderCommand(
    STOP_MULTI_INVENTORY,
    sizeof(STOP_MULTI_INVENTORY),
    "Stop Multiple Inventory (0x28)"
  );
}

// ==================================================
// KONEKSI WIFI
// ==================================================

bool connectWiFi(const AppConfig& cfg) {

  if (cfg.ssid.length() == 0) {

    Serial.println("[WIFI] SSID belum diatur");

    return false;
  }

  if (
    WiFi.status() == WL_CONNECTED &&
    WiFi.SSID() == cfg.ssid
  ) {

    Serial.println("[WIFI] Sudah terhubung");

    return true;
  }

  WiFi.mode(WIFI_STA);

  WiFi.begin(
    cfg.ssid.c_str(),
    cfg.wifiPassword.c_str()
  );

  Serial.print("[WIFI] Menghubungkan ke ");
  Serial.println(cfg.ssid);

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
// MODE SCAN
// ==================================================

void enterScanMode() {

  Serial.println("[MODE] Masuk mode SCAN");

  currentMode = MODE_SCAN;

  stopConfigPortal();

  WiFi.mode(WIFI_STA);

  connectWiFi(config);

  // Topik MQTT bergantung pada MAC perangkat

  buildDeviceIdentity();

  mqttSetup();

  // Bersihkan sisa data UART agar tidak jadi frame palsu

  while (RFID.available()) {
    RFID.read();
  }

  bufferLength = 0;

  // Pastikan reader tidak masih streaming dari sesi sebelumnya

  stopMultiInventory();

  resetEpcFilter();

  // Mulai dari IDLE, menunggu perintah dashboard

  serverScanMode = SCAN_IDLE;
  singlePending = false;
  singleScanActive = false;

  serverCommandSeq = 0;
  commandSynced = false;

  lastHeartbeat = millis();
  lastWiFiCheck = millis();
  lastMqttAttempt = millis();

  // Reset statistik dan penanda waktu reader

  lastReaderFrameTime = millis();
  lastStatsLog = millis();

  frameAcceptedTotal = 0;
  frameRejectedTotal = 0;
  parserRejectedTotal = 0;

  epcHistoryCount = 0;

  for (uint8_t i = 0; i < EPC_HISTORY_SLOTS; i++) {
    epcHistory[i] = "";
  }

  lcdPage = 0;
  lastLCDUpdate = millis() - LCD_INTERVAL;

  lcd.clear();

  Serial.println(
    "[SYSTEM] Mode scan awal: IDLE "
    "(menunggu perintah server)"
  );

  mqttConnect();

  Serial.println("[SYSTEM] ESP32 siap");
}

// ==================================================
// MODE KONFIGURASI
// ==================================================

// Bila Wi-Fi gagal saat boot, perangkat menetap di mode
// CONFIG. Setelah AP menganggur selama batas ini tanpa
// ada ponsel yang terhubung, perangkat restart agar Wi-Fi
// dicoba ulang dan mode SCAN bisa dicapai tanpa menekan
// tombol. Timer dipegang ulang selama masih ada client AP.

const unsigned long CONFIG_IDLE_RESTART = 180000;

unsigned long configIdleSince = 0;

void enterConfigMode() {

  Serial.println("[MODE] Masuk mode KONFIGURASI");

  // Lepas broker agar dashboard melihat perangkat offline

  mqttDisconnect();

  currentMode = MODE_CONFIG;

  configIdleSince = millis();

  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("SETUP MODE");

  lcd.setCursor(0, 1);
  lcd.print("Menyalakan AP..");

  startConfigPortal(config, enterScanMode);

  configLcdPage = 0;
  lastLCDUpdate = millis() - LCD_INTERVAL;
}

// ==================================================
// LCD MODE KONFIGURASI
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
// TOMBOL SETUP (TAHAN 3 DETIK)
// ==================================================

void checkSetupButton() {

  // Hanya berlaku di mode scan
  if (currentMode != MODE_SCAN) {

    buttonHeld = false;

    return;
  }

  const bool pressed =
    (digitalRead(BUTTON_PIN) == LOW);

  if (pressed && !buttonHeld) {

    buttonHeld = true;
    buttonHoldStart = millis();

    return;
  }

  if (pressed && buttonHeld) {

    if (
      millis() - buttonHoldStart <
      BUTTON_HOLD_TIME
    ) {

      return;
    }

    buttonHeld = false;

    Serial.println(
      "[BUTTON] Tombol ditahan 3 detik"
    );

    enterConfigMode();

    return;
  }

  if (!pressed && buttonHeld) {

    buttonHeld = false;

    Serial.println(
      "[BUTTON] Tekan singkat diabaikan"
    );
  }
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

  // Buffer RX harus diperbesar sebelum begin()

  RFID.setRxBufferSize(RFID_UART_RX_BUFFER);

  RFID.begin(
    RFID_BAUD,
    SERIAL_8N1,
    RFID_RX,
    RFID_TX
  );

  // Verifikasi jalur UART sebelum inventory dijalankan

  readerReady = probeReaderModule();

  Serial.printf(
    "[RFID] Jalur UART: %s (RX=GPIO%d, TX=GPIO%d, %u baud)\n",
    readerReady ? "OK" : "BELUM TERVERIFIKASI",
    RFID_RX,
    RFID_TX,
    (unsigned int)RFID_BAUD
  );

  // KONFIGURASI TERSIMPAN

  if (ConfigStore::load(config)) {

    Serial.println("[CONFIG] Konfigurasi ditemukan");

  } else {

    Serial.println("[CONFIG] Belum ada konfigurasi");
  }

  // STATUS DI LCD

  lcd.setCursor(0, 0);
  lcd.print("CONNECTING WIFI");

  lcd.setCursor(0, 1);

  if (config.ssid.length() > 0) {
    lcd.print(config.ssid.substring(0, 16));
  } else {
    lcd.print("NO CONFIG");
  }

  // MODE SCAN HANYA JIKA KONFIGURASI VALID

  if (config.isValid() && connectWiFi(config)) {

    enterScanMode();

    return;
  }

  enterConfigMode();
}

// ==================================================
// LOOP
// ==================================================

void loop() {

  // 0. MODE KONFIGURASI (portal setup)

  if (currentMode == MODE_CONFIG) {

    loopConfigPortal();
    updateConfigLCD();
    checkSetupButton();

    // Keluar dari mode CONFIG bila AP menganggur terlalu
    // lama dan konfigurasi tersimpan sudah lengkap. Client
    // portal yang sedang terhubung menahan restart.

    if (WiFi.softAPgetStationNum() > 0) {

      configIdleSince = millis();

    } else if (
      config.isValid() &&
      millis() - configIdleSince >= CONFIG_IDLE_RESTART
    ) {

      Serial.println(
        "[MODE] AP menganggur, restart untuk mencoba Wi-Fi lagi"
      );

      ESP.restart();
    }

    return;
  }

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

    if (WiFi.status() == WL_CONNECTED && mqtt.connected()) {
      sendHeartbeat();
    }
  }

  // 4. KONEKSI MQTT + PERINTAH DARI BROKER

  mqttLoop();

  // 5. SCAN RFID SESUAI PERINTAH SERVER

  if (serverScanMode == SCAN_MULTI) {

    // Reader mengalirkan notification sendiri. Perintah 0x27
    // hanya dikirim ulang bila reader sudah benar-benar
    // diam selama MULTI_REFRESH_INTERVAL (mis. setelah CNT
    // habis). Dengan begitu perintah tidak dikirim di
    // tengah aliran notification yang belum selesai.

    if (
      millis() - lastReaderFrameTime >=
      MULTI_REFRESH_INTERVAL
    ) {

      startMultiInventory();
    }

  } else if (singlePending && !singleScanActive) {

    singlePending = false;
    singleScanActive = true;
    singleScanStart = millis();

    // Single scan selalu melaporkan tag yang ada
    resetEpcFilter();

    requestRFIDScan();
  }

  // 6. RINGKASAN STATISTIK RFID (SERIAL)

  if (
    millis() - lastStatsLog >=
    RFID_STATS_INTERVAL
  ) {

    lastStatsLog = millis();

    Serial.printf(
      "[STATS] frame_valid=%lu frame_ditolak=%lu "
      "parser_ditolak=%lu tag_unik=%u tag_terkirim=%lu\n",
      frameAcceptedTotal,
      frameRejectedTotal,
      parserRejectedTotal,
      (unsigned int)epcHistoryCount,
      counter
    );
  }

  // 7. BATAS WAKTU SINGLE SCAN

  if (
    singleScanActive &&
    millis() - singleScanStart >=
    SINGLE_SCAN_TIMEOUT
  ) {

    finishSingleScan();
  }

  // 8. CEK WIFI

  checkWiFi();

  // 9. TOMBOL SETUP (TAHAN 3 DETIK)

  checkSetupButton();
}
