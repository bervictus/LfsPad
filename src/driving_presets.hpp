#pragma once
#include "controller_axes.hpp"
#include "driving_shortcuts.hpp"
#include "rumble.hpp"
#include <array>
#include <cmath>

namespace pad {
struct InputSettings {
  float deadzone = .24f, steeringDeadzone = 0.f, cursorSpeed = 900.f, triggerDeadzone = 0.f;
  // Confirm, Back, Secondary, Keyboard, PreviousTab, NextTab, Menu, CursorMode
  std::array<int, 8> bindings{0, 1, 2, 3, 4, 5, 6, 8};
  int quickButton = 1;
  bool telemetryHud = false;
  bool controllerIcons = true;
  int rumbleStrength = 50;
  RumbleMode rumbleMode = RumbleMode::Balanced;
  SteeringCurve steeringCurve = SteeringCurve::Linear;
  SteeringHelp steeringHelp = SteeringHelp::Balanced;
  PedalCurve throttleCurve = PedalCurve::Linear;
  PedalCurve brakeCurve = PedalCurve::Linear;
  bool brakeAssist = false;
  int secondaryModifier = 0; // 0=off, 1=LB, 2=RB, 3=L3, 4=R3, 5=Back
  int longPressMode = 0;     // 0=off, 1=A/B/X/Y, 2=all buttons
  bool triggerFeedback = true;
  bool gamepadLed = true;
  DrivingShortcutMode drivingShortcutsMode = DrivingShortcutMode::DirectDpad;
  DrivingShortcutSlots drivingShortcuts = defaultDrivingShortcutSlots;

  bool operator==(const InputSettings &other) const {
    return std::abs(deadzone - other.deadzone) < 1e-4f &&
           std::abs(steeringDeadzone - other.steeringDeadzone) < 1e-4f &&
           std::abs(cursorSpeed - other.cursorSpeed) < 1e-2f &&
           std::abs(triggerDeadzone - other.triggerDeadzone) < 1e-4f &&
           bindings == other.bindings &&
           quickButton == other.quickButton &&
           telemetryHud == other.telemetryHud &&
           controllerIcons == other.controllerIcons &&
           rumbleStrength == other.rumbleStrength &&
           rumbleMode == other.rumbleMode &&
           steeringCurve == other.steeringCurve &&
           steeringHelp == other.steeringHelp &&
           throttleCurve == other.throttleCurve &&
           brakeCurve == other.brakeCurve &&
           brakeAssist == other.brakeAssist &&
           secondaryModifier == other.secondaryModifier &&
           longPressMode == other.longPressMode &&
           triggerFeedback == other.triggerFeedback &&
           gamepadLed == other.gamepadLed &&
           drivingShortcutsMode == other.drivingShortcutsMode &&
           drivingShortcuts == other.drivingShortcuts;
  }
  bool operator!=(const InputSettings &other) const { return !(*this == other); }
};

enum class DrivingPreset : unsigned char { RoadGt = 0, Formula = 1, Drift = 2, Raw = 3 };

inline void applyDrivingPreset(DrivingPreset preset, InputSettings &input) {
  switch (preset) {
  case DrivingPreset::RoadGt:
    input.steeringCurve = SteeringCurve::Soft;
    input.steeringHelp = SteeringHelp::Balanced;
    input.throttleCurve = PedalCurve::Soft;
    input.brakeCurve = PedalCurve::Progressive;
    input.rumbleMode = RumbleMode::Balanced;
    input.brakeAssist = false;
    break;
  case DrivingPreset::Formula:
    input.steeringCurve = SteeringCurve::ExtraSoft;
    input.steeringHelp = SteeringHelp::Strong;
    input.throttleCurve = PedalCurve::Soft;
    input.brakeCurve = PedalCurve::Progressive;
    input.rumbleMode = RumbleMode::GripAndBrake;
    input.brakeAssist = true;
    break;
  case DrivingPreset::Drift:
    input.steeringCurve = SteeringCurve::Linear;
    input.steeringHelp = SteeringHelp::Drift;
    input.throttleCurve = PedalCurve::Linear;
    input.brakeCurve = PedalCurve::Soft;
    input.rumbleMode = RumbleMode::Full;
    input.brakeAssist = false;
    break;
  case DrivingPreset::Raw:
    input.steeringCurve = SteeringCurve::Linear;
    input.steeringHelp = SteeringHelp::Off;
    input.throttleCurve = PedalCurve::Linear;
    input.brakeCurve = PedalCurve::Linear;
    input.rumbleMode = RumbleMode::Balanced;
    input.brakeAssist = false;
    break;
  }
}

inline int detectDrivingPreset(const InputSettings &input) {
  for (int i = 0; i < 4; ++i) {
    InputSettings candidate = input;
    applyDrivingPreset(DrivingPreset(i), candidate);
    if (candidate.steeringCurve == input.steeringCurve &&
        candidate.steeringHelp == input.steeringHelp &&
        candidate.throttleCurve == input.throttleCurve &&
        candidate.brakeCurve == input.brakeCurve &&
        candidate.rumbleMode == input.rumbleMode &&
        candidate.brakeAssist == input.brakeAssist)
      return i;
  }
  return -1;
}
} // namespace pad
