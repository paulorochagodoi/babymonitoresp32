#include "bm_config.h"
#include "AudioInput.h"
#include <driver/i2s.h>
#include <math.h>

bool AudioInput::begin(uint32_t sampleRate) {
  sampleRate_ = sampleRate;

  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  cfg.sample_rate = sampleRate_;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;   // INMP441 frames are 32-bit
  cfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = BM_AUDIO_FRAME_SAMPLES;
  cfg.use_apll = false;
  cfg.tx_desc_auto_clear = false;
  cfg.fixed_mclk = 0;

  i2s_pin_config_t pins = {};
  pins.bck_io_num = BM_I2S_SCK_PIN;
  pins.ws_io_num = BM_I2S_WS_PIN;
  pins.data_out_num = I2S_PIN_NO_CHANGE;
  pins.data_in_num = BM_I2S_SD_PIN;

  if (i2s_driver_install(BM_I2S_PORT, &cfg, 0, nullptr) != ESP_OK) {
    Serial.println(F("[audio] i2s_driver_install failed"));
    return false;
  }
  if (i2s_set_pin(BM_I2S_PORT, &pins) != ESP_OK) {
    Serial.println(F("[audio] i2s_set_pin failed"));
    i2s_driver_uninstall(BM_I2S_PORT);
    return false;
  }
  installed_ = true;
  Serial.printf("[audio] I2S mic up at %u Hz\n", sampleRate_);
  return true;
}

void AudioInput::end() {
  if (installed_) {
    i2s_driver_uninstall(BM_I2S_PORT);
    installed_ = false;
  }
}

void AudioInput::setSampleRate(uint32_t sampleRate) {
  if (sampleRate == sampleRate_) return;
  sampleRate_ = sampleRate;
  if (installed_) i2s_set_sample_rates(BM_I2S_PORT, sampleRate_);
}

size_t AudioInput::readFrame(int16_t* out, size_t maxSamples, uint16_t gainPercent) {
  if (!installed_) return 0;
  size_t want = maxSamples;
  if (want > BM_AUDIO_FRAME_SAMPLES) want = BM_AUDIO_FRAME_SAMPLES;

  size_t bytesRead = 0;
  if (i2s_read(BM_I2S_PORT, raw_, want * sizeof(int32_t), &bytesRead, portMAX_DELAY) != ESP_OK)
    return 0;

  size_t n = bytesRead / sizeof(int32_t);
  // INMP441 puts the 24-bit sample in the upper bits; shift down to 16-bit and
  // apply the configurable input gain.
  for (size_t i = 0; i < n; ++i) {
    int32_t s = raw_[i] >> 14;                 // 32-bit -> ~18-bit, headroom for gain
    int32_t scaled = (s * (int32_t)gainPercent) / 100;
    if (scaled > 32767) scaled = 32767;
    if (scaled < -32768) scaled = -32768;
    out[i] = (int16_t)scaled;
  }
  return n;
}

float AudioInput::soundLevelDb(const int16_t* samples, size_t n) {
  if (n == 0) return -120.0f;
  double sumSq = 0.0;
  for (size_t i = 0; i < n; ++i) {
    double v = (double)samples[i] / 32768.0;
    sumSq += v * v;
  }
  double rms = sqrt(sumSq / n);
  if (rms < 1e-7) rms = 1e-7;
  return (float)(20.0 * log10(rms));     // dBFS, always <= 0
}
