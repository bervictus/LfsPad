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
static std::atomic<unsigned> diagnosticKeys{0};
static std::atomic<bool> assignmentFocusLost{false};
bool diagnosticsEnabled = false;
static HoldConfirm finishHold;
static double diagnosticFinishUntil = 0;
static void cancelFinishHold() {
  finishHold.cancel();
  diagnosticFinishUntil = 0;
}
static void shutdownRuntime();

static LRESULT CALLBACK windowProc(HWND h, UINT message, WPARAM w, LPARAM l) {
  if (message == WM_CLOSE)
    nativeOptions::closeForExit();
  if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK || message == WM_LBUTTONUP) {
    const POINT p{short(LOWORD(l)), short(HIWORD(l))};
    std::lock_guard<std::mutex> lock(overlayMutex);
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
  }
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
    stopMotors();
    cancelFinishHold();
    diagnosticKeys.store(0);
    releaseKeys(true);
    releaseMouse();
    captureButtons.store(false);
    captureRaceAxes.store(false);
    steeringAssist.store(0);
    diagnosticDrivingPov.store(0xffffffff);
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
bool cursorMode = false, settings = false, keyboard = false, manualKeyboard = false;
bool adjustingSlider = false;
int selected = -1;
SettingsNavigation settingsNav;
Rect settingsFocusRect{};
bool settingsFocusValid = false, settingsConnected = false,
     settingsClutchAvailable = false, clutchUnavailableNotice = false,
     rumbleZeroNotice = false;
const char *settingsProfileVersion = nullptr;
KeyboardSelection gameKeys, profileKeys;
bool modsText = false, gameTextEntry = false, dismissedText = false;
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
bool stickArmed = false;
static unsigned ticks = 0;
int inputSlot = -1;
bool missingSlot = false;
bool shortcutEditor = false, settingsSaveFailed = false;
int shortcutEditMenu = 0, shortcutEditRow = 0;
ShortcutMappings shortcutEditDraft, savedShortcuts;
ShortcutDirections directionsBeforeEdit;
PlayerProfiles profiles;
bool profileNaming = false;
std::wstring profileNameDraft;
Config cfg;

const char *buttonCaption(int index) {
  if (index >= PadUp) {
    const char *directions[] = {text("D-pad ↑", "D-pad ↑"), text("D-pad ↓", "D-pad ↓"),
                                text("D-pad ←", "D-pad ←"), text("D-pad →", "D-pad →")};
    return directions[index - PadUp];
  }
  const char *playStationButtons[] = {text("Çarpı", "Cross"), text("Daire", "Circle"), text("Kare", "Square"), text("Üçgen", "Triangle"), "L1",
                                           "R1", "Options", "Select", "R3", "L3"};
  return playStationCaptions ? playStationButtons[index] : buttonNames[index];
}
const char *bindingName(Action a) {
  return buttonCaption(cfg.bindings[a]);
}
static bool isBindingSetting() {
  return settingsNav.view == SettingsView::Bindings &&
         settingsNav.column == SettingsColumn::Left;
}
const char *quickButtonCaption() {
  const char *quickButtons[] = {text("Kapalı", "Off"), "Back", "L3", "R3"};
  return cfg.quickButton == 1 ? buttonCaption(7) : quickButtons[cfg.quickButton];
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
  {
    std::lock_guard<std::mutex> renderLock(renderMutex);
    stopping.store(true);
    captureButtons.store(false);
    captureRaceAxes.store(false);
    steeringAssist.store(0);
    diagnosticDrivingPov.store(0xffffffff);
    captureQuickInput.store(0);
    monitorInput.store(false);
    pedalSlot.store(-1);
    nativePedals.store(0);
    diagnosticKeys.store(0);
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
  float width = float(client.right), height = float(client.bottom);
  if (width <= 0 || height <= 0)
    return;
  auto &io = ImGui::GetIO();
  double now = GetTickCount64() * .001;
  float dt = previousTime ? float(std::min(now - previousTime, .1)) : 1.f / 60;
  previousTime = now;
  io.DeltaTime = std::max(.001f, dt);
  io.DisplaySize = {width, height};
  ImGui_ImplDX11_NewFrame();
  ImGui::NewFrame();
  double time = ImGui::GetTime();
  if (mouseDown && !cursorDragging && time >= mouseRelease)
    releaseMouse();
  auto sim = pollSim();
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
      modsText || (profile && profile->nativeTextDialog &&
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
  const bool shortcutEditorWasOpen = shortcutEditor;
  const bool nativeSettings = nativeOptions::active();
  if (settings != nativeSettings) {
    if (!nativeSettings)
      loadConfig();
    else {
      settingsNav.reset();
      nativeOptions::resetSliders();
      syncAllSliders();
      settingsSaveFailed = missingSlot = clutchUnavailableNotice = rumbleZeroNotice = false;
      vibrationPreviewResult = ERROR_CANCELLED;
    }
    settings = nativeSettings;
    shortcutEditor = profileNaming = cursorMode = false;
    settingsFocusValid = false;
    bindingCapture.cancel();
    releaseMouse();
    blockMenuInput();
  }
  bool foreground = GetForegroundWindow() == window;
  const unsigned nativeAction = nativeOptions::takeAction();
  OverlayClick pendingClick = OverlayClick::None;
  {
    std::lock_guard<std::mutex> lock(overlayMutex);
    pendingClick = overlayClick;
    overlayClick = OverlayClick::None;
  }
  const auto clicked = foreground ? pendingClick : OverlayClick::None;
  nextOverlayTargets = {};
  nextOverlayShield = {};
  const bool safeUpdateContext = menu && !nativeText && !(sim.flags & (1 | 2 | 512)) &&
      (profile ? (mainMenuInitial >= 0 || optionsInitial >= 0 || nativeSettings) : sim.mode == 0);
  const bool safeUpdateMenu = foreground && sim.known && safeUpdateContext;
  const bool safeUpdateExit = safeUpdateContext;
  pollUpdate(safeUpdateExit, GetTickCount64());
  const bool updateOfferPrompt = safeUpdateMenu && updateView == UpdateView::Offer;
  const bool updateModal = foreground && menu && !nativeText &&
      ((safeUpdateMenu && (updateView == UpdateView::Offer || updateView == UpdateView::Failed)) ||
       updateView == UpdateView::Downloading ||
       (settings && !updateAutomatic &&
        (updateView == UpdateView::Checking || updateView == UpdateView::Offer ||
         updateView == UpdateView::Current || updateView == UpdateView::Failed)));
  static bool wasUpdateModal = false;
  if (updateModal != wasUpdateModal)
    blockMenuInput();
  wasUpdateModal = updateModal;
  // Native menus also poll keyboard state. A down/up in the same call can be
  // missed between frames, so hold generated control keys briefly.
  releaseKeys(!foreground);
  updateNativeControllers(time);
  XINPUT_STATE state{};
  static int xinputCount = 0;
  static double checkPads = 0;
  const ControllerId oldSlot = activeSlot;
  if (inputSlot >= 0 &&
      (inputSlot != nativePreference || !isNativeController(activeSlot)))
    activeSlot = controllerForPreference(inputSlot, activeSlot);
  const auto controllerStatus = readController(activeSlot, state);
  bool connected = controllerStatus == ERROR_SUCCESS;
  const bool lostPad = wasConnected && oldSlot == activeSlot &&
                       controllerStatus == ERROR_DEVICE_NOT_CONNECTED;
  if (!connected && inputSlot == nativePreference) {
    activeSlot = controllerForPreference(inputSlot, activeSlot);
    connected = readController(activeSlot, state) == ERROR_SUCCESS;
  }
  if (!connected && inputSlot < 0) {
    static double nextScan = 0;
    if (time >= nextScan) {
      nextScan = time + 1;
      for (int i = 0; i < 4; ++i)
        if (readXInputController(i, state) == ERROR_SUCCESS) {
          activeSlot = i;
          connected = true;
          break;
        }
      if (!connected) {
        activeSlot = controllerForPreference(nativePreference, activeSlot);
        connected = readController(activeSlot, state) == ERROR_SUCCESS;
      }
    }
  }
  if (!connected)
    state = {};
  if (time >= checkPads || connected != wasConnected || oldSlot != activeSlot) {
    checkPads = time + 1;
    xinputCount = 0;
    for (int slot = 0; slot < 4; ++slot) {
      XINPUT_STATE other{};
      if (readXInputController(slot, other) == ERROR_SUCCESS)
        ++xinputCount;
    }
  }
  const int padCount = xinputCount + nativeControllerCount();
  const bool singlePad = connected && padCount == 1;
  const bool native = isNativeController(activeSlot);
  playStationCaptions = native && controllerUsesPlayStationButtons(activeSlot);
  const auto nativeVidPid = native ? controllerVidPid(activeSlot) : 0;
  if (connected != wasConnected || oldSlot != activeSlot)
    log("%s connected=%d device=%lld", native ? "Native gamepad" : "XInput",
        connected, static_cast<long long>(activeSlot));
  std::uint32_t stamp = 2166136261;
  for (auto &item : items) {
    stamp = (stamp ^ item.signature) * 16777619;
    unsigned f[4];
    std::memcpy(f, &item.rect, 16);
    for (auto x : f)
      stamp = (stamp ^ x) * 16777619;
  }
  const bool layoutChanged = stamp != screenStamp;
  const bool newList = list.kind != previousList;
  const bool inList = list.kind != ListKind::None;
  const bool garageScrolling = scrollTarget >= 0 && scrollKind >= ListKind::Setups &&
                               (garageRoot || garageSkins);
  static bool wasRaceMenu = false;
  const bool enteredRaceMenu = raceMenu && !wasRaceMenu;
  const bool screenChanged = newList || wasGarageViewer != garageViewer ||
      (layoutChanged && !inList && !garageScrolling);
  screenStamp = stamp;
  if (screenChanged || (menu && !wasMenu)) {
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
    if (enteredRaceMenu && raceResumeItem >= 0)
      selected = raceResumeItem;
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
  if (newList || !foreground || !menu) {
    scrollTarget = -1;
    restoreAfterScroll = false;
  }
  if (menu && inList && scrollTarget < 0 && (newList || layoutChanged)) {
    const int restored = restoreList();
    if (restored >= 0)
      selected = list.entries[restored].item;
    else if (newList) {
      selected = list.entries.front().item;
      const auto &saved = listSelections[size_t(list.kind)];
      if (foreground && saved.labelHash && list.total &&
          saved.first != list.first && saved.first <= list.total - list.visible) {
        beginListScroll(saved.first, 0, list.kind);
        restoreAfterScroll = true;
      }
    }
  }
  if (selected >= int(items.size()))
    selected = items.empty() ? -1 : 0;
  static bool wasReplay = false;
  const bool contextChanged =
      menu != wasMenu || playingReplay != wasReplay ||
      foreground != wasForeground || connected != wasConnected ||
      oldSlot != activeSlot;
  const bool reset = screenChanged || contextChanged;
  auto buttons = state.Gamepad.wButtons;
  auto pressed = gate.update(buttons, reset || !foreground || !connected);
  if (reset)
    stickArmed = false;
  if (reset && cursorDragging)
    releaseMouse();
  float lx = analog(state.Gamepad.sThumbLX, cfg.deadzone),
        ly = analog(state.Gamepad.sThumbLY, cfg.deadzone);
  if (lx == 0 && ly == 0)
    stickArmed = true;
  auto held = gate.held(buttons);
  bool confirm =
           (pressed & (settings ? XINPUT_GAMEPAD_A : binding(Confirm))) != 0,
       back = (pressed & (settings ? XINPUT_GAMEPAD_B : binding(Back))) != 0;
  // A D-pad direction assigned to an action must not move focus as well.
  const auto reservedDirections = settings ? 0u
      : binding(Confirm) | binding(Back) | binding(Menu) | binding(Keyboard) |
            (keyboard ? binding(Secondary)
             : binding(CursorMode) | (cursorMode ? binding(Secondary)
                                               : binding(PreviousTab) | binding(NextTab)));
  const auto navButtons = held & ~reservedDirections;
  bool directions[] = {
      bool(navButtons & XINPUT_GAMEPAD_DPAD_UP) || (stickArmed && ly > .55f),
      bool(navButtons & XINPUT_GAMEPAD_DPAD_DOWN) || (stickArmed && ly < -.55f),
      bool(navButtons & XINPUT_GAMEPAD_DPAD_LEFT) || (stickArmed && lx < -.55f),
      bool(navButtons & XINPUT_GAMEPAD_DPAD_RIGHT) || (stickArmed && lx > .55f)};
  bool nav[4]{};
  for (int i = 0; i < 4; ++i)
    nav[i] = repeat[i].update(directions[i] && foreground && connected, time,
                              focusedList().kind != ListKind::None &&
                                  !cursorMode && !settings && !keyboard && i < 2);
  // Execute after the diagnostic chord is released. Otherwise generated Esc
  // would inherit Ctrl+Shift and invoke an OS shortcut instead of LFS Back.
  unsigned diagnostic = (GetAsyncKeyState(VK_CONTROL) & 0x8000) ||
                                (GetAsyncKeyState(VK_SHIFT) & 0x8000) ||
                                (GetAsyncKeyState(VK_MENU) & 0x8000)
                            ? 0
                            : diagnosticKeys.exchange(0);
  if (!cfg.diagnostics || !foreground)
    diagnostic = 0;
  const bool lostAssignmentFocus = assignmentFocusLost.exchange(false);
  static bool pedalsArmed = false;
  const bool pedalSource = foreground && connected && singlePad;
  if (!pedalSource || lostAssignmentFocus || activeSlot != oldSlot)
    pedalsArmed = false;
  if (pedalSource && !state.Gamepad.bLeftTrigger && !state.Gamepad.bRightTrigger)
    pedalsArmed = true;
  pedalSlot.store(pedalSource && pedalsArmed && !native ? int(activeSlot) : -1);
  const auto pedals = (std::uint64_t(state.Gamepad.bRightTrigger) << 40) |
                      (std::uint64_t(state.Gamepad.bLeftTrigger) << 32) |
                      nativeVidPid;
  nativePedals.store(pedalSource && pedalsArmed && nativeVidPid ? pedals : 0);
  const bool diagnosticAssign = (diagnostic & (1u << 16)) != 0;
  if (diagnostic)
    log("Diagnostic action mask=%03x", diagnostic);
  for (int i = 0; i < 4; ++i)
    nav[i] |= (diagnostic & (1u << i)) != 0;
  bool diagnosticNext = (diagnostic & (1 << 5)) != 0,
       diagnosticConfirm = (diagnostic & (1 << 6)) != 0,
       diagnosticKeyboard = (diagnostic & (1 << 7)) != 0,
       diagnosticSettings = (diagnostic & (1 << 4)) != 0;
  confirm |= diagnosticConfirm;
  back |= (diagnostic & (1 << 8)) != 0;
  const bool menuPressed =
      (pressed & (settings ? XINPUT_GAMEPAD_START : binding(Menu))) ||
      (diagnostic & (1 << 9));
  const auto &pad = state.Gamepad;
  static ControllerCheck controllerCheck;
  static bool controllerCheckOpen = false, controllerCheckDrain = false;
  static ControllerId checkedController = -1;
  static uintptr_t checkedModal = 0;
  if (!settings || !menu)
    controllerCheckOpen = false;
  if (controllerCheckOpen && !controllerCheck.complete() &&
      (!foreground || lostAssignmentFocus || !connected || contextChanged ||
       activeSlot != checkedController || modal != checkedModal))
    controllerCheck.interrupt();
  const auto beginControllerCheck = [&] {
    controllerCheck = {};
    checkedController = activeSlot;
    checkedModal = modal;
    controllerCheckOpen = true;
    if (!connected)
      controllerCheck.interrupt();
    blockMenuInput();
  };
  static SettingsTriggerChord settingsChord;
  static double diagnosticTriggersUntil = 0;
  const bool settingsChordAllowed = profile && menu && foreground && !contextChanged &&
      !lostAssignmentFocus && (connected || cfg.diagnostics) && !nativeText && !keyboard &&
      !garageViewer && !adjustingSlider && !cursorDragging && !bindingCapture.active() &&
      !nativeButtonAssignment && !controllerCheckOpen && !profileNaming &&
      (!pedalCalibration || settings);
  if (!settingsChordAllowed)
    diagnosticTriggersUntil = 0;
  else if (diagnosticSettings)
    diagnosticTriggersUntil = time + SettingsTriggerChord::duration + .18;
  constexpr auto rfsChord = XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER;
  const bool rfsAvailable = GetModuleHandleW(L"rfs.dll") != nullptr;
  const bool rfsAllowed = rfsAvailable && foreground && menu && (connected || cfg.diagnostics) &&
                          !settings && !keyboard && !nativeText && !nativeButtonAssignment &&
                          !pedalCalibration && !garageViewer && !lostAssignmentFocus && activeSlot == oldSlot;
  const bool rfsChordPressed = ((held & rfsChord) == rfsChord && (pressed & rfsChord)) ||
                               (diagnostic & (1u << 19));
  static bool rfsStickReady = false;
  const bool wasRfsCursor = rfsCursor;
  if (!rfsAllowed || (rfsCursor && (back || menuPressed)))
    rfsCursor = false;
  else if (rfsChordPressed)
    rfsCursor = !rfsCursor;
  const bool rfsChanged = wasRfsCursor != rfsCursor;
  if (rfsChanged) {
    releaseMouse();
    blockMenuInput();
    cursorMode = false;
    rfsStickReady = false;
    log("RFS menu cursor: %s", rfsCursor ? "open" : "closed");
  }
  const float rfsX = analog(pad.sThumbRX, cfg.deadzone);
  const float rfsY = analog(pad.sThumbRY, cfg.deadzone);
  const bool diagnosticTriggers = time < diagnosticTriggersUntil;
  const bool toggleSettings = settingsChord.update(
      diagnosticTriggers ? 255 : pad.bLeftTrigger,
      diagnosticTriggers ? 255 : pad.bRightTrigger, time,
      settingsChordAllowed && !rfsCursor && !rfsChanged);
  static double openSettingsUntil = 0;
  if (!foreground || lostAssignmentFocus || nativeText || time >= openSettingsUntil)
    openSettingsUntil = 0;
  if (openSettingsUntil && nativeOptions::canOpen()) {
    nativeOptions::open();
    openSettingsUntil = 0;
  }
  const auto shortcutScreen = profile && menu && !nativeText ? findShortcutScreen(*profile, modal, raceMenu)
                                             : ShortcutScreen::None;
  const auto menuShortcuts = profile ? findMenuShortcuts(*profile, shortcutScreen, modal)
                                     : ResolvedShortcuts{};
  const bool hasMenuShortcuts =
      std::any_of(menuShortcuts.begin(), menuShortcuts.end(),
                  [](const ResolvedShortcut &shortcut) { return shortcut.label != nullptr; });
  const bool shortcutContext = menu && foreground && (connected || cfg.diagnostics) &&
      !lostAssignmentFocus && !nativeText && !settings && !keyboard && !nativeButtonAssignment &&
      !rfsCursor && !rfsChanged && !cursorMode && !adjustingSlider && !menuPressed &&
      !toggleSettings && !diagnosticKeyboard && !(pressed & (binding(CursorMode) | binding(Keyboard)));
  const bool canUseMenuShortcuts = shortcutContext && hasMenuShortcuts && !reset;
  const auto modifier = binding(SettingsModifier);
  static ShortcutGesture shortcutGesture;
  static bool diagnosticMenuShortcuts = false;
  static Favorite pendingFavorite = Favorite::None;
  static ShortcutScreen favoriteSource = ShortcutScreen::None;
  static uintptr_t favoriteOwner = 0;
  static FavoriteRoute favoriteRoute;
  static double favoriteErrorUntil = 0;
  static Favorite failedFavorite = Favorite::None;
  const bool clutchSession = sim.known && (sim.flags & 1) && !(sim.flags & 2) &&
                            !replay.active && sim.localPlayer && sim.localPlayer == sim.viewedPlayer;
  if (favoriteRoute.favorite != Favorite::None &&
      (!shortcutContext || contextChanged || (favoriteRoute.favorite == Favorite::Clutch && !clutchSession))) {
    releaseMouse();
    favoriteRoute.cancel();
    blockMenuInput();
  }
  if (!canUseMenuShortcuts || shortcutScreen != favoriteSource || modal != favoriteOwner)
    pendingFavorite = Favorite::None;
  const bool cancelShortcut = back && (shortcutGesture.waiting || (held & modifier) ||
                                      diagnosticMenuShortcuts);
  if (cancelShortcut) {
    pendingFavorite = Favorite::None;
    blockMenuInput();
  }
  if (!canUseMenuShortcuts || cancelShortcut)
    diagnosticMenuShortcuts = false;
  else if (diagnostic & (1u << 18))
    diagnosticMenuShortcuts = !diagnosticMenuShortcuts;
  const bool otherShortcutInput = (buttons & ~modifier) != 0 ||
      lx != 0.f || ly != 0.f || rfsX != 0.f || rfsY != 0.f ||
      pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD ||
      pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
  const bool physicalShortcutPanel = shortcutGesture.update(
      canUseMenuShortcuts && favoriteRoute.favorite == Favorite::None, cfg.shortcutSequential,
      (held & modifier) != 0, (pressed & modifier) != 0, otherShortcutInput, cancelShortcut);
  bool menuShortcutsOpen = physicalShortcutPanel || diagnosticMenuShortcuts;
  const bool shortcutCaptured = menuShortcutsOpen || cancelShortcut ||
      pendingFavorite != Favorite::None || favoriteRoute.favorite != Favorite::None;
  static ShortcutInputDrain shortcutInput;
  shortcutInput.update(shortcutEditorWasOpen, shortcutCaptured, lx != 0.f || ly != 0.f,
                       buttons & (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_B |
                                  XINPUT_GAMEPAD_X | XINPUT_GAMEPAD_START));
  bool finishHint = false;
  const auto session = raceSession(sim.known, sim.flags, replay.active,
                                   replay.confirmedAbsent);
  const bool onTrack = sim.known && sim.mode == 0 &&
                       session != RaceSession::Outside && (sim.flags & 1);
  const auto clutchPage = profile && settings && clutchSession && (raceMenu || shortcutScreen == ShortcutScreen::Options)
      ? favoritePage(*profile, Favorite::Clutch, shortcutScreen, modal, shortcutScreen, modal)
      : FavoritePage::Other;
  const bool clutchAvailable = profile && (clutchPage == FavoritePage::Driver ? nativeClutchItem(*profile, modal) >= 0
      : favoriteItem(*profile, nextFavoritePage(Favorite::Clutch, clutchPage), shortcutScreen, modal) >= 0);
  settingsConnected = connected;
  settingsClutchAvailable = clutchAvailable;
  settingsProfileVersion = profile ? profile->version : nullptr;
  const bool canTogglePause = onTrack && foreground && !menu &&
                             !(sim.flags & 8) && !menuPressed && !back;
  static PadRecovery recovery;
  static bool testDisconnect = false, simulateDisconnected = false;
  bool simulatedLoss = false;
  if (!cfg.diagnostics || session == RaceSession::Outside) {
    testDisconnect = simulateDisconnected = false;
  } else if (onTrack && !menu && diagnosticNext) {
    testDisconnect = true;
    simulateDisconnected = !simulateDisconnected;
    simulatedLoss = simulateDisconnected;
    log("Diagnostic controller disconnect=%d", simulateDisconnected);
  }
  const bool recoveryConnected = testDisconnect ? !simulateDisconnected : connected;
  const bool recoveryLost = onTrack && (testDisconnect ? simulatedLoss : lostPad);
  const auto previousRecovery = recovery.phase;
  const auto action = recovery.update(session, recoveryLost, recoveryConnected,
                                      (sim.flags & 4) != 0, canTogglePause,
                                      confirm, now);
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
    if ((confirm || back) && !menuPressed && !replay.seeking) {
      if (back)
        simKey("esc");
      else if (simCommand("/press space"))
        log("Replay play/pause");
    }
    const auto &pad = state.Gamepad;
    if (pad.bLeftTrigger <= 30 && pad.bRightTrigger <= 30)
      triggerArmed = true;
    int seek = triggerDirection(pad.bLeftTrigger, pad.bRightTrigger);
    if (diagnostic & (1 << 12))
      seek = 1;
    if (diagnostic & (1 << 13))
      seek = -1;
    if (triggerArmed && seek) {
      triggerArmed = false;
      if (!confirm && !back && !menuPressed)
        seekReplay(seek);
    }
  }

  // Keep the steering stick, throttle/brake axis and other driving buttons
  // available while the quick menu is open.
  static double quickHeldAt = 0;
  static bool quickOpen = false, quickStickArmed = false, quickDrain = false;
  static bool diagnosticQuick = false, quickChordConsumed = false;
  static QuickAction quickAction = QuickAction::None;
  static QuickHubState quickHub;
  static Repeat quickNavRepeat[2];
  static bool quickStickNavArmed = true;
  const bool onTrackReady = foreground && !menu && !playingReplay && !recoveryConsumesConfirm &&
      sim.known && !replay.active && (sim.flags & 1) &&
      !(sim.flags & (8 | 16 | 256 | 32768)) && sim.mode == 0 &&
      (!native || knownPlayStationButtonLayout(nativeVidPid)) &&
      ((connected && singlePad) || cfg.diagnostics);
  const bool quickAllowed = onTrackReady && cfg.quickButton &&
      quickMasks[cfg.quickButton] != binding(Menu);
  const bool drivingShortcutAllowed =
      onTrackReady && cfg.drivingShortcutsMode != DrivingShortcutMode::Off;
  if (!onTrackReady)
    clearDrivingToast();
  const auto quickMask = quickMasks[cfg.quickButton];
  const float quickX = analog(state.Gamepad.sThumbRX, cfg.deadzone);
  const float quickY = analog(state.Gamepad.sThumbRY, cfg.deadzone);
  if (!quickAllowed || contextChanged || menuPressed) {
    quickHeldAt = 0;
    quickOpen = diagnosticQuick = quickStickArmed = false;
    if (!quickAllowed)
      quickChordConsumed = false;
  } else if (diagnostic & (1 << 14)) {
    quickOpen = diagnosticQuick = !diagnosticQuick;
    quickAction = QuickAction::None;
    quickStickArmed = true;
    quickStickNavArmed = true;
    if (quickOpen)
      quickHub.reset();
  } else if (diagnosticQuick) {
    if (cfg.drivingShortcutsMode != DrivingShortcutMode::Off &&
        ((pressed & (XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER)) ||
         (diagnostic & ((1u << 10) | (1u << 11))))) {
      const bool next = (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER) || (diagnostic & (1u << 11));
      quickHub.switchTab(next ? 1 : -1);
    }
    if (quickHub.tab == 0) {
      if (nav[0]) quickAction = QuickAction::Camera;
      if (nav[2]) quickAction = QuickAction::Mirror;
      if (nav[3]) quickAction = QuickAction::Pit;
      if (confirm || back) {
        if (confirm && !back)
          applyQuickAction(quickAction);
        quickOpen = diagnosticQuick = false;
      }
    } else {
      if (nav[0] != nav[1])
        quickHub.moveRow(nav[0] ? -1 : 1);
      if (confirm)
        executeDrivingShortcut(quickHub.activeShortcutIndex(), time);
      if (back)
        quickOpen = diagnosticQuick = false;
    }
  } else if ((quickHeldAt != 0 ? buttons : held) & quickMask) {
    if (quickHeldAt == 0) {
      quickHeldAt = time;
      quickChordConsumed = false;
    }
    if (!quickOpen && !quickChordConsumed) {
      const auto dpadPressed = pressed & dpad;
      if (drivingShortcutAllowed && dpadPressed) {
        const int sc = resolveDrivingShortcutTrigger(
            cfg.drivingShortcutsMode, cfg.drivingShortcuts, true, buttons & dpad, dpadPressed);
        if (sc >= 0) {
          executeDrivingShortcut(sc, time);
          quickChordConsumed = true;
        }
      }
      if (!quickChordConsumed && time - quickHeldAt >= .28) {
        quickOpen = true;
        quickDrain = connected;
        quickAction = QuickAction::None;
        quickHub.reset();
        quickNavRepeat[0] = {};
        quickNavRepeat[1] = {};
        quickStickNavArmed = (quickY == 0);
      }
    }
    if (quickOpen) {
      if (cfg.drivingShortcutsMode != DrivingShortcutMode::Off) {
        if (pressed & XINPUT_GAMEPAD_LEFT_SHOULDER)
          quickHub.switchTab(-1);
        if (pressed & XINPUT_GAMEPAD_RIGHT_SHOULDER)
          quickHub.switchTab(1);
      }
      if (quickHub.tab == 0) {
        if (quickX == 0 && quickY == 0)
          quickStickArmed = true;
        if (quickStickArmed)
          quickAction = quickDirection(quickX, quickY);
      } else {
        if (std::abs(quickY) < .35f)
          quickStickNavArmed = true;
        const bool upHeld = ((buttons & XINPUT_GAMEPAD_DPAD_UP) != 0) ||
                            (quickStickNavArmed && quickY > .55f);
        const bool downHeld = ((buttons & XINPUT_GAMEPAD_DPAD_DOWN) != 0) ||
                              (quickStickNavArmed && quickY < -.55f);
        if (quickNavRepeat[0].update(upHeld, time, true))
          quickHub.moveRow(-1);
        if (quickNavRepeat[1].update(downHeld, time, true))
          quickHub.moveRow(1);
        if ((pressed & XINPUT_GAMEPAD_A) || diagnosticConfirm)
          executeDrivingShortcut(quickHub.activeShortcutIndex(), time);
        if (pressed & XINPUT_GAMEPAD_B) {
          quickOpen = false;
          quickChordConsumed = true;
        }
      }
    }
  } else {
    if (quickOpen && quickHub.tab == 0)
      applyQuickAction(quickAction);
    quickHeldAt = 0;
    quickOpen = quickStickArmed = quickChordConsumed = false;
  }
  if (!quickOpen && quickHeldAt == 0 && !quickChordConsumed && drivingShortcutAllowed) {
    const auto dpadPressed = pressed & dpad;
    if (dpadPressed) {
      const int sc = resolveDrivingShortcutTrigger(
          cfg.drivingShortcutsMode, cfg.drivingShortcuts, false, buttons & dpad, dpadPressed);
      if (sc >= 0)
        executeDrivingShortcut(sc, time);
    }
  }
  if (!foreground || !connected || oldSlot != activeSlot ||
      (!quickOpen && quickX == 0 && quickY == 0))
    quickDrain = false;
  const bool quickFilterDirectPov =
      (drivingShortcutAllowed &&
       drivingShortcutsUseDirectDpad(cfg.drivingShortcutsMode, cfg.drivingShortcuts)) ||
      quickHeldAt != 0 || quickOpen || quickChordConsumed;
  const unsigned quickHubCapture =
      (quickOpen ? ((1u << 0) | (1u << 1) | (1u << 4) | (1u << 5) | drivingPovMask) : 0u) |
      (quickFilterDirectPov ? drivingPovMask : 0u);
  static GarageViewInput garageViewInput;
  if (!connected || oldSlot != activeSlot)
    garageViewInput = {};
  const bool viewerReady = garageViewer && foreground && connected && singlePad &&
                           !settings && !keyboard && !cursorMode;
  const auto viewerMask = garageViewInput.update(
      viewerReady, contextChanged || lostAssignmentFocus,
      quickX != 0 || quickY != 0, pad.bLeftTrigger > 30 || pad.bRightTrigger > 30);
  constexpr unsigned quickButtonBits[]{0, 1u << 6, 1u << 8, 1u << 9};
  // LFS can bind these XUSB/PlayStation buttons to its own Escape action.
  // Consume Back and Start before they reach LFS so only our Menu action can
  // request the race menu. The driving-assignment screen still sees raw input.
  constexpr unsigned nativeMenuButtons = (1u << 6) | (1u << 7);
  const bool checkTriggersHeld = pad.bLeftTrigger > ControllerCheck::neutralTrigger ||
                                 pad.bRightTrigger > ControllerCheck::neutralTrigger;
  controllerCheckDrain = controllerCheckOpen || (controllerCheckDrain && checkTriggersHeld);
  const auto nativeMenuFilter = nativeButtonAssignment && !settings ? 0u : nativeMenuButtons;
  const auto quickFilter = (quickAllowed ? quickButtonBits[cfg.quickButton] : 0u) |
                           (quickDrain ? rightStickMask : 0u) |
                           ((settingsChord.draining || controllerCheckDrain) ? triggerAxisMask : 0u);
  static double diagnosticOrbitUntil = 0;
  static double rumblePreviewUntil = 0;
  static ControllerId rumblePreviewSlot = -1;
  if (!viewerReady || contextChanged || lostAssignmentFocus)
    diagnosticOrbitUntil = 0;
  else if (diagnostic & (1u << 17))
    diagnosticOrbitUntil = time + .40;
  const bool assigningDrivingButton = foreground && nativeButtonAssignment && !settings;
  static NativeButtonAssignmentGate drivingAssignment;
  static double drivingTestUntil = 0;
  static unsigned drivingTestPov = 0xffffffff;
  const bool drivingAssignmentArmed = drivingAssignment.update(assigningDrivingButton, reset, buttons);
  if (drivingAssignmentArmed && singlePad && (diagnostic & dpad)) {
    const unsigned angles[]{0, 18000, 27000, 9000};
    for (int i = 0; i < 4; ++i)
      if (diagnostic & (1u << i)) {
        drivingTestPov = angles[i];
        drivingTestUntil = time + .15;
        break;
      }
  }
  diagnosticDrivingPov.store(assigningDrivingButton && time < drivingTestUntil
                                 ? drivingTestPov : 0xffffffff);
  if (!assigningDrivingButton)
    drivingTestUntil = 0;
  if (assigningDrivingButton) {
    // LFS is listening for a driving button. Do not interpret that same
    // press as a menu action, and wait for the opening press to clear.
    blockMenuInput();
  } else if (updateModal && foreground) {
    if (updateView == UpdateView::Offer) {
      if (updateOfferPrompt) {
        if (nav[2] || nav[3])
          updateAccept = nav[2];
        if (back || menuPressed || clicked == OverlayClick::UpdateLater ||
            (confirm && !updateAccept)) {
          updateView = UpdateView::Idle;
          blockMenuInput();
        } else if (clicked == OverlayClick::UpdateAccept || (confirm && updateAccept)) {
          if (!startUpdate(true, updateAutomatic)) {
            updateAutomatic = false;
            updateView = UpdateView::Failed;
          }
          blockMenuInput();
        }
      } else if (confirm || back || menuPressed || clicked == OverlayClick::UpdateAccept) {
        updateAutomatic = true;
        blockMenuInput();
      }
    } else if ((updateView == UpdateView::Failed || updateView == UpdateView::Current) &&
               (confirm || back || menuPressed || clicked == OverlayClick::UpdateAccept)) {
      updateView = UpdateView::Idle;
      blockMenuInput();
    }
  } else if (bindingCapture.active()) {
    if (!settings || !foreground || lostAssignmentFocus || !connected ||
        activeSlot != oldSlot || (pad.bLeftTrigger > 160 && pad.bRightTrigger > 160) ||
        diagnosticSettings) {
      bindingCapture.cancel();
    } else {
      const auto candidate = std::uint16_t(
          buttons | (diagnosticConfirm ? XINPUT_GAMEPAD_A : 0) |
          ((diagnostic & (1u << 8)) ? XINPUT_GAMEPAD_B : 0) |
          ((diagnostic & (1u << 9)) ? XINPUT_GAMEPAD_START : 0) |
          (diagnosticAssign ? XINPUT_GAMEPAD_X : 0) | (diagnostic & dpad));
      const int button = bindingCapture.update(candidate, physical);
      if (button >= 0 && settingsNav.view == SettingsView::Bindings) {
        rebind(cfg.bindings, settingsNav.leftRow, button);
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
      if (confirm && !mouseDown)
        clickAt(float(p.x), float(p.y), false, (buttons & binding(Confirm)) != 0);
      if (cursorDragging && !(buttons & binding(Confirm)))
        releaseMouse();
      if (pressed & binding(Secondary))
        clickAt(float(p.x), float(p.y), true);
      if (nav[0] != nav[1])
        wheel(nav[0] ? WHEEL_DELTA : -WHEEL_DELTA);
    }
  } else if (foreground && !recoveryConsumesConfirm) {
    if (toggleSettings) {
      if (settings)
        nativeOptions::leave();
      else if (nativeOptions::canOpen())
        nativeOptions::open();
      else if (profile) {
        int options = -1;
        if (shortcutScreen == ShortcutScreen::Main)
          options = findShortcutItem(*profile, shortcutMenu(ShortcutScreen::Main).targets[2], modal);
        else if (shortcutScreen == ShortcutScreen::Race)
          options = findShortcutItem(*profile, shortcutMenu(ShortcutScreen::Race).targets[3], modal);
        if (options >= 0) {
          activate(items[options], width, height);
          openSettingsUntil = time + 1.5;
        } else if (simCommand("/shift O"))
          openSettingsUntil = time + 1.5;
      }
      cursorMode = false;
      releaseMouse();
      blockMenuInput();
    } else if (menuPressed) {
      if (profileNaming) {
        finishProfileName(true);
      } else if (controllerCheckOpen) {
        controllerCheckOpen = false;
        blockMenuInput();
      } else if (keyboard) {
        closeGameKeyboard(true);
      } else if (settings) {
        nativeOptions::leave();
        blockMenuInput();
        confirm = back = false;
        std::fill(std::begin(nav), std::end(nav), false);
      } else
        simKey("esc");
    }
    static bool wasNativeText = false;
    static uintptr_t keyboardOwner = 0;
    if (!nativeText || !wasNativeText || modal != keyboardOwner) {
      dismissedText = false;
      if (nativeText) {
        gameKeys = {};
        gameKeys.row = 1;
        manualKeyboard = false;
        keyboard = true;
        confirm = back = false;
        blockMenuInput();
      }
    }
    wasNativeText = nativeText;
    keyboardOwner = modal;
    if (menu && !toggleSettings && !menuPressed &&
        ((pressed & binding(Keyboard)) || diagnosticKeyboard) &&
        !settings) {
      if (keyboard && !diagnosticKeyboard)
        gameKeys.upper = !gameKeys.upper;
      else {
        keyboard = !keyboard;
        manualKeyboard = keyboard;
        dismissedText = !keyboard;
        blockMenuInput();
      }
    }
    if (nativeText && !manualKeyboard && !settings)
      keyboard = !dismissedText && (!menuPressed || keyboard);
    if (!nativeText && !manualKeyboard)
      keyboard = false;
    if (!menu) {
      keyboard = manualKeyboard = profileNaming = false;
      cursorMode = false;
    }
    if (menu && !toggleSettings && !menuPressed) {
      if (keyboard) {
        moveKeyboard(gameKeys, nav, diagnosticNext);
        if (selectClickedKey(gameKeys, clicked) || confirm)
          keyAction();
        if (pressed & binding(Secondary))
          localKey(VK_BACK);
        if (back)
          closeGameKeyboard(false);
      } else if (settings && profileNaming) {
        if (back) {
          finishProfileName(false);
        } else {
          moveKeyboard(profileKeys, nav, diagnosticNext);
          if ((pressed & XINPUT_GAMEPAD_X) || diagnosticAssign) {
            if (!profileNameDraft.empty())
              profileNameDraft.pop_back();
          } else if ((pressed & XINPUT_GAMEPAD_Y) || diagnosticKeyboard) {
            profileKeys.upper = !profileKeys.upper;
          } else if (selectClickedKey(profileKeys, clicked) || confirm) {
            keyAction();
          }
        }
      } else if (settings && controllerCheckOpen) {
        if (back) {
          controllerCheckOpen = false;
          blockMenuInput();
        } else if (controllerCheck.interrupted || controllerCheck.complete()) {
          if (confirm && connected)
            beginControllerCheck();
        } else {
          controllerCheck.update(buttons & dpad, pad.bLeftTrigger, pad.bRightTrigger,
              confirm, (pressed & XINPUT_GAMEPAD_X) || diagnosticAssign, now);
        }
      } else if (settings && shortcutEditor) {
        if (back || confirm) {
          if (!back) {
            cfg.shortcuts = shortcutEditDraft;
            vibrationPreviewResult = ERROR_CANCELLED;
          }
          shortcutEditor = false;
          blockMenuInput();
        } else if ((pressed & XINPUT_GAMEPAD_X) || diagnosticAssign) {
          directionsBeforeEdit = shortcutEditDraft[shortcutEditMenu] =
              defaultShortcutDirections;
        } else {
          if (nav[0] != (nav[1] || diagnosticNext)) {
            shortcutEditRow = (shortcutEditRow + (nav[0] ? 4 : 1)) % 5;
            directionsBeforeEdit = shortcutEditDraft[shortcutEditMenu];
          }
          if (nav[2] != nav[3])
            adjustShortcut(nav[2] ? -1 : 1);
        }
      } else if (settings) {
        using namespace nativeOptions;
        float sliderVal = 0.f;
        if (takeSliderValue(0, sliderVal)) {
          cfg.deadzone = std::clamp(std::round(sliderVal) / 100.f, .1f, .45f);
          settingsNav.view = SettingsView::Main;
          settingsNav.column = SettingsColumn::Left;
          settingsNav.leftRow = deadzoneSetting;
          missingSlot = clutchUnavailableNotice = false;
        }
        if (takeSliderValue(1, sliderVal)) {
          cfg.cursorSpeed = std::clamp(std::round(sliderVal / 10.f) * 10.f, 200.f, 2400.f);
          settingsNav.view = SettingsView::Main;
          settingsNav.column = SettingsColumn::Left;
          settingsNav.leftRow = cursorSpeedSetting;
          missingSlot = clutchUnavailableNotice = false;
        }
        if (takeSliderValue(2, sliderVal)) {
          cfg.rumbleStrength = std::clamp(int(std::lround(sliderVal)), 0, 100);
          settingsNav.view = SettingsView::Main;
          settingsNav.column = SettingsColumn::Left;
          settingsNav.leftRow = rumbleSetting;
          missingSlot = clutchUnavailableNotice = false;
          if (cfg.rumbleStrength > 0)
            rumbleZeroNotice = false;
        }

        const bool switchCol =
            ((pressed & (XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_RIGHT_SHOULDER)) ||
             (diagnostic & ((1u << 10) | (1u << 11))));
        const bool pressX = (pressed & XINPUT_GAMEPAD_X) || diagnosticAssign;
        const int rangeFirst = settingsNav.view == SettingsView::Main ? controllerSetting
            : settingsNav.view == SettingsView::Bindings ? firstBindingSetting
                                                         : firstDrivingShortcutSetting;
        const int rangeEnd = settingsNav.view == SettingsView::Main ? firstBindingSetting
            : settingsNav.view == SettingsView::Bindings ? firstDrivingShortcutSetting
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
          else
            assign(drivingRightActions);
        };

        unsigned pendingAct = None;
        if (nativeAction != None) {
          if (settingsNav.view != SettingsView::Bindings && inRange(ToggleRow)) {
            const int row = int(nativeAction - ToggleRow);
            settingsNav.column = SettingsColumn::Left;
            settingsNav.leftRow = row - rangeFirst;
            if (settingsNav.view == SettingsView::Main && row == manualUpdateSetting)
              pendingAct = CheckUpdates;
            else
              adjustSetting(row, 1);
            blockMenuInput();
          } else if (inRange(Decrease) || inRange(Increase)) {
            const bool dec = inRange(Decrease);
            const int row = int(nativeAction - (dec ? Decrease : Increase));
            settingsNav.column = SettingsColumn::Left;
            settingsNav.leftRow = row - rangeFirst;
            adjustSetting(row, dec ? -1 : 1);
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
          clutchUnavailableNotice = rumbleZeroNotice = false;
          blockMenuInput();
        } else if (back) {
          if (settingsNav.view != SettingsView::Main)
            pendingAct = BackToMain;
          else
            pendingAct = Cancel;
        } else if (nav[0] != (nav[1] || diagnosticNext)) {
          settingsNav.moveVertical(nav[0] ? -1 : 1);
          clutchUnavailableNotice = rumbleZeroNotice = false;
        } else if (nav[2] != nav[3]) {
          const int step = nav[2] ? -1 : 1;
          const bool canAdjust = settingsNav.column == SettingsColumn::Left &&
              (settingsNav.view != SettingsView::Main ||
               settingsNav.leftRow != manualUpdateSetting);
          if (settingsNav.moveHorizontal(step, canAdjust)) {
            const int row = settingsNav.view == SettingsView::Main
                ? settingsNav.leftRow
                : settingsNav.view == SettingsView::Bindings
                ? firstBindingSetting + settingsNav.leftRow
                : firstDrivingShortcutSetting + settingsNav.leftRow;
            adjustSetting(row, step);
          }
          clutchUnavailableNotice = rumbleZeroNotice = false;
        } else if (pressX) {
          if (settingsNav.view == SettingsView::Main &&
              settingsNav.column == SettingsColumn::Left) {
            if (settingsNav.leftRow == profileSetting)
              pendingAct = OpenProfileRename;
            else if (settingsNav.leftRow == rumbleSetting)
              pendingAct = TestVibration;
          } else if (isBindingSetting()) {
            bindingCapture.begin();
          }
        } else if (confirm) {
          if (settingsNav.column == SettingsColumn::Right) {
            if (settingsNav.view == SettingsView::Main)
              pendingAct = mainRightActions[settingsNav.rightRow];
            else if (settingsNav.view == SettingsView::Bindings)
              pendingAct = bindingsRightActions[settingsNav.rightRow];
            else
              pendingAct = drivingRightActions[settingsNav.rightRow];
          } else if (settingsNav.view == SettingsView::Main) {
            if (settingsNav.leftRow == manualUpdateSetting)
              pendingAct = CheckUpdates;
            else if (settingsNav.leftRow != deadzoneSetting &&
                     settingsNav.leftRow != cursorSpeedSetting &&
                     settingsNav.leftRow != rumbleSetting) {
              adjustSetting(settingsNav.leftRow, 1);
              blockMenuInput();
            }
          } else if (settingsNav.view == SettingsView::DrivingShortcuts) {
            adjustSetting(firstDrivingShortcutSetting + settingsNav.leftRow, 1);
            blockMenuInput();
          } else if (isBindingSetting()) {
            bindingCapture.begin();
          }
        }

        switch (pendingAct) {
        case OpenBindings:
          settingsNav.openBindings();
          clutchUnavailableNotice = rumbleZeroNotice = false;
          blockMenuInput();
          break;
        case OpenDrivingShortcuts:
          settingsNav.openDrivingShortcuts();
          clutchUnavailableNotice = rumbleZeroNotice = false;
          blockMenuInput();
          break;
        case BackToMain:
          settingsNav.backToMain();
          clutchUnavailableNotice = rumbleZeroNotice = false;
          blockMenuInput();
          break;
        case ResetBindings: {
          const PlayerInputSettings defaults{};
          cfg.bindings = defaults.bindings;
          blockMenuInput();
          break;
        }
        case ResetDrivingShortcuts:
          cfg.drivingShortcuts = defaultDrivingShortcutSlots;
          blockMenuInput();
          break;
        case OpenProfileRename:
          profileNameDraft = profiles.current().name;
          profileKeys = {};
          profileKeys.row = 1;
          profileNaming = true;
          blockMenuInput();
          break;
        case OpenControllerCheck:
          rumblePreviewUntil = 0;
          beginControllerCheck();
          break;
        case CheckUpdates:
          if (updateView == UpdateView::Offer) {
            updateAutomatic = false;
            updateAccept = true;
          } else if (!updateBusy() && !startUpdate(false, false)) {
            updateAutomatic = false;
            updateView = UpdateView::Failed;
          }
          blockMenuInput();
          break;
        case OpenShortcuts:
          shortcutEditDraft = cfg.shortcuts;
          shortcutEditMenu = shortcutScreen == ShortcutScreen::None ? 0 : int(shortcutScreen);
          shortcutEditRow = 0;
          shortcutEditor = true;
          blockMenuInput();
          break;
        case TestVibration: {
          const auto slot = cfg.slot >= 0 ? controllerForPreference(cfg.slot, activeSlot) : activeSlot;
          XINPUT_STATE candidate{};
          missingSlot = readController(slot, candidate) != ERROR_SUCCESS;
          vibrationPreviewResult = ERROR_CANCELLED;
          rumbleZeroNotice = !missingSlot && cfg.rumbleStrength == 0;
          if (!missingSlot && cfg.rumbleStrength) {
            rumblePreviewSlot = slot;
            rumblePreviewUntil = time + .42;
          }
          blockMenuInput();
          break;
        }
        case OpenAutoClutch:
          if (!clutchAvailable) {
            clutchUnavailableNotice = true;
            blockMenuInput();
          } else {
            XINPUT_STATE candidate{};
            missingSlot = cfg.slot >= 0 &&
                          readController(controllerForPreference(cfg.slot, activeSlot),
                                         candidate) != ERROR_SUCCESS;
            if (!missingSlot) {
              settingsSaveFailed = !saveConfig();
              if (!settingsSaveFailed) {
                favoriteSource = shortcutScreen;
                favoriteOwner = modal;
                favoriteErrorUntil = 0;
                favoriteRoute.begin(Favorite::Clutch, clutchPage, now);
                if (inputSlot != cfg.slot)
                  activeSlot = -1;
                inputSlot = cfg.slot;
                nativeOptions::leave();
                blockMenuInput();
              }
            }
          }
          break;
        case Save: {
          XINPUT_STATE candidate{};
          missingSlot = cfg.slot >= 0 &&
                        readController(controllerForPreference(cfg.slot, activeSlot),
                                       candidate) != ERROR_SUCCESS;
          if (!missingSlot) {
            settingsSaveFailed = !saveConfig();
            if (!settingsSaveFailed) {
              if (inputSlot != cfg.slot)
                activeSlot = -1;
              inputSlot = cfg.slot;
              nativeOptions::leave();
              blockMenuInput();
            }
          }
          break;
        }
        case Cancel:
          nativeOptions::leave();
          blockMenuInput();
          break;
        default:
          break;
        }
      } else if (profile && favoriteRoute.favorite != Favorite::None) {
        if (back) {
          releaseMouse();
          favoriteRoute.cancel();
        } else {
          const auto favorite = favoriteRoute.favorite;
          const auto page = favoritePage(*profile, favorite, favoriteSource, favoriteOwner, shortcutScreen, modal);
          const int item = favoriteItem(*profile, nextFavoritePage(favorite, page),
                                        favoriteSource, modal);
          bool failed = false;
          const auto action = favoriteRoute.update(page, item >= 0 && !mouseDown, now, failed);
          if (action != FavoritePage::Other) {
            if (cfg.diagnostics)
              log("Favorite transition: %u -> %u", unsigned(page), unsigned(action));
            activate(items[item], width, height);
          } else if (failed) {
            releaseMouse();
            failedFavorite = favorite;
            favoriteErrorUntil = time + 2.;
            if (cfg.diagnostics)
              log("Favorite stopped at page %u", unsigned(page));
          } else if (favoriteRoute.favorite == Favorite::None) {
            if (favorite == Favorite::Clutch) {
              const int clutch = nativeClutchItem(*profile, modal);
              if (clutch >= 0)
                selected = clutch;
              else {
                failedFavorite = favorite;
                favoriteErrorUntil = time + 2.;
              }
            }
            if (cfg.diagnostics)
              log("Favorite reached page %u", unsigned(page));
          }
        }
        blockMenuInput();
      } else if (cancelShortcut) {
        blockMenuInput();
      } else if (menuShortcutsOpen) {
        const auto shortcutDirections = dpad & ~(modifier | binding(Back));
        auto directionalPress = pressed & shortcutDirections;
        auto directionalHeld = buttons & shortcutDirections;
        if (diagnosticMenuShortcuts) {
          directionalPress |= diagnostic & dpad;
          directionalHeld |= diagnostic & dpad;
        }
        if (!(directionalHeld | directionalPress)) {
          const bool stickDirections[]{ly > .55f, ly < -.55f, lx < -.55f, lx > .55f};
          for (int i = 0; stickArmed && i < 4; ++i)
            if (stickDirections[i]) {
              directionalPress |= physical[PadUp + i];
              directionalHeld |= physical[PadUp + i];
            }
        }
        const int direction = menuShortcutDirection(directionalHeld, directionalPress);
        if (direction >= 0) {
          const auto &target = menuShortcuts[direction];
          pendingFavorite = Favorite::None;
          if (target.item >= 0) {
            if (target.favorite == Favorite::None) {
              selected = target.item;
              scrollTarget = -1;
              restoreAfterScroll = false;
            } else {
              pendingFavorite = target.favorite;
              favoriteSource = shortcutScreen;
              favoriteOwner = modal;
              favoriteErrorUntil = 0;
              diagnosticMenuShortcuts = false;
            }
            if (shortcutGesture.waiting) {
              shortcutGesture.waiting = false;
              menuShortcutsOpen = diagnosticMenuShortcuts;
            }
          }
        }
        // A direction or Confirm held at the end of the chord must not
        // navigate or activate a second target when the modifier is released.
        gate.blocked |= buttons & (dpad | binding(Confirm)) & ~modifier;
        stickArmed = false;
        for (auto &directionRepeat : repeat)
          directionRepeat = {};
      } else if (profile && pendingFavorite != Favorite::None) {
        if (back || confirm) {
          if (confirm && !back && !mouseDown) {
            const auto page = favoritePage(*profile, pendingFavorite, favoriteSource, favoriteOwner,
                                           shortcutScreen, modal);
            if (favoriteItem(*profile, nextFavoritePage(pendingFavorite, page), favoriteSource, modal) >= 0)
              favoriteRoute.begin(pendingFavorite, page, now);
            else {
              failedFavorite = pendingFavorite;
              favoriteErrorUntil = time + 2.;
            }
          }
          pendingFavorite = Favorite::None;
          blockMenuInput();
        } else if (std::any_of(std::begin(nav), std::end(nav), [](bool move) { return move; }) ||
                   (pressed & (binding(PreviousTab) | binding(NextTab)))) {
          pendingFavorite = Favorite::None;
          blockMenuInput();
        }
      } else {
        const bool cursorChanged = (pressed & binding(CursorMode)) != 0;
        if (cursorChanged) {
          cursorMode = !cursorMode;
          scrollTarget = -1;
          restoreAfterScroll = false;
          releaseMouse();
        }
        const bool viewerMotion = viewerReady && garageViewInput.armed &&
                                  !cursorChanged && !back && !menuPressed &&
                                  !adjustingSlider && !confirm && !nav[0] &&
                                  !nav[1] && !nav[2] && !nav[3];
        if (viewerMotion)
          moveGarageViewer(time < diagnosticOrbitUntil ? .65f : quickX, quickY,
                           (diagnostic & (1u << 12)) ? 1
                           : (diagnostic & (1u << 13)) ? -1
                           : triggerDirection(pad.bLeftTrigger, pad.bRightTrigger),
                           width, height, dt, time);
        else if (viewerDrag)
          releaseMouse();
        auto finishConfirmed = [&](bool onFinish) {
          finishHint = onFinish;
          if (!onFinish || reset || back || menuPressed || cursorChanged ||
              mouseDown || diagnosticNext) {
            cancelFinishHold();
            return false;
          }
          // Test the held path through the same timer as the XInput button.
          const bool testPress = (diagnostic & (1u << 15)) != 0;
          if (testPress)
            diagnosticFinishUntil = time + HoldConfirm::duration + .20;
          const bool completed = finishHold.update(
              confirm || testPress,
              (held & binding(Confirm)) || time < diagnosticFinishUntil,
              true, time);
          if (completed)
            diagnosticFinishUntil = 0;
          return completed;
        };
        if (cursorMode) {
          float rx = analog(state.Gamepad.sThumbRX, cfg.deadzone),
                ry = analog(state.Gamepad.sThumbRY, cfg.deadzone);
          const auto p = moveMenuCursor(rx, ry, width, height, dt);
          bool onFinish = false;
          if (raceFinishItem >= 0) {
            const auto &r = items[raceFinishItem].rect;
            const auto a = pixel(r.l, r.t), b = pixel(r.r, r.b);
            onFinish = p.x >= a.x && p.x < b.x && p.y >= a.y && p.y < b.y;
          }
          if (finishConfirmed(onFinish))
            activate(items[raceFinishItem], width, height);
          else if (confirm && !onFinish && !mouseDown)
            clickAt(float(p.x), float(p.y), false, !raceMenu);
          if (cursorDragging && !(buttons & binding(Confirm)))
            releaseMouse();
          if ((pressed & binding(Secondary)) && !onFinish)
            clickAt(float(p.x), float(p.y), true);
          if (nav[0])
            wheel(WHEEL_DELTA);
          if (nav[1])
            wheel(-WHEEL_DELTA);
        } else {
          const bool scrolling = scrollTarget >= 0;
          if (scrolling)
            updateListScroll(width, height, time);
          if (adjustingSlider) {
            if (colourDragging && time >= colourDragTime &&
                GetForegroundWindow() == window && !confirm && !back) {
              if (colourMoved) {
                releaseMouse();
              } else {
                SetCursorPos(colourDestination.x, colourDestination.y);
                colourMoved = true;
                colourDragTime = time + .025;
              }
            }
            for (int i = 2; i < 4; ++i)
              if (nav[i] && !mouseDown && selected >= 0) {
                if (profile && isGarageColourSlider(*profile, items[selected])) {
                  adjustGarageColour(*profile, items[selected], i == 2 ? -1 : 1,
                                     width, height);
                  continue;
                }
                int arrow = sliderArrow(items, selected, i == 2 ? -1 : 1);
                if (arrow >= 0) {
                  auto r = items[arrow].rect;
                  clickAt((r.x() + 1) * width * .5f,
                          (r.y() + 1) * height * .5f);
                }
              }
            if (confirm || back || nav[0] || nav[1]) {
              adjustingSlider = editingGarageColour = false;
              confirm = back = false;
            }
          } else if (!scrolling) {
            const int oldSelection = selected;
            for (int i = 0; i < 4; ++i)
              if (nav[i] && !moveList(Direction(i)))
                selected = neighbour(items, selected, (Direction)i);
            const int slot = listSlot(selected);
            if (slot >= 0 && (selected != oldSelection || confirm))
              rememberList(slot);
            const bool onFinish = raceFinishItem >= 0 && selected == raceFinishItem;
            if (finishConfirmed(onFinish))
              activate(items[raceFinishItem], width, height);
            else if (confirm && !onFinish && selected >= 0 && !mouseDown &&
                     scrollTarget < 0) {
              editingGarageColour = profile && isGarageColourSlider(*profile, items[selected]);
              if (items[selected].nativeType == 40 || editingGarageColour)
                adjustingSlider = true;
              else
                activate(items[selected], width, height);
            }
          }
          if (diagnosticNext && !items.empty() && scrollTarget < 0)
            selected = (selected + 1) % int(items.size());
        }
        if (back && escapeFromBack(menu, raceMenu || (sim.flags & 16), onTrack))
          simKey("esc");
        for (int d : {-1, 1})
          if ((pressed & binding(d < 0 ? PreviousTab : NextTab)) ||
              (diagnostic & (1u << (d < 0 ? 10 : 11)))) {
            int tab = nextTab(items, d);
            if (tab >= 0) {
              selected = tab;
              activate(items[tab], width, height);
            } else if (inList && !cursorMode && !back) {
              if (scrollTarget >= 0 || mouseDown)
                continue;
              const int slot = std::max(0, listSlot(selected));
              const int target = pageOffset(list.first, list.visible, list.total, d);
              if (target != list.first)
                beginListScroll(target, slot, list.kind);
              else {
                const int edge = d < 0 ? 0 : int(list.entries.size()) - 1;
                selected = list.entries[edge].item;
                rememberList(edge);
              }
            } else
              localKey(d < 0 ? VK_PRIOR : VK_NEXT);
          }
      }
    }
  } else
    releaseMouse();
  if (colourDragging && (settings || keyboard || cursorMode || !adjustingSlider))
    releaseMouse();
  if (profile && profile->buttonTable && mainMenuInitial >= 0 && selected >= 0 && selected < int(items.size())) {
    const auto *native = reinterpret_cast<const NativeItem *>(imageBase + profile->buttonTable);
    const auto &entry = native[items[selected].id];
    if (entry.owner == modal && entry.type == 9 &&
        hasCallback(entry, profile->mainMenuCallback))
      mainMenuSelection = entry.value;
  }
  if (profile && profile->buttonTable && garageRoot && selected >= 0 && selected < int(items.size())) {
    const auto *native = reinterpret_cast<const NativeItem *>(imageBase + profile->buttonTable);
    const auto &n = native[items[selected].id];
    garageReturnCallback = n.callback;
    garageReturnValue = n.value;
    garageReturnType = n.type;
    if (garageSkinName && garageSkinPrefix && (layoutChanged || !wasGarageRoot ||
                                              confirm || lastGarageSkin.empty())) {
      const auto prefix = nativeLabel(garageSkinPrefix), name = nativeLabel(garageSkinName);
      lastGarageSkin = prefix.empty() || name.empty() ? "" : prefix + "_" + name;
    }
  } else if (!menu) {
    garageReturnCallback = 0;
    lastGarageSkin.clear();
  }
  if (!finishHint)
    cancelFinishHold();
  const bool capturePadButtons = foreground && connected && !drivingAssignmentArmed &&
      (menu || playingReplay || recoveryCapture || rfsCursor);
  const bool capturePadAxes = foreground && connected &&
      (raceMenu || recoveryCapture || rfsCursor || (settings && (sim.flags & 1)));
  const bool samePad = connected && foreground && !lostAssignmentFocus &&
                       activeSlot == oldSlot && wasForeground && wasConnected;
  unsigned heldButtons = (buttons & dpad) ? drivingPovMask : 0;
  for (unsigned i = 0; i < std::size(meterButtonOrder); ++i)
    if (buttons & physical[meterButtonOrder[i]])
      heldButtons |= 1u << i;
  const unsigned heldAxes = ((lx || ly) ? leftStickMask : 0u) |
      ((rfsX || rfsY) ? rightStickMask : 0u) | (checkTriggersHeld ? triggerAxisMask : 0u);
  static InputDrain buttonsDrain, axesDrain, quickHubDrain;
  const unsigned draining = buttonsDrain.update(samePad && !drivingAssignmentArmed,
      capturePadButtons, heldButtons) | axesDrain.update(samePad, capturePadAxes, heldAxes);
  const unsigned quickHubDraining = quickHubDrain.update(
      samePad && !drivingAssignmentArmed, quickHubCapture != 0,
      heldButtons & (quickHubCapture | quickHubDrain.held));
  captureButtons.store(capturePadButtons);
  captureRaceAxes.store(capturePadAxes);
  captureQuickInput.store(connected && foreground
      ? nativeMenuFilter | (singlePad ? draining | quickFilter | quickHubCapture | quickHubDraining | viewerMask |
          (shortcutInput.stickHeld ? leftStickMask : 0u) : 0u)
      : 0u);
  const bool settingsVisible = foreground && menu && settings;
  static DrivingRumble rumble;
  static bool hadTelemetry = false;
  static bool hadWheelTelemetry = false;
  static ControllerId lastRumbleController = -1;
  const bool localDriving = foreground && onTrack && !menu && !settings && !keyboard && !nativeText && !playingReplay &&
      !recoveryConsumesConfirm && !menuPressed && !lostAssignmentFocus &&
      !(sim.flags & (2 | 4 | 8 | 16 | 256 | 32768)) &&
      sim.localPlayer && sim.localPlayer == sim.viewedPlayer;
  const bool canRumbleWhileDriving = localDriving && cfg.rumbleStrength;
  const bool steeringAllowed = localDriving && singlePad && !(draining & leftStickMask);
  const bool assistDriving = steeringAllowed && cfg.steeringHelp != SteeringHelp::Off;
  static bool steeringArmed = false;
  if (!steeringAllowed || contextChanged)
    steeringArmed = false;
  if (steeringAllowed && std::abs(int(pad.sThumbLX)) <= 1024)
    steeringArmed = true;
  ControllerId rumbleController = -1;
  if (canRumbleWhileDriving) {
    if (connected)
      rumbleController = inputSlot < 0 && padCount > 1
          ? automaticRumbleController(activeSlot, lastRumbleController, cfg.deadzone)
          : activeSlot;
    else if (inputSlot < 0 && padCount == 0)
      rumbleController = soleUnmappedController();
    lastRumbleController = rumbleController;
  }
  const bool rumbleDriving = rumbleController >= 0;
  const auto inSimTelemetry = pollInSimCarTelemetry(rumbleDriving || assistDriving);
  auto outSimTelemetry = rumbleDriving || assistDriving ? drivingTelemetry() : DrivingTelemetry{};
  const auto tick = GetTickCount64();
  static unsigned telemetryOwner = 0;
  static ULONGLONG ownDrivingStarted = 0;
  const unsigned currentOwner = localDriving ? sim.localPlayer : 0;
  if (currentOwner != telemetryOwner) {
    telemetryOwner = currentOwner;
    ownDrivingStarted = tick;
  }
  // OutSim follows the camera in single player. Wait for a new sample when
  // returning to our own car so we never steer using another driver's data.
  if (outSimTelemetry.received <= ownDrivingStarted)
    outSimTelemetry = {};
  const auto telemetry = selectDrivingTelemetry(outSimTelemetry, inSimTelemetry, tick);
  const bool fresh = telemetry.fresh(tick);
  static SteeringHelpState steeringHelp;
  static unsigned steeringPlayer = 0;
  if (steeringPlayer != sim.localPlayer || session == RaceSession::Outside ||
      shortcutScreen == ShortcutScreen::Options || oldSlot != activeSlot || !connected ||
      cfg.steeringHelp == SteeringHelp::Off) {
    steeringHelp = {};
    steeringPlayer = sim.localPlayer;
  }
  const auto input = assistDriving ? drivingInputSample(tick - std::min<ULONGLONG>(tick, 80))
                                   : DrivingInputSample{};
  const bool validSteeringSample = input.steeringAvailable && !input.axesFiltered;
  const double axis = validSteeringSample ? input.rawSteering : 0.;
  const double sentAxis = validSteeringSample ? input.steering : 0.;
  const auto curve = steeringArmed ? cfg.steeringCurve : SteeringCurve::Linear;
  if (!assistDriving)
    steeringHelp.suspend();
  const auto response = assistDriving
      ? steeringHelp.update(cfg.steeringHelp, curve, telemetry.sample, fresh, axis, dt, sentAxis)
      : SteeringResponse{curve};
  const auto steering = steeringAllowed && GetForegroundWindow() == window
      ? steeringRequest(response, !native, nativeVidPid) : 0;
  const auto previousSteering = steeringAssist.exchange(steering);
  if (cfg.diagnostics && (previousSteering & 3) != (steering & 3))
    log("Driving steering curve: %u", unsigned(steering & 3));
  if (cfg.diagnostics) {
    static SteeringHelp reportedMode = SteeringHelp::Off;
    static bool reportedFresh = false;
    static int reportedPolarity = 0;
    const auto mode = assistDriving ? cfg.steeringHelp : SteeringHelp::Off;
    if (mode != reportedMode || (assistDriving &&
        (reportedFresh != fresh || reportedPolarity != steeringHelp.polarity))) {
      log("Steering assist: mode=%u range=%.1f%% rack=%.2f+%.2f source=%s polarity=%d", unsigned(mode),
          response.limit / 10., steeringHelp.rackA, steeringHelp.rackB,
          assistDriving && fresh ? (telemetry.sample.hasWheels ? "OutSim" : "InSim") : "none",
          steeringHelp.polarity);
      reportedMode = mode;
    }
    reportedFresh = fresh;
    reportedPolarity = steeringHelp.polarity;
  }
  if (rumbleDriving) {
    const bool wheelTelemetry = telemetry.sample.hasWheels;
    if (cfg.diagnostics && fresh && (!hadTelemetry || wheelTelemetry != hadWheelTelemetry))
      log("Rumble telemetry: %s local=%u viewed=%u engine=%.1f gear=%u",
          wheelTelemetry ? "OutSim" : "InSim", sim.localPlayer, sim.viewedPlayer,
          telemetry.sample.engineSpeed, telemetry.sample.gear);
    hadTelemetry = fresh;
    hadWheelTelemetry = wheelTelemetry;
    driveMotors(rumbleController, rumble.update(telemetry.sample, telemetry.received, tick,
                                         cfg.rumbleStrength), window, cfg.diagnostics);
  } else {
    rumble = {};
    hadTelemetry = false;
    const bool preview = foreground && !lostAssignmentFocus && settings &&
        cfg.rumbleStrength && rumblePreviewSlot >= 0 && time < rumblePreviewUntil;
    XINPUT_STATE candidate{};
    if (controllerCheckOpen && controllerCheck.motor == MotorPhase::Pulsing &&
        foreground && !lostAssignmentFocus && connected && activeSlot == checkedController) {
      constexpr int strength = 60;
      const auto motors = controllerCheck.step == CheckStep::LowMotor
          ? motorLevels(1, 0, strength) : motorLevels(0, 1, strength);
      const auto result = driveMotors(checkedController, motors, window, cfg.diagnostics);
      controllerCheck.motorReply(result == ERROR_SUCCESS ? MotorReply::Accepted
          : result == ERROR_BUSY ? MotorReply::Busy : MotorReply::Rejected);
    } else if (preview && readController(rumblePreviewSlot, candidate) == ERROR_SUCCESS) {
      const bool secondPulse = rumblePreviewUntil - time <= .21;
      const auto result = driveMotors(rumblePreviewSlot,
          secondPulse ? motorLevels(0, 1, cfg.rumbleStrength)
                      : motorLevels(1, 0, cfg.rumbleStrength),
          window, cfg.diagnostics);
      if (result != ERROR_BUSY)
        vibrationPreviewResult = result;
    } else {
      rumblePreviewUntil = 0;
      stopMotors();
    }
  }
  const bool meterFits = width >= meterColumn * 2 + 4 * meterMargin &&
                         height >= meterHeight * 2;
  const bool showMeter = cfg.inputMonitor && foreground && !keyboard && meterFits &&
      ((!settings && (raceMenu || (onTrack && !menu))) ||
       (settingsVisible && width > settingsWidth + 2 * (meterColumn + 2 * meterMargin)));
  const float settingsW = std::min(width - 30, settingsWidth);
  const float settingsX = (width - settingsW) * .5f;
  const float settingsY = std::max(meterMargin, (height - settingsHeight) * .5f);
  const bool collectInput = showMeter && connected && singlePad;
  static ULONGLONG meterSince = 0;
  static bool wasCollectingInput = false;
  if (collectInput && !wasCollectingInput)
    meterSince = tick;
  wasCollectingInput = collectInput;
  monitorInput.store(collectInput || assistDriving);
  if (foreground && menu) {
    if (updateModal)
      drawUpdate(width, height, updateOfferPrompt);
    else if (settings && controllerCheckOpen)
      drawControllerCheck(settingsX, settingsY, settingsW, controllerCheck, pad, connected, activeSlot);
    else if (settings && shortcutEditor)
      drawShortcutEditor(settingsX, settingsY, settingsW);
    else if (settings && profileNaming)
      drawKeyboard(width, height);
    else if (settings) {
      if (settingsFocusValid)
        ImGui::GetForegroundDrawList()->AddRect(
            pixel(settingsFocusRect.l, settingsFocusRect.t),
            pixel(settingsFocusRect.r, settingsFocusRect.b),
            IM_COL32(65, 255, 196, 255), 3, 0, 3);
      if (cfg.controllerIcons) {
        if (settingsNav.view == SettingsView::Main)
          drawCornerHints(width, height, false, {
              {PadA, text("Seç / değiştir", "Select / adjust")},
              {PadB, text("Vazgeç", "Cancel")},
              {PadLB, text("Sütun", "Column"), PadRB}});
        else if (settingsNav.view == SettingsView::Bindings)
          drawCornerHints(width, height, false, {
              {PadA, settingsNav.column == SettingsColumn::Left ? text("Tuş ata", "Assign")
                                                                : text("Seç", "Select")},
              {PadB, text("Ayarlara dön", "Back to settings")},
              {PadLB, text("Sütun", "Column"), PadRB}});
        else
          drawCornerHints(width, height, false, {
              {PadA, settingsNav.column == SettingsColumn::Left ? text("Değiştir", "Cycle")
                                                                : text("Seç", "Select")},
              {PadB, text("Ayarlara dön", "Back to settings")},
              {PadLB, text("Sütun", "Column"), PadRB}});
      }
    }
    else if (keyboard)
      drawKeyboard(width, height);
    else if (rfsCursor) {
      if (cfg.controllerIcons) {
        drawCornerHints(width, height, false, {
            {PadRightStick, text("RFS imleci", "RFS cursor")},
            {cfg.bindings[Confirm], text("Tıkla / sürükle", "Click / drag")}});
        drawCornerHints(width, height, true, {
            {PadDirections, text("Kaydır", "Scroll")},
            {cfg.bindings[Back], text("İmleci kapat", "Close cursor")}});
      }
    }
    else {
      if (!assigningDrivingButton && !cursorMode && selected >= 0 &&
          pendingFavorite == Favorite::None && favoriteRoute.favorite == Favorite::None) {
        auto r = items[selected].rect;
        ImGui::GetForegroundDrawList()->AddRect(
            pixel(r.l, r.t), pixel(r.r, r.b), IM_COL32(65, 255, 196, 255), 3, 0,
            3);
      }
      if (menuShortcutsOpen && !assigningDrivingButton)
        drawMenuShortcuts(width, height, menuShortcuts, selected, pendingFavorite, shortcutGesture.waiting);
      else if (pendingFavorite != Favorite::None) {
        const auto &label = pendingFavorite == Favorite::Axes ? axesLabel : skinListLabel;
        drawCornerHints(width, height, false, {{cfg.bindings[Confirm], label.get(cfg.language)}});
        drawCornerHints(width, height, true, {{cfg.bindings[Back], text("İptal", "Cancel")}});
      } else if (favoriteRoute.favorite != Favorite::None) {
        const auto &label = favoriteRoute.favorite == Favorite::Axes ? axesLabel
            : favoriteRoute.favorite == Favorite::Clutch ? clutchLabel : skinListLabel;
        drawCornerHints(width, height, false, {{-1, label.get(cfg.language)}});
      } else if (time < favoriteErrorUntil) {
        const char *message = failedFavorite == Favorite::Clutch
            ? text("Otomatik debriyaj ayarı kullanılamıyor", "Auto clutch setting unavailable")
            : text("Favori açılamadı", "Couldn't open favorite");
        drawCornerHints(width, height, false, {{-1, message}});
      } else if (assigningDrivingButton) {
        drawCornerHints(width, height, false, {
            {PadDirections, text("Atamak için bir tuşa ya da yöne bas", "Press a button or direction to assign")}});
        drawCornerHints(width, height, true, {{-1, text("Esc · İptal", "Esc · Cancel")}});
      } else if (!connected && !cfg.diagnostics) {
        drawCornerHints(width, height, false,
                        {{-1, text("Kontrolcü bekleniyor", "Waiting for controller")}});
      } else if (cfg.controllerIcons && garageViewer && !cursorMode) {
        drawCornerHints(width, height, false, {
            {cfg.bindings[Back], text("Garaja dön", "Back to garage")},
            {cfg.bindings[CursorMode], text("İmleç", "Cursor")}});
        if (singlePad)
          drawCornerHints(width, height, true, {
              {PadRightStick, text("Döndür", "Rotate")},
              {PadLT, text("Yakınlaştır", "Zoom"), PadRT}});
      } else if (cfg.controllerIcons && adjustingSlider) {
        drawCornerHints(width, height, false, {{PadLeft, text("Değiştir", "Adjust"), PadRight}});
        drawCornerHints(width, height, true, {
            {cfg.bindings[Confirm], text("Bitir", "Finish")},
            {cfg.bindings[Back], text("Geri", "Back")}});
      } else if (cfg.controllerIcons) {
        drawCornerHints(width, height, false, {
            {cfg.bindings[Confirm], cursorMode ? text("Tıkla", "Click") : text("Seç", "Select")},
            {cfg.bindings[Back], text("Geri", "Back")},
            {cfg.bindings[CursorMode], cursorMode ? text("Seçim", "Selection") : text("İmleç", "Cursor")}});
        const int modifierButton = cfg.bindings[SettingsModifier];
        const HudHint settingsHint{PadLT, text("Ayarlar için tut", "Hold for settings"), PadRT};
        if (hasMenuShortcuts && !cursorMode)
          drawCornerHints(width, height, true, {
              {modifierButton, cfg.shortcutSequential ? text("Bas, sonra yön seç", "Tap, then choose")
                                                       : text("Kısayollar", "Shortcuts"),
               modifierButton >= PadUp ? PadLeftStick : PadDirections},
              {cfg.bindings[Keyboard], text("Klavye", "Keyboard")}, settingsHint});
        else if (inList && !cursorMode)
          drawCornerHints(width, height, true, {
              {cfg.bindings[PreviousTab], text("Sayfa", "Page"), cfg.bindings[NextTab]},
              {cfg.bindings[Keyboard], text("Klavye", "Keyboard")}, settingsHint});
        else if (pedalCalibration)
          drawCornerHints(width, height, true, {{cfg.bindings[Keyboard], text("Klavye", "Keyboard")}});
        else if (rfsAvailable && optionsInitial >= 0)
          drawCornerHints(width, height, true, {
              {PadLB, text("RFS imleci", "RFS cursor"), PadRB}, settingsHint});
        else
          drawCornerHints(width, height, true, {
              {cfg.bindings[Keyboard], text("Klavye", "Keyboard")}, settingsHint});
      }
      if (finishHint && (connected || cfg.diagnostics))
        drawFinishHold(items[raceFinishItem], width, finishHold.progress(time));

    }
  }
  if (foreground && playingReplay && replay.active && (connected || cfg.diagnostics))
    drawReplay(width, height, replay);
  if (showMeter) {
    const float y = std::max(meterMargin, height - meterHeight - (menu ? 110.f : 38.f));
    drawInputMeter(width, y, state.Gamepad, connected, activeSlot, singlePad,
                   collectInput ? drivingInputSample(meterSince) : DrivingInputSample{});
  }
  if (foreground && onTrack && recovery.phase != RecoveryPhase::Idle)
    drawRecovery(width, height, recovery.phase, session, recoveryConnected, canTogglePause);
  if (quickOpen)
    drawQuickMenu(width, height, quickAction, quickHub);
  else if (foreground && !menu && !playingReplay && drivingToastVisible(time))
    drawDrivingToast(width, height);
  if (foreground && !sim.known) {
    char hint[64];
    std::snprintf(hint, sizeof(hint), text("LfsPad InSim bağlantısı bekliyor (%u)", "LfsPad waiting for InSim (%u)"),
                  static_cast<unsigned>(inSimPort()));
    label(20, 20, hint, IM_COL32(255, 210, 90, 255));
  }
  if (foreground && menu && !profile && !updateModal && !keyboard) {
    hudLabel(20, sim.known ? 20.f : 44.f,
             text("LfsPad: Bu LFS sürümü tam desteklenmiyor (sürüş ve imleç etkin)",
                  "LfsPad: Unsupported LFS version (driving and cursor active)"),
             meterWarning);
  }
  if (cfg.diagnostics && ticks++ % 300 == 0)
    log("Frame: flags=%u mode=%u menu=%d raceMenu=%d text=%d items=%zu "
        "selection=%d rumble=%d local=%u viewed=%u",
        sim.flags, sim.mode, menu, raceMenu, nativeText, items.size(), selected,
        rumbleDriving, sim.localPlayer, sim.viewedPlayer);
  wasMenu = menu;
  wasRaceMenu = raceMenu;
  wasRecoveryCapture = recoveryCapture;
  wasReplay = playingReplay;
  previousList = list.kind;
  wasForeground = foreground;
  wasConnected = connected;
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
