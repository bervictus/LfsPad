#include "runtime_internal.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace pad {
DrivingRuntime drivingState;

void updateDrivingAssistAndRumble(
    const SimState &sim, const ControllerPoll &ctrl, RaceSession session,
    bool onOptionsScreen, bool foreground, bool onTrack, bool menu,
    bool playingReplay, bool recoveryConsumesConfirm, bool menuPressed,
    bool lostAssignmentFocus, bool contextChanged, unsigned draining,
    bool wantTelemetryHud, float dt, double time, ULONGLONG tick,
    bool &assistDrivingOut, bool &rumbleDrivingOut) {
  const auto &pad = ctrl.state.Gamepad;
  const bool localDriving = foreground && onTrack && !menu && !settings && !keyboard &&
      !gameTextEntry && !playingReplay && !recoveryConsumesConfirm &&
      !menuPressed && !lostAssignmentFocus &&
      !(sim.flags & (2 | 4 | 8 | 16 | 256 | 32768)) &&
      sim.localPlayer && sim.localPlayer == sim.viewedPlayer;
  const bool canRumbleWhileDriving = localDriving && cfg.rumbleStrength;
  const bool steeringAllowed = localDriving && ctrl.singlePad && !(draining & leftStickMask);
  const bool assistDriving = steeringAllowed && cfg.steeringHelp != SteeringHelp::Off;
  if (!steeringAllowed || contextChanged)
    drivingState.steeringArmed = false;
  const int armThreshold = std::max(1024, int(std::lround(cfg.steeringDeadzone * 32767.f)));
  if (steeringAllowed && std::abs(int(pad.sThumbLX)) <= armThreshold)
    drivingState.steeringArmed = true;

  ControllerId rumbleController = -1;
  if (canRumbleWhileDriving) {
    if (ctrl.connected)
      rumbleController = inputSlot < 0 && ctrl.padCount > 1
          ? automaticRumbleController(activeSlot, drivingState.lastRumbleController, cfg.deadzone)
          : activeSlot;
    else if (inputSlot < 0 && ctrl.padCount == 0)
      rumbleController = soleUnmappedController();
    drivingState.lastRumbleController = rumbleController;
  }
  if (localDriving)
    pollDrivingShortcutEffects(time);
  const bool rumbleDriving = rumbleController >= 0;
  const bool trackIndicators =
      localDriving && cfg.drivingShortcutsMode != DrivingShortcutMode::Off;
  const bool needTelemetry = rumbleDriving || assistDriving || wantTelemetryHud ||
                             trackIndicators ||
                             (localDriving && (cfg.brakeAssist || cfg.triggerFeedback || cfg.gamepadLed));
  const auto inSimTelemetry = pollInSimCarTelemetry(needTelemetry);
  static unsigned indicatorPlayer = 0, indicatorGeneration = 0;
  if (!sim.known || !onTrack || !sim.localPlayer ||
      indicatorPlayer != sim.localPlayer ||
      indicatorGeneration != sim.localPlayerGeneration) {
    resetDrivingShortcutRuntime();
    indicatorPlayer = sim.localPlayer;
    indicatorGeneration = sim.localPlayerGeneration;
  } else if (localDriving && inSimTelemetry.fresh(tick)) {
    observeDrivingLights(inSimTelemetry.sample.showLights, time);
  }
  auto outSimTelemetry = needTelemetry ? drivingTelemetry() : DrivingTelemetry{};
  const unsigned currentOwner = localDriving ? sim.localPlayer : 0;
  if (currentOwner != drivingState.telemetryOwner) {
    drivingState.telemetryOwner = currentOwner;
    drivingState.ownDrivingStarted = tick;
  }
  // OutSim follows the camera in single player. Wait for a new sample when
  // returning to our own car so we never steer using another driver's data.
  if (outSimTelemetry.received <= drivingState.ownDrivingStarted)
    outSimTelemetry = {};
  const auto telemetry = selectDrivingTelemetry(outSimTelemetry, inSimTelemetry, tick);
  const bool fresh = telemetry.fresh(tick);
  const std::string activeCar = sim.carCode[0] ? std::string(sim.carCode.data()) : std::string{};
  if (drivingState.steeringPlayer != sim.localPlayer ||
      drivingState.steeringGeneration != sim.localPlayerGeneration ||
      drivingState.steeringCarCode != activeCar ||
      (sim.known && sim.mode == 3) || session == RaceSession::Outside ||
      onOptionsScreen || ctrl.oldSlot != activeSlot ||
      !ctrl.connected || cfg.steeringHelp == SteeringHelp::Off) {
    drivingState.steeringHelp = {};
    drivingState.steeringPlayer = sim.localPlayer;
    drivingState.steeringGeneration = sim.localPlayerGeneration;
    drivingState.steeringCarCode = activeCar;
  }
  const auto input = (assistDriving || wantTelemetryHud)
      ? drivingInputSample(tick - std::min<ULONGLONG>(tick, 80))
      : DrivingInputSample{};
  const bool validSteeringSample = input.steeringAvailable && !input.axesFiltered;
  const double axis = validSteeringSample ? input.rawSteering : 0.;
  const double sentAxis = validSteeringSample ? input.steering : 0.;
  const auto curve = drivingState.steeringArmed ? cfg.steeringCurve : SteeringCurve::Linear;
  if (!assistDriving)
    drivingState.steeringHelp.suspend();
  const auto response = assistDriving
      ? drivingState.steeringHelp.update(cfg.steeringHelp, curve, telemetry.sample,
                                         fresh, axis, dt, sentAxis, carWheelbase(activeCar))
      : SteeringResponse{curve};
  const auto steering = steeringAllowed && GetForegroundWindow() == window
      ? steeringRequest(response, !ctrl.native, ctrl.nativeVidPid) : 0;
  const unsigned steerDzPermille =
      unsigned(std::clamp(std::lround(cfg.steeringDeadzone * float(fullSteering)), 0l, 250l));
  const auto dzRequest = steeringAllowed && GetForegroundWindow() == window
      ? steeringDeadzoneRequest(steerDzPermille, !ctrl.native, ctrl.nativeVidPid) : 0;
  const auto previousSteering = steeringAssist.exchange(steering);
  steeringDeadzone.store(dzRequest);
  const bool pedalAllowed = localDriving && ctrl.singlePad && GetForegroundWindow() == window;
  float frontSlipMax = 0.f;
  if (fresh && telemetry.sample.hasWheels) {
    for (int w = 2; w < 4; ++w)
      if (telemetry.sample.wheels[w].touching)
        frontSlipMax = std::max(frontSlipMax,
                                std::clamp((telemetry.sample.wheels[w].slip - 38.f) / 217.f, 0.f, 1.f));
  }
  const float speedMps = fresh
      ? std::hypot(telemetry.sample.velocity[0], telemetry.sample.velocity[1]) : 0.f;
  const unsigned brakeCap = drivingState.softAbs.update(
      pedalAllowed && cfg.brakeAssist, fresh && telemetry.sample.hasWheels,
      fresh ? telemetry.sample.brake : 0.f, frontSlipMax, speedMps, dt);
  const PedalResponse pedalResp{
      cfg.throttleCurve, cfg.brakeCurve,
      unsigned(std::clamp(std::lround(cfg.triggerDeadzone * 1000.f), 0l, 150l)),
      brakeCap};
  pedalConfig.store(pedalAllowed ? pedalConfigRequest(pedalResp, !ctrl.native, ctrl.nativeVidPid) : 0ull);

  if (cfg.diagnostics && (previousSteering & 3) != (steering & 3))
    log("Driving steering curve: %u", unsigned(steering & 3));
  if (cfg.diagnostics) {
    static SteeringHelp reportedMode = SteeringHelp::Off;
    static bool reportedFresh = false;
    static int reportedPolarity = 0;
    const auto mode = assistDriving ? cfg.steeringHelp : SteeringHelp::Off;
    if (mode != reportedMode || (assistDriving &&
        (reportedFresh != fresh || reportedPolarity != drivingState.steeringHelp.polarity))) {
      log("Steering assist: mode=%u range=%.1f%% rack=%.2f+%.2f source=%s polarity=%d",
          unsigned(mode), response.limit / 10., drivingState.steeringHelp.rackA,
          drivingState.steeringHelp.rackB,
          assistDriving && fresh ? (telemetry.sample.hasWheels ? "OutSim" : "InSim") : "none",
          drivingState.steeringHelp.polarity);
      reportedMode = mode;
    }
    reportedFresh = fresh;
    reportedPolarity = drivingState.steeringHelp.polarity;
  }
  MotorLevels activeMotors{};
  if (rumbleDriving) {
    const bool wheelTelemetry = telemetry.sample.hasWheels;
    if (cfg.diagnostics && fresh &&
        (!drivingState.hadTelemetry || wheelTelemetry != drivingState.hadWheelTelemetry))
      log("Rumble telemetry: %s local=%u viewed=%u engine=%.1f gear=%u",
          wheelTelemetry ? "OutSim" : "InSim", sim.localPlayer, sim.viewedPlayer,
          telemetry.sample.engineSpeed, telemetry.sample.gear);
    drivingState.hadTelemetry = fresh;
    drivingState.hadWheelTelemetry = wheelTelemetry;
    activeMotors = drivingState.rumble.update(telemetry.sample, telemetry.received, tick,
                                              cfg.rumbleStrength, cfg.rumbleMode);
    const bool wantTriggerFeedback =
        cfg.triggerFeedback && foreground && GetForegroundWindow() == window;
    const auto trig = wantTriggerFeedback
        ? computeTriggerHaptics(drivingState.rumble.lockup, drivingState.rumble.rearSlipLevel,
                                cfg.rumbleStrength)
        : TriggerHaptics{};
    const bool keepTriggersAlive =
        wantTriggerFeedback && shouldKeepRumbleLeaseAlive({}, trig);
    driveMotors(rumbleController, activeMotors, window, cfg.diagnostics, keepTriggersAlive);
    if (wantTriggerFeedback) {
      bool oldCleared = true;
      if (drivingState.triggerFeedbackActive &&
          drivingState.lastTriggerController >= 0 &&
          drivingState.lastTriggerController != rumbleController) {
        oldCleared = setControllerTriggerFeedback(
            drivingState.lastTriggerController, 0, 0, 0, 0, 0.f, false, 0.f);
      }
      if (oldCleared) {
        setControllerTriggerFeedback(rumbleController, activeMotors.left, activeMotors.right,
                                     trig.left, trig.right, trig.leftForce, trig.leftPulse,
                                     trig.rightForce);
        drivingState.lastTriggerController = rumbleController;
        drivingState.triggerFeedbackActive = true;
      }
    } else if (drivingState.triggerFeedbackActive) {
      bool cleared = true;
      if (drivingState.lastTriggerController >= 0) {
        const bool sameSlot = drivingState.lastTriggerController == rumbleController;
        cleared = setControllerTriggerFeedback(drivingState.lastTriggerController,
                                               sameSlot ? activeMotors.left : 0,
                                               sameSlot ? activeMotors.right : 0,
                                               0, 0, 0.f, false, 0.f);
      }
      if (cleared) {
        drivingState.lastTriggerController = -1;
        drivingState.triggerFeedbackActive = false;
      }
    }
  } else {
    drivingState.rumble = {};
    drivingState.hadTelemetry = false;
    if (drivingState.triggerFeedbackActive) {
      bool cleared = true;
      if (drivingState.lastTriggerController >= 0)
        cleared = setControllerTriggerFeedback(
            drivingState.lastTriggerController, 0, 0, 0, 0, 0.f, false, 0.f);
      if (cleared) {
        drivingState.lastTriggerController = -1;
        drivingState.triggerFeedbackActive = false;
      }
    }
    const bool preview = foreground && !lostAssignmentFocus && settings &&
        cfg.rumbleStrength && drivingState.rumblePreviewSlot >= 0 &&
        time < drivingState.rumblePreviewUntil;
    XINPUT_STATE candidate{};
    if (preview && readController(drivingState.rumblePreviewSlot, candidate) == ERROR_SUCCESS) {
      const bool secondPulse = drivingState.rumblePreviewUntil - time <= .21;
      const auto result = driveMotors(drivingState.rumblePreviewSlot,
          secondPulse ? motorLevels(0, 1, cfg.rumbleStrength)
                      : motorLevels(1, 0, cfg.rumbleStrength),
          window, cfg.diagnostics);
      if (result != ERROR_BUSY)
        vibrationPreviewResult = result;
    } else {
      drivingState.rumblePreviewUntil = 0;
      stopMotors();
    }
  }
  DrivingHudSnapshot hud{};
  hud.freshTelemetry = fresh;
  hud.hasWheels = fresh && telemetry.sample.hasWheels;
  hud.assistActive = assistDriving && response.active();
  hud.assistMode = cfg.steeringHelp;
  hud.lockLimit = float(response.limit) / float(fullSteering);
  hud.correction = float(response.correction) / float(fullSteering);
  hud.sentSteering = validSteeringSample ? float(sentAxis) : 0.f;
  for (std::size_t i = 0; i < 4; ++i) {
    hud.wheelTouching[i] = hud.hasWheels && telemetry.sample.wheels[i].touching;
    hud.wheelSlip[i] = hud.hasWheels
        ? std::clamp((telemetry.sample.wheels[i].slip - 38.f) / 217.f, 0.f, 1.f)
        : 0.f;
  }
  hud.frontBrakeLockup = rumbleDriving
      ? (drivingState.rumble.lockup > 0.08f)
      : (hud.hasWheels && telemetry.sample.brake > 0.12f &&
         ((telemetry.sample.wheels[2].touching && telemetry.sample.wheels[2].slip > 70) ||
          (telemetry.sample.wheels[3].touching && telemetry.sample.wheels[3].slip > 70)));
  hud.rumbleLeft = activeMotors.left / 65535.f;
  hud.rumbleRight = activeMotors.right / 65535.f;
  if (activeCar != drivingState.redlineCarCode) {
    drivingState.redlineCarCode = activeCar;
    drivingState.observedRedline = float(carRedlineRadPerSec(activeCar));
  }
  if (fresh && telemetry.sample.engineSpeed > drivingState.observedRedline)
    drivingState.observedRedline = std::min(telemetry.sample.engineSpeed, 2600.f);
  hud.gear = fresh ? telemetry.sample.gear : 1;
  hud.rpmNormalized = fresh
      ? normalizedRpm(telemetry.sample.engineSpeed, drivingState.observedRedline)
      : 0.f;
  const std::uint32_t liveLights = inSimTelemetry.fresh(tick) ? inSimTelemetry.sample.showLights : 0u;
  hud.shiftLight = fresh && ((liveLights & 1u) != 0);
  hud.pitLimiter = fresh && ((liveLights & dlPitSpeed) != 0);
  hud.softAbsActive = drivingState.softAbs.active;
  hud.carCode = sim.carCode;
  if (ctrl.connected && isNativeController(activeSlot)) {
    const auto led = computeGamepadLed(
        cfg.gamepadLed && foreground, localDriving && fresh, liveLights,
        fresh ? telemetry.sample.engineSpeed : 0.f,
        hud.frontBrakeLockup || drivingState.softAbs.active,
        drivingState.observedRedline);
    setControllerLed(activeSlot, led.r, led.g, led.b);
  }
  drivingState.hudSnapshot = hud;
  assistDrivingOut = assistDriving;
  rumbleDrivingOut = rumbleDriving;
}
} // namespace pad
