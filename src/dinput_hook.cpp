#include "runtime.hpp"
#include "dinput_hook.hpp"
#include "core.hpp"
#include "controller_axes.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <cwchar>
#include <dinput.h>
#include <map>
#include <mutex>
#include <vector>
#include <xinput.h>

namespace pad {
InputFactory directInputCreateOriginal = nullptr;

namespace {
using GetState = HRESULT(STDMETHODCALLTYPE *)(void *, DWORD, void *);
using GetData = HRESULT(STDMETHODCALLTYPE *)(void *, DWORD, void *, DWORD *,
                                             DWORD);
using CreateDevice = HRESULT(STDMETHODCALLTYPE *)(void *, REFGUID, void **,
                                                  IUnknown *);
using SetFormat = HRESULT(STDMETHODCALLTYPE *)(void *, LPCDIDATAFORMAT);
using SetProperty = HRESULT(STDMETHODCALLTYPE *)(void *, REFGUID,
                                                 LPCDIPROPHEADER);
using GetProperty = HRESULT(STDMETHODCALLTYPE *)(void *, REFGUID, LPDIPROPHEADER);
using EnumObjects = HRESULT(STDMETHODCALLTYPE *)(void *, LPDIENUMDEVICEOBJECTSCALLBACKA,
                                                 void *, DWORD);
using GetCapabilities = HRESULT(STDMETHODCALLTYPE *)(void *, LPDIDEVCAPS);
using ReleaseDevice = ULONG(STDMETHODCALLTYPE *)(void *);
using AcquireDevice = HRESULT(STDMETHODCALLTYPE *)(void *);
using SetCoopLevel = HRESULT(STDMETHODCALLTYPE *)(void *, HWND, DWORD);
struct DeviceHooks {
  GetState state = nullptr;
  GetData data = nullptr;
  SetFormat format = nullptr;
  SetProperty property = nullptr;
  GetProperty getProperty = nullptr;
  GetCapabilities capabilities = nullptr;
  EnumObjects enumerate = nullptr;
  ReleaseDevice release = nullptr;
  AcquireDevice acquire = nullptr;
  SetCoopLevel setCoop = nullptr;
};
struct InputHooks {
  CreateDevice create = nullptr;
  bool ansi = false;
};
enum class ControlKind { Button, Pov, CenteredAxis, ZeroAxis };
enum class MeterAxis { None, Steering, Triggers };
struct Control {
  DWORD offset;
  ControlKind kind = ControlKind::Button;
  DWORD neutral = 0;
  unsigned quickMask = 0;
  MeterAxis meterAxis = MeterAxis::None;
  bool rangeAvailable = false;
  LONG minimum = 0, maximum = 65535;
  DWORD lastValue = 0;
  bool hasLastValue = false;
};
struct GamepadFormat {
  std::vector<Control> controls;
  GUID device{};
  DWORD vidpid = 0;
  DWORD size = 0;
  DWORD nativeButtonCount = 0;
  DWORD shiftButtonBase = 0;
  bool xinput = false;
  bool canSplitPedals = false, splitPedals = false;
  bool virtualShiftLogged = false;
  bool rangesKnown = false;
  bool gateLogged = false;
  HWND coopHwnd = nullptr;
  DWORD coopFlags = 0;
  bool hasCoopLevel = false;
  bool coopFallbackLogged = false;
  DrivingInputSample sample;
};
std::map<void **, DeviceHooks> deviceHooks;
std::map<void **, InputHooks> inputHooks;
std::map<void *, GamepadFormat> gamepads;
std::mutex hooksMutex;
constexpr std::array<DWORD, 2> pedalOffsets{
    offsetof(DIJOYSTATE2, rglSlider), offsetof(DIJOYSTATE2, rglSlider) + sizeof(LONG)};
constexpr DWORD pedalObject = DIDFT_ABSAXIS | DIDFT_MAKEINSTANCE(0x7ffe);
constexpr LONG pedalMinimum = 0, pedalMaximum = 65535;
static_assert(diCoopExclusive == DISCL_EXCLUSIVE, "DISCL_EXCLUSIVE mismatch");
static_assert(diCoopNonExclusive == DISCL_NONEXCLUSIVE, "DISCL_NONEXCLUSIVE mismatch");
static_assert(diCoopForeground == DISCL_FOREGROUND, "DISCL_FOREGROUND mismatch");
static_assert(diCoopBackground == DISCL_BACKGROUND, "DISCL_BACKGROUND mismatch");

bool supportedGamepad(const GamepadFormat &format) {
  return format.xinput || isMappedNativeDevice(format.vidpid);
}

bool hasPedalOffsets(const DIDATAFORMAT &format) {
  if (format.dwDataSize != sizeof(DIJOYSTATE2) ||
      format.dwObjSize != sizeof(DIOBJECTDATAFORMAT) ||
      !(format.dwFlags & DIDF_ABSAXIS))
    return false;
  unsigned sliders = 0;
  for (DWORD i = 0; i < format.dwNumObjs; ++i) {
    const auto &object = format.rgodf[i];
    if (object.pguid && IsEqualGUID(*object.pguid, GUID_Slider) &&
        (object.dwType & DIDFT_OPTIONAL) && (object.dwType & DIDFT_ABSAXIS)) {
      for (std::size_t j = 0; j < pedalOffsets.size(); ++j)
        if (object.dwOfs == pedalOffsets[j])
          sliders |= 1u << j;
    }
  }
  return sliders == 3;
}

struct ObjectEnumeration {
  LPDIENUMDEVICEOBJECTSCALLBACKA callback;
  void *context = nullptr;
  bool nativeSlider = false, stopped = false;
  int buttonOrdinal = 0;
  int maxButtonIndex = -1;
};

BOOL CALLBACK enumObjectProbe(const DIDEVICEOBJECTINSTANCEA *item, void *context) {
  auto &state = *static_cast<ObjectEnumeration *>(context);
  state.nativeSlider |= IsEqualGUID(item->guidType, GUID_Slider);
  if (item->dwType & DIDFT_BUTTON) {
    int idx = directInputButtonInstance(item->dwType, state.buttonOrdinal++);
    if (item->dwOfs >= offsetof(DIJOYSTATE2, rgbButtons) &&
        item->dwOfs < offsetof(DIJOYSTATE2, rgbButtons) + 128)
      idx = std::max(idx, int(item->dwOfs - offsetof(DIJOYSTATE2, rgbButtons)));
    if (idx >= 0 && idx < 128)
      state.maxButtonIndex = std::max(state.maxButtonIndex, idx);
  }
  const BOOL result = state.callback(item, state.context);
  state.stopped = result == DIENUM_STOP;
  return result;
}

HRESULT STDMETHODCALLTYPE getCapabilitiesHook(void *obj, LPDIDEVCAPS caps) {
  GetCapabilities original = nullptr;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end())
      original = found->second.capabilities;
  }
  if (!original || original == getCapabilitiesHook)
    return DIERR_GENERIC;
  const auto hr = original(obj, caps);
  if (SUCCEEDED(hr) && caps && caps->dwSize >= sizeof(DIDEVCAPS_DX3)) {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto gamepad = gamepads.find(obj);
    if (gamepad != gamepads.end() && supportedGamepad(gamepad->second) &&
        gamepad->second.nativeButtonCount > 0 &&
        gamepad->second.nativeButtonCount <= 100) {
      const DWORD base =
          std::max(gamepad->second.shiftButtonBase, gamepad->second.nativeButtonCount);
      if (base <= 100)
        caps->dwButtons = std::max(
            caps->dwButtons, std::min<DWORD>(base + totalVirtualButtonCount, 128));
    }
  }
  return hr;
}

HRESULT STDMETHODCALLTYPE enumObjectsHook(void *obj, LPDIENUMDEVICEOBJECTSCALLBACKA callback,
                                          void *context, DWORD flags) {
  EnumObjects original = nullptr;
  bool tryPedals = false, tryShiftButtons = false;
  DWORD nativeButtons = 0;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end())
      original = found->second.enumerate;
    const auto gamepad = gamepads.find(obj);
    if (gamepad != gamepads.end() && supportedGamepad(gamepad->second)) {
      tryPedals = gamepad->second.canSplitPedals;
      nativeButtons = gamepad->second.nativeButtonCount;
      tryShiftButtons = nativeButtons > 0 && nativeButtons <= 100;
    }
  }
  if (!original || original == enumObjectsHook)
    return DIERR_GENERIC;
  const bool acceptsAxis = (flags == DIDFT_ALL || (flags & DIDFT_ABSAXIS)) &&
                          !(flags & (DIDFT_FFACTUATOR | DIDFT_FFEFFECTTRIGGER));
  const bool acceptsButton = (flags == DIDFT_ALL || (flags & DIDFT_BUTTON)) &&
                            !(flags & (DIDFT_FFACTUATOR | DIDFT_FFEFFECTTRIGGER));
  if (!callback || !((tryPedals && acceptsAxis) || (tryShiftButtons && acceptsButton)))
    return original(obj, callback, context, flags);
  ObjectEnumeration state{callback, context};
  const auto hr = original(obj, enumObjectProbe, &state, flags);
  if (SUCCEEDED(hr) && !state.stopped && tryPedals && acceptsAxis && !state.nativeSlider) {
    bool first = false, emitSlider = false;
    {
      std::lock_guard<std::mutex> lock(hooksMutex);
      const auto gamepad = gamepads.find(obj);
      if (gamepad != gamepads.end() && gamepad->second.canSplitPedals) {
        first = !gamepad->second.splitPedals;
        gamepad->second.splitPedals = true;
        emitSlider = true;
      }
    }
    if (emitSlider) {
      // LFS registers both DIJOYSTATE2 slider positions from one GUID_Slider.
      DIDEVICEOBJECTINSTANCEA slider{};
      slider.dwSize = sizeof(slider);
      slider.guidType = GUID_Slider;
      slider.dwOfs = pedalOffsets[0];
      slider.dwType = pedalObject;
      slider.dwFlags = DIDOI_ASPECTPOSITION;
      std::strcpy(slider.tszName, "LfsPad RT / LT");
      if (callback(&slider, context) == DIENUM_STOP)
        state.stopped = true;
      if (first)
        log("DirectInput split pedals: Slider 0=throttle, Slider 1=brake");
    }
  }
  if (SUCCEEDED(hr) && !state.stopped && tryShiftButtons && acceptsButton) {
    const DWORD base = std::max<DWORD>(nativeButtons, DWORD(state.maxButtonIndex + 1));
    if (base > 0 && base <= 100) {
      bool firstShift = false;
      {
        std::lock_guard<std::mutex> lock(hooksMutex);
        const auto gamepad = gamepads.find(obj);
        if (gamepad == gamepads.end())
          return hr;
        gamepad->second.shiftButtonBase = base;
        firstShift = !gamepad->second.virtualShiftLogged;
        gamepad->second.virtualShiftLogged = true;
      }
      static constexpr const char *virtualNames[totalVirtualButtonCount] = {
          "LfsPad Mod+A",      "LfsPad Mod+B",       "LfsPad Mod+X",
          "LfsPad Mod+Y",      "LfsPad Mod+LB",      "LfsPad Mod+RB",
          "LfsPad Mod+L3",     "LfsPad Mod+R3",      "LfsPad Mod+D-Up",
          "LfsPad Mod+D-Down", "LfsPad Mod+D-Left",  "LfsPad Mod+D-Right",
          "LfsPad Mod+RS Up",  "LfsPad Mod+RS Down", "LfsPad Mod+RS Left",
          "LfsPad Mod+RS Right",
          "LfsPad Hold+A",      "LfsPad Hold+B",      "LfsPad Hold+X",
          "LfsPad Hold+Y",      "LfsPad Hold+LB",     "LfsPad Hold+RB",
          "LfsPad Hold+L3",     "LfsPad Hold+R3",     "LfsPad Hold+D-Up",
          "LfsPad Hold+D-Down", "LfsPad Hold+D-Left", "LfsPad Hold+D-Right"};
      DIDEVICEOBJECTINSTANCEA modBtn{};
      modBtn.dwSize = sizeof(modBtn);
      modBtn.guidType = GUID_Button;
      for (DWORD i = 0; i < totalVirtualButtonCount; ++i) {
        modBtn.dwOfs = offsetof(DIJOYSTATE2, rgbButtons) + base + i;
        modBtn.dwType = DIDFT_PSHBUTTON | DIDFT_MAKEINSTANCE(base + i);
        std::strcpy(modBtn.tszName, virtualNames[i]);
        if (callback(&modBtn, context) == DIENUM_STOP)
          break;
      }
      if (firstShift)
        log("DirectInput virtual buttons: %lu..%lu (%u virtual buttons)",
            base, base + totalVirtualButtonCount - 1, totalVirtualButtonCount);
    }
  }
  return hr;
}

HRESULT STDMETHODCALLTYPE getPropertyHook(void *obj, REFGUID property,
                                          LPDIPROPHEADER value) {
  GetProperty original = nullptr;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end())
      original = found->second.getProperty;
    const auto gamepad = gamepads.find(obj);
    if (&property == &DIPROP_RANGE && value &&
        value->dwSize == sizeof(DIPROPRANGE) && value->dwHeaderSize == sizeof(DIPROPHEADER) &&
        gamepad != gamepads.end() && gamepad->second.splitPedals &&
        ((value->dwHow == DIPH_BYID && value->dwObj == pedalObject) ||
         (value->dwHow == DIPH_BYOFFSET &&
          (value->dwObj == pedalOffsets[0] || value->dwObj == pedalOffsets[1])))) {
      auto range = reinterpret_cast<LPDIPROPRANGE>(value);
      range->lMin = pedalMinimum;
      range->lMax = pedalMaximum;
      return DI_OK;
    }
  }
  return original && original != getPropertyHook ? original(obj, property, value) : DIERR_GENERIC;
}

ULONG STDMETHODCALLTYPE releaseDeviceHook(void *obj) {
  ReleaseDevice original = nullptr;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end())
      original = found->second.release;
  }
  if (!original || original == releaseDeviceHook)
    return 0;
  const auto count = original(obj);
  if (!count) {
    std::lock_guard<std::mutex> lock(hooksMutex);
    gamepads.erase(obj);
  }
  return count;
}

HRESULT STDMETHODCALLTYPE setCooperativeLevelHook(void *obj, HWND hwnd, DWORD flags) {
  SetCoopLevel original = nullptr;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end())
      original = found->second.setCoop;
  }
  if (!original || original == setCooperativeLevelHook)
    return DIERR_GENERIC;
  const HRESULT hr = original(obj, hwnd, flags);
  if (SUCCEEDED(hr)) {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto it = gamepads.find(obj);
    if (it != gamepads.end()) {
      it->second.coopHwnd = hwnd;
      it->second.coopFlags = flags;
      it->second.hasCoopLevel = true;
      if ((flags & DISCL_EXCLUSIVE) != 0)
        it->second.coopFallbackLogged = false;
    }
  }
  return hr;
}

HRESULT STDMETHODCALLTYPE acquireHook(void *obj) {
  AcquireDevice originalAcquire = nullptr;
  SetCoopLevel originalSetCoop = nullptr;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end()) {
      originalAcquire = found->second.acquire;
      originalSetCoop = found->second.setCoop;
    }
  }
  if (!originalAcquire || originalAcquire == acquireHook)
    return DIERR_GENERIC;
  const HRESULT hr = originalAcquire(obj);
  if (hr == E_ACCESSDENIED) {
    bool supported = false, hasCoop = false;
    HWND hwnd = nullptr;
    DWORD flags = 0;
    {
      std::lock_guard<std::mutex> lock(hooksMutex);
      const auto it = gamepads.find(obj);
      if (it != gamepads.end()) {
        supported = supportedGamepad(it->second);
        hasCoop = it->second.hasCoopLevel;
        hwnd = it->second.coopHwnd;
        flags = it->second.coopFlags;
      }
    }
    const HWND fg = GetForegroundWindow();
    const bool isFg = hwnd && fg && (fg == hwnd || GetAncestor(fg, GA_ROOT) == hwnd);
    const DWORD fallbackFlags =
        nonExclusiveFallbackFlags(supported, hasCoop, flags, true, isFg);
    if (fallbackFlags != 0 && originalSetCoop && originalSetCoop != setCooperativeLevelHook) {
      const HRESULT coopHr = originalSetCoop(obj, hwnd, fallbackFlags);
      if (SUCCEEDED(coopHr)) {
        const HRESULT retryHr = originalAcquire(obj);
        bool shouldLog = false;
        {
          std::lock_guard<std::mutex> lock(hooksMutex);
          const auto it = gamepads.find(obj);
          if (it != gamepads.end()) {
            it->second.coopFlags = fallbackFlags;
            if (SUCCEEDED(retryHr) && !it->second.coopFallbackLogged) {
              it->second.coopFallbackLogged = true;
              shouldLog = true;
            }
          }
        }
        if (shouldLog)
          log("DirectInput Acquire denied (0x%08lx); switched gamepad to non-exclusive mode (flags=0x%lx -> 0x%lx)",
              (unsigned long)hr, (unsigned long)flags, (unsigned long)fallbackFlags);
        return retryHr;
      }
    }
  }
  return hr;
}

bool isAxis(ControlKind kind) {
  return kind == ControlKind::CenteredAxis || kind == ControlKind::ZeroAxis;
}

bool filterControl(const Control &control, bool buttons, bool axes, unsigned quick) {
  return axes || (buttons && !isAxis(control.kind)) || (control.quickMask & quick);
}

GamepadFormat describeFormat(const DIDATAFORMAT &format, const GamepadFormat &device) {
  GamepadFormat result;
  result.size = format.dwDataSize;
  result.nativeButtonCount = device.nativeButtonCount;
  result.shiftButtonBase = device.shiftButtonBase;
  result.device = device.device;
  result.vidpid = device.vidpid;
  result.xinput = device.xinput;
  result.splitPedals = device.splitPedals;
  result.virtualShiftLogged = device.virtualShiftLogged;
  result.coopHwnd = device.coopHwnd;
  result.coopFlags = device.coopFlags;
  result.hasCoopLevel = device.hasCoopLevel;
  result.coopFallbackLogged = device.coopFallbackLogged;
  const bool knownButtons = !device.xinput && knownPlayStationButtonLayout(device.vidpid);
  int buttonOrdinal = 0;
  for (DWORD i = 0; i < format.dwNumObjs; ++i) {
    const auto &object = format.rgodf[i];
    Control control{object.dwOfs, ControlKind::Button};
    if (object.dwType & DIDFT_BUTTON) {
      int instance = directInputButtonInstance(object.dwType, buttonOrdinal++);
      if (knownButtons)
        instance = playStationButtonIndex(unsigned(instance));
      if ((device.xinput || knownButtons) && instance >= 0 && instance < 10)
        control.quickMask = 1u << instance;
      if (control.offset < result.size)
        result.controls.push_back(control);
      continue;
    }
    if (control.offset >= result.size ||
        result.size - control.offset < sizeof(DWORD))
      continue;
    if (object.dwType & DIDFT_POV) {
      control.kind = ControlKind::Pov;
      control.quickMask = drivingPovMask;
      control.neutral = 0xffffffff;
    } else if (object.dwType & DIDFT_AXIS) {
      auto aspect = object.dwFlags & DIDOI_ASPECTMASK;
      control.kind = (format.dwFlags & DIDF_RELAXIS) ||
                             (aspect && aspect != DIDOI_ASPECTPOSITION)
                         ? ControlKind::ZeroAxis
                         : ControlKind::CenteredAxis;
      if (control.kind == ControlKind::CenteredAxis)
        control.neutral = DWORD(axisCenter(control.minimum, control.maximum));
      if (object.pguid &&
          (IsEqualGUID(*object.pguid, GUID_RxAxis) ||
           IsEqualGUID(*object.pguid, GUID_RyAxis)))
        control.quickMask = rightStickMask;
      if (object.pguid && IsEqualGUID(*object.pguid, GUID_ZAxis))
        control.quickMask = triggerAxisMask;
      if (control.kind == ControlKind::CenteredAxis && object.pguid) {
        if (IsEqualGUID(*object.pguid, GUID_XAxis)) {
          control.quickMask = leftStickMask;
          control.meterAxis = MeterAxis::Steering;
        } else if (IsEqualGUID(*object.pguid, GUID_YAxis)) {
          control.quickMask = leftStickMask;
        } else if (IsEqualGUID(*object.pguid, GUID_ZAxis) && device.xinput) {
          control.meterAxis = MeterAxis::Triggers;
        }
        if (!device.xinput && control.quickMask != leftStickMask)
          control.quickMask = rightStickMask | triggerAxisMask;
      }
    } else {
      continue;
    }
    result.controls.push_back(control);
  }
  return result;
}

HRESULT STDMETHODCALLTYPE formatHook(void *obj, LPCDIDATAFORMAT format) {
  SetFormat original = nullptr;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end())
      original = found->second.format;
  }
  if (!original || original == formatHook)
    return DIERR_GENERIC;
  auto hr = original(obj, format);
  if (SUCCEEDED(hr) && format && format->dwSize == sizeof(DIDATAFORMAT) &&
      format->dwObjSize == sizeof(DIOBJECTDATAFORMAT) &&
      (format->rgodf || !format->dwNumObjs)) {
    std::lock_guard<std::mutex> lock(hooksMutex);
    auto gamepad = gamepads.find(obj);
    if (gamepad != gamepads.end()) {
      auto description = describeFormat(*format, gamepad->second);
      static const bool splitEnabled = GetPrivateProfileIntW(
          L"Input", L"SplitTriggers", 1, path(L"LfsPad.ini").c_str()) != 0;
      description.canSplitPedals = splitEnabled && hasPedalOffsets(*format);
      if (!description.canSplitPedals)
        description.splitPedals = false;
      gamepad->second = std::move(description);
      log("DirectInput gamepad format: %lu bytes, %zu controls",
          format->dwDataSize, gamepad->second.controls.size());
    }
  }
  return hr;
}

HRESULT STDMETHODCALLTYPE propertyHook(void *obj, REFGUID property,
                                       LPCDIPROPHEADER value) {
  SetProperty original = nullptr;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> lock(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end())
      original = found->second.property;
  }
  if (!original || original == propertyHook)
    return DIERR_GENERIC;
  auto hr = original(obj, property, value);
  if (SUCCEEDED(hr) && &property == &DIPROP_RANGE) {
    std::lock_guard<std::mutex> lock(hooksMutex);
    auto gamepad = gamepads.find(obj);
    if (gamepad != gamepads.end())
      gamepad->second.rangesKnown = false;
  }
  return hr;
}

bool ensureAxisRanges(void *obj, GetProperty getProperty,
                      std::unique_lock<std::mutex> &lock) {
  auto it = gamepads.find(obj);
  if (it == gamepads.end())
    return false;
  if (it->second.rangesKnown)
    return true;
  if (!getProperty) {
    for (auto &control : it->second.controls) {
      if (control.kind == ControlKind::CenteredAxis) {
        control.minimum = 0;
        control.maximum = 65535;
        control.neutral = DWORD(axisCenter(control.minimum, control.maximum));
      }
    }
    it->second.rangesKnown = true;
    return true;
  }
  std::vector<Control> controlsCopy = it->second.controls;
  const std::size_t expectedSize = controlsCopy.size();
  lock.unlock();
  for (auto &control : controlsCopy) {
    if (control.kind != ControlKind::CenteredAxis)
      continue;
    DIPROPRANGE range{
        {sizeof(range), sizeof(DIPROPHEADER), control.offset, DIPH_BYOFFSET},
        0,
        65535};
    control.rangeAvailable =
        SUCCEEDED(getProperty(obj, DIPROP_RANGE, &range.diph)) &&
        range.lMin < range.lMax && range.lMin != DIPROPRANGE_NOMIN &&
        range.lMax != DIPROPRANGE_NOMAX;
    control.minimum = control.rangeAvailable ? range.lMin : 0;
    control.maximum = control.rangeAvailable ? range.lMax : 65535;
    control.neutral = DWORD(axisCenter(control.minimum, control.maximum));
  }
  lock.lock();
  it = gamepads.find(obj);
  if (it == gamepads.end())
    return false;
  if (!it->second.rangesKnown && it->second.controls.size() == expectedSize) {
    for (std::size_t i = 0; i < expectedSize; ++i) {
      it->second.controls[i].rangeAvailable = controlsCopy[i].rangeAvailable;
      it->second.controls[i].minimum = controlsCopy[i].minimum;
      it->second.controls[i].maximum = controlsCopy[i].maximum;
      it->second.controls[i].neutral = controlsCopy[i].neutral;
    }
    it->second.rangesKnown = true;
  }
  return true;
}

void applySteeringResponse(unsigned char *value, const Control &control,
                           SteeringResponse response) {
  if (!response.active() || control.meterAxis != MeterAxis::Steering ||
      !control.rangeAvailable)
    return;
  LONG axis;
  std::memcpy(&axis, value, sizeof(axis));
  axis = curvedSteering(axis, control.minimum, control.maximum, response);
  std::memcpy(value, &axis, sizeof(axis));
}

void writePedals(const GamepadFormat &format, void *data, bool suppressed,
                 DrivingInputSample &sample) {
  std::uint8_t right = 0, left = 0;
  if (!suppressed) {
    const bool uniqueDevice = std::none_of(gamepads.begin(), gamepads.end(), [&](const auto &entry) {
      const auto &other = entry.second;
      const bool sameFamily = format.xinput ? other.xinput
                                           : !other.xinput && other.vidpid == format.vidpid;
      return sameFamily && !IsEqualGUID(format.device, other.device);
    });
    if (uniqueDevice && format.xinput) {
      XINPUT_STATE state{};
      if (readXInputController(pedalSlot.load(), state) == ERROR_SUCCESS) {
        right = state.Gamepad.bRightTrigger;
        left = state.Gamepad.bLeftTrigger;
      }
    } else if (uniqueDevice) {
      const auto pedals = nativePedals.load();
      if (pedals && std::uint32_t(pedals) == format.vidpid) {
        right = std::uint8_t(pedals >> 40);
        left = std::uint8_t(pedals >> 32);
      }
    }
  }
  const auto pcfg = requestedPedalConfig(pedalConfig.load(), format.xinput, format.vidpid);
  const auto shapedRight = shapedPedal(right, pcfg.throttleCurve, pcfg.triggerDeadzone, 1000);
  const auto shapedLeft = shapedPedal(left, pcfg.brakeCurve, pcfg.triggerDeadzone, pcfg.brakeCap);
  const auto throttle = pedalAxis(shapedRight, pedalMinimum, pedalMaximum, false);
  const auto brake = pedalAxis(shapedLeft, pedalMinimum, pedalMaximum, false);
  auto *base = static_cast<unsigned char *>(data);
  std::memcpy(base + pedalOffsets[0], &throttle, sizeof(throttle));
  std::memcpy(base + pedalOffsets[1], &brake, sizeof(brake));
  sample.splitPedals = true;
  sample.throttle = float(throttle - pedalMinimum) / (pedalMaximum - pedalMinimum);
  sample.brake = float(brake - pedalMinimum) / (pedalMaximum - pedalMinimum);
}

HRESULT STDMETHODCALLTYPE stateHook(void *obj, DWORD size, void *data) {
  DeviceHooks hooks;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> l(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end())
      hooks = found->second;
  }
  if (!hooks.state || hooks.state == stateHook)
    return DIERR_GENERIC;
  auto hr = hooks.state(obj, size, data);
  const auto rangeGetter = hooks.getProperty ? hooks.getProperty
      : (table[5] != (void *)getPropertyHook ? reinterpret_cast<GetProperty>(table[5]) : nullptr);
  const bool axes = captureRaceAxes.load();
  const bool buttons = captureButtons.load();
  const auto quick = captureQuickInput.load();
  const bool observe = monitorInput.load();
#ifdef LFSPAD_DEV_DIAGNOSTICS
  const unsigned testPov = diagnosticDrivingPov.load();
#else
  constexpr unsigned testPov = 0xffffffff;
#endif
  const auto steer = steeringAssist.load();
  const auto dzReq = steeringDeadzone.load();
  const auto secReq = secondaryLayerButtons.load();
  const auto tapReq = tapReplayButtons.load();
  if (SUCCEEDED(hr) && data) {
    std::unique_lock<std::mutex> lock(hooksMutex);
    auto gamepad = gamepads.find(obj);
    if (gamepad == gamepads.end())
      return hr;
    auto *formatPtr = &gamepad->second;
    if (!supportedGamepad(*formatPtr))
      return hr;
    auto response = requestedSteering(steer, formatPtr->xinput, formatPtr->vidpid);
    response.deadzone = requestedSteeringDeadzone(dzReq, formatPtr->xinput, formatPtr->vidpid);
    if (!(axes || buttons || quick || observe || formatPtr->splitPedals || testPov < 36000 ||
          response.active() || secReq || tapReq)) {
      for (auto &control : formatPtr->controls)
        control.hasLastValue = false;
      return hr;
    }
    if ((observe || axes || response.active() ||
         (quick & (rightStickMask | triggerAxisMask | leftStickMask))) &&
        !formatPtr->rangesKnown && formatPtr->size == size && !formatPtr->controls.empty()) {
      if (!ensureAxisRanges(obj, rangeGetter, lock))
        return hr;
      gamepad = gamepads.find(obj);
      if (gamepad == gamepads.end() || !supportedGamepad(gamepad->second))
        return hr;
      formatPtr = &gamepad->second;
      response = requestedSteering(steer, formatPtr->xinput, formatPtr->vidpid);
      response.deadzone = requestedSteeringDeadzone(dzReq, formatPtr->xinput, formatPtr->vidpid);
    }
    auto &format = *formatPtr;
    unsigned tapDiMask = 0;
    unsigned tapPov = 0xffffffff;
    if (tapReq && !axes && !buttons) {
      const std::uint32_t tapMask = requestedVirtualButtons(tapReq, format.xinput, format.vidpid);
      static constexpr unsigned tapDiBits[8]{
          1u << 0, 1u << 1, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 8, 1u << 9};
      for (int i = 0; i < 8; ++i)
        if (tapMask & (1u << i))
          tapDiMask |= tapDiBits[i];
      static constexpr unsigned povAngles[4]{0u, 18000u, 27000u, 9000u};
      for (int d = 0; d < 4; ++d)
        if (tapMask & (1u << (8 + d))) {
          tapPov = povAngles[d];
          break;
        }
    }
    if (format.size == size && !format.controls.empty()) {
      DrivingInputSample sample;
      if (observe) {
        sample.tick = GetTickCount64();
        sample.buttonsFiltered = axes || buttons;
        sample.axesFiltered = axes;
      }
      for (auto &control : format.controls) {
        auto dest = static_cast<unsigned char *>(data) + control.offset;
        const bool filtered = filterControl(control, buttons, axes, quick);
        if (control.kind == ControlKind::Button) {
          const auto mask = std::uint16_t(control.quickMask);
          if (observe && mask) {
            sample.buttonsAvailable |= mask;
            if (filtered && (*dest & 0x80))
              sample.buttonsSuppressed |= mask;
          }
          if (filtered)
            *dest = 0;
          else if (!axes && !buttons && (control.quickMask & tapDiMask))
            *dest = 0x80;
          if (observe && (*dest & 0x80))
            sample.buttonsDown |= mask;
        } else {
          const bool steerRange =
              !filtered && control.meterAxis == MeterAxis::Steering && control.rangeAvailable;
          if (steerRange && observe) {
            LONG value = 0;
            std::memcpy(&value, dest, sizeof(value));
            sample.rawSteering = axisFraction(value, control.minimum, control.maximum);
          }
          if (filtered) {
            const bool holdLast = shouldHoldFilteredAxis(
                control.kind == ControlKind::CenteredAxis, axes, control.quickMask, quick);
            if (axes && control.kind == ControlKind::CenteredAxis)
              control.hasLastValue = false;
            const DWORD replacement =
                holdLast && control.hasLastValue ? control.lastValue : control.neutral;
            std::memcpy(dest, &replacement, sizeof(replacement));
          } else {
            if (control.kind == ControlKind::CenteredAxis) {
              std::memcpy(&control.lastValue, dest, sizeof(control.lastValue));
              control.hasLastValue = true;
            }
            applySteeringResponse(dest, control, response);
          }
          if (control.kind == ControlKind::Pov &&
              control.offset == offsetof(DIJOYSTATE2, rgdwPOV)) {
            if (testPov < 36000)
              std::memcpy(dest, &testPov, sizeof(testPov));
            else if (!filtered && !axes && !buttons && tapPov < 36000)
              std::memcpy(dest, &tapPov, sizeof(tapPov));
          }
          if (!observe)
            continue;
          if (control.kind == ControlKind::Pov && !sample.povAvailable) {
            sample.povAvailable = true;
            std::memcpy(&sample.pov, dest, sizeof(sample.pov));
          }
          if (control.meterAxis != MeterAxis::None && control.rangeAvailable) {
            LONG value;
            std::memcpy(&value, dest, sizeof(value));
            const float normalized =
                axisFraction(value, control.minimum, control.maximum);
            if (control.meterAxis == MeterAxis::Steering) {
              sample.steering = normalized;
              sample.steeringAvailable = true;
            } else {
              sample.triggers = normalized;
              sample.triggersAvailable = true;
            }
          }
        }
      }
      if (format.splitPedals && format.size >= pedalOffsets[1] + sizeof(LONG))
        writePedals(format, data, axes || (quick & triggerAxisMask), sample);
      if (secReq && !axes && !buttons &&
          format.size >= offsetof(DIJOYSTATE2, rgbButtons) + 32) {
        const std::uint32_t mask = requestedVirtualButtons(secReq, format.xinput, format.vidpid);
        const DWORD base =
            format.shiftButtonBase ? format.shiftButtonBase : format.nativeButtonCount;
        if (mask && base > 0 && base <= 100 &&
            offsetof(DIJOYSTATE2, rgbButtons) + base + totalVirtualButtonCount <= format.size) {
          auto *bytes = static_cast<unsigned char *>(data);
          for (DWORD i = 0; i < totalVirtualButtonCount; ++i)
            if (mask & (1u << i))
              bytes[offsetof(DIJOYSTATE2, rgbButtons) + base + i] = 0x80;
        }
      }
      if (observe)
        format.sample = sample;
      if (axes && !format.gateLogged) {
        log("DirectInput axes, buttons and POV neutralized "
            "(%lu-byte state)",
            size);
        format.gateLogged = true;
      }
    }
  }
  return hr;
}

HRESULT STDMETHODCALLTYPE dataHook(void *obj, DWORD size, void *data,
                                   DWORD *count, DWORD flags) {
  DeviceHooks hooks;
  auto table = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> l(hooksMutex);
    const auto found = deviceHooks.find(table);
    if (found != deviceHooks.end())
      hooks = found->second;
  }
  if (!hooks.data || hooks.data == dataHook)
    return DIERR_GENERIC;
  auto hr = hooks.data(obj, size, data, count, flags);
  const auto rangeGetter = hooks.getProperty ? hooks.getProperty
      : (table[5] != (void *)getPropertyHook ? reinterpret_cast<GetProperty>(table[5]) : nullptr);
  const bool axes = captureRaceAxes.load();
  const bool buttons = captureButtons.load();
  const auto quick = captureQuickInput.load();
  const auto steer = steeringAssist.load();
  const auto dzReq = steeringDeadzone.load();
  if (SUCCEEDED(hr) && (axes || buttons || quick || steer || dzReq) && count && data &&
      (size == sizeof(DIDEVICEOBJECTDATA) ||
       size == sizeof(DIDEVICEOBJECTDATA_DX3))) {
    std::unique_lock<std::mutex> lock(hooksMutex);
    auto gamepad = gamepads.find(obj);
    if (gamepad == gamepads.end() || !supportedGamepad(gamepad->second))
      return hr;
    if (axes) {
      *count = 0;
      return hr;
    }
    auto *formatPtr = &gamepad->second;
    auto response = requestedSteering(steer, formatPtr->xinput, formatPtr->vidpid);
    response.deadzone = requestedSteeringDeadzone(dzReq, formatPtr->xinput, formatPtr->vidpid);
    if (!buttons && !quick && !response.active())
      return hr;
    if (response.active() && !formatPtr->rangesKnown) {
      if (!ensureAxisRanges(obj, rangeGetter, lock))
        return hr;
      gamepad = gamepads.find(obj);
      if (gamepad == gamepads.end() || !supportedGamepad(gamepad->second))
        return hr;
      formatPtr = &gamepad->second;
      response = requestedSteering(steer, formatPtr->xinput, formatPtr->vidpid);
      response.deadzone = requestedSteeringDeadzone(dzReq, formatPtr->xinput, formatPtr->vidpid);
    }
    auto &format = *formatPtr;
    auto events = static_cast<unsigned char *>(data);
    const auto &controls = format.controls;
    DWORD out = 0;
    for (DWORD i = 0; i < *count; ++i) {
      DWORD offset;
      std::memcpy(&offset, events + i * size, sizeof(offset));
      const bool captured = std::any_of(controls.begin(), controls.end(),
          [=](const Control &control) {
            return control.offset == offset && filterControl(control, buttons, axes, quick);
          });
      if (captured)
        continue;
      if (out != i)
        std::memcpy(events + out * size, events + i * size, size);
      if (response.active()) {
        const auto steering = std::find_if(controls.begin(), controls.end(),
            [=](const Control &control) {
              return control.offset == offset && control.meterAxis == MeterAxis::Steering;
            });
        if (steering != controls.end()) {
          auto *dest = events + out * size + offsetof(DIDEVICEOBJECTDATA, dwData);
          applySteeringResponse(dest, *steering, response);
        }
      }
      ++out;
    }
    *count = out;
  }
  return hr;
}

HRESULT STDMETHODCALLTYPE createHook(void *obj, REFGUID guid, void **out,
                                     IUnknown *outer) {
  InputHooks hooks;
  auto inTable = *reinterpret_cast<void ***>(obj);
  {
    std::lock_guard<std::mutex> l(hooksMutex);
    const auto found = inputHooks.find(inTable);
    if (found != inputHooks.end())
      hooks = found->second;
  }
  if (!hooks.create || hooks.create == createHook)
    return DIERR_GENERIC;
  HRESULT hr = hooks.create(obj, guid, out, outer);
  if (SUCCEEDED(hr) && out && *out) {
    std::lock_guard<std::mutex> l(hooksMutex);
    gamepads.erase(*out);
  }
  if (SUCCEEDED(hr) && out && *out && guid != GUID_SysMouse &&
      guid != GUID_SysKeyboard) {
    auto dev = (IDirectInputDevice8W *)*out;
    DIPROPGUIDANDPATH p{};
    p.diph = {sizeof(p), sizeof(DIPROPHEADER), 0, DIPH_DEVICE};
    bool xinput = SUCCEEDED(dev->GetProperty(DIPROP_GUIDANDPATH, &p.diph)) &&
                  (std::wcsstr(p.wszPath, L"IG_") || std::wcsstr(p.wszPath, L"ig_"));
    DIPROPDWORD vid{};
    vid.diph = {sizeof(vid), sizeof(DIPROPHEADER), 0, DIPH_DEVICE};
    // Fallback for XInput drivers that omit the IG_ path marker.
    const bool hasId = SUCCEEDED(dev->GetProperty(DIPROP_VIDPID, &vid.diph));
    xinput |= hasId && vid.dwData == 0xC21F046D;
    DIDEVCAPS caps{};
    caps.dwSize = sizeof(caps);
    const bool hasCaps = SUCCEEDED(dev->GetCapabilities(&caps));
    if (!xinput && hasId && vid.dwData && !isMappedNativeDevice(vid.dwData))
      updateNativeControllers(0.0);
    auto table = *reinterpret_cast<void ***>(*out);
    std::lock_guard<std::mutex> l(hooksMutex);
    gamepads.erase(*out);
    if (xinput || (hasId && vid.dwData)) {
      auto &format = gamepads[*out];
      format.device = guid;
      format.xinput = xinput;
      format.vidpid = hasId ? vid.dwData : 0;
      if (hasCaps && caps.dwButtons > 0 && caps.dwButtons <= 100)
        format.nativeButtonCount = caps.dwButtons;
    }
    auto &deviceEntry = deviceHooks[table];
    bool hooked = false;
    hooked |= hookVtableSlot(table + 9, stateHook, deviceEntry.state, patchSlot);
    hooked |= hookVtableSlot(table + 10, dataHook, deviceEntry.data, patchSlot);
    hooked |= hookVtableSlot(table + 11, formatHook, deviceEntry.format, patchSlot);
    hooked |= hookVtableSlot(table + 6, propertyHook, deviceEntry.property, patchSlot);
    hooked |= hookVtableSlot(table + 3, getCapabilitiesHook, deviceEntry.capabilities, patchSlot);
    hooked |= hookVtableSlot(table + 2, releaseDeviceHook, deviceEntry.release, patchSlot);
    hooked |= hookVtableSlot(table + 7, acquireHook, deviceEntry.acquire, patchSlot);
    hooked |= hookVtableSlot(table + 13, setCooperativeLevelHook, deviceEntry.setCoop, patchSlot);
    if (hooks.ansi) {
      hooked |= hookVtableSlot(table + 4, enumObjectsHook, deviceEntry.enumerate, patchSlot);
      hooked |= hookVtableSlot(table + 5, getPropertyHook, deviceEntry.getProperty, patchSlot);
    }
    if (hooked)
      log("DirectInput device routed through LfsPad (XInput=%d)", xinput);
    else if (xinput || (hasId && vid.dwData))
      log("DirectInput device refreshed through LfsPad (XInput=%d)", xinput);
  }
  return hr;
}
} // namespace

DrivingInputSample drivingInputSample(ULONGLONG since) {
  std::lock_guard<std::mutex> lock(hooksMutex);
  const auto now = GetTickCount64();
  DrivingInputSample result;
  const GUID *device = nullptr;
  for (const auto &entry : gamepads) {
    const auto &format = entry.second;
    const auto &sample = format.sample;
    if (!sample.tick || sample.tick < since || now - sample.tick > 500)
      continue;
    if (device && !IsEqualGUID(*device, format.device)) {
      result = {};
      result.ambiguous = true;
      break;
    }
    device = &format.device;
    // Both RFS and LFS can open the same physical device. Prefer the most
    // recent reading with a known steering axis over treating it as two pads.
    if (!result.tick || (sample.steeringAvailable != result.steeringAvailable
                             ? sample.steeringAvailable : sample.tick >= result.tick))
      result = sample;
  }
  return result;
}

HRESULT WINAPI directInputCreateHook(HINSTANCE instance, DWORD version, REFIID iid,
                                     void **out, IUnknown *outer) {
  const HRESULT hr = directInputCreateOriginal(instance, version, iid, out, outer);
  (void)activeBuildProfile();
  static const bool graphics = [] {
    installGraphicsHook();
    return true;
  }();
  (void)graphics;
  if (SUCCEEDED(hr) && out && *out) {
    auto table = *reinterpret_cast<void ***>(*out);
    std::lock_guard<std::mutex> lock(hooksMutex);
    auto &entry = inputHooks[table];
    entry.ansi |= IsEqualGUID(iid, IID_IDirectInput8A) != 0;
    hookVtableSlot(table + 3, createHook, entry.create, patchSlot);
  }
  return hr;
}
} // namespace pad
