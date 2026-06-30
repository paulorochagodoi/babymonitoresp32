#include "bm_config.h"
#include "CryDetector.h"
#include "AudioInput.h"
#include <math.h>
#include <time.h>

// --------------------------------------------------------------------------
//  Minimal in-place iterative radix-2 FFT (magnitude spectrum only).
// --------------------------------------------------------------------------
static void fftMagnitude(float* re, float* im, int n, float* mag) {
  // Bit-reversal permutation.
  for (int i = 1, j = 0; i < n; ++i) {
    int bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t;
                 t = im[i]; im[i] = im[j]; im[j] = t; }
  }
  for (int len = 2; len <= n; len <<= 1) {
    float ang = -2.0f * (float)M_PI / len;
    float wr = cosf(ang), wi = sinf(ang);
    for (int i = 0; i < n; i += len) {
      float cr = 1.0f, ci = 0.0f;
      for (int k = 0; k < len / 2; ++k) {
        int a = i + k, b = i + k + len / 2;
        float tr = re[b] * cr - im[b] * ci;
        float ti = re[b] * ci + im[b] * cr;
        re[b] = re[a] - tr; im[b] = im[a] - ti;
        re[a] += tr;        im[a] += ti;
        float ncr = cr * wr - ci * wi;
        ci = cr * wi + ci * wr; cr = ncr;
      }
    }
  }
  for (int i = 0; i < n / 2; ++i) mag[i] = sqrtf(re[i] * re[i] + im[i] * im[i]);
}

void CryDetector::configure(const DetectSettings& s) {
  cfg_ = s;
}

void CryDetector::reset() {
  windowLen_ = windowHead_ = 0;
  bgInit_ = false;
  lastNotificationS_ = 0;
}

void CryDetector::pushWindow(uint8_t v) {
  if (windowLen_ < cfg_.consecutiveRecordings && windowLen_ < kMaxWindow) {
    window_[(windowHead_ + windowLen_) % kMaxWindow] = v;
    windowLen_++;
  } else {
    window_[windowHead_] = v;
    windowHead_ = (windowHead_ + 1) % kMaxWindow;
  }
}

float CryDetector::fractionEqual(uint8_t target) const {
  if (windowLen_ == 0) return 0.0f;
  int c = 0;
  for (int i = 0; i < windowLen_; ++i)
    if (window_[(windowHead_ + i) % kMaxWindow] == target) c++;
  return (float)c / windowLen_;
}

float CryDetector::fractionEither() const {
  if (windowLen_ == 0) return 0.0f;
  int c = 0;
  for (int i = 0; i < windowLen_; ++i) {
    uint8_t v = window_[(windowHead_ + i) % kMaxWindow];
    if (v == 1 || v == 2 || v == 3) c++;
  }
  return (float)c / windowLen_;
}

bool CryDetector::notificationAllowed() const {
  uint32_t now = (uint32_t)time(nullptr);
  return (now - lastNotificationS_) > cfg_.minNotificationInterval;
}

// --------------------------------------------------------------------------
//  Lightweight spectral classifier (placeholder for a TFLite-micro model).
//  Baby cries are quasi-tonal with the fundamental and harmonics typically in
//  the 300-600 Hz range; babbling is more broadband and intermittent; ambient
//  is either very quiet or noise-like (high spectral flatness).
// --------------------------------------------------------------------------
void CryDetector::classify(const int16_t* samples, size_t n, float* p) {
  const int N = BM_DETECT_FFT_SIZE;
  static float re[BM_DETECT_FFT_SIZE], im[BM_DETECT_FFT_SIZE], mag[BM_DETECT_FFT_SIZE / 2];

  size_t take = n < (size_t)N ? n : (size_t)N;
  for (int i = 0; i < N; ++i) {
    float s = (i < (int)take) ? (float)samples[i] / 32768.0f : 0.0f;
    float w = 0.5f - 0.5f * cosf(2.0f * (float)M_PI * i / (N - 1));  // Hann
    re[i] = s * w;
    im[i] = 0.0f;
  }
  fftMagnitude(re, im, N, mag);

  float binHz = (float)BM_AUDIO_SAMPLE_RATE / N;
  auto bandEnergy = [&](float lo, float hi) {
    int a = (int)(lo / binHz), b = (int)(hi / binHz);
    if (a < 1) a = 1;
    if (b > N / 2) b = N / 2;
    float e = 0;
    for (int i = a; i < b; ++i) e += mag[i] * mag[i];
    return e;
  };

  float eLow = bandEnergy(80, 250);
  float eCry = bandEnergy(250, 700);     // cry fundamental band
  float eMid = bandEnergy(700, 2000);
  float eHigh = bandEnergy(2000, 6000);
  float total = eLow + eCry + eMid + eHigh + 1e-9f;

  // Spectral flatness (tonal vs noise) over the speech band.
  int a = (int)(250 / binHz), b = (int)(4000 / binHz);
  if (a < 1) a = 1;
  if (b > N / 2) b = N / 2;
  double logSum = 0; double linSum = 0; int cnt = 0;
  for (int i = a; i < b; ++i) { float m = mag[i] + 1e-9f; logSum += log(m); linSum += m; cnt++; }
  float flatness = cnt ? (float)(exp(logSum / cnt) / (linSum / cnt)) : 1.0f;  // 0 tonal..1 noise

  // Heuristic scores (unnormalised), then softmax-style normalisation.
  float cryFrac = eCry / total;
  float midFrac = eMid / total;

  float sCry = 3.0f * cryFrac + 2.0f * (1.0f - flatness);    // tonal + low band
  float sBab = 2.5f * midFrac + 1.0f * (eHigh / total);      // broadband mid/high
  float sAmb = 2.0f * flatness + (eLow / total);             // noise-like / low

  // Quiet recordings are almost certainly ambient regardless of shape.
  float level = AudioInput::soundLevelDb(samples, n);
  if (level < -55.0f) sAmb += 3.0f;

  float mx = fmaxf(sAmb, fmaxf(sCry, sBab));
  float eA = expf(sAmb - mx), eC = expf(sCry - mx), eB = expf(sBab - mx);
  float sum = eA + eC + eB;
  p[BM_LABEL_AMBIENT] = eA / sum;
  p[BM_LABEL_CRYING] = eC / sum;
  p[BM_LABEL_BABBLING] = eB / sum;
}

DetectionResult CryDetector::analyze(const int16_t* samples, size_t n) {
  DetectionResult r;

  float level = AudioInput::soundLevelDb(samples, n);

  // Noise-floor tracker: drop quickly toward quiet, rise slowly.
  if (!bgInit_) { bgLevel_ = level; bgInit_ = true; }
  if (level < bgLevel_) bgLevel_ = level;            // fast attack downwards
  else bgLevel_ += 0.05f * (level - bgLevel_) * 0.1f; // slow release upwards
  r.backgroundLevel = bgLevel_;

  float contrast = level - bgLevel_ + cfg_.backgroundLoudnessOffset;
  if (contrast < 0) contrast = 0;
  r.signalContrast = contrast;

  if (cfg_.model == DetectModel::SoundLevelThreshold) {
    // --- SoundLevelNotifier port ---
    pushWindow(contrast >= cfg_.minSoundContrast ? 1 : 0);
    if (notificationAllowed() && windowLen_ >= cfg_.consecutiveRecordings &&
        fractionEqual(1) >= cfg_.fractionThreshold * 0.01f) {
      lastNotificationS_ = (uint32_t)time(nullptr);
      r.notified = true;
      r.notificationLabel = "sound";
    }
    return r;
  }

  // --- InferenceNotifier port ---
  float p[3];
  classify(samples, n, p);
  r.probAmbient = p[BM_LABEL_AMBIENT];
  r.probCrying = p[BM_LABEL_CRYING];
  r.probBabbling = p[BM_LABEL_BABBLING];

  // add_prediction(): collapse probabilities into one packed label.
  uint8_t predicted;
  int best = BM_LABEL_AMBIENT;
  if (p[BM_LABEL_CRYING] > p[best]) best = BM_LABEL_CRYING;
  if (p[BM_LABEL_BABBLING] > p[best]) best = BM_LABEL_BABBLING;
  float probThr = cfg_.probabilityThreshold * 0.01f;
  if (best != BM_LABEL_AMBIENT && p[best] >= probThr) {
    predicted = (best == BM_LABEL_CRYING) ? 1 : 2;
  } else if ((1.0f - p[BM_LABEL_AMBIENT]) >= probThr) {
    predicted = 3;                                   // either crying or babbling
  } else {
    predicted = 0;                                   // ambient
  }
  pushWindow(predicted);

  if (!notificationAllowed() || windowLen_ < cfg_.consecutiveRecordings) return r;

  bool notifyAny = cfg_.notifyOnCrying && cfg_.notifyOnBabbling;
  float frac = cfg_.fractionThreshold * 0.01f;
  int detected = 0;             // bitmask: 1=crying, 2=babbling
  if (cfg_.notifyOnCrying && fractionEqual(1) >= frac) detected |= 1;
  if (cfg_.notifyOnBabbling && fractionEqual(2) >= frac) detected |= 2;

  String label;
  if (detected == 1) label = "crying";
  else if (detected == 2) label = "babbling";
  else if (detected == 3) label = "crying_and_babbling";
  else if (notifyAny && cfg_.notifyAndOr == "or" && fractionEither() > 0.0f)
    label = "crying_or_babbling";

  if (!label.isEmpty()) {
    lastNotificationS_ = (uint32_t)time(nullptr);
    r.notified = true;
    r.notificationLabel = label;
  }
  return r;
}
