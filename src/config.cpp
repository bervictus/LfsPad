#include "runtime_state.hpp"

namespace pad {
static std::wstring ini;
static constexpr wchar_t shortcutSection[] = L"MenuShortcuts";
static constexpr wchar_t profileSection[] = L"PlayerProfiles";
static constexpr wchar_t carProfileSection[] = L"CarProfiles";

static std::wstring profileKeyPrefix(int slot) {
  return L"P" + std::to_wstring(slot + 1) + L".";
}

static PlayerInputSettings readPlayerInput(const wchar_t *section, const wchar_t *shortcutsSection,
                                           const std::wstring &prefix) {
  PlayerInputSettings result;
  const auto get = [&](const wchar_t *key, int fallback) {
    return int(GetPrivateProfileIntW(section, (prefix + key).c_str(), fallback, ini.c_str()));
  };
  result.deadzone = std::clamp(get(L"DeadzonePercent", 24), 10, 45) / 100.f;
  result.steeringDeadzone = std::clamp(get(L"SteeringDeadzonePercent", 0), 0, 25) / 100.f;
  result.cursorSpeed = float(std::clamp(get(L"CursorSpeed", 900), 200, 2400));
  for (int i = 0; i < int(result.bindings.size()); ++i)
    rebind(result.bindings, i, std::clamp(get(bindingKeys[i], i), 0, int(physical.size()) - 1));
  result.quickButton = std::clamp(get(L"QuickMenu", 1), 0, 3);
  result.controllerIcons = get(L"ControllerIcons", 1) != 0;
  result.inputMonitor = HudMonitorMode(std::clamp(get(L"InputMonitor", 0), 0, 3));
  result.rumbleStrength = std::clamp(get(L"RumbleStrength", 50), 0, 100);
  result.rumbleMode = RumbleMode(std::clamp(get(L"RumbleMode", 0), 0, 2));
  result.steeringCurve = SteeringCurve(std::clamp(get(L"SteeringCurve", 0), 0, 2));
  result.steeringHelp = SteeringHelp(std::clamp(get(L"SpeedSteering", int(result.steeringHelp)), 0, 3));
  result.throttleCurve = PedalCurve(std::clamp(get(L"ThrottleCurve", 0), 0, 2));
  result.brakeCurve = PedalCurve(std::clamp(get(L"BrakeCurve", 0), 0, 2));
  result.triggerDeadzone = std::clamp(get(L"TriggerDeadzonePercent", 0), 0, 15) / 100.f;
  result.brakeAssist = get(L"BrakeAssist", 0) != 0;
  result.triggerFeedback = get(L"TriggerFeedback", 1) != 0;
  result.gamepadLed = get(L"GamepadLed", 1) != 0;
  result.gyroSteering = get(L"GyroSteering", 0) != 0;
  result.drivingShortcutsMode =
      DrivingShortcutMode(std::clamp(get(L"DrivingShortcutsMode", 0), 0, 2));
  {
    wchar_t drivingRaw[256]{};
    const auto length = GetPrivateProfileStringW(
        section, (prefix + L"DrivingShortcuts").c_str(), L"", drivingRaw,
        _countof(drivingRaw), ini.c_str());
    if (length > 0 && length < _countof(drivingRaw) - 1)
      result.drivingShortcuts = parseDrivingShortcutSlots(drivingRaw);
  }
  result.shortcutSequential = get(L"ShortcutSequential", 0) == 1;
  for (std::size_t i = 0; i < shortcutMenus.size(); ++i) {
    wchar_t value[128]{};
    const auto &menu = shortcutMenus[i];
    const auto length = GetPrivateProfileStringW(shortcutsSection, (prefix + menu.key).c_str(),
                                                  L"", value, _countof(value), ini.c_str());
    if (length < _countof(value) - 1)
      result.shortcuts[i] = parseShortcutDirections(menu, value);
  }
  return result;
}

template <typename Put>
static void writePlayerInput(const PlayerInputSettings &input, Put put) {
  put(L"DeadzonePercent", int(input.deadzone * 100 + .5f));
  put(L"SteeringDeadzonePercent", int(input.steeringDeadzone * 100 + .5f));
  put(L"CursorSpeed", int(input.cursorSpeed));
  put(L"QuickMenu", input.quickButton);
  put(L"InputMonitor", int(input.inputMonitor));
  put(L"ControllerIcons", input.controllerIcons);
  put(L"RumbleStrength", input.rumbleStrength);
  put(L"RumbleMode", int(input.rumbleMode));
  put(L"SteeringCurve", int(input.steeringCurve));
  put(L"SpeedSteering", int(input.steeringHelp));
  put(L"ThrottleCurve", int(input.throttleCurve));
  put(L"BrakeCurve", int(input.brakeCurve));
  put(L"TriggerDeadzonePercent", int(input.triggerDeadzone * 100 + .5f));
  put(L"BrakeAssist", input.brakeAssist);
  put(L"TriggerFeedback", input.triggerFeedback);
  put(L"GamepadLed", input.gamepadLed);
  put(L"GyroSteering", input.gyroSteering);
  put(L"DrivingShortcutsMode", int(input.drivingShortcutsMode));
  put(L"ShortcutSequential", input.shortcutSequential);
  for (std::size_t i = 0; i < input.bindings.size(); ++i)
    put(bindingKeys[i], input.bindings[i]);
}

void loadConfig() {
  missingSlot = false;
  profileNaming = settingsSaveFailed = false;
  ini = path(L"LfsPad.ini");
  wchar_t language[16]{};
  GetPrivateProfileStringW(L"General", L"Language", L"tr", language,
                           _countof(language), ini.c_str());
  cfg.language = parseLanguage(language);
  cfg.autoUpdate =
      GetPrivateProfileIntW(L"General", L"AutoUpdate", 1, ini.c_str()) != 0;
  cfg.autoCarProfile =
      GetPrivateProfileIntW(L"General", L"AutoCarProfile", 0, ini.c_str()) != 0;
  cfg.slot = std::clamp(
      (int)GetPrivateProfileIntW(L"Input", L"Controller", 0, ini.c_str()) - 1,
      -1, nativePreference);
  cfg.diagnostics =
      GetPrivateProfileIntW(L"General", L"Diagnostics", 0, ini.c_str()) != 0;
  diagnosticsEnabled = cfg.diagnostics;
  profiles = {};
  for (int i = 0; i < PlayerProfiles::count; ++i) {
    const auto prefix = profileKeyPrefix(i);
    auto &profile = profiles.slots[i];
    if (GetPrivateProfileIntW(profileSection, (prefix + L"Used").c_str(), 0, ini.c_str()) != 1)
      continue;
    profile.used = true;
    profile.input = readPlayerInput(profileSection, profileSection, prefix);
    wchar_t encoded[profileNameLimit * 4 + 2]{};
    GetPrivateProfileStringW(profileSection, (prefix + L"NameHex").c_str(), L"", encoded,
                             _countof(encoded), ini.c_str());
    profile.name = decodeProfileName(encoded);
  }
  profiles.enabled = profiles.slots[0].used;
  const auto active = GetPrivateProfileIntW(profileSection, L"Active", 1, ini.c_str());
  if (profiles.enabled && active >= 1 && active <= PlayerProfiles::count &&
      profiles.slots[active - 1].used)
    profiles.active = int(active - 1);
  if (!profiles.enabled) {
    profiles = {};
    profiles.current().input = readPlayerInput(L"Input", shortcutSection, L"");
    profiles.current().used = true;
  }
  {
    wchar_t carBuffer[2048]{};
    const auto length = GetPrivateProfileSectionW(carProfileSection, carBuffer,
                                                  _countof(carBuffer), ini.c_str());
    for (std::size_t pos = 0; pos < length;) {
      const std::wstring_view entry(carBuffer + pos);
      pos += entry.size() + 1;
      const auto eq = entry.find(L'=');
      if (eq == entry.npos || eq == 0 || eq + 1 >= entry.size())
        continue;
      std::string carKey;
      bool ascii = true;
      for (wchar_t ch : entry.substr(0, eq)) {
        if (ch > 0x7f) {
          ascii = false;
          break;
        }
        carKey += char(ch);
      }
      if (!ascii || !validCarProfileKey(carKey))
        continue;
      const int slotNum = _wtoi(std::wstring(entry.substr(eq + 1)).c_str());
      if (slotNum >= 1 && slotNum <= PlayerProfiles::count)
        profiles.carProfiles[carKey] = slotNum - 1;
    }
  }
  static_cast<PlayerInputSettings &>(cfg) = profiles.current().input;
  savedShortcuts = cfg.shortcuts;
  inputSlot = cfg.slot;
}

static bool saveCarProfiles() {
  std::wstring records;
  for (const auto &entry : profiles.carProfiles) {
    if (!validCarProfileKey(entry.first) || entry.second < 0 ||
        entry.second >= PlayerProfiles::count)
      continue;
    for (char ch : entry.first)
      records += wchar_t(ch);
    records += L'=';
    records += std::to_wstring(entry.second + 1);
    records += wchar_t{};
  }
  if (records.empty())
    records += wchar_t{};
  return WritePrivateProfileSectionW(carProfileSection, records.c_str(), ini.c_str()) != 0;
}

static bool savePlayerProfiles() {
  profiles.current().input = cfg;
  profiles.current().used = true;
  std::wstring records;
  const auto append = [&](const std::wstring &key, const std::wstring &value) {
    records += key;
    records += L'=';
    records += value;
    records += wchar_t{};
  };
  append(L"Active", std::to_wstring(profiles.active + 1));
  for (int i = 0; i < PlayerProfiles::count; ++i) {
    const auto &profile = profiles.slots[i];
    if (!profile.used)
      continue;
    const auto prefix = profileKeyPrefix(i);
    append(prefix + L"Used", L"1");
    if (!profile.name.empty())
      append(prefix + L"NameHex", encodeProfileName(profile.name));
    writePlayerInput(profile.input, [&](const wchar_t *key, int value) {
      append(prefix + key, std::to_wstring(value));
    });
    append(prefix + L"DrivingShortcuts", formatDrivingShortcutSlots(profile.input.drivingShortcuts));
    for (std::size_t j = 0; j < shortcutMenus.size(); ++j) {
      const auto &menu = shortcutMenus[j];
      append(prefix + menu.key, formatShortcutDirections(menu, profile.input.shortcuts[j]));
    }
  }
  return WritePrivateProfileSectionW(profileSection, records.c_str(), ini.c_str()) != 0;
}

bool saveConfig() {
  if (!WritePrivateProfileStringW(L"Input", L"Controller", std::to_wstring(cfg.slot + 1).c_str(), ini.c_str()) ||
      !WritePrivateProfileStringW(L"General", L"Language", languageKey(cfg.language), ini.c_str()) ||
      !WritePrivateProfileStringW(L"General", L"AutoUpdate", cfg.autoUpdate ? L"1" : L"0", ini.c_str()) ||
      !WritePrivateProfileStringW(L"General", L"AutoCarProfile", cfg.autoCarProfile ? L"1" : L"0", ini.c_str()))
    return false;
  if (!saveCarProfiles())
    return false;
  if (profiles.enabled)
    return savePlayerProfiles();
  if (cfg.shortcuts != savedShortcuts) {
    std::wstring records;
    for (std::size_t i = 0; i < shortcutMenus.size(); ++i) {
      records += shortcutMenus[i].key;
      records += L'=';
      records += formatShortcutDirections(shortcutMenus[i], cfg.shortcuts[i]);
      records += wchar_t{};
    }
    // The implicit string terminator is the second NUL after the last entry.
    if (!WritePrivateProfileSectionW(shortcutSection, records.c_str(), ini.c_str()))
      return false;
    savedShortcuts = cfg.shortcuts;
  }
  bool inputSaved = true;
  auto put = [&](const wchar_t *k, int v) {
    if (!WritePrivateProfileStringW(L"Input", k, std::to_wstring(v).c_str(), ini.c_str()))
      inputSaved = false;
  };
  writePlayerInput(cfg, put);
  if (!WritePrivateProfileStringW(
          L"Input", L"DrivingShortcuts",
          formatDrivingShortcutSlots(cfg.drivingShortcuts).c_str(), ini.c_str()))
    inputSaved = false;
  return inputSaved;
}
} // namespace pad
