#include "bm_config.h"
#include "WiFiManager.h"
#include "Settings.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <Preferences.h>

static const char* kNetNvsKey = "networks";

void WiFiManager::begin() {
  WiFi.persistent(false);
  WiFi.setHostname(settings_.device.hostname.c_str());
  loadKnownNetworks();

  // Try known networks first, matching the original "client preferred,
  // access-point as fallback" behaviour.
  if (knownCount_ > 0 && activateClientMode()) {
    return;
  }
  startAccessPoint();
}

bool WiFiManager::startAccessPoint() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_AP);
  IPAddress ip(BM_AP_IP), gw(BM_AP_GW), mask(BM_AP_MASK);
  WiFi.softAPConfig(ip, gw, mask);
  bool ok = WiFi.softAP(settings_.device.apSsid.c_str(),
                        settings_.device.apPassword.c_str(),
                        settings_.device.apChannel);
  if (!ok) {
    Serial.println(F("[wifi] failed to start access point"));
    return false;
  }
  role_ = WifiRole::AccessPoint;

  // Captive DNS: resolve every hostname to the device so the phone's captive
  // portal pops up and "http://babymonitor" works without a real DNS server.
  if (!dns_) dns_ = new DNSServer();
  dns_->stop();
  dns_->setErrorReplyCode(DNSReplyCode::NoError);
  dns_->start(53, "*", ip);

  Serial.printf("[wifi] access point '%s' at %s\n",
                settings_.device.apSsid.c_str(), ip.toString().c_str());
  return true;
}

bool WiFiManager::startClient(const String& ssid, const String& psk, uint32_t timeoutMs) {
  if (dns_) dns_->stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(settings_.device.hostname.c_str());
  WiFi.begin(ssid.c_str(), psk.c_str());

  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
    delay(200);
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.printf("[wifi] could not join '%s'\n", ssid.c_str());
    return false;
  }
  role_ = WifiRole::Client;
  Serial.printf("[wifi] joined '%s' as %s\n", ssid.c_str(),
                WiFi.localIP().toString().c_str());
  return true;
}

bool WiFiManager::activateApMode() {
  return startAccessPoint();
}

bool WiFiManager::activateClientMode() {
  // Try each known network in turn until one connects.
  for (uint8_t i = 0; i < knownCount_; ++i) {
    if (startClient(known_[i].ssid, known_[i].psk, BM_STA_CONNECT_TIMEOUT_MS)) {
      return true;
    }
  }
  return false;
}

bool WiFiManager::isClientConnected() const {
  return role_ == WifiRole::Client && WiFi.status() == WL_CONNECTED;
}

String WiFiManager::currentSsid() const {
  if (role_ == WifiRole::Client) return WiFi.SSID();
  return settings_.device.apSsid;
}

IPAddress WiFiManager::currentIp() const {
  if (role_ == WifiRole::Client) return WiFi.localIP();
  return WiFi.softAPIP();
}

void WiFiManager::loop() {
  if (role_ == WifiRole::AccessPoint && dns_) {
    dns_->processNextRequest();
  }
  // Watchdog: if we drop the client link for good, fall back to the AP so the
  // user can still reach the monitor (mirrors network_switch_timeout).
  if (role_ == WifiRole::Client && millis() - lastLinkCheck_ > 5000) {
    lastLinkCheck_ = millis();
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println(F("[wifi] client link lost, attempting recovery"));
      if (!activateClientMode()) startAccessPoint();
    }
  }
}

// ----- Known network persistence ------------------------------------------

void WiFiManager::loadKnownNetworks() {
  knownCount_ = 0;
  Preferences prefs;
  if (!prefs.begin(BM_NVS_NAMESPACE, true)) return;
  String blob = prefs.getString(kNetNvsKey, "");
  prefs.end();
  if (blob.isEmpty()) return;
  JsonDocument doc;
  if (deserializeJson(doc, blob)) return;
  for (JsonObjectConst n : doc.as<JsonArrayConst>()) {
    if (knownCount_ >= BM_MAX_KNOWN_NETWORKS) break;
    known_[knownCount_].ssid = n["ssid"].as<String>();
    known_[knownCount_].psk = n["psk"].as<String>();
    knownCount_++;
  }
}

void WiFiManager::saveKnownNetworks() {
  JsonDocument doc;
  JsonArray arr = doc.to<JsonArray>();
  for (uint8_t i = 0; i < knownCount_; ++i) {
    JsonObject n = arr.add<JsonObject>();
    n["ssid"] = known_[i].ssid;
    n["psk"] = known_[i].psk;
  }
  String blob;
  serializeJson(doc, blob);
  Preferences prefs;
  if (!prefs.begin(BM_NVS_NAMESPACE, false)) return;
  prefs.putString(kNetNvsKey, blob);
  prefs.end();
}

bool WiFiManager::addKnownNetwork(const String& ssid, const String& psk) {
  if (ssid.isEmpty()) return false;
  for (uint8_t i = 0; i < knownCount_; ++i) {
    if (known_[i].ssid == ssid) {   // update existing password
      known_[i].psk = psk;
      saveKnownNetworks();
      return true;
    }
  }
  if (knownCount_ >= BM_MAX_KNOWN_NETWORKS) return false;
  known_[knownCount_].ssid = ssid;
  known_[knownCount_].psk = psk;
  knownCount_++;
  saveKnownNetworks();
  return true;
}

bool WiFiManager::removeKnownNetwork(const String& ssid) {
  for (uint8_t i = 0; i < knownCount_; ++i) {
    if (known_[i].ssid == ssid) {
      for (uint8_t j = i; j + 1 < knownCount_; ++j) known_[j] = known_[j + 1];
      knownCount_--;
      saveKnownNetworks();
      return true;
    }
  }
  return false;
}

void WiFiManager::removeAllKnownNetworks() {
  knownCount_ = 0;
  saveKnownNetworks();
}

void WiFiManager::knownNetworksJson(JsonArray out) const {
  for (uint8_t i = 0; i < knownCount_; ++i) out.add(known_[i].ssid);
}

void WiFiManager::scanJson(JsonArray out) {
  int n = WiFi.scanNetworks(false, true);
  for (int i = 0; i < n; ++i) {
    JsonObject net = out.add<JsonObject>();
    net["ssid"] = WiFi.SSID(i);
    net["rssi"] = WiFi.RSSI(i);
    net["secure"] = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
    bool known = false;
    for (uint8_t k = 0; k < knownCount_; ++k)
      if (known_[k].ssid == WiFi.SSID(i)) known = true;
    net["known"] = known;
  }
  WiFi.scanDelete();
}

bool WiFiManager::connectToNetwork(const String& ssid, const String& psk) {
  if (!startClient(ssid, psk, BM_STA_CONNECT_TIMEOUT_MS)) {
    // Connection failed - go back to hosting the access point.
    startAccessPoint();
    return false;
  }
  addKnownNetwork(ssid, psk);
  return true;
}
