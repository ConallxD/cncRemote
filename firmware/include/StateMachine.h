#pragma once

#include <Arduino.h>

enum class PendantStateValue {
  DISCONNECTED,
  READY,
  ARMED,
  JOGGING,
  MACRO,
};

class PendantState {
public:
  PendantStateValue current = PendantStateValue::DISCONNECTED;
  bool armed = false;
  bool jogging = false;
  String jogAction;
  unsigned long jogStartMs = 0;
  unsigned long lastHeartbeatMs = 0;
  String controllerId;

  void init();
  void reset();
  bool disarm();
  void update();  // heartbeat timeout checks
};