#include "runtime_internal.hpp"
#include <algorithm>
#include <cmath>

namespace pad {
static bool sliderSavePending = false;
static double sliderSaveAt = 0.0;
static bool settingsTriggersArmed = false;
static Repeat triggerRepeat[2];

void resetSettingsTriggers() {
  settingsTriggersArmed = false;
  triggerRepeat[0] = {};
  triggerRepeat[1] = {};
}

bool isBindingSetting() {
  return settingsNav.view == SettingsView::Bindings &&
         settingsNav.column == SettingsColumn::Left;
}

void persistSettingsNow() {
  sliderSavePending = false;
  XINPUT_STATE candidate{};
  missingSlot = cfg.slot >= 0 &&
                readController(controllerForPreference(cfg.slot, activeSlot),
                               candidate) != ERROR_SUCCESS;
  if (missingSlot) {
    const int pendingSlot = cfg.slot;
    cfg.slot = inputSlot;
    settingsSaveFailed = !saveConfig();
    cfg.slot = pendingSlot;
    return;
  }
  settingsSaveFailed = !saveConfig();
  if (inputSlot != cfg.slot)
    activeSlot = -1;
  inputSlot = cfg.slot;
}

void scheduleSliderSave(double now) {
  sliderSavePending = true;
  sliderSaveAt = now + 0.25;
}

void flushPendingSliderSave(double now, bool force) {
  if (sliderSavePending && (force || now >= sliderSaveAt))
    persistSettingsNow();
}

void handleSettingsPageInput(const LfsBuildProfile *profile, const ControllerPoll &ctrl,
                             const FrameInputs &in, unsigned nativeAction, double time) {
  using namespace nativeOptions;
  (void)profile;
  float sliderVal = 0.f;
  if (takeSliderValue(0, sliderVal)) {
    cfg.deadzone = std::clamp(std::round(sliderVal) / 100.f, .1f, .45f);
    settingsNav.view = SettingsView::Main;
    settingsNav.column = SettingsColumn::Left;
    settingsNav.leftRow = deadzoneSetting;
    missingSlot = false;
    scheduleSliderSave(time);
  }
  if (takeSliderValue(1, sliderVal)) {
    cfg.cursorSpeed = std::clamp(std::round(sliderVal / 10.f) * 10.f, 200.f, 2400.f);
    settingsNav.view = SettingsView::Main;
    settingsNav.column = SettingsColumn::Left;
    settingsNav.leftRow = cursorSpeedSetting;
    missingSlot = false;
    scheduleSliderSave(time);
  }
  if (takeSliderValue(2, sliderVal)) {
    cfg.rumbleStrength = std::clamp(int(std::lround(sliderVal)), 0, 100);
    settingsNav.view = SettingsView::Main;
    settingsNav.column = SettingsColumn::Left;
    settingsNav.leftRow = rumbleSetting;
    missingSlot = false;
    if (cfg.rumbleStrength > 0)
      rumbleZeroNotice = false;
    scheduleSliderSave(time);
  }
  if (takeSliderValue(3, sliderVal)) {
    cfg.steeringDeadzone = std::clamp(std::round(sliderVal) / 100.f, 0.f, .25f);
    settingsNav.view = SettingsView::DrivingFeel;
    settingsNav.column = SettingsColumn::Left;
    settingsNav.leftRow = 0;
    missingSlot = false;
    scheduleSliderSave(time);
  }
  if (takeSliderValue(4, sliderVal)) {
    cfg.triggerDeadzone = std::clamp(std::round(sliderVal) / 100.f, 0.f, .15f);
    settingsNav.view = SettingsView::DrivingFeel;
    settingsNav.column = SettingsColumn::Left;
    settingsNav.leftRow = 3;
    missingSlot = false;
    scheduleSliderSave(time);
  }

  const bool switchCol =
      ((in.pressed & (XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER)) ||
       (in.diagnostic & ((1u << 10) | (1u << 11))));
  const bool pressX = (in.pressed & XINPUT_GAMEPAD_X) || in.diagnosticAssign;
  const int rangeFirst = settingsNav.view == SettingsView::Main ? controllerSetting
      : settingsNav.view == SettingsView::Bindings ? firstBindingSetting
      : settingsNav.view == SettingsView::DrivingShortcuts ? firstDrivingShortcutSetting
                                                           : firstDrivingFeelSetting;
  const int rangeEnd = settingsNav.view == SettingsView::Main ? firstBindingSetting
      : settingsNav.view == SettingsView::Bindings ? firstDrivingShortcutSetting
      : settingsNav.view == SettingsView::DrivingShortcuts ? firstDrivingFeelSetting
                                                           : settingCount;
  const auto inRange = [&](unsigned base) {
    return nativeAction >= base + rangeFirst && nativeAction < base + rangeEnd;
  };

  auto syncRightIndex = [&](unsigned act) {
    const auto assign = [&](const auto &acts) {
      for (int i = 0; i < int(acts.size()); ++i)
        if (acts[i] == act) {
          settingsNav.column = SettingsColumn::Right;
          settingsNav.rightRow = i;
          break;
        }
    };
    if (settingsNav.view == SettingsView::Main)
      assign(mainRightActions);
    else if (settingsNav.view == SettingsView::Bindings)
      assign(bindingsRightActions);
    else if (settingsNav.view == SettingsView::DrivingShortcuts)
      assign(drivingRightActions);
    else
      assign(drivingFeelRightActions);
  };

  const auto &trigPad = ctrl.state.Gamepad;
  if (!ctrl.connected)
    settingsTriggersArmed = false;
  else if (trigPad.bLeftTrigger <= triggerNeutral && trigPad.bRightTrigger <= triggerNeutral)
    settingsTriggersArmed = true;
  const bool ltOnly = ctrl.connected && settingsTriggersArmed &&
                      trigPad.bLeftTrigger > 120 && trigPad.bRightTrigger < 40;
  const bool rtOnly = ctrl.connected && settingsTriggersArmed &&
                      trigPad.bRightTrigger > 120 && trigPad.bLeftTrigger < 40;
  const bool trigPrev = triggerRepeat[0].update(ltOnly, time, true);
  const bool trigNext = triggerRepeat[1].update(rtOnly, time, true);
  const bool onSliderRow = settingsNav.column == SettingsColumn::Left &&
      ((settingsNav.view == SettingsView::Main &&
        (settingsNav.leftRow == deadzoneSetting ||
         settingsNav.leftRow == cursorSpeedSetting ||
         settingsNav.leftRow == rumbleSetting)) ||
       (settingsNav.view == SettingsView::DrivingFeel &&
        (settingsNav.leftRow == 0 || settingsNav.leftRow == 3)));

  unsigned pendingAct = None;
  if (nativeAction != None) {
    if (settingsNav.view != SettingsView::Bindings && inRange(ToggleRow)) {
      const int row = int(nativeAction - ToggleRow);
      settingsNav.column = SettingsColumn::Left;
      settingsNav.leftRow = row - rangeFirst;
      adjustSetting(row, 1);
      persistSettingsNow();
      blockMenuInput();
    } else if (inRange(Decrease) || inRange(Increase)) {
      const bool dec = inRange(Decrease);
      const int row = int(nativeAction - (dec ? Decrease : Increase));
      settingsNav.column = SettingsColumn::Left;
      settingsNav.leftRow = row - rangeFirst;
      adjustSetting(row, dec ? -1 : 1);
      persistSettingsNow();
      blockMenuInput();
    } else if (settingsNav.view == SettingsView::Bindings && inRange(Assign)) {
      const int row = int(nativeAction - Assign);
      settingsNav.column = SettingsColumn::Left;
      settingsNav.leftRow = row - firstBindingSetting;
      bindingCapture.begin();
      blockMenuInput();
    } else {
      syncRightIndex(nativeAction);
      pendingAct = nativeAction;
    }
  } else if (switchCol) {
    settingsNav.switchColumn();
    vibrationPreviewResult = ERROR_CANCELLED;
    rumbleZeroNotice = false;
    blockMenuInput();
  } else if (in.back) {
    pendingAct = settingsNav.view != SettingsView::Main ? BackToMain : Cancel;
  } else if (in.nav[0] != (in.nav[1] || in.diagnosticNext)) {
    settingsNav.moveVertical(in.nav[0] ? -1 : 1);
    rumbleZeroNotice = false;
  } else if (in.nav[2] != in.nav[3]) {
    const int step = in.nav[2] ? -1 : 1;
    const bool canAdjust = settingsNav.column == SettingsColumn::Left;
    if (settingsNav.moveHorizontal(step, canAdjust)) {
      const int row = settingsNav.view == SettingsView::Main
          ? settingsNav.leftRow
          : settingsNav.view == SettingsView::Bindings
          ? firstBindingSetting + settingsNav.leftRow
          : settingsNav.view == SettingsView::DrivingShortcuts
          ? firstDrivingShortcutSetting + settingsNav.leftRow
          : firstDrivingFeelSetting + settingsNav.leftRow;
      adjustSetting(row, step);
      if (onSliderRow)
        scheduleSliderSave(time);
      else
        persistSettingsNow();
    }
    rumbleZeroNotice = false;
  } else if (trigPrev != trigNext && onSliderRow) {
    const int step = (trigPrev ? -1 : 1) * 5;
    const int row = settingsNav.view == SettingsView::Main
        ? settingsNav.leftRow
        : firstDrivingFeelSetting + settingsNav.leftRow;
    adjustSetting(row, step);
    scheduleSliderSave(time);
    rumbleZeroNotice = false;
  } else if (pressX) {
    if (settingsNav.view == SettingsView::Main &&
        settingsNav.column == SettingsColumn::Left &&
        settingsNav.leftRow == rumbleSetting) {
      pendingAct = TestVibration;
    } else if (settingsNav.view == SettingsView::DrivingShortcuts &&
               settingsNav.column == SettingsColumn::Left) {
      cfg.drivingShortcuts[settingsNav.leftRow] =
          jumpDrivingShortcutCategory(cfg.drivingShortcuts[settingsNav.leftRow], 1);
      persistSettingsNow();
      blockMenuInput();
    } else if (isBindingSetting()) {
      bindingCapture.begin();
    }
  } else if (in.confirm) {
    if (settingsNav.column == SettingsColumn::Right) {
      if (settingsNav.view == SettingsView::Main)
        pendingAct = mainRightActions[settingsNav.rightRow];
      else if (settingsNav.view == SettingsView::Bindings)
        pendingAct = bindingsRightActions[settingsNav.rightRow];
      else if (settingsNav.view == SettingsView::DrivingShortcuts)
        pendingAct = drivingRightActions[settingsNav.rightRow];
      else
        pendingAct = drivingFeelRightActions[settingsNav.rightRow];
    } else if (settingsNav.view == SettingsView::Main) {
      if (settingsNav.leftRow != deadzoneSetting &&
          settingsNav.leftRow != cursorSpeedSetting &&
          settingsNav.leftRow != rumbleSetting) {
        adjustSetting(settingsNav.leftRow, 1);
        persistSettingsNow();
        blockMenuInput();
      }
    } else if (settingsNav.view == SettingsView::DrivingShortcuts) {
      adjustSetting(firstDrivingShortcutSetting + settingsNav.leftRow, 1);
      persistSettingsNow();
      blockMenuInput();
    } else if (settingsNav.view == SettingsView::DrivingFeel) {
      if (settingsNav.leftRow != 0 && settingsNav.leftRow != 3) {
        adjustSetting(firstDrivingFeelSetting + settingsNav.leftRow, 1);
        persistSettingsNow();
        blockMenuInput();
      }
    } else if (isBindingSetting()) {
      bindingCapture.begin();
    }
  }

  switch (pendingAct) {
  case OpenBindings:
    settingsNav.openBindings();
    rumbleZeroNotice = false;
    blockMenuInput();
    break;
  case OpenDrivingShortcuts:
    settingsNav.openDrivingShortcuts();
    rumbleZeroNotice = false;
    blockMenuInput();
    break;
  case OpenDrivingFeel:
    settingsNav.openDrivingFeel();
    rumbleZeroNotice = false;
    blockMenuInput();
    break;
  case ApplyPresetRoad:
  case ApplyPresetFormula:
  case ApplyPresetDrift:
  case ApplyPresetRaw: {
    const DrivingPreset preset = pendingAct == ApplyPresetRoad ? DrivingPreset::RoadGt
        : pendingAct == ApplyPresetFormula ? DrivingPreset::Formula
        : pendingAct == ApplyPresetDrift ? DrivingPreset::Drift
                                         : DrivingPreset::Raw;
    applyDrivingPreset(preset, cfg);
    syncAllSliders();
    rumbleZeroNotice = false;
    persistSettingsNow();
    blockMenuInput();
    break;
  }
  case BackToMain:
    settingsNav.backToMain();
    rumbleZeroNotice = false;
    blockMenuInput();
    break;
  case ResetBindings: {
    const InputSettings defaults{};
    cfg.bindings = defaults.bindings;
    persistSettingsNow();
    blockMenuInput();
    break;
  }
  case ResetDrivingShortcuts:
    cfg.drivingShortcuts = defaultDrivingShortcutSlots;
    persistSettingsNow();
    blockMenuInput();
    break;
  case TestVibration: {
    const auto slot = cfg.slot >= 0 ? controllerForPreference(cfg.slot, activeSlot) : activeSlot;
    XINPUT_STATE candidate{};
    missingSlot = readController(slot, candidate) != ERROR_SUCCESS;
    vibrationPreviewResult = ERROR_CANCELLED;
    rumbleZeroNotice = !missingSlot && cfg.rumbleStrength == 0;
    if (!missingSlot && cfg.rumbleStrength) {
      drivingState.rumblePreviewSlot = slot;
      drivingState.rumblePreviewUntil = time + .42;
    }
    blockMenuInput();
    break;
  }
  case Cancel:
    if (settingsNav.view != SettingsView::Main) {
      settingsNav.backToMain();
      rumbleZeroNotice = false;
    } else {
      flushPendingSliderSave(time, true);
      nativeOptions::leave();
    }
    blockMenuInput();
    break;
  default:
    break;
  }
}

const char *buttonCaption(int index) {
  if (index >= PadUp) {
    const char *directions[] = {
        text("D-pad Yukarı", "D-pad Up"), text("D-pad Aşağı", "D-pad Down"),
        text("D-pad Sol", "D-pad Left"), text("D-pad Sağ", "D-pad Right")};
    return directions[index - PadUp];
  }
  const char *playStationButtons[] = {
      text("Çarpı", "Cross"), text("Daire", "Circle"), text("Kare", "Square"),
      text("Üçgen", "Triangle"), "L1", "R1", "Options", "Select", "R3", "L3"};
  return playStationCaptions ? playStationButtons[index] : buttonNames[index];
}

const char *bindingName(Action a) {
  return buttonCaption(cfg.bindings[a]);
}

const char *quickButtonCaption() {
  const int padBtn = quickPadButtons[cfg.quickButton];
  return padBtn >= 0 ? buttonCaption(padBtn) : text("Kapalı", "Off");
}

const char *secondaryModifierCaption() {
  const int padBtn = secondaryModPadButtons[cfg.secondaryModifier];
  return padBtn >= 0 ? buttonCaption(padBtn) : text("Kapalı", "Off");
}
} // namespace pad
