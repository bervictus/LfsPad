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
  RaceSystem = 2,
  QuickMessages = 3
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
  bool guardConfirm = false;
};

inline constexpr int drivingShortcutNone = -1;

inline constexpr std::array<DrivingShortcut, 50> drivingShortcuts{{
    // Lights (0..11)
    {"ind_left", {"Sol sinyal", "Left indicator"}, "7", "/press 7", DrivingShortcutCategory::Lights, false},
    {"ind_right", {"Sağ sinyal", "Right indicator"}, "8", "/press 8", DrivingShortcutCategory::Lights, false},
    {"ind_hazard", {"Dörtlüler", "Hazard lights"}, "9", "/press 9", DrivingShortcutCategory::Lights, false},
    {"ind_off", {"Sinyalleri kapat", "Indicators off"}, "0", "/press 0", DrivingShortcutCategory::Lights, false},
    {"head_toggle", {"Ön farlar (kısa/kapalı)", "Headlights (low/off)"}, "3", "/light head low_off", DrivingShortcutCategory::Lights, false},
    {"head_cycle", {"Far modlarını döndür", "Cycle headlights"}, "Shift+3", "/light head next", DrivingShortcutCategory::Lights, false},
    {"head_beam", {"Kısa / Uzun far", "Low / high beam"}, "/light", "/light head low_high", DrivingShortcutCategory::Lights, false},
    {"fog_front", {"Ön sis farları", "Front fog lights"}, "/light", "/light ffog toggle", DrivingShortcutCategory::Lights, false},
    {"fog_rear", {"Arka sis farı", "Rear fog light"}, "/light", "/light rfog toggle", DrivingShortcutCategory::Lights, false},
    {"lights_extra", {"Ek ışıklar", "Extra lights"}, "/light", "/light extra toggle", DrivingShortcutCategory::Lights, false},
    {"lights_all_off", {"Tüm ışıkları kapat", "All lights off"}, "/light", "/light all off", DrivingShortcutCategory::Lights, false},
    {"head_flash", {"Selektör (far yak)", "Headlight flash"}, "Flash", "/light head high", DrivingShortcutCategory::Lights, false},

    // View & HUD (12..28)
    {"camera", {"Görüş / Kamera", "Change view"}, "V", "/press v", DrivingShortcutCategory::ViewHud, false},
    {"mirror", {"Ayna modu", "Mirror mode"}, "Shift+M", "/shift m", DrivingShortcutCategory::ViewHud, false},
    {"pit_info", {"Pit talimatları", "Pit instructions"}, "F12", "/press f12", DrivingShortcutCategory::ViewHud, false},
    {"tyre_temp", {"Lastik sıcaklıkları", "Tyre temperatures"}, "F9", "/press f9", DrivingShortcutCategory::ViewHud, false},
    {"damage", {"Hasar göstergesi", "Damage display"}, "F10", "/press f10", DrivingShortcutCategory::ViewHud, false},
    {"live_setup", {"Canlı ayarlar", "Live settings"}, "F11", "/press f11", DrivingShortcutCategory::ViewHud, false},
    {"names", {"Sürücü isimleri", "Driver names"}, "N", "/press n", DrivingShortcutCategory::ViewHud, false},
    {"racing_line", {"Yarış hattı", "Racing line"}, "4", "/press 4", DrivingShortcutCategory::ViewHud, false},
    {"forces", {"Kuvvet göstergesi", "Forces view"}, "F", "/press f", DrivingShortcutCategory::ViewHud, false},
    {"suspension", {"Süspansiyon görünümü", "Suspension view"}, "Shift+L", "/shift l", DrivingShortcutCategory::ViewHud, false},
    {"hide_hud", {"Yazıları gizle", "Hide HUD / text"}, "Shift+F", "/shift f", DrivingShortcutCategory::ViewHud, false},
    {"horn_type", {"Korna değiştir", "Change horn"}, "Shift+H", "/shift h", DrivingShortcutCategory::ViewHud, false},
    {"shift_mode", {"Vites modu", "Shift mode"}, "Shift+G", "/shift g", DrivingShortcutCategory::ViewHud, false},
    {"next_car", {"Sonraki araç", "Next car"}, "Tab", "/press tab", DrivingShortcutCategory::ViewHud, false},
    {"own_car", {"Kendi aracın", "Own car"}, "Home", "/press home", DrivingShortcutCategory::ViewHud, false},
    {"driver_view", {"Sürücü görüşü", "Driver view"}, "Shift+F1", "/shift f1", DrivingShortcutCategory::ViewHud, false},
    {"custom_view", {"Kullanıcı görüşü", "Custom view"}, "Shift+U", "/shift u", DrivingShortcutCategory::ViewHud, false},

    // Race & System (29..41)
    {"pause", {"Duraklat / Devam", "Pause / Resume"}, "P", "/press p", DrivingShortcutCategory::RaceSystem, false},
    {"watch_replay", {"Tekrarı izle", "Watch replay"}, "1", "/press 1", DrivingShortcutCategory::RaceSystem, true},
    {"save_replay", {"Tekrarı kaydet", "Save replay"}, "2", "/press 2", DrivingShortcutCategory::RaceSystem, false},
    {"toggle_sound", {"Sesi aç / kapat", "Mute / unmute sound"}, "Shift+N", "/shift n", DrivingShortcutCategory::RaceSystem, false},
    {"chat_history", {"Sohbet geçmişi", "Chat history"}, "H", "/press h", DrivingShortcutCategory::RaceSystem, false},
    {"next_music", {"Sonraki müzik", "Next music track"}, "Shift+K", "/shift k", DrivingShortcutCategory::RaceSystem, false},
    {"enter_pits", {"Pite dön / Garaj", "Enter pits / garage"}, "Shift+P", "/shift p", DrivingShortcutCategory::RaceSystem, true},
    {"join_race", {"Yarışa katıl", "Join race"}, "Shift+J", "/shift j", DrivingShortcutCategory::RaceSystem, false},
    {"spectate", {"İzleyiciye geç", "Spectate"}, "Shift+S", "/shift s", DrivingShortcutCategory::RaceSystem, true},
    {"vote_restart", {"Yeniden başlat oyu", "Vote restart"}, "Shift+R", "/shift r", DrivingShortcutCategory::RaceSystem, true},
    {"pit_limiter", {"Pit hız sınırlayıcı", "Pit speed limiter"}, "L", "/press l", DrivingShortcutCategory::RaceSystem, false},
    {"ignition", {"Kontak / Motor", "Ignition / Engine"}, "I", "/press i", DrivingShortcutCategory::RaceSystem, false},
    {"reset_car", {"Aracı sıfırla", "Reset car"}, "Space", "/press space", DrivingShortcutCategory::RaceSystem, true},

    // Quick Messages F1..F8 (42..49)
    {"msg_f1", {"Hızlı mesaj F1", "Quick message F1"}, "F1", "/press f1", DrivingShortcutCategory::QuickMessages, false},
    {"msg_f2", {"Hızlı mesaj F2", "Quick message F2"}, "F2", "/press f2", DrivingShortcutCategory::QuickMessages, false},
    {"msg_f3", {"Hızlı mesaj F3", "Quick message F3"}, "F3", "/press f3", DrivingShortcutCategory::QuickMessages, false},
    {"msg_f4", {"Hızlı mesaj F4", "Quick message F4"}, "F4", "/press f4", DrivingShortcutCategory::QuickMessages, false},
    {"msg_f5", {"Hızlı mesaj F5", "Quick message F5"}, "F5", "/press f5", DrivingShortcutCategory::QuickMessages, false},
    {"msg_f6", {"Hızlı mesaj F6", "Quick message F6"}, "F6", "/press f6", DrivingShortcutCategory::QuickMessages, false},
    {"msg_f7", {"Hızlı mesaj F7", "Quick message F7"}, "F7", "/press f7", DrivingShortcutCategory::QuickMessages, false},
    {"msg_f8", {"Hızlı mesaj F8", "Quick message F8"}, "F8", "/press f8", DrivingShortcutCategory::QuickMessages, false},
}};

inline constexpr int shortcutIndexHeadFlash = 11;
inline constexpr int shortcutIndexPitLimiter = 39;

inline constexpr std::uint32_t dlFullBeam = 1u << 1;
inline constexpr std::uint32_t dlPitSpeed = 1u << 3;
inline constexpr std::uint32_t dlSignalL = 1u << 5;
inline constexpr std::uint32_t dlSignalR = 1u << 6;
inline constexpr std::uint32_t dlFogRear = 1u << 12;
inline constexpr std::uint32_t dlFogFront = 1u << 13;
inline constexpr std::uint32_t dlDipped = 1u << 14;
inline constexpr std::uint32_t dlSidelights = 1u << 16;

struct DrivingShortcutCategoryRange {
  LocalizedText label;
  int first = 0;
  int count = 0;
};

inline constexpr std::array<DrivingShortcutCategoryRange, 4> drivingShortcutCategories{{
    {{"Işıklar", "Lights"}, 0, 12},
    {{"Görüş / HUD", "View / HUD"}, 12, 17},
    {{"Yarış", "Race"}, 29, 13},
    {{"Mesajlar", "Messages"}, 42, 8},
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
  constexpr int total = int(drivingShortcuts.size()) + 1; // -1 (Off) + 0..49
  const int pos = std::clamp(current + 1, 0, total - 1);
  const int next = ((pos + step) % total + total) % total;
  return next - 1;
}

inline int jumpDrivingShortcutCategory(int current, int step) {
  constexpr int stopCount = int(drivingShortcutCategories.size()) + 1;
  int stops[stopCount]{drivingShortcutNone};
  int bucket = 0;
  for (int c = 0; c < int(drivingShortcutCategories.size()); ++c) {
    stops[c + 1] = drivingShortcutCategories[c].first;
    if (current >= drivingShortcutCategories[c].first &&
        current < drivingShortcutCategories[c].first + drivingShortcutCategories[c].count)
      bucket = c + 1;
  }
  const int next = ((bucket + step) % stopCount + stopCount) % stopCount;
  return stops[next];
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
  static constexpr int tabCount = 5; // 0: Quick stick, 1: Lights, 2: View/HUD, 3: Race, 4: Messages
  int tab = 0;
  std::array<int, 4> row{0, 0, 0, 0};

  void reset() { tab = 0; }

  void switchTab(int step) {
    tab = ((tab + step) % tabCount + tabCount) % tabCount;
  }

  void moveRow(int step) {
    if (tab <= 0 || tab > 4 || !step)
      return;
    const int count = drivingShortcutCategories[tab - 1].count;
    row[tab - 1] = ((row[tab - 1] + step) % count + count) % count;
  }

  int activeShortcutIndex() const {
    if (tab <= 0 || tab > 4)
      return drivingShortcutNone;
    const auto &cat = drivingShortcutCategories[tab - 1];
    const int clamped = std::clamp(row[tab - 1], 0, cat.count - 1);
    return cat.first + clamped;
  }
};

enum class IndicatorState : unsigned char { Off = 0, Left = 1, Right = 2, Hazard = 3 };

struct IndicatorToggleTracker {
  static constexpr std::uint32_t dlSignalL = ::pad::dlSignalL;
  static constexpr std::uint32_t dlSignalR = ::pad::dlSignalR;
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

struct HeadlightFlashState {
  static constexpr double flashDurationSeconds = 0.24;

  bool active = false;
  double restoreAt = 0.0;
  const char *restoreCommand = nullptr;

  void reset() {
    active = false;
    restoreAt = 0.0;
    restoreCommand = nullptr;
  }

  const char *trigger(std::uint32_t showLights, double now) {
    if (active) {
      restoreAt = now + flashDurationSeconds;
      return nullptr;
    }
    if (showLights & dlFullBeam)
      restoreCommand = "/light head high";
    else if (showLights & dlDipped)
      restoreCommand = "/light head low";
    else if (showLights & dlSidelights)
      restoreCommand = "/light head side";
    else
      restoreCommand = "/light head off";
    active = true;
    restoreAt = now + flashDurationSeconds;
    return (showLights & dlFullBeam) ? "/light head low" : "/light head high";
  }

  const char *pollRestore(double now) {
    if (!active || now < restoreAt)
      return nullptr;
    const char *cmd = restoreCommand;
    reset();
    return cmd;
  }
};

struct DangerousShortcutGuard {
  static constexpr double confirmWindowSeconds = 2.0;

  int pendingIndex = drivingShortcutNone;
  double pendingUntil = 0.0;

  void reset() {
    pendingIndex = drivingShortcutNone;
    pendingUntil = 0.0;
  }

  bool checkOrArm(int shortcutIndex, double now) {
    if (shortcutIndex < 0 || shortcutIndex >= int(drivingShortcuts.size()) ||
        !drivingShortcuts[shortcutIndex].guardConfirm)
      return true;
    if (pendingIndex == shortcutIndex && now <= pendingUntil) {
      reset();
      return true;
    }
    pendingIndex = shortcutIndex;
    pendingUntil = now + confirmWindowSeconds;
    return false;
  }
};

inline bool drivingShortcutLiveActive(int shortcutIndex, std::uint32_t showLights,
                                      IndicatorState trackedInd) {
  switch (shortcutIndex) {
  case 0: return trackedInd == IndicatorState::Left;
  case 1: return trackedInd == IndicatorState::Right;
  case 2: return trackedInd == IndicatorState::Hazard;
  case 4: return (showLights & (dlDipped | dlFullBeam)) != 0;
  case 5: return (showLights & (dlSidelights | dlDipped | dlFullBeam)) != 0;
  case 6: return (showLights & dlFullBeam) != 0;
  case 7: return (showLights & dlFogFront) != 0;
  case 8: return (showLights & dlFogRear) != 0;
  case shortcutIndexPitLimiter: return (showLights & dlPitSpeed) != 0;
  default: return false;
  }
}
} // namespace pad
