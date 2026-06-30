#include "bm_config.h"
#include "Settings.h"
#include <Preferences.h>

static const char* kNvsKey = "config";

const char* Settings::modelToString(DetectModel m) {
  switch (m) {
    case DetectModel::SoundLevelThreshold: return "sound_level_threshold";
    case DetectModel::SmallNetwork: return "small_network";
    case DetectModel::LargeNetwork: return "large_network";
  }
  return "large_network";
}

DetectModel Settings::modelFromString(const String& s) {
  if (s == "sound_level_threshold") return DetectModel::SoundLevelThreshold;
  if (s == "small_network") return DetectModel::SmallNetwork;
  return DetectModel::LargeNetwork;
}

void Settings::toJson(JsonObject root) const {
  JsonObject d = root["device"].to<JsonObject>();
  d["hostname"] = device.hostname;
  d["language"] = device.language;
  d["ap_ssid"] = device.apSsid;
  d["ap_channel"] = device.apChannel;
  // Passwords are deliberately never serialised back to the client.

  JsonObject de = root["detect"].to<JsonObject>();
  de["interval"] = detect.interval;
  de["amplification"] = detect.amplification;
  de["min_sound_contrast"] = detect.minSoundContrast;
  de["background_loudness_level_offset"] = detect.backgroundLoudnessOffset;
  de["model"] = modelToString(detect.model);
  de["fraction_threshold"] = detect.fractionThreshold;
  de["consecutive_recordings"] = detect.consecutiveRecordings;
  de["probability_threshold"] = detect.probabilityThreshold;
  de["min_notification_interval"] = detect.minNotificationInterval;
  de["autoplay_on_notify"] = detect.autoplayOnNotify;
  de["notify_on_crying"] = detect.notifyOnCrying;
  de["notify_and_or"] = detect.notifyAndOr;
  de["notify_on_babbling"] = detect.notifyOnBabbling;

  JsonObject a = root["audio"].to<JsonObject>();
  a["gain"] = audio.gain;
  a["volume"] = audio.volume;
  a["sampling_rate"] = audio.samplingRate;
  a["min_frequency"] = audio.minFrequency;
  a["max_frequency"] = audio.maxFrequency;

  JsonObject v = root["video"].to<JsonObject>();
  v["vertical_resolution"] = video.verticalResolution;
  v["framerate"] = video.framerate;
  v["rotation"] = video.rotation;
  v["flip_horizontally"] = video.flipHorizontally;
  v["flip_vertically"] = video.flipVertically;
  v["capture_audio"] = video.captureAudio;
  v["show_time"] = video.showTime;
  v["quality"] = video.quality;

  JsonObject s = root["system"].to<JsonObject>();
  s["query_interval"] = system.queryInterval;
  s["measure_temperature"] = system.measureTemperature;
  s["warn_overheat"] = system.warnOverheat;

  root["has_camera"] = (bool)BM_HAS_CAMERA;
  root["fw_version"] = BM_FW_VERSION;
}

void Settings::readGroups(JsonObjectConst root) {
  if (JsonObjectConst d = root["device"]) {
    if (d["hostname"].is<const char*>()) device.hostname = d["hostname"].as<String>();
    if (d["language"].is<const char*>()) device.language = d["language"].as<String>();
    // Empty password fields mean "keep the current one" - never clobber.
    if (d["web_password"].is<const char*>() && strlen(d["web_password"]) > 0)
      device.webPassword = d["web_password"].as<String>();
    if (d["ap_ssid"].is<const char*>()) device.apSsid = d["ap_ssid"].as<String>();
    if (d["ap_password"].is<const char*>() && strlen(d["ap_password"]) > 0)
      device.apPassword = d["ap_password"].as<String>();
    if (d["ap_channel"].is<int>()) device.apChannel = d["ap_channel"].as<uint8_t>();
  }
  if (JsonObjectConst de = root["detect"]) {
    if (de["interval"].is<int>()) detect.interval = de["interval"].as<uint32_t>();
    if (de["amplification"].is<float>()) detect.amplification = de["amplification"].as<float>();
    if (de["min_sound_contrast"].is<float>()) detect.minSoundContrast = de["min_sound_contrast"].as<float>();
    if (de["background_loudness_level_offset"].is<float>())
      detect.backgroundLoudnessOffset = de["background_loudness_level_offset"].as<float>();
    if (de["model"].is<const char*>()) detect.model = modelFromString(de["model"].as<String>());
    if (de["fraction_threshold"].is<int>()) detect.fractionThreshold = de["fraction_threshold"].as<uint8_t>();
    if (de["consecutive_recordings"].is<int>()) detect.consecutiveRecordings = de["consecutive_recordings"].as<uint8_t>();
    if (de["probability_threshold"].is<int>()) detect.probabilityThreshold = de["probability_threshold"].as<uint8_t>();
    if (de["min_notification_interval"].is<int>()) detect.minNotificationInterval = de["min_notification_interval"].as<uint32_t>();
    if (de["autoplay_on_notify"].is<bool>()) detect.autoplayOnNotify = de["autoplay_on_notify"].as<bool>();
    if (de["notify_on_crying"].is<bool>()) detect.notifyOnCrying = de["notify_on_crying"].as<bool>();
    if (de["notify_and_or"].is<const char*>()) detect.notifyAndOr = de["notify_and_or"].as<String>();
    if (de["notify_on_babbling"].is<bool>()) detect.notifyOnBabbling = de["notify_on_babbling"].as<bool>();
  }
  if (JsonObjectConst a = root["audio"]) {
    if (a["gain"].is<int>()) audio.gain = a["gain"].as<uint8_t>();
    if (a["volume"].is<float>()) audio.volume = a["volume"].as<float>();
    if (a["sampling_rate"].is<int>()) audio.samplingRate = a["sampling_rate"].as<uint32_t>();
    if (a["min_frequency"].is<int>()) audio.minFrequency = a["min_frequency"].as<uint32_t>();
    if (a["max_frequency"].is<int>()) audio.maxFrequency = a["max_frequency"].as<uint32_t>();
  }
  if (JsonObjectConst v = root["video"]) {
    if (v["vertical_resolution"].is<int>()) video.verticalResolution = v["vertical_resolution"].as<uint16_t>();
    if (v["framerate"].is<int>()) video.framerate = v["framerate"].as<uint8_t>();
    if (v["rotation"].is<int>()) video.rotation = v["rotation"].as<uint16_t>();
    if (v["flip_horizontally"].is<bool>()) video.flipHorizontally = v["flip_horizontally"].as<bool>();
    if (v["flip_vertically"].is<bool>()) video.flipVertically = v["flip_vertically"].as<bool>();
    if (v["capture_audio"].is<bool>()) video.captureAudio = v["capture_audio"].as<bool>();
    if (v["show_time"].is<bool>()) video.showTime = v["show_time"].as<bool>();
    if (v["quality"].is<int>()) video.quality = v["quality"].as<uint8_t>();
  }
  if (JsonObjectConst s = root["system"]) {
    if (s["query_interval"].is<int>()) system.queryInterval = s["query_interval"].as<uint32_t>();
    if (s["measure_temperature"].is<bool>()) system.measureTemperature = s["measure_temperature"].as<bool>();
    if (s["warn_overheat"].is<bool>()) system.warnOverheat = s["warn_overheat"].as<bool>();
  }
}

void Settings::load() {
  Preferences prefs;
  if (!prefs.begin(BM_NVS_NAMESPACE, true)) {
    Serial.println(F("[settings] NVS namespace missing, using defaults"));
    return;
  }
  String blob = prefs.getString(kNvsKey, "");
  prefs.end();
  if (blob.isEmpty()) {
    Serial.println(F("[settings] no stored config, using defaults"));
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, blob)) {
    Serial.println(F("[settings] stored config corrupt, using defaults"));
    return;
  }
  // Stored blob includes the secret passwords; merge everything.
  readGroups(doc.as<JsonObjectConst>());
  Serial.println(F("[settings] loaded from NVS"));
}

void Settings::save() {
  JsonDocument doc;
  JsonObject root = doc.to<JsonObject>();
  toJson(root);
  // toJson() omits secrets; add them back so they survive a reboot.
  root["device"]["web_password"] = device.webPassword;
  root["device"]["ap_password"] = device.apPassword;

  String blob;
  serializeJson(doc, blob);

  Preferences prefs;
  if (!prefs.begin(BM_NVS_NAMESPACE, false)) {
    Serial.println(F("[settings] could not open NVS for writing"));
    return;
  }
  prefs.putString(kNvsKey, blob);
  prefs.end();
}

void Settings::resetToDefaults() {
  device = DeviceSettings();
  detect = DetectSettings();
  audio = AudioSettings();
  video = VideoSettings();
  system = SystemSettings();
  save();
}

bool Settings::applyJson(JsonObjectConst patch, String& changedGroups) {
  changedGroups = "";
  const char* groups[] = {"device", "detect", "audio", "video", "system"};
  for (const char* g : groups) {
    if (patch[g].is<JsonObjectConst>()) {
      if (!changedGroups.isEmpty()) changedGroups += ",";
      changedGroups += g;
    }
  }
  if (changedGroups.isEmpty()) return false;
  readGroups(patch);
  return true;
}
