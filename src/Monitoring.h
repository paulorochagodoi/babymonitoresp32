// ===========================================================================
//  Monitoring - device health reporting (ports site/public/server_status.php
//  and the system_settings monitoring options): temperature, free memory,
//  uptime and an overheat warning flag.
// ===========================================================================
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

class Settings;
class WiFiManager;

class Monitoring {
 public:
  Monitoring(Settings& s, WiFiManager& w) : settings_(s), wifi_(w) {}
  void statusJson(JsonObject out);
  // True when the SoC temperature crosses the warning threshold.
  bool overheating();

 private:
  Settings& settings_;
  WiFiManager& wifi_;
  static constexpr float kOverheatC = 80.0f;
};
