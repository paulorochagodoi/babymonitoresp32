// ===========================================================================
//  AudioInput - I2S MEMS microphone capture (INMP441 / ICS-43434 / SPH0645).
//  Provides raw PCM frames for streaming and a loudness measure + a compact
//  spectral feature vector for the cry detector. Replaces control/mic.py.
// ===========================================================================
#pragma once

#include <Arduino.h>

class AudioInput {
 public:
  bool begin(uint32_t sampleRate = BM_AUDIO_SAMPLE_RATE);
  void end();
  void setSampleRate(uint32_t sampleRate);
  uint32_t sampleRate() const { return sampleRate_; }

  // Read up to `maxSamples` mono 16-bit samples. Returns the count read.
  // `gainPercent` (0..100+) scales the signal, mirroring the mic volume control.
  size_t readFrame(int16_t* out, size_t maxSamples, uint16_t gainPercent = 100);

  // RMS loudness of a frame expressed in dB (0 dB = full scale). Negative.
  static float soundLevelDb(const int16_t* samples, size_t n);

 private:
  bool installed_ = false;
  uint32_t sampleRate_ = BM_AUDIO_SAMPLE_RATE;
  int32_t raw_[BM_AUDIO_FRAME_SAMPLES];
};
