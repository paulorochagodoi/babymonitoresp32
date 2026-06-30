#include "bm_config.h"
#include "Auth.h"
#include "Settings.h"
#include <esp_random.h>

String Auth::makeToken() const {
  static const char hex[] = "0123456789abcdef";
  char buf[33];
  for (int i = 0; i < 32; ++i) buf[i] = hex[esp_random() & 0x0F];
  buf[32] = '\0';
  return String(buf);
}

int Auth::findSlot(const String& token) {
  if (token.isEmpty()) return -1;
  uint32_t now = millis();
  for (int i = 0; i < kMaxSessions; ++i) {
    if (sessions_[i].token == token) {
      if ((int32_t)(now - sessions_[i].expiresAt) > 0) {  // expired
        sessions_[i].token = "";
        return -1;
      }
      return i;
    }
  }
  return -1;
}

String Auth::signIn(const String& password) {
  if (password != settings_.device.webPassword) return "";

  // Find a free slot, or evict the one expiring soonest.
  int slot = -1;
  uint32_t soonest = UINT32_MAX;
  for (int i = 0; i < kMaxSessions; ++i) {
    if (sessions_[i].token.isEmpty()) { slot = i; break; }
    if (sessions_[i].expiresAt < soonest) { soonest = sessions_[i].expiresAt; slot = i; }
  }
  sessions_[slot].token = makeToken();
  sessions_[slot].expiresAt = millis() + (uint32_t)BM_SESSION_TTL_S * 1000UL;
  return sessions_[slot].token;
}

bool Auth::isValid(const String& token) {
  return findSlot(token) >= 0;
}

void Auth::signOut(const String& token) {
  int slot = findSlot(token);
  if (slot >= 0) sessions_[slot].token = "";
}

void Auth::refresh(const String& token) {
  int slot = findSlot(token);
  if (slot >= 0) sessions_[slot].expiresAt = millis() + (uint32_t)BM_SESSION_TTL_S * 1000UL;
}
