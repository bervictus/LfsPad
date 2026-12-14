#pragma once
#include "car_specs.hpp"
#include "controller_axes.hpp"
#include "core.hpp"
#include "driving_presets.hpp"
#include "driving_shortcuts.hpp"
#include "native_options.hpp"
#include "runtime.hpp"
#include "steering_help.hpp"
#include <array>
#include <atomic>
#include <cstdint>
#include <imgui.h>
#include <initializer_list>
#include <mutex>
#include <string>
#include <vector>
#include <xinput.h>

namespace pad {
enum class ListKind { None, Replays, Servers, Mods, Setups, Colours, Skins };
struct ListItem {
  int item;
  unsigned value;
  uintptr_t text;
};
struct ListView {
  ListKind kind = ListKind::None;
  std::vector<ListItem> entries;
  int first = 0, visible = 0, total = 0, columns = 1;
  Rect scrollUp{}, scrollDown{};
};
struct ListSelection {
  unsigned value = 0, labelHash = 0;
  int first = 0;
};

enum class OverlayClick {
  None,
  UpdateAccept,
  UpdateLater,
  KeyboardFirst
};
struct OverlayTarget {
  RECT rect{};
  OverlayClick action{};
};

struct KeyboardSelection {
  int row = 0, col = 0;
  bool upper = false, symbols = false;
  float preferredX = -1;
};

struct Config : InputSettings {
  Language language = Language::Turkish;
  int slot = -1;
  bool diagnostics = false;
  bool autoUpdate = true;

  bool operator==(const Config &other) const {
    return InputSettings::operator==(other) &&
           language == other.language &&
           slot == other.slot &&
           autoUpdate == other.autoUpdate;
  }
  bool operator!=(const Config &other) const { return !(*this == other); }
};

enum Action {
  Confirm,
  Back,
  Secondary,
  Keyboard,
  PreviousTab,
  NextTab,
  Menu,
  CursorMode
};
enum PadButton {
  PadA,
  PadB,
  PadX,
  PadY,
  PadLB,
  PadRB,
  PadStart,
  PadBack,
  PadR3,
  PadL3,
  PadUp,
  PadDown,
  PadLeft,
  PadRight,
  PadDirections,
  PadLT,
  PadRT,
  PadLeftStick,
  PadRightStick
};
enum SettingRow {
  controllerSetting,
  deadzoneSetting,
  cursorSpeedSetting,
  rumbleSetting,
  steeringSetting,
  steeringHelpSetting,
  quickMenuSetting,
  secondaryModifierSetting,
  longPressModeSetting,
  drivingShortcutsModeSetting,
  firstBindingSetting,
  firstDrivingShortcutSetting = firstBindingSetting + 8,
  firstDrivingFeelSetting = firstDrivingShortcutSetting + 8,
  settingCount = firstDrivingFeelSetting + 8
};
static_assert(settingCount <= 100, "SettingRow indices must stay within nativeOptions action stride");

enum class UpdateView { Idle, Checking, Offer, Downloading, Current, Failed };

struct HudHint {
  int button;
  const char *action;
  int second = -1;
  ImU32 colour = IM_COL32(245, 245, 245, 255);
};

inline constexpr std::array<std::uint16_t, PadRight + 1> physical = {
    XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_Y,
    XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER,
    XINPUT_GAMEPAD_START, XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_RIGHT_THUMB,
    XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_DOWN,
    XINPUT_GAMEPAD_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_RIGHT};
inline constexpr std::uint16_t dpad =
    XINPUT_GAMEPAD_DPAD_UP | XINPUT_GAMEPAD_DPAD_DOWN |
    XINPUT_GAMEPAD_DPAD_LEFT | XINPUT_GAMEPAD_DPAD_RIGHT;
inline constexpr const char *buttonNames[] = {
    "A", "B", "X", "Y", "LB", "RB", "Start", "Back", "R3", "L3"};
inline constexpr const wchar_t *bindingKeys[] = {
    L"Confirm", L"Back", L"Secondary", L"Keyboard", L"PreviousTab",
    L"NextTab", L"Menu", L"CursorMode"};
inline constexpr std::array<std::uint16_t, 10> quickMasks = {
    0,
    XINPUT_GAMEPAD_BACK,
    XINPUT_GAMEPAD_LEFT_THUMB,
    XINPUT_GAMEPAD_RIGHT_THUMB,
    XINPUT_GAMEPAD_A,
    XINPUT_GAMEPAD_B,
    XINPUT_GAMEPAD_X,
    XINPUT_GAMEPAD_Y,
    XINPUT_GAMEPAD_LEFT_SHOULDER,
    XINPUT_GAMEPAD_RIGHT_SHOULDER};
inline constexpr std::array<unsigned, 10> quickDirectInputBits = {
    0, 1u << 6, 1u << 8, 1u << 9, 1u << 0, 1u << 1, 1u << 2, 1u << 3, 1u << 4, 1u << 5};
inline constexpr std::array<int, 10> quickPadButtons = {
    -1, PadBack, PadL3, PadR3, PadA, PadB, PadX, PadY, PadLB, PadRB};
inline constexpr std::array<std::uint16_t, 6> secondaryModMasks = {
    0,
    XINPUT_GAMEPAD_LEFT_SHOULDER,
    XINPUT_GAMEPAD_RIGHT_SHOULDER,
    XINPUT_GAMEPAD_LEFT_THUMB,
    XINPUT_GAMEPAD_RIGHT_THUMB,
    XINPUT_GAMEPAD_BACK};
inline constexpr std::array<unsigned, 6> secondaryModDirectInputBits = {
    0, 1u << 4, 1u << 5, 1u << 8, 1u << 9, 1u << 6};
inline constexpr std::array<int, 6> secondaryModPadButtons = {
    -1, PadLB, PadRB, PadL3, PadR3, PadBack};
// XUSB DirectInput button instances, indexed into the physical button table.
inline constexpr int meterButtonOrder[] = {0, 1, 2, 3, 4, 5, 7, 6, 9, 8};

inline constexpr ImU32 meterActive = IM_COL32(78, 223, 186, 255),
                       meterMuted = IM_COL32(166, 185, 202, 255),
                       meterWarning = IM_COL32(255, 210, 90, 255);

inline constexpr std::array<unsigned, SettingsNavigation::mainRightCount> mainRightActions{
    nativeOptions::OpenBindings, nativeOptions::OpenDrivingShortcuts,
    nativeOptions::OpenDrivingFeel, nativeOptions::TestVibration};
inline constexpr std::array<unsigned, SettingsNavigation::bindingsRightCount> bindingsRightActions{
    nativeOptions::ResetBindings, nativeOptions::BackToMain};
inline constexpr std::array<unsigned, SettingsNavigation::drivingRightCount> drivingRightActions{
    nativeOptions::ResetDrivingShortcuts, nativeOptions::BackToMain};
inline constexpr std::array<unsigned, SettingsNavigation::drivingFeelRightCount> drivingFeelRightActions{
    nativeOptions::ApplyPresetRoad, nativeOptions::ApplyPresetFormula,
    nativeOptions::ApplyPresetDrift, nativeOptions::ApplyPresetRaw,
    nativeOptions::BackToMain};

// Shared state owned by runtime.cpp
extern unsigned char *imageBase;
extern HWND window;
extern std::mutex overlayMutex;
extern std::array<OverlayTarget, 62> overlayTargets, nextOverlayTargets;
extern RECT overlayShield, nextOverlayShield;
extern OverlayClick overlayClick, overlayPress;
extern bool overlayOwnsLeft;
extern bool diagnosticsEnabled;
extern Config cfg;
extern int inputSlot;
extern ControllerId activeSlot;
extern bool playStationCaptions;
extern bool missingSlot, settingsSaveFailed;
extern bool settings, cursorMode, keyboard, manualKeyboard, adjustingSlider;
extern int selected;
extern SettingsNavigation settingsNav;
extern Rect settingsFocusRect;
extern bool settingsFocusValid, settingsConnected, rumbleZeroNotice;
extern const char *settingsProfileVersion;
extern std::string settingsCarCode;
extern DWORD vibrationPreviewResult;

struct DrivingHudSnapshot {
  bool freshTelemetry = false;
  bool hasWheels = false;
  bool assistActive = false;
  SteeringHelp assistMode = SteeringHelp::Off;
  float lockLimit = 1.f;
  float correction = 0.f;
  float sentSteering = 0.f;
  std::array<float, 4> wheelSlip{};
  std::array<bool, 4> wheelTouching{};
  bool frontBrakeLockup = false;
  float rumbleLeft = 0.f, rumbleRight = 0.f;
  unsigned char gear = 1;
  float rpmNormalized = 0.f;
  bool shiftLight = false;
  bool pitLimiter = false;
  bool softAbsActive = false;
  std::array<char, 8> carCode{};
};
extern KeyboardSelection gameKeys;
extern bool inlineText, activeTextRectValid, gameTextEntry, dismissedText;
extern Rect activeTextRect;
extern std::uint32_t activeTextSignature;
extern ButtonGate gate;
extern BindingCapture bindingCapture;
extern Repeat repeat[4];
extern bool stickArmed;

// Shared state owned by menu_nav.cpp
extern std::vector<Item> items;
extern ListView list;
extern std::array<ListView, 3> garageLists;
extern ListKind scrollKind, previousList;
extern int garageViewerItem;
extern bool garageViewer, garageRoot, garageSkins, garageModal;
extern Rect viewerArea;
extern std::atomic<bool> viewerDrag, colourDragging;
extern bool colourMoved, editingGarageColour;
extern POINT colourDestination;
extern double colourDragTime;
extern unsigned garageReturnCallback, garageReturnValue;
extern int garageReturnType;
extern uintptr_t garageSkinPrefix, garageSkinName;
extern std::string lastGarageSkin;
extern std::array<ListSelection, 4> listSelections;
extern int scrollTarget, scrollSlot, sentOffset;
extern double scrollSentAt;
extern bool restoreAfterScroll;
extern int mainMenuInitial, raceFinishItem, raceResumeItem, optionsInitial;
extern bool pedalCalibration, nativeButtonAssignment;
extern unsigned mainMenuSelection;
extern std::atomic<bool> mouseDown, cursorDragging;
extern double mouseRelease;

// Shared state owned by updater.cpp
extern UpdateView updateView;
extern bool updateAutomatic, updateAccept;
extern std::string updateVersion;

inline const char *text(const char *turkish, const char *english) {
  return LocalizedText{turkish, english}.get(cfg.language);
}
inline std::uint16_t binding(Action a) { return physical[cfg.bindings[a]]; }
inline ListView &garageList(ListKind kind) {
  return garageLists[size_t(kind) - size_t(ListKind::Setups)];
}

// runtime.cpp helpers
const char *buttonCaption(int index);
const char *bindingName(Action a);
const char *quickButtonCaption();
const char *secondaryModifierCaption();
void blockMenuInput();

// config.cpp
void loadConfig();
bool saveConfig();

// updater.cpp
bool updateBusy();
void closeUpdateWorker();
bool startUpdate(bool install, bool automatic);
void pollUpdate(bool safeToExit, ULONGLONG now);
void drawUpdate(float width, float height, bool canInstallOffer);

// menu_nav.cpp
bool hasCallback(const NativeItem &item, uintptr_t rva);
bool validMenuRect(const Rect &r);
void clearGatheredState();
bool gather(const LfsBuildProfile &profile, uintptr_t modal, bool inGarageMode);
void recordSyntheticPointer(int screenX, int screenY);
void moveSyntheticCursor(int screenX, int screenY);
bool isRecentSyntheticPointer(int screenX, int screenY, ULONGLONG now);
int itemAtPoint(float clientX, float clientY, float width, float height);
int nearestItemToPoint(float clientX, float clientY, float width, float height);
void releaseMouse();
void clickAt(float x, float y, bool right = false, bool hold = false);
void activate(const Item &item, float width, float height);
void wheel(int amount);
POINT moveMenuCursor(float rx, float ry, float width, float height, float dt,
                     bool hoverAssist = false, int *hoveredOut = nullptr);
int listSlot(int item, const ListView &view = list);
std::string nativeLabel(uintptr_t addressValue);
void rememberList(int slot);
int restoreList();
void beginListScroll(int target, int slot, ListKind kind);
void cancelListScroll();
void updateListScroll(float width, float height, double time);
const ListView &focusedList();
bool moveList(Direction direction);
bool isGarageColourSlider(const LfsBuildProfile &profile, const Item &item);
int garageEntryFocus(const LfsBuildProfile &profile);
int findOptionsButton(const LfsBuildProfile &profile, bool raceMenu, uintptr_t modal);
void adjustGarageColour(const LfsBuildProfile &profile, const Item &item,
                        int direction, float width, float height);
void moveGarageViewer(float x, float y, int zoom, float width, float height,
                      float dt, double time);
void character(wchar_t ch);
void releaseKeys(bool all = false);
void recordSyntheticKey();
bool isRecentSyntheticKey(ULONGLONG now);

// hud.cpp
ImVec2 pixel(float x, float y);
void label(float x, float y, const char *s,
           ImU32 col = IM_COL32(245, 245, 245, 255));
RECT hitRect(ImVec2 a, ImVec2 b);
void hudLabel(float x, float y, const char *value,
              ImU32 colour = IM_COL32(245, 245, 245, 255));
void panel(float l, float t, float r, float b);
float glyphWidth(int button);
void drawButtonGlyph(float x, float y, int button,
                     ImU32 colour = IM_COL32(245, 245, 245, 255));
const char *hudButtonCaption(int button);
float hudButtonWidth(int button);
void drawHudButton(float x, float y, int button, ImU32 colour);
void drawCornerHints(float width, float height, bool right,
                     std::initializer_list<HudHint> hints);
void executeDrivingShortcut(int index, double now);
void resetDrivingShortcutRuntime();
void observeDrivingLights(std::uint32_t showLights, double now);
void pollDrivingShortcutEffects(double now);
void showDrivingToast(std::string message, double now, double duration = 1.8);
void clearDrivingToast();
bool drivingToastVisible(double now);
void drawDrivingToast(float width, float height);
void drawDrivingTelemetryHud(float width, float height, const DrivingHudSnapshot &hud);
void drawQuickMenu(float width, float height, QuickAction selection,
                   const QuickHubState &hub, bool sticky);
void applyQuickAction(QuickAction action);
void drawReplay(float width, float height, const ReplayState &replay);
void drawRecovery(float width, float height, RecoveryPhase phase,
                  RaceSession session, bool connected, bool canResume);
void drawFinishHold(const Item &item, float width, float progress);

// keyboard.cpp
std::string utf8(const std::wstring &s);
void moveKeyboard(KeyboardSelection &keys, const bool (&nav)[4], bool next);
void closeGameKeyboard(bool submit);
void keyAction();
bool selectClickedKey(KeyboardSelection &keys, OverlayClick click);
void drawKeyboard(float width, float height);

// settings_ui.cpp
void syncAllSliders();
void adjustSetting(int row, int direction);
} // namespace pad
