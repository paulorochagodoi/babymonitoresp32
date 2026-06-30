// ===========================================================================
//  CryDetector - on-device sound interpretation and notification logic.
// ---------------------------------------------------------------------------
//  Ports the decision logic of control/listen.py (SoundLevelNotifier and
//  InferenceNotifier) to the ESP32:
//
//   * "sound_level_threshold" model: a pure loudness-contrast detector.
//   * "small_network"/"large_network": a lightweight built-in spectral
//     classifier estimating P(ambient), P(crying), P(babbling). It is far
//     simpler than the original ONNX CNNs but follows the identical sliding
//     window / fraction / probability notification rules. The classify()
//     method is the single hook where a TensorFlow Lite Micro model can be
//     dropped in to recover full neural-network accuracy.
// ===========================================================================
#pragma once

#include <Arduino.h>
#include "Settings.h"

struct DetectionResult {
  float backgroundLevel = -120.0f;  // noise floor (dB)
  float signalContrast = 0.0f;      // foreground above background (dB)
  float probAmbient = 1.0f;
  float probCrying = 0.0f;
  float probBabbling = 0.0f;
  bool notified = false;
  String notificationLabel;         // "", "sound", "crying", "babbling",
                                    // "crying_and_babbling", "crying_or_babbling"
};

class CryDetector {
 public:
  void configure(const DetectSettings& s);
  void reset();

  // Analyse one recording window of mono 16-bit audio and update the sliding
  // window. Returns the interpretation plus any notification that fired.
  DetectionResult analyze(const int16_t* samples, size_t n);

 private:
  DetectSettings cfg_;

  // Noise-floor tracker for background loudness.
  float bgLevel_ = -60.0f;
  bool bgInit_ = false;

  // Sliding window of recent predictions.
  static constexpr uint8_t kMaxWindow = 20;
  // For the threshold model: 1 if the recording was "loud", else 0.
  // For the NN model: a packed label (0 ambient,1 crying,2 babbling,3 either).
  uint8_t window_[kMaxWindow];
  uint8_t windowLen_ = 0;
  uint8_t windowHead_ = 0;
  uint32_t lastNotificationS_ = 0;  // wall-clock seconds of last notification

  void pushWindow(uint8_t v);
  float fractionEqual(uint8_t target) const;
  float fractionEither() const;     // fraction that are crying OR babbling
  bool notificationAllowed() const;

  // Lightweight spectral classifier. Writes p[0..2] = ambient/crying/babbling.
  void classify(const int16_t* samples, size_t n, float* p);
};
