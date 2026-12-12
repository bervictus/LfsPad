#include "runtime.hpp"
#include "controller_axes.hpp"
#include "rumble.hpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstring>
#include <map>
#include <mutex>
#include <utility>
#include <vector>

namespace pad {
struct NativeController {
  SDL_Gamepad *gamepad;
  SDL_Joystick *joystick;
  std::uint32_t vidpid;
  SDL_GamepadType type;
  SDL_Haptic *haptic = nullptr;
  bool hapticProbed = false;
  bool gyroEnabled = false;
  LedColor lastLed{};
  bool hasLed = false;
  std::uint64_t lastEffectTick = 0;
  float lastLeftForce = -1.f, lastRightForce = -1.f;
  bool lastLeftPulse = false;
  std::uint16_t lastTrigLeft = 0, lastTrigRight = 0;
  std::uint64_t lastTrigTick = 0;
  bool trigActive = false;
};
static std::mutex controllerMutex, nativeDevicesMutex;
static std::map<SDL_JoystickID, NativeController> controllers;
static std::vector<std::uint32_t> nativeDevices;

namespace {
struct WgiGamepadVibration {
  double LeftMotor;
  double RightMotor;
  double LeftTrigger;
  double RightTrigger;
};
static_assert(sizeof(WgiGamepadVibration) == 32);

struct WgiHstringHeader {
  union {
    void *Reserved1;
    char Reserved2[24];
  } Reserved;
};

struct WgiUnknown {
  struct Vtbl {
    HRESULT(STDMETHODCALLTYPE *QueryInterface)(void *self, const GUID *riid, void **ppv);
    ULONG(STDMETHODCALLTYPE *AddRef)(void *self);
    ULONG(STDMETHODCALLTYPE *Release)(void *self);
  } *vtbl;
};

struct WgiGamepad {
  struct Vtbl {
    HRESULT(STDMETHODCALLTYPE *QueryInterface)(void *self, const GUID *riid, void **ppv);
    ULONG(STDMETHODCALLTYPE *AddRef)(void *self);
    ULONG(STDMETHODCALLTYPE *Release)(void *self);
    HRESULT(STDMETHODCALLTYPE *GetIids)(void *self, ULONG *count, GUID **iids);
    HRESULT(STDMETHODCALLTYPE *GetRuntimeClassName)(void *self, void **name);
    HRESULT(STDMETHODCALLTYPE *GetTrustLevel)(void *self, int *level);
    HRESULT(STDMETHODCALLTYPE *get_Vibration)(void *self, WgiGamepadVibration *value);
    HRESULT(STDMETHODCALLTYPE *put_Vibration)(void *self, WgiGamepadVibration value);
  } *vtbl;
};

struct WgiGamepadVectorView {
  struct Vtbl {
    HRESULT(STDMETHODCALLTYPE *QueryInterface)(void *self, const GUID *riid, void **ppv);
    ULONG(STDMETHODCALLTYPE *AddRef)(void *self);
    ULONG(STDMETHODCALLTYPE *Release)(void *self);
    HRESULT(STDMETHODCALLTYPE *GetIids)(void *self, ULONG *count, GUID **iids);
    HRESULT(STDMETHODCALLTYPE *GetRuntimeClassName)(void *self, void **name);
    HRESULT(STDMETHODCALLTYPE *GetTrustLevel)(void *self, int *level);
    HRESULT(STDMETHODCALLTYPE *GetAt)(void *self, UINT32 index, WgiGamepad **result);
    HRESULT(STDMETHODCALLTYPE *get_Size)(void *self, UINT32 *result);
  } *vtbl;
};

struct WgiGamepadStatics {
  struct Vtbl {
    HRESULT(STDMETHODCALLTYPE *QueryInterface)(void *self, const GUID *riid, void **ppv);
    ULONG(STDMETHODCALLTYPE *AddRef)(void *self);
    ULONG(STDMETHODCALLTYPE *Release)(void *self);
    HRESULT(STDMETHODCALLTYPE *GetIids)(void *self, ULONG *count, GUID **iids);
    HRESULT(STDMETHODCALLTYPE *GetRuntimeClassName)(void *self, void **name);
    HRESULT(STDMETHODCALLTYPE *GetTrustLevel)(void *self, int *level);
    HRESULT(STDMETHODCALLTYPE *add_GamepadAdded)(void *self, void *handler, void *token);
    HRESULT(STDMETHODCALLTYPE *remove_GamepadAdded)(void *self, void *token);
    HRESULT(STDMETHODCALLTYPE *add_GamepadRemoved)(void *self, void *handler, void *token);
    HRESULT(STDMETHODCALLTYPE *remove_GamepadRemoved)(void *self, void *token);
    HRESULT(STDMETHODCALLTYPE *get_Gamepads)(void *self, WgiGamepadVectorView **value);
  } *vtbl;
};

struct WgiRawGameController {
  struct Vtbl {
    HRESULT(STDMETHODCALLTYPE *QueryInterface)(void *self, const GUID *riid, void **ppv);
    ULONG(STDMETHODCALLTYPE *AddRef)(void *self);
    ULONG(STDMETHODCALLTYPE *Release)(void *self);
    HRESULT(STDMETHODCALLTYPE *GetIids)(void *self, ULONG *count, GUID **iids);
    HRESULT(STDMETHODCALLTYPE *GetRuntimeClassName)(void *self, void **name);
    HRESULT(STDMETHODCALLTYPE *GetTrustLevel)(void *self, int *level);
    HRESULT(STDMETHODCALLTYPE *get_AxisCount)(void *self, INT32 *value);
    HRESULT(STDMETHODCALLTYPE *get_ButtonCount)(void *self, INT32 *value);
    HRESULT(STDMETHODCALLTYPE *get_ForceFeedbackMotors)(void *self, void **value);
    HRESULT(STDMETHODCALLTYPE *get_HardwareProductId)(void *self, UINT16 *value);
    HRESULT(STDMETHODCALLTYPE *get_HardwareVendorId)(void *self, UINT16 *value);
  } *vtbl;
};

struct WgiRawGameControllerStatics {
  struct Vtbl {
    HRESULT(STDMETHODCALLTYPE *QueryInterface)(void *self, const GUID *riid, void **ppv);
    ULONG(STDMETHODCALLTYPE *AddRef)(void *self);
    ULONG(STDMETHODCALLTYPE *Release)(void *self);
    HRESULT(STDMETHODCALLTYPE *GetIids)(void *self, ULONG *count, GUID **iids);
    HRESULT(STDMETHODCALLTYPE *GetRuntimeClassName)(void *self, void **name);
    HRESULT(STDMETHODCALLTYPE *GetTrustLevel)(void *self, int *level);
    HRESULT(STDMETHODCALLTYPE *add_RawGameControllerAdded)(void *self, void *handler, void *token);
    HRESULT(STDMETHODCALLTYPE *remove_RawGameControllerAdded)(void *self, void *token);
    HRESULT(STDMETHODCALLTYPE *add_RawGameControllerRemoved)(void *self, void *handler, void *token);
    HRESULT(STDMETHODCALLTYPE *remove_RawGameControllerRemoved)(void *self, void *token);
    HRESULT(STDMETHODCALLTYPE *get_RawGameControllers)(void *self, void **value);
    HRESULT(STDMETHODCALLTYPE *FromGameController)(void *self, WgiUnknown *gc,
                                                   WgiRawGameController **value);
  } *vtbl;
};

struct WgiFactories {
  WgiGamepadStatics *gamepad = nullptr;
  WgiRawGameControllerStatics *raw = nullptr;
};

const WgiFactories &wgiStatics() {
  static std::mutex initMutex;
  static bool initialized = false;
  static WgiFactories factories;
  std::lock_guard<std::mutex> lock(initMutex);
  if (initialized)
    return factories;
  initialized = true;
  HMODULE combase = loadSystemLibrary(L"combase.dll");
  if (!combase)
    return factories;
  using CoIncrementMTAUsageFn = HRESULT(WINAPI *)(void **);
  using WindowsCreateStringRefFn = HRESULT(WINAPI *)(PCWSTR, UINT32, WgiHstringHeader *, void **);
  using RoGetActivationFactoryFn = HRESULT(WINAPI *)(void *, const GUID &, void **);
  auto coMta = reinterpret_cast<CoIncrementMTAUsageFn>(
      GetProcAddress(combase, "CoIncrementMTAUsage"));
  auto winStrRef = reinterpret_cast<WindowsCreateStringRefFn>(
      GetProcAddress(combase, "WindowsCreateStringReference"));
  auto roFactory = reinterpret_cast<RoGetActivationFactoryFn>(
      GetProcAddress(combase, "RoGetActivationFactory"));
  if (!coMta || !winStrRef || !roFactory)
    return factories;
  void *cookie = nullptr;
  if (FAILED(coMta(&cookie)))
    return factories;

  const auto activate = [&](const wchar_t *name, UINT32 len, const GUID &iid, void **out) {
    WgiHstringHeader header{};
    void *hstr = nullptr;
    if (SUCCEEDED(winStrRef(name, len, &header, &hstr)))
      roFactory(hstr, iid, out);
  };
  constexpr wchar_t gamepadClass[] = L"Windows.Gaming.Input.Gamepad";
  static constexpr GUID iidGamepadStatics = {
      0x8bbce529, 0xd49c, 0x39e9, {0x95, 0x60, 0xe4, 0x7d, 0xde, 0x96, 0xb7, 0xc8}};
  void *gamepadPtr = nullptr;
  activate(gamepadClass, UINT32((sizeof(gamepadClass) / sizeof(gamepadClass[0])) - 1),
           iidGamepadStatics, &gamepadPtr);
  factories.gamepad = static_cast<WgiGamepadStatics *>(gamepadPtr);

  constexpr wchar_t rawClass[] = L"Windows.Gaming.Input.RawGameController";
  static constexpr GUID iidRawStatics = {
      0xeb8d0792, 0xe95a, 0x4b19, {0xaf, 0xc7, 0x0a, 0x59, 0xf8, 0xbf, 0x75, 0x9e}};
  void *rawPtr = nullptr;
  activate(rawClass, UINT32((sizeof(rawClass) / sizeof(rawClass[0])) - 1),
           iidRawStatics, &rawPtr);
  factories.raw = static_cast<WgiRawGameControllerStatics *>(rawPtr);
  return factories;
}

struct WgiSlotCache {
  std::uint16_t trigLeft = 0, trigRight = 0;
  std::uint16_t mainLeft = 0, mainRight = 0;
  ULONGLONG lastTick = 0;
  ULONGLONG lastProbeTick = 0;
  bool active = false;
  bool impulseSupported = false;
};
std::mutex wgiMutex;
WgiSlotCache wgiCaches[4];

WgiGamepad *wgiGamepadForSlotLocked(int slot, UINT32 *countOut = nullptr) {
  auto *statics = wgiStatics().gamepad;
  if (!statics)
    return nullptr;
  WgiGamepadVectorView *view = nullptr;
  if (FAILED(statics->vtbl->get_Gamepads(statics, &view)) || !view)
    return nullptr;
  UINT32 count = 0;
  WgiGamepad *pad = nullptr;
  if (SUCCEEDED(view->vtbl->get_Size(view, &count)) && count > 0) {
    if (countOut)
      *countOut = count;
    const UINT32 idx = UINT32(slot) < count ? UINT32(slot) : (count == 1 ? 0u : UINT32(-1));
    if (idx < count)
      view->vtbl->GetAt(view, idx, &pad);
  }
  view->vtbl->Release(view);
  return pad;
}

bool wgiSlotSupportsImpulseTriggersLocked(int slot) {
  if (slot < 0 || slot >= 4)
    return false;
  auto &cache = wgiCaches[slot];
  const auto now = GetTickCount64();
  if (cache.lastProbeTick != 0 && now - cache.lastProbeTick < 500)
    return cache.impulseSupported;
  cache.lastProbeTick = now;
  cache.impulseSupported = false;
  auto *rawStatics = wgiStatics().raw;
  WgiGamepad *pad = wgiGamepadForSlotLocked(slot);
  if (!pad || !rawStatics) {
    if (pad)
      pad->vtbl->Release(pad);
    return false;
  }
  static constexpr GUID iidGameController = {
      0x1baf6522, 0x5f64, 0x42c5, {0x82, 0x67, 0xb9, 0xfe, 0x22, 0x15, 0xbf, 0xbd}};
  WgiUnknown *gc = nullptr;
  if (SUCCEEDED(pad->vtbl->QueryInterface(pad, &iidGameController, reinterpret_cast<void **>(&gc))) &&
      gc) {
    WgiRawGameController *raw = nullptr;
    if (SUCCEEDED(rawStatics->vtbl->FromGameController(rawStatics, gc, &raw)) && raw) {
      UINT16 vid = 0, pid = 0;
      if (SUCCEEDED(raw->vtbl->get_HardwareVendorId(raw, &vid)) &&
          SUCCEEDED(raw->vtbl->get_HardwareProductId(raw, &pid)))
        cache.impulseSupported = supportsXboxImpulseTriggers(vid, pid);
      raw->vtbl->Release(raw);
    }
    gc->vtbl->Release(gc);
  }
  pad->vtbl->Release(pad);
  return cache.impulseSupported;
}

bool wgiSlotSupportsImpulseTriggers(int slot) {
  if (slot < 0 || slot >= 4)
    return false;
  std::lock_guard<std::mutex> lock(wgiMutex);
  return wgiSlotSupportsImpulseTriggersLocked(slot);
}

bool writeWgiVibrationLocked(int slot, std::uint16_t mainLeft, std::uint16_t mainRight,
                             std::uint16_t trigLeft, std::uint16_t trigRight,
                             ULONGLONG now) {
  WgiGamepad *pad = wgiGamepadForSlotLocked(slot);
  if (!pad)
    return false;
  const WgiGamepadVibration vib{
      double(mainLeft) / 65535.0,
      double(mainRight) / 65535.0,
      double(trigLeft) / 65535.0,
      double(trigRight) / 65535.0,
  };
  const bool ok = SUCCEEDED(pad->vtbl->put_Vibration(pad, vib));
  pad->vtbl->Release(pad);
  if (ok) {
    auto &cache = wgiCaches[slot];
    cache.trigLeft = trigLeft;
    cache.trigRight = trigRight;
    cache.mainLeft = mainLeft;
    cache.mainRight = mainRight;
    cache.lastTick = now;
    cache.active = trigLeft != 0 || trigRight != 0;
  }
  return ok;
}

void setWgiTriggerVibration(int slot, std::uint16_t mainLeft, std::uint16_t mainRight,
                            std::uint16_t trigLeft, std::uint16_t trigRight) {
  if (slot < 0 || slot >= 4)
    return;
  std::lock_guard<std::mutex> lock(wgiMutex);
  auto &cache = wgiCaches[slot];
  if (!cache.active && !wgiSlotSupportsImpulseTriggersLocked(slot))
    return;
  const bool wantActive = trigLeft != 0 || trigRight != 0;
  if (!wantActive && !cache.active)
    return;
  const auto now = GetTickCount64();
  const auto diff = [](std::uint16_t a, std::uint16_t b) {
    return a > b ? a - b : b - a;
  };
  const bool changed = !wantActive ||
                       diff(trigLeft, cache.trigLeft) > 2048 ||
                       diff(trigRight, cache.trigRight) > 2048 ||
                       diff(mainLeft, cache.mainLeft) > 4096 ||
                       diff(mainRight, cache.mainRight) > 4096;
  if (wantActive && !changed && now - cache.lastTick < 50)
    return;
  writeWgiVibrationLocked(slot, mainLeft, mainRight, trigLeft, trigRight, now);
}
} // namespace

static HMODULE xinputModule() {
  static const HMODULE module = [] {
    for (const auto *dll : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"}) {
      if (auto handle = loadSystemLibrary(dll))
        return handle;
    }
    return HMODULE{};
  }();
  return module;
}

DWORD readXInputController(int slot, XINPUT_STATE &state) {
  state = {};
  static const auto poll = reinterpret_cast<decltype(&XInputGetState)>(
      GetProcAddress(xinputModule(), "XInputGetState"));
  return slot >= 0 && slot < 4 && poll ? poll(slot, &state) : ERROR_DEVICE_NOT_CONNECTED;
}

static SDL_JoystickID joystickId(ControllerId controller) {
  return SDL_JoystickID(controller - 4);
}

static std::uint32_t vidPid(SDL_JoystickID id) {
  return std::uint32_t(SDL_GetJoystickVendorForID(id)) |
         (std::uint32_t(SDL_GetJoystickProductForID(id)) << 16);
}

static bool useNativeBackend(SDL_JoystickID id, bool xinputConnected) {
  const auto product = vidPid(id);
  const auto *path = SDL_GetJoystickPathForID(id);
  const auto type = SDL_GetRealGamepadTypeForID(id);
  // Avoid representing a single XUSB device twice. A SDL mapping that
  // merely uses Xbox-style button names does not make it an XUSB device.
  if (product == 0xc21f046d ||
      (path && (std::strstr(path, "IG_") || std::strstr(path, "ig_"))))
    return false;
  if (xinputConnected && (type == SDL_GAMEPAD_TYPE_XBOX360 ||
                          type == SDL_GAMEPAD_TYPE_XBOXONE))
    return false;
  return SDL_IsGamepad(id) || SDL_GetJoystickTypeForID(id) == SDL_JOYSTICK_TYPE_GAMEPAD;
}

void updateNativeControllers(double time) {
  std::lock_guard<std::mutex> lock(controllerMutex);
  static const bool ready = [] {
    // SDL's HID backend looks these up by basename. Load the system copies
    // before initializing it so the current directory cannot supply them.
    for (const auto *dll : {L"hid.dll", L"cfgmgr32.dll"}) {
      if (!loadSystemLibrary(dll)) {
        log("Windows HID libraries unavailable; native gamepad input disabled");
        return false;
      }
    }
    SDL_SetHint(SDL_HINT_XINPUT_ENABLED, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_GAMEINPUT, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_WGI, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_XBOX, "0");
    const bool sonyDriver = GetPrivateProfileIntW(L"Input", L"PlayStation3SonyDriver", 0,
                                                path(L"LfsPad.ini").c_str()) != 0;
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3, sonyDriver ? "0" : "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI_PS3_SIXAXIS_DRIVER, sonyDriver ? "1" : "0");
    // Enhanced Bluetooth reports stop native DirectInput reads in LFS.
    SDL_SetHintWithPriority(SDL_HINT_JOYSTICK_ENHANCED_REPORTS, "0", SDL_HINT_OVERRIDE);
    // SDL owns the joystick poll, while LFS owns the Windows message pump.
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    const bool ok = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    if (ok) {
      SDL_SetGamepadEventsEnabled(false);
      SDL_SetJoystickEventsEnabled(false);
    } else {
      log("Native gamepad initialization failed: %s", SDL_GetError());
    }
    return ok;
  }();
  if (!ready)
    return;

  SDL_UpdateGamepads();
  static double nextScan = 0;
  if (time < nextScan)
    return;
  nextScan = time + .5;

  for (auto it = controllers.begin(); it != controllers.end();) {
    const auto &device = it->second;
    if (SDL_JoystickConnected(device.joystick)) {
      ++it;
      continue;
    }
    if (device.haptic)
      SDL_CloseHaptic(device.haptic);
    if (device.gamepad)
      SDL_CloseGamepad(device.gamepad);
    else
      SDL_CloseJoystick(device.joystick);
    it = controllers.erase(it);
  }

  XINPUT_STATE state{};
  bool xinputConnected = false;
  for (int slot = 0; slot < 4 && !xinputConnected; ++slot)
    xinputConnected = readXInputController(slot, state) == ERROR_SUCCESS;
  int count = 0;
  SDL_JoystickID *ids = SDL_GetJoysticks(&count);
  for (int i = 0; ids && i < count; ++i) {
    const auto id = ids[i];
    if (controllers.count(id) || !useNativeBackend(id, xinputConnected))
      continue;
    SDL_Gamepad *gamepad = SDL_IsGamepad(id) ? SDL_OpenGamepad(id) : nullptr;
    SDL_Joystick *joystick = gamepad ? SDL_GetGamepadJoystick(gamepad)
                                    : SDL_OpenJoystick(id);
    if (!joystick)
      continue;
    const auto product = vidPid(id);
    controllers.emplace(id, NativeController{gamepad, joystick, product,
                         SDL_GetRealGamepadTypeForID(id)});
    log("Native gamepad: VID=%04x PID=%04x mapped=%d", product & 0xffff,
        product >> 16, gamepad != nullptr);
  }
  SDL_free(ids);

  std::lock_guard<std::mutex> nativeLock(nativeDevicesMutex);
  nativeDevices.clear();
  for (const auto &entry : controllers)
    if (entry.second.gamepad)
      nativeDevices.push_back(entry.second.vidpid);
}

int nativeControllerCount() {
  std::lock_guard<std::mutex> lock(controllerMutex);
  return int(std::count_if(controllers.begin(), controllers.end(),
                          [](const auto &entry) { return entry.second.gamepad != nullptr; }));
}

ControllerId soleUnmappedController() {
  std::lock_guard<std::mutex> lock(controllerMutex);
  if (controllers.size() != 1 || controllers.begin()->second.gamepad ||
      !SDL_JoystickConnected(controllers.begin()->second.joystick))
    return -1;
  return ControllerId(controllers.begin()->first) + 4;
}

bool controllerUsesPlayStationButtons(ControllerId controller) {
  if (!isNativeController(controller))
    return false;
  std::lock_guard<std::mutex> lock(controllerMutex);
  const auto found = controllers.find(joystickId(controller));
  if (found == controllers.end())
    return false;
  const auto type = found->second.type;
  return type == SDL_GAMEPAD_TYPE_PS3 || type == SDL_GAMEPAD_TYPE_PS4 ||
         type == SDL_GAMEPAD_TYPE_PS5;
}

ControllerId controllerForPreference(int preference, ControllerId previous) {
  if (preference != nativePreference)
    return preference;
  std::lock_guard<std::mutex> lock(controllerMutex);
  const auto found = isNativeController(previous)
                         ? controllers.find(joystickId(previous)) : controllers.end();
  if (found != controllers.end() && found->second.gamepad &&
      SDL_GamepadConnected(found->second.gamepad))
    return previous;
  for (const auto &entry : controllers)
    if (entry.second.gamepad && SDL_GamepadConnected(entry.second.gamepad))
      return ControllerId(entry.first) + 4;
  return -1;
}

DWORD readController(ControllerId controller, XINPUT_STATE &state) {
  if (!isNativeController(controller))
    return readXInputController(int(controller), state);
  state = {};
  std::lock_guard<std::mutex> lock(controllerMutex);
  const auto found = controllers.find(joystickId(controller));
  if (found == controllers.end() || !found->second.gamepad ||
      !SDL_GamepadConnected(found->second.gamepad))
    return ERROR_DEVICE_NOT_CONNECTED;
  auto *gamepad = found->second.gamepad;
  const auto get = [=](SDL_GamepadAxis axis) { return SDL_GetGamepadAxis(gamepad, axis); };
  auto &pad = state.Gamepad;
  pad.sThumbLX = get(SDL_GAMEPAD_AXIS_LEFTX);
  pad.sThumbLY = controllerY(get(SDL_GAMEPAD_AXIS_LEFTY));
  pad.sThumbRX = get(SDL_GAMEPAD_AXIS_RIGHTX);
  pad.sThumbRY = controllerY(get(SDL_GAMEPAD_AXIS_RIGHTY));
  pad.bLeftTrigger = controllerTrigger(get(SDL_GAMEPAD_AXIS_LEFT_TRIGGER));
  pad.bRightTrigger = controllerTrigger(get(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));
  static constexpr std::pair<SDL_GamepadButton, WORD> buttons[] = {
      {SDL_GAMEPAD_BUTTON_SOUTH, XINPUT_GAMEPAD_A},
      {SDL_GAMEPAD_BUTTON_EAST, XINPUT_GAMEPAD_B},
      {SDL_GAMEPAD_BUTTON_WEST, XINPUT_GAMEPAD_X},
      {SDL_GAMEPAD_BUTTON_NORTH, XINPUT_GAMEPAD_Y},
      {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, XINPUT_GAMEPAD_LEFT_SHOULDER},
      {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER},
      {SDL_GAMEPAD_BUTTON_START, XINPUT_GAMEPAD_START},
      {SDL_GAMEPAD_BUTTON_BACK, XINPUT_GAMEPAD_BACK},
      {SDL_GAMEPAD_BUTTON_LEFT_STICK, XINPUT_GAMEPAD_LEFT_THUMB},
      {SDL_GAMEPAD_BUTTON_RIGHT_STICK, XINPUT_GAMEPAD_RIGHT_THUMB},
      {SDL_GAMEPAD_BUTTON_DPAD_UP, XINPUT_GAMEPAD_DPAD_UP},
      {SDL_GAMEPAD_BUTTON_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_DOWN},
      {SDL_GAMEPAD_BUTTON_DPAD_LEFT, XINPUT_GAMEPAD_DPAD_LEFT},
      {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, XINPUT_GAMEPAD_DPAD_RIGHT},
  };
  for (const auto &entry : buttons)
    if (SDL_GetGamepadButton(gamepad, entry.first))
      pad.wButtons |= entry.second;
  return ERROR_SUCCESS;
}

ControllerId automaticRumbleController(ControllerId fallback,
                                       ControllerId previous, float deadzone) {
  const int threshold = int(deadzone * 32767);
  RumbleControllerChoice choice{previous};
  XINPUT_STATE state{};
  for (int i = 0; i < 4; ++i)
    if (readXInputController(i, state) == ERROR_SUCCESS)
      choice.observe(i, drivingInputActive(state.Gamepad.sThumbLX, threshold,
                                            state.Gamepad.bLeftTrigger, state.Gamepad.bRightTrigger));

  std::lock_guard<std::mutex> lock(controllerMutex);
  for (const auto &entry : controllers) {
    auto *gamepad = entry.second.gamepad;
    if (!gamepad || !SDL_GamepadConnected(gamepad))
      continue;
    choice.observe(ControllerId(entry.first) + 4, drivingInputActive(
        SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX), threshold,
        controllerTrigger(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)),
        controllerTrigger(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER))));
  }
  return choice.select(fallback);
}

static bool rumbleNative(NativeController &device, std::uint16_t left, std::uint16_t right) {
  if (!device.haptic) {
    if (device.gamepad ? SDL_RumbleGamepad(device.gamepad, left, right, rumbleTimeout)
                       : SDL_RumbleJoystick(device.joystick, left, right, rumbleTimeout))
      return true;
    if (!left && !right)
      return false;
    if (device.hapticProbed)
      return false;
    device.hapticProbed = true;
    // SDL's force feedback API applies to raw joysticks. The handle is
    // opened from the selected joystick, never from a system-wide index.
    if (!SDL_WasInit(SDL_INIT_HAPTIC) && !SDL_InitSubSystem(SDL_INIT_HAPTIC))
      return false;
    auto *haptic = SDL_OpenHapticFromJoystick(device.joystick);
    if (!haptic)
      return false;
    if (!SDL_InitHapticRumble(haptic)) {
      SDL_CloseHaptic(haptic);
      return false;
    }
    device.haptic = haptic;
  }
  if (!left && !right)
    return SDL_StopHapticRumble(device.haptic);
  return SDL_PlayHapticRumble(device.haptic, std::max(left, right) / 65535.f,
                              rumbleTimeout);
}

DWORD setControllerVibration(ControllerId controller, std::uint16_t left,
                             std::uint16_t right) {
  if (isNativeController(controller)) {
    // The watchdog can run while the render thread is inside a device update.
    std::unique_lock<std::mutex> lock(controllerMutex, std::try_to_lock);
    if (!lock.owns_lock())
      return ERROR_BUSY;
    const auto found = controllers.find(joystickId(controller));
    if (found == controllers.end() || !SDL_JoystickConnected(found->second.joystick))
      return ERROR_DEVICE_NOT_CONNECTED;
    return rumbleNative(found->second, left, right) ? ERROR_SUCCESS : ERROR_NOT_SUPPORTED;
  }
  if (controller >= 0 && controller < 4) {
    std::unique_lock<std::mutex> wgiLock(wgiMutex, std::try_to_lock);
    if (wgiLock.owns_lock() && wgiCaches[controller].active) {
      if (writeWgiVibrationLocked(int(controller), left, right,
                                  wgiCaches[controller].trigLeft,
                                  wgiCaches[controller].trigRight, GetTickCount64()))
        return ERROR_SUCCESS;
    }
  }
  static const auto set = reinterpret_cast<decltype(&XInputSetState)>(
      GetProcAddress(xinputModule(), "XInputSetState"));
  XINPUT_VIBRATION vibration{left, right};
  return set && controller >= 0 ? set(DWORD(controller), &vibration) : ERROR_NOT_SUPPORTED;
}

ControllerHardwareCaps controllerHardwareCaps(ControllerId controller) {
  ControllerHardwareCaps caps;
  if (controller < 0)
    return caps;
  if (!isNativeController(controller)) {
    XINPUT_STATE state{};
    if (readXInputController(int(controller), state) != ERROR_SUCCESS)
      return caps;
    caps.connected = true;
    caps.native = false;
    caps.triggerRumble = wgiSlotSupportsImpulseTriggers(int(controller));
    return caps;
  }
  std::lock_guard<std::mutex> lock(controllerMutex);
  const auto found = controllers.find(joystickId(controller));
  if (found == controllers.end() || !found->second.gamepad ||
      !SDL_GamepadConnected(found->second.gamepad))
    return caps;
  const auto &device = found->second;
  caps.connected = true;
  caps.native = true;
  const auto props = SDL_GetGamepadProperties(device.gamepad);
  caps.rgbLed = SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false);
  caps.triggerRumble =
      SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_TRIGGER_RUMBLE_BOOLEAN, false);
  caps.gyro = SDL_GamepadHasSensor(device.gamepad, SDL_SENSOR_GYRO);
  const bool wireless =
      SDL_GetGamepadConnectionState(device.gamepad) == SDL_JOYSTICK_CONNECTION_WIRELESS;
  caps.adaptiveTriggers = device.type == SDL_GAMEPAD_TYPE_PS5 && (!wireless || caps.rgbLed);
  caps.bluetoothRestricted =
      (device.type == SDL_GAMEPAD_TYPE_PS4 || device.type == SDL_GAMEPAD_TYPE_PS5) &&
      wireless && !caps.rgbLed && !caps.gyro;
  return caps;
}

void setControllerTriggerFeedback(ControllerId controller,
                                  std::uint16_t mainLeft,
                                  std::uint16_t mainRight,
                                  std::uint16_t leftRumble,
                                  std::uint16_t rightRumble,
                                  float leftForce, bool leftPulse,
                                  float rightForce) {
  if (controller < 0)
    return;
  if (!isNativeController(controller)) {
    setWgiTriggerVibration(int(controller), mainLeft, mainRight, leftRumble, rightRumble);
    return;
  }
  std::unique_lock<std::mutex> lock(controllerMutex, std::try_to_lock);
  if (!lock.owns_lock())
    return;
  const auto found = controllers.find(joystickId(controller));
  if (found == controllers.end() || !found->second.gamepad ||
      !SDL_GamepadConnected(found->second.gamepad))
    return;
  auto &device = found->second;
  const auto now = GetTickCount64();
  const bool wantTrig = leftRumble != 0 || rightRumble != 0;
  const auto diff16 = [](std::uint16_t a, std::uint16_t b) {
    return a > b ? a - b : b - a;
  };
  const bool trigChanged = diff16(leftRumble, device.lastTrigLeft) > 2048 ||
                           diff16(rightRumble, device.lastTrigRight) > 2048;
  if ((wantTrig && (trigChanged || now - device.lastTrigTick >= 50)) ||
      (!wantTrig && device.trigActive)) {
    SDL_RumbleGamepadTriggers(device.gamepad, leftRumble, rightRumble,
                              wantTrig ? rumbleTimeout : 0);
    device.lastTrigLeft = leftRumble;
    device.lastTrigRight = rightRumble;
    device.lastTrigTick = now;
    device.trigActive = wantTrig;
  }
  if (device.type == SDL_GAMEPAD_TYPE_PS5) {
    const bool turningOff = leftForce <= 0.05f && rightForce <= 0.05f;
    const bool wasOff = device.lastLeftForce <= 0.05f && device.lastRightForce <= 0.05f;
    const bool changed = std::abs(leftForce - device.lastLeftForce) > 0.08f ||
                         std::abs(rightForce - device.lastRightForce) > 0.08f ||
                         leftPulse != device.lastLeftPulse;
    if ((turningOff && !wasOff) ||
        (!turningOff && (changed || now - device.lastEffectTick >= 50))) {
      const auto effect = buildDualSenseTriggerEffect(leftForce, leftPulse, rightForce);
      SDL_SendGamepadEffect(device.gamepad, effect.data(), int(effect.size()));
      device.lastEffectTick = now;
      device.lastLeftForce = leftForce;
      device.lastRightForce = rightForce;
      device.lastLeftPulse = leftPulse;
    }
  }
}

void stopAllTriggerFeedback(bool blocking) {
  {
    std::lock_guard<std::mutex> wgiLock(wgiMutex);
    const auto now = GetTickCount64();
    for (int slot = 0; slot < 4; ++slot) {
      if (wgiCaches[slot].active)
        writeWgiVibrationLocked(slot, 0, 0, 0, 0, now);
    }
  }
  std::unique_lock<std::mutex> lock(controllerMutex, std::defer_lock);
  if (blocking)
    lock.lock();
  else
    lock.try_lock();
  if (!lock.owns_lock())
    return;
  for (auto &entry : controllers) {
    auto &device = entry.second;
    if (!device.gamepad || !SDL_GamepadConnected(device.gamepad))
      continue;
    if (device.trigActive) {
      SDL_RumbleGamepadTriggers(device.gamepad, 0, 0, 0);
      device.lastTrigLeft = device.lastTrigRight = 0;
      device.trigActive = false;
    }
    if (device.type == SDL_GAMEPAD_TYPE_PS5 &&
        (device.lastLeftForce > 0.05f || device.lastRightForce > 0.05f)) {
      const auto effect = buildDualSenseTriggerEffect(0.f, false, 0.f);
      SDL_SendGamepadEffect(device.gamepad, effect.data(), int(effect.size()));
      device.lastLeftForce = 0.f;
      device.lastRightForce = 0.f;
      device.lastLeftPulse = false;
    }
  }
}

void setControllerLed(ControllerId controller, std::uint8_t r,
                      std::uint8_t g, std::uint8_t b) {
  if (!isNativeController(controller))
    return;
  std::unique_lock<std::mutex> lock(controllerMutex, std::try_to_lock);
  if (!lock.owns_lock())
    return;
  const auto found = controllers.find(joystickId(controller));
  if (found == controllers.end() || !found->second.gamepad ||
      !SDL_GamepadConnected(found->second.gamepad))
    return;
  auto &device = found->second;
  const LedColor next{r, g, b};
  if (device.hasLed && device.lastLed == next)
    return;
  if (SDL_SetGamepadLED(device.gamepad, r, g, b)) {
    device.lastLed = next;
    device.hasLed = true;
  }
}

bool readControllerGyro(ControllerId controller, bool enable,
                        float &yawRateRadPerSec) {
  yawRateRadPerSec = 0.f;
  if (!isNativeController(controller))
    return false;
  std::unique_lock<std::mutex> lock(controllerMutex, std::try_to_lock);
  if (!lock.owns_lock())
    return false;
  const auto found = controllers.find(joystickId(controller));
  if (found == controllers.end() || !found->second.gamepad ||
      !SDL_GamepadConnected(found->second.gamepad))
    return false;
  auto &device = found->second;
  if (device.gyroEnabled != enable) {
    SDL_SetGamepadSensorEnabled(device.gamepad, SDL_SENSOR_GYRO, enable);
    device.gyroEnabled = enable;
  }
  if (!enable)
    return false;
  float data[3]{};
  if (!SDL_GetGamepadSensorData(device.gamepad, SDL_SENSOR_GYRO, data, 3))
    return false;
  yawRateRadPerSec = data[1];
  return true;
}

std::uint32_t controllerVidPid(ControllerId controller) {
  if (!isNativeController(controller))
    return 0;
  std::lock_guard<std::mutex> lock(controllerMutex);
  auto found = controllers.find(joystickId(controller));
  return found != controllers.end() ? found->second.vidpid : 0;
}

bool isMappedNativeDevice(std::uint32_t vidpid) {
  if (!vidpid)
    return false;
  if (knownPlayStationButtonLayout(vidpid) || vidpid == 0x0268054c)
    return true;
  std::lock_guard<std::mutex> lock(nativeDevicesMutex);
  return std::find(nativeDevices.begin(), nativeDevices.end(), vidpid) != nativeDevices.end();
}
} // namespace pad
