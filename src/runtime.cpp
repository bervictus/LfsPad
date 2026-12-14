#include "runtime_state.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <imgui_impl_dx11.h>

namespace pad {
unsigned char *imageBase = (unsigned char *)GetModuleHandleW(nullptr);
HWND window = nullptr;
static WNDPROC previousWndProc = nullptr;
std::mutex overlayMutex;
static std::mutex renderMutex;
std::array<OverlayTarget, 62> overlayTargets, nextOverlayTargets;
OverlayClick overlayClick = OverlayClick::None, overlayPress = OverlayClick::None;
bool overlayOwnsLeft = false;
RECT overlayShield{}, nextOverlayShield{};
static std::atomic<bool> assignmentFocusLost{false};
static std::atomic<bool> focusLostPending{false};
static std::atomic<bool> physicalKeyOrClick{false};
static std::atomic<bool> physicalMouseMoved{false};
static std::atomic<int> physicalMouseClientX{0}, physicalMouseClientY{0};
static std::atomic<bool> physicalMouseHasPos{false};
bool diagnosticsEnabled = false;
static HoldConfirm finishHold;
static std::atomic<bool> updateModalActive{false};
static std::atomic<int> updateModalKey{0};
static bool updateOfferAcknowledged = false;
#ifdef LFSPAD_DEV_DIAGNOSTICS
static std::atomic<unsigned> diagnosticKeys{0};
static double diagnosticFinishUntil = 0;
#endif
static void cancelFinishHold() {
  finishHold.cancel();
#ifdef LFSPAD_DEV_DIAGNOSTICS
  diagnosticFinishUntil = 0;
#endif
}
static void shutdownRuntime();

static LRESULT CALLBACK windowProc(HWND h, UINT message, WPARAM w, LPARAM l) {
  const bool syntheticMsg =
      static_cast<std::uintptr_t>(GetMessageExtraInfo()) == syntheticInputTag;
  if (message == WM_CLOSE && !nativeOptions::hasExitFlag())
    nativeOptions::closeForExit();
  if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK || message == WM_LBUTTONUP) {
    const POINT p{short(LOWORD(l)), short(HIWORD(l))};
    std::lock_guard<std::mutex> lock(overlayMutex);
    bool overlayConsumed = false;
    if (message != WM_LBUTTONUP) {
      for (const auto &target : overlayTargets)
        if (target.action != OverlayClick::None && PtInRect(&target.rect, p))
          overlayConsumed = true;
      if (!overlayConsumed && PtInRect(&overlayShield, p))
        overlayConsumed = true;
    }
    if (!syntheticMsg && message != WM_LBUTTONUP && !overlayConsumed) {
      physicalMouseClientX.store(p.x);
      physicalMouseClientY.store(p.y);
      physicalMouseHasPos.store(true);
      physicalKeyOrClick.store(true);
    }
    if (message == WM_LBUTTONUP && overlayOwnsLeft) {
      if (overlayPress != OverlayClick::None)
        for (const auto &target : overlayTargets)
          if (target.action == overlayPress && PtInRect(&target.rect, p))
            overlayClick = target.action;
      overlayPress = OverlayClick::None;
      overlayOwnsLeft = false;
      return 0;
    }
    if (message != WM_LBUTTONUP) {
      overlayOwnsLeft = false;
      overlayPress = OverlayClick::None;
      for (const auto &target : overlayTargets)
        if (target.action != OverlayClick::None && PtInRect(&target.rect, p)) {
          overlayPress = target.action;
          overlayOwnsLeft = true;
          return 0;
        }
      if (PtInRect(&overlayShield, p)) {
        overlayOwnsLeft = true;
        return 0;
      }
    }
  } else if (!syntheticMsg &&
             (message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN || message == WM_MOUSEWHEEL)) {
    if (message != WM_MOUSEWHEEL) {
      physicalMouseClientX.store(short(LOWORD(l)));
      physicalMouseClientY.store(short(HIWORD(l)));
      physicalMouseHasPos.store(true);
    }
    physicalKeyOrClick.store(true);
  } else if (!syntheticMsg && message == WM_MOUSEMOVE) {
    const int cx = short(LOWORD(l));
    const int cy = short(HIWORD(l));
    POINT sp{cx, cy};
    ClientToScreen(h, &sp);
    const bool recentSynth = isRecentSyntheticPointer(sp.x, sp.y, GetTickCount64());
    bool overOverlay = false;
    if (!recentSynth) {
      const POINT cp{cx, cy};
      std::lock_guard<std::mutex> lock(overlayMutex);
      for (const auto &target : overlayTargets)
        if (target.action != OverlayClick::None && PtInRect(&target.rect, cp)) {
          overOverlay = true;
          break;
        }
      if (!overOverlay && PtInRect(&overlayShield, cp))
        overOverlay = true;
    }
    if (shouldRecordPhysicalMouseMove(syntheticMsg, recentSynth, overOverlay)) {
      physicalMouseClientX.store(cx);
      physicalMouseClientY.store(cy);
      physicalMouseHasPos.store(true);
      physicalMouseMoved.store(true);
    }
  }
#ifdef LFSPAD_DEV_DIAGNOSTICS
  int diagnosticIndex = w >= '1' && w <= '9' ? int(w - '1')
                        : w == 'M'           ? 9
                        : w == 'H'           ? 10
                        : w == 'N'           ? 11
                        : w == 'I'           ? 12
                        : w == 'U'           ? 13
                        : w == 'J'           ? 14
                        : w == 'K'           ? 15
                        : w == 'Q'           ? 16
                        : w == 'T'           ? 17
                        : w == 'G'           ? 18
                        : w == 'R'           ? 19
                                             : -1;
  if (diagnosticsEnabled &&
      (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) &&
      diagnosticIndex >= 0 && (GetKeyState(VK_CONTROL) & 0x8000) &&
      (GetKeyState(VK_SHIFT) & 0x8000) && !(l & (1L << 30))) {
    diagnosticKeys.fetch_or(1u << diagnosticIndex);
    return 0;
  }
#endif
  if (!syntheticMsg && updateModalActive.load()) {
    if ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) &&
        (w == VK_ESCAPE || w == VK_RETURN)) {
      if (!(l & (1L << 30)))
        updateModalKey.store(w == VK_ESCAPE ? 1 : 2);
      return 0;
    }
    if (message == WM_CHAR && (w == VK_ESCAPE || w == VK_RETURN))
      return 0;
  }
  if (!syntheticMsg &&
      ((message == WM_CHAR && !isRecentSyntheticKey(GetTickCount64())) ||
       ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) &&
        w != VK_PACKET && w != VK_SHIFT && w != VK_CONTROL && w != VK_MENU &&
        w != VK_LWIN && w != VK_RWIN && w != VK_CAPITAL && w != VK_NUMLOCK &&
        w != VK_SCROLL))) {
    physicalKeyOrClick.store(true);
  }
  // LFS asks for confirmation on WM_CLOSE/SC_CLOSE. Cancelling that dialog
  // must leave the mod running; only destruction actually ends the session.
  if (message == WM_DESTROY || message == WM_NCDESTROY) {
    const WNDPROC orig = previousWndProc;
    shutdownRuntime();
    return orig ? CallWindowProcA(orig, h, message, w, l)
                : DefWindowProcA(h, message, w, l);
  }
  if (message == WM_ACTIVATEAPP && !w) {
    {
      std::lock_guard<std::mutex> lock(overlayMutex);
      overlayPress = overlayClick = OverlayClick::None;
      overlayOwnsLeft = false;
    }
    assignmentFocusLost.store(true);
    focusLostPending.store(true);
    stopMotors();
    stopAllTriggerFeedback();
#ifdef LFSPAD_DEV_DIAGNOSTICS
    diagnosticKeys.store(0);
    diagnosticDrivingPov.store(0xffffffff);
#endif
    releaseKeys(true);
    releaseMouse();
    captureButtons.store(false);
    captureRaceAxes.store(false);
    updateModalActive.store(false);
    updateModalKey.store(0);
    steeringAssist.store(0);
    steeringDeadzone.store(0);
    pedalConfig.store(0);
    secondaryLayerButtons.store(0);
    tapReplayButtons.store(0);
    captureQuickInput.store(0);
    monitorInput.store(false);
    pedalSlot.store(-1);
    nativePedals.store(0);
  }
  return CallWindowProcA(previousWndProc, h, message, w, l);
}

static IDXGISwapChain *activeSwap = nullptr;
static ID3D11Device *device = nullptr;
static ID3D11DeviceContext *context = nullptr;
static ID3D11RenderTargetView *target = nullptr;
static bool initialized = false;
bool cursorMode = false, autoCursorMode = false, settings = false, keyboard = false,
     manualKeyboard = false;
bool adjustingSlider = false;
int selected = -1;
SettingsNavigation settingsNav;
Rect settingsFocusRect{};
bool settingsFocusValid = false, settingsConnected = false, rumbleZeroNotice = false;
const char *settingsProfileVersion = nullptr;
std::string settingsCarCode;
KeyboardSelection gameKeys;
bool inlineText = false, activeTextRectValid = false, gameTextEntry = false,
     dismissedText = false;
Rect activeTextRect{};
std::uint32_t activeTextSignature = 0;
static bool rfsCursor = false;
ControllerId activeSlot = -1;
bool playStationCaptions = false;
DWORD vibrationPreviewResult = ERROR_CANCELLED;
static std::uint32_t screenStamp = 0;
ButtonGate gate;
BindingCapture bindingCapture;
Repeat repeat[4];
static double previousTime = 0;
static bool wasMenu = false, wasForeground = false, wasConnected = false;
static bool wasSelectionInList = false;
bool stickArmed = false;
static unsigned ticks = 0;
int inputSlot = -1;
bool missingSlot = false;
bool settingsSaveFailed = false;
Config cfg;
static bool sliderSavePending = false;
static double sliderSaveAt = 0.0;

static bool isBindingSetting() {
  return settingsNav.view == SettingsView::Bindings &&
         settingsNav.column == SettingsColumn::Left;
}

namespace {
struct ControllerPoll {
  XINPUT_STATE state{};
  ControllerId oldSlot = -1;
  bool connected = false;
  bool lostPad = false;
  bool singlePad = false;
  bool native = false;
  int padCount = 0;
  std::uint32_t nativeVidPid = 0;
};

struct ScreenSelectionInfo {
  bool layoutChanged = false;
  bool newList = false;
  bool inList = false;
  bool screenChanged = false;
  bool enteredRaceMenu = false;
  bool raceFocusPreserved = false;
};

NativeItemIdentity prevNativeSelection;

struct FrameInputs {
  std::uint16_t buttons = 0, pressed = 0, held = 0;
  float lx = 0, ly = 0;
  bool confirm = false, back = false, menuPressed = false;
  bool nav[4]{};
  unsigned diagnostic = 0;
  bool diagnosticAssign = false;
  bool diagnosticNext = false;
  bool diagnosticConfirm = false;
  bool diagnosticKeyboard = false;
};

struct QuickHubRuntime {
  double heldAt = 0;
  bool open = false;
  bool sticky = false;
  bool stickArmed = false;
  bool drain = false;
  bool chordConsumed = false;
  bool stickNavArmed = true;
  QuickAction action = QuickAction::None;
  QuickHubState hub;
  Repeat navRepeat[2];
#ifdef LFSPAD_DEV_DIAGNOSTICS
  bool diagnosticQuick = false;
#endif
};

struct DrivingRuntime {
  DrivingRumble rumble;
  bool hadTelemetry = false;
  bool hadWheelTelemetry = false;
  bool steeringArmed = false;
  ControllerId lastRumbleController = -1;
  unsigned telemetryOwner = 0;
  ULONGLONG ownDrivingStarted = 0;
  SteeringHelpState steeringHelp;
  SoftAbsState softAbs;
  unsigned steeringPlayer = 0;
  unsigned steeringGeneration = 0;
  std::string steeringCarCode;
  std::string redlineCarCode;
  float observedRedline = float(defaultCarRedlineRadPerSec);
  ControllerId lastTriggerController = -1;
  bool triggerFeedbackActive = false;
  DrivingHudSnapshot hudSnapshot;
  double rumblePreviewUntil = 0;
  ControllerId rumblePreviewSlot = -1;
};

QuickHubRuntime quickState;
DrivingRuntime drivingState;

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

void flushPendingSliderSave(double now, bool force = false) {
  if (sliderSavePending && (force || now >= sliderSaveAt))
    persistSettingsNow();
}

bool rfsModulePresent(double time) {
  static bool present = false;
  static double nextCheck = 0;
  if (!present && time >= nextCheck) {
    present = GetModuleHandleW(L"rfs.dll") != nullptr;
    nextCheck = time + 2.0;
  }
  return present;
}

ControllerPoll pollActiveController(double time) {
  updateNativeControllers(time);
  ControllerPoll out;
  static int xinputCount = 0;
  static double checkPads = 0;
  out.oldSlot = activeSlot;
  if (inputSlot >= 0 &&
      (inputSlot != nativePreference || !isNativeController(activeSlot)))
    activeSlot = controllerForPreference(inputSlot, activeSlot);
  const auto controllerStatus = readController(activeSlot, out.state);
  out.connected = controllerStatus == ERROR_SUCCESS;
  out.lostPad = wasConnected && out.oldSlot == activeSlot &&
                controllerStatus == ERROR_DEVICE_NOT_CONNECTED;
  if (!out.connected && inputSlot == nativePreference) {
    activeSlot = controllerForPreference(inputSlot, activeSlot);
    out.connected = readController(activeSlot, out.state) == ERROR_SUCCESS;
  }
  if (!out.connected && inputSlot < 0) {
    static double nextScan = 0;
    if (time >= nextScan) {
      nextScan = time + 1;
      for (int i = 0; i < 4; ++i)
        if (readXInputController(i, out.state) == ERROR_SUCCESS) {
          activeSlot = i;
          out.connected = true;
          break;
        }
      if (!out.connected) {
        activeSlot = controllerForPreference(nativePreference, activeSlot);
        out.connected = readController(activeSlot, out.state) == ERROR_SUCCESS;
      }
    }
  }
  if (!out.connected)
    out.state = {};
  if (time >= checkPads || out.connected != wasConnected || out.oldSlot != activeSlot) {
    checkPads = time + 1;
    xinputCount = 0;
    for (int slot = 0; slot < 4; ++slot) {
      XINPUT_STATE other{};
      if (readXInputController(slot, other) == ERROR_SUCCESS)
        ++xinputCount;
    }
  }
  out.padCount = xinputCount + nativeControllerCount();
  out.singlePad = out.connected && out.padCount == 1;
  out.native = isNativeController(activeSlot);
  playStationCaptions = out.native && controllerUsesPlayStationButtons(activeSlot);
  out.nativeVidPid = out.native ? controllerVidPid(activeSlot) : 0;
  if (out.connected != wasConnected || out.oldSlot != activeSlot)
    log("%s connected=%d device=%lld", out.native ? "Native gamepad" : "XInput",
        out.connected, static_cast<long long>(activeSlot));
  return out;
}

ScreenSelectionInfo updateScreenSelection(const LfsBuildProfile *profile, bool menu,
                                          bool raceMenu, bool wasGarageRoot,
                                          bool wasGarageViewer, bool foreground,
                                          bool allowAutoScroll) {
  ScreenSelectionInfo out;
  std::uint32_t stamp = 2166136261u;
  for (const auto &item : items) {
    stamp = (stamp ^ item.signature) * 16777619u;
    unsigned f[4];
    std::memcpy(f, &item.rect, 16);
    for (auto x : f)
      stamp = (stamp ^ x) * 16777619u;
  }
  out.layoutChanged = stamp != screenStamp;
  out.newList = list.kind != previousList;
  out.inList = list.kind != ListKind::None;
  const bool garageScrolling = scrollTarget >= 0 && scrollKind >= ListKind::Setups &&
                               (garageRoot || garageSkins);
  static bool wasRaceMenu = false;
  out.enteredRaceMenu = raceMenu && !wasRaceMenu;
  out.screenChanged = out.newList || wasGarageViewer != garageViewer ||
                      (out.layoutChanged && !out.inList && !garageScrolling);
  screenStamp = stamp;
  if (out.screenChanged || (menu && !wasMenu)) {
    const bool keepColour = editingGarageColour && wasGarageRoot && garageRoot;
    adjustingSlider = false;
    editingGarageColour = false;
    selected = items.empty() ? -1 : 0;
    // The entry screen has news links before its menu buttons. Recognise its
    // actual callback/value, rather than applying a geometry guess to lists.
    if (mainMenuInitial >= 0)
      selected = mainMenuInitial;
    if (optionsInitial >= 0)
      selected = optionsInitial;
    if (raceMenu && !out.enteredRaceMenu) {
      const int nativeCount = (profile && profile->buttonTable && profile->buttonCount)
          ? *reinterpret_cast<const int *>(imageBase + profile->buttonCount)
          : 0;
      const auto *nativeTable = (profile && profile->buttonTable)
          ? reinterpret_cast<const NativeItem *>(imageBase + profile->buttonTable)
          : nullptr;
      const auto res = resolveRaceMenuSelection(
          false, prevNativeSelection, items, nativeTable, nativeCount, raceResumeItem);
      selected = res.selected;
      out.raceFocusPreserved = res.raceFocusPreserved;
    } else if (out.enteredRaceMenu && raceResumeItem >= 0) {
      selected = raceResumeItem;
    }
    if (profile && (garageRoot || garageSkins)) {
      const int entry = garageRoot && wasGarageViewer && garageViewerItem >= 0
                            ? garageViewerItem : garageEntryFocus(*profile);
      if (entry >= 0) {
        selected = entry;
        adjustingSlider = editingGarageColour =
            keepColour && isGarageColourSlider(*profile, items[entry]);
      }
    }
    for (auto &r : repeat)
      r = {};
  }
  if (out.newList || !foreground || !menu) {
    cancelListScroll();
  }
  if (shouldRestoreListFocus(menu, out.inList, scrollTarget >= 0, out.newList,
                             out.layoutChanged, wasSelectionInList, selected,
                             int(items.size()))) {
    const int restored = restoreList();
    if (restored >= 0)
      selected = list.entries[restored].item;
    else if (out.newList) {
      selected = list.entries.front().item;
      const auto &saved = listSelections[size_t(list.kind)];
      if (allowAutoScroll && foreground && saved.labelHash && list.total &&
          saved.first != list.first && saved.first <= list.total - list.visible) {
        beginListScroll(saved.first, 0, list.kind);
        restoreAfterScroll = true;
      }
    }
  }
  if (selected >= int(items.size()))
    selected = items.empty() ? -1 : 0;
  wasRaceMenu = raceMenu;
  return out;
}

FrameInputs readFrameInputs(const ControllerPoll &ctrl, bool foreground, bool menu,
                            bool lostAssignmentFocus, bool reset, double time) {
  FrameInputs in;
  in.buttons = ctrl.state.Gamepad.wButtons;
  in.pressed = gate.update(in.buttons, reset || !foreground || !ctrl.connected);
  if (reset)
    stickArmed = false;
  if (reset && cursorDragging)
    releaseMouse();
  in.lx = analog(ctrl.state.Gamepad.sThumbLX, cfg.deadzone);
  in.ly = analog(ctrl.state.Gamepad.sThumbLY, cfg.deadzone);
  if (in.lx == 0 && in.ly == 0)
    stickArmed = true;
  in.held = gate.held(in.buttons);
  in.confirm = (in.pressed & (settings ? XINPUT_GAMEPAD_A : binding(Confirm))) != 0;
  in.back = (in.pressed & (settings ? XINPUT_GAMEPAD_B : binding(Back))) != 0;
  // A D-pad direction assigned to an action must not move focus as well.
  const auto reservedDirections = settings ? 0u
      : binding(Confirm) | binding(Back) | binding(Menu) | binding(Keyboard) |
            (keyboard ? binding(Secondary)
             : binding(CursorMode) | (cursorMode ? binding(Secondary)
                                               : binding(PreviousTab) | binding(NextTab)));
  const auto navButtons = in.held & ~reservedDirections;
  const bool directions[] = {
      bool(navButtons & XINPUT_GAMEPAD_DPAD_UP) || (stickArmed && in.ly > .55f),
      bool(navButtons & XINPUT_GAMEPAD_DPAD_DOWN) || (stickArmed && in.ly < -.55f),
      bool(navButtons & XINPUT_GAMEPAD_DPAD_LEFT) || (stickArmed && in.lx < -.55f),
      bool(navButtons & XINPUT_GAMEPAD_DPAD_RIGHT) || (stickArmed && in.lx > .55f)};
  for (int i = 0; i < 4; ++i) {
    const bool listAccel =
        focusedList().kind != ListKind::None && !cursorMode && !settings && !keyboard && i < 2;
    const bool sliderAccel =
        i >= 2 && ((adjustingSlider && !cursorMode && !settings) ||
                   (settings && settingsNav.column == SettingsColumn::Left));
    in.nav[i] = repeat[i].update(directions[i] && foreground && ctrl.connected, time,
                                 listAccel || sliderAccel);
  }
#ifdef LFSPAD_DEV_DIAGNOSTICS
  // Execute after the diagnostic chord is released. Otherwise generated Esc
  // would inherit Ctrl+Shift and invoke an OS shortcut instead of LFS Back.
  in.diagnostic = (GetAsyncKeyState(VK_CONTROL) & 0x8000) ||
                          (GetAsyncKeyState(VK_SHIFT) & 0x8000) ||
                          (GetAsyncKeyState(VK_MENU) & 0x8000)
                      ? 0
                      : diagnosticKeys.exchange(0);
  if (!cfg.diagnostics || !foreground)
    in.diagnostic = 0;
  in.diagnosticAssign = (in.diagnostic & (1u << 16)) != 0;
  if (in.diagnostic)
    log("Diagnostic action mask=%03x", in.diagnostic);
  for (int i = 0; i < 4; ++i)
    in.nav[i] |= (in.diagnostic & (1u << i)) != 0;
  in.diagnosticNext = (in.diagnostic & (1 << 5)) != 0;
  in.diagnosticConfirm = (in.diagnostic & (1 << 6)) != 0;
  in.diagnosticKeyboard = (in.diagnostic & (1 << 7)) != 0;
  in.confirm |= in.diagnosticConfirm;
  in.back |= (in.diagnostic & (1 << 8)) != 0;
#endif
  in.menuPressed =
      (in.pressed & (settings ? XINPUT_GAMEPAD_START : binding(Menu))) ||
      (in.diagnostic & (1 << 9));

  static bool pedalsArmed = false;
  const bool pedalSource = foreground && ctrl.connected && ctrl.singlePad;
  if (!pedalSource || lostAssignmentFocus || activeSlot != ctrl.oldSlot)
    pedalsArmed = false;
  if (pedalSource &&
      pedalsWithinNeutral(ctrl.state.Gamepad.bLeftTrigger,
                          ctrl.state.Gamepad.bRightTrigger, cfg.triggerDeadzone))
    pedalsArmed = true;
  pedalSlot.store(pedalSource && pedalsArmed && !ctrl.native ? int(activeSlot) : -1);
  const auto pedals = (std::uint64_t(ctrl.state.Gamepad.bRightTrigger) << 40) |
                      (std::uint64_t(ctrl.state.Gamepad.bLeftTrigger) << 32) |
                      ctrl.nativeVidPid;
  nativePedals.store(pedalSource && pedalsArmed && ctrl.nativeVidPid ? pedals : 0);
  (void)menu;
  return in;
}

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
  const bool modConflict = secondaryModHeld && cfg.quickButton > 0 && !quickSharedWithSecondary;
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

  static Repeat triggerRepeat[2];
  const auto &trigPad = ctrl.state.Gamepad;
  const bool ltOnly = ctrl.connected && trigPad.bLeftTrigger > 120 && trigPad.bRightTrigger < 40;
  const bool rtOnly = ctrl.connected && trigPad.bRightTrigger > 120 && trigPad.bLeftTrigger < 40;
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

void handleMenuNavigation(const LfsBuildProfile *profile, const SimState &sim,
                          const ControllerPoll &ctrl, const FrameInputs &in,
                          const ScreenSelectionInfo &scr, bool menu, bool raceMenu,
                          bool onTrack, bool reset, bool viewerReady, bool viewerArmed,
                          float quickX, float quickY, float width, float height,
                          float dt, double time, double diagnosticOrbitUntil,
                          bool &finishHint) {
  (void)diagnosticOrbitUntil;
  const auto &pad = ctrl.state.Gamepad;
  const bool cursorChanged = (in.pressed & binding(CursorMode)) != 0;
  if (cursorChanged) {
    cursorMode = !cursorMode;
    autoCursorMode = false;
    cancelListScroll();
    releaseMouse();
  }
  const bool viewerMotion = viewerReady && viewerArmed &&
                            !cursorChanged && !in.back && !in.menuPressed &&
                            !adjustingSlider && !in.confirm && !in.nav[0] &&
                            !in.nav[1] && !in.nav[2] && !in.nav[3];
  if (!cursorMode && !garageViewer && !adjustingSlider && !cursorChanged &&
      !in.confirm && !in.back && !in.menuPressed &&
      ctrl.connected && ctrl.singlePad && (quickX != 0.f || quickY != 0.f)) {
    cursorMode = true;
    autoCursorMode = true;
    cancelListScroll();
    releaseMouse();
  }
  if (viewerMotion) {
#ifdef LFSPAD_DEV_DIAGNOSTICS
    const float orbitX = time < diagnosticOrbitUntil ? .65f : quickX;
    const int zoom = (in.diagnostic & (1u << 12)) ? 1
                   : (in.diagnostic & (1u << 13)) ? -1
                   : triggerDirection(pad.bLeftTrigger, pad.bRightTrigger);
#else
    const float orbitX = quickX;
    const int zoom = triggerDirection(pad.bLeftTrigger, pad.bRightTrigger);
#endif
    moveGarageViewer(orbitX, quickY, zoom, width, height, dt, time);
  } else if (viewerDrag) {
    releaseMouse();
  }

  auto finishConfirmed = [&](bool onFinish) {
    finishHint = onFinish;
    if (!onFinish || reset || in.back || in.menuPressed || cursorChanged ||
        mouseDown || in.diagnosticNext) {
      cancelFinishHold();
      return false;
    }
#ifdef LFSPAD_DEV_DIAGNOSTICS
    // Test the held path through the same timer as the XInput button.
    const bool testPress = (in.diagnostic & (1u << 15)) != 0;
    if (testPress)
      diagnosticFinishUntil = time + HoldConfirm::duration + .20;
    const bool testHeld = time < diagnosticFinishUntil;
#else
    constexpr bool testPress = false;
    constexpr bool testHeld = false;
#endif
    const bool completed = finishHold.update(
        in.confirm || testPress,
        (in.held & binding(Confirm)) || testHeld,
        true, time);
#ifdef LFSPAD_DEV_DIAGNOSTICS
    if (completed)
      diagnosticFinishUntil = 0;
#endif
    return completed;
  };

  static Repeat menuTriggerRepeat[2];
  const bool trigAllowed = !reset && !viewerMotion && !cursorChanged &&
      ctrl.connected && GetForegroundWindow() == window;
  const bool ltPage = menuTriggerRepeat[0].update(
      trigAllowed && pad.bLeftTrigger > 120 && pad.bRightTrigger < 40, time, true);
  const bool rtPage = menuTriggerRepeat[1].update(
      trigAllowed && pad.bRightTrigger > 120 && pad.bLeftTrigger < 40, time, true);

  bool backOut = in.back;
  if (cursorMode) {
    int hovered = -1;
    float rx = analog(pad.sThumbRX, cfg.deadzone),
          ry = analog(pad.sThumbRY, cfg.deadzone);
    const auto p = moveMenuCursor(rx, ry, width, height, dt, true, &hovered);
    bool onFinish = false;
    if (raceFinishItem >= 0) {
      const auto &r = items[raceFinishItem].rect;
      const auto a = pixel(r.l, r.t), b = pixel(r.r, r.b);
      onFinish = p.x >= a.x && p.x < b.x && p.y >= a.y && p.y < b.y;
    }
    if (finishConfirmed(onFinish))
      activate(items[raceFinishItem], width, height);
    else if (in.confirm && !onFinish && !mouseDown)
      clickAt(float(p.x), float(p.y), false, !raceMenu);
    if (cursorDragging && !(in.buttons & binding(Confirm)))
      releaseMouse();
    if ((in.pressed & binding(Secondary)) && !onFinish)
      clickAt(float(p.x), float(p.y), true);
    if (autoCursorMode && (in.nav[0] || in.nav[1] || in.nav[2] || in.nav[3])) {
      cursorMode = autoCursorMode = false;
      releaseMouse();
      if (!items.empty())
        selected = hovered >= 0 ? hovered
                                : nearestItemToPoint(float(p.x), float(p.y), width, height);
    } else {
      if (in.nav[0] || ltPage)
        wheel(WHEEL_DELTA);
      if (in.nav[1] || rtPage)
        wheel(-WHEEL_DELTA);
    }
  } else {
    const bool scrolling = scrollTarget >= 0;
    if (scrolling)
      updateListScroll(width, height, time);
    if (adjustingSlider) {
      if (colourDragging && time >= colourDragTime &&
          GetForegroundWindow() == window && !in.confirm && !in.back) {
        if (colourMoved) {
          releaseMouse();
        } else {
          moveSyntheticCursor(colourDestination.x, colourDestination.y);
          colourMoved = true;
          colourDragTime = time + .025;
        }
      }
      const int sliderStep = (ltPage != rtPage) ? (ltPage ? -4 : 4)
          : (in.nav[2] != in.nav[3])          ? (in.nav[2] ? -1 : 1)
                                              : 0;
      if (sliderStep && !mouseDown && selected >= 0) {
        if (profile && isGarageColourSlider(*profile, items[selected])) {
          adjustGarageColour(*profile, items[selected], sliderStep, width, height);
        } else {
          int arrow = sliderArrow(items, selected, sliderStep < 0 ? -1 : 1);
          if (arrow >= 0) {
            auto r = items[arrow].rect;
            clickAt((r.x() + 1) * width * .5f, (r.y() + 1) * height * .5f);
          }
        }
      }
      if (in.confirm || in.back || in.nav[0] || in.nav[1]) {
        adjustingSlider = editingGarageColour = false;
        backOut = false;
      }
    } else if (!scrolling) {
      const int oldSelection = selected;
      for (int i = 0; i < 4; ++i)
        if (in.nav[i] && !moveList(Direction(i)))
          selected = neighbour(items, selected, (Direction)i);
      const int slot = listSlot(selected);
      if (slot >= 0 && (selected != oldSelection || in.confirm))
        rememberList(slot);
      const bool onFinish = raceFinishItem >= 0 && selected == raceFinishItem;
      if (finishConfirmed(onFinish))
        activate(items[raceFinishItem], width, height);
      else if (in.confirm && !onFinish && selected >= 0 && !mouseDown &&
               scrollTarget < 0) {
        editingGarageColour = profile && isGarageColourSlider(*profile, items[selected]);
        if (items[selected].nativeType == 40 || editingGarageColour)
          adjustingSlider = true;
        else
          activate(items[selected], width, height);
      } else if (scr.inList && !mouseDown && scrollTarget < 0 && !backOut && (ltPage != rtPage)) {
        const int d = ltPage ? -1 : 1;
        const int slotNow = std::max(0, listSlot(selected));
        const int targetPos = pageOffset(list.first, list.visible, list.total, d);
        if (targetPos != list.first)
          beginListScroll(targetPos, slotNow, list.kind);
        else if (!list.entries.empty()) {
          const int edge = d < 0 ? 0 : int(list.entries.size()) - 1;
          selected = list.entries[edge].item;
          rememberList(edge);
        }
      }
    }
#ifdef LFSPAD_DEV_DIAGNOSTICS
    if (in.diagnosticNext && !items.empty() && scrollTarget < 0)
      selected = (selected + 1) % int(items.size());
#endif
  }
  if (backOut && escapeFromBack(menu, raceMenu || (sim.flags & 16), onTrack))
    simKey("esc");
  for (int d : {-1, 1})
    if ((in.pressed & binding(d < 0 ? PreviousTab : NextTab)) ||
        (in.diagnostic & (1u << (d < 0 ? 10 : 11)))) {
      int tab = nextTab(items, d);
      if (tab >= 0) {
        selected = tab;
        activate(items[tab], width, height);
      } else if (scr.inList && !cursorMode && !backOut) {
        if (scrollTarget >= 0 || mouseDown)
          continue;
        const int slot = std::max(0, listSlot(selected));
        const int targetPos = pageOffset(list.first, list.visible, list.total, d);
        if (targetPos != list.first)
          beginListScroll(targetPos, slot, list.kind);
        else {
          const int edge = d < 0 ? 0 : int(list.entries.size()) - 1;
          selected = list.entries[edge].item;
          rememberList(edge);
        }
      } else
        localKey(d < 0 ? VK_PRIOR : VK_NEXT);
    }
}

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
    driveMotors(rumbleController, activeMotors, window, cfg.diagnostics);
    if (cfg.triggerFeedback && foreground && GetForegroundWindow() == window) {
      if (drivingState.triggerFeedbackActive &&
          drivingState.lastTriggerController >= 0 &&
          drivingState.lastTriggerController != rumbleController) {
        setControllerTriggerFeedback(drivingState.lastTriggerController, 0, 0, 0, 0, 0.f, false, 0.f);
      }
      const auto trig = computeTriggerHaptics(
          drivingState.rumble.lockup, drivingState.rumble.rearSlipLevel, cfg.rumbleStrength);
      setControllerTriggerFeedback(rumbleController, activeMotors.left, activeMotors.right,
                                   trig.left, trig.right, trig.leftForce, trig.leftPulse,
                                   trig.rightForce);
      drivingState.lastTriggerController = rumbleController;
      drivingState.triggerFeedbackActive = true;
    } else if (drivingState.triggerFeedbackActive) {
      if (drivingState.lastTriggerController >= 0) {
        const bool sameSlot = drivingState.lastTriggerController == rumbleController;
        setControllerTriggerFeedback(drivingState.lastTriggerController,
                                     sameSlot ? activeMotors.left : 0,
                                     sameSlot ? activeMotors.right : 0,
                                     0, 0, 0.f, false, 0.f);
      }
      drivingState.lastTriggerController = -1;
      drivingState.triggerFeedbackActive = false;
    }
  } else {
    drivingState.rumble = {};
    drivingState.hadTelemetry = false;
    if (drivingState.triggerFeedbackActive) {
      if (drivingState.lastTriggerController >= 0)
        setControllerTriggerFeedback(drivingState.lastTriggerController, 0, 0, 0, 0, 0.f, false, 0.f);
      drivingState.lastTriggerController = -1;
      drivingState.triggerFeedbackActive = false;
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

void drawFrameOverlay(
    const LfsBuildProfile *profile, const SimState &sim, const ReplayState &replay,
    const ControllerPoll &ctrl, RaceSession session, bool foreground, bool onTrack,
    bool menu, bool playingReplay, bool assigningDrivingButton, bool inList, bool rfsAvailable,
    bool finishHint, bool recoveryConnected, bool canTogglePause, bool assistDriving,
    bool gamepadMenuActive, bool updateModal, bool updateOfferPrompt,
    const PadRecovery &recovery, float width, float height, double time, ULONGLONG tick) {
  (void)tick;
  const bool showTelemetryHud = cfg.telemetryHud && foreground && onTrack && !menu &&
      !settings && !keyboard && !playingReplay && !quickState.open;
  monitorInput.store(assistDriving || showTelemetryHud);

  if (foreground && menu) {
    if (updateModal)
      drawUpdate(width, height, updateOfferPrompt);
    else if (settings) {
      if (gamepadMenuActive && settingsFocusValid)
        ImGui::GetForegroundDrawList()->AddRect(
            pixel(settingsFocusRect.l, settingsFocusRect.t),
            pixel(settingsFocusRect.r, settingsFocusRect.b),
            IM_COL32(65, 255, 196, 255), 3, 0, 3);
      if (gamepadMenuActive && cfg.controllerIcons) {
        if (settingsNav.view == SettingsView::Main)
          drawCornerHints(width, height, false, {
              {PadA, text("Seç / değiştir", "Select / adjust")},
              {PadB, text("Geri", "Back")},
              {PadLB, text("Sütun", "Column"), PadRB}});
        else if (settingsNav.view == SettingsView::Bindings)
          drawCornerHints(width, height, false, {
              {PadA, settingsNav.column == SettingsColumn::Left ? text("Tuş ata", "Assign")
                                                                : text("Seç", "Select")},
              {PadB, text("Ayarlara dön", "Back to settings")},
              {PadLB, text("Sütun", "Column"), PadRB}});
        else if (settingsNav.view == SettingsView::DrivingShortcuts) {
          if (settingsNav.column == SettingsColumn::Left)
            drawCornerHints(width, height, false, {
                {PadA, text("Değiştir", "Cycle")},
                {PadX, text("Kategori", "Category")},
                {PadB, text("Ayarlara dön", "Back to settings")},
                {PadLB, text("Sütun", "Column"), PadRB}});
          else
            drawCornerHints(width, height, false, {
                {PadA, text("Seç", "Select")},
                {PadB, text("Ayarlara dön", "Back to settings")},
                {PadLB, text("Sütun", "Column"), PadRB}});
        } else {
          drawCornerHints(width, height, false, {
              {PadA, settingsNav.column == SettingsColumn::Left
                         ? text("Değiştir", "Cycle") : text("Uygula", "Apply")},
              {PadB, text("Ayarlara dön", "Back to settings")},
              {PadLB, text("Sütun", "Column"), PadRB}});
        }
      }
    } else if (keyboard)
      drawKeyboard(width, height);
    else if (rfsCursor) {
      if (gamepadMenuActive && cfg.controllerIcons) {
        drawCornerHints(width, height, false, {
            {PadRightStick, text("Eklenti imleci", "Mod cursor")},
            {cfg.bindings[Confirm], text("Tıkla / sürükle", "Click / drag")}});
        drawCornerHints(width, height, true, {
            {PadDirections, text("Kaydır", "Scroll")},
            {cfg.bindings[Back], text("İmleci kapat", "Close cursor")}});
      }
    } else {
      if (gamepadMenuActive && !assigningDrivingButton && !cursorMode && selected >= 0) {
        auto r = items[selected].rect;
        ImGui::GetForegroundDrawList()->AddRect(
            pixel(r.l, r.t), pixel(r.r, r.b), IM_COL32(65, 255, 196, 255), 3, 0, 3);
      }
      if (assigningDrivingButton) {
        drawCornerHints(width, height, false, {
            {PadDirections, text("Atamak için bir tuşa ya da yöne bas",
                                 "Press a button or direction to assign")}});
        drawCornerHints(width, height, true, {{-1, text("Esc · İptal", "Esc · Cancel")}});
      } else if (gamepadMenuActive && !ctrl.connected && !cfg.diagnostics) {
        drawCornerHints(width, height, false,
                        {{-1, text("Kontrolcü bekleniyor", "Waiting for controller")}});
      } else if (gamepadMenuActive && cfg.controllerIcons && garageViewer && !cursorMode) {
        drawCornerHints(width, height, false, {
            {cfg.bindings[Back], text("Garaja dön", "Back to garage")},
            {cfg.bindings[CursorMode], text("İmleç", "Cursor")}});
        if (ctrl.singlePad)
          drawCornerHints(width, height, true, {
              {PadRightStick, text("Döndür", "Rotate")},
              {PadLT, text("Yakınlaştır", "Zoom"), PadRT}});
      } else if (gamepadMenuActive && cfg.controllerIcons && adjustingSlider) {
        drawCornerHints(width, height, false, {
            {PadLeft, text("Değiştir", "Adjust"), PadRight},
            {PadLT, text("Hızlı", "Fast"), PadRT}});
        drawCornerHints(width, height, true, {
            {cfg.bindings[Confirm], text("Bitir", "Finish")},
            {cfg.bindings[Back], text("Geri", "Back")}});
      } else if (gamepadMenuActive && cfg.controllerIcons) {
        drawCornerHints(width, height, false, {
            {cfg.bindings[Confirm], cursorMode ? text("Tıkla", "Click") : text("Seç", "Select")},
            {cfg.bindings[Back], text("Geri", "Back")},
            {cfg.bindings[CursorMode], cursorMode ? text("Seçim", "Selection") : text("İmleç", "Cursor")}});
        if (inList && !cursorMode)
          drawCornerHints(width, height, true, {
              {PadLT, text("Sayfa", "Page"), PadRT},
              {cfg.bindings[Keyboard], text("Klavye", "Keyboard")}});
        else if (pedalCalibration)
          drawCornerHints(width, height, true, {{cfg.bindings[Keyboard], text("Klavye", "Keyboard")}});
        else if (rfsAvailable && optionsInitial >= 0)
          drawCornerHints(width, height, true, {
              {PadLB, text("Eklenti imleci", "Mod cursor"), PadRB},
              {cfg.bindings[Keyboard], text("Klavye", "Keyboard")}});
        else
          drawCornerHints(width, height, true, {
              {cfg.bindings[Keyboard], text("Klavye", "Keyboard")}});
      }
      if (finishHint && (ctrl.connected || cfg.diagnostics))
        drawFinishHold(items[raceFinishItem], width, finishHold.progress(time));
    }
  }
  if (foreground && playingReplay && replay.active && (ctrl.connected || cfg.diagnostics))
    drawReplay(width, height, replay);
  if (foreground && onTrack && recovery.phase != RecoveryPhase::Idle)
    drawRecovery(width, height, recovery.phase, session, recoveryConnected, canTogglePause);
  if (quickState.open)
    drawQuickMenu(width, height, quickState.action, quickState.hub, quickState.sticky);
  else if (showTelemetryHud)
    drawDrivingTelemetryHud(width, height, drivingState.hudSnapshot);
  if (foreground && !playingReplay && !updateModal &&
      drivingToastVisible(time))
    drawDrivingToast(width, height);
  if (foreground && !sim.known) {
    char hint[64];
    std::snprintf(hint, sizeof(hint),
                  text("LfsPad InSim bağlantısı bekliyor (%u)", "LfsPad waiting for InSim (%u)"),
                  static_cast<unsigned>(inSimPort()));
    label(20, 20, hint, IM_COL32(255, 210, 90, 255));
  }
  if (foreground && menu && !profile && !updateModal && !keyboard) {
    hudLabel(20, sim.known ? 20.f : 44.f,
             text("LfsPad: Bu LFS sürümü tam desteklenmiyor (sürüş ve imleç etkin)",
                  "LfsPad: Unsupported LFS version (driving and cursor active)"),
             meterWarning);
  }
}
} // namespace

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
void blockMenuInput() {
  gate.blocked = 0xffff;
  stickArmed = false;
  for (auto &directionRepeat : repeat)
    directionRepeat = {};
}

void releaseTarget() {
  std::lock_guard<std::mutex> renderLock(renderMutex);
  stopMotors();
  cancelFinishHold();
  if (viewerDrag || colourDragging)
    releaseMouse();
  if (target) {
    target->Release();
    target = nullptr;
  }
}
static void shutdownRuntime() {
  stopping.store(true);
  {
    std::lock_guard<std::mutex> renderLock(renderMutex);
    captureButtons.store(false);
    captureRaceAxes.store(false);
    updateModalActive.store(false);
    updateModalKey.store(0);
    steeringAssist.store(0);
    steeringDeadzone.store(0);
    pedalConfig.store(0);
    secondaryLayerButtons.store(0);
    tapReplayButtons.store(0);
    stopAllTriggerFeedback(true);
    drivingState.lastTriggerController = -1;
    drivingState.triggerFeedbackActive = false;
#ifdef LFSPAD_DEV_DIAGNOSTICS
    diagnosticDrivingPov.store(0xffffffff);
    diagnosticKeys.store(0);
#endif
    captureQuickInput.store(0);
    monitorInput.store(false);
    pedalSlot.store(-1);
    nativePedals.store(0);
    cancelFinishHold();
    releaseKeys(true);
    releaseMouse();
    closeUpdateWorker();
    if (target) {
      target->Release();
      target = nullptr;
    }
    if (initialized) {
      ImGui_ImplDX11_Shutdown();
      ImGui::DestroyContext();
      initialized = false;
    }
    if (context) {
      context->Release();
      context = nullptr;
    }
    if (device) {
      device->Release();
      device = nullptr;
    }
    activeSwap = nullptr;
    flushPendingSliderSave(0.0, true);
    nativeOptions::uninstall();
    if (window && previousWndProc &&
        GetWindowLongPtrA(window, GWLP_WNDPROC) == reinterpret_cast<LONG_PTR>(windowProc))
      SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(previousWndProc));
    previousWndProc = nullptr;
    {
      std::lock_guard<std::mutex> lock(overlayMutex);
      overlayTargets = {};
      nextOverlayTargets = {};
      overlayShield = {};
      nextOverlayShield = {};
      overlayClick = overlayPress = OverlayClick::None;
      overlayOwnsLeft = false;
    }
  }
  shutdownMotors();
}
static bool initialize(IDXGISwapChain *swap) {
  DXGI_SWAP_CHAIN_DESC desc{};
  if (FAILED(swap->GetDesc(&desc)))
    return false;
  DWORD pid = 0;
  GetWindowThreadProcessId(desc.OutputWindow, &pid);
  if (pid != GetCurrentProcessId() || !IsWindowVisible(desc.OutputWindow))
    return false;
  if (FAILED(swap->GetDevice(__uuidof(ID3D11Device), (void **)&device)))
    return false;
  device->GetImmediateContext(&context);
  window = desc.OutputWindow;
  ImGui::CreateContext();
  auto &io = ImGui::GetIO();
  io.IniFilename = nullptr;
  io.LogFilename = nullptr;
  static const ImWchar ranges[] = {
      0x20, 0x17f,     // Basic Latin + Latin-1 + Latin Extended-A (Turkish ğĞşŞıİöÖüÜçÇ)
      0x2018, 0x2019,  // Left/right single quotation marks (‘ ’)
      0x2026, 0x2026,  // Horizontal ellipsis (…)
      0x20ac, 0x20ac,  // Euro (€)
      0x2190, 0x2193,  // Arrows (← ↑ → ↓)
      0
  };
  char winDir[MAX_PATH]{};
  const UINT dirLen = GetWindowsDirectoryA(winDir, _countof(winDir));
  const std::string fontsDir = (dirLen && dirLen < _countof(winDir))
      ? std::string(winDir, dirLen) + "\\Fonts\\"
      : std::string("C:\\Windows\\Fonts\\");
  if (!io.Fonts->AddFontFromFileTTF((fontsDir + "segoeui.ttf").c_str(), 20.f, nullptr, ranges))
    io.Fonts->AddFontFromFileTTF((fontsDir + "arial.ttf").c_str(), 20.f, nullptr, ranges);
  if (io.Fonts->Fonts.empty())
    io.Fonts->AddFontDefault();
  if (!ImGui_ImplDX11_Init(device, context)) {
    ImGui::DestroyContext();
    context->Release();
    device->Release();
    return false;
  }
  previousWndProc = reinterpret_cast<WNDPROC>(
      SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(windowProc)));
  if (!previousWndProc) {
    ImGui_ImplDX11_Shutdown();
    ImGui::DestroyContext();
    context->Release();
    device->Release();
    return false;
  }
  activeSwap = swap;
  loadConfig();
  const auto *profile = activeBuildProfile();
  if (!profile)
    log("Native Options registration skipped: unsupported LFS build");
  else if (!nativeOptions::install(imageBase, *profile))
    log("Native Options registration skipped: unexpected executable instructions");
  if (cfg.autoUpdate)
    startUpdate(false, true);
  log("LfsPad " LFSPAD_VERSION " active: PID=%lu HWND=%p Direct3D11, profile=%s",
      GetCurrentProcessId(), window, profile ? profile->version : "unsupported");
  return true;
}

void frame(IDXGISwapChain *swap) {
  std::lock_guard<std::mutex> renderLock(renderMutex);
  if (stopping.load())
    return;
  if (!initialized) {
    if (!initialize(swap))
      return;
    initialized = true;
  }
  if (swap != activeSwap)
    return;
  if (!target) {
    ID3D11Texture2D *back = nullptr;
    if (FAILED(swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void **)&back)))
      return;
    device->CreateRenderTargetView(back, nullptr, &target);
    back->Release();
    if (!target)
      return;
  }
  RECT client{};
  GetClientRect(window, &client);
  const float width = float(client.right), height = float(client.bottom);
  if (width <= 0 || height <= 0)
    return;
  auto &io = ImGui::GetIO();
  const double now = GetTickCount64() * .001;
  const float dt = previousTime ? float(std::min(now - previousTime, .1)) : 1.f / 60;
  previousTime = now;
  io.DeltaTime = std::max(.001f, dt);
  io.DisplaySize = {width, height};
  ImGui_ImplDX11_NewFrame();
  ImGui::NewFrame();
  if (focusLostPending.exchange(false))
    cancelFinishHold();
  const double time = ImGui::GetTime();
  if (mouseDown && !cursorDragging && time >= mouseRelease)
    releaseMouse();

  const auto sim = pollSim();
  const auto replay = replayState();
  const auto *profile = activeBuildProfile();
  const uintptr_t modal = profile && profile->modal
      ? *reinterpret_cast<const uintptr_t *>(imageBase + profile->modal)
      : 0;
  const bool wasGarageRoot = garageRoot, wasGarageViewer = garageViewer;
  const bool recoveringGarageFocus = garageSkins || garageModal || wasGarageRoot;
  const bool raceMenu = profile ? gather(*profile, modal, sim.known && sim.mode == 3)
                                : (clearGatheredState(), false);
  const bool nativeText = nativeTextEntry(
      inlineText || (profile && profile->nativeTextDialog &&
                     modal == uintptr_t(imageBase + profile->nativeTextDialog)),
      sim.known, sim.flags);
  gameTextEntry = nativeText;
  if (garageRoot && !recoveringGarageFocus && !wasGarageViewer)
    garageReturnCallback = 0;
  const bool playingReplay = (replay.active || (sim.flags & 2)) &&
                             sim.mode == 0 && !nativeText && !raceMenu &&
                             !(sim.flags & (8 | 16 | 256 | 32768));
  const bool menu = !playingReplay &&
                    menuCapture(sim.known, sim.flags, sim.mode,
                                nativeText || raceMenu || mainMenuInitial >= 0 || optionsInitial >= 0 ||
                                garageRoot || garageViewer || garageSkins);
  {
    unsigned char liveCp = 0;
    if (nativeOptions::tryLiveCodepage(liveCp)) {
      const Language liveLang = languageFromLfsCodepage(liveCp);
      if (cfg.language != liveLang) {
        cfg.language = liveLang;
        saveConfig();
      }
    }
  }
  const bool nativeSettings = nativeOptions::active();
  if (settings != nativeSettings) {
    if (!nativeSettings) {
      flushPendingSliderSave(time, true);
      if (missingSlot) {
        cfg.slot = inputSlot;
        missingSlot = false;
      }
    } else {
      settingsNav.reset();
      nativeOptions::resetSliders();
      syncAllSliders();
      settingsSaveFailed = missingSlot = rumbleZeroNotice = false;
      vibrationPreviewResult = ERROR_CANCELLED;
    }
    settings = nativeSettings;
    cursorMode = false;
    settingsFocusValid = false;
    bindingCapture.cancel();
    releaseMouse();
    blockMenuInput();
  }
  settingsCarCode = sim.carCode[0] ? std::string(sim.carCode.data()) : std::string{};
  const bool foreground = GetForegroundWindow() == window;
  const unsigned nativeAction = nativeOptions::takeAction();
  const unsigned inlineAction = nativeOptions::takeInlineAction();
  OverlayClick pendingClick = OverlayClick::None;
  {
    std::lock_guard<std::mutex> lock(overlayMutex);
    pendingClick = overlayClick;
    overlayClick = OverlayClick::None;
  }
  const auto clicked = foreground ? pendingClick : OverlayClick::None;
  nextOverlayTargets = {};
  nextOverlayShield = {};
  const bool safeUpdateContext = isSafeUpdateContext(
      menu, nativeText, sim.flags, settings, keyboard, rfsCursor, cursorMode,
      adjustingSlider, nativeButtonAssignment, pedalCalibration);
  const bool safeUpdateMenu = safeUpdateContext && mainMenuInitial >= 0;
  const bool safeUpdateExit = isSafeUpdateExit(
      sim.known, safeUpdateContext, raceMenu,
      garageRoot, garageViewer, garageSkins, garageModal, mainMenuInitial >= 0);
  pollUpdate(safeUpdateExit, GetTickCount64());
  if (updateView != UpdateView::Offer)
    updateOfferAcknowledged = false;
  const bool updateOfferPrompt = safeUpdateMenu && updateView == UpdateView::Offer;
  const bool updateModal = foreground && menu && !nativeText &&
      ((safeUpdateMenu && (updateView == UpdateView::Offer || updateView == UpdateView::Failed)) ||
       updateView == UpdateView::Downloading ||
       (!updateAutomatic && !updateOfferAcknowledged &&
        (updateView == UpdateView::Checking || updateView == UpdateView::Offer ||
         updateView == UpdateView::Current || updateView == UpdateView::Failed)));
  updateModalActive.store(updateModal);
  if (!updateModal)
    updateModalKey.store(0);
  const int modalKey = updateModal ? updateModalKey.exchange(0) : 0;
  static bool wasUpdateModal = false;
  if (updateModal != wasUpdateModal)
    blockMenuInput();
  wasUpdateModal = updateModal;

  // Native menus also poll keyboard state. A down/up in the same call can be
  // missed between frames, so hold generated control keys briefly.
  releaseKeys(!foreground);
  const ControllerPoll ctrl = pollActiveController(time);
  static MenuInputMode menuInputMode;
  const bool allowAutoScroll =
      menuInputMode.isGamepad() && !physicalKeyOrClick.load() && !physicalMouseMoved.load();
  const ScreenSelectionInfo scr = updateScreenSelection(
      profile, menu, raceMenu, wasGarageRoot, wasGarageViewer, foreground,
      allowAutoScroll);
  static bool wasReplay = false;
  const bool contextChanged =
      menu != wasMenu || playingReplay != wasReplay ||
      foreground != wasForeground || ctrl.connected != wasConnected ||
      ctrl.oldSlot != activeSlot;
  const bool reset = shouldResetFrameInputs(scr.screenChanged, scr.raceFocusPreserved, contextChanged);
  const bool lostAssignmentFocus = assignmentFocusLost.exchange(false);
  FrameInputs in = readFrameInputs(ctrl, foreground, menu, lostAssignmentFocus, reset, time);

  const bool hadKeyOrClick = physicalKeyOrClick.exchange(false);
  const bool hadMouseMove = physicalMouseMoved.exchange(false);
  const bool hasPhysMouse = physicalMouseHasPos.load();
  const int physMouseX = physicalMouseClientX.load();
  const int physMouseY = physicalMouseClientY.load();
  const auto &wakePad = ctrl.state.Gamepad;
  const float wakeRx = analog(wakePad.sThumbRX, cfg.deadzone);
  const float wakeRy = analog(wakePad.sThumbRY, cfg.deadzone);
  if (!foreground && autoCursorMode)
    cursorMode = false;
  if (!menu || !foreground) {
    autoCursorMode = false;
    if (!menu && foreground && ctrl.connected && (in.pressed != 0 || in.menuPressed))
      menuInputMode.resetToGamepad();
  } else {
    if (hadKeyOrClick)
      menuInputMode.onKeyboardOrClick(physMouseX, physMouseY, hasPhysMouse);
    else if (hadMouseMove)
      menuInputMode.onPointerMove(physMouseX, physMouseY);
    const bool padMenuActivity = ctrl.connected &&
        (in.pressed != 0 || in.lx != 0.f || in.ly != 0.f ||
         wakeRx != 0.f || wakeRy != 0.f ||
         wakePad.bLeftTrigger > 60 || wakePad.bRightTrigger > 60 ||
         in.diagnostic != 0);
    bool consumeWakeConfirm = false;
    if (menuInputMode.onGamepadActivity(padMenuActivity, in.confirm, consumeWakeConfirm)) {
      if (!settings && !keyboard && !items.empty() && hasPhysMouse) {
        const int hovered = itemAtPoint(float(physMouseX), float(physMouseY), width, height);
        if (hovered >= 0)
          selected = hovered;
      }
      if (consumeWakeConfirm) {
        in.confirm = false;
        gate.blocked |= (settings ? XINPUT_GAMEPAD_A : binding(Confirm));
      }
    }
    if (!menuInputMode.isGamepad()) {
      cursorMode = autoCursorMode = rfsCursor = adjustingSlider = editingGarageColour = false;
      cancelListScroll();
      releaseMouse();
      if (keyboard && !manualKeyboard)
        keyboard = false;
    }
  }
  const bool gamepadMenuActive = !menu || menuInputMode.isGamepad();

  constexpr auto rfsChord = XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER;
  const bool rfsAvailable = rfsModulePresent(time);
  const bool rfsAllowed = rfsAvailable && foreground && menu &&
                          (ctrl.connected || cfg.diagnostics) && !settings &&
                          !keyboard && !nativeText && !nativeButtonAssignment &&
                          !pedalCalibration && !garageViewer && !lostAssignmentFocus &&
                          activeSlot == ctrl.oldSlot;
  const bool rfsChordPressed = ((in.held & rfsChord) == rfsChord && (in.pressed & rfsChord)) ||
                               (in.diagnostic & (1u << 19));
  static bool rfsStickReady = false;
  const bool wasRfsCursor = rfsCursor;
  if (!rfsAllowed || (rfsCursor && (in.back || in.menuPressed)))
    rfsCursor = false;
  else if (rfsChordPressed)
    rfsCursor = !rfsCursor;
  const bool rfsChanged = wasRfsCursor != rfsCursor;
  if (rfsChanged) {
    releaseMouse();
    blockMenuInput();
    cursorMode = false;
    rfsStickReady = false;
    if (cfg.diagnostics)
      log("Mod menu cursor: %s", rfsCursor ? "open" : "closed");
  }
  const auto &pad = ctrl.state.Gamepad;
  const float rfsX = analog(pad.sThumbRX, cfg.deadzone);
  const float rfsY = analog(pad.sThumbRY, cfg.deadzone);

  bool finishHint = false;
  const auto session = raceSession(sim.known, sim.flags, replay.active,
                                   replay.confirmedAbsent);
  const bool onTrack = sim.known && sim.mode == 0 &&
                       session != RaceSession::Outside && (sim.flags & 1);
  const bool onOptionsScreen = menu && !nativeText && optionsInitial >= 0;
  settingsConnected = ctrl.connected;
  settingsProfileVersion = profile ? profile->version : nullptr;

  const bool canTogglePause = onTrack && foreground && !menu &&
                              !(sim.flags & 8) && !in.menuPressed && !in.back;
  static PadRecovery recovery;
#ifdef LFSPAD_DEV_DIAGNOSTICS
  static bool testDisconnect = false, simulateDisconnected = false;
  bool simulatedLoss = false;
  if (!cfg.diagnostics || session == RaceSession::Outside) {
    testDisconnect = simulateDisconnected = false;
  } else if (onTrack && !menu && in.diagnosticNext) {
    testDisconnect = true;
    simulateDisconnected = !simulateDisconnected;
    simulatedLoss = simulateDisconnected;
    log("Diagnostic controller disconnect=%d", simulateDisconnected);
  }
  const bool recoveryConnected = testDisconnect ? !simulateDisconnected : ctrl.connected;
  const bool recoveryLost = onTrack && (testDisconnect ? simulatedLoss : ctrl.lostPad);
#else
  const bool recoveryConnected = ctrl.connected;
  const bool recoveryLost = onTrack && ctrl.lostPad;
#endif
  const auto previousRecovery = recovery.phase;
  const auto action = recovery.update(session, recoveryLost, recoveryConnected,
                                      (sim.flags & 4) != 0, canTogglePause,
                                      in.confirm, now);
  if (action != RecoveryAction::None) {
    // P is an LFS pause toggle. Request it once and wait for the game to
    // report the resulting state before accepting another transition.
    if (!simCommand("/press p"))
      recovery.phase = action == RecoveryAction::Pause
                           ? RecoveryPhase::Warning : RecoveryPhase::Paused;
  }
  if (previousRecovery != recovery.phase)
    log("Controller recovery: phase %u -> %u (session=%u connected=%d)",
        unsigned(previousRecovery), unsigned(recovery.phase), unsigned(session),
        recoveryConnected);
  // Include the previous phase on the frame that resumes driving so the
  // confirmation button cannot also activate a regular menu or race action.
  static bool wasRecoveryCapture = false;
  const bool recoveryCapture = session == RaceSession::Offline && recovery.blocksPad();
  const bool recoveryConsumesConfirm = !menu && (recoveryCapture || wasRecoveryCapture);

  static bool triggerArmed = false;
  if (contextChanged || !foreground || !playingReplay)
    triggerArmed = false;
  if (foreground && playingReplay) {
    if ((in.confirm || in.back) && !in.menuPressed && !replay.seeking) {
      if (in.back)
        simKey("esc");
      else if (simCommand("/press space"))
        log("Replay play/pause");
    }
    if (pad.bLeftTrigger <= 30 && pad.bRightTrigger <= 30)
      triggerArmed = true;
    int seek = triggerDirection(pad.bLeftTrigger, pad.bRightTrigger);
#ifdef LFSPAD_DEV_DIAGNOSTICS
    if (in.diagnostic & (1 << 12))
      seek = 1;
    if (in.diagnostic & (1 << 13))
      seek = -1;
#endif
    if (triggerArmed && seek) {
      triggerArmed = false;
      if (!in.confirm && !in.back && !in.menuPressed)
        seekReplay(seek);
    }
  }

  const auto secondaryModMask = secondaryModMasks[cfg.secondaryModifier];
  const bool secondaryModHeld =
      secondaryModMask != 0 && (in.buttons & secondaryModMask) != 0;
  unsigned quickHubCapture = 0, quickFilter = 0;
  bool quickAllowed = false, onTrackBase = false;
  updateQuickHubAndDrivingShortcuts(
      sim, replay, ctrl, in, foreground, menu, playingReplay, recoveryConsumesConfirm,
      contextChanged, time, rfsX, rfsY, secondaryModHeld,
      quickHubCapture, quickFilter, quickAllowed, onTrackBase);

  static GarageViewInput garageViewInput;
  if (!ctrl.connected || ctrl.oldSlot != activeSlot)
    garageViewInput = {};
  const bool viewerReady = garageViewer && foreground && ctrl.connected && ctrl.singlePad &&
                           !settings && !keyboard && !cursorMode;
  const auto viewerMask = garageViewInput.update(
      viewerReady, contextChanged || lostAssignmentFocus,
      rfsX != 0 || rfsY != 0, pad.bLeftTrigger > 30 || pad.bRightTrigger > 30);
  constexpr unsigned nativeMenuButtons = (1u << 6) | (1u << 7);
  const auto nativeMenuFilter = nativeButtonAssignment && !settings ? 0u : nativeMenuButtons;
#ifdef LFSPAD_DEV_DIAGNOSTICS
  static double diagnosticOrbitUntil = 0;
  if (!viewerReady || contextChanged || lostAssignmentFocus)
    diagnosticOrbitUntil = 0;
  else if (in.diagnostic & (1u << 17))
    diagnosticOrbitUntil = time + .40;
#else
  constexpr double diagnosticOrbitUntil = 0;
#endif

  const bool assigningDrivingButton = foreground && nativeButtonAssignment && !settings;
  static NativeButtonAssignmentGate drivingAssignment;
  const bool drivingAssignmentArmed = drivingAssignment.update(assigningDrivingButton, reset, in.buttons);
  const bool supportsVirtualLayer = !ctrl.native || knownPlayStationButtonLayout(ctrl.nativeVidPid);
  static SecondaryLayerState secondaryLayer;
  const bool secondaryAllowed = supportsVirtualLayer && cfg.secondaryModifier > 0 &&
      foreground && ctrl.connected && ctrl.singlePad && !settings && !keyboard && !updateModal &&
      !rfsCursor && ((onTrackBase && !cursorMode && !quickState.open && !quickState.sticky) ||
                     drivingAssignmentArmed);
  if (!secondaryAllowed || contextChanged || lostAssignmentFocus || ctrl.oldSlot != activeSlot)
    secondaryLayer.reset();
  const float rawRightX = std::clamp(pad.sThumbRX / 32767.f, -1.f, 1.f);
  const float rawRightY = std::clamp(pad.sThumbRY / 32767.f, -1.f, 1.f);
  const auto secOut = secondaryLayer.update(
      secondaryAllowed, secondaryModMask, secondaryModDirectInputBits[cfg.secondaryModifier],
      in.buttons, rawRightX, rawRightY, time);
  static LongPressLayerState longPressLayer;
  const bool longPressAllowed = supportsVirtualLayer && cfg.longPressMode > 0 &&
      foreground && ctrl.connected && ctrl.singlePad && !settings && !keyboard && !updateModal &&
      !rfsCursor && ((onTrackBase && !cursorMode && !quickState.open && !quickState.sticky) ||
                     drivingAssignmentArmed);
  std::uint16_t lpEligible =
      cfg.longPressMode == 1 ? 0xF000u : (cfg.longPressMode == 2 ? 0xF3CFu : 0u);
  lpEligible &= std::uint16_t(~secondaryModMask);
  if (quickAllowed)
    lpEligible &= std::uint16_t(~quickMasks[cfg.quickButton]);
  lpEligible &= std::uint16_t(~binding(Menu));
  if (!drivingAssignmentArmed &&
      drivingShortcutsUseDirectDpad(cfg.drivingShortcutsMode, cfg.drivingShortcuts))
    lpEligible &= std::uint16_t(~dpad);
  if (!longPressAllowed || contextChanged || lostAssignmentFocus || ctrl.oldSlot != activeSlot)
    longPressLayer.reset();
  const bool blockLpNewPress =
      secondaryModHeld || quickState.heldAt != 0 || quickState.open ||
      quickState.sticky || quickState.chordConsumed;
  const auto lpOut = longPressLayer.update(
      longPressAllowed, lpEligible, blockLpNewPress, in.buttons, time);
  const bool quickSharedWithSecondary =
      secondaryModMask != 0 && cfg.quickButton > 0 && quickMasks[cfg.quickButton] == secondaryModMask;
  const std::uint16_t secVirtualMask = std::uint16_t(
      secOut.virtualMask &
      secondaryDpadMaskFilter(
          quickSharedWithSecondary,
          onTrackBase && !drivingAssignmentArmed &&
              cfg.drivingShortcutsMode != DrivingShortcutMode::Off,
          cfg.drivingShortcutsMode, cfg.drivingShortcuts));
  const std::uint32_t combinedVirtual = std::uint32_t(secVirtualMask) |
      (std::uint32_t(lpOut.holdVirtualMask) << secondaryLayerButtonCount);
  secondaryLayerButtons.store(combinedVirtual
      ? virtualButtonsRequest(combinedVirtual, !ctrl.native, ctrl.nativeVidPid) : 0);
  tapReplayButtons.store(lpOut.tapPhysicalMask
      ? virtualButtonsRequest(lpOut.tapPhysicalMask, !ctrl.native, ctrl.nativeVidPid) : 0);
#ifdef LFSPAD_DEV_DIAGNOSTICS
  static double drivingTestUntil = 0;
  static unsigned drivingTestPov = 0xffffffff;
  if (drivingAssignmentArmed && ctrl.singlePad && (in.diagnostic & dpad)) {
    const unsigned angles[]{0, 18000, 27000, 9000};
    for (int i = 0; i < 4; ++i)
      if (in.diagnostic & (1u << i)) {
        drivingTestPov = angles[i];
        drivingTestUntil = time + .15;
        break;
      }
  }
  diagnosticDrivingPov.store(assigningDrivingButton && time < drivingTestUntil
                                 ? drivingTestPov : 0xffffffff);
  if (!assigningDrivingButton)
    drivingTestUntil = 0;
#endif

  if (assigningDrivingButton) {
    // LFS is listening for a driving button. Do not interpret that same
    // press as a menu action, and wait for the opening press to clear.
    blockMenuInput();
  } else if (updateModal && foreground) {
    const bool modalBack = modalKey == 1;
    const bool modalConfirm = modalKey == 2;
    if (updateView == UpdateView::Offer) {
      if (updateOfferPrompt) {
        if (in.nav[2] || in.nav[3])
          updateAccept = in.nav[2];
        if (in.back || in.menuPressed || modalBack || nativeAction == nativeOptions::Cancel ||
            clicked == OverlayClick::UpdateLater ||
            ((in.confirm || modalConfirm) && !updateAccept)) {
          updateView = UpdateView::Idle;
          blockMenuInput();
        } else if (clicked == OverlayClick::UpdateAccept ||
                   ((in.confirm || modalConfirm) && updateAccept)) {
          if (!startUpdate(true, false)) {
            updateAutomatic = false;
            updateView = UpdateView::Failed;
          }
          blockMenuInput();
        }
      } else if (in.confirm || modalConfirm || in.back || in.menuPressed || modalBack ||
                 nativeAction == nativeOptions::Cancel || clicked == OverlayClick::UpdateAccept) {
        updateOfferAcknowledged = true;
        blockMenuInput();
      }
    } else if ((updateView == UpdateView::Failed || updateView == UpdateView::Current) &&
               (in.confirm || modalConfirm || in.back || in.menuPressed || modalBack ||
                nativeAction == nativeOptions::Cancel || clicked == OverlayClick::UpdateAccept)) {
      updateView = UpdateView::Idle;
      blockMenuInput();
    }
  } else if (bindingCapture.active()) {
    if (!settings || !foreground || lostAssignmentFocus || !ctrl.connected ||
        activeSlot != ctrl.oldSlot || (pad.bLeftTrigger > 160 && pad.bRightTrigger > 160) ||
        nativeAction == nativeOptions::Cancel || nativeAction == nativeOptions::BackToMain) {
      bindingCapture.cancel();
    } else {
      const auto candidate = std::uint16_t(
          in.buttons | (in.diagnosticConfirm ? XINPUT_GAMEPAD_A : 0) |
          ((in.diagnostic & (1u << 8)) ? XINPUT_GAMEPAD_B : 0) |
          ((in.diagnostic & (1u << 9)) ? XINPUT_GAMEPAD_START : 0) |
          (in.diagnosticAssign ? XINPUT_GAMEPAD_X : 0) | (in.diagnostic & dpad));
      const int button = bindingCapture.update(candidate, physical);
      if (button >= 0 && settingsNav.view == SettingsView::Bindings) {
        rebind(cfg.bindings, settingsNav.leftRow, button);
        persistSettingsNow();
        if (cfg.diagnostics)
          log("Assigned physical button %d to action %d", button, settingsNav.leftRow);
      }
    }
    if (!bindingCapture.active())
      blockMenuInput();
  } else if (rfsCursor || rfsChanged) {
    if (rfsCursor && !rfsChanged && GetForegroundWindow() == window) {
      if (!rfsX && !rfsY)
        rfsStickReady = true;
      const auto p = moveMenuCursor(rfsStickReady ? rfsX : 0, rfsStickReady ? rfsY : 0,
                                    width, height, dt);
      if (in.confirm && !mouseDown)
        clickAt(float(p.x), float(p.y), false, (in.buttons & binding(Confirm)) != 0);
      if (cursorDragging && !(in.buttons & binding(Confirm)))
        releaseMouse();
      if (in.pressed & binding(Secondary))
        clickAt(float(p.x), float(p.y), true);
      if (in.nav[0] != in.nav[1])
        wheel(in.nav[0] ? WHEEL_DELTA : -WHEEL_DELTA);
    }
  } else if (foreground && !recoveryConsumesConfirm) {
    bool confirm = in.confirm, back = in.back;
    bool nav[4]{in.nav[0], in.nav[1], in.nav[2], in.nav[3]};
    if (inlineAction != nativeOptions::InlineNone && menu && !settings &&
        !keyboard && !updateModal) {
      if (inlineAction == nativeOptions::InlineToggleTelemetry) {
        cfg.telemetryHud = !cfg.telemetryHud;
        persistSettingsNow();
      } else if (inlineAction == nativeOptions::InlineToggleControllerIcons) {
        cfg.controllerIcons = !cfg.controllerIcons;
        persistSettingsNow();
      } else if (inlineAction == nativeOptions::InlineToggleAutoUpdate) {
        cfg.autoUpdate = !cfg.autoUpdate;
        persistSettingsNow();
      } else if (inlineAction == nativeOptions::InlineCheckUpdates) {
        if (updateView == UpdateView::Offer) {
          updateAutomatic = false;
          updateOfferAcknowledged = false;
          updateAccept = true;
        } else if (!updateBusy() && !startUpdate(false, false)) {
          updateAutomatic = false;
          updateView = UpdateView::Failed;
        }
      }
      blockMenuInput();
    }
    if (in.menuPressed) {
      if (keyboard) {
        closeGameKeyboard(true);
      } else if (settings) {
        flushPendingSliderSave(time, true);
        nativeOptions::leave();
        blockMenuInput();
        confirm = back = false;
        std::fill(std::begin(nav), std::end(nav), false);
      } else
        simKey("esc");
    }
    static bool wasNativeText = false;
    static uintptr_t keyboardOwner = 0;
    static std::uint32_t lastTextSignature = 0;
    static bool wasGamepadMenuActive = true;
    const bool newTextField = !nativeText || !wasNativeText ||
        modal != keyboardOwner || activeTextSignature != lastTextSignature;
    const bool wakeWithGamepadText = nativeText && gamepadMenuActive &&
        !wasGamepadMenuActive && !manualKeyboard && !dismissedText && !settings;
    if (newTextField)
      dismissedText = false;
    if ((newTextField || wakeWithGamepadText) && nativeText && gamepadMenuActive && !settings) {
      gameKeys = {};
      gameKeys.row = 1;
      manualKeyboard = false;
      keyboard = true;
      confirm = back = false;
      blockMenuInput();
    }
    wasNativeText = nativeText;
    keyboardOwner = modal;
    lastTextSignature = activeTextSignature;
    wasGamepadMenuActive = gamepadMenuActive;
    if (menu && ((in.pressed & binding(Keyboard)) || in.diagnosticKeyboard) && !settings) {
      if (keyboard && !in.diagnosticKeyboard)
        gameKeys.upper = !gameKeys.upper;
      else {
        keyboard = !keyboard;
        manualKeyboard = keyboard;
        dismissedText = !keyboard;
        blockMenuInput();
      }
    }
    if (nativeText && !manualKeyboard && !settings)
      keyboard = gamepadMenuActive && !dismissedText && (!in.menuPressed || keyboard);
    if (!nativeText && !manualKeyboard)
      keyboard = false;
    if (!menu) {
      keyboard = manualKeyboard = false;
      cursorMode = autoCursorMode = false;
    }
    if (menu && !in.menuPressed) {
      FrameInputs activeIn = in;
      activeIn.confirm = confirm;
      activeIn.back = back;
      std::copy(std::begin(nav), std::end(nav), std::begin(activeIn.nav));
      if (keyboard) {
        moveKeyboard(gameKeys, activeIn.nav, activeIn.diagnosticNext);
        if (selectClickedKey(gameKeys, clicked) || activeIn.confirm)
          keyAction();
        if (in.pressed & binding(Secondary))
          localKey(VK_BACK);
        if (activeIn.back)
          closeGameKeyboard(false);
      } else if (settings) {
        handleSettingsPageInput(profile, ctrl, activeIn, nativeAction, time);
        flushPendingSliderSave(time);
      } else if (gamepadMenuActive) {
        handleMenuNavigation(profile, sim, ctrl, activeIn, scr, menu, raceMenu, onTrack, reset,
                             viewerReady, garageViewInput.armed, rfsX, rfsY, width, height,
                             dt, time, diagnosticOrbitUntil, finishHint);
      }
    }
  } else
    releaseMouse();

  if (colourDragging && (settings || keyboard || cursorMode || !adjustingSlider))
    releaseMouse();
  if (profile && profile->buttonTable && mainMenuInitial >= 0 && selected >= 0 &&
      selected < int(items.size())) {
    const auto *nativeTable = reinterpret_cast<const NativeItem *>(imageBase + profile->buttonTable);
    const auto &entry = nativeTable[items[selected].id];
    if (entry.owner == modal && entry.type == 9 &&
        hasCallback(entry, profile->mainMenuCallback))
      mainMenuSelection = entry.value;
  }
  if (profile && profile->buttonTable && garageRoot && selected >= 0 &&
      selected < int(items.size())) {
    const auto *nativeTable = reinterpret_cast<const NativeItem *>(imageBase + profile->buttonTable);
    const auto &n = nativeTable[items[selected].id];
    garageReturnCallback = n.callback;
    garageReturnValue = n.value;
    garageReturnType = n.type;
    if (garageSkinName && garageSkinPrefix && (scr.layoutChanged || !wasGarageRoot ||
                                              in.confirm || lastGarageSkin.empty())) {
      const auto prefix = nativeLabel(garageSkinPrefix), name = nativeLabel(garageSkinName);
      lastGarageSkin = prefix.empty() || name.empty() ? "" : prefix + "_" + name;
    }
  } else if (!menu) {
    garageReturnCallback = 0;
    lastGarageSkin.clear();
  }
  if (!finishHint)
    cancelFinishHold();

  const bool capturePadButtons = foreground && ctrl.connected && !drivingAssignmentArmed &&
      (menu || playingReplay || recoveryCapture || rfsCursor);
  const bool capturePadAxes = foreground && ctrl.connected &&
      (raceMenu || recoveryCapture || rfsCursor || (settings && (sim.flags & 1)));
  const bool samePad = ctrl.connected && foreground && !lostAssignmentFocus &&
                       activeSlot == ctrl.oldSlot && wasForeground && wasConnected;
  unsigned heldButtons = (in.buttons & dpad) ? drivingPovMask : 0;
  for (unsigned i = 0; i < std::size(meterButtonOrder); ++i)
    if (in.buttons & physical[meterButtonOrder[i]])
      heldButtons |= 1u << i;
  const bool checkTriggersHeld = pad.bLeftTrigger > triggerNeutral ||
                                 pad.bRightTrigger > triggerNeutral;
  const unsigned heldAxes = ((in.lx || in.ly) ? leftStickMask : 0u) |
      ((rfsX || rfsY) ? rightStickMask : 0u) | (checkTriggersHeld ? triggerAxisMask : 0u);
  static InputDrain buttonsDrain, axesDrain, quickHubDrain;
  const unsigned draining = buttonsDrain.update(samePad && !drivingAssignmentArmed,
      capturePadButtons, heldButtons) | axesDrain.update(samePad, capturePadAxes, heldAxes);
  const unsigned quickHubDraining = quickHubDrain.update(
      samePad && !drivingAssignmentArmed, quickHubCapture != 0,
      heldButtons & (quickHubCapture | quickHubDrain.held));
  captureButtons.store(capturePadButtons);
  captureRaceAxes.store(capturePadAxes);
  captureQuickInput.store(ctrl.connected && foreground
      ? nativeMenuFilter | (ctrl.singlePad ? draining | quickFilter | quickHubCapture |
          quickHubDraining | viewerMask | secOut.suppressDirectInput |
          lpOut.suppressDirectInput : 0u)
      : 0u);

  const auto tick = GetTickCount64();
  const bool wantTelemetryHud = cfg.telemetryHud && foreground && onTrack && !menu && !settings &&
      !keyboard && !playingReplay;
  bool assistDriving = false, rumbleDriving = false;
  updateDrivingAssistAndRumble(sim, ctrl, session, onOptionsScreen, foreground, onTrack, menu,
                               playingReplay, recoveryConsumesConfirm, in.menuPressed,
                               lostAssignmentFocus, contextChanged, draining, wantTelemetryHud,
                               dt, time, tick, assistDriving, rumbleDriving);

  drawFrameOverlay(profile, sim, replay, ctrl, session, foreground, onTrack, menu,
                   playingReplay, assigningDrivingButton, scr.inList, rfsAvailable, finishHint,
                   recoveryConnected, canTogglePause, assistDriving, gamepadMenuActive,
                   updateModal, updateOfferPrompt, recovery, width, height, time, tick);

  if (cfg.diagnostics && ticks++ % 300 == 0)
    log("Frame: flags=%u mode=%u menu=%d raceMenu=%d text=%d items=%zu "
        "selection=%d rumble=%d local=%u viewed=%u",
        sim.flags, sim.mode, menu, raceMenu, nativeText, items.size(), selected,
        rumbleDriving, sim.localPlayer, sim.viewedPlayer);
  wasMenu = menu;
  wasRecoveryCapture = recoveryCapture;
  wasReplay = playingReplay;
  previousList = list.kind;
  wasSelectionInList = menu && list.kind != ListKind::None && listSlot(selected) >= 0;
  if (menu && profile && profile->buttonTable && profile->buttonCount &&
      selected >= 0 && selected < int(items.size())) {
    const int nativeCount = *reinterpret_cast<const int *>(imageBase + profile->buttonCount);
    const int id = items[selected].id;
    if (id >= 0 && id < nativeCount) {
      const auto *nativeTable =
          reinterpret_cast<const NativeItem *>(imageBase + profile->buttonTable);
      const auto &n = nativeTable[id];
      prevNativeSelection = {n.owner, n.callback, n.type, n.value, true};
    } else {
      prevNativeSelection = {};
    }
  } else {
    prevNativeSelection = {};
  }
  wasForeground = foreground;
  wasConnected = ctrl.connected;
  {
    std::lock_guard<std::mutex> lock(overlayMutex);
    overlayTargets = nextOverlayTargets;
    overlayShield = nextOverlayShield;
  }
  ImGui::Render();
  auto *drawData = ImGui::GetDrawData();
  if (!drawData->TotalVtxCount)
    return;
  ID3D11RenderTargetView *old = nullptr;
  ID3D11DepthStencilView *oldDepth = nullptr;
  context->OMGetRenderTargets(1, &old, &oldDepth);
  context->OMSetRenderTargets(1, &target, nullptr);
  ImGui_ImplDX11_RenderDrawData(drawData);
  context->OMSetRenderTargets(1, &old, oldDepth);
  if (old)
    old->Release();
  if (oldDepth)
    oldDepth->Release();
}
} // namespace pad
