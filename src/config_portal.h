#ifndef CONFIG_PORTAL_H
#define CONFIG_PORTAL_H

#include <Arduino.h>

#include "app_config.h"

// ==================================================
// PARAMETER ACCESS POINT
// ==================================================

#define SETUP_AP_SSID "RSV-RFID-SETUP"
#define SETUP_AP_PASSWORD "rsvrfid2024"
#define SETUP_AP_IP "192.168.4.1"

// ==================================================
// API PORTAL KONFIGURASI
// ==================================================

typedef void (*PortalCallback)();

void startConfigPortal(
  AppConfig& config,
  PortalCallback onSaved
);

void loopConfigPortal();

void stopConfigPortal();

bool isConfigPortalActive();

#endif
