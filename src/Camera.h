// ===========================================================================
//  Camera - OV2640 capture and MJPEG streaming for the Observe mode.
//  Compiled only when BM_HAS_CAMERA (the esp32cam build). On audio-only
//  builds every method is a no-op so the rest of the firmware links cleanly.
//  Replaces control/videostream.py.
// ===========================================================================
#pragma once

#include <Arduino.h>
#include "Settings.h"

class AsyncWebServerRequest;

class Camera {
 public:
  bool begin();                       // init sensor; false if absent/failed
  void applySettings(const VideoSettings& v);
  bool available() const { return ready_; }
  // Attach a continuous multipart/x-mixed-replace MJPEG stream to the request.
  void handleStream(AsyncWebServerRequest* request);
  // Single JPEG snapshot endpoint.
  void handleSnapshot(AsyncWebServerRequest* request);

 private:
  bool ready_ = false;
};
