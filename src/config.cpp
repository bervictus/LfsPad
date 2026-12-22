#include "runtime_state.hpp"

namespace pad {
static std::wstring ini;

void loadConfig() {
  missingSlot = false;
  settingsSaveFailed = false;
  ini = path(L"LfsPad.ini");
  wchar_t language[16]{};
  GetPrivateProfileStringW(L"General", L"Language", L"auto", language,
                           _countof(language), ini.c_str());
  cfg = Config{};
  const auto langSetting = parseLanguageSetting(language);
  cfg.languageAuto = langSetting.automatic;
  cfg.language = langSetting.language;
  if (cfg.languageAuto) {
    const std::wstring cfgPath = path(L"cfg.txt");
    HANDLE f = CreateFileW(cfgPath.c_str(), GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
      std::string buf(65536, '\0');
      DWORD readBytes = 0;
      if (ReadFile(f, buf.data(), DWORD(buf.size()), &readBytes, nullptr) && readBytes > 0) {
        Language cfgLang = cfg.language;
        if (tryParseLfsCfgLanguage(std::string_view(buf.data(), readBytes), cfgLang))
          cfg.language = cfgLang;
      }
      CloseHandle(f);
    }
  }
  cfg.autoUpdate =
      GetPrivateProfileIntW(L"General", L"AutoUpdate", 1, ini.c_str()) != 0;
  cfg.slot = std::clamp(
      (int)GetPrivateProfileIntW(L"Input", L"Controller", 0, ini.c_str()) - 1,
      -1, nativePreference);
  cfg.diagnostics =
      GetPrivateProfileIntW(L"General", L"Diagnostics", 0, ini.c_str()) != 0;
  diagnosticsEnabled = cfg.diagnostics;

  const auto get = [&](const wchar_t *key, int fallback) {
    return int(GetPrivateProfileIntW(L"Input", key, fallback, ini.c_str()));
  };
  cfg.deadzone = std::clamp(get(L"DeadzonePercent", 24), 10, 45) / 100.f;
  cfg.steeringDeadzone = std::clamp(get(L"SteeringDeadzonePercent", 0), 0, 25) / 100.f;
  cfg.cursorSpeed = float(std::clamp(get(L"CursorSpeed", 900), 200, 2400));
  const InputSettings defaults{};
  for (int i = 0; i < int(cfg.bindings.size()); ++i)
    rebind(cfg.bindings, i,
           std::clamp(get(bindingKeys[i], defaults.bindings[i]), 0, int(physical.size()) - 1));
  cfg.quickButton = std::clamp(get(L"QuickMenu", 1), 0, int(quickMasks.size()) - 1);
  cfg.controllerIcons = get(L"ControllerIcons", 1) != 0;
  const int tel = get(L"TelemetryHud", -1);
  if (tel >= 0) {
    cfg.telemetryHud = tel != 0;
  } else {
    const int legacy = std::clamp(get(L"InputMonitor", 0), 0, 3);
    cfg.telemetryHud = legacy == 2 || legacy == 3;
  }
  cfg.rumbleStrength = std::clamp(get(L"RumbleStrength", 50), 0, 100);
  cfg.rumbleMode = RumbleMode(std::clamp(get(L"RumbleMode", 0), 0, 2));
  cfg.steeringCurve = SteeringCurve(std::clamp(get(L"SteeringCurve", 0), 0, 2));
  cfg.steeringHelp = SteeringHelp(std::clamp(get(L"SpeedSteering", int(cfg.steeringHelp)), 0, 3));
  cfg.throttleCurve = PedalCurve(std::clamp(get(L"ThrottleCurve", 0), 0, 2));
  cfg.brakeCurve = PedalCurve(std::clamp(get(L"BrakeCurve", 0), 0, 2));
  cfg.triggerDeadzone = std::clamp(get(L"TriggerDeadzonePercent", 0), 0, 15) / 100.f;
  cfg.brakeAssist = get(L"BrakeAssist", 0) != 0;
  {
    const int secMod = get(L"SecondaryModifier", -1);
    if (secMod >= 0)
      cfg.secondaryModifier = std::clamp(secMod, 0, int(secondaryModMasks.size()) - 1);
    else
      cfg.secondaryModifier = get(L"StickShift", 0) != 0 ? 1 : 0;
  }
  cfg.longPressMode = std::clamp(get(L"LongPressMode", 0), 0, 2);
  cfg.triggerFeedback = get(L"TriggerFeedback", 1) != 0;
  cfg.gamepadLed = get(L"GamepadLed", 1) != 0;
  cfg.drivingShortcutsMode =
      DrivingShortcutMode(std::clamp(get(L"DrivingShortcutsMode", 0), 0, 2));
  {
    wchar_t drivingRaw[256]{};
    const auto length = GetPrivateProfileStringW(
        L"Input", L"DrivingShortcuts", L"", drivingRaw, _countof(drivingRaw), ini.c_str());
    if (length > 0 && length < _countof(drivingRaw) - 1)
      cfg.drivingShortcuts = parseDrivingShortcutSlots(drivingRaw);
  }
  inputSlot = cfg.slot;
}

bool saveConfig() {
  if (!WritePrivateProfileStringW(L"Input", L"Controller", std::to_wstring(cfg.slot + 1).c_str(), ini.c_str()) ||
      !WritePrivateProfileStringW(L"General", L"Language",
                                    languageSettingKey(cfg.languageAuto, cfg.language), ini.c_str()) ||
      !WritePrivateProfileStringW(L"General", L"AutoUpdate", cfg.autoUpdate ? L"1" : L"0", ini.c_str()))
    return false;
  bool inputSaved = true;
  const auto put = [&](const wchar_t *k, int v) {
    if (!WritePrivateProfileStringW(L"Input", k, std::to_wstring(v).c_str(), ini.c_str()))
      inputSaved = false;
  };
  put(L"DeadzonePercent", int(cfg.deadzone * 100 + .5f));
  put(L"SteeringDeadzonePercent", int(cfg.steeringDeadzone * 100 + .5f));
  put(L"CursorSpeed", int(cfg.cursorSpeed));
  put(L"QuickMenu", cfg.quickButton);
  put(L"TelemetryHud", cfg.telemetryHud ? 1 : 0);
  put(L"ControllerIcons", cfg.controllerIcons);
  put(L"RumbleStrength", cfg.rumbleStrength);
  put(L"RumbleMode", int(cfg.rumbleMode));
  put(L"SteeringCurve", int(cfg.steeringCurve));
  put(L"SpeedSteering", int(cfg.steeringHelp));
  put(L"ThrottleCurve", int(cfg.throttleCurve));
  put(L"BrakeCurve", int(cfg.brakeCurve));
  put(L"TriggerDeadzonePercent", int(cfg.triggerDeadzone * 100 + .5f));
  put(L"BrakeAssist", cfg.brakeAssist);
  put(L"SecondaryModifier", cfg.secondaryModifier);
  put(L"LongPressMode", cfg.longPressMode);
  put(L"TriggerFeedback", cfg.triggerFeedback);
  put(L"GamepadLed", cfg.gamepadLed);
  put(L"DrivingShortcutsMode", int(cfg.drivingShortcutsMode));
  for (std::size_t i = 0; i < cfg.bindings.size(); ++i)
    put(bindingKeys[i], cfg.bindings[i]);
  if (!WritePrivateProfileStringW(
          L"Input", L"DrivingShortcuts",
          formatDrivingShortcutSlots(cfg.drivingShortcuts).c_str(), ini.c_str()))
    inputSaved = false;
  return inputSaved;
}
} // namespace pad
