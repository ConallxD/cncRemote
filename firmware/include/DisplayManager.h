#pragma once

#include <Arduino.h>
#include <U8g2lib.h>
#include <Wire.h>

#include "StateMachine.h"

// ─── T-Dongle S3 OLED pinout ───
constexpr int OLED_SDA = 4;
constexpr int OLED_SCL = 5;
constexpr int OLED_RST = 3;
constexpr int OLED_ADDR = 0x3C;

// Display dimensions (T-Dongle S3 uses 128×32 or 128×64 — detect at runtime)
constexpr int DISP_W = 128;
constexpr int DISP_H_MAX = 64;

// ─── Display Pages ───
enum class DisplayPage : uint8_t {
  BOOT,
  DIAGNOSTIC,
  STATUS,
  JOGGING,
};

class DisplayManager {
public:
  void init();
  void showBoot(const String& version);
  void showDiagnostic(const String& ip, const String& pin, const String& profile, bool wifiOk);
  void showStatus(PendantStateValue state, bool numlock, bool profileValid);
  void showJogging(const String& axis, unsigned long elapsedMs, unsigned long maxMs);
  void showError(const String& msg);
  void setPage(DisplayPage page);
  void update();

private:
  U8G2* u8g2 = nullptr;
  DisplayPage currentPage = DisplayPage::BOOT;
  String bootVersion;
  String diagIP, diagPIN, diagProfile;
  bool diagWifiOk = false;
  PendantStateValue statusState = PendantStateValue::DISCONNECTED;
  bool statusNumlock = false;
  bool statusProfileValid = false;
  String jogAxis;
  unsigned long jogElapsedMs = 0;
  unsigned long jogMaxMs = 8000;
  String errorMsg;
  unsigned long lastDrawMs = 0;

  void drawBoot();
  void drawDiagnostic();
  void drawStatus();
  void drawJogging();
  void drawError();
  void drawProgressBar(int x, int y, int w, int h, float pct);
};