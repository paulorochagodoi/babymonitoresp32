#include "bm_config.h"
#include "ModeController.h"
#include "AudioInput.h"
#include "CryDetector.h"
#include "Camera.h"
#include "Events.h"
#include "Settings.h"
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <time.h>

void ModeController::begin(AudioInput* audio, CryDetector* detector, Camera* camera,
                           Events* events, Settings* settings,
                           AsyncWebSocket* audioWs, AsyncEventSource* sse) {
  audio_ = audio;
  detector_ = detector;
  camera_ = camera;
  events_ = events;
  settings_ = settings;
  ws_ = audioWs;
  sse_ = sse;
  mode_ = Mode::Standby;
}

const char* ModeController::modeName() const {
  switch (mode_) {
    case Mode::Standby: return "standby";
    case Mode::Notify: return "notify";
    case Mode::Listen: return "listen";
    case Mode::Observe: return "observe";
  }
  return "standby";
}

bool ModeController::setMode(Mode m) {
  if (m == Mode::Observe && !BM_HAS_CAMERA) return false;
  if (m == mode_) return true;
  leaveMode(mode_);
  enterMode(m);
  mode_ = m;
  pushMode();
  return true;
}

void ModeController::reconfigure() {
  detector_->configure(settings_->detect);
  if (camera_) camera_->applySettings(settings_->video);
  // Re-enter the active mode so sample-rate / settings changes take effect.
  Mode m = mode_;
  if (m == Mode::Notify || m == Mode::Listen || m == Mode::Observe) {
    leaveMode(m);
    enterMode(m);
  }
}

void ModeController::enterMode(Mode m) {
  switch (m) {
    case Mode::Standby:
      audio_->end();
      break;
    case Mode::Notify:
      detector_->configure(settings_->detect);
      detector_->reset();
      audio_->begin(BM_AUDIO_SAMPLE_RATE);   // fixed analysis rate
      lastRecordingMs_ = 0;
      break;
    case Mode::Listen:
      audio_->begin(settings_->audio.samplingRate);
      break;
    case Mode::Observe:
      if (settings_->video.captureAudio)
        audio_->begin(settings_->audio.samplingRate);
      if (camera_) camera_->applySettings(settings_->video);
      break;
  }
}

void ModeController::leaveMode(Mode m) {
  if (m == Mode::Listen || m == Mode::Notify ||
      (m == Mode::Observe && settings_->video.captureAudio)) {
    audio_->end();
  }
}

void ModeController::loop() {
  switch (mode_) {
    case Mode::Standby: break;
    case Mode::Notify: runNotify(); break;
    case Mode::Listen: runStreaming(); break;
    case Mode::Observe:
      if (settings_->video.captureAudio) runStreaming();
      break;
  }
}

void ModeController::runNotify() {
  // Space recordings by the configured interval (seconds), min ~0.4 s.
  uint32_t intervalMs = settings_->detect.interval * 1000UL;
  if (intervalMs < 400) intervalMs = 400;
  if (millis() - lastRecordingMs_ < intervalMs) return;
  lastRecordingMs_ = millis();

  // Fill one analysis window.
  size_t got = 0;
  while (got < kAnalyzeSamples) {
    size_t n = audio_->readFrame(analyzeBuf_ + got, kAnalyzeSamples - got,
                                 settings_->detect.model == DetectModel::SoundLevelThreshold
                                     ? 100
                                     : (uint16_t)(settings_->detect.amplification * 10));
    if (n == 0) break;
    got += n;
  }
  if (got == 0) return;

  DetectionResult r = detector_->analyze(analyzeBuf_, got);
  pushDetection(r.backgroundLevel, r.signalContrast, r.probAmbient, r.probCrying,
                r.probBabbling);

  if (r.notified) {
    events_->add(r.notificationLabel);
    pushNotification(r.notificationLabel);
  }
}

void ModeController::runStreaming() {
  if (!ws_ || ws_->count() == 0) { delay(20); return; }
  if (!ws_->availableForWriteAll()) return;   // back-pressure: drop the frame

  size_t n = audio_->readFrame(streamBuf_, BM_AUDIO_FRAME_SAMPLES,
                               settings_->audio.gain);
  if (n == 0) return;

  // Apply the playback volume multiplier before sending.
  if (settings_->audio.volume != 1.0f) {
    for (size_t i = 0; i < n; ++i) {
      int32_t v = (int32_t)(streamBuf_[i] * settings_->audio.volume);
      if (v > 32767) v = 32767; else if (v < -32768) v = -32768;
      streamBuf_[i] = (int16_t)v;
    }
  }
  ws_->binaryAll((uint8_t*)streamBuf_, n * sizeof(int16_t));
}

void ModeController::pushMode() {
  if (!sse_) return;
  JsonDocument doc;
  doc["mode"] = modeName();
  doc["sample_rate"] = audio_->sampleRate();
  String out;
  serializeJson(doc, out);
  sse_->send(out.c_str(), "mode");
}

void ModeController::pushDetection(float bg, float contrast, float pa, float pc, float pb) {
  if (!sse_) return;
  JsonDocument doc;
  doc["bg"] = serialized(String(bg, 2));
  doc["contrast"] = serialized(String(contrast, 2));
  doc["ambient"] = serialized(String(pa, 3));
  doc["crying"] = serialized(String(pc, 3));
  doc["babbling"] = serialized(String(pb, 3));
  doc["model"] = Settings::modelToString(settings_->detect.model);
  String out;
  serializeJson(doc, out);
  sse_->send(out.c_str(), "detection");
}

void ModeController::pushNotification(const String& label) {
  if (!sse_) return;
  JsonDocument doc;
  doc["label"] = label;
  doc["t"] = (uint32_t)time(nullptr);
  String out;
  serializeJson(doc, out);
  sse_->send(out.c_str(), "notification");
}
