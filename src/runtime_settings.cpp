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
  return settingsNav.view == SettingsView::Bindings;
}

static int settingRowToTabIndex(int row) {
  if (row >= firstBindingSetting)
    return int(SettingsView::Bindings);
  if (row >= firstShortcutSetting)
    return int(SettingsView::Shortcuts);
  if (row >= firstDrivingSetting)
    return int(SettingsView::Driving);
  return int(SettingsView::General);
}

static int settingRowToLocalRow(int row) {
  if (row >= firstBindingSetting)
    return row - firstBindingSetting;
  if (row >= firstShortcutSetting)
    return row - firstShortcutSetting;
  if (row >= firstDrivingSetting)
    return row - firstDrivingSetting;
  return row;
}

static int activeSettingRow() {
  const int local = settingsNav.currentRow();
  switch (settingsNav.view) {
  case SettingsView::General: return local;
  case SettingsView::Driving: return firstDrivingSetting + local;
  case SettingsView::Shortcuts: return firstShortcutSetting + local;
  case SettingsView::Bindings: return firstBindingSetting + local;
  }
  return local;
}

static bool isSliderSettingRow(int row) {
  return row == deadzoneSetting || row == cursorSpeedSetting || row == rumbleSetting ||
         row == steeringDeadzoneSetting || row == triggerDeadzoneSetting;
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
    settingsNav.selectTab(SettingsView::General);
    settingsNav.setRow(1);
    missingSlot = false;
    scheduleSliderSave(time);
  }
  if (takeSliderValue(1, sliderVal)) {
    cfg.cursorSpeed = std::clamp(std::round(sliderVal / 10.f) * 10.f, 200.f, 2400.f);
    settingsNav.selectTab(SettingsView::General);
    settingsNav.setRow(2);
    missingSlot = false;
    scheduleSliderSave(time);
  }
  if (takeSliderValue(2, sliderVal)) {
    cfg.rumbleStrength = std::clamp(int(std::lround(sliderVal)), 0, 100);
    settingsNav.selectTab(SettingsView::General);
    settingsNav.setRow(3);
    missingSlot = false;
    if (cfg.rumbleStrength > 0)
      rumbleZeroNotice = false;
    scheduleSliderSave(time);
  }
  if (takeSliderValue(3, sliderVal)) {
    cfg.steeringDeadzone = std::clamp(std::round(sliderVal) / 100.f, 0.f, .25f);
    settingsNav.selectTab(SettingsView::Driving);
    settingsNav.setRow(3);
    missingSlot = false;
    scheduleSliderSave(time);
  }
  if (takeSliderValue(4, sliderVal)) {
    cfg.triggerDeadzone = std::clamp(std::round(sliderVal) / 100.f, 0.f, .15f);
    settingsNav.selectTab(SettingsView::Driving);
    settingsNav.setRow(6);
    missingSlot = false;
    scheduleSliderSave(time);
  }

  const bool prevTab = (in.pressed & XINPUT_GAMEPAD_LEFT_SHOULDER) || (in.diagnostic & (1u << 10));
  const bool nextTabBtn =
      (in.pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) || (in.diagnostic & (1u << 11));
  const bool pressX = (in.pressed & XINPUT_GAMEPAD_X) || in.diagnosticAssign;
  const bool pressY = (in.pressed & XINPUT_GAMEPAD_Y) != 0;

  const auto inRange = [&](unsigned base) {
    return nativeAction >= base && nativeAction < base + settingCount;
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
  const int curRow = activeSettingRow();
  const bool onSliderRow = isSliderSettingRow(curRow);

  unsigned pendingAct = None;
  if (nativeAction != None) {
    if (nativeAction >= SelectTabGeneral && nativeAction <= SelectTabBindings) {
      settingsNav.selectTab(SettingsView(nativeAction - SelectTabGeneral));
      vibrationPreviewResult = ERROR_CANCELLED;
      rumbleZeroNotice = false;
      blockMenuInput();
    } else if (inRange(ToggleRow) && nativeAction - ToggleRow < firstBindingSetting) {
      const int row = int(nativeAction - ToggleRow);
      settingsNav.selectTab(SettingsView(settingRowToTabIndex(row)));
      settingsNav.setRow(settingRowToLocalRow(row));
      adjustSetting(row, 1);
      persistSettingsNow();
      blockMenuInput();
    } else if (inRange(Decrease) || inRange(Increase)) {
      const bool dec = inRange(Decrease);
      const int row = int(nativeAction - (dec ? Decrease : Increase));
      settingsNav.selectTab(SettingsView(settingRowToTabIndex(row)));
      settingsNav.setRow(settingRowToLocalRow(row));
      adjustSetting(row, dec ? -1 : 1);
      persistSettingsNow();
      blockMenuInput();
    } else if (nativeAction >= Assign + firstBindingSetting &&
               nativeAction < Assign + settingCount) {
      const int row = int(nativeAction - Assign);
      settingsNav.selectTab(SettingsView::Bindings);
      settingsNav.setRow(row - firstBindingSetting);
      bindingCapture.begin();
      blockMenuInput();
    } else {
      pendingAct = nativeAction;
    }
  } else if (prevTab != nextTabBtn) {
    settingsNav.switchTab(prevTab ? -1 : 1);
    vibrationPreviewResult = ERROR_CANCELLED;
    rumbleZeroNotice = false;
    blockMenuInput();
  } else if (in.back) {
    pendingAct = Cancel;
  } else if (in.nav[0] != (in.nav[1] || in.diagnosticNext)) {
    settingsNav.moveVertical(in.nav[0] ? -1 : 1);
    rumbleZeroNotice = false;
  } else if (in.nav[2] != in.nav[3]) {
    const int step = in.nav[2] ? -1 : 1;
    adjustSetting(curRow, step);
    if (onSliderRow)
      scheduleSliderSave(time);
    else
      persistSettingsNow();
    rumbleZeroNotice = false;
  } else if (trigPrev != trigNext && onSliderRow) {
    const int step = (trigPrev ? -1 : 1) * 5;
    adjustSetting(curRow, step);
    scheduleSliderSave(time);
    rumbleZeroNotice = false;
  } else if (pressX) {
    if (settingsNav.view == SettingsView::General) {
      pendingAct = TestVibration;
    } else if (settingsNav.view == SettingsView::Shortcuts && settingsNav.currentRow() >= 4) {
      const int slot = settingsNav.currentRow() - 4;
      cfg.drivingShortcuts[slot] = jumpDrivingShortcutCategory(cfg.drivingShortcuts[slot], 1);
      persistSettingsNow();
      blockMenuInput();
    } else if (isBindingSetting()) {
      bindingCapture.begin();
    }
  } else if (pressY) {
    if (settingsNav.view == SettingsView::Shortcuts)
      pendingAct = ResetDrivingShortcuts;
    else if (settingsNav.view == SettingsView::Bindings)
      pendingAct = ResetBindings;
  } else if (in.confirm) {
    if (isBindingSetting()) {
      bindingCapture.begin();
    } else if (!onSliderRow) {
      adjustSetting(curRow, 1);
      persistSettingsNow();
      blockMenuInput();
    }
  }

  switch (pendingAct) {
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
    flushPendingSliderSave(time, true);
    nativeOptions::leave();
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
