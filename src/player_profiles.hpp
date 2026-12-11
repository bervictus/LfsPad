#pragma once
#include "car_specs.hpp"
#include "controller_axes.hpp"
#include "driving_shortcuts.hpp"
#include "rumble.hpp"
#include "shortcuts.hpp"
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <string_view>

namespace pad {
enum class HudMonitorMode : unsigned { Off = 0, Input = 1, Telemetry = 2, Both = 3 };

struct PlayerInputSettings {
  float deadzone = .24f, steeringDeadzone = 0.f, cursorSpeed = 900.f;
  std::array<int, 9> bindings{0, 1, 2, 3, 4, 5, 6, 7, 8};
  int quickButton = 1;
  HudMonitorMode inputMonitor = HudMonitorMode::Off;
  bool controllerIcons = true;
  int rumbleStrength = 50;
  RumbleMode rumbleMode = RumbleMode::Balanced;
  SteeringCurve steeringCurve = SteeringCurve::Linear;
  SteeringHelp steeringHelp = SteeringHelp::Balanced;
  PedalCurve throttleCurve = PedalCurve::Linear;
  PedalCurve brakeCurve = PedalCurve::Linear;
  float triggerDeadzone = 0.f;
  bool brakeAssist = false;
  bool triggerFeedback = true;
  bool gamepadLed = true;
  bool gyroSteering = false;
  DrivingShortcutMode drivingShortcutsMode = DrivingShortcutMode::DirectDpad;
  DrivingShortcutSlots drivingShortcuts = defaultDrivingShortcutSlots;
  bool shortcutSequential = false;
  ShortcutMappings shortcuts = [] {
    ShortcutMappings mappings;
    mappings.fill(defaultShortcutDirections);
    return mappings;
  }();

  bool operator==(const PlayerInputSettings &other) const {
    return std::abs(deadzone - other.deadzone) < 1e-4f &&
           std::abs(steeringDeadzone - other.steeringDeadzone) < 1e-4f &&
           std::abs(cursorSpeed - other.cursorSpeed) < 1e-2f &&
           std::abs(triggerDeadzone - other.triggerDeadzone) < 1e-4f &&
           bindings == other.bindings &&
           quickButton == other.quickButton &&
           inputMonitor == other.inputMonitor &&
           controllerIcons == other.controllerIcons &&
           rumbleStrength == other.rumbleStrength &&
           rumbleMode == other.rumbleMode &&
           steeringCurve == other.steeringCurve &&
           steeringHelp == other.steeringHelp &&
           throttleCurve == other.throttleCurve &&
           brakeCurve == other.brakeCurve &&
           brakeAssist == other.brakeAssist &&
           triggerFeedback == other.triggerFeedback &&
           gamepadLed == other.gamepadLed &&
           gyroSteering == other.gyroSteering &&
           drivingShortcutsMode == other.drivingShortcutsMode &&
           drivingShortcuts == other.drivingShortcuts &&
           shortcutSequential == other.shortcutSequential &&
           shortcuts == other.shortcuts;
  }
  bool operator!=(const PlayerInputSettings &other) const { return !(*this == other); }
};

struct PlayerProfile {
  PlayerInputSettings input;
  std::wstring name;
  bool used = false;

  bool operator==(const PlayerProfile &other) const {
    return input == other.input && name == other.name && used == other.used;
  }
  bool operator!=(const PlayerProfile &other) const { return !(*this == other); }
};

struct PlayerProfiles {
  static constexpr int count = 3;
  std::array<PlayerProfile, count> slots;
  int active = 0;
  bool enabled = false;
  std::map<std::string, int> carProfiles;

  bool operator==(const PlayerProfiles &other) const {
    return slots == other.slots && active == other.active &&
           enabled == other.enabled && carProfiles == other.carProfiles;
  }
  bool operator!=(const PlayerProfiles &other) const { return !(*this == other); }

  PlayerProfile &current() { return slots[active]; }

  void select(int direction, PlayerInputSettings &input) {
    current().input = input;
    current().used = true;
    active = (active + count + direction) % count;
    if (!current().used) {
      current().input = input;
      current().used = true;
    }
    input = current().input;
    enabled = true;
  }

  int profileForCar(std::string_view code) const {
    if (!validCarProfileKey(code))
      return -1;
    const auto it = carProfiles.find(std::string(code));
    if (it == carProfiles.end() || it->second < 0 || it->second >= count ||
        !slots[it->second].used)
      return -1;
    return it->second;
  }

  void setCarProfile(std::string_view code, int slot) {
    if (!validCarProfileKey(code) || slot < 0 || slot >= count)
      return;
    carProfiles[std::string(code)] = slot;
    slots[slot].used = true;
    enabled = true;
  }

  bool selectSlot(int slot, PlayerInputSettings &input) {
    if (slot < 0 || slot >= count || !slots[slot].used || slot == active)
      return false;
    current().input = input;
    current().used = true;
    active = slot;
    input = current().input;
    enabled = true;
    return true;
  }
};

inline bool profilesHaveUnsavedChanges(const PlayerProfiles &current,
                                       const PlayerProfiles &saved) {
  if (current.active != saved.active || current.carProfiles != saved.carProfiles)
    return true;
  for (int i = 0; i < PlayerProfiles::count; ++i) {
    const auto &curSlot = current.slots[i];
    const auto &savedSlot = saved.slots[i];
    if (savedSlot.used) {
      if (curSlot != savedSlot)
        return true;
      continue;
    }
    if (!curSlot.used) {
      if (curSlot != savedSlot)
        return true;
      continue;
    }
    if (!curSlot.name.empty())
      return true;
    bool mappedToCar = false;
    for (const auto &entry : current.carProfiles) {
      if (entry.second == i) {
        mappedToCar = true;
        break;
      }
    }
    if (mappedToCar)
      return true;
    bool matchesKnownInput =
        curSlot.input == PlayerInputSettings{} ||
        (current.active >= 0 && current.active < PlayerProfiles::count &&
         curSlot.input == current.slots[current.active].input);
    if (!matchesKnownInput) {
      for (int k = 0; k < PlayerProfiles::count; ++k) {
        if (saved.slots[k].used && curSlot.input == saved.slots[k].input) {
          matchesKnownInput = true;
          break;
        }
      }
    }
    if (!matchesKnownInput)
      return true;
  }
  return false;
}

inline constexpr std::size_t profileNameLimit = 18;
inline bool profileNameCharacter(wchar_t c) {
  return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') ||
         (c >= L'0' && c <= L'9') ||
         (c && std::wstring_view(L" ÇĞİÖŞÜçğıöşü-_.").find(c) != std::wstring_view::npos);
}

inline std::wstring normalizeProfileName(std::wstring_view name) {
  const auto begin = name.find_first_not_of(L' ');
  if (begin == name.npos)
    return {};
  name = name.substr(begin, name.find_last_not_of(L' ') - begin + 1);
  if (name.size() > profileNameLimit)
    return {};
  for (auto c : name)
    if (!profileNameCharacter(c))
      return {};
  return std::wstring(name);
}

// Windows profile APIs may write an existing ANSI INI in its original code
// page. Hex keeps names portable without converting the rest of the file.
inline std::wstring encodeProfileName(std::wstring_view name) {
  constexpr wchar_t digits[] = L"0123456789ABCDEF";
  std::wstring encoded;
  for (unsigned c : name)
    for (int shift = 12; shift >= 0; shift -= 4)
      encoded += digits[(c >> shift) & 15];
  return encoded;
}

inline std::wstring decodeProfileName(std::wstring_view encoded) {
  if (encoded.size() % 4 || encoded.size() > profileNameLimit * 4)
    return {};
  constexpr std::wstring_view digits = L"0123456789ABCDEF";
  std::wstring name;
  for (std::size_t i = 0; i < encoded.size(); i += 4) {
    unsigned value = 0;
    for (unsigned j = 0; j < 4; ++j) {
      const auto digit = digits.find(encoded[i + j]);
      if (digit == digits.npos)
        return {};
      value = (value << 4) | unsigned(digit);
    }
    name += wchar_t(value);
  }
  return normalizeProfileName(name);
}
} // namespace pad
