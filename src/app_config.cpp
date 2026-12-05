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
const char* KEY_HOST = "mqttHost";
const char* KEY_PORT = "mqttPort";
const char* KEY_USER = "mqttUser";
const char* KEY_MQTT_PASS = "mqttPass";
const char* KEY_TOPIC = "topic";

// Kunci lama (HTTP): hanya dibaca sekali untuk migrasi
const char* KEY_LEGACY_URL = "url";

// ----------------------------------------------
// VALIDASI TOPIK MQTT
// ----------------------------------------------

bool isValidTopicBase(const String& topic) {

  if (
    topic.length() == 0 ||
    topic.length() > CONFIG_MAX_TOPIC
  ) {
    return false;
  }

  if (topic.startsWith("/") || topic.endsWith("/")) {
    return false;
  }

  // Wildcard dan karakter kontrol tidak boleh dipakai
  // sebagai prefix milik perangkat
  for (size_t i = 0; i < topic.length(); i++) {

    const char c = topic[i];

    if (c == '+' || c == '#' || c == ' ' || c == '$') {
      return false;
    }

    if ((uint8_t)c < 0x20) {
      return false;
    }
  }

  return true;
}

bool isValidHost(const String& host) {

  if (
    host.length() == 0 ||
    host.length() > CONFIG_MAX_HOST
  ) {
    return false;
  }

  for (size_t i = 0; i < host.length(); i++) {

    const char c = host[i];

    if (c == ' ' || c == '/' || c == ':' || c == '\\') {
      return false;
    }

    if ((uint8_t)c < 0x20) {
      return false;
    }
  }

  return true;
}

// ----------------------------------------------
// MIGRASI DARI KONFIGURASI HTTP LAMA
// ----------------------------------------------

// Konfigurasi lama hanya menyimpan URL server HTTP
// (http://host:3000/api/esp32). Ambil host-nya saja,
// lalu pakai port broker default karena broker MQTT
// berjalan di port yang berbeda.
bool hostFromLegacyUrl(const String& url, String& host) {

  String rest = url;
  rest.trim();

  if (rest.startsWith("http://")) {
    rest.remove(0, 7);
  } else if (rest.startsWith("https://")) {
    rest.remove(0, 8);
  } else {
    return false;
  }

  const int slash = rest.indexOf('/');
  if (slash >= 0) {
    rest = rest.substring(0, slash);
  }

  const int colon = rest.indexOf(':');
  if (colon >= 0) {
    rest = rest.substring(0, colon);
  }

  rest.trim();

  if (rest.length() == 0 || rest.length() > CONFIG_MAX_HOST) {
    return false;
  }

  host = rest;
  return true;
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

  if (!isValidHost(mqttHost)) {
    return false;
  }

  if (mqttPort == 0) {
    return false;
  }

  if (mqttUser.length() > CONFIG_MAX_HOST) {
    return false;
  }

  if (mqttPassword.length() > CONFIG_MAX_PASSWORD) {
    return false;
  }

  return isValidTopicBase(topicBase);
}

namespace ConfigStore {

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

  size_t written = preferences.putString(KEY_HOST, config.mqttHost);

  written += preferences.putUShort(KEY_PORT, config.mqttPort);
  written += preferences.putString(KEY_USER, config.mqttUser);
  written += preferences.putString(KEY_MQTT_PASS, config.mqttPassword);
  written += preferences.putString(KEY_TOPIC, config.topicBase);

  // Kunci lama tidak dipakai lagi
  preferences.remove(KEY_LEGACY_URL);

  preferences.end();

  if (written == 0) {

    Serial.println("[CONFIG] Gagal menyimpan konfigurasi MQTT");

    return false;
  }

  Serial.println("[CONFIG] Konfigurasi tersimpan di NVS");

  return true;
}

bool load(AppConfig& config) {

  if (!preferences.begin(PREF_NAMESPACE, true)) {

    Serial.println("[CONFIG] Gagal membuka NVS");

    return false;
  }

  config.ssid = preferences.getString(KEY_SSID, "");
  config.wifiPassword = preferences.getString(KEY_PASSWORD, "");

  config.mqttHost = preferences.getString(KEY_HOST, "");
  config.mqttPort = preferences.getUShort(
    KEY_PORT,
    CONFIG_DEFAULT_MQTT_PORT
  );
  config.mqttUser = preferences.getString(KEY_USER, "");
  config.mqttPassword = preferences.getString(KEY_MQTT_PASS, "");
  config.topicBase = preferences.getString(
    KEY_TOPIC,
    CONFIG_DEFAULT_TOPIC_BASE
  );

  const String legacyUrl = preferences.getString(KEY_LEGACY_URL, "");

  preferences.end();

  // KONFIGURASI LAMA (HTTP) -> MQTT

  bool migrated = false;

  if (config.mqttHost.length() == 0 && legacyUrl.length() > 0) {

    String host;

    if (hostFromLegacyUrl(legacyUrl, host)) {

      config.mqttHost = host;
      config.mqttPort = CONFIG_DEFAULT_MQTT_PORT;
      config.topicBase = CONFIG_DEFAULT_TOPIC_BASE;
      migrated = true;

      Serial.print("[CONFIG] Migrasi URL HTTP lama ke broker MQTT: ");
      Serial.println(config.mqttHost);
    }
  }

  if (migrated && config.isValid()) {
    save(config);
  }

  return config.isValid();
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
