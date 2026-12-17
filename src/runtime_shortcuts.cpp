#include "runtime_internal.hpp"
#include <algorithm>
#include <cmath>

namespace pad {
QuickHubRuntime quickState;

void updateQuickHubAndDrivingShortcuts(
    const SimState &sim, const ReplayState &replay, const ControllerPoll &ctrl,
    const FrameInputs &in, bool foreground, bool menu, bool playingReplay,
    bool recoveryConsumesConfirm, bool contextChanged, double time,
    float quickX, float quickY, bool secondaryModHeld, unsigned &quickHubCapture,
    unsigned &quickFilter, bool &quickAllowedOut, bool &onTrackBaseOut) {
  (void)ctrl;
  const bool onTrackBase = isOnTrackBase(
      foreground, menu, playingReplay, recoveryConsumesConfirm,
      sim.known, replay.active, sim.flags, sim.mode,
      ctrl.connected, ctrl.singlePad, cfg.diagnostics);
  onTrackBaseOut = onTrackBase;
  const bool quickButtonSupported = isQuickButtonSupported(
      ctrl.native, knownPlayStationButtonLayout(ctrl.nativeVidPid));
  const auto quickMask = quickMasks[cfg.quickButton];
  const auto secondaryMask = secondaryModMasks[cfg.secondaryModifier];
  const bool drivingShortcutAllowed =
      onTrackBase && cfg.drivingShortcutsMode != DrivingShortcutMode::Off;
  const bool quickSharedWithSecondary = secondaryMask != 0 && quickMask == secondaryMask;
  const bool quickChordAllowed = onTrackBase && quickButtonSupported && cfg.quickButton &&
      quickMask != binding(Menu) && drivingShortcutAllowed;
  const bool quickHubAllowed = onTrackBase && quickButtonSupported && cfg.quickButton &&
      quickMask != binding(Menu) && !quickSharedWithSecondary;
  const bool quickAllowed = quickChordAllowed || quickHubAllowed;
  const bool modConflict = !quickState.open && secondaryModHeld && cfg.quickButton > 0 && !quickSharedWithSecondary;
  unsigned closedButtons = 0;
  if (!onTrackBase)
    clearDrivingToast();
  if (!quickAllowed || contextChanged || in.menuPressed) {
    quickState.heldAt = 0;
    quickState.open = quickState.sticky = quickState.stickArmed = false;
#ifdef LFSPAD_DEV_DIAGNOSTICS
    quickState.diagnosticQuick = false;
#endif
    if (!quickAllowed)
      quickState.chordConsumed = false;
#ifdef LFSPAD_DEV_DIAGNOSTICS
  } else if (in.diagnostic & (1 << 14)) {
    quickState.open = quickState.diagnosticQuick = !quickState.diagnosticQuick;
    quickState.sticky = false;
    quickState.action = QuickAction::None;
    quickState.stickArmed = true;
    quickState.stickNavArmed = true;
    if (quickState.open)
      quickState.hub.reset();
  } else if (quickState.diagnosticQuick) {
    if (cfg.drivingShortcutsMode != DrivingShortcutMode::Off &&
        ((in.pressed & (XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER)) ||
         (in.diagnostic & ((1u << 10) | (1u << 11))))) {
      const bool next = (in.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) || (in.diagnostic & (1u << 11));
      quickState.hub.switchTab(next ? 1 : -1);
    }
    if (quickState.hub.tab == 0) {
      if (in.nav[0]) quickState.action = QuickAction::Camera;
      if (in.nav[2]) quickState.action = QuickAction::Mirror;
      if (in.nav[3]) quickState.action = QuickAction::Pit;
      if (in.confirm || in.back) {
        if (in.confirm && !in.back)
          applyQuickAction(quickState.action);
        quickState.open = quickState.diagnosticQuick = false;
      }
    } else {
      if (in.nav[0] != in.nav[1])
        quickState.hub.moveRow(in.nav[0] ? -1 : 1);
      if (in.confirm)
        executeDrivingShortcut(quickState.hub.activeShortcutIndex(), time);
      if (in.back)
        quickState.open = quickState.diagnosticQuick = false;
    }
#endif
  } else if (quickState.sticky) {
    const bool stickyCloseByQuick =
        quickMask != XINPUT_GAMEPAD_A &&
        !(cfg.drivingShortcutsMode != DrivingShortcutMode::Off &&
          (quickMask == XINPUT_GAMEPAD_LEFT_SHOULDER ||
           quickMask == XINPUT_GAMEPAD_RIGHT_SHOULDER)) &&
        (in.pressed & quickMask);
    if ((in.pressed & XINPUT_GAMEPAD_B) || stickyCloseByQuick) {
      if (in.pressed & XINPUT_GAMEPAD_B)
        closedButtons |= (1u << 1);
      if (stickyCloseByQuick)
        closedButtons |= quickDirectInputBits[cfg.quickButton];
      quickState.open = quickState.sticky = false;
      quickState.chordConsumed = (in.buttons & quickMask) != 0;
      quickState.heldAt = quickState.chordConsumed ? time : 0;
    } else {
      if (cfg.drivingShortcutsMode != DrivingShortcutMode::Off) {
        if (in.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER)
          quickState.hub.switchTab(-1);
        if (in.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER)
          quickState.hub.switchTab(1);
      }
      if (quickState.hub.tab == 0) {
        if (quickX == 0 && quickY == 0)
          quickState.stickArmed = true;
        if (quickState.stickArmed)
          quickState.action = quickDirection(quickX, quickY);
        if ((in.pressed & XINPUT_GAMEPAD_A) || in.diagnosticConfirm) {
          if (in.pressed & XINPUT_GAMEPAD_A)
            closedButtons |= (1u << 0);
          applyQuickAction(quickState.action);
          quickState.open = quickState.sticky = false;
          quickState.chordConsumed = (in.buttons & quickMask) != 0;
          quickState.heldAt = quickState.chordConsumed ? time : 0;
        }
      } else {
        if (std::abs(quickY) < .35f)
          quickState.stickNavArmed = true;
        const bool upHeld = ((in.buttons & XINPUT_GAMEPAD_DPAD_UP) != 0) ||
                            (quickState.stickNavArmed && quickY > .55f);
        const bool downHeld = ((in.buttons & XINPUT_GAMEPAD_DPAD_DOWN) != 0) ||
                              (quickState.stickNavArmed && quickY < -.55f);
        if (quickState.navRepeat[0].update(upHeld, time, true))
          quickState.hub.moveRow(-1);
        if (quickState.navRepeat[1].update(downHeld, time, true))
          quickState.hub.moveRow(1);
        if ((in.pressed & XINPUT_GAMEPAD_A) || in.diagnosticConfirm)
          executeDrivingShortcut(quickState.hub.activeShortcutIndex(), time);
      }
    }
  } else if (!modConflict && ((quickState.heldAt != 0 ? in.buttons : in.held) & quickMask)) {
    if (quickState.heldAt == 0) {
      quickState.heldAt = time;
      quickState.chordConsumed = false;
    }
    if (!quickState.sticky && (!quickState.open || quickState.hub.tab == 0)) {
      const auto dpadPressed = in.pressed & dpad;
      if (quickChordAllowed && dpadPressed) {
        const int sc = resolveDrivingShortcutTrigger(
            cfg.drivingShortcutsMode, cfg.drivingShortcuts, true, in.buttons & dpad, dpadPressed);
        if (sc >= 0) {
          executeDrivingShortcut(sc, time);
          quickState.chordConsumed = true;
          quickState.open = false;
          quickState.action = QuickAction::None;
        }
      }
      if (quickHubAllowed && !quickState.open && !quickState.chordConsumed &&
          time - quickState.heldAt >= .28) {
        quickState.open = true;
        quickState.drain = ctrl.connected;
        quickState.action = QuickAction::None;
        quickState.hub.reset();
        quickState.navRepeat[0] = {};
        quickState.navRepeat[1] = {};
        quickState.stickNavArmed = (quickY == 0);
      }
    }
    if (quickState.open) {
      if (cfg.drivingShortcutsMode != DrivingShortcutMode::Off) {
        if (in.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) {
          quickState.hub.switchTab(-1);
          quickState.sticky = quickState.hub.tab != 0;
        }
        if (in.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) {
          quickState.hub.switchTab(1);
          quickState.sticky = quickState.hub.tab != 0;
        }
      }
      if (quickState.hub.tab == 0) {
        if (quickX == 0 && quickY == 0)
          quickState.stickArmed = true;
        if (quickState.stickArmed)
          quickState.action = quickDirection(quickX, quickY);
      } else {
        if (std::abs(quickY) < .35f)
          quickState.stickNavArmed = true;
        const bool upHeld = ((in.buttons & XINPUT_GAMEPAD_DPAD_UP) != 0) ||
                            (quickState.stickNavArmed && quickY > .55f);
        const bool downHeld = ((in.buttons & XINPUT_GAMEPAD_DPAD_DOWN) != 0) ||
                              (quickState.stickNavArmed && quickY < -.55f);
        if (quickState.navRepeat[0].update(upHeld, time, true))
          quickState.hub.moveRow(-1);
        if (quickState.navRepeat[1].update(downHeld, time, true))
          quickState.hub.moveRow(1);
        if ((in.pressed & XINPUT_GAMEPAD_A) || in.diagnosticConfirm)
          executeDrivingShortcut(quickState.hub.activeShortcutIndex(), time);
        if (in.pressed & XINPUT_GAMEPAD_B) {
          closedButtons |= (1u << 1);
          quickState.open = quickState.sticky = false;
          quickState.chordConsumed = true;
        }
      }
    }
  } else {
    if (quickState.open && quickState.hub.tab == 0)
      applyQuickAction(quickState.action);
    quickState.heldAt = 0;
    quickState.open = quickState.sticky = quickState.stickArmed = quickState.chordConsumed = false;
  }
  if (!quickState.open && !quickState.sticky && quickState.heldAt == 0 && !quickState.chordConsumed &&
      drivingShortcutAllowed && !secondaryModHeld) {
    const auto dpadPressed = in.pressed & dpad;
    if (dpadPressed) {
      const int sc = resolveDrivingShortcutTrigger(
          cfg.drivingShortcutsMode, cfg.drivingShortcuts, false, in.buttons & dpad, dpadPressed);
      if (sc >= 0)
        executeDrivingShortcut(sc, time);
    }
  }
  if (!foreground || !ctrl.connected || ctrl.oldSlot != activeSlot ||
      (!quickState.open && quickX == 0 && quickY == 0))
    quickState.drain = false;
  const bool quickFilterDirectPov =
      (drivingShortcutAllowed &&
       drivingShortcutsUseDirectDpad(cfg.drivingShortcutsMode, cfg.drivingShortcuts)) ||
      quickState.heldAt != 0 || quickState.open || quickState.sticky || quickState.chordConsumed;
  quickHubCapture = closedButtons |
      (quickState.open ? ((1u << 0) | (1u << 1) | (1u << 4) | (1u << 5) | drivingPovMask) : 0u) |
      (quickFilterDirectPov ? drivingPovMask : 0u);

  quickFilter = (quickAllowed ? quickDirectInputBits[cfg.quickButton] : 0u) |
                (quickState.drain ? rightStickMask : 0u);
  quickAllowedOut = quickAllowed;
}
} // namespace pad
