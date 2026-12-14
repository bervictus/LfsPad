#include "core.hpp"
#include "controller_axes.hpp"
#include "lfs_scanner.hpp"
#include "runtime.hpp"
#include <bcrypt.h>
#include <cstddef>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <dinput.h>
#include <map>
#include <mutex>
#include <vector>
#include <xinput.h>

namespace pad {
HMODULE self = nullptr;
std::atomic<bool> captureButtons{false};
std::atomic<bool> captureRaceAxes{false};
#ifdef LFSPAD_DEV_DIAGNOSTICS
std::atomic<unsigned> diagnosticDrivingPov{0xffffffff};
#endif
std::atomic<unsigned> captureQuickInput{0};
std::atomic<bool> monitorInput{false};
std::atomic<int> pedalSlot{-1};
std::atomic<std::uint64_t> nativePedals{0};
std::atomic<std::uint64_t> steeringAssist{0};
std::atomic<std::uint64_t> steeringDeadzone{0};
std::atomic<std::uint64_t> pedalConfig{0};
std::atomic<std::uint64_t> secondaryLayerButtons{0};
std::atomic<std::uint64_t> tapReplayButtons{0};
std::atomic<bool> stopping{false};
std::wstring path(const wchar_t *name) {
  wchar_t p[32768];
  const DWORD length = GetModuleFileNameW(self, p, _countof(p));
  if (!length || length >= _countof(p))
    return {};
  std::wstring s(p, length);
  return s.substr(0, s.find_last_of(L"\\/") + 1) + name;
}
static std::mutex logMutex;

void log(const char *fmt, ...) {
  std::lock_guard<std::mutex> lock(logMutex);
  const auto logPath = path(L"LfsPad.log");
  if (logPath.empty())
    return;
  static unsigned logWriteCount = 0;
  if ((logWriteCount++ & 63u) == 0) {
    WIN32_FILE_ATTRIBUTE_DATA info{};
    constexpr DWORD maxLogBytes = 512 * 1024;
    if (GetFileAttributesExW(logPath.c_str(), GetFileExInfoStandard, &info) &&
        !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
        (info.nFileSizeHigh || info.nFileSizeLow >= maxLogBytes)) {
      const auto prevPath = path(L"LfsPad.previous.log");
      if (!prevPath.empty()) {
        const DWORD prevAttrs = GetFileAttributesW(prevPath.c_str());
        if (prevAttrs == INVALID_FILE_ATTRIBUTES ||
            !(prevAttrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
          MoveFileExW(logPath.c_str(), prevPath.c_str(), MOVEFILE_REPLACE_EXISTING);
        }
      }
    }
  }
  const HANDLE file = CreateFileW(
      logPath.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
      nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return;
  BY_HANDLE_FILE_INFORMATION fileInfo{};
  if (!GetFileInformationByHandle(file, &fileInfo) ||
      (fileInfo.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
    CloseHandle(file);
    return;
  }
  char buffer[1024];
  const int prefixLen = std::snprintf(buffer, sizeof(buffer), "[%llu] ",
                                      static_cast<unsigned long long>(GetTickCount64()));
  if (prefixLen <= 0 || std::size_t(prefixLen) >= sizeof(buffer) - 1) {
    CloseHandle(file);
    return;
  }
  std::size_t total = std::size_t(prefixLen);
  va_list a;
  va_start(a, fmt);
  const int msgLen = std::vsnprintf(buffer + total, sizeof(buffer) - total - 1, fmt, a);
  va_end(a);
  if (msgLen > 0)
    total += std::min<std::size_t>(std::size_t(msgLen), sizeof(buffer) - total - 2);
  buffer[total++] = '\n';
  DWORD written = 0;
  WriteFile(file, buffer, DWORD(total), &written, nullptr);
  CloseHandle(file);
}
static const LfsBuildProfile *detectBuildProfile() {
  wchar_t exe[32768];
  const DWORD length = GetModuleFileNameW(nullptr, exe, _countof(exe));
  if (!length || length >= _countof(exe))
    return nullptr;
  FILE *f = _wfopen(exe, L"rb");
  if (!f)
    return nullptr;
  BCRYPT_ALG_HANDLE alg = nullptr;
  BCRYPT_HASH_HANDLE hash = nullptr;
  std::array<unsigned char, 32> digest{};
  bool ok = BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr,
                                        0) >= 0;
  if (ok)
    ok = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) >= 0;
  unsigned char b[16384];
  size_t n;
  while (ok && (n = std::fread(b, 1, sizeof(b), f)))
    ok = BCryptHashData(hash, b, (ULONG)n, 0) >= 0;
  if (std::ferror(f))
    ok = false;
  std::fclose(f);
  if (ok)
    ok = BCryptFinishHash(hash, digest.data(), ULONG(digest.size()), 0) >= 0;
  if (hash)
    BCryptDestroyHash(hash);
  if (alg)
    BCryptCloseAlgorithmProvider(alg, 0);
  const LfsBuildProfile *profile = ok ? findLfsProfile(digest) : nullptr;
  if (profile) {
    log("LFS build validation: PASS (%s)", profile->version);
    return profile;
  }
  static LfsBuildProfile aobProfile{};
  const auto *mod = reinterpret_cast<const unsigned char *>(GetModuleHandleW(nullptr));
  MEMORY_BASIC_INFORMATION mbi{};
  if (mod && VirtualQuery(mod, &mbi, sizeof(mbi)) && mbi.RegionSize >= 0x200 &&
      readLe16(mod) == 0x5A4D) {
    const std::uint32_t peOff = readLe32(mod + 0x3C);
    if (peOff >= 0x40 && peOff <= mbi.RegionSize - 0xF8 &&
        readLe32(mod + peOff) == 0x00004550 &&
        readLe16(mod + peOff + 24) == 0x010B) {
      const std::size_t sizeOfImage = readLe32(mod + peOff + 24 + 56);
      std::uintptr_t textRva = 0, headerBase = 0;
      std::size_t textSize = 0;
      MEMORY_BASIC_INFORMATION textMbi{};
      if (sizeOfImage >= 0x1000 && sizeOfImage <= 0x10000000 &&
          peOff + 24 + readLe16(mod + peOff + 20) +
                  std::size_t(readLe16(mod + peOff + 6)) * 40 <= mbi.RegionSize &&
          findPeTextSection(mod, sizeOfImage, textRva, textSize, headerBase) &&
          VirtualQuery(mod + textRva, &textMbi, sizeof(textMbi)) &&
          textMbi.State == MEM_COMMIT &&
          !(textMbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) &&
          textRva + textSize <= reinterpret_cast<std::uintptr_t>(textMbi.BaseAddress) +
                                    textMbi.RegionSize - reinterpret_cast<std::uintptr_t>(mod) &&
          discoverLfsProfileFromImage(mod, sizeOfImage, reinterpret_cast<std::uintptr_t>(mod),
                                      aobProfile)) {
        log("LFS build validation: AoB FALLBACK (optionsRender=0x%zx buttonCount=0x%zx modal=0x%zx exitFlag=0x%zx raceMenu=0x%zx mainMenu=0x%zx)",
            aobProfile.optionsRender, aobProfile.buttonCount, aobProfile.modal,
            aobProfile.exitFlag, aobProfile.raceMenuCallback, aobProfile.mainMenuCallback);
        return &aobProfile;
      }
    }
  }
  log("LFS build validation: UNSUPPORTED - native menu disabled, driving features active");
  return nullptr;
}
const LfsBuildProfile *activeBuildProfile() {
  static const LfsBuildProfile *const profile = detectBuildProfile();
  return profile;
}

static bool patch(void **slot, void *value, void **old) {
  static std::mutex patchMutex;
  std::lock_guard<std::mutex> lock(patchMutex);
  DWORD prot;
  if (!VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &prot))
    return false;
  const auto previous = InterlockedCompareExchangePointer(slot, nullptr, nullptr);
  if (previous != value) {
    // Publish the original before another thread can enter the new hook.
    *old = previous;
    InterlockedExchangePointer(slot, value);
  }
  VirtualProtect(slot, sizeof(void *), prot, &prot);
  return true;
}
using Present = HRESULT(STDMETHODCALLTYPE *)(IDXGISwapChain *, UINT, UINT);
using Resize = HRESULT(STDMETHODCALLTYPE *)(IDXGISwapChain *, UINT, UINT, UINT,
                                            DXGI_FORMAT, UINT);
static Present presentOriginal = nullptr;
static Resize resizeOriginal = nullptr;
static bool graphicsInstalled = false;
static HRESULT STDMETHODCALLTYPE presentHook(IDXGISwapChain *s, UINT sync,
                                             UINT flags) {
  if (!stopping.load() && !(flags & DXGI_PRESENT_TEST))
    frame(s);
  return presentOriginal(s, sync, flags);
}
static HRESULT STDMETHODCALLTYPE resizeHook(IDXGISwapChain *s, UINT n, UINT w,
                                            UINT h, DXGI_FORMAT format,
                                            UINT flags) {
  releaseTarget();
  return resizeOriginal(s, n, w, h, format, flags);
}
static void installGraphicsHook() {
  if (graphicsInstalled)
    return;
  WNDCLASSW cls{};
  cls.lpfnWndProc = DefWindowProcW;
  cls.hInstance = self;
  cls.lpszClassName = L"LfsPadPrivateBootstrap";
  RegisterClassW(&cls);
  HWND w = CreateWindowW(cls.lpszClassName, L"", WS_POPUP, 0, 0, 16, 16,
                         nullptr, nullptr, self, nullptr);
  DXGI_SWAP_CHAIN_DESC desc{};
  desc.BufferCount = 1;
  desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
  desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
  desc.OutputWindow = w;
  desc.SampleDesc.Count = 1;
  desc.Windowed = TRUE;
  desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
  IDXGISwapChain *swap = nullptr;
  ID3D11Device *dev = nullptr;
  ID3D11DeviceContext *context = nullptr;
  HRESULT hr = D3D11CreateDeviceAndSwapChain(
      nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
      D3D11_SDK_VERSION, &desc, &swap, &dev, nullptr, &context);
  if (SUCCEEDED(hr)) {
    auto table = *reinterpret_cast<void ***>(swap);
    bool p = patch(table + 8, (void *)presentHook, (void **)&presentOriginal);
    bool r = patch(table + 13, (void *)resizeHook, (void **)&resizeOriginal);
    graphicsInstalled = p && r;
    log("D3D11 Present/Resize hooks: %d/%d", p, r);
  } else
    log("D3D11 bootstrap failed: %08lx", (unsigned long)hr);
  if (context)
    context->Release();
  if (dev)
    dev->Release();
  if (swap)
    swap->Release();
  if (w)
    DestroyWindow(w);
  UnregisterClassW(cls.lpszClassName, self);
}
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
struct DeviceHooks {
  GetState state = nullptr;
  GetData data = nullptr;
  SetFormat format = nullptr;
  SetProperty property = nullptr;
  GetProperty getProperty = nullptr;
  GetCapabilities capabilities = nullptr;
  EnumObjects enumerate = nullptr;
  ReleaseDevice release = nullptr;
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
  DrivingInputSample sample;
};
static std::map<void **, DeviceHooks> deviceHooks;
static std::map<void **, InputHooks> inputHooks;
static std::map<void *, GamepadFormat> gamepads;
static std::mutex hooksMutex;
static constexpr std::array<DWORD, 2> pedalOffsets{
    offsetof(DIJOYSTATE2, rglSlider), offsetof(DIJOYSTATE2, rglSlider) + sizeof(LONG)};
static constexpr DWORD pedalObject = DIDFT_ABSAXIS | DIDFT_MAKEINSTANCE(0x7ffe);
static constexpr LONG pedalMinimum = 0, pedalMaximum = 65535;

static bool supportedGamepad(const GamepadFormat &format) {
  return format.xinput || isMappedNativeDevice(format.vidpid);
}

static bool hasPedalOffsets(const DIDATAFORMAT &format) {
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
static BOOL CALLBACK enumObjectProbe(const DIDEVICEOBJECTINSTANCEA *item, void *context) {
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
static HRESULT STDMETHODCALLTYPE getCapabilitiesHook(void *obj, LPDIDEVCAPS caps) {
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
static HRESULT STDMETHODCALLTYPE enumObjectsHook(void *obj, LPDIENUMDEVICEOBJECTSCALLBACKA callback,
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
static HRESULT STDMETHODCALLTYPE getPropertyHook(void *obj, REFGUID property,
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
static ULONG STDMETHODCALLTYPE releaseDeviceHook(void *obj) {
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

static bool isAxis(ControlKind kind) {
  return kind == ControlKind::CenteredAxis || kind == ControlKind::ZeroAxis;
}
static bool filterControl(const Control &control, bool buttons, bool axes,
                          unsigned quick) {
  return axes || (buttons && !isAxis(control.kind)) || (control.quickMask & quick);
}

static GamepadFormat describeFormat(const DIDATAFORMAT &format, const GamepadFormat &device) {
  GamepadFormat result;
  result.size = format.dwDataSize;
  result.nativeButtonCount = device.nativeButtonCount;
  result.shiftButtonBase = device.shiftButtonBase;
  result.device = device.device;
  result.vidpid = device.vidpid;
  result.xinput = device.xinput;
  result.splitPedals = device.splitPedals;
  result.virtualShiftLogged = device.virtualShiftLogged;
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

static HRESULT STDMETHODCALLTYPE formatHook(void *obj, LPCDIDATAFORMAT format) {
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
      gamepad->second = std::move(description);
      log("DirectInput gamepad format: %lu bytes, %zu controls",
          format->dwDataSize, gamepad->second.controls.size());
    }
  }
  return hr;
}

static HRESULT STDMETHODCALLTYPE propertyHook(void *obj, REFGUID property,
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

static bool ensureAxisRanges(void *obj, GetProperty getProperty,
                             std::unique_lock<std::mutex> &lock) {
  auto it = gamepads.find(obj);
  if (it == gamepads.end())
    return false;
  if (it->second.rangesKnown)
    return true;
  if (!getProperty) {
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
    it->second.controls = std::move(controlsCopy);
    it->second.rangesKnown = true;
  }
  return true;
}

static void applySteeringResponse(unsigned char *value, const Control &control,
                                  SteeringResponse response) {
  if (!response.active() || control.meterAxis != MeterAxis::Steering ||
      !control.rangeAvailable)
    return;
  LONG axis;
  std::memcpy(&axis, value, sizeof(axis));
  axis = curvedSteering(axis, control.minimum, control.maximum, response);
  std::memcpy(value, &axis, sizeof(axis));
}

static void writePedals(const GamepadFormat &format, void *data, bool suppressed,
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

static HRESULT STDMETHODCALLTYPE stateHook(void *obj, DWORD size, void *data) {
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
          response.active() || secReq || tapReq))
      return hr;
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
      for (const auto &control : format.controls) {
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
          if (filtered)
            std::memcpy(dest, &control.neutral, sizeof(control.neutral));
          else
            applySteeringResponse(dest, control, response);
          if (control.kind == ControlKind::Pov &&
              control.offset == offsetof(DIJOYSTATE2, rgdwPOV)) {
            if (testPov < 36000)
              std::memcpy(dest, &testPov, sizeof(testPov));
            else if (!axes && !buttons && tapPov < 36000)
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
      if (format.splitPedals)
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
static HRESULT STDMETHODCALLTYPE dataHook(void *obj, DWORD size, void *data,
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
static HRESULT STDMETHODCALLTYPE createHook(void *obj, REFGUID guid, void **out,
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
                  std::wcsstr(p.wszPath, L"IG_");
    DIPROPDWORD vid{};
    vid.diph = {sizeof(vid), sizeof(DIPROPHEADER), 0, DIPH_DEVICE};
    // Fallback for XInput drivers that omit the IG_ path marker.
    const bool hasId = SUCCEEDED(dev->GetProperty(DIPROP_VIDPID, &vid.diph));
    xinput |= hasId && vid.dwData == 0xC21F046D;
    DIDEVCAPS caps{};
    caps.dwSize = sizeof(caps);
    const bool hasCaps = SUCCEEDED(dev->GetCapabilities(&caps));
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
    hooked |= hookVtableSlot(table + 9, stateHook, deviceEntry.state, patch);
    hooked |= hookVtableSlot(table + 10, dataHook, deviceEntry.data, patch);
    hooked |= hookVtableSlot(table + 11, formatHook, deviceEntry.format, patch);
    hooked |= hookVtableSlot(table + 6, propertyHook, deviceEntry.property, patch);
    hooked |= hookVtableSlot(table + 3, getCapabilitiesHook, deviceEntry.capabilities, patch);
    hooked |= hookVtableSlot(table + 2, releaseDeviceHook, deviceEntry.release, patch);
    if (hooks.ansi) {
      hooked |= hookVtableSlot(table + 4, enumObjectsHook, deviceEntry.enumerate, patch);
      hooked |= hookVtableSlot(table + 5, getPropertyHook, deviceEntry.getProperty, patch);
    }
    if (hooked)
      log("DirectInput device routed through LfsPad (XInput=%d)", xinput);
    else if (xinput || (hasId && vid.dwData))
      log("DirectInput device refreshed through LfsPad (XInput=%d)", xinput);
  }
  return hr;
}
using Factory = HRESULT(WINAPI *)(REFIID, void **);
using InputFactory = HRESULT(WINAPI *)(HINSTANCE, DWORD, REFIID, void **, IUnknown *);
static InputFactory inputOriginal = nullptr;
static HRESULT WINAPI inputHook(HINSTANCE instance, DWORD version, REFIID iid, void **out,
                                IUnknown *outer) {
  const HRESULT hr = inputOriginal(instance, version, iid, out, outer);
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
    hookVtableSlot(table + 3, createHook, entry.create, patch);
  }
  return hr;
}
static FARPROC systemDxgiProc(const char *name) {
  // Use an absolute system path because the game has loaded this DLL as dxgi.dll.
  static const HMODULE module = loadSystemLibrary(L"dxgi.dll");
  return module && module != self ? GetProcAddress(module, name) : nullptr;
}
using Process = decltype(&CreateProcessA);
static Process processOriginal = nullptr;
static bool automaticHelper(const char *s) {
  if (!s)
    return false;
  for (; *s; ++s)
    if (_strnicmp(s, "LfsAutomatic.exe", 16) == 0)
      return true;
  return false;
}
static BOOL WINAPI processHook(LPCSTR app, LPSTR command,
                               LPSECURITY_ATTRIBUTES processAttributes,
                               LPSECURITY_ATTRIBUTES threadAttributes,
                               BOOL inherit, DWORD flags, LPVOID environment,
                               LPCSTR directory, LPSTARTUPINFOA startup,
                               LPPROCESS_INFORMATION info) {
  // LFS /exec inherits its listening sockets into this persistent helper.
  // The helper needs no parent handles; retaining them prevents the next LFS
  // process from opening InSim. Preserve all other child launch behaviour.
  if (inherit && (automaticHelper(app) || automaticHelper(command))) {
    inherit = FALSE;
    log("LfsAutomatic compatibility: parent handle inheritance disabled");
  }
  return processOriginal(app, command, processAttributes, threadAttributes,
                         inherit, flags, environment, directory, startup, info);
}
static void processCompatibility() {
  auto base = (unsigned char *)GetModuleHandleW(nullptr);
  auto dos = reinterpret_cast<IMAGE_DOS_HEADER *>(base);
  auto nt = reinterpret_cast<IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
  auto rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]
                 .VirtualAddress;
  for (auto imp = (IMAGE_IMPORT_DESCRIPTOR *)(base + rva); imp->Name; ++imp) {
    if (!imp->OriginalFirstThunk)
      continue;
    auto names = (IMAGE_THUNK_DATA *)(base + imp->OriginalFirstThunk);
    auto addresses = (IMAGE_THUNK_DATA *)(base + imp->FirstThunk);
    for (; names->u1.AddressOfData; ++names, ++addresses) {
      if (IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal))
        continue;
      auto name = (IMAGE_IMPORT_BY_NAME *)(base + names->u1.AddressOfData);
      if (std::strcmp((char *)name->Name, "CreateProcessA") == 0) {
        patch((void **)&addresses->u1.Function, (void *)processHook,
              (void **)&processOriginal);
        return;
      }
    }
  }
}

using SendTo = decltype(&sendto);
using Send = decltype(&send);
static SendTo sendToOriginal = nullptr;
static Send sendOriginal = nullptr;
static int WSAAPI outSimSend(SOCKET fd, const char *data, int size, int flags,
                             const sockaddr *destination, int destinationSize) {
  observeOutSim(data, size);
  return sendToOriginal(fd, data, size, flags, destination, destinationSize);
}
static int WSAAPI outSimSendConnected(SOCKET fd, const char *data, int size, int flags) {
  observeOutSim(data, size);
  return sendOriginal(fd, data, size, flags);
}

using Bind = decltype(&bind);
static Bind bindOriginal = nullptr;
static int WSAAPI localInSimBind(SOCKET fd, const sockaddr *address, int size) {
  if (address && size >= int(sizeof(sockaddr_in)) && address->sa_family == AF_INET) {
    const auto &requested = *reinterpret_cast<const sockaddr_in *>(address);
    if (requested.sin_port == htons(inSimPort())) {
      static const bool localOnly = GetPrivateProfileIntW(
          L"General", L"AllowRemoteInSim", 0, path(L"LfsPad.ini").c_str()) != 1;
      if (!localOnly)
        return bindOriginal(fd, address, size);
      auto local = requested;
      local.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
      return bindOriginal(fd, reinterpret_cast<const sockaddr *>(&local), sizeof(local));
    }
  }
  return bindOriginal(fd, address, size);
}

static void installNetworkHooks() {
  auto base = reinterpret_cast<unsigned char *>(GetModuleHandleW(nullptr));
  auto dos = reinterpret_cast<IMAGE_DOS_HEADER *>(base);
  auto nt = reinterpret_cast<IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
  auto rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress;
  if (!rva)
    return;
  for (auto imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR *>(base + rva);
       imp->Name; ++imp) {
    if (_stricmp(reinterpret_cast<char *>(base + imp->Name), "WS2_32.dll") ||
        !imp->OriginalFirstThunk)
      continue;
    auto names = reinterpret_cast<IMAGE_THUNK_DATA *>(base + imp->OriginalFirstThunk);
    auto addresses = reinterpret_cast<IMAGE_THUNK_DATA *>(base + imp->FirstThunk);
    bool observedSend = false, observedSendTo = false;
    for (; names->u1.AddressOfData; ++names, ++addresses) {
      auto slot = reinterpret_cast<void **>(&addresses->u1.Function);
      const bool byOrdinal = IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal);
      if (byOrdinal) {
        const auto ordinal = IMAGE_ORDINAL(names->u1.Ordinal);
        if (ordinal == 19)
          observedSend = patch(slot, reinterpret_cast<void *>(outSimSendConnected),
                               reinterpret_cast<void **>(&sendOriginal));
        else if (ordinal == 20)
          observedSendTo = patch(slot, reinterpret_cast<void *>(outSimSend),
                                 reinterpret_cast<void **>(&sendToOriginal));
      } else {
        auto name = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData);
        const auto importName = reinterpret_cast<const char *>(name->Name);
        if (std::strcmp(importName, "send") == 0)
          observedSend = patch(slot, reinterpret_cast<void *>(outSimSendConnected),
                               reinterpret_cast<void **>(&sendOriginal));
        else if (std::strcmp(importName, "sendto") == 0)
          observedSendTo = patch(slot, reinterpret_cast<void *>(outSimSend),
                                 reinterpret_cast<void **>(&sendToOriginal));
      }
    }
    log("OutSim observer: send=%d sendto=%d", observedSend, observedSendTo);
    return;
  }
}
using CreateSwap = HRESULT(STDMETHODCALLTYPE *)(IDXGIFactory *, IUnknown *,
                                                DXGI_SWAP_CHAIN_DESC *,
                                                IDXGISwapChain **);
static CreateSwap swapOriginal = nullptr;
static HRESULT STDMETHODCALLTYPE swapHook(IDXGIFactory *f, IUnknown *d,
                                          DXGI_SWAP_CHAIN_DESC *desc,
                                          IDXGISwapChain **out) {
  auto hr = swapOriginal(f, d, desc, out);
  if (SUCCEEDED(hr) && out && *out && !graphicsInstalled) {
    auto t = *reinterpret_cast<void ***>(*out);
    bool p = patch(t + 8, (void *)presentHook, (void **)&presentOriginal);
    bool r = patch(t + 13, (void *)resizeHook, (void **)&resizeOriginal);
    graphicsInstalled = p && r;
    log("Game swapchain hooks: %d/%d", p, r);
  }
  return hr;
}
static void hookGameFactory(void *factoryObject) {
  if (!factoryObject)
    return;
  IDXGIFactory1 *factory1 = nullptr;
  if (FAILED(reinterpret_cast<IUnknown *>(factoryObject)
                 ->QueryInterface(__uuidof(IDXGIFactory1),
                                  reinterpret_cast<void **>(&factory1))) ||
      !factory1)
    return;
  (void)activeBuildProfile();
  static std::once_flag networkHooks;
  std::call_once(networkHooks, [] {
    processCompatibility();
    installNetworkHooks();
  });
  {
    std::lock_guard<std::mutex> lock(hooksMutex);
    auto t = *reinterpret_cast<void ***>(factory1);
    if (t[10] != reinterpret_cast<void *>(swapHook))
      patch(t + 10, reinterpret_cast<void *>(swapHook),
            reinterpret_cast<void **>(&swapOriginal));
  }
  factory1->Release();
}
// Only exchange an already resolved import here. All loading, hashing and
// graphics work is deferred until the game calls an import outside the
// Windows loader lock.
static void bootstrap() {
  auto base = reinterpret_cast<unsigned char *>(GetModuleHandleW(nullptr));
  auto dos = reinterpret_cast<IMAGE_DOS_HEADER *>(base);
  auto nt = reinterpret_cast<IMAGE_NT_HEADERS *>(base + dos->e_lfanew);
  const auto rva = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT]
                       .VirtualAddress;
  if (!rva)
    return;
  for (auto imp = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR *>(base + rva);
       imp->Name; ++imp) {
    const auto library = reinterpret_cast<const char *>(base + imp->Name);
    const bool dinput = _stricmp(library, "dinput8.dll") == 0;
    const bool winsock = _stricmp(library, "WS2_32.dll") == 0;
    if ((!dinput && !winsock) || !imp->OriginalFirstThunk)
      continue;
    auto names = reinterpret_cast<IMAGE_THUNK_DATA *>(base + imp->OriginalFirstThunk);
    auto addresses = reinterpret_cast<IMAGE_THUNK_DATA *>(base + imp->FirstThunk);
    for (; names->u1.AddressOfData; ++names, ++addresses) {
      auto slot = reinterpret_cast<void **>(&addresses->u1.Function);
      const bool ordinal = IMAGE_SNAP_BY_ORDINAL(names->u1.Ordinal);
      // LFS can start InSim from the command line before it creates DXGI.
      // Check the executable and INI in the callback, outside the loader lock.
      if (winsock && ((ordinal && IMAGE_ORDINAL(names->u1.Ordinal) == 2) ||
                      (!ordinal && std::strcmp(reinterpret_cast<const char *>(
                          reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(
                              base + names->u1.AddressOfData)->Name), "bind") == 0))) {
        patch(slot, reinterpret_cast<void *>(localInSimBind),
              reinterpret_cast<void **>(&bindOriginal));
        break;
      }
      if (dinput && !ordinal) {
        auto name = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData);
        if (std::strcmp(reinterpret_cast<const char *>(name->Name), "DirectInput8Create") == 0) {
          patch(slot, reinterpret_cast<void *>(inputHook),
                reinterpret_cast<void **>(&inputOriginal));
          break;
        }
      }
    }
  }
}
} // namespace pad
extern "C" HRESULT WINAPI forwardFactory(REFIID iid, void **out) {
  static const auto factory = reinterpret_cast<pad::Factory>(pad::systemDxgiProc("CreateDXGIFactory"));
  return factory ? factory(iid, out) : DXGI_ERROR_UNSUPPORTED;
}
extern "C" HRESULT WINAPI forwardFactory1(REFIID iid, void **out) {
  static const auto factory = reinterpret_cast<pad::Factory>(pad::systemDxgiProc("CreateDXGIFactory1"));
  const HRESULT hr = factory ? factory(iid, out) : DXGI_ERROR_UNSUPPORTED;
  if (SUCCEEDED(hr) && out && *out && IsEqualGUID(iid, __uuidof(IDXGIFactory1)))
    pad::hookGameFactory(*out);
  return hr;
}
extern "C" HRESULT WINAPI forwardFactory2(UINT flags, REFIID iid, void **out) {
  using Fn = HRESULT(WINAPI *)(UINT, REFIID, void **);
  static const auto factory = reinterpret_cast<Fn>(pad::systemDxgiProc("CreateDXGIFactory2"));
  const HRESULT hr = factory ? factory(flags, iid, out) : DXGI_ERROR_UNSUPPORTED;
  if (SUCCEEDED(hr) && out && *out)
    pad::hookGameFactory(*out);
  return hr;
}
extern "C" HRESULT WINAPI forwardAdapterRemoval() {
  using Fn = HRESULT(WINAPI *)();
  static const auto declare = reinterpret_cast<Fn>(pad::systemDxgiProc("DXGIDeclareAdapterRemovalSupport"));
  return declare ? declare() : DXGI_ERROR_UNSUPPORTED;
}
extern "C" HRESULT WINAPI forwardDebugInterface(UINT flags, REFIID iid, void **out) {
  using Fn = HRESULT(WINAPI *)(UINT, REFIID, void **);
  static const auto debug = reinterpret_cast<Fn>(pad::systemDxgiProc("DXGIGetDebugInterface1"));
  return debug ? debug(flags, iid, out) : E_NOINTERFACE;
}
BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void *) {
  if (reason == DLL_PROCESS_ATTACH) {
    pad::self = h;
    DisableThreadLibraryCalls(h);
    pad::bootstrap();
  } else if (reason == DLL_PROCESS_DETACH) {
    pad::stopping.store(true);
    pad::captureButtons.store(false);
    pad::captureRaceAxes.store(false);
    pad::captureQuickInput.store(0);
    pad::monitorInput.store(false);
    pad::pedalSlot.store(-1);
    pad::nativePedals.store(0);
    pad::steeringAssist.store(0);
    pad::steeringDeadzone.store(0);
    pad::pedalConfig.store(0);
    pad::secondaryLayerButtons.store(0);
    pad::tapReplayButtons.store(0);
  }
  return TRUE;
}
