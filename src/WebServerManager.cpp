#include "bm_config.h"
#include "WebServerManager.h"
#include "Settings.h"
#include "Auth.h"
#include "WiFiManager.h"
#include "ModeController.h"
#include "Events.h"
#include "Monitoring.h"
#include "Camera.h"
#include <LittleFS.h>
#include <AsyncJson.h>
#include <ArduinoJson.h>
#include <time.h>

// --------------------------------------------------------------------------
//  Helpers
// --------------------------------------------------------------------------
String WebServerManager::cookieToken(AsyncWebServerRequest* request) const {
  if (!request->hasHeader("Cookie")) return "";
  String cookie = request->header("Cookie");
  int idx = cookie.indexOf("bm_session=");
  if (idx < 0) return "";
  idx += strlen("bm_session=");
  int end = cookie.indexOf(';', idx);
  return (end < 0) ? cookie.substring(idx) : cookie.substring(idx, end);
}

bool WebServerManager::requireAuth(AsyncWebServerRequest* request) {
  String token = cookieToken(request);
  if (auth_.isValid(token)) {
    auth_.refresh(token);
    return true;
  }
  request->send(401, "application/json", "{\"error\":\"unauthorized\"}");
  return false;
}

void WebServerManager::sendJson(AsyncWebServerRequest* request, int code, JsonDocument& doc) {
  String out;
  serializeJson(doc, out);
  request->send(code, "application/json", out);
}

// --------------------------------------------------------------------------
//  Route registration
// --------------------------------------------------------------------------
void WebServerManager::begin() {
  // WebSocket: clients are passive listeners for binary PCM; we ignore input.
  ws_.onEvent([](AsyncWebSocket*, AsyncWebSocketClient*, AwsEventType, void*, uint8_t*, size_t) {});
  server_.addHandler(&ws_);
  server_.addHandler(&sse_);

  registerRoutes();
  server_.begin();
  Serial.println(F("[web] server started on :80"));
}

void WebServerManager::loop() {
  ws_.cleanupClients();
}

void WebServerManager::registerRoutes() {
  // ----- Authentication ----------------------------------------------------
  server_.on("/api/session", HTTP_GET, [this](AsyncWebServerRequest* req) {
    JsonDocument doc;
    doc["signed_in"] = auth_.isValid(cookieToken(req));
    doc["language"] = settings_.device.language;
    doc["has_camera"] = (bool)BM_HAS_CAMERA;
    sendJson(req, 200, doc);
  });

  auto* signIn = new AsyncCallbackJsonWebHandler(
      "/api/signin", [this](AsyncWebServerRequest* req, JsonVariant& json) {
        String password = json["password"] | "";
        String token = auth_.signIn(password);
        if (token.isEmpty()) {
          req->send(403, "application/json", "{\"error\":\"wrong_password\"}");
          return;
        }
        AsyncWebServerResponse* res = req->beginResponse(200, "application/json", "{\"ok\":true}");
        res->addHeader("Set-Cookie", "bm_session=" + token +
                                         "; Path=/; Max-Age=" + String(BM_SESSION_TTL_S) +
                                         "; SameSite=Lax");
        req->send(res);
      });
  signIn->setMethod(HTTP_POST);
  server_.addHandler(signIn);

  server_.on("/api/signout", HTTP_POST, [this](AsyncWebServerRequest* req) {
    auth_.signOut(cookieToken(req));
    AsyncWebServerResponse* res = req->beginResponse(200, "application/json", "{\"ok\":true}");
    res->addHeader("Set-Cookie", "bm_session=; Path=/; Max-Age=0");
    req->send(res);
  });

  // ----- Settings ----------------------------------------------------------
  server_.on("/api/config", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    JsonDocument doc;
    settings_.toJson(doc.to<JsonObject>());
    sendJson(req, 200, doc);
  });

  auto* setConfig = new AsyncCallbackJsonWebHandler(
      "/api/config", [this](AsyncWebServerRequest* req, JsonVariant& json) {
        if (!requireAuth(req)) return;
        // Passwords get dedicated handling so they are never echoed back.
        JsonObjectConst patch = json.as<JsonObjectConst>();
        bool credsChanged = false;
        if (patch["device"].is<JsonObjectConst>()) {
          JsonObjectConst d = patch["device"];
          if (d["web_password"].is<const char*>() && strlen(d["web_password"]) > 0)
            settings_.device.webPassword = d["web_password"].as<String>();
          if (d["ap_password"].is<const char*>() && strlen(d["ap_password"]) > 0) {
            settings_.device.apPassword = d["ap_password"].as<String>();
            credsChanged = true;
          }
        }
        String changed;
        bool any = settings_.applyJson(patch, changed);
        settings_.save();
        if (any) modes_.reconfigure();
        JsonDocument doc;
        doc["ok"] = true;
        doc["changed"] = changed;
        doc["restart_network"] = credsChanged;
        sendJson(req, 200, doc);
      });
  setConfig->setMethod(HTTP_POST);
  server_.addHandler(setConfig);

  server_.on("/api/config/reset", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    settings_.resetToDefaults();
    modes_.reconfigure();
    req->send(200, "application/json", "{\"ok\":true}");
  });

  // ----- Status & monitoring ----------------------------------------------
  server_.on("/api/status", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["mode"] = modes_.modeName();
    root["event_count"] = events_.count();
    monitoring_.statusJson(root);
    sendJson(req, 200, doc);
  });

  // ----- Mode switching ----------------------------------------------------
  auto* setMode = new AsyncCallbackJsonWebHandler(
      "/api/mode", [this](AsyncWebServerRequest* req, JsonVariant& json) {
        if (!requireAuth(req)) return;
        String m = json["mode"] | "";
        Mode target = Mode::Standby;
        if (m == "notify") target = Mode::Notify;
        else if (m == "listen") target = Mode::Listen;
        else if (m == "observe") target = Mode::Observe;
        else if (m == "standby") target = Mode::Standby;
        else { req->send(400, "application/json", "{\"error\":\"bad_mode\"}"); return; }
        bool ok = modes_.setMode(target);
        JsonDocument doc;
        doc["ok"] = ok;
        doc["mode"] = modes_.modeName();
        sendJson(req, ok ? 200 : 409, doc);
      });
  setMode->setMethod(HTTP_POST);
  server_.addHandler(setMode);

  // ----- Event history -----------------------------------------------------
  server_.on("/api/events", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    String filter = req->hasParam("filter") ? req->getParam("filter")->value() : "all";
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["now"] = (uint32_t)time(nullptr);
    events_.toJson(root["events"].to<JsonArray>(), filter);
    sendJson(req, 200, doc);
  });

  server_.on("/api/events/clear", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    events_.clear();
    req->send(200, "application/json", "{\"ok\":true}");
  });

  // ----- Networking --------------------------------------------------------
  server_.on("/api/network", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["role"] = (wifi_.role() == WifiRole::Client) ? "client" : "access_point";
    root["ssid"] = wifi_.currentSsid();
    root["ip"] = wifi_.currentIp().toString();
    wifi_.knownNetworksJson(root["known"].to<JsonArray>());
    sendJson(req, 200, doc);
  });

  server_.on("/api/network/scan", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    JsonDocument doc;
    wifi_.scanJson(doc.to<JsonArray>());
    sendJson(req, 200, doc);
  });

  auto* netConnect = new AsyncCallbackJsonWebHandler(
      "/api/network/connect", [this](AsyncWebServerRequest* req, JsonVariant& json) {
        if (!requireAuth(req)) return;
        String ssid = json["ssid"] | "";
        String psk = json["psk"] | "";
        // The reply must go out before we tear down the current link.
        req->send(200, "application/json", "{\"ok\":true,\"note\":\"connecting\"}");
        wifi_.connectToNetwork(ssid, psk);
      });
  netConnect->setMethod(HTTP_POST);
  server_.addHandler(netConnect);

  auto* netForget = new AsyncCallbackJsonWebHandler(
      "/api/network/forget", [this](AsyncWebServerRequest* req, JsonVariant& json) {
        if (!requireAuth(req)) return;
        String ssid = json["ssid"] | "";
        bool ok;
        if (ssid == "*") { wifi_.removeAllKnownNetworks(); ok = true; }
        else ok = wifi_.removeKnownNetwork(ssid);
        req->send(200, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}");
      });
  netForget->setMethod(HTTP_POST);
  server_.addHandler(netForget);

  server_.on("/api/network/ap", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    req->send(200, "application/json", "{\"ok\":true,\"note\":\"switching\"}");
    wifi_.activateApMode();
  });

  // ----- Time sync (browser provides epoch; ports sync_time.php) -----------
  auto* setTime = new AsyncCallbackJsonWebHandler(
      "/api/time", [this](AsyncWebServerRequest* req, JsonVariant& json) {
        if (!requireAuth(req)) return;
        uint32_t epoch = json["epoch"] | 0;
        if (epoch > 1600000000UL) {
          struct timeval tv = {.tv_sec = (time_t)epoch, .tv_usec = 0};
          settimeofday(&tv, nullptr);
        }
        req->send(200, "application/json", "{\"ok\":true}");
      });
  setTime->setMethod(HTTP_POST);
  server_.addHandler(setTime);

  // ----- Power -------------------------------------------------------------
  server_.on("/api/reboot", HTTP_POST, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    req->send(200, "application/json", "{\"ok\":true}");
    delay(200);
    ESP.restart();
  });

  // ----- Video (Observe mode) ---------------------------------------------
  server_.on("/stream", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    camera_.handleStream(req);
  });
  server_.on("/snapshot", HTTP_GET, [this](AsyncWebServerRequest* req) {
    if (!requireAuth(req)) return;
    camera_.handleSnapshot(req);
  });

  // ----- Static SPA + language files (public, no auth) --------------------
  server_.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

  // Captive-portal: send unknown hosts/paths to the app so "http://babymonitor"
  // and the phone's portal probe both land on the sign-in page.
  server_.onNotFound([](AsyncWebServerRequest* req) {
    if (req->method() == HTTP_OPTIONS) { req->send(204); return; }
    req->redirect("/");
  });
}
