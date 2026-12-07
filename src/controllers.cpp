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

WgiGamepadStatics *wgiGamepadStatics() {
  static std::mutex initMutex;
  static bool initialized = false;
  static WgiGamepadStatics *statics = nullptr;
  std::lock_guard<std::mutex> lock(initMutex);
  if (initialized)
    return statics;
  initialized = true;
  HMODULE combase = loadSystemLibrary(L"combase.dll");
  if (!combase)
    return nullptr;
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
    return nullptr;
  void *cookie = nullptr;
  if (FAILED(coMta(&cookie)))
    return nullptr;
  constexpr wchar_t className[] = L"Windows.Gaming.Input.Gamepad";
  WgiHstringHeader header{};
  void *hstr = nullptr;
  if (FAILED(winStrRef(className, UINT32((sizeof(className) / sizeof(className[0])) - 1), &header, &hstr)))
    return nullptr;
  static constexpr GUID iidGamepadStatics = {
      0x8bbce529, 0xd49c, 0x39e9, {0x95, 0x60, 0xe4, 0x7d, 0xde, 0x96, 0xb7, 0xc8}};
  void *factory = nullptr;
  if (SUCCEEDED(roFactory(hstr, iidGamepadStatics, &factory)) && factory)
    statics = static_cast<WgiGamepadStatics *>(factory);
  return statics;
}

bool wgiHasGamepad(int slot) {
  if (slot < 0 || slot >= 4)
    return false;
  static ULONGLONG lastCheckTick = 0;
  static UINT32 cachedCount = 0;
  const auto now = GetTickCount64();
  if (lastCheckTick == 0 || now - lastCheckTick >= 500) {
    lastCheckTick = now;
    cachedCount = 0;
    if (auto *statics = wgiGamepadStatics()) {
      WgiGamepadVectorView *view = nullptr;
      if (SUCCEEDED(statics->vtbl->get_Gamepads(statics, &view)) && view) {
        UINT32 count = 0;
        if (SUCCEEDED(view->vtbl->get_Size(view, &count)))
          cachedCount = count;
        view->vtbl->Release(view);
      }
    }
  }
  return cachedCount > 0 && (UINT32(slot) < cachedCount || cachedCount == 1);
}

void setWgiTriggerVibration(int slot, std::uint16_t mainLeft, std::uint16_t mainRight,
                            std::uint16_t trigLeft, std::uint16_t trigRight) {
  if (slot < 0 || slot >= 4)
    return;
  struct Cache {
    std::uint16_t trigLeft = 0, trigRight = 0;
    std::uint16_t mainLeft = 0, mainRight = 0;
    ULONGLONG lastTick = 0;
    bool active = false;
  };
  static std::mutex wgiMutex;
  static Cache caches[4];
  std::lock_guard<std::mutex> lock(wgiMutex);
  auto &cache = caches[slot];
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

  auto *statics = wgiGamepadStatics();
  if (!statics)
    return;
  WgiGamepadVectorView *view = nullptr;
  if (FAILED(statics->vtbl->get_Gamepads(statics, &view)) || !view)
    return;
  UINT32 count = 0;
  if (SUCCEEDED(view->vtbl->get_Size(view, &count)) && count > 0) {
    const UINT32 idx = UINT32(slot) < count ? UINT32(slot) : (count == 1 ? 0u : UINT32(-1));
    if (idx < count) {
      WgiGamepad *pad = nullptr;
      if (SUCCEEDED(view->vtbl->GetAt(view, idx, &pad)) && pad) {
        const WgiGamepadVibration vib{
            double(mainLeft) / 65535.0,
            double(mainRight) / 65535.0,
            double(trigLeft) / 65535.0,
            double(trigRight) / 65535.0,
        };
        if (SUCCEEDED(pad->vtbl->put_Vibration(pad, vib))) {
          cache.trigLeft = trigLeft;
          cache.trigRight = trigRight;
          cache.mainLeft = mainLeft;
          cache.mainRight = mainRight;
          cache.lastTick = now;
          cache.active = wantActive;
        }
        pad->vtbl->Release(pad);
      }
    }
  }
  view->vtbl->Release(view);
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
  if (device.gamepad)
    return SDL_RumbleGamepad(device.gamepad, left, right, rumbleTimeout);
  if (!device.haptic) {
    if (SDL_RumbleJoystick(device.joystick, left, right, rumbleTimeout))
      return true;
    if (!left && !right)
      return false;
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
    caps.triggerRumble = wgiHasGamepad(int(controller));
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
