// ===========================================================================
//  OpenBabyMonitor ESP32 - compile-time configuration
// ---------------------------------------------------------------------------
//  Hardware pin mapping and global constants. Adjust the pin definitions to
//  match your wiring. Two hardware profiles are selected automatically from
//  the PlatformIO build flags (BM_BOARD_ESP32DEV / BM_BOARD_ESP32CAM).
// ===========================================================================
#pragma once

#include <Arduino.h>

// ----- Firmware identity ---------------------------------------------------
#ifndef BM_FW_VERSION
#define BM_FW_VERSION "1.0.0"
#endif

#ifndef BM_HAS_CAMERA
#define BM_HAS_CAMERA 0
#endif

// Default credentials. These mirror the original project ("babymonitor") and
// SHOULD be changed by the user from the web UI after the first sign-in.
#define BM_DEFAULT_HOSTNAME "babymonitor"
#define BM_DEFAULT_AP_SSID "babymonitor"
#define BM_DEFAULT_AP_PASSWORD "babymonitor"
#define BM_DEFAULT_WEB_PASSWORD "babymonitor"
#define BM_DEFAULT_AP_CHANNEL 7
#define BM_DEFAULT_LANGUAGE "en"

// AP IP configuration (used when the device hosts its own network).
#define BM_AP_IP 192, 168, 4, 1
#define BM_AP_GW 192, 168, 4, 1
#define BM_AP_MASK 255, 255, 255, 0

// Session lifetime (seconds) before a signed-in browser must re-authenticate.
#define BM_SESSION_TTL_S (12 * 60 * 60)

// How long (ms) to try connecting to a known STA network before falling back
// to access-point mode. Mirrors network_switch_timeout in the original config.
#define BM_STA_CONNECT_TIMEOUT_MS 20000

// ===========================================================================
//  I2S MEMS microphone (INMP441 / SPH0645 / ICS-43434)
// ---------------------------------------------------------------------------
//  The microphone is read over the I2S peripheral. Defaults below avoid the
//  pins used by the camera so the same wiring works on the ESP32-CAM build.
// ===========================================================================
#if defined(BM_BOARD_ESP32CAM)
// On the AI-Thinker ESP32-CAM most GPIOs are taken by the camera/SD slot.
// These three are broken out on the header and are safe for I2S input.
#define BM_I2S_SD_PIN 13   // microphone data out  -> ESP32 DIN
#define BM_I2S_SCK_PIN 14  // bit clock
#define BM_I2S_WS_PIN 15   // word select (L/R clock)
#else
#define BM_I2S_SD_PIN 33
#define BM_I2S_SCK_PIN 26
#define BM_I2S_WS_PIN 25
#endif

#define BM_I2S_PORT I2S_NUM_0
#define BM_AUDIO_SAMPLE_RATE 16000     // capture rate (Hz)
#define BM_AUDIO_FRAME_SAMPLES 1024    // samples read per DMA pull
#define BM_AUDIO_STREAM_RATE 8000      // default rate streamed to the browser

// ===========================================================================
//  Cry-detection feature pipeline
// ---------------------------------------------------------------------------
//  Mirrors the analysis window of the original project: short overlapping
//  recordings reduced to a mel-style spectrogram feature of fixed shape.
// ===========================================================================
#define BM_DETECT_MEL_BANDS 64
#define BM_DETECT_FRAMES 128
#define BM_DETECT_FFT_SIZE 512

// Detection labels (kept identical to the original inference.labels mapping).
enum BmLabel { BM_LABEL_AMBIENT = 0, BM_LABEL_CRYING = 1, BM_LABEL_BABBLING = 2 };

// ===========================================================================
//  Status LED (heartbeat / mode indicator)
// ===========================================================================
#if defined(BM_BOARD_ESP32CAM)
#define BM_STATUS_LED_PIN 33   // red on-board LED (active LOW) on AI-Thinker
#define BM_STATUS_LED_ACTIVE_LOW 1
#else
#define BM_STATUS_LED_PIN 2
#define BM_STATUS_LED_ACTIVE_LOW 0
#endif

// ----- Persistence locations ----------------------------------------------
#define BM_NVS_NAMESPACE "babymonitor"
#define BM_EVENTS_FILE "/events.json"
#define BM_MAX_EVENTS 200          // ring buffer cap, matches site default limit
#define BM_MAX_KNOWN_NETWORKS 8
