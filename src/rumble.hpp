#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace pad {
struct RumbleSample {
  std::uint32_t time = 0;
  std::array<float, 3> acceleration{}, velocity{};
  float throttle = 0, brake = 0, handbrake = 0, engineSpeed = 0;
  float heading = 0, yawRate = 0, steeringAngle = 0;
  std::uint32_t showLights = 0;
  unsigned char gear = 0;
  bool hasWheels = false, hasSteeringAngle = false;
  struct Wheel {
    float deflection = 0, steer = 0, tanSlipAngle = 0;
    unsigned char slip = 0;
    bool touching = false;
  };
  std::array<Wheel, 4> wheels{};
};

inline float telemetryFloat(const void *data) {
  float value;
  std::memcpy(&value, data, sizeof(value));
  return value;
}

inline bool decodeCarMotion(const char *data, RumbleSample &sample) {
  sample.heading = telemetryFloat(data + 12);
  sample.yawRate = telemetryFloat(data + 8);
  if (!std::isfinite(sample.heading) || !std::isfinite(sample.yawRate))
    return false;
  for (int axis = 0; axis < 3; ++axis) {
    sample.acceleration[axis] = telemetryFloat(data + 24 + axis * 4);
    sample.velocity[axis] = telemetryFloat(data + 36 + axis * 4);
    if (!std::isfinite(sample.acceleration[axis]) || !std::isfinite(sample.velocity[axis]))
      return false;
  }
  return true;
}

// OutSimPack2 with all options enabled (cfg.txt OutSim Opts 1ff).
inline bool decodeOutSim(const char *data, int size, RumbleSample &sample) {
  if (size != 280 || std::memcmp(data, "LFST", 4) != 0)
    return false;
  RumbleSample next;
  std::memcpy(&next.time, data + 8, sizeof(next.time));
  if (!decodeCarMotion(data + 12, next))
    return false;
  next.hasWheels = true;
  next.throttle = telemetryFloat(data + 72);
  next.brake = telemetryFloat(data + 76);
  next.steeringAngle = telemetryFloat(data + 80);
  next.hasSteeringAngle = std::isfinite(next.steeringAngle);
  const float handbrake = telemetryFloat(data + 88);
  next.handbrake = std::isfinite(handbrake) ? std::clamp(handbrake, 0.f, 1.f) : 0.f;
  next.gear = static_cast<unsigned char>(data[92]);
  next.engineSpeed = telemetryFloat(data + 96);
  if (!std::isfinite(next.throttle) || !std::isfinite(next.brake) || !std::isfinite(next.engineSpeed))
    return false;
  for (int wheel = 0; wheel < 4; ++wheel) {
    const auto offset = 112 + wheel * 40;
    auto &state = next.wheels[wheel];
    state.deflection = telemetryFloat(data + offset);
    const float wheelSteer = telemetryFloat(data + offset + 4);
    state.steer = std::isfinite(wheelSteer) ? wheelSteer : 0.f;
    state.slip = static_cast<unsigned char>(data[offset + 29]);
    state.touching = data[offset + 30] != 0;
    const float angle = telemetryFloat(data + offset + 36);
    state.tanSlipAngle = std::isfinite(angle) ? angle : 0.f;
    if (!std::isfinite(state.deflection))
      state.deflection = 0.f;
  }
  sample = next;
  return true;
}

inline constexpr unsigned char rumbleCarRequest = 251;

// SMALL_AII is a read-only query about one local car. Match the response to
// the request and driver before using it as a camera-independent source.
inline bool decodeInSimRumble(const unsigned char *packet, unsigned size,
                             unsigned player, std::uint32_t tick, RumbleSample &sample) {
  if (size != 96 || packet[0] != 24 || packet[1] != 69 ||
      packet[2] != rumbleCarRequest || !player || packet[3] != player)
    return false;
  RumbleSample next;
  const auto data = reinterpret_cast<const char *>(packet);
  if (!decodeCarMotion(data + 4, next))
    return false;
  const float rpm = telemetryFloat(data + 68);
  if (!std::isfinite(rpm))
    return false;
  next.time = tick;
  next.gear = packet[65];
  next.engineSpeed = (packet[64] & 1) ? rpm * .104719755f : 0.f;
  std::memcpy(&next.showLights, packet + 80, sizeof(next.showLights));
  sample = next;
  return true;
}

enum class RumbleMode : unsigned { Balanced = 0, GripAndBrake = 1, Full = 2 };

struct MotorLevels {
  std::uint16_t left = 0, right = 0;
};

inline constexpr float rumbleMotorFloor = 0.04f;
inline constexpr std::uint16_t rumbleChangeDeadband = 512;

// Refresh steady commands as well as changing ones. Keep writes bounded
// while the render loop runs faster than the controller needs.
inline bool rumbleWriteDue(bool active, MotorLevels previous, MotorLevels next,
                           std::uint64_t elapsed) {
  if (!active || elapsed >= 100)
    return true;
  if (elapsed < 20)
    return false;
  const auto changed = [](std::uint16_t a, std::uint16_t b) {
    if ((a == 0) != (b == 0))
      return true;
    const std::uint16_t delta = a > b ? a - b : b - a;
    return delta >= rumbleChangeDeadband;
  };
  return changed(previous.left, next.left) || changed(previous.right, next.right);
}

inline float shapeDrivingMotor(float raw) {
  if (!std::isfinite(raw) || raw < rumbleMotorFloor)
    return 0.f;
  const float t = std::clamp(raw, 0.f, 1.f);
  return std::clamp(0.18f + 0.82f * std::pow(t, 0.72f), 0.f, 1.f);
}

inline MotorLevels motorLevels(float left, float right, int strength) {
  const double gain = std::clamp(strength, 0, 100) / 100.0;
  const auto channel = [gain](float raw) -> std::uint16_t {
    const double v = (std::isfinite(raw) ? std::clamp(double(raw), 0.0, 1.0) : 0.0) * gain;
    return v < rumbleMotorFloor ? std::uint16_t(0) : std::uint16_t(std::lround(v * 65535.0));
  };
  return {channel(left), channel(right)};
}

inline constexpr std::uint64_t rumbleTimeout = 160;

struct DrivingTelemetry {
  RumbleSample sample;
  std::uint64_t received = 0;

  bool fresh(std::uint64_t now, std::uint64_t timeout = rumbleTimeout) const {
    return received && now >= received && now - received < timeout;
  }
};

inline DrivingTelemetry selectDrivingTelemetry(const DrivingTelemetry &outSim,
                                               const DrivingTelemetry &inSim,
                                               std::uint64_t now) {
  // Use wheel data when it is current. InSim is already sampled in the
  // background of the current driving session when the camera changes.
  return outSim.fresh(now, 65) || !inSim.fresh(now) ? outSim : inSim;
}

struct DrivingRumble {
  RumbleSample previous{};
  std::uint64_t lastPacket = 0;
  float road = 0, impact = 0, shift = 0, lockup = 0, slipLevel = 0, rearSlipLevel = 0;

  MotorLevels update(const RumbleSample &sample, std::uint64_t received,
                     std::uint64_t now, int strength,
                     RumbleMode mode = RumbleMode::Balanced) {
    if (!strength || !received || now < received || now - received >= rumbleTimeout) {
      *this = {};
      return {};
    }
    const float speed = std::hypot(sample.velocity[0], sample.velocity[1]);
    const float load = std::clamp(sample.throttle, 0.f, 1.f);
    const float rpm = std::clamp((sample.engineSpeed - 75.f) / 675.f, 0.f, 1.f);
    const float engine = rpm * (sample.hasWheels ? .18f + .28f * load : .32f);
    float rearSlip = 0.f, frontSlip = 0.f, frontLockRaw = 0.f;
    if (sample.hasWheels) {
      for (std::size_t i = 0; i < sample.wheels.size(); ++i) {
        const auto &wheel = sample.wheels[i];
        if (!wheel.touching)
          continue;
        const float norm = std::clamp((wheel.slip - 38.f) / 217.f, 0.f, 1.f);
        if (i < 2) {
          rearSlip = std::max(rearSlip, norm);
        } else {
          frontSlip = std::max(frontSlip, norm);
          frontLockRaw = std::max(frontLockRaw, std::clamp((wheel.slip - 55.f) / 180.f, 0.f, 1.f));
        }
      }
    } else if (speed > 1.5f) {
      const float sideways = std::abs(sample.velocity[0] * std::cos(sample.heading) +
                                      sample.velocity[1] * std::sin(sample.heading));
      rearSlip = std::clamp((sideways / speed - .08f) / .55f, 0.f, .65f);
    }
    const float speedScale = std::clamp((speed - 1.5f) / 5.f, 0.f, 1.f);
    float lockupOut = 0.f;
    if (sample.hasWheels && sample.brake > 0.12f && speed > 4.f) {
      const float brakeWeight = std::clamp((sample.brake - 0.12f) / 0.55f, 0.f, 1.f);
      const float lockSpeedWeight = std::clamp((speed - 4.f) / 8.f, 0.f, 1.f);
      lockup = frontLockRaw * brakeWeight * lockSpeedWeight;
      const float absPulse = 0.72f + 0.28f * std::sin(float(sample.time) * 0.113f);
      lockupOut = lockup * absPulse;
    } else {
      lockup = 0.f;
    }
    const float slip = (lockup > 0.f ? rearSlip : std::max(rearSlip, frontSlip)) * speedScale;
    rearSlipLevel = rearSlip * speedScale;
    slipLevel = std::max(slip, lockup);
    if (received != lastPacket) {
      const auto elapsed = sample.time - previous.time;
      if (lastPacket && sample.hasWheels == previous.hasWheels &&
          elapsed >= 4 && elapsed <= 150 &&
          received - lastPacket < rumbleTimeout) {
        const float dt = elapsed * .001f;
        float suspensionSpeed = 0;
        for (std::size_t i = 0; i < sample.wheels.size(); ++i) {
          if (sample.wheels[i].touching && previous.wheels[i].touching)
            suspensionSpeed = std::max(suspensionSpeed, std::abs(
                sample.wheels[i].deflection - previous.wheels[i].deflection) / dt);
        }
        const float bump = sample.hasWheels
            ? std::clamp((suspensionSpeed - .12f) * .48f, 0.f, .60f)
            : std::clamp((std::abs(sample.acceleration[2]) - 2.5f) / 22.f, 0.f, .55f);
        road = std::max(road - 6.f * dt, bump * std::clamp((speed - 2.f) / 6.f, 0.f, 1.f));
        const float acceleration = std::hypot(sample.acceleration[0], sample.acceleration[1]);
        impact = std::max(impact - 4.5f * dt,
                          std::clamp((acceleration - 24.f) / 45.f, 0.f, 1.f));
        shift = std::max(0.f, shift - 4.f * dt);
        if (speed > 3.f && sample.gear >= 2 && sample.gear != previous.gear)
          shift = .36f;
      } else {
        road = impact = shift = 0;
      }
      previous = sample;
      lastPacket = received;
    }
    const float engineScale = mode == RumbleMode::GripAndBrake ? 0.0f
        : mode == RumbleMode::Full ? 1.35f : 1.0f;
    const float roadScale = mode == RumbleMode::GripAndBrake ? 0.85f
        : mode == RumbleMode::Full ? 1.30f : 1.0f;
    const float slipScale = mode == RumbleMode::Balanced ? 1.0f : 1.15f;
    const float lockupScale = mode == RumbleMode::GripAndBrake ? 1.25f
        : mode == RumbleMode::Full ? 1.15f : 1.0f;
    const float shiftScale = mode == RumbleMode::GripAndBrake ? 0.60f
        : mode == RumbleMode::Full ? 1.25f : 1.0f;
    constexpr float impactScale = 1.0f;
    const float leftRaw = engineScale * engine + .35f * roadScale * road +
                          impactScale * impact + shiftScale * shift +
                          .72f * lockupScale * lockupOut;
    const float rightRaw = .38f * engineScale * engine + roadScale * road +
                           .75f * slipScale * slip + .45f * impactScale * impact +
                           .55f * shiftScale * shift +
                           .55f * lockupScale * lockupOut;
    return motorLevels(shapeDrivingMotor(leftRaw), shapeDrivingMotor(rightRaw), strength);
  }
};

struct TriggerHaptics {
  std::uint16_t left = 0, right = 0;
  float leftForce = 0.f, rightForce = 0.f;
  bool leftPulse = false;
};

inline TriggerHaptics computeTriggerHaptics(float lockup, float rearSlip, int strength) {
  const float gain = std::clamp(strength, 0, 100) / 100.f;
  if (gain <= 0.f)
    return {};
  const float lf = std::clamp(lockup * gain, 0.f, 1.f);
  const float rf = std::clamp(rearSlip * 0.85f * gain, 0.f, 1.f);
  return {
      lf < rumbleMotorFloor ? std::uint16_t(0) : std::uint16_t(std::lround(lf * 65535.f)),
      rf < rumbleMotorFloor ? std::uint16_t(0) : std::uint16_t(std::lround(rf * 65535.f)),
      lf,
      rf,
      lockup > 0.12f,
  };
}

inline bool shouldKeepRumbleLeaseAlive(MotorLevels levels, const TriggerHaptics &trig) {
  return levels.left != 0 || levels.right != 0 ||
         trig.left != 0 || trig.right != 0 ||
         trig.leftForce > 0.05f || trig.rightForce > 0.05f;
}

struct LedColor {
  std::uint8_t r = 0, g = 0, b = 0;
  bool operator==(const LedColor &other) const {
    return r == other.r && g == other.g && b == other.b;
  }
  bool operator!=(const LedColor &other) const { return !(*this == other); }
};

inline LedColor computeGamepadLed(bool enabled, bool onTrack, std::uint32_t showLights,
                                  float engineSpeed, bool frontBrakeLockup,
                                  float redlineRadPerSec = 785.f) {
  if (!enabled)
    return {0, 0, 0};
  if (!onTrack)
    return {0, 48, 42};
  if (frontBrakeLockup)
    return {255, 24, 24};
  if (showLights & (1u << 3)) // DL_PITSPEED
    return {24, 110, 255};
  if (showLights & 1u) // DL_SHIFT
    return {255, 0, 48};
  if (engineSpeed > std::max(300.f, redlineRadPerSec * 0.78f))
    return {255, 165, 0};
  return {16, 140, 110};
}

inline std::array<std::uint8_t, 47> buildDualSenseTriggerEffect(float leftForce, bool leftPulse,
                                                                float rightForce) {
  std::array<std::uint8_t, 47> effect{};
  effect[0] = 0x04 | 0x08; // Enable right + left adaptive trigger updates.
  const auto fillContinuous = [](std::uint8_t *dst, float force) {
    if (force <= 0.05f) {
      dst[0] = 0x00;
      return;
    }
    dst[0] = 0x01; // Continuous resistance
    dst[1] = 0x18; // Start zone
    dst[2] = std::uint8_t(std::clamp(std::lround(force * 255.f), 16l, 255l));
  };
  fillContinuous(&effect[10], rightForce);
  if (leftForce <= 0.05f) {
    effect[21] = 0x00;
  } else if (leftPulse) {
    effect[21] = 0x06; // Vibration pulse for front brake lockup (ABS)
    effect[22] = 0x10;
    effect[23] = std::uint8_t(std::clamp(std::lround(leftForce * 220.f), 24l, 220l));
    effect[24] = 24;
  } else {
    fillContinuous(&effect[21], leftForce);
  }
  return effect;
}
} // namespace pad
