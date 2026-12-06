#include "native_options.hpp"
#include "runtime.hpp"
#include <array>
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

constexpr unsigned settingsPage = 11;
unsigned char *base = nullptr;
const LfsBuildProfile *build = nullptr;
Window page{};
unsigned previousPage = 1;
bool installed = false;
std::atomic<bool> openRequested{false};
std::atomic<bool> closeRequested{false};
std::atomic<unsigned> action{None};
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
void __cdecl onButton(Window *window, unsigned, unsigned value) {
  if (window == &page && page.active)
    action.store(value);
}
void __cdecl selectCategory(Window *window, unsigned, unsigned) {
  if (window == owner() && optionsOpen())
    openRequested.store(true);
}
void __cdecl onSlider(Window *, unsigned, unsigned) {}
void addItem(Window *window, Rect rect, const char *text, Event click, unsigned value,
             uintptr_t palette, unsigned type, unsigned style = 0) {
  constexpr int capacity = 1024;
  auto &count = data<int>(build->buttonCount);
  if (count < 0 || count >= capacity || captionCount >= captions.size())
    return;
  // Text is kept alive between drawing and LFS processing the next click.
  // LFS uses western codepage 0 and Turkish codepage 2 for these captions.
  auto &caption = captions[captionCount++];
  wchar_t unicode[160]{};
  unsigned codepage = 0;
  if (text && *text) {
    if (const auto length = MultiByteToWideChar(CP_UTF8, 0, text, -1, unicode, _countof(unicode))) {
      for (int i = 0; i < length; ++i) {
        if (unicode[i] == L'^')
          unicode[i] = L' ';
        if (unicode[i] == L'ğ' || unicode[i] == L'Ğ' || unicode[i] == L'ş' || unicode[i] == L'Ş' ||
            unicode[i] == L'ı' || unicode[i] == L'İ')
          codepage = 2;
      }
      WideCharToMultiByte(codepage ? 1254 : 1252, 0, unicode, -1, caption.data(),
                          int(caption.size()), nullptr, nullptr);
    } else {
      caption[0] = '\0';
    }
  } else {
    caption[0] = '\0';
  }
  auto &item = data<NativeItem[capacity]>(build->buttonTable)[count++];
  item = {};
  item.rect = rect;
  item.value = value;
  item.text = reinterpret_cast<uintptr_t>(caption.data());
  item.style = style;
  item.type = static_cast<unsigned char>(type);
  item.codepage = static_cast<unsigned char>(codepage);
  item.colour = reinterpret_cast<uintptr_t>(base + palette);
  item.owner = reinterpret_cast<uintptr_t>(window);
  item.callback = reinterpret_cast<uintptr_t>(click);
  function<void (__fastcall *)(NativeItem *)>(build->buttonRegister)(&item);
}
Window *__cdecl drawPage(Window *window) {
  if (!window->active)
    return nullptr;
  if (closeRequested.exchange(false) || gameExiting()) {
    if (window->parent)
      window->parent->pendingPage = 0;
    window->close(window);
    return nullptr;
  }
  addItem(nullptr, {-1.f, -1.f, 1.f, -.85f}, "LfsPad", nullptr, 0, build->paletteHeader, 10);
  paintNativeSettings();
  return window;
}
void __cdecl pageKey(Window *window, unsigned key, unsigned value) {
  if (key == VK_ESCAPE)
    action.store(Cancel);
  else
    function<Event>(build->windowKey)(window, key, value);
}
void __fastcall openChild(Window *window) {
  if (window != owner() || window->pendingPage != settingsPage) {
    function<void (__fastcall *)(Window *)>(build->optionsSelect)(window);
    return;
  }
  const auto selected = data<unsigned>(build->optionsSelected);
  if (selected >= 1 && selected < settingsPage)
    previousPage = selected;
  closeRequested.store(false);
  page = {};
  page.parent = window;
  page.active = 1;
  page.state = 1;
  page.codepage = window->codepage;
  page.theme = window->theme;
  page.render = drawPage;
  page.key = pageKey;
  page.mouse = function<Event>(build->windowMouse);
  page.close = function<Close>(build->windowClose);
  function<void (__fastcall *)(Window *, Window *)>(build->windowAttachChild)(window, &page);
  data<Window *>(build->modal) = &page;
  data<unsigned>(build->optionsSelected) = data<unsigned>(build->optionsDisplayed) = settingsPage;
  window->pendingPage = 0;
  log("Native LFS Options opened LfsPad");
}
Window *__cdecl drawOptions(Window *window) {
  captionCount = 0;
  if (closeRequested.load() || gameExiting())
    openRequested.store(false);
  if (window == owner() && window->active && window->child &&
      !window->child->child && window->child != &page && openRequested.exchange(false)) {
    window->child->close(window->child);
    window->pendingPage = settingsPage;
  }
  if (!window->active)
    openRequested.store(false);
  const int first = data<int>(build->buttonCount);
  auto *result = function<Renderer>(build->optionsRender)(window);
  if (!result && data<unsigned>(build->optionsSelected) == settingsPage)
    data<unsigned>(build->optionsSelected) = previousPage;
  if (!result || window != owner() || first < 0)
    return result;

  const auto &buttons = data<NativeItem[1024]>(build->buttonTable);
  const int count = std::min(data<int>(build->buttonCount), 1024);
  Rect category{}, extra{};
  for (int i = first; i < count; ++i) {
    const auto &item = buttons[i];
    if (item.owner != reinterpret_cast<uintptr_t>(window) || item.type != 4)
      continue;
    if (item.value == 9 && item.callback == reinterpret_cast<uintptr_t>(base + build->optionsNativeSelect))
      category = item.rect;
    if (item.value == 10)
      extra = item.rect; // RFS appends its own category here.
  }
  if (category.r <= category.l || category.b <= category.t)
    return result;
  const float height = category.b - category.t;
  if (extra.r > extra.l) {
    category.l += (category.r - category.l) * .48f;
    category.t = extra.b + height * .50f;
  } else
    category.t = category.b + height * .29f;
  category.b = category.t + height;
  for (int i = first; i < count; ++i) {
    const auto &rect = buttons[i].rect;
    if (buttons[i].callback && rect.l < category.r && rect.r > category.l &&
        rect.t < category.b && rect.b > category.t)
      return result;
  }
  addItem(window, category, "LfsPad", selectCategory, settingsPage,
          active() ? build->selectedColour : build->paletteNormal, 4);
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
         profile.optionsSelect && profile.optionsRenderOperand &&
         profile.optionsSelectOperand && profile.optionsNativeSelect &&
         profile.optionsSelected && profile.optionsDisplayed &&
         profile.modal && profile.buttonCount && profile.buttonTable &&
         profile.windowClose && profile.windowKey && profile.windowMouse &&
         profile.windowAttachChild && profile.buttonRegister &&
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
  const auto originalSelect = build->optionsSelect - (build->optionsSelectOperand + 4);
  if (base[build->optionsRenderOperand - 1] != 0x68 ||
      base[build->optionsSelectOperand - 1] != 0xe8 ||
      operandAt(build->optionsRenderOperand) != originalRender ||
      operandAt(build->optionsSelectOperand) != originalSelect) {
    build = nullptr;
    return false;
  }
  const auto relative = reinterpret_cast<uintptr_t>(openChild) -
                        reinterpret_cast<uintptr_t>(base + build->optionsSelectOperand + 4);
  if (!replaceOperand(build->optionsSelectOperand, relative)) {
    build = nullptr;
    return false;
  }
  if (!replaceOperand(build->optionsRenderOperand, reinterpret_cast<uintptr_t>(drawOptions))) {
    replaceOperand(build->optionsSelectOperand, originalSelect);
    build = nullptr;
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
  openRequested.store(false);
  closeRequested.store(true);
  if (owner()->render == drawOptions)
    owner()->render = function<Renderer>(build->optionsRender);
  if (owner()->child == &page) {
    owner()->child = nullptr;
    owner()->pendingPage = 0;
    page.active = 0;
  }
  if (data<Window *>(build->modal) == &page)
    data<Window *>(build->modal) = nullptr;
  if (data<unsigned>(build->optionsSelected) == settingsPage)
    data<unsigned>(build->optionsSelected) = previousPage;
  const auto patchedRender = static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(drawOptions));
  const auto originalRender =
      static_cast<std::uint32_t>(reinterpret_cast<uintptr_t>(base + build->optionsRender));
  if (operandAt(build->optionsRenderOperand) == patchedRender)
    replaceOperand(build->optionsRenderOperand, originalRender);
  const auto patchedSelect = static_cast<std::uint32_t>(
      reinterpret_cast<uintptr_t>(openChild) -
      reinterpret_cast<uintptr_t>(base + build->optionsSelectOperand + 4));
  const auto originalSelect =
      static_cast<std::uint32_t>(build->optionsSelect - (build->optionsSelectOperand + 4));
  if (operandAt(build->optionsSelectOperand) == patchedSelect)
    replaceOperand(build->optionsSelectOperand, originalSelect);
  installed = false;
  build = nullptr;
  base = nullptr;
}
bool hasExitFlag() { return installed && build && build->exitFlag != 0; }
bool canOpen() { return optionsOpen() && owner()->child && !owner()->child->child; }
bool active() { return optionsOpen() && owner()->child == &page && page.active; }
void open() { openRequested.store(canOpen()); }
void leave() {
  if (active())
    function<Event>(build->optionsNativeSelect)(owner(), 0, previousPage);
}
void closeForExit() {
  openRequested.store(false);
  if (active())
    closeRequested.store(true);
}
bool isCategory(const NativeItem &item) {
  return installed && item.owner == reinterpret_cast<uintptr_t>(owner()) &&
         item.callback == reinterpret_cast<uintptr_t>(selectCategory) && item.value == settingsPage;
}
unsigned takeAction() { return action.exchange(None); }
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
  if (!installed || !build)
    return;
  uintptr_t palette = build->paletteBlack;
  if (tone == Tone::Dark)
    palette = build->paletteNormal;
  else if (tone == Tone::FrostedLight || tone == Tone::Info)
    palette = build->selectedColour;
  else if (tone == Tone::Header)
    palette = build->paletteHeader;
  addItem(&page, rect, caption, action ? onButton : nullptr, action, palette,
          category ? 4u : 0u);
}
void slider(Rect rect, unsigned slot, float value, float minValue, float maxValue) {
  if (!installed || !build || slot >= sliderCapacity)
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
  item.owner = reinterpret_cast<uintptr_t>(&page);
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
}
