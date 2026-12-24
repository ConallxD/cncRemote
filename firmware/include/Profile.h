#pragma once

#include <Arduino.h>
#include <vector>

struct HIDKey {
  uint8_t usbCode = 0;
  uint8_t modifier = 0;
};

struct ActionStep {
  std::vector<HIDKey> keys;
};

struct MachineProfile {
  String name = "ncstudio-classic";
  bool validated = false;
  bool requiresNumLock = true;

  struct {
    std::vector<ActionStep> xMinus;
    std::vector<ActionStep> xPlus;
    std::vector<ActionStep> yMinus;
    std::vector<ActionStep> yPlus;
    std::vector<ActionStep> zMinus;
    std::vector<ActionStep> zPlus;
    std::vector<ActionStep> tapZ;
    std::vector<ActionStep> setOrigin;
    std::vector<ActionStep> setBasePoint;
    std::vector<ActionStep> zCalibrate;
    std::vector<ActionStep> goToOrigin;
    std::vector<ActionStep> start;
    std::vector<ActionStep> stop;
  } actions;

  void loadDefault();
};