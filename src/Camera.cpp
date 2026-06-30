#include "bm_config.h"
#include "Camera.h"
#include <ESPAsyncWebServer.h>

#if BM_HAS_CAMERA
#include "esp_camera.h"

// ----- AI-Thinker ESP32-CAM pin map ---------------------------------------
#define PWDN_GPIO_NUM 32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM 0
#define SIOD_GPIO_NUM 26
#define SIOC_GPIO_NUM 27
#define Y9_GPIO_NUM 35
#define Y8_GPIO_NUM 34
#define Y7_GPIO_NUM 39
#define Y6_GPIO_NUM 36
#define Y5_GPIO_NUM 21
#define Y4_GPIO_NUM 19
#define Y3_GPIO_NUM 18
#define Y2_GPIO_NUM 5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM 23
#define PCLK_GPIO_NUM 22

static framesize_t resolutionToFramesize(uint16_t vertical) {
  if (vertical <= 240) return FRAMESIZE_HQVGA;   // 240x176
  if (vertical <= 480) return FRAMESIZE_VGA;      // 640x480
  if (vertical <= 600) return FRAMESIZE_SVGA;     // 800x600
  if (vertical <= 768) return FRAMESIZE_XGA;      // 1024x768
  return FRAMESIZE_SXGA;                          // 1280x1024
}

bool Camera::begin() {
  camera_config_t config = {};
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_VGA;
  config.jpeg_quality = 12;
  config.fb_count = psramFound() ? 2 : 1;
  config.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  config.grab_mode = CAMERA_GRAB_LATEST;

  if (esp_camera_init(&config) != ESP_OK) {
    Serial.println(F("[camera] init failed"));
    ready_ = false;
    return false;
  }
  ready_ = true;
  Serial.println(F("[camera] OV2640 ready"));
  return true;
}

void Camera::applySettings(const VideoSettings& v) {
  if (!ready_) return;
  sensor_t* s = esp_camera_sensor_get();
  if (!s) return;
  s->set_framesize(s, resolutionToFramesize(v.verticalResolution));
  s->set_quality(s, v.quality);
  // The sensor cannot rotate; horizontal/vertical mirroring approximates the
  // requested orientation (0/180 via vflip, mirror for flips).
  bool vflip = v.flipVertically ^ (v.rotation == 180 || v.rotation == 270);
  bool hmirror = v.flipHorizontally ^ (v.rotation == 180 || v.rotation == 90);
  s->set_vflip(s, vflip ? 1 : 0);
  s->set_hmirror(s, hmirror ? 1 : 0);
}

// ----- MJPEG chunked stream ------------------------------------------------
// State carried across the repeated chunked-response callbacks.
namespace {
constexpr char kBoundary[] = "\r\n--bmframe\r\n";
struct MjpegState {
  camera_fb_t* fb = nullptr;
  size_t sent = 0;      // bytes of the current section already emitted
  int phase = 0;        // 0 boundary, 1 header, 2 jpeg, 3 done-frame
  String header;
};
}  // namespace

void Camera::handleStream(AsyncWebServerRequest* request) {
  if (!ready_) { request->send(503, "text/plain", "camera unavailable"); return; }

  MjpegState* st = new MjpegState();
  AsyncWebServerResponse* response = request->beginChunkedResponse(
      "multipart/x-mixed-replace; boundary=bmframe",
      [st](uint8_t* buffer, size_t maxLen, size_t index) -> size_t {
        // Grab a new frame when starting a cycle.
        if (st->phase == 0 && !st->fb) {
          st->fb = esp_camera_fb_get();
          if (!st->fb) return RESPONSE_TRY_AGAIN;
          st->header = String("Content-Type: image/jpeg\r\nContent-Length: ") +
                       st->fb->len + "\r\n\r\n";
          st->sent = 0;
        }
        size_t out = 0;
        if (st->phase == 0) {                       // boundary line
          size_t total = sizeof(kBoundary) - 1;
          size_t chunk = min(maxLen, total - st->sent);
          memcpy(buffer, kBoundary + st->sent, chunk);
          st->sent += chunk; out = chunk;
          if (st->sent >= total) { st->phase = 1; st->sent = 0; }
        } else if (st->phase == 1) {                // part header
          size_t total = st->header.length();
          size_t chunk = min(maxLen, total - st->sent);
          memcpy(buffer, st->header.c_str() + st->sent, chunk);
          st->sent += chunk; out = chunk;
          if (st->sent >= total) { st->phase = 2; st->sent = 0; }
        } else if (st->phase == 2) {                // jpeg payload
          size_t total = st->fb->len;
          size_t chunk = min(maxLen, total - st->sent);
          memcpy(buffer, st->fb->buf + st->sent, chunk);
          st->sent += chunk; out = chunk;
          if (st->sent >= total) {                  // frame complete
            esp_camera_fb_return(st->fb);
            st->fb = nullptr;
            st->phase = 0; st->sent = 0;
          }
        }
        return out;
      });
  // Free the per-stream state when the client disconnects.
  request->onDisconnect([st]() {
    if (st->fb) esp_camera_fb_return(st->fb);
    delete st;
  });
  response->addHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  response->addHeader("Pragma", "no-cache");
  request->send(response);
}

void Camera::handleSnapshot(AsyncWebServerRequest* request) {
  if (!ready_) { request->send(503, "text/plain", "camera unavailable"); return; }
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) { request->send(500, "text/plain", "capture failed"); return; }
  AsyncWebServerResponse* response =
      request->beginResponse(200, "image/jpeg", fb->buf, fb->len);
  response->addHeader("Cache-Control", "no-store");
  // Return the frame buffer only once the async send has completed, so the
  // referenced JPEG bytes stay valid for the whole transfer.
  request->onDisconnect([fb]() { esp_camera_fb_return(fb); });
  request->send(response);
}

#else  // ----- No camera: stub implementation -----------------------------

bool Camera::begin() { ready_ = false; return false; }
void Camera::applySettings(const VideoSettings&) {}
void Camera::handleStream(AsyncWebServerRequest* request) {
  request->send(501, "text/plain", "video not supported on this build");
}
void Camera::handleSnapshot(AsyncWebServerRequest* request) {
  request->send(501, "text/plain", "video not supported on this build");
}

#endif  // BM_HAS_CAMERA
