#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <Arduino.h>

// ==================================================
// BATAS PANJANG KONFIGURASI
// ==================================================

#define CONFIG_MAX_SSID 32
#define CONFIG_MAX_PASSWORD 64
#define CONFIG_MAX_HOST 64
#define CONFIG_MAX_TOPIC 64

// ==================================================
// NILAI DEFAULT BROKER MQTT
// ==================================================

#define CONFIG_DEFAULT_MQTT_PORT 1883
#define CONFIG_DEFAULT_TOPIC_BASE "rsv/rfid"

// ==================================================
// STRUKTUR KONFIGURASI
// ==================================================

struct AppConfig {

  String ssid;
  String wifiPassword;

  // Broker MQTT (menggantikan URL server HTTP)
  String mqttHost;
  uint16_t mqttPort = CONFIG_DEFAULT_MQTT_PORT;
  String mqttUser;
  String mqttPassword;

  // Prefix topik, misal "rsv/rfid" -> rsv/rfid/<device>/telemetry
  String topicBase = CONFIG_DEFAULT_TOPIC_BASE;

  // SSID dan host broker wajib ada, port dan topik harus valid
  bool isValid() const;
};

// ==================================================
// PENYIMPANAN NVS
// ==================================================

namespace ConfigStore {

bool load(AppConfig& config);
bool save(const AppConfig& config);
void clear();

}

#endif
