/*
 * CNC Remote (doodaa) — ESP32-S3 Firmware
 * Target: LILYGO T-Dongle S3
 *
 * Native USB HID keyboard bridge + Wi-Fi WebSocket server
 * for controlling NC Studio via phone web app.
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

// ─── Pin constants (T-Dongle S3) ───
constexpr int PIN_LED = 21;     // NeoPixel data
constexpr int PIN_BUTTON = 0;   // BOOT button (pull-up)

// ─── Globals ───
USBHIDKeyboard Keyboard;
AsyncWebServer httpServer(80);
WebSocketsServer wsServer(81);
PendantState state;
MachineProfile profile;

// ─── Forward declarations ───
void setupWiFi();
void setupHTTPServer();
void setupWebSocket();
void setupUSB();
void handleWSMessage(uint8_t num, WStype_t type, uint8_t* payload, size_t length);
void sendHIDKeys(const std::vector<HIDKey>& keys, bool press);
void releaseAllKeys();
void broadcastState();

// ─── Setup ───
void setup() {
  Serial.begin(115200);
  Serial.println("\n\nCNC Remote (doodaa) — LILYGO T-Dongle S3");
  Serial.println("Firmware v0.1.0 — Phase 1");

  // Init USB HID first
  setupUSB();

  // Init LittleFS
  if (!LittleFS.begin()) {
    Serial.println("FATAL: LittleFS mount failed");
    return;
  }
  Serial.println("LittleFS mounted");

  // Init state
  state.init();
  profile.loadDefault();

  // Connect Wi-Fi
  setupWiFi();

  // Start servers
  setupHTTPServer();
  setupWebSocket();

  Serial.println("\n── Ready ──");
  Serial.printf("Connect at http://%s\n", WiFi.localIP().toString().c_str());
  Serial.printf("WebSocket at ws://%s:81\n", WiFi.localIP().toString().c_str());
}

// ─── Loop ───
void loop() {
  wsServer.loop();
  state.update();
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
      WiFi.reconnect();
      attempts = 0;
    }
  }
  Serial.println();
  Serial.printf("Connected, IP: %s\n", WiFi.localIP().toString().c_str());
}

// ─── HTTP Server ───
void setupHTTPServer() {
  // Serve static files from LittleFS
  httpServer.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

  // Catch-all → index.html for SPA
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