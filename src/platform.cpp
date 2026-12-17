#include "runtime.hpp"
#include "dinput_hook.hpp"
#include "core.hpp"
#include "lfs_scanner.hpp"
#include <bcrypt.h>
#include <cstdarg>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <mutex>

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

bool patchSlot(void **slot, void *value, void **old) {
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
static std::mutex graphicsHookMutex;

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

void installGraphicsHook() {
  {
    std::lock_guard<std::mutex> lock(graphicsHookMutex);
    if (graphicsInstalled)
      return;
  }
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
    std::lock_guard<std::mutex> lock(graphicsHookMutex);
    if (!graphicsInstalled) {
      auto table = *reinterpret_cast<void ***>(swap);
      const bool p = hookVtableSlot(table + 8, presentHook, presentOriginal, patchSlot);
      const bool r = hookVtableSlot(table + 13, resizeHook, resizeOriginal, patchSlot);
      graphicsInstalled = presentOriginal && resizeOriginal;
      log("D3D11 Present/Resize hooks: %d/%d", p, r);
    }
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

using Factory = HRESULT(WINAPI *)(REFIID, void **);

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
        patchSlot((void **)&addresses->u1.Function, (void *)processHook,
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
          observedSend = patchSlot(slot, reinterpret_cast<void *>(outSimSendConnected),
                                   reinterpret_cast<void **>(&sendOriginal));
        else if (ordinal == 20)
          observedSendTo = patchSlot(slot, reinterpret_cast<void *>(outSimSend),
                                     reinterpret_cast<void **>(&sendToOriginal));
      } else {
        auto name = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData);
        const auto importName = reinterpret_cast<const char *>(name->Name);
        if (std::strcmp(importName, "send") == 0)
          observedSend = patchSlot(slot, reinterpret_cast<void *>(outSimSendConnected),
                                   reinterpret_cast<void **>(&sendOriginal));
        else if (std::strcmp(importName, "sendto") == 0)
          observedSendTo = patchSlot(slot, reinterpret_cast<void *>(outSimSend),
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
  if (SUCCEEDED(hr) && out && *out) {
    std::lock_guard<std::mutex> lock(graphicsHookMutex);
    if (!graphicsInstalled) {
      auto t = *reinterpret_cast<void ***>(*out);
      const bool p = hookVtableSlot(t + 8, presentHook, presentOriginal, patchSlot);
      const bool r = hookVtableSlot(t + 13, resizeHook, resizeOriginal, patchSlot);
      graphicsInstalled = presentOriginal && resizeOriginal;
      log("Game swapchain hooks: %d/%d", p, r);
    }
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
  static std::mutex factoryHookMutex;
  {
    std::lock_guard<std::mutex> lock(factoryHookMutex);
    auto t = *reinterpret_cast<void ***>(factory1);
    hookVtableSlot(t + 10, swapHook, swapOriginal, patchSlot);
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
        patchSlot(slot, reinterpret_cast<void *>(localInSimBind),
                  reinterpret_cast<void **>(&bindOriginal));
        break;
      }
      if (dinput && !ordinal) {
        auto name = reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names->u1.AddressOfData);
        if (std::strcmp(reinterpret_cast<const char *>(name->Name), "DirectInput8Create") == 0) {
          patchSlot(slot, reinterpret_cast<void *>(directInputCreateHook),
                    reinterpret_cast<void **>(&directInputCreateOriginal));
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
