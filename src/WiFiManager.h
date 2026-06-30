// ===========================================================================
//  WiFiManager - replicates the original's dual networking model:
//   * "client"       : join a known external Wi-Fi network (STA)
//   * "access_point" : host the "babymonitor" network so a phone can connect
//  Falls back to the access point automatically if no known network is
//  reachable, so the user is never locked out (mirrors ensure_connection.sh).
// ===========================================================================
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

class Settings;
class DNSServer;

struct KnownNetwork {
  String ssid;
  String psk;
};

enum class WifiRole { AccessPoint, Client };

class WiFiManager {
 public:
  explicit WiFiManager(Settings& settings) : settings_(settings) {}

  // Bring up networking: try saved networks, otherwise start the AP.
  void begin();
  // Must be called from loop(): services the captive DNS and watches the link.
  void loop();

  WifiRole role() const { return role_; }
  bool isClientConnected() const;
  String currentSsid() const;          // connected STA SSID, or AP SSID
  IPAddress currentIp() const;

  // Mode switching (used by the network settings page).
  bool activateApMode();
  bool activateClientMode();           // connect to best known network

  // Known network management (persisted to NVS).
  void loadKnownNetworks();
  void saveKnownNetworks();
  bool addKnownNetwork(const String& ssid, const String& psk);
  bool removeKnownNetwork(const String& ssid);
  void removeAllKnownNetworks();
  void knownNetworksJson(JsonArray out) const;

  // Scan and connect (network settings page actions).
  void scanJson(JsonArray out);
  bool connectToNetwork(const String& ssid, const String& psk);

 private:
  bool startAccessPoint();
  bool startClient(const String& ssid, const String& psk, uint32_t timeoutMs);

  Settings& settings_;
  WifiRole role_ = WifiRole::AccessPoint;
  KnownNetwork known_[BM_MAX_KNOWN_NETWORKS];
  uint8_t knownCount_ = 0;
  DNSServer* dns_ = nullptr;
  uint32_t lastLinkCheck_ = 0;
};
