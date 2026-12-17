#include "runtime.hpp"
#include "controller_internal.hpp"
#include "controller_axes.hpp"
#include <mutex>

namespace pad {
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

bool writeWgiVibrationLocked(int slot, std::uint16_t mainLeft, std::uint16_t mainRight,
                             std::uint16_t trigLeft, std::uint16_t trigRight,
                             ULONGLONG now) {
  WgiGamepad *pad = wgiGamepadForSlotLocked(slot);
  if (!pad) {
    if (trigLeft == 0 && trigRight == 0)
      wgiCaches[slot] = {};
    return false;
  }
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
  } else if (trigLeft == 0 && trigRight == 0) {
    wgiCaches[slot] = {};
  }
  return ok;
}
} // namespace

bool wgiSlotSupportsImpulseTriggers(int slot) {
  if (slot < 0 || slot >= 4)
    return false;
  std::lock_guard<std::mutex> lock(wgiMutex);
  return wgiSlotSupportsImpulseTriggersLocked(slot);
}

bool tryWriteActiveWgiMainVibration(int slot, std::uint16_t left, std::uint16_t right) {
  if (slot < 0 || slot >= 4)
    return false;
  std::unique_lock<std::mutex> wgiLock(wgiMutex, std::try_to_lock);
  if (wgiLock.owns_lock() && wgiCaches[slot].active) {
    if (writeWgiVibrationLocked(slot, left, right,
                                wgiCaches[slot].trigLeft,
                                wgiCaches[slot].trigRight, GetTickCount64()))
      return true;
    wgiCaches[slot] = {};
  }
  return false;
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

void stopAllWgiTriggerFeedback() {
  std::lock_guard<std::mutex> wgiLock(wgiMutex);
  const auto now = GetTickCount64();
  for (int slot = 0; slot < 4; ++slot) {
    if (wgiCaches[slot].active)
      writeWgiVibrationLocked(slot, 0, 0, 0, 0, now);
  }
}
} // namespace pad
