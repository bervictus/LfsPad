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

struct GyroSteeringState {
  float angle = 0.f;

  void reset() { angle = 0.f; }

  float update(float yawRateRadPerSec, float dt, bool recenter) {
    if (recenter) {
      angle = 0.f;
      return 0.f;
    }
    const float clampedDt = std::clamp(dt, 0.f, 0.1f);
    angle *= std::exp(-clampedDt * 1.4f);
    angle = std::clamp(angle - yawRateRadPerSec * clampedDt * 0.45f, -1.f, 1.f);
    return angle;
  }
};

inline std::uint64_t gyroSteeringRequest(int permille, bool xinput, std::uint32_t vidpid) {
  const int clamped = std::clamp(permille, -1000, 1000);
  if (clamped == 0 || (!xinput && !vidpid))
    return 0;
  return (1ull << 63) |
         (std::uint64_t(clamped + 1000) << 33) |
         (xinput ? (1ull << 32) : 0ull) |
         std::uint64_t(vidpid);
}

inline int requestedGyroSteering(std::uint64_t request, bool xinput, std::uint32_t vidpid) {
  if (!request || !(request & (1ull << 63)) ||
      bool((request >> 32) & 1) != xinput ||
      (!xinput && std::uint32_t(request) != vidpid))
    return 0;
  return std::clamp(int((request >> 33) & 0xfffu) - 1000, -1000, 1000);
}

inline constexpr std::uint16_t gyroRecenterButtonMask(int quickButton) {
  return quickButton == 2 ? 0x0080u : 0x0040u;
}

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
} // namespace pad
