/*
 * CNC Remote (doodaa) — ESP32-S3 Firmware
 * Target: LILYGO T-Dongle S3
 *
 * Native USB HID keyboard bridge + Wi-Fi WebSocket server
 * for controlling NC Studio via phone web app.
 *
 * Built-in OLED shows:
 *   - Boot: firmware version
 *   - Diagnostic: IP, PIN, profile, Wi-Fi status
 *   - Live: state, NumLock, active jog with progress bar
 */

#include <Arduino.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <WebSocketsServer.h>
#include <USB.h>
#include <USBHIDKeyboard.h>

#include "secrets.h"
#include "Profile.h"
#include "StateMachine.h"
#include "DisplayManager.h"

// ─── Pin constants (T-Dongle S3) ───
constexpr int PIN_LED = 21;     // NeoPixel data
constexpr int PIN_BUTTON = 0;   // BOOT button (pull-up)

// ─── Globals ───
USBHIDKeyboard Keyboard;
AsyncWebServer httpServer(80);
WebSocketsServer wsServer(81);
PendantState state;
MachineProfile profile;
DisplayManager display;

constexpr const char* FIRMWARE_VERSION = "v0.1.0";

// ─── Forward declarations ───
void setupWiFi();
void setupHTTPServer();
void setupWebSocket();
void setupUSB();
void handleWSMessage(uint8_t num, WStype_t type, uint8_t* payload, size_t length);
void sendHIDKeys(const std::vector<HIDKey>& keys, bool press);
void releaseAllKeys();
void broadcastState();
void updateDisplay();

// ─── Setup ───
void setup() {
  Serial.begin(115200);
  Serial.println("\n\nCNC Remote (doodaa) — LILYGO T-Dongle S3");
  Serial.printf("Firmware %s — Phase 1\n", FIRMWARE_VERSION);

  // Init display first so we can show boot messages
  display.init();
  display.showBoot(FIRMWARE_VERSION);

  // Init USB HID
  setupUSB();

  // Init LittleFS
  if (!LittleFS.begin()) {
    Serial.println("FATAL: LittleFS mount failed");
    display.showError("LittleFS mount failed");
    return;
  }
  Serial.println("LittleFS mounted");

  // Init state
  state.init();
  profile.loadDefault();

  // Connect Wi-Fi (station only — no SoftAP)
  setupWiFi();

  // Start servers
  setupHTTPServer();
  setupWebSocket();

  // Show diagnostic screen (IP, PIN, profile)
  String ip = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "0.0.0.0";
  display.showDiagnostic(ip, String(PAIRING_PIN), profile.name,
                         WiFi.status() == WL_CONNECTED);

  Serial.println("\n── Ready ──");
  Serial.printf("Connect at http://%s\n", ip.c_str());
  Serial.printf("WebSocket at ws://%s:81\n", ip.c_str());
  Serial.printf("Pairing PIN: %d\n", PAIRING_PIN);

  // Show diagnostic for 8 seconds, then switch to status
  delay(8000);
  display.showStatus(state.current, false, profile.validated);
}

// ─── Loop ───
void loop() {
  wsServer.loop();
  state.update();
  updateDisplay();
}

// ─── USB HID ───
void setupUSB() {
  USB.begin();
  Keyboard.begin();
  Serial.println("USB HID keyboard ready");
}

// ─── Wi-Fi (station only) ───
void setupWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.printf("Connecting to %s", WIFI_SSID);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    attempts++;
    if (attempts > 40) {
      Serial.println("\nWi-Fi connection failed — will retry");
      display.showError("Wi-Fi failed, retrying...");
      WiFi.reconnect();
      attempts = 0;
    }
  }
  Serial.println();
  Serial.printf("Connected, IP: %s\n", WiFi.localIP().toString().c_str());
}

// ─── HTTP Server ───
void setupHTTPServer() {
  httpServer.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

  httpServer.onNotFound([](AsyncWebServerRequest* request) {
    if (!LittleFS.exists("/index.html")) {
      request->send(500, "text/plain", "UI not found");
      return;
    }
    request->send(LittleFS, "/index.html", "text/html");
  });

  httpServer.begin();
  Serial.println("HTTP server started");
}

// ─── WebSocket Server ───
void setupWebSocket() {
  wsServer.begin();
  wsServer.onEvent(handleWSMessage);
  Serial.println("WebSocket server started on port 81");
}

void handleWSMessage(uint8_t num, WStype_t type, uint8_t* payload, size_t length) {
  // TODO: Phase 1 — implement message handling
  // See app.js for the protocol (arm, disarm, jog_start, jog_stop, action)
}

void sendHIDKeys(const std::vector<HIDKey>& keys, bool press) {
  for (const auto& key : keys) {
    if (press) {
      Keyboard.press(key.modifier);
      Keyboard.press(key.usbCode);
    } else {
      Keyboard.release(key.usbCode);
      Keyboard.release(key.modifier);
    }
  }
}

void releaseAllKeys() {
  Keyboard.releaseAll();
}

void broadcastState() {
  // TODO: Phase 1 — JSON broadcast to all WS clients
}

// ─── Display Update ───
void updateDisplay() {
  switch (state.current) {
    case PendantStateValue::JOGGING: {
      unsigned long elapsed = millis() - state.jogStartMs;
      display.showJogging(state.jogAction, elapsed, 8000);
      break;
    }
    case PendantStateValue::MACRO: {
      display.showStatus(state.current, false, profile.validated);
      break;
    }
    default: {
      display.showStatus(state.current, false, profile.validated);
      break;
    }
  }
  display.update();
}