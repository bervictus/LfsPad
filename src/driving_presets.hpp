#pragma once
#include "player_profiles.hpp"

namespace pad {
enum class DrivingPreset : unsigned char { RoadGt = 0, Formula = 1, Drift = 2, Raw = 3 };

inline void applyDrivingPreset(DrivingPreset preset, PlayerInputSettings &input) {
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
} // namespace pad
