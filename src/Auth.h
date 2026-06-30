// ===========================================================================
//  Auth - password sign-in and session tokens for the web application.
//  Replaces the original PHP session handling. A successful sign-in returns a
//  random token stored in a cookie; the token is validated on every request.
// ===========================================================================
#pragma once

#include <Arduino.h>

class Settings;

class Auth {
 public:
  explicit Auth(Settings& settings) : settings_(settings) {}

  // Validate the password; on success returns a fresh session token, else "".
  String signIn(const String& password);
  // True if the token corresponds to a live, unexpired session.
  bool isValid(const String& token);
  // Invalidate a session (sign out).
  void signOut(const String& token);
  // Slide a session's expiry forward (called on activity).
  void refresh(const String& token);

 private:
  static constexpr uint8_t kMaxSessions = 4;
  struct Session {
    String token;
    uint32_t expiresAt = 0;   // millis()-based
  };
  Session sessions_[kMaxSessions];
  Settings& settings_;

  String makeToken() const;
  int findSlot(const String& token);
};
