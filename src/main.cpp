// ===========================================================================
//  OpenBabyMonitor ESP32 - firmware entry point.
// ---------------------------------------------------------------------------
//  An ESP32 port of OpenBabyMonitor (originally a Raspberry Pi project by
//  Lars Frogner, GPLv3). Wires together networking, the web application,
//  audio capture, cry detection and (on the ESP32-CAM) video streaming.
// ===========================================================================
#include "bm_config.h"
#include <LittleFS.h>

#include "Settings.h"
#include "Auth.h"
#include "WiFiManager.h"
#include "AudioInput.h"
#include "CryDetector.h"
#include "Camera.h"
#include "Events.h"
#include "Monitoring.h"
#include "ModeController.h"
#include "WebServerManager.h"

// ----- Singletons ----------------------------------------------------------
static Settings settings;
static Auth auth(settings);
static WiFiManager wifi(settings);
static AudioInput audio;
static CryDetector detector;
static Camera camera;
static Events events;
static Monitoring monitoring(settings, wifi);
static ModeController modes;
static WebServerManager web(settings, auth, wifi, modes, events, monitoring, camera);

static void initStatusLed() {
  pinMode(BM_STATUS_LED_PIN, OUTPUT);
}

static void serviceStatusLed() {
  // Heartbeat whose cadence hints at the active mode.
  static uint32_t last = 0;
  static bool on = false;
  uint32_t period;
  switch (modes.mode()) {
    case Mode::Standby: period = 2000; break;   // slow breathe
    case Mode::Notify: period = 800; break;
    case Mode::Listen: period = 300; break;
    case Mode::Observe: period = 150; break;
    default: period = 1000; break;
  }
  if (millis() - last >= period) {
    last = millis();
    on = !on;
    bool level = BM_STATUS_LED_ACTIVE_LOW ? !on : on;
    digitalWrite(BM_STATUS_LED_PIN, level);
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.printf("OpenBabyMonitor ESP32 v%s (%s)\n", BM_FW_VERSION,
                BM_HAS_CAMERA ? "camera build" : "audio build");

  initStatusLed();

  if (!LittleFS.begin(true)) {
    Serial.println(F("[fs] LittleFS mount failed (did you run 'uploadfs'?)"));
  }

  settings.load();
  events.begin();
  detector.configure(settings.detect);

  if (BM_HAS_CAMERA) camera.begin();

  wifi.begin();

  modes.begin(&audio, &detector, &camera, &events, &settings, web.audioWs(), web.sse());
  web.begin();

  // Default to a low time so events have monotonically sensible timestamps
  // until the browser syncs the real wall clock.
  Serial.println(F("[boot] ready"));
}

void loop() {
  wifi.loop();
  web.loop();
  modes.loop();
  serviceStatusLed();

  // Periodic overheat guard: drop to standby to shed load if too hot.
  static uint32_t lastHeatCheck = 0;
  if (millis() - lastHeatCheck > 10000) {
    lastHeatCheck = millis();
    if (monitoring.overheating() && modes.mode() != Mode::Standby) {
      Serial.println(F("[thermal] overheating, forcing standby"));
      modes.setMode(Mode::Standby);
    }
  }
}
