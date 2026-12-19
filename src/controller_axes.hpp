#pragma once
#include "core.hpp"
#include <cstdint>

namespace pad {
// SDL reports north as negative. XInput uses the full signed range with
// north positive.
inline std::int16_t controllerY(std::int16_t value) {
  return value == -32768 ? 32767 : std::int16_t(-value);
}
inline std::uint8_t controllerTrigger(std::int16_t value) {
  return value <= 0 ? 0 : std::uint8_t((int(value) * 255 + 16383) / 32767);
}
inline bool drivingInputActive(int steering, int deadzone, int brake, int throttle) {
  return steering < -deadzone || steering > deadzone || brake > 30 || throttle > 30;
}

enum class SteeringCurve : unsigned { Linear, Soft, ExtraSoft };
enum class SteeringHelp : unsigned { Off, Balanced, Strong, Drift };

inline constexpr unsigned fullSteering = 1000;

struct SteeringResponse {
  SteeringCurve curve = SteeringCurve::Linear;
  unsigned limit = fullSteering;
  int correction = 0;
  unsigned softening = 0;
  unsigned deadzone = 0;

  bool active() const {
    return curve != SteeringCurve::Linear || limit != fullSteering || correction ||
           softening || deadzone != 0;
  }
};

inline std::int32_t curvedSteering(std::int32_t value, std::int32_t minimum,
                                   std::int32_t maximum, SteeringResponse response) {
  if (!response.active() || minimum >= maximum || value < minimum || value > maximum)
    return value;
  const auto centre = axisCenter(minimum, maximum);
  const auto delta = std::int64_t(value) - centre;
  const auto span = delta < 0 ? std::int64_t(centre) - minimum : std::int64_t(maximum) - centre;
  if (!span)
    return value;
  const double rawPos = double(delta) / double(span);
  const double dz = std::clamp(double(response.deadzone) / fullSteering, 0.0, 0.25);
  double position = rawPos;
  if (dz > 0.) {
    const double mag = std::abs(rawPos);
    position = mag <= dz ? 0. : std::copysign((mag - dz) / (1. - dz), rawPos);
  }
  const double stick = std::abs(position);
  const bool driverCorrecting = position * response.correction > 0.;
  const double restore = driverCorrecting
      ? std::clamp(std::abs(response.correction) / 150., 0., 1.) * std::clamp((stick - .25) / .55, 0., 1.)
      : 0.;
  const double curveSoftness = response.curve == SteeringCurve::Linear ? 0. :
                               response.curve == SteeringCurve::Soft ? .45 : .65;
  const double softness = curveSoftness + (1. - curveSoftness) * response.softening * (1. - restore) / fullSteering;
  double shaped = position * (1. - softness * (1. - position * position));
  const double baseLimit = double(response.limit) / fullSteering;
  const double limit = baseLimit + (1. - baseLimit) * restore;
  // Scale stick output proportionally to the active speed-sensitive lock limit.
  shaped *= limit;
  const double driverPriority = std::clamp((.88 - stick) / .62, 0., 1.);
  double correction = response.correction * driverPriority / fullSteering;
  if (!driverCorrecting) {
    const double retainIntent = std::clamp((stick - .22) / .23, 0., 1.);
    const double maximum = std::abs(correction) * (1. - retainIntent) + std::abs(shaped) * retainIntent;
    correction = std::copysign(std::min(std::abs(correction), maximum), correction);
  }
  shaped = std::clamp(shaped + correction, -limit, limit);
  const auto outputSpan = shaped < 0 ? std::int64_t(centre) - minimum : std::int64_t(maximum) - centre;
  return std::int32_t(centre + std::llround(shaped * outputSpan));
}

// The render thread publishes the entire response and device together. A native
// device needs an exact VID/PID match, and zero is the disabled request.
inline std::uint64_t steeringRequest(SteeringResponse response, bool xinput, std::uint32_t vidpid) {
  if (!response.active() || (!xinput && !vidpid))
    return 0;
  const unsigned limit = std::min(response.limit, fullSteering);
  const int correction = std::clamp(response.correction, -512, 511);
  const unsigned softening = std::min(response.softening, 511u);
  return (std::uint64_t(softening) << 55) | (std::uint64_t(vidpid) << 23) |
         (std::uint64_t(correction + 512) << 13) |
         (std::uint64_t(limit) << 3) |
         (xinput ? 4u : 0u) | unsigned(response.curve);
}
inline SteeringResponse requestedSteering(std::uint64_t request, bool xinput,
                                          std::uint32_t vidpid) {
  if (!request || bool(request & 4) != xinput || (!xinput && std::uint32_t(request >> 23) != vidpid))
    return {};
  return {SteeringCurve(request & 3), unsigned((request >> 3) & 1023),
          int((request >> 13) & 1023) - 512, unsigned(request >> 55)};
}
inline std::uint64_t steeringDeadzoneRequest(unsigned deadzonePermille, bool xinput,
                                             std::uint32_t vidpid) {
  const unsigned dz = std::min(deadzonePermille, 250u);
  if (!dz || (!xinput && !vidpid))
    return 0;
  return (std::uint64_t(dz) << 33) | (xinput ? (std::uint64_t(1) << 32) : 0ull) |
         std::uint64_t(vidpid);
}
inline unsigned requestedSteeringDeadzone(std::uint64_t request, bool xinput,
                                          std::uint32_t vidpid) {
  if (!request || bool((request >> 32) & 1) != xinput ||
      (!xinput && std::uint32_t(request) != vidpid))
    return 0;
  return std::min(unsigned(request >> 33), 250u);
}

enum class PedalCurve : unsigned { Linear = 0, Soft = 1, Progressive = 2 };

struct PedalResponse {
  PedalCurve throttleCurve = PedalCurve::Linear;
  PedalCurve brakeCurve = PedalCurve::Linear;
  unsigned triggerDeadzone = 0; // 0..150 permille
  unsigned brakeCap = 1000;       // 250..1000 permille

  bool active() const {
    return throttleCurve != PedalCurve::Linear ||
           brakeCurve != PedalCurve::Linear ||
           triggerDeadzone != 0 ||
           brakeCap < 1000;
  }
};

inline std::uint8_t shapedPedal(std::uint8_t raw, PedalCurve curve,
                                unsigned deadzonePermille,
                                unsigned capPermille = 1000) {
  double x = double(raw) / 255.0;
  const double dz = std::clamp(double(deadzonePermille) / 1000.0, 0.0, 0.15);
  if (dz > 0.0) {
    if (x <= dz)
      return 0;
    x = (x - dz) / (1.0 - dz);
  }
  double y = x;
  if (curve == PedalCurve::Soft)
    y = 0.55 * x + 0.45 * x * x;
  else if (curve == PedalCurve::Progressive)
    y = 0.25 * x + 0.75 * x * x * x;
  const double cap = std::clamp(double(capPermille) / 1000.0, 0.25, 1.0);
  y = std::clamp(y * cap, 0.0, 1.0);
  return std::uint8_t(std::clamp(std::lround(y * 255.0), 0l, 255l));
}

inline std::uint64_t pedalConfigRequest(PedalResponse response, bool xinput,
                                        std::uint32_t vidpid) {
  if (!response.active() || (!xinput && !vidpid))
    return 0;
  const unsigned thr = std::min(unsigned(response.throttleCurve), 2u);
  const unsigned brk = std::min(unsigned(response.brakeCurve), 2u);
  const unsigned dz = std::min(response.triggerDeadzone, 150u);
  const unsigned cap = std::clamp(response.brakeCap, 250u, 1000u);
  return std::uint64_t(vidpid) |
         (xinput ? (1ull << 32) : 0ull) |
         (std::uint64_t(thr) << 33) |
         (std::uint64_t(brk) << 35) |
         (std::uint64_t(dz) << 37) |
         (std::uint64_t(cap) << 45) |
         (1ull << 55);
}

inline PedalResponse requestedPedalConfig(std::uint64_t request, bool xinput,
                                          std::uint32_t vidpid) {
  if (!request || !(request & (1ull << 55)) ||
      bool((request >> 32) & 1) != xinput ||
      (!xinput && std::uint32_t(request) != vidpid))
    return {};
  return {
      PedalCurve(std::min(unsigned((request >> 33) & 3u), 2u)),
      PedalCurve(std::min(unsigned((request >> 35) & 3u), 2u)),
      std::min(unsigned((request >> 37) & 0xffu), 150u),
      std::clamp(unsigned((request >> 45) & 0x3ffu), 250u, 1000u),
  };
}

struct SoftAbsState {
  float cap = 1.f;
  double pulsePhase = 0.0;
  bool active = false;

  void reset() {
    cap = 1.f;
    pulsePhase = 0.0;
    active = false;
  }

  unsigned update(bool enabled, bool hasWheels, float brake, float frontSlipMax,
                  float speedMps, double dt) {
    if (!enabled || !hasWheels || brake <= 0.20f || speedMps <= 3.5f) {
      reset();
      return 1000u;
    }
    const double step = std::clamp(dt, 0.0, 0.1);
    pulsePhase = std::fmod(pulsePhase + step * 14.0, 1.0);
    if (frontSlipMax > 0.35f) {
      active = true;
      const float excess = std::clamp((frontSlipMax - 0.35f) * 0.50f, 0.f, 0.22f);
      const float base = 0.80f - excess;
      const float wave = 0.06f * std::sin(float(pulsePhase * 6.283185307));
      cap = std::clamp(base + wave, 0.55f, 0.90f);
    } else if (frontSlipMax < 0.22f) {
      cap = std::min(1.f, cap + float(step) * 4.0f);
      active = cap < 0.98f;
    }
    return unsigned(std::clamp(std::lround(cap * 1000.f), 550l, 1000l));
  }
};

inline constexpr bool supportsXboxImpulseTriggers(std::uint16_t vendorId,
                                                  std::uint16_t productId) {
  if (vendorId == 0 || vendorId == 0x046Du)
    return false;
  if (vendorId == 0x045Eu) {
    switch (productId) {
    case 0x02D1: // Xbox One
    case 0x02DD: // Xbox One (2015)
    case 0x02E3: // Xbox One Elite
    case 0x02EA: // Xbox One S
    case 0x02FD: // Xbox One S (Bluetooth)
    case 0x02FF: // Xbox One (BT/dongle)
    case 0x0B00: // Xbox Elite Series 2
    case 0x0B05: // Xbox Elite Series 2 (Bluetooth)
    case 0x0B0A: // Xbox Adaptive
    case 0x0B12: // Xbox Series X|S (USB)
    case 0x0B13: // Xbox Series X|S (Bluetooth)
    case 0x0B20: // Xbox Series X|S (BLE)
    case 0x0B22: // Xbox Elite Series 2 Core (BLE)
      return true;
    default:
      return false;
    }
  }
  return vendorId == 0x0E6Fu || vendorId == 0x20D6u ||
         vendorId == 0x24C6u || vendorId == 0x10F5u;
}

struct RumbleControllerChoice {
  std::int64_t previous;
  std::int64_t active = -1;
  unsigned count = 0;
  bool previousPresent = false;

  void observe(std::int64_t id, bool driving) {
    previousPresent |= id == previous;
    if (!driving)
      return;
    active = id;
    ++count;
  }

  std::int64_t select(std::int64_t fallback) const {
    return count == 1 ? active : previousPresent ? previous : fallback;
  }
};

inline bool knownPlayStationButtonLayout(std::uint32_t vidpid) {
  if ((vidpid & 0xffff) != 0x054c)
    return false;
  switch (vidpid >> 16) {
  case 0x05c4: // DualShock 4
  case 0x05c5: // DualShock 4 Strikepad
  case 0x09cc: // DualShock 4 v2
  case 0x0ba0: // DualShock 4 wireless adapter
  case 0x0ce6: // DualSense
  case 0x0df2: // DualSense Edge
    return true;
  default:
    return false;
  }
}
inline int playStationButtonIndex(unsigned instance) {
  // Windows exposes Square, Cross, Circle, Triangle before the shoulders.
  constexpr int indices[]{2, 0, 1, 3, 4, 5, -1, -1, 6, 7, 8, 9};
  return instance < sizeof(indices) / sizeof(*indices) ? indices[instance] : -1;
}
inline int directInputButtonInstance(unsigned dwType, int sequentialIndex) {
  const unsigned instance = (dwType >> 8) & 0xffffu;
  return instance == 0xffffu ? sequentialIndex : int(instance);
}

inline constexpr bool shouldHoldFilteredAxis(bool centeredAxis, bool captureAllAxes,
                                             unsigned controlQuickMask,
                                             unsigned activeQuickMask) {
  const unsigned activeControlMask = controlQuickMask & activeQuickMask;
  return centeredAxis && !captureAllAxes &&
         (activeControlMask & rightStickMask) != 0 &&
         (activeControlMask & (leftStickMask | triggerAxisMask)) == 0;
}

inline constexpr std::uint32_t diCoopExclusive = 0x00000001u;
inline constexpr std::uint32_t diCoopNonExclusive = 0x00000002u;
inline constexpr std::uint32_t diCoopForeground = 0x00000004u;
inline constexpr std::uint32_t diCoopBackground = 0x00000008u;

inline constexpr std::uint32_t nonExclusiveFallbackFlags(
    bool supportedPad, bool hasCoopLevel, std::uint32_t currentFlags,
    bool accessDenied, bool windowIsForeground) {
  if (!supportedPad || !hasCoopLevel || !accessDenied)
    return 0u;
  if (!(currentFlags & diCoopExclusive))
    return 0u;
  if ((currentFlags & diCoopForeground) && !(currentFlags & diCoopBackground) &&
      !windowIsForeground)
    return 0u;
  return (currentFlags & ~diCoopExclusive) | diCoopNonExclusive;
}

inline constexpr unsigned secondaryLayerButtonCount = 16;

struct SecondaryLayerResult {
  std::uint16_t virtualMask = 0;
  unsigned suppressDirectInput = 0;
};

struct SecondaryLayerState {
  static constexpr float triggerThreshold = 0.60f;
  static constexpr float releaseThreshold = 0.25f;
  static constexpr float drainReleaseThreshold = 0.08f;
  static constexpr float stickMoveThreshold = 0.15f;
  static constexpr float axisDominance = 1.20f;
  static constexpr double minStickPulse = 0.09;

  // Slots 0..7 match XInput A, B, X, Y, LB, RB, L3, R3; slots 8..11 D-pad; 12..15 Right Stick.
  static constexpr std::array<std::uint16_t, 8> xinputBtn{
      0x1000, 0x2000, 0x4000, 0x8000, 0x0100, 0x0200, 0x0040, 0x0080};
  static constexpr std::array<unsigned, 8> diBtnBit{
      1u << 0, 1u << 1, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 8, 1u << 9};
  static constexpr std::array<std::uint16_t, 4> xinputDpad{
      0x0001, 0x0002, 0x0004, 0x0008};

  bool wasModHeld = false;
  std::uint16_t prevButtons = 0;
  std::uint16_t preHeld = 0;
  std::uint16_t chordHeld = 0;
  std::uint16_t drainButtons = 0;
  std::array<bool, 4> stickHeld{};
  std::array<double, 4> stickPulseUntil{};
  bool drainRightStick = false;
  float restRightX = 0.f, restRightY = 0.f;
  bool rightStickMoved = false;

  void reset() {
    wasModHeld = false;
    prevButtons = 0;
    preHeld = 0;
    chordHeld = 0;
    drainButtons = 0;
    stickHeld = {};
    stickPulseUntil = {};
    drainRightStick = false;
    restRightX = 0.f;
    restRightY = 0.f;
    rightStickMoved = false;
  }

  SecondaryLayerResult update(bool enabled, std::uint16_t modifierXInputMask,
                              unsigned modifierDirectInputBit,
                              std::uint16_t rawButtons, float rightX,
                              float rightY, double now,
                              float releaseDeadzone = drainReleaseThreshold) {
    if (!enabled || !modifierXInputMask) {
      reset();
      return {};
    }
    const bool modHeld = (rawButtons & modifierXInputMask) != 0;
    const std::uint16_t candidateButtons = std::uint16_t(rawButtons & ~modifierXInputMask);
    drainButtons &= candidateButtons;
    if (!modHeld) {
      wasModHeld = false;
      preHeld = 0;
      chordHeld = 0;
    } else if (!wasModHeld) {
      wasModHeld = true;
      preHeld = std::uint16_t(candidateButtons & prevButtons);
      chordHeld = 0;
      restRightX = rightX;
      restRightY = rightY;
      rightStickMoved = false;
    } else {
      preHeld &= candidateButtons;
    }
    prevButtons = candidateButtons;

    if (modHeld) {
      const std::uint16_t activeChord = std::uint16_t(candidateButtons & ~preHeld);
      chordHeld = activeChord;
      drainButtons |= activeChord;
      drainRightStick = true;

      if (stickHeld[0] && rightY < releaseThreshold) stickHeld[0] = false;
      if (stickHeld[1] && rightY > -releaseThreshold) stickHeld[1] = false;
      if (stickHeld[2] && rightX > -releaseThreshold) stickHeld[2] = false;
      if (stickHeld[3] && rightX < releaseThreshold) stickHeld[3] = false;

      const bool trig[4] = {
          rightY >= triggerThreshold && rightY >= std::abs(rightX) * axisDominance,
          rightY <= -triggerThreshold && -rightY >= std::abs(rightX) * axisDominance,
          rightX <= -triggerThreshold && -rightX >= std::abs(rightY) * axisDominance,
          rightX >= triggerThreshold && rightX >= std::abs(rightY) * axisDominance};
      for (int d = 0; d < 4; ++d) {
        if (!stickHeld[d] && trig[d]) {
          stickHeld[d] = true;
          stickPulseUntil[d] = now + minStickPulse;
        }
      }
      rightStickMoved |= std::abs(rightX - restRightX) >= stickMoveThreshold ||
                         std::abs(rightY - restRightY) >= stickMoveThreshold ||
                         stickHeld[0] || stickHeld[1] || stickHeld[2] || stickHeld[3];
    } else {
      stickHeld = {};
      const float drainThresh = std::clamp(releaseDeadzone, drainReleaseThreshold, 0.15f);
      const bool nearZero = std::abs(rightX) < drainThresh &&
                            std::abs(rightY) < drainThresh;
      const bool nearRest = std::abs(rightX - restRightX) < drainThresh &&
                            std::abs(rightY - restRightY) < drainThresh;
      if (!rightStickMoved || nearZero || nearRest)
        drainRightStick = false;
    }

    SecondaryLayerResult out;
    for (int i = 0; i < 8; ++i)
      if (chordHeld & xinputBtn[i])
        out.virtualMask |= std::uint16_t(1u << i);
    for (int d = 0; d < 4; ++d)
      if (chordHeld & xinputDpad[d])
        out.virtualMask |= std::uint16_t(1u << (8 + d));
    for (int s = 0; s < 4; ++s)
      if (stickHeld[s] || now < stickPulseUntil[s])
        out.virtualMask |= std::uint16_t(1u << (12 + s));

    out.suppressDirectInput = modifierDirectInputBit | (drainRightStick ? rightStickMask : 0u);
    for (int i = 0; i < 8; ++i)
      if (drainButtons & xinputBtn[i])
        out.suppressDirectInput |= diBtnBit[i];
    if (drainButtons & 0x000Fu)
      out.suppressDirectInput |= drivingPovMask;
    return out;
  }
};

inline constexpr unsigned longPressButtonCount = 12;
inline constexpr unsigned totalVirtualButtonCount = secondaryLayerButtonCount + longPressButtonCount;

struct LongPressResult {
  std::uint16_t holdVirtualMask = 0;
  std::uint16_t tapPhysicalMask = 0;
  unsigned suppressDirectInput = 0;
};

struct LongPressLayerState {
  static constexpr double holdThreshold = 0.32;
  static constexpr double minPulse = 0.09;

  // Slots 0..11: A, B, X, Y, LB, RB, L3, R3, D-Up, D-Down, D-Left, D-Right
  static constexpr std::array<std::uint16_t, 12> xiBit{
      0x1000, 0x2000, 0x4000, 0x8000, 0x0100, 0x0200,
      0x0040, 0x0080, 0x0001, 0x0002, 0x0004, 0x0008};
  static constexpr std::array<unsigned, 12> diMask{
      1u << 0, 1u << 1, 1u << 2, 1u << 3, 1u << 4, 1u << 5,
      1u << 8, 1u << 9, drivingPovMask, drivingPovMask, drivingPovMask, drivingPovMask};

  struct Slot {
    bool down = false;
    bool holding = false;
    double pressedAt = 0.0;
    double holdMinUntil = 0.0;
    double tapPulseUntil = 0.0;
  };
  std::array<Slot, 12> slots{};
  std::uint16_t preHeld = 0;
  bool wasEnabled = false;

  void reset() {
    slots = {};
    preHeld = 0;
    wasEnabled = false;
  }

  LongPressResult update(bool enabled, std::uint16_t eligibleMask, bool blockNewPress,
                         std::uint16_t rawButtons, double now) {
    if (!enabled || !eligibleMask) {
      reset();
      return {};
    }
    if (!wasEnabled) {
      wasEnabled = true;
      preHeld = rawButtons;
    }
    std::uint16_t activeDown = 0;
    for (int i = 0; i < 12; ++i)
      if (slots[i].down)
        activeDown |= xiBit[i];
    if (blockNewPress)
      preHeld |= std::uint16_t(rawButtons & ~activeDown);
    preHeld &= rawButtons;
    LongPressResult out;
    for (int i = 0; i < 12; ++i) {
      auto &s = slots[i];
      if (!(eligibleMask & xiBit[i])) {
        s = {};
        continue;
      }
      const bool pressedNow = (rawButtons & xiBit[i]) != 0;
      if (!s.down) {
        if (pressedNow && !blockNewPress && !(preHeld & xiBit[i])) {
          s.down = true;
          s.holding = false;
          s.pressedAt = now;
        }
      } else {
        if (!pressedNow) {
          if (!s.holding)
            s.tapPulseUntil = now + minPulse;
          s.down = false;
          s.holding = false;
        } else if (!s.holding && now - s.pressedAt >= holdThreshold) {
          s.holding = true;
          s.holdMinUntil = now + minPulse;
        }
      }
      if (s.holding || now < s.holdMinUntil)
        out.holdVirtualMask |= std::uint16_t(1u << i);
      if (now < s.tapPulseUntil)
        out.tapPhysicalMask |= std::uint16_t(1u << i);
      if (s.down)
        out.suppressDirectInput |= diMask[i];
    }
    return out;
  }
};

inline std::uint64_t virtualButtonsRequest(std::uint32_t mask, bool xinput, std::uint32_t vidpid) {
  const std::uint32_t masked = mask & ((1u << totalVirtualButtonCount) - 1u);
  if (!masked || (!xinput && !vidpid))
    return 0;
  return std::uint64_t(vidpid) |
         (xinput ? (1ull << 32) : 0ull) |
         (std::uint64_t(masked) << 33);
}

inline std::uint32_t requestedVirtualButtons(std::uint64_t request, bool xinput,
                                             std::uint32_t vidpid) {
  if (!request || bool((request >> 32) & 1) != xinput ||
      (!xinput && std::uint32_t(request) != vidpid))
    return 0;
  return std::uint32_t((request >> 33) & ((1ull << totalVirtualButtonCount) - 1u));
}
} // namespace pad
