#pragma once
#include "controller_axes.hpp"
#include "rumble.hpp"
#include <cmath>

namespace pad {
inline double steeringBlend(double value, double start, double end) {
  const double t = std::clamp((value - start) / (end - start), 0., 1.);
  return t * t * (3. - 2. * t);
}

// Ackermann bicycle kinematics + peak tyre slip angle (adaptive observedLatAccel captures downforce).
// Returns the physical front-wheel steer target (radians) needed for full cornering grip.
inline double targetWheelAngleForMode(double forwardSpeed, double peakLatAccel,
                                      SteeringHelp mode, double wheelbase = 2.65) {
  const double peakSlip = mode == SteeringHelp::Strong ? 0.115
      : mode == SteeringHelp::Drift ? 0.240 : 0.155;
  const double wb = std::clamp(wheelbase, 1.2, 4.0);
  const double v = std::max(forwardSpeed, 1.0);
  return std::atan((wb * peakLatAccel) / (v * v)) + peakSlip;
}

inline double targetWheelAngle(double forwardSpeed, double peakLatAccel, bool strong,
                               double wheelbase = 2.65) {
  return targetWheelAngleForMode(forwardSpeed, peakLatAccel,
                                 strong ? SteeringHelp::Strong : SteeringHelp::Balanced,
                                 wheelbase);
}

// Solves a * u + b * u^3 = deltaTarget for u in [0, 1].
inline double solveCubicSteeringAxis(double deltaTarget, double a, double b) {
  if (deltaTarget <= 0.)
    return 0.;
  if (deltaTarget >= a + b)
    return 1.;
  double u = std::clamp(std::sqrt(deltaTarget / std::max(a + b, 1e-6)), 0.05, 1.0);
  for (int i = 0; i < 8; ++i) {
    const double f = a * u + b * u * u * u - deltaTarget;
    const double df = a + 3.0 * b * u * u;
    u = std::clamp(u - f / std::max(df, 1e-6), 0.0, 1.0);
  }
  return u;
}

struct SteeringHelpState {
  static constexpr double defaultRackLock = 0.56;
  double limit = 1., correction = 0., softening = 0.;
  double rackA = defaultRackLock, rackB = 0.;
  double rlsS00 = 0., rlsS01 = 0., rlsS11 = 0., rlsY0 = 0., rlsY1 = 0.;
  double prevSentAxis = 0.;
  bool hasPrevSent = false;
  double observedLatAccel = 0.;
  int polarity = 0;
  double turnTime = 0.;
  int turnEvidence = 0, learnedLeft = 0, learnedRight = 0;

  double rackGain() const { return rackA + rackB; }

  void suspend() {
    limit = 1.;
    correction = 0.;
    softening = 0.;
    turnTime = 0.;
    turnEvidence = 0;
    prevSentAxis = 0.;
    hasPrevSent = false;
  }

  void observeRack(double sentAxis, double deltaSigned, double seconds) {
    const bool steady = hasPrevSent && std::abs(sentAxis - prevSentAxis) <= 0.04 &&
                        sentAxis * prevSentAxis > 0.;
    prevSentAxis = sentAxis;
    hasPrevSent = true;
    const double u = std::abs(sentAxis);
    const double d = std::abs(deltaSigned);
    if (!steady || seconds <= 0. || u < 0.10 || d < 0.008)
      return;
    if (polarity && sentAxis * deltaSigned * polarity > 0.)
      return;
    const double y = d / u;
    if (y > 1.8)
      return;
    const double u2 = u * u;
    const double decay = std::exp(-seconds / 8.0);
    const double w = seconds / 0.12;
    rlsS00 = rlsS00 * decay + w;
    rlsS01 = rlsS01 * decay + w * u2;
    rlsS11 = rlsS11 * decay + w * u2 * u2;
    rlsY0 = rlsY0 * decay + w * y;
    rlsY1 = rlsY1 * decay + w * u2 * y;
    constexpr double wLock = 0.08, wCubic = 0.002;
    const double h00 = rlsS00 + wLock;
    const double h01 = rlsS01 + wLock;
    const double h11 = rlsS11 + wLock + wCubic;
    const double g0 = rlsY0 + wLock * defaultRackLock;
    const double g1 = rlsY1 + wLock * defaultRackLock;
    const double det = h00 * h11 - h01 * h01;
    double a = defaultRackLock, b = 0.;
    if (det > 1e-9) {
      a = (h11 * g0 - h01 * g1) / det;
      b = (-h01 * g0 + h00 * g1) / det;
    }
    if (b < 0.) {
      b = 0.;
      a = g0 / std::max(h00, 1e-6);
    }
    if (a < 0.02) {
      a = 0.02;
      b = std::max(0., (g1 - a * h01) / std::max(h11, 1e-6));
    }
    const double total = a + b;
    if (total < 0.22) {
      const double scale = 0.22 / std::max(total, 1e-6);
      a *= scale;
      b *= scale;
    } else if (total > 1.35) {
      const double scale = 1.35 / total;
      a *= scale;
      b *= scale;
    }
    rackA = a;
    rackB = b;
  }

  void learnPolarity(double axis, double turn, double seconds) {
    if (polarity)
      return;
    if (std::abs(axis) < .10 || !turn) {
      turnTime = 0.;
      turnEvidence = 0;
      return;
    }
    // LFS reports steering angle and yaw positive to the left. Require two directions to
    // agree before adding any countersteer, even if the axis is inverted.
    const int direction = axis > 0. ? 1 : -1;
    const int candidate = turn * axis < 0. ? 1 : -1;
    const int evidence = direction == 1 ? candidate : 2 * candidate;
    if (turnEvidence != evidence) {
      turnEvidence = evidence;
      turnTime = 0.;
    }
    turnTime += seconds;
    if (turnTime >= .16) {
      (direction == 1 ? learnedRight : learnedLeft) = candidate;
      if (learnedLeft == learnedRight)
        polarity = candidate;
    }
  }

  SteeringResponse update(SteeringHelp mode, SteeringCurve curve, const RumbleSample &car,
                          bool fresh, double axis, double seconds, double sentAxis = 0.,
                          double carWheelbase = 2.65) {
    if (mode == SteeringHelp::Off) {
      *this = {};
      return {curve};
    }
    seconds = std::clamp(seconds, 0., .05);
    const bool strong = mode == SteeringHelp::Strong;
    const bool drift = mode == SteeringHelp::Drift;
    const double cosH = std::cos(car.heading);
    const double sinH = std::sin(car.heading);
    const double forward = car.velocity[1] * cosH - car.velocity[0] * sinH;
    const double right = car.velocity[0] * cosH + car.velocity[1] * sinH;
    const double latAccel = std::abs(car.acceleration[0] * cosH + car.acceleration[1] * sinH);
    const bool movingForward = fresh && forward > 5.;
    const double slide = movingForward ? std::atan2(right, forward) : 0.;
    if (fresh && car.hasSteeringAngle)
      learnPolarity(axis, std::abs(car.steeringAngle) >= .015 ? car.steeringAngle : 0., seconds);
    else
      learnPolarity(axis, movingForward && std::abs(slide) < .08 && std::abs(car.yawRate) >= .05
                             ? car.yawRate : 0., seconds);

    if (!fresh) {
      hasPrevSent = false;
    } else if (car.hasSteeringAngle) {
      observeRack(sentAxis, double(car.steeringAngle), seconds);
    } else if (car.hasWheels && car.wheels[2].touching && car.wheels[3].touching) {
      const double frontSteer = 0.5 * (double(car.wheels[2].steer) + double(car.wheels[3].steer));
      observeRack(sentAxis, frontSteer, seconds);
    } else {
      hasPrevSent = false;
    }

    const double baseLatAccel = strong ? 12.5 : drift ? 19.0 : 16.0;
    if (observedLatAccel < baseLatAccel)
      observedLatAccel = baseLatAccel;

    double targetLimit = 1., targetCorrection = 0., targetSoftening = 0.;
    if (movingForward) {
      const double cornerSpeed = steeringBlend(forward, 5., 14.);
      double axleSlip[2]{};
      double frontSlipAngle = 0.;
      bool axleContact[2]{};
      if (car.hasWheels) {
        // OutSim wheel order is rear left/right followed by front left/right.
        for (unsigned wheel = 0; wheel < car.wheels.size(); ++wheel) {
          const auto &tyre = car.wheels[wheel];
          if (!tyre.touching)
            continue;
          const unsigned axle = wheel / 2;
          axleContact[axle] = true;
          const double slipAngle = std::atan(std::abs(double(tyre.tanSlipAngle)));
          const double slipWeight = steeringBlend(tyre.slip, 165., 250.);
          if (axle == 1)
            frontSlipAngle = std::max(frontSlipAngle, slipAngle * slipWeight);
          const double turningSlip = steeringBlend(std::abs(tyre.tanSlipAngle), .09, .30);
          axleSlip[axle] = std::max(axleSlip[axle], turningSlip * slipWeight);
        }
      }
      if (!car.hasWheels || axleContact[0] || axleContact[1]) {
        const double gripTarget = std::clamp(latAccel * 1.15, baseLatAccel, 45.0);
        if (gripTarget > observedLatAccel)
          observedLatAccel += (1. - std::exp(-seconds / .25)) * (gripTarget - observedLatAccel);
        else
          observedLatAccel += (1. - std::exp(-seconds / 25.0)) * (baseLatAccel - observedLatAccel);
      }

      const double peakLatAccel = std::max(baseLatAccel, observedLatAccel);
      const double peakSlip = strong ? .115 : drift ? .240 : .155;
      double targetAngle = targetWheelAngleForMode(forward, peakLatAccel, mode, carWheelbase);
      const double kinematicAngle = targetAngle - peakSlip;
      if (car.hasWheels) {
        const double excessSlip = std::max(0., frontSlipAngle - peakSlip);
        const double scrubGain = strong ? .55 : drift ? .15 : .40;
        targetAngle = std::max(kinematicAngle + .055, targetAngle - scrubGain * excessSlip);
      }
      targetLimit = std::clamp(solveCubicSteeringAxis(targetAngle, rackA, rackB),
                               strong ? .14 : drift ? .42 : .18, 1.);
      const double rackLinearity = rackA / std::max(rackA + rackB, 1e-6);
      targetSoftening = steeringBlend(forward, 5., 23.) * (strong ? .16 : drift ? .05 : .10) * rackLinearity;

      if (polarity && (!car.hasWheels || axleContact[0] || axleContact[1])) {
        const double angle = std::abs(slide);
        const double rearSlide = axleSlip[0] * steeringBlend(axleSlip[0] - axleSlip[1], .04, .30);
        const double yawIntoSlide = std::copysign(1., slide) * car.yawRate;
        // Keep steering toward the direction of travel while a slide remains.
        // Turn rate adds urgency as it grows and damps the correction as it recovers.
        const double predicted = angle + .10 * std::clamp(yawIntoSlide, -1.5, 1.5);
        const double threshold = .10 - .045 * rearSlide;
        const double csGain = strong ? 1.95 : drift ? 2.15 : 1.55;
        const double csCap = strong ? .42 : drift ? .50 : .32;
        const double amount = std::clamp((predicted - threshold) * csGain, 0., csCap);
        const double stableSlide = drift
            ? steeringBlend(angle, .04, .10) * (1. - steeringBlend(angle, 1.15, 1.55))
            : steeringBlend(angle, .045, .10) * (1. - steeringBlend(angle, .80, 1.25));
        const double recovery = drift
            ? 1. - .50 * steeringBlend(-yawIntoSlide, 0., .9)
            : 1. - .65 * steeringBlend(-yawIntoSlide, 0., .8);
        const double rawCorrection = amount * cornerSpeed * stableSlide * recovery;
        const double axisCorrection = std::min(
            solveCubicSteeringAxis(rawCorrection * defaultRackLock, rackA, rackB), 0.50);
        targetCorrection = polarity * std::copysign(axisCorrection, slide);
      }
    }
    if (fresh && !movingForward) {
      // Parking and reversing get full lock immediately.
      limit = 1.;
      correction = 0.;
      softening = 0.;
    } else {
      const double correctionRate = drift ? 4.2 : 3.0;
      limit += std::clamp(targetLimit - limit, -2. * seconds, 2.5 * seconds);
      correction += std::clamp(targetCorrection - correction,
                               -correctionRate * seconds, correctionRate * seconds);
      softening += std::clamp(targetSoftening - softening, -1.25 * seconds, 1.25 * seconds);
    }
    return {curve, unsigned(std::lround(limit * fullSteering)),
            int(std::lround(correction * fullSteering)), unsigned(std::lround(softening * fullSteering))};
  }
};
} // namespace pad
