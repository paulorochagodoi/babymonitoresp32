// ===========================================================================
//  WebServerManager - the HTTP/WebSocket/SSE front end. Replaces the entire
//  PHP application (site/public/*.php) with a REST API + static SPA served
//  from LittleFS. Owns the audio WebSocket and the SSE channel that the
//  ModeController pushes real-time data to.
// ===========================================================================
#pragma once

#include <Arduino.h>
#include <ESPAsyncWebServer.h>

class Settings;
class Auth;
class WiFiManager;
class ModeController;
class Events;
class Monitoring;
class Camera;

class WebServerManager {
 public:
  WebServerManager(Settings& settings, Auth& auth, WiFiManager& wifi,
                   ModeController& modes, Events& events, Monitoring& monitoring,
                   Camera& camera)
      : server_(80),
        ws_("/ws/audio"),
        sse_("/sse"),
        settings_(settings),
        auth_(auth),
        wifi_(wifi),
        modes_(modes),
        events_(events),
        monitoring_(monitoring),
        camera_(camera) {}

  void begin();
  void loop();

  AsyncWebSocket* audioWs() { return &ws_; }
  AsyncEventSource* sse() { return &sse_; }

 private:
  void registerRoutes();
  bool requireAuth(AsyncWebServerRequest* request);
  String cookieToken(AsyncWebServerRequest* request) const;
  void sendJson(AsyncWebServerRequest* request, int code, JsonDocument& doc);

  AsyncWebServer server_;
  AsyncWebSocket ws_;
  AsyncEventSource sse_;

  Settings& settings_;
  Auth& auth_;
  WiFiManager& wifi_;
  ModeController& modes_;
  Events& events_;
  Monitoring& monitoring_;
  Camera& camera_;
};
