// ===========================================================================
//  Settings - persisted configuration for the baby monitor.
// ---------------------------------------------------------------------------
//  Ports the relevant settings tables from the original config.json
//  (device, listen_settings, audiostream_settings, videostream_settings,
//  system_settings) into a single struct that is serialised to NVS as JSON.
// ===========================================================================
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// Detection model identifiers (match listen_settings.model in the original).
enum class DetectModel { SoundLevelThreshold, SmallNetwork, LargeNetwork };

struct DeviceSettings {
  String hostname = BM_DEFAULT_HOSTNAME;
  String language = BM_DEFAULT_LANGUAGE;   // "en" | "no" | "pt-br"
  String webPassword = BM_DEFAULT_WEB_PASSWORD;
  String apSsid = BM_DEFAULT_AP_SSID;
  String apPassword = BM_DEFAULT_AP_PASSWORD;
  uint8_t apChannel = BM_DEFAULT_AP_CHANNEL;
};

// listen_settings (cry detection / notification).
struct DetectSettings {
  uint32_t interval = 0;                  // seconds between recordings (0 = back-to-back)
  float amplification = 10.0f;
  float minSoundContrast = 15.0f;         // dB above background to count as "significant"
  float backgroundLoudnessOffset = 0.0f;
  DetectModel model = DetectModel::LargeNetwork;
  uint8_t fractionThreshold = 50;         // percent of window that must agree
  uint8_t consecutiveRecordings = 6;      // sliding window length
  uint8_t probabilityThreshold = 80;      // percent NN confidence
  uint32_t minNotificationInterval = 180; // seconds between notifications
  bool autoplayOnNotify = true;
  bool notifyOnCrying = true;
  String notifyAndOr = "or";              // "and" | "or"
  bool notifyOnBabbling = false;
};

// audiostream_settings (Listen mode).
struct AudioSettings {
  uint8_t gain = 100;                     // input gain, percent
  float volume = 1.0f;                    // playback multiplier
  uint32_t samplingRate = BM_AUDIO_STREAM_RATE;
  uint32_t minFrequency = 160;            // band-pass low edge (Hz)
  uint32_t maxFrequency = 3600;           // band-pass high edge (Hz)
};

// videostream_settings (Observe mode, ESP32-CAM only).
struct VideoSettings {
  uint16_t verticalResolution = 720;      // 240 | 480 | 600 | 720 (mapped to framesizes)
  uint8_t framerate = 25;
  uint16_t rotation = 0;                  // 0 | 90 | 180 | 270 (90/270 unsupported by sensor -> mirror/flip)
  bool flipHorizontally = false;
  bool flipVertically = false;
  bool captureAudio = true;
  bool showTime = true;
  uint8_t quality = 12;                   // JPEG quality (lower = better, 10..63)
};

// system_settings.
struct SystemSettings {
  uint32_t queryInterval = 20;            // status polling interval (s)
  bool measureTemperature = true;
  bool warnOverheat = true;
};

class Settings {
 public:
  DeviceSettings device;
  DetectSettings detect;
  AudioSettings audio;
  VideoSettings video;
  SystemSettings system;

  // Load from NVS (falls back to defaults if absent or corrupt).
  void load();
  // Persist the current values to NVS.
  void save();
  // Restore factory defaults and persist.
  void resetToDefaults();

  // Serialise every settings group to a JSON object (for the API / UI).
  void toJson(JsonObject root) const;
  // Apply a partial settings update coming from the web UI. Returns the list
  // of top-level groups that actually changed so the caller can react
  // (e.g. restart the active mode). Does NOT persist - call save() after.
  bool applyJson(JsonObjectConst patch, String& changedGroups);

  static const char* modelToString(DetectModel m);
  static DetectModel modelFromString(const String& s);

 private:
  void readGroups(JsonObjectConst root);
};
