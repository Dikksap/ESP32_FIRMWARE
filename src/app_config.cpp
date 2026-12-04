#include "app_config.h"

#include <Preferences.h>

// ==================================================
// PENYIMPANAN KONFIGURASI (NVS)
// ==================================================

namespace {

Preferences preferences;

const char* PREF_NAMESPACE = "rfidcfg";
const char* KEY_SSID = "ssid";
const char* KEY_PASSWORD = "pass";
const char* KEY_URL = "url";

bool isHttpUrl(const String& url) {

  const bool isHttps = url.startsWith("https://");
  const bool isHttp = url.startsWith("http://");

  if (!isHttp && !isHttps) {
    return false;
  }

  const size_t schemeLength = isHttps ? 8 : 7;

  return url.length() > schemeLength;
}

}  // namespace

bool AppConfig::isValid() const {

  if (
    ssid.length() == 0 ||
    ssid.length() > CONFIG_MAX_SSID
  ) {
    return false;
  }

  if (wifiPassword.length() > CONFIG_MAX_PASSWORD) {
    return false;
  }

  if (
    serverUrl.length() == 0 ||
    serverUrl.length() > CONFIG_MAX_URL
  ) {
    return false;
  }

  return isHttpUrl(serverUrl);
}

namespace ConfigStore {

bool load(AppConfig& config) {

  if (!preferences.begin(PREF_NAMESPACE, true)) {

    Serial.println("[CONFIG] Gagal membuka NVS");

    return false;
  }

  config.ssid = preferences.getString(KEY_SSID, "");
  config.wifiPassword = preferences.getString(KEY_PASSWORD, "");
  config.serverUrl = preferences.getString(KEY_URL, "");

  preferences.end();

  return config.isValid();
}

bool save(const AppConfig& config) {

  if (!config.isValid()) {
    return false;
  }

  if (!preferences.begin(PREF_NAMESPACE, false)) {

    Serial.println("[CONFIG] Gagal membuka NVS untuk menyimpan");

    return false;
  }

  preferences.putString(KEY_SSID, config.ssid);
  preferences.putString(KEY_PASSWORD, config.wifiPassword);

  const size_t written =
    preferences.putString(KEY_URL, config.serverUrl);

  preferences.end();

  if (written == 0) {

    Serial.println("[CONFIG] Gagal menyimpan URL server");

    return false;
  }

  Serial.println("[CONFIG] Konfigurasi tersimpan di NVS");

  return true;
}

void clear() {

  if (!preferences.begin(PREF_NAMESPACE, false)) {
    return;
  }

  preferences.clear();
  preferences.end();

  Serial.println("[CONFIG] Konfigurasi dihapus");
}

}  // namespace ConfigStore
