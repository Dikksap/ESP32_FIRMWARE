#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include <Arduino.h>

// ==================================================
// BATAS PANJANG KONFIGURASI
// ==================================================

#define CONFIG_MAX_SSID 32
#define CONFIG_MAX_PASSWORD 64
#define CONFIG_MAX_URL 128

// ==================================================
// STRUKTUR KONFIGURASI
// ==================================================

struct AppConfig {

  String ssid;
  String wifiPassword;
  String serverUrl;

  // SSID wajib ada dan URL harus http:// atau https://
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
