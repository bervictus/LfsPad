#pragma once
#include "core.hpp"
#include "language.hpp"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace pad {
enum class DrivingShortcutCategory : unsigned char {
  Lights = 0,
  ViewHud = 1,
  RaceSystem = 2
};

enum class DrivingShortcutMode : unsigned char {
  DirectDpad = 0,
  ChordOnly = 1,
  Off = 2
};

struct DrivingShortcut {
  const char *key = nullptr;
  LocalizedText label;
  const char *keyHint = nullptr;
  const char *command = nullptr;
  DrivingShortcutCategory category = DrivingShortcutCategory::Lights;
};

inline constexpr int drivingShortcutNone = -1;

inline constexpr std::array<DrivingShortcut, 38> drivingShortcuts{{
    // Lights (0..10)
    {"ind_left", {"Sol sinyal", "Left indicator"}, "7", "/press 7", DrivingShortcutCategory::Lights},
    {"ind_right", {"Sağ sinyal", "Right indicator"}, "8", "/press 8", DrivingShortcutCategory::Lights},
    {"ind_hazard", {"Dörtlüler", "Hazard lights"}, "9", "/press 9", DrivingShortcutCategory::Lights},
    {"ind_off", {"Sinyalleri kapat", "Indicators off"}, "0", "/press 0", DrivingShortcutCategory::Lights},
    {"head_toggle", {"Ön farlar (kısa/kapalı)", "Headlights (low/off)"}, "3", "/light head low_off", DrivingShortcutCategory::Lights},
    {"head_cycle", {"Far modlarını döndür", "Cycle headlights"}, "Shift+3", "/light head next", DrivingShortcutCategory::Lights},
    {"head_beam", {"Kısa / Uzun far", "Low / high beam"}, "/light", "/light head low_high", DrivingShortcutCategory::Lights},
    {"fog_front", {"Ön sis farları", "Front fog lights"}, "/light", "/light ffog toggle", DrivingShortcutCategory::Lights},
    {"fog_rear", {"Arka sis farı", "Rear fog light"}, "/light", "/light rfog toggle", DrivingShortcutCategory::Lights},
    {"lights_extra", {"Ek ışıklar", "Extra lights"}, "/light", "/light extra toggle", DrivingShortcutCategory::Lights},
    {"lights_all_off", {"Tüm ışıkları kapat", "All lights off"}, "/light", "/light all off", DrivingShortcutCategory::Lights},

    // View & HUD (11..27)
    {"camera", {"Görüş / Kamera", "Change view"}, "V", "/press v", DrivingShortcutCategory::ViewHud},
    {"mirror", {"Ayna modu", "Mirror mode"}, "Shift+M", "/shift m", DrivingShortcutCategory::ViewHud},
    {"pit_info", {"Pit talimatları", "Pit instructions"}, "F12", "/press f12", DrivingShortcutCategory::ViewHud},
    {"tyre_temp", {"Lastik sıcaklıkları", "Tyre temperatures"}, "F9", "/press f9", DrivingShortcutCategory::ViewHud},
    {"damage", {"Hasar göstergesi", "Damage display"}, "F10", "/press f10", DrivingShortcutCategory::ViewHud},
    {"live_setup", {"Canlı ayarlar", "Live settings"}, "F11", "/press f11", DrivingShortcutCategory::ViewHud},
    {"names", {"Sürücü isimleri", "Driver names"}, "N", "/press n", DrivingShortcutCategory::ViewHud},
    {"racing_line", {"Yarış hattı", "Racing line"}, "4", "/press 4", DrivingShortcutCategory::ViewHud},
    {"forces", {"Kuvvet göstergesi", "Forces view"}, "F", "/press f", DrivingShortcutCategory::ViewHud},
    {"suspension", {"Süspansiyon görünümü", "Suspension view"}, "Shift+L", "/shift l", DrivingShortcutCategory::ViewHud},
    {"hide_hud", {"Yazıları gizle", "Hide HUD / text"}, "Shift+F", "/shift f", DrivingShortcutCategory::ViewHud},
    {"horn_type", {"Korna değiştir", "Change horn"}, "Shift+H", "/shift h", DrivingShortcutCategory::ViewHud},
    {"shift_mode", {"Vites modu", "Shift mode"}, "Shift+G", "/shift g", DrivingShortcutCategory::ViewHud},
    {"next_car", {"Sonraki araç", "Next car"}, "Tab", "/press tab", DrivingShortcutCategory::ViewHud},
    {"own_car", {"Kendi aracın", "Own car"}, "Home", "/press home", DrivingShortcutCategory::ViewHud},
    {"driver_view", {"Sürücü görüşü", "Driver view"}, "Shift+F1", "/shift f1", DrivingShortcutCategory::ViewHud},
    {"custom_view", {"Kullanıcı görüşü", "Custom view"}, "Shift+U", "/shift u", DrivingShortcutCategory::ViewHud},

    // Race & System (28..37)
    {"pause", {"Duraklat / Devam", "Pause / Resume"}, "P", "/press p", DrivingShortcutCategory::RaceSystem},
    {"watch_replay", {"Tekrarı izle", "Watch replay"}, "1", "/press 1", DrivingShortcutCategory::RaceSystem},
    {"save_replay", {"Tekrarı kaydet", "Save replay"}, "2", "/press 2", DrivingShortcutCategory::RaceSystem},
    {"toggle_sound", {"Sesi aç / kapat", "Mute / unmute sound"}, "Shift+N", "/shift n", DrivingShortcutCategory::RaceSystem},
    {"chat_history", {"Sohbet geçmişi", "Chat history"}, "H", "/press h", DrivingShortcutCategory::RaceSystem},
    {"next_music", {"Sonraki müzik", "Next music track"}, "Shift+K", "/shift k", DrivingShortcutCategory::RaceSystem},
    {"enter_pits", {"Pite dön / Garaj", "Enter pits / garage"}, "Shift+P", "/shift p", DrivingShortcutCategory::RaceSystem},
    {"join_race", {"Yarışa katıl", "Join race"}, "Shift+J", "/shift j", DrivingShortcutCategory::RaceSystem},
    {"spectate", {"İzleyiciye geç", "Spectate"}, "Shift+S", "/shift s", DrivingShortcutCategory::RaceSystem},
    {"vote_restart", {"Yeniden başlat oyu", "Vote restart"}, "Shift+R", "/shift r", DrivingShortcutCategory::RaceSystem},
}};

struct DrivingShortcutCategoryRange {
  LocalizedText label;
  int first = 0;
  int count = 0;
};

inline constexpr std::array<DrivingShortcutCategoryRange, 3> drivingShortcutCategories{{
    {{"Işıklar", "Lights"}, 0, 11},
    {{"Görüş / HUD", "View / HUD"}, 11, 17},
    {{"Yarış", "Race"}, 28, 10},
}};

// Slots 0..3: Direct D-pad (Up, Down, Left, Right)
// Slots 4..7: Quick-button + D-pad chord (Up, Down, Left, Right)
using DrivingShortcutSlots = std::array<int, 8>;
inline constexpr DrivingShortcutSlots defaultDrivingShortcutSlots{4, 2, 0, 1, 5, 6, 7, 8};

inline int findDrivingShortcutByKey(std::wstring_view token) {
  if (token == L"off")
    return drivingShortcutNone;
  for (int i = 0; i < int(drivingShortcuts.size()); ++i) {
    const std::string_view key = drivingShortcuts[i].key;
    if (key.size() != token.size())
      continue;
    bool match = true;
    for (std::size_t j = 0; j < key.size(); ++j) {
      if (static_cast<wchar_t>(static_cast<unsigned char>(key[j])) != token[j]) {
        match = false;
        break;
      }
    }
    if (match)
      return i;
  }
  return -2;
}

inline DrivingShortcutSlots parseDrivingShortcutSlots(std::wstring_view raw) {
  DrivingShortcutSlots result{};
  for (std::size_t slot = 0; slot < result.size(); ++slot) {
    const auto comma = raw.find(L',');
    if ((comma == raw.npos) != (slot + 1 == result.size()))
      return defaultDrivingShortcutSlots;
    const auto token = raw.substr(0, comma);
    const int resolved = findDrivingShortcutByKey(token);
    if (resolved < drivingShortcutNone)
      return defaultDrivingShortcutSlots;
    result[slot] = resolved;
    if (comma != raw.npos)
      raw.remove_prefix(comma + 1);
  }
  return result;
}

inline std::wstring formatDrivingShortcutSlots(const DrivingShortcutSlots &slots) {
  std::wstring out;
  for (std::size_t slot = 0; slot < slots.size(); ++slot) {
    if (slot)
      out += L',';
    const int index = slots[slot];
    if (index < 0 || index >= int(drivingShortcuts.size())) {
      out += L"off";
    } else {
      const std::string_view key = drivingShortcuts[index].key;
      for (char ch : key)
        out += static_cast<wchar_t>(static_cast<unsigned char>(ch));
    }
  }
  return out;
}

inline int cycleDrivingShortcut(int current, int step) {
  constexpr int total = int(drivingShortcuts.size()) + 1; // -1 (Off) + 0..37
  const int pos = std::clamp(current + 1, 0, total - 1);
  const int next = ((pos + step) % total + total) % total;
  return next - 1;
}

inline bool drivingShortcutsUseDirectDpad(DrivingShortcutMode mode,
                                          const DrivingShortcutSlots &slots) {
  if (mode != DrivingShortcutMode::DirectDpad)
    return false;
  for (int i = 0; i < 4; ++i)
    if (slots[i] >= 0 && slots[i] < int(drivingShortcuts.size()))
      return true;
  return false;
}

inline int resolveDrivingShortcutTrigger(DrivingShortcutMode mode,
                                         const DrivingShortcutSlots &slots,
                                         bool chordHeld, unsigned heldDpad,
                                         unsigned pressedDpad) {
  if (mode == DrivingShortcutMode::Off)
    return drivingShortcutNone;
  const int dir = menuShortcutDirection(heldDpad, pressedDpad);
  if (dir < 0 || dir >= 4)
    return drivingShortcutNone;
  int slotIndex = drivingShortcutNone;
  if (chordHeld)
    slotIndex = slots[4 + dir];
  else if (mode == DrivingShortcutMode::DirectDpad)
    slotIndex = slots[dir];
  if (slotIndex < 0 || slotIndex >= int(drivingShortcuts.size()))
    return drivingShortcutNone;
  return slotIndex;
}

struct QuickHubState {
  static constexpr int tabCount = 4; // 0: Quick stick, 1: Lights, 2: View/HUD, 3: Race
  int tab = 0;
  std::array<int, 3> row{0, 0, 0};

  void reset() { tab = 0; }

  void switchTab(int step) {
    tab = ((tab + step) % tabCount + tabCount) % tabCount;
  }

  void moveRow(int step) {
    if (tab <= 0 || tab > 3 || !step)
      return;
    const int count = drivingShortcutCategories[tab - 1].count;
    row[tab - 1] = ((row[tab - 1] + step) % count + count) % count;
  }

  int activeShortcutIndex() const {
    if (tab <= 0 || tab > 3)
      return drivingShortcutNone;
    const auto &cat = drivingShortcutCategories[tab - 1];
    const int clamped = std::clamp(row[tab - 1], 0, cat.count - 1);
    return cat.first + clamped;
  }
};

enum class IndicatorState : unsigned char { Off = 0, Left = 1, Right = 2, Hazard = 3 };

struct IndicatorToggleTracker {
  static constexpr std::uint32_t dlSignalL = 1u << 5;
  static constexpr std::uint32_t dlSignalR = 1u << 6;
  static constexpr double graceSeconds = 0.35;
  static constexpr double blinkHoldSeconds = 1.50;

  IndicatorState state = IndicatorState::Off;
  double lastSeenL = -10.0;
  double lastSeenR = -10.0;
  double lastCommandAt = -10.0;

  void reset() {
    state = IndicatorState::Off;
    lastSeenL = lastSeenR = lastCommandAt = -10.0;
  }

  void observeShowLights(std::uint32_t showLights, double now) {
    if (now - lastCommandAt < graceSeconds)
      return;
    if (showLights & dlSignalL)
      lastSeenL = now;
    if (showLights & dlSignalR)
      lastSeenR = now;
    const bool lOn = (now - lastSeenL) <= blinkHoldSeconds;
    const bool rOn = (now - lastSeenR) <= blinkHoldSeconds;
    if (lOn && rOn)
      state = IndicatorState::Hazard;
    else if (lOn)
      state = IndicatorState::Left;
    else if (rOn)
      state = IndicatorState::Right;
    else
      state = IndicatorState::Off;
  }

  const char *commandForShortcut(int shortcutIndex, double now) {
    if (shortcutIndex < 0 || shortcutIndex >= int(drivingShortcuts.size()))
      return nullptr;
    IndicatorState target = IndicatorState::Off;
    if (shortcutIndex == 0)
      target = IndicatorState::Left;
    else if (shortcutIndex == 1)
      target = IndicatorState::Right;
    else if (shortcutIndex == 2)
      target = IndicatorState::Hazard;
    else {
      if (shortcutIndex == 3 || shortcutIndex == 10) { // ind_off or lights_all_off
        state = IndicatorState::Off;
        lastSeenL = lastSeenR = -10.0;
        lastCommandAt = now;
      }
      return drivingShortcuts[shortcutIndex].command;
    }
    lastCommandAt = now;
    if (state == target) {
      state = IndicatorState::Off;
      lastSeenL = lastSeenR = -10.0;
      return "/press 0";
    }
    state = target;
    lastSeenL = (target == IndicatorState::Left || target == IndicatorState::Hazard) ? now : -10.0;
    lastSeenR = (target == IndicatorState::Right || target == IndicatorState::Hazard) ? now : -10.0;
    return drivingShortcuts[shortcutIndex].command;
  }
};
} // namespace pad
