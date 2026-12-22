#include "runtime_internal.hpp"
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
static std::atomic<bool> pendingTriggerStop{false};
static std::atomic<bool> physicalKeyOrClick{false};
static std::atomic<bool> physicalMouseMoved{false};
static std::atomic<int> physicalMouseClientX{0}, physicalMouseClientY{0};
static std::atomic<bool> physicalMouseHasPos{false};
bool diagnosticsEnabled = false;
HoldConfirm finishHold;
static std::atomic<bool> updateModalActive{false};
static std::atomic<int> updateModalKey{0};
static bool updateOfferAcknowledged = false;
#ifdef LFSPAD_DEV_DIAGNOSTICS
static std::atomic<unsigned> diagnosticKeys{0};
double diagnosticFinishUntil = 0;
#endif

void cancelFinishHold() {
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
    physicalMouseHasPos.store(false);
    physicalKeyOrClick.store(true);
  }
  // LFS asks for confirmation on WM_CLOSE/SC_CLOSE. Cancelling that dialog
  // must leave the mod running; only destruction actually ends the session.
  if (message == WM_DESTROY || message == WM_NCDESTROY) {
    const WNDPROC orig = previousWndProc;
    if (!stopping.load())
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
    physicalMouseHasPos.store(false);
    stopMotors();
    if (!stopAllTriggerFeedback(false))
      pendingTriggerStop.store(true);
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
bool rfsCursor = false;
ControllerId activeSlot = -1;
bool playStationCaptions = false;
DWORD vibrationPreviewResult = ERROR_CANCELLED;
std::uint32_t screenStamp = 0;
ButtonGate gate;
BindingCapture bindingCapture;
Repeat repeat[4];
static double previousTime = 0;
bool wasMenu = false, wasForeground = false, wasConnected = false;
bool wasSelectionInList = false;
NativeItemIdentity prevNativeSelection;
bool stickArmed = false;
static unsigned ticks = 0;
int inputSlot = -1;
bool missingSlot = false;
bool settingsSaveFailed = false;
Config cfg;

namespace {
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
    in.nav[i] = repeat[i].update(directions[i] && foreground && ctrl.connected, time,
                                 !cursorMode && !keyboard);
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
        const int cur = settingsNav.currentRow();
        const bool onSlider = (settingsNav.view == SettingsView::General && cur >= 1 && cur <= 3) ||
                              (settingsNav.view == SettingsView::Driving && (cur == 3 || cur == 6));
        drawCornerHints(width, height, false, {
            {PadLB, text("Sekme", "Tab"), PadRB},
            settingsNav.view == SettingsView::Bindings
                ? HudHint{PadA, text("Tuş ata", "Assign")}
                : HudHint{PadLeft, text("Ayarla", "Adjust"), PadRight},
            {PadB, text("Geri", "Back")}});
        if (settingsNav.view == SettingsView::General)
          drawCornerHints(width, height, true, {
              {PadX, text("Titreşimi dene", "Test")},
              onSlider ? HudHint{PadLT, text("Hızlı", "Fast"), PadRT} : HudHint{-1, nullptr}});
        else if (settingsNav.view == SettingsView::Driving && onSlider)
          drawCornerHints(width, height, true, {{PadLT, text("Hızlı", "Fast"), PadRT}});
        else if (settingsNav.view == SettingsView::Shortcuts)
          drawCornerHints(width, height, true, {
              cur >= 4 ? HudHint{PadX, text("Kategori", "Category")} : HudHint{-1, nullptr},
              {PadY, text("Sıfırla", "Reset")}});
        else if (settingsNav.view == SettingsView::Bindings)
          drawCornerHints(width, height, true, {{PadY, text("Sıfırla", "Reset")}});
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
            {PadDirections, text("Atamak için bir tuşa veya yöne basın",
                                 "Press a button or direction to assign")}});
        drawCornerHints(width, height, true, {{-1, text("Esc / İptal", "Esc / Cancel")}});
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
      } else if (gamepadMenuActive && cfg.controllerIcons) {
        const bool onSlider = !cursorMode && selected >= 0 && selected < int(items.size()) &&
            (items[selected].nativeType == 40 ||
             (profile && isGarageColourSlider(*profile, items[selected])));
        const bool hasSearch = !cursorMode && searchFieldItem >= 0 &&
            searchFieldItem < int(items.size());
        const bool isRacePause = !items.empty() && raceResumeItem >= 0;
        const int quickConfirm = !cursorMode
            ? primaryBottomConfirmAction(items, mainMenuInitial >= 0, isRacePause,
                                         false, optionsInitial >= 0)
            : -1;
        if (onSlider) {
          drawCornerHints(width, height, false, {
              {PadLeft, text("Ayarla", "Adjust"), PadRight},
              {cfg.bindings[Back], text("Geri", "Back")}});
          drawCornerHints(width, height, true, {{PadLT, text("Hızlı", "Fast"), PadRT}});
        } else if (cursorMode) {
          drawCornerHints(width, height, false, {
              {cfg.bindings[Confirm], text("Tıkla", "Click")},
              {cfg.bindings[Back], text("Geri", "Back")},
              {cfg.bindings[CursorMode], text("Seçim", "Selection")}});
        } else {
          drawCornerHints(width, height, false, {
              {cfg.bindings[Confirm], text("Seç", "Select")},
              {cfg.bindings[Back], text("Geri", "Back")}});
          if (inList) {
            drawCornerHints(width, height, true, {
                {PadLT, text("Sayfa", "Page"), PadRT},
                hasSearch ? HudHint{cfg.bindings[Keyboard], text("Ara", "Search")}
                          : (quickConfirm >= 0
                                 ? HudHint{cfg.bindings[Menu], text("Tamam", "OK")}
                                 : HudHint{-1, nullptr})});
          } else if (pedalCalibration) {
            drawCornerHints(width, height, true, {{cfg.bindings[Keyboard], text("Klavye", "Keyboard")}});
          } else {
            const auto bottomHints = bottomJumpHints(items);
            const HudHint jumpHint =
                bottomHints == BottomJumpHints::Both
                    ? HudHint{PadLT, text("Alt butonlar", "Actions"), PadRT}
                : bottomHints == BottomJumpHints::LeftOnly
                    ? HudHint{PadLT, text("Alt buton", "Action")}
                : bottomHints == BottomJumpHints::RightOnly
                    ? HudHint{PadRT, text("Alt buton", "Action")}
                    : HudHint{-1, nullptr};
            const HudHint modHint = (rfsAvailable && optionsInitial >= 0)
                ? HudHint{PadLB, text("Eklenti imleci", "Mod cursor"), PadRB}
                : HudHint{-1, nullptr};
            if (quickConfirm >= 0) {
              drawCornerHints(width, height, true, {
                  {cfg.bindings[Menu], text("Tamam", "OK")},
                  bottomHints == BottomJumpHints::Both ? jumpHint : HudHint{-1, nullptr},
                  hasSearch ? HudHint{cfg.bindings[Keyboard], text("Ara", "Search")}
                            : HudHint{-1, nullptr}});
            } else {
              drawCornerHints(width, height, true, {
                  jumpHint,
                  modHint,
                  hasSearch ? HudHint{cfg.bindings[Keyboard], text("Ara", "Search")}
                            : ((jumpHint.action == nullptr && modHint.action == nullptr)
                                   ? HudHint{cfg.bindings[Keyboard], text("Klavye", "Keyboard")}
                                   : HudHint{-1, nullptr})});
            }
          }
        }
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
    drawQuickMenu(width, height, quickState.hub);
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
             text("LfsPad: Bu LFS sürümü tam desteklenmiyor (sürüş ve imleç açık)",
                  "LfsPad: Unsupported LFS version (driving and cursor active)"),
             meterWarning);
  }
}

void handleUpdateModalInput(const FrameInputs &in, unsigned nativeAction,
                            OverlayClick clicked, bool updateOfferPrompt, int modalKey) {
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
}

void updateReplayPlaybackInput(const ControllerPoll &ctrl, const ReplayState &replay,
                               const FrameInputs &in, bool foreground, bool playingReplay,
                               bool contextChanged) {
  static bool triggerArmed = false;
  if (contextChanged || !foreground || !playingReplay)
    triggerArmed = false;
  if (!foreground || !playingReplay)
    return;
  const auto &pad = ctrl.state.Gamepad;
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

void updateVirtualButtonLayers(const ControllerPoll &ctrl, const FrameInputs &in,
                               bool foreground, bool assigningDrivingButton,
                               bool onTrackBase, bool quickAllowed, bool secondaryModHeld,
                               std::uint16_t secondaryModMask, bool reset,
                               bool contextChanged, bool lostAssignmentFocus,
                               bool updateModal, double time,
                               bool &drivingAssignmentArmedOut,
                               unsigned &secSuppressOut, unsigned &lpSuppressOut) {
  const auto &pad = ctrl.state.Gamepad;
  static NativeButtonAssignmentGate drivingAssignment;
  const bool drivingAssignmentArmed =
      drivingAssignment.update(assigningDrivingButton, reset, in.buttons);
  drivingAssignmentArmedOut = drivingAssignmentArmed;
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
      in.buttons, rawRightX, rawRightY, time, cfg.deadzone * 0.6f);
  const bool quickSharedWithSecondary =
      secondaryModMask != 0 && cfg.quickButton > 0 && quickMasks[cfg.quickButton] == secondaryModMask;
  static LongPressLayerState longPressLayer;
  const bool longPressAllowed = supportsVirtualLayer && cfg.longPressMode > 0 &&
      foreground && ctrl.connected && ctrl.singlePad && !settings && !keyboard && !updateModal &&
      !rfsCursor && ((onTrackBase && !cursorMode && !quickState.open && !quickState.sticky) ||
                     drivingAssignmentArmed);
  std::uint16_t lpEligible =
      cfg.longPressMode == 1 ? 0xF000u : (cfg.longPressMode == 2 ? 0xF3CFu : 0u);
  lpEligible &= std::uint16_t(~secondaryModMask);
  const bool excludeQuickFromLongPress =
      quickAllowed ||
      (drivingAssignmentArmed && cfg.quickButton > 0 &&
       quickMasks[cfg.quickButton] != binding(Menu) &&
       (!quickSharedWithSecondary || cfg.drivingShortcutsMode != DrivingShortcutMode::Off));
  if (excludeQuickFromLongPress)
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
  secSuppressOut = secOut.suppressDirectInput;
  lpSuppressOut = lpOut.suppressDirectInput;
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
}

void updateVirtualKeyboardVisibility(bool nativeText, bool menu, bool gamepadMenuActive,
                                     uintptr_t modal, const FrameInputs &in,
                                     bool &confirm, bool &back) {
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
}

void syncNativeSelectionHistory(const LfsBuildProfile *profile, bool menu, bool recoveryCapture,
                                bool playingReplay, bool foreground, bool ctrlConnected,
                                bool &wasRecoveryCapture, bool &wasReplay) {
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
  wasConnected = ctrlConnected;
}
} // namespace

void blockMenuInput() {
  gate.blocked = 0xffff;
  stickArmed = false;
  for (auto &directionRepeat : repeat)
    directionRepeat = {};
  resetMenuTransientState();
  resetSettingsTriggers();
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
        GetWindowLongPtrA(window, GWLP_WNDPROC) == reinterpret_cast<LONG_PTR>(windowProc)) {
      SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(previousWndProc));
      previousWndProc = nullptr;
    }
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
      0x20, 0x17f,     // Basic Latin + Latin-1 + Latin Extended-A (TR, DE, FR, ES, PT, PL)
      0x0400, 0x04FF,  // Cyrillic (RU)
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
  if (pendingTriggerStop.load() && stopAllTriggerFeedback(true))
    pendingTriggerStop.store(false);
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
    Language liveLang = cfg.language;
    if (cfg.languageAuto && nativeOptions::tryLiveLanguage(liveLang))
      cfg.language = liveLang;
    nativeOptions::setActiveLanguage(cfg.language);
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
    keyboard = manualKeyboard = false;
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
    physicalMouseHasPos.store(false);
    resetMenuTransientState();
    if (!menu && foreground && ctrl.connected && (in.pressed != 0 || in.menuPressed))
      menuInputMode.resetToGamepad();
  } else {
    if (scr.screenChanged)
      physicalMouseHasPos.store(false);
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
      physicalMouseHasPos.store(false);
      resetMenuTransientState();
      if (consumeWakeConfirm) {
        in.confirm = false;
        gate.blocked |= (settings ? XINPUT_GAMEPAD_A : binding(Confirm));
      }
    }
    if (!menuInputMode.isGamepad()) {
      cursorMode = autoCursorMode = rfsCursor = adjustingSlider = editingGarageColour = false;
      resetMenuTransientState();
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

  updateReplayPlaybackInput(ctrl, replay, in, foreground, playingReplay, contextChanged);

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
  bool drivingAssignmentArmed = false;
  unsigned secSuppress = 0, lpSuppress = 0;
  updateVirtualButtonLayers(
      ctrl, in, foreground, assigningDrivingButton, onTrackBase, quickAllowed, secondaryModHeld,
      secondaryModMask, reset, contextChanged, lostAssignmentFocus, updateModal,
      time, drivingAssignmentArmed, secSuppress, lpSuppress);

  if (assigningDrivingButton) {
    // LFS is listening for a driving button. Do not interpret that same
    // press as a menu action, and wait for the opening press to clear.
    blockMenuInput();
  } else if (updateModal && foreground) {
    resetMenuTransientState();
    handleUpdateModalInput(in, nativeAction, clicked, updateOfferPrompt, modalKey);
  } else if (bindingCapture.active()) {
    if (!settings || !foreground || lostAssignmentFocus || !ctrl.connected ||
        activeSlot != ctrl.oldSlot || (pad.bLeftTrigger > 160 && pad.bRightTrigger > 160) ||
        nativeAction == nativeOptions::Cancel) {
      bindingCapture.cancel();
    } else {
      const auto candidate = std::uint16_t(
          in.buttons | (in.diagnosticConfirm ? XINPUT_GAMEPAD_A : 0) |
          ((in.diagnostic & (1u << 8)) ? XINPUT_GAMEPAD_B : 0) |
          ((in.diagnostic & (1u << 9)) ? XINPUT_GAMEPAD_START : 0) |
          (in.diagnosticAssign ? XINPUT_GAMEPAD_X : 0) | (in.diagnostic & dpad));
      const int button = bindingCapture.update(candidate, physical);
      if (button >= 0 && settingsNav.view == SettingsView::Bindings) {
        const int actionIdx = settingsNav.currentRow();
        rebind(cfg.bindings, actionIdx, button);
        persistSettingsNow();
        if (cfg.diagnostics)
          log("Assigned physical button %d to action %d", button, actionIdx);
      }
    }
    if (!bindingCapture.active())
      blockMenuInput();
  } else if (rfsCursor || rfsChanged) {
    resetMenuTransientState();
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
      } else if (inlineAction == nativeOptions::InlineCycleLanguage) {
        if (cfg.languageAuto) {
          cfg.languageAuto = false;
          cfg.language = supportedLanguages[0];
        } else {
          int idx = -1;
          for (int i = 0; i < languageCount; ++i) {
            if (supportedLanguages[i] == cfg.language) {
              idx = i;
              break;
            }
          }
          if (idx < 0 || idx + 1 >= languageCount) {
            cfg.languageAuto = true;
            Language liveLang = Language::English;
            if (nativeOptions::tryLiveLanguage(liveLang))
              cfg.language = liveLang;
            else {
              const std::wstring cfgPath = path(L"cfg.txt");
              HANDLE f = CreateFileW(cfgPath.c_str(), GENERIC_READ,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                     OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
              if (f != INVALID_HANDLE_VALUE) {
                std::string buf(65536, '\0');
                DWORD readBytes = 0;
                if (ReadFile(f, buf.data(), DWORD(buf.size()), &readBytes, nullptr) && readBytes > 0)
                  tryParseLfsCfgLanguage(std::string_view(buf.data(), readBytes), liveLang);
                CloseHandle(f);
              }
              cfg.language = liveLang;
            }
          } else {
            cfg.language = supportedLanguages[idx + 1];
          }
        }
        nativeOptions::setActiveLanguage(cfg.language);
        persistSettingsNow();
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
      } else if (menu && gamepadMenuActive && !cursorMode && !mouseDown) {
        const int quickConfirm = primaryBottomConfirmAction(
            items, mainMenuInitial >= 0, raceMenu, onTrack, optionsInitial >= 0);
        if (quickConfirm >= 0) {
          selected = quickConfirm;
          activate(items[quickConfirm], width, height);
          blockMenuInput();
        } else {
          simKey("esc");
        }
      } else
        simKey("esc");
    }
    const bool jumpToSearch = menu && !settings && !keyboard && !nativeText && !cursorMode &&
        gamepadMenuActive && searchFieldItem >= 0 && searchFieldItem < int(items.size()) &&
        (in.pressed & binding(Keyboard)) && !in.diagnosticKeyboard && !mouseDown;
    if (jumpToSearch) {
      selected = searchFieldItem;
      activate(items[searchFieldItem], width, height);
      blockMenuInput();
    } else {
      updateVirtualKeyboardVisibility(nativeText, menu, gamepadMenuActive, modal, in, confirm, back);
    }
    if (menu && !in.menuPressed) {
      FrameInputs activeIn = in;
      activeIn.confirm = confirm;
      activeIn.back = back;
      std::copy(std::begin(nav), std::end(nav), std::begin(activeIn.nav));
      if (settings) {
        resetMenuTransientState();
        handleSettingsPageInput(profile, ctrl, activeIn, nativeAction, time);
        flushPendingSliderSave(time);
      } else if (keyboard) {
        resetMenuTransientState();
        moveKeyboard(gameKeys, activeIn.nav, activeIn.diagnosticNext);
        if (selectClickedKey(gameKeys, clicked) || activeIn.confirm)
          keyAction();
        if (in.pressed & binding(Secondary))
          localKey(VK_BACK);
        if (activeIn.back)
          closeGameKeyboard(false);
      } else if (gamepadMenuActive) {
        handleMenuNavigation(profile, sim, ctrl, activeIn, scr, menu, raceMenu, onTrack, reset,
                             viewerReady, garageViewInput.armed, rfsX, rfsY, width, height,
                             dt, time, diagnosticOrbitUntil, finishHint);
      }
    }
  } else
    releaseMouse();

  if (colourDragging && (settings || keyboard || cursorMode || (!adjustingSlider && !editingGarageColour)))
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
          quickHubDraining | viewerMask | secSuppress | lpSuppress : 0u)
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
  syncNativeSelectionHistory(profile, menu, recoveryCapture, playingReplay, foreground,
                             ctrl.connected, wasRecoveryCapture, wasReplay);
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
