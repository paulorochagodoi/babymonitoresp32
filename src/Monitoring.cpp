#include "bm_config.h"
#include "Monitoring.h"
#include "Settings.h"
#include "WiFiManager.h"
#include <WiFi.h>

// temperatureRead() is declared by the Arduino-ESP32 core (esp32-hal.h, pulled
// in via Arduino.h). Uncalibrated on the classic ESP32, but adequate for an
// overheat indication.

void Monitoring::statusJson(JsonObject out) {
  out["uptime_s"] = (uint32_t)(millis() / 1000);
  out["free_heap"] = ESP.getFreeHeap();
  out["min_free_heap"] = ESP.getMinFreeHeap();
  out["fw_version"] = BM_FW_VERSION;
  out["has_camera"] = (bool)BM_HAS_CAMERA;

  if (settings_.system.measureTemperature) {
    float t = temperatureRead();
    out["temperature_c"] = t;
    out["overheat"] = settings_.system.warnOverheat && t >= kOverheatC;
  } else {
    out["temperature_c"] = nullptr;
    out["overheat"] = false;
  }

  JsonObject net = out["network"].to<JsonObject>();
  net["role"] = (wifi_.role() == WifiRole::Client) ? "client" : "access_point";
  net["ssid"] = wifi_.currentSsid();
  net["ip"] = wifi_.currentIp().toString();
  if (wifi_.role() == WifiRole::Client) net["rssi"] = WiFi.RSSI();
}

bool Monitoring::overheating() {
  if (!settings_.system.measureTemperature || !settings_.system.warnOverheat)
    return false;
  return temperatureRead() >= kOverheatC;
}
