// ===========================================================================
//  ModeController - the heart of the monitor. Reproduces the four modes of the
//  original web application:
//
//    Standby  : idle, microphone released.
//    Notify   : record + interpret audio, raise notifications on crying
//               (ports the "listen"/cry-detection systemd service).
//    Listen   : stream live PCM audio to the browser (ports "audiostream").
//    Observe  : stream MJPEG video (+ optional audio) (ports "videostream").
//
//  Real-time data is pushed to the browser over a WebSocket (binary PCM) and
//  an SSE channel (JSON detection updates / notifications).
// ===========================================================================
#pragma once

#include <Arduino.h>

class AudioInput;
class CryDetector;
class Camera;
class Events;
class Settings;
class AsyncWebSocket;
class AsyncEventSource;

enum class Mode : uint8_t { Standby = 0, Notify = 1, Listen = 2, Observe = 3 };

class ModeController {
 public:
  void begin(AudioInput* audio, CryDetector* detector, Camera* camera,
             Events* events, Settings* settings,
             AsyncWebSocket* audioWs, AsyncEventSource* sse);

  void loop();

  Mode mode() const { return mode_; }
  const char* modeName() const;
  bool setMode(Mode m);                 // returns false if mode is unavailable
  // Re-read settings into the active mode (called after a settings update).
  void reconfigure();

 private:
  void enterMode(Mode m);
  void leaveMode(Mode m);
  void runNotify();
  void runStreaming();                  // shared by Listen and Observe(audio)
  void pushMode();
  void pushDetection(float bg, float contrast, float pa, float pc, float pb);
  void pushNotification(const String& label);

  AudioInput* audio_ = nullptr;
  CryDetector* detector_ = nullptr;
  Camera* camera_ = nullptr;
  Events* events_ = nullptr;
  Settings* settings_ = nullptr;
  AsyncWebSocket* ws_ = nullptr;
  AsyncEventSource* sse_ = nullptr;

  Mode mode_ = Mode::Standby;
  uint32_t lastRecordingMs_ = 0;

  static constexpr size_t kAnalyzeSamples = 4096;
  int16_t analyzeBuf_[kAnalyzeSamples];
  int16_t streamBuf_[BM_AUDIO_FRAME_SAMPLES];
};
