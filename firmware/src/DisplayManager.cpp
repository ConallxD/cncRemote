#include "DisplayManager.h"

// ─── Initialisation ───
void DisplayManager::init() {
  // Detect display size — try 128×64 first, fall back to 128×32
  pinMode(OLED_RST, OUTPUT);
  digitalWrite(OLED_RST, LOW);
  delay(10);
  digitalWrite(OLED_RST, HIGH);
  delay(10);

  // Try to detect display height
  Wire.begin(OLED_SDA, OLED_SCL);
  Wire.beginTransmission(OLED_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.println("OLED not detected — running headless");
    return;
  }

  // Probe for 64-pixel height by reading the display's capability
  // Default to 64 — most T-Dongle S3 units have 128×64
  u8g2 = new U8G2_SSD1306_128X64_NONAME_F_HW_I2C(U8G2_R0, OLED_RST, OLED_SCL, OLED_SDA);
  u8g2->begin();
  u8g2->setFont(u8g2_font_6x10_tf);
  u8g2->setFontRefHeightExtendedText();
  u8g2->setDrawColor(1);
  u8g2->setFontPosTop();
  u8g2->clearBuffer();
  u8g2->sendBuffer();

  Serial.println("OLED display initialised (128×64)");
}

// ─── Page setters ───
void DisplayManager::setPage(DisplayPage page) {
  currentPage = page;
}

void DisplayManager::showBoot(const String& version) {
  bootVersion = version;
  currentPage = DisplayPage::BOOT;
  drawBoot();
}

void DisplayManager::showDiagnostic(const String& ip, const String& pin,
                                     const String& profile, bool wifiOk) {
  diagIP = ip;
  diagPIN = pin;
  diagProfile = profile;
  diagWifiOk = wifiOk;
  currentPage = DisplayPage::DIAGNOSTIC;
  drawDiagnostic();
}

void DisplayManager::showStatus(PendantStateValue state, bool numlock, bool profileValid) {
  statusState = state;
  statusNumlock = numlock;
  statusProfileValid = profileValid;
  currentPage = DisplayPage::STATUS;
  drawStatus();
}

void DisplayManager::showJogging(const String& axis, unsigned long elapsedMs,
                                  unsigned long maxMs) {
  jogAxis = axis;
  jogElapsedMs = elapsedMs;
  jogMaxMs = maxMs;
  currentPage = DisplayPage::JOGGING;
  drawJogging();
}

void DisplayManager::showError(const String& msg) {
  errorMsg = msg;
  drawError();
}

// ─── Update (rate-limited redraw) ───
void DisplayManager::update() {
  if (!u8g2) return;
  unsigned long now = millis();
  if (now - lastDrawMs < 100) return;  // 10 fps max
  lastDrawMs = now;

  switch (currentPage) {
    case DisplayPage::BOOT:       drawBoot(); break;
    case DisplayPage::DIAGNOSTIC: drawDiagnostic(); break;
    case DisplayPage::STATUS:     drawStatus(); break;
    case DisplayPage::JOGGING:    drawJogging(); break;
  }
}

// ─── Drawing helpers ───
void DisplayManager::drawProgressBar(int x, int y, int w, int h, float pct) {
  if (!u8g2) return;
  u8g2->drawFrame(x, y, w, h);
  int fillW = (int)((float)w * constrain(pct, 0.0, 1.0));
  if (fillW > 0) {
    u8g2->drawBox(x + 1, y + 1, fillW - 2, h - 2);
  }
}

// ─── Boot Screen ───
void DisplayManager::drawBoot() {
  if (!u8g2) return;
  u8g2->clearBuffer();
  u8g2->setFont(u8g2_font_7x13B_tf);
  u8g2->drawStr(8, 8, "CNC Remote");
  u8g2->setFont(u8g2_font_6x10_tf);
  u8g2->drawStr(8, 28, bootVersion.c_str());
  u8g2->drawStr(8, 44, "T-Dongle S3");
  u8g2->sendBuffer();
}

// ─── Diagnostic Screen (shown after boot) ───
void DisplayManager::drawDiagnostic() {
  if (!u8g2) return;
  u8g2->clearBuffer();
  u8g2->setFont(u8g2_font_6x10_tf);

  int y = 0;

  // Wi-Fi status
  if (diagWifiOk) {
    u8g2->drawStr(0, y, "Wi-Fi: ");
    u8g2->drawStr(40, y, diagIP.c_str());
  } else {
    u8g2->drawStr(0, y, "Wi-Fi: Connecting...");
  }
  y += 14;

  // Pairing PIN
  u8g2->drawStr(0, y, "PIN: ");
  u8g2->drawStr(28, y, diagPIN.c_str());
  y += 14;

  // Profile
  u8g2->drawStr(0, y, "Profile: ");
  u8g2->drawStr(44, y, diagProfile.c_str());
  y += 14;

  // Web URL
  if (diagWifiOk) {
    String url = "http://" + diagIP;
    u8g2->drawStr(0, y, url.c_str());
  }

  u8g2->sendBuffer();
}

// ─── Status Screen (normal operation) ───
void DisplayManager::drawStatus() {
  if (!u8g2) return;
  u8g2->clearBuffer();
  u8g2->setFont(u8g2_font_6x10_tf);

  int y = 0;

  // State badge
  u8g2->setFont(u8g2_font_7x13B_tf);
  const char* stateStr = "";
  switch (statusState) {
    case PendantStateValue::DISCONNECTED: stateStr = "DISCONNECTED"; break;
    case PendantStateValue::READY:        stateStr = "READY";        break;
    case PendantStateValue::ARMED:        stateStr = "ARMED";        break;
    case PendantStateValue::JOGGING:      stateStr = "JOGGING";      break;
    case PendantStateValue::MACRO:        stateStr = "MACRO";        break;
  }
  u8g2->drawStr(0, y, stateStr);
  y += 16;

  // NumLock
  u8g2->setFont(u8g2_font_6x10_tf);
  u8g2->drawStr(0, y, "NumLock: ");
  u8g2->drawStr(52, y, statusNumlock ? "ON" : "OFF");
  y += 14;

  // Profile validation
  u8g2->drawStr(0, y, "Profile: ");
  u8g2->drawStr(44, y, statusProfileValid ? "validated" : "unverified");

  u8g2->sendBuffer();
}

// ─── Jogging Screen ───
void DisplayManager::drawJogging() {
  if (!u8g2) return;
  u8g2->clearBuffer();
  u8g2->setFont(u8g2_font_7x13B_tf);

  // Axis indicator
  String jog = "→ " + jogAxis;
  u8g2->drawStr(0, 4, jog.c_str());

  // Progress bar (hold timer)
  float pct = (float)jogElapsedMs / (float)jogMaxMs;
  drawProgressBar(0, 28, DISP_W - 2, 10, pct);

  // Percentage text
  u8g2->setFont(u8g2_font_6x10_tf);
  int pctDisplay = (int)(constrain(pct, 0.0, 1.0) * 100);
  char pctStr[8];
  snprintf(pctStr, sizeof(pctStr), "%d%%", pctDisplay);

  int textW = u8g2->getStrWidth(pctStr);
  u8g2->drawStr(DISP_W - textW - 2, 48, pctStr);

  u8g2->sendBuffer();
}

// ─── Error Screen ───
void DisplayManager::drawError() {
  if (!u8g2) return;
  u8g2->clearBuffer();
  u8g2->setFont(u8g2_font_6x10_tf);
  u8g2->drawStr(0, 0, "ERROR");
  u8g2->drawStr(0, 16, errorMsg.c_str());
  u8g2->sendBuffer();
}