#include "native_options.hpp"
#include "runtime.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>

namespace pad::nativeOptions {
namespace {
struct Window;
using Renderer = Window *(__cdecl *)(Window *);
using Event = void (__cdecl *)(Window *, unsigned, unsigned);
using Close = void (__cdecl *)(Window *);

// LFS attaches one child window to Options at a time and dispatches mouse
// actions through that window's button descriptors.
struct Window {
  Window *parent, *child;
  unsigned char active, codepage, reserved, state;
  const void *theme;
  Renderer render;
  Event key, mouse;
  Close close;
  unsigned stateData, pendingPage;
};
static_assert(sizeof(Window) == 0x28 && offsetof(Window, pendingPage) == 0x24);

constexpr unsigned tabDisplay = 5;
constexpr unsigned tabControls = 7;
constexpr unsigned tabMisc = 9;

unsigned char *base = nullptr;
const LfsBuildProfile *build = nullptr;
bool installed = false;
bool gamepadTabActive = false;
int detectedOptionsLanguage = -1;
std::atomic<int> activeNativeLanguage{int(Language::English)};

Window *activeChild = nullptr;
unsigned activeChildTab = 0;
Renderer origChildRender = nullptr;
Event origChildKey = nullptr;
Close origChildClose = nullptr;
Window *activePaintOwner = nullptr;

struct CachedTab {
  Rect rect{};
  unsigned value = 0;
  unsigned char type = 0, codepage = 0;
  unsigned style = 0;
  char text[96]{};
};
std::array<CachedTab, 16> cachedControlsTabs{};
int cachedControlsTabCount = 0;
bool hasCachedControlsHeader = false;
CachedTab cachedControlsHeader{};
Rect cachedGamepadTabRect{};

std::atomic<unsigned> action{None};
std::atomic<unsigned> inlineAction{InlineNone};

using ButtonText = std::array<char, 160>;
std::array<ButtonText, 192> captions;
std::size_t captionCount = 0;
constexpr std::size_t sliderCapacity = 8;
std::array<float, sliderCapacity> sliderValues{};
std::array<float, sliderCapacity> sliderSynced{};
std::array<bool, sliderCapacity> sliderActive{};

template <typename T> T &data(uintptr_t offset) {
  return *reinterpret_cast<T *>(base + offset);
}
template <typename T> T function(uintptr_t offset) {
  return reinterpret_cast<T>(base + offset);
}
Window *owner() { return reinterpret_cast<Window *>(base + build->optionsWindow); }
bool gameExiting() {
  return build && build->exitFlag && data<unsigned>(build->exitFlag) != 0;
}
bool optionsOpen() {
  return installed && build && data<Window *>(build->optionsRoot) == owner() && owner()->active;
}
bool supportedTab(unsigned tab) {
  return tab == tabDisplay || tab == tabControls || tab == tabMisc;
}

Window *__cdecl childRenderHook(Window *window);
void __cdecl childKeyHook(Window *window, unsigned key, unsigned value);
void __cdecl childCloseHook(Window *window);

void unhookChild() {
  if (activeChild) {
    if (origChildRender && activeChild->render == childRenderHook)
      activeChild->render = origChildRender;
    if (origChildKey && activeChild->key == childKeyHook)
      activeChild->key = origChildKey;
    if (origChildClose && activeChild->close == childCloseHook)
      activeChild->close = origChildClose;
  }
  activeChild = nullptr;
  activeChildTab = 0;
  origChildRender = nullptr;
  origChildKey = nullptr;
  origChildClose = nullptr;
  activePaintOwner = nullptr;
  gamepadTabActive = false;
  cachedControlsTabCount = 0;
  hasCachedControlsHeader = false;
  cachedControlsHeader = {};
  cachedGamepadTabRect = {};
  cachedControlsTabs = {};
}

void hookChild(Window *child, unsigned tab) {
  if (!child || (child == activeChild && tab == activeChildTab))
    return;
  unhookChild();
  if (child->render == childRenderHook)
    return;
  activeChild = child;
  activeChildTab = tab;
  origChildRender = child->render;
  origChildKey = child->key;
  origChildClose = child->close;
  child->render = childRenderHook;
  child->key = childKeyHook;
  child->close = childCloseHook;
}

void __cdecl onButton(Window *window, unsigned, unsigned value) {
  if (window == activeChild && gamepadTabActive && activeChild && activeChild->active)
    action.store(value);
}

void __cdecl onInlineButton(Window *window, unsigned, unsigned value) {
  if (window == activeChild && activeChild && activeChild->active)
    inlineAction.store(value);
}

void __cdecl onSelectGamepadTab(Window *window, unsigned, unsigned) {
  if (window == activeChild && activeChild && activeChild->active &&
      data<unsigned>(build->optionsSelected) == tabControls) {
    gamepadTabActive = true;
    log("Native LFS Options switched to Controls -> Gamepad");
  }
}

void __cdecl onNativeControlsSubTab(Window *window, unsigned msg, unsigned value) {
  gamepadTabActive = false;
  if (build && build->controlsTabCallback)
    function<Event>(build->controlsTabCallback)(window, msg, value);
}

void __cdecl onSlider(Window *, unsigned, unsigned) {}

void copyCString(char *dst, std::size_t dstSize, uintptr_t ptr) {
  if (!dst || dstSize == 0)
    return;
  dst[0] = '\0';
  if (ptr < 0x10000u)
    return;
  MEMORY_BASIC_INFORMATION mbi{};
  if (VirtualQuery(reinterpret_cast<LPCVOID>(ptr), &mbi, sizeof(mbi)) != sizeof(mbi) ||
      mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
    return;
  constexpr DWORD readable = PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY |
                             PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE |
                             PAGE_EXECUTE_WRITECOPY;
  const DWORD baseProt = mbi.Protect & ~(PAGE_GUARD | PAGE_NOCACHE | PAGE_WRITECOMBINE);
  if ((baseProt & readable) == 0)
    return;
  const uintptr_t regionEnd =
      reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
  if (ptr >= regionEnd)
    return;
  const char *src = reinterpret_cast<const char *>(ptr);
  const std::size_t maxCopy =
      std::min(dstSize - 1, static_cast<std::size_t>(regionEnd - ptr));
  std::size_t i = 0;
  for (; i < maxCopy && src[i] != '\0'; ++i)
    dst[i] = src[i];
  dst[i] = '\0';
}

void registerNativeItemWithColour(Window *window, Rect rect, const char *captionPtr,
                                  unsigned codepage, Event click, unsigned value,
                                  uintptr_t colourPtr, unsigned type, unsigned style) {
  constexpr int capacity = 1024;
  auto &count = data<int>(build->buttonCount);
  if (count < 0 || count >= capacity)
    return;
  auto &item = data<NativeItem[capacity]>(build->buttonTable)[count++];
  item = {};
  item.rect = rect;
  item.value = value;
  item.text = reinterpret_cast<uintptr_t>(captionPtr);
  item.style = style;
  item.type = static_cast<unsigned char>(type);
  item.codepage = static_cast<unsigned char>(codepage);
  item.colour = colourPtr;
  item.owner = reinterpret_cast<uintptr_t>(window);
  item.callback = reinterpret_cast<uintptr_t>(click);
  function<void (__fastcall *)(NativeItem *)>(build->buttonRegister)(&item);
}

void registerNativeItem(Window *window, Rect rect, const char *captionPtr,
                        unsigned codepage, Event click, unsigned value,
                        uintptr_t palette, unsigned type, unsigned style) {
  registerNativeItemWithColour(window, rect, captionPtr, codepage, click, value,
                               reinterpret_cast<uintptr_t>(base + palette), type, style);
}

unsigned encodeLfsCaption(const char *text, char *out, std::size_t outSize) {
  if (!out || !outSize)
    return 0;
  out[0] = '\0';
  if (!text || !*text)
    return 0;
  wchar_t unicode[160]{};
  const auto length = MultiByteToWideChar(CP_UTF8, 0, text, -1, unicode, _countof(unicode));
  if (!length)
    return 0;
  for (int i = 0; i < length; ++i) {
    if (unicode[i] == L'^')
      unicode[i] = L' ';
    else if (unicode[i] == L'\x2191')
      unicode[i] = L'U';
    else if (unicode[i] == L'\x2193')
      unicode[i] = L'D';
    else if (unicode[i] == L'\x2190')
      unicode[i] = L'<';
    else if (unicode[i] == L'\x2192')
      unicode[i] = L'>';
  }
  const Language lang = Language(std::clamp(activeNativeLanguage.load(), 0, languageCount - 1));
  const LfsCodepageChoice choice = chooseLfsCodepage(std::wstring_view(unicode, length - 1), lang);
  WideCharToMultiByte(choice.winCodepage, 0, unicode, -1, out, int(outSize), nullptr, nullptr);
  return choice.lfsCodepage;
}

void addItemWithColour(Window *window, Rect rect, const char *text, Event click,
                       unsigned value, uintptr_t colourPtr, unsigned type,
                       unsigned style = 0) {
  constexpr int capacity = 1024;
  auto &count = data<int>(build->buttonCount);
  if (count < 0 || count >= capacity || captionCount >= captions.size())
    return;
  auto &caption = captions[captionCount++];
  const unsigned codepage = encodeLfsCaption(text, caption.data(), caption.size());
  registerNativeItemWithColour(window, rect, caption.data(), codepage, click, value,
                               colourPtr, type, style);
}

int *controlsSubTabStatePtr() {
  if (!base || !build || !build->controlsTabCallback)
    return nullptr;
  const unsigned char *fn = base + build->controlsTabCallback;
  static constexpr unsigned char head[] = {0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x10, 0xA3};
  static constexpr unsigned char tail[] = {0x8B, 0x45, 0x08, 0xC7, 0x40, 0x34,
                                           0xFF, 0xFF, 0xFF, 0xFF, 0x5D, 0xC3};
  if (std::memcmp(fn, head, sizeof(head)) != 0 ||
      std::memcmp(fn + 11, tail, sizeof(tail)) != 0)
    return nullptr;
  std::uint32_t va = 0;
  std::memcpy(&va, fn + 7, sizeof(va));
  if (va < 0x10000u)
    return nullptr;
  MEMORY_BASIC_INFORMATION mbi{};
  const auto ptr = reinterpret_cast<void *>(uintptr_t(va));
  if (VirtualQuery(ptr, &mbi, sizeof(mbi)) != sizeof(mbi) ||
      mbi.State != MEM_COMMIT || (mbi.Protect & (PAGE_GUARD | PAGE_NOACCESS)) != 0)
    return nullptr;
  constexpr DWORD writable = PAGE_READWRITE | PAGE_WRITECOPY |
                             PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
  const DWORD baseProt = mbi.Protect & ~(PAGE_GUARD | PAGE_NOCACHE | PAGE_WRITECOMBINE);
  const uintptr_t regionEnd =
      reinterpret_cast<uintptr_t>(mbi.BaseAddress) + mbi.RegionSize;
  if ((baseProt & writable) == 0 || uintptr_t(va) + sizeof(int) > regionEnd)
    return nullptr;
  return reinterpret_cast<int *>(ptr);
}

float measureControlsTabGap(const Rect *tabRects, int count) {
  if (!tabRects || count < 2)
    return 0.012f;
  const Rect &last = tabRects[count - 1];
  std::array<Rect, 16> rowTabs{};
  int rowCount = 0;
  for (int i = 0; i < count && rowCount < int(rowTabs.size()); ++i) {
    if (validMenuRect(tabRects[i]) && std::fabs(tabRects[i].t - last.t) < 0.03f)
      rowTabs[rowCount++] = tabRects[i];
  }
  if (rowCount < 2)
    return 0.012f;
  std::sort(rowTabs.begin(), rowTabs.begin() + rowCount,
            [](const Rect &a, const Rect &b) { return a.l < b.l; });
  return std::clamp(rowTabs[rowCount - 1].l - rowTabs[rowCount - 2].r, 0.004f, 0.030f);
}

void addRawItem(Window *window, Rect rect, const char *rawText, unsigned codepage,
                Event click, unsigned value, uintptr_t palette, unsigned type,
                unsigned style = 0) {
  constexpr int capacity = 1024;
  auto &count = data<int>(build->buttonCount);
  if (count < 0 || count >= capacity || captionCount >= captions.size())
    return;
  auto &caption = captions[captionCount++];
  if (rawText) {
    std::size_t i = 0;
    for (; i + 1 < caption.size() && rawText[i] != '\0'; ++i)
      caption[i] = rawText[i];
    caption[i] = '\0';
  } else {
    caption[0] = '\0';
  }
  registerNativeItem(window, rect, caption.data(), codepage, click, value,
                     palette, type, style);
}

void addItem(Window *window, Rect rect, const char *text, Event click, unsigned value,
             uintptr_t palette, unsigned type, unsigned style = 0) {
  constexpr int capacity = 1024;
  auto &count = data<int>(build->buttonCount);
  if (count < 0 || count >= capacity || captionCount >= captions.size())
    return;
  // Text is kept alive between drawing and LFS processing the next click.
  auto &caption = captions[captionCount++];
  const unsigned codepage = encodeLfsCaption(text, caption.data(), caption.size());
  registerNativeItem(window, rect, caption.data(), codepage, click, value,
                     palette, type, style);
}

Window *__cdecl childRenderHook(Window *window) {
  if (!installed || !build || !base || window != activeChild)
    return origChildRender ? origChildRender(window) : window;
  if (gameExiting()) {
    Renderer orig = origChildRender;
    unhookChild();
    return orig ? orig(window) : window;
  }
  const unsigned tab = data<unsigned>(build->optionsSelected);
  if (!supportedTab(tab)) {
    gamepadTabActive = false;
    return origChildRender ? origChildRender(window) : window;
  }

  int *subTabPtr = (tab == tabControls) ? controlsSubTabStatePtr() : nullptr;

  if (tab == tabControls && build->controlsTabCallback && gamepadTabActive &&
      !subTabPtr && cachedControlsTabCount > 0 && !window->child) {
    captionCount = 0;
    if (!window->active)
      return nullptr;
    if (hasCachedControlsHeader) {
      addRawItem(nullptr, cachedControlsHeader.rect, cachedControlsHeader.text,
                 cachedControlsHeader.codepage, nullptr, 0, build->paletteHeader,
                 cachedControlsHeader.type, cachedControlsHeader.style);
    } else {
      addItem(nullptr, {-1.f, -1.f, 1.f, -.85f}, "Gamepad", nullptr, 0,
              build->paletteHeader, 10u);
    }
    std::array<Rect, 16> tabRects{};
    float minTabTop = cachedControlsTabs[0].rect.t;
    for (int i = 1; i < cachedControlsTabCount; ++i)
      minTabTop = std::min(minTabTop, cachedControlsTabs[i].rect.t);
    const float dy = -0.82f - minTabTop;
    for (int i = 0; i < cachedControlsTabCount; ++i) {
      const auto &t = cachedControlsTabs[i];
      Rect shifted = t.rect;
      shifted.t += dy;
      shifted.b += dy;
      tabRects[i] = shifted;
      addRawItem(window, shifted, t.text, t.codepage, onNativeControlsSubTab,
                 t.value, build->paletteBlack, t.type, t.style);
    }
    const bool usedCachedGp = validMenuRect(cachedGamepadTabRect);
    const float tabGap = measureControlsTabGap(tabRects.data(), cachedControlsTabCount);
    Rect gpRect = usedCachedGp
                      ? cachedGamepadTabRect
                      : findControlsGamepadTabRect(tabRects.data(),
                                                   cachedControlsTabCount, 0.135f, tabGap);
    if (usedCachedGp) {
      gpRect.t += dy;
      gpRect.b += dy;
    }
    activePaintOwner = window;
    addItem(window, gpRect, "Gamepad", onSelectGamepadTab, 0,
            build->selectedColour, cachedControlsTabs[0].type,
            cachedControlsTabs[0].style);
    float maxTabBottom = gpRect.b;
    for (int i = 0; i < cachedControlsTabCount; ++i)
      maxTabBottom = std::max(maxTabBottom, tabRects[i].b);
    const float contentTop = std::clamp(maxTabBottom + 0.04f, -0.74f, -0.62f);
    paintNativeSettings(contentTop);
    return window;
  }

  captionCount = 0;
  const int first = data<int>(build->buttonCount);
  const bool hidingSubTabBody = (tab == tabControls && gamepadTabActive && subTabPtr != nullptr);
  int savedSubTab = 0;
  if (hidingSubTabBody) {
    savedSubTab = *subTabPtr;
    *subTabPtr = -1;
  }
  Window *result = origChildRender ? origChildRender(window) : window;
  if (hidingSubTabBody)
    *subTabPtr = savedSubTab;
  if (!installed || window != activeChild || !result || !window->active ||
      window->child || first < 0)
    return result;

  constexpr int capacity = 1024;
  auto &buttons = data<NativeItem[capacity]>(build->buttonTable);
  auto &count = data<int>(build->buttonCount);
  const int safeCount = std::min(count, capacity);

  if (tab == tabControls) {
    if (!build->controlsTabCallback)
      return result;
    const auto nativeTabCb = reinterpret_cast<uintptr_t>(base + build->controlsTabCallback);
    const auto activeSubTabColour = reinterpret_cast<uintptr_t>(base + build->selectedColour);
    uintptr_t inactiveSubTabColour = 0;
    hasCachedControlsHeader = false;
    cachedControlsTabCount = 0;
    std::array<Rect, 16> tabRects{};
    for (int i = first; i < safeCount; ++i) {
      auto &item = buttons[i];
      if (!hasCachedControlsHeader && item.type == 10 && validMenuRect(item.rect) &&
          item.rect.t <= -0.92f && item.rect.b <= -0.82f &&
          (item.rect.r - item.rect.l) >= 0.18f) {
        copyCString(cachedControlsHeader.text, sizeof(cachedControlsHeader.text),
                    item.text);
        if (cachedControlsHeader.text[0] != '\0') {
          hasCachedControlsHeader = true;
          cachedControlsHeader.rect = item.rect;
          cachedControlsHeader.value = item.value;
          cachedControlsHeader.type = item.type;
          cachedControlsHeader.codepage = item.codepage;
          cachedControlsHeader.style = item.style;
        }
      }
      if (item.type == 0 && validMenuRect(item.rect) &&
          item.owner == reinterpret_cast<uintptr_t>(window) &&
          item.callback == nativeTabCb &&
          cachedControlsTabCount < int(cachedControlsTabs.size())) {
        auto &t = cachedControlsTabs[cachedControlsTabCount];
        t = {};
        t.rect = item.rect;
        t.value = item.value;
        t.type = item.type;
        t.codepage = item.codepage;
        t.style = item.style;
        copyCString(t.text, sizeof(t.text), item.text);
        if (!inactiveSubTabColour && item.colour && item.colour != activeSubTabColour)
          inactiveSubTabColour = item.colour;
        if (hidingSubTabBody)
          item.callback = reinterpret_cast<uintptr_t>(onNativeControlsSubTab);
        tabRects[cachedControlsTabCount++] = item.rect;
      }
    }
    if (!inactiveSubTabColour)
      inactiveSubTabColour = reinterpret_cast<uintptr_t>(base + build->paletteBlack);
    cachedGamepadTabRect = {};
    if (cachedControlsTabCount > 0) {
      const float tabGap = measureControlsTabGap(tabRects.data(), cachedControlsTabCount);
      Rect gpRect =
          findControlsGamepadTabRect(tabRects.data(), cachedControlsTabCount, 0.135f, tabGap);
      std::array<Rect, capacity> existing{};
      int existingCount = 0;
      for (int i = 0; i < safeCount; ++i) {
        const auto &b = buttons[i];
        if (b.callback != 0 && validMenuRect(b.rect) &&
            !((b.type == 10 && b.rect.b <= -0.82f) ||
              ((b.rect.r - b.rect.l) > 1.0f && (b.rect.b - b.rect.t) > 0.5f)))
          existing[existingCount++] = b.rect;
      }
      if (!rectFreeOfItems(gpRect, existing.data(), existingCount, -0.004f)) {
        const Rect &last = tabRects[cachedControlsTabCount - 1];
        float rowMinL = last.l, rowBottom = last.b;
        for (int i = 0; i < cachedControlsTabCount; ++i) {
          if (std::fabs(tabRects[i].t - last.t) < 0.03f) {
            rowMinL = std::min(rowMinL, tabRects[i].l);
            rowBottom = std::max(rowBottom, tabRects[i].b);
          }
        }
        const float h = std::max(0.045f, last.b - last.t);
        const float tabW = std::max(0.135f, gpRect.r - gpRect.l);
        const Rect wrapped{rowMinL, rowBottom + tabGap,
                           std::min(0.95f, rowMinL + tabW),
                           rowBottom + tabGap + h};
        if (rectFreeOfItems(wrapped, existing.data(), existingCount, -0.004f))
          gpRect = wrapped;
      }
      if (rectFreeOfItems(gpRect, existing.data(), existingCount, -0.004f)) {
        cachedGamepadTabRect = gpRect;
        activePaintOwner = window;
        addItemWithColour(window, gpRect, "Gamepad", onSelectGamepadTab, 0,
                          hidingSubTabBody ? activeSubTabColour : inactiveSubTabColour,
                          cachedControlsTabs[0].type, cachedControlsTabs[0].style);
      }
      if (hidingSubTabBody) {
        float maxTabBottom = cachedGamepadTabRect.b;
        for (int i = 0; i < cachedControlsTabCount; ++i)
          maxTabBottom = std::max(maxTabBottom, tabRects[i].b);
        const float contentTop = std::clamp(maxTabBottom + 0.025f, -0.35f, 0.05f);
        paintNativeSettings(contentTop);
      }
    }
    return result;
  }

  std::array<Rect, capacity> obstacles{};
  int obstacleCount = 0;
  for (int i = 0; i < safeCount; ++i) {
    const auto &item = buttons[i];
    if (!validMenuRect(item.rect))
      continue;
    if (item.type == 10 && item.rect.b <= -0.82f)
      continue;
    if ((item.rect.r - item.rect.l) > 1.0f && (item.rect.b - item.rect.t) > 0.5f)
      continue;
    obstacles[obstacleCount++] = item.rect;
  }
  Rect area = (tab == tabMisc)
      ? findNativeFreeBlock(obstacles.data(), obstacleCount, 0.68f, 0.225f)
      : findNativeFreeBlock(obstacles.data(), obstacleCount, 0.68f, 0.165f);
  if (!validMenuRect(area) && tab == tabMisc)
    area = findNativeFreeBlock(obstacles.data(), obstacleCount, 0.56f, 0.220f);
  if (!validMenuRect(area))
    area = findNativeFreeBlock(obstacles.data(), obstacleCount, 0.56f, 0.165f);
  if (validMenuRect(area)) {
    activePaintOwner = window;
    if (tab == tabDisplay)
      paintNativeDisplayExtras(area);
    else if (tab == tabMisc)
      paintNativeMiscExtras(area);
  }
  return result;
}

void __cdecl childKeyHook(Window *window, unsigned key, unsigned value) {
  if (window == activeChild && gamepadTabActive && key == VK_ESCAPE) {
    action.store(Cancel);
    return;
  }
  const Event keyFn = (window == activeChild && origChildKey)
                          ? origChildKey
                          : function<Event>(build->windowKey);
  if (keyFn)
    keyFn(window, key, value);
}

void __cdecl childCloseHook(Window *window) {
  const Close closeFn = (window == activeChild && origChildClose)
                            ? origChildClose
                            : function<Close>(build->windowClose);
  if (window == activeChild)
    unhookChild();
  if (closeFn)
    closeFn(window);
}

Window *__cdecl drawOptions(Window *window) {
  captionCount = 0;
  if (gameExiting() || !window->active)
    unhookChild();

  const unsigned preTab = data<unsigned>(build->optionsSelected);
  if (activeChild && (window->child != activeChild || preTab != activeChildTab))
    unhookChild();
  if (window == owner() && window->active && !gameExiting() &&
      window->child && !window->child->child && supportedTab(preTab)) {
    hookChild(window->child, preTab);
  }

  const int first = std::max(0, data<int>(build->buttonCount));
  auto *result = function<Renderer>(build->optionsRender)(window);

  if (!result || window != owner() || !window->active || gameExiting()) {
    unhookChild();
    return result;
  }
  {
    constexpr int capacity = 1024;
    const auto &buttons = data<NativeItem[capacity]>(build->buttonTable);
    const int safeCount = std::min(data<int>(build->buttonCount), capacity);
    const auto nativeSelect = build->optionsNativeSelect
                                  ? reinterpret_cast<uintptr_t>(base + build->optionsNativeSelect)
                                  : uintptr_t{0};
    int sidebarCount = 0;
    int detectedLang = -1;
    for (int i = first; i < safeCount; ++i) {
      const auto &item = buttons[i];
      if (item.owner == reinterpret_cast<uintptr_t>(window) &&
          item.type == 4 && item.value >= 1 && item.value <= 9 &&
          (!nativeSelect || item.callback == nativeSelect)) {
        ++sidebarCount;
        char labelBuf[48]{};
        copyCString(labelBuf, sizeof(labelBuf), item.text);
        Language candidate = Language::English;
        if (detectOptionsSidebarLanguage(item.codepage, item.value, labelBuf, candidate)) {
          if (detectedLang < 0 || candidate != Language::English)
            detectedLang = int(candidate);
        }
      }
    }
    if (sidebarCount >= 5 && detectedLang >= 0)
      detectedOptionsLanguage = detectedLang;
  }
  const unsigned postTab = data<unsigned>(build->optionsSelected);
  if (activeChild && (window->child != activeChild || postTab != activeChildTab))
    unhookChild();
  if (window->child && !window->child->child && supportedTab(postTab))
    hookChild(window->child, postTab);
  else
    unhookChild();
  return result;
}

bool replaceOperand(uintptr_t offset, std::uint32_t value) {
  auto *operand = base + offset;
  DWORD protection = 0;
  if (!VirtualProtect(operand, sizeof(value), PAGE_EXECUTE_READWRITE, &protection))
    return false;
  std::memcpy(operand, &value, sizeof(value));
  FlushInstructionCache(GetCurrentProcess(), operand, sizeof(value));
  VirtualProtect(operand, sizeof(value), protection, &protection);
  return true;
}
std::uint32_t operandAt(uintptr_t offset) {
  std::uint32_t value = 0;
  std::memcpy(&value, base + offset, sizeof(value));
  return value;
}
bool hasRequiredProfile(const LfsBuildProfile &profile) {
  return profile.optionsWindow && profile.optionsRoot && profile.optionsRender &&
         profile.optionsRenderOperand && profile.optionsSelected &&
         profile.buttonCount && profile.buttonTable && profile.windowClose &&
         profile.windowKey && profile.buttonRegister &&
         profile.paletteHeader && profile.selectedColour &&
         profile.paletteNormal && profile.paletteBlack;
}
} // namespace

bool install(unsigned char *image, const LfsBuildProfile &profile) {
  if (installed)
    return true;
  if (!hasRequiredProfile(profile))
    return false;
  base = image;
  build = &profile;
  const auto originalRender = reinterpret_cast<uintptr_t>(base + build->optionsRender);
  if (base[build->optionsRenderOperand - 1] != 0x68 ||
      operandAt(build->optionsRenderOperand) != originalRender) {
    build = nullptr;
    base = nullptr;
    return false;
  }
  if (!replaceOperand(build->optionsRenderOperand, reinterpret_cast<uintptr_t>(drawOptions))) {
    build = nullptr;
    base = nullptr;
    return false;
  }
  installed = true;
  if (optionsOpen() && owner()->render == function<Renderer>(build->optionsRender))
    owner()->render = drawOptions;
  return true;
}

void uninstall() {
  if (!installed || !build || !base)
    return;
  unhookChild();
  if (owner()->render == drawOptions)
    owner()->render = function<Renderer>(build->optionsRender);
  const auto patchedRender = static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(drawOptions));
  const auto originalRender =
      static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(base + build->optionsRender));
  if (operandAt(build->optionsRenderOperand) == patchedRender)
    replaceOperand(build->optionsRenderOperand, originalRender);
  installed = false;
  detectedOptionsLanguage = -1;
  build = nullptr;
  base = nullptr;
}

bool hasExitFlag() { return installed && build && build->exitFlag != 0; }

bool active() {
  return optionsOpen() && gamepadTabActive && activeChild &&
         owner()->child == activeChild && activeChild->active &&
         !activeChild->child &&
         data<unsigned>(build->optionsSelected) == tabControls;
}

void leave() { gamepadTabActive = false; }

void closeForExit() { unhookChild(); }

void setActiveLanguage(Language language) {
  activeNativeLanguage.store(int(language));
}

bool tryLiveLanguage(Language &language) {
  if (!optionsOpen() || detectedOptionsLanguage < 0)
    return false;
  language = Language(detectedOptionsLanguage);
  return true;
}

unsigned takeAction() { return action.exchange(None); }
unsigned takeInlineAction() { return inlineAction.exchange(InlineNone); }

void label(Rect rect, const char *caption, Tone tone) {
  if (!installed || !build)
    return;
  uintptr_t palette = build->paletteBlack;
  unsigned style = 1u;
  if (tone == Tone::Header) {
    palette = build->paletteHeader;
    style = 5u;
  } else if (tone == Tone::Info) {
    palette = build->selectedColour;
    style = 13u;
  }
  addItem(nullptr, rect, caption, nullptr, 0, palette, 15u, style);
}

void button(Rect rect, const char *caption, unsigned action, Tone tone, bool category) {
  if (!installed || !build || !activePaintOwner)
    return;
  uintptr_t palette = build->paletteBlack;
  if (tone == Tone::Dark)
    palette = build->paletteNormal;
  else if (tone == Tone::FrostedLight || tone == Tone::Info)
    palette = build->selectedColour;
  else if (tone == Tone::Header)
    palette = build->paletteHeader;
  addItem(activePaintOwner, rect, caption, action ? onButton : nullptr, action,
          palette, category ? 4u : 0u);
}

void inlineButton(Rect rect, const char *caption, unsigned action, Tone tone) {
  if (!installed || !build || !activePaintOwner)
    return;
  uintptr_t palette = build->paletteBlack;
  if (tone == Tone::Dark)
    palette = build->paletteNormal;
  else if (tone == Tone::FrostedLight || tone == Tone::Info)
    palette = build->selectedColour;
  else if (tone == Tone::Header)
    palette = build->paletteHeader;
  addItem(activePaintOwner, rect, caption, action ? onInlineButton : nullptr,
          action, palette, 0u);
}

void slider(Rect rect, unsigned slot, float value, float minValue, float maxValue) {
  if (!installed || !build || !activePaintOwner || slot >= sliderCapacity)
    return;
  constexpr int capacity = 1024;
  auto &count = data<int>(build->buttonCount);
  if (count < 0 || count >= capacity)
    return;
  if (!sliderActive[slot]) {
    sliderValues[slot] = value;
    sliderSynced[slot] = value;
    sliderActive[slot] = true;
  }
  auto &item = data<NativeItem[capacity]>(build->buttonTable)[count++];
  item = {};
  item.rect = rect;
  item.value = reinterpret_cast<uintptr_t>(&sliderValues[slot]);
  static_assert(sizeof(float) == sizeof(item.text));
  std::memcpy(&item.text, &minValue, sizeof(float));
  std::memcpy(&item.extra, &maxValue, sizeof(float));
  item.style = 0;
  item.type = 28;
  item.codepage = 0;
  item.colour = reinterpret_cast<uintptr_t>(base + build->paletteNormal);
  item.owner = reinterpret_cast<uintptr_t>(activePaintOwner);
  item.callback = reinterpret_cast<uintptr_t>(onSlider);
  function<void (__fastcall *)(NativeItem *)>(build->buttonRegister)(&item);
}

void syncSlider(unsigned slot, float value) {
  if (slot >= sliderCapacity)
    return;
  sliderValues[slot] = value;
  sliderSynced[slot] = value;
  sliderActive[slot] = true;
}

bool takeSliderValue(unsigned slot, float &value) {
  if (slot >= sliderCapacity || !sliderActive[slot])
    return false;
  if (std::fabs(sliderValues[slot] - sliderSynced[slot]) < 1e-4f)
    return false;
  sliderSynced[slot] = sliderValues[slot];
  value = sliderValues[slot];
  return true;
}

void resetSliders() { sliderActive = {}; }
} // namespace pad::nativeOptions
