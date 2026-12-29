#pragma once
// Kendi ağın için secrets.example.h dosyasını secrets.h adıyla kopyala.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#define WIFI_SSID "Wokwi-GUEST"  // Wokwi simülatörünün açık ağı
#define WIFI_PASS ""
#endif

#define PROBE_PERIOD_MS 5000
#define PROBE_TIMEOUT_MS 1500
#define DNS_TEST_HOST "example.com"

#define LED_LINK 16
#define LED_GATEWAY 17
#define LED_WAN 18
#define LED_DNS 19
#define BTN_FAULT 4  // her basışta sıradaki arızayı taklit eder
