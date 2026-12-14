#include "runtime_state.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <unordered_map>

namespace pad {
std::vector<Item> items;
ListView list;
std::array<ListView, 3> garageLists;
ListKind scrollKind = ListKind::None, previousList = ListKind::None;
int garageViewerItem = -1;
bool garageViewer = false, garageRoot = false, garageSkins = false, garageModal = false;
Rect viewerArea{};
std::atomic<bool> viewerDrag{false}, colourDragging{false};
bool colourMoved = false, editingGarageColour = false;
POINT colourDestination{};
double colourDragTime = 0;
unsigned garageReturnCallback = 0, garageReturnValue = 0;
int garageReturnType = -1;
uintptr_t garageSkinPrefix = 0, garageSkinName = 0;
std::string lastGarageSkin;
std::array<ListSelection, 4> listSelections;
int scrollTarget = -1, scrollSlot = 0, sentOffset = -1;
static int scrollDirection = 0, scrollSteps = 0;
double scrollSentAt = 0;
bool restoreAfterScroll = false;
int mainMenuInitial = -1, raceFinishItem = -1, raceResumeItem = -1, optionsInitial = -1;
bool pedalCalibration = false, nativeButtonAssignment = false;
unsigned mainMenuSelection = 5;
std::atomic<bool> mouseDown{false}, cursorDragging{false};
double mouseRelease = 0;

bool hasCallback(const NativeItem &item, uintptr_t rva) {
  return rva && item.callback == uintptr_t(imageBase) + rva;
}
struct GatherCache {
  bool valid = false;
  int count = 0;
  uintptr_t modal = 0;
  bool inGarageMode = false;
  unsigned mainMenuSelection = 0;
  bool raceMenu = false;
  std::array<NativeItem, 1024> snapshot{};
};
static GatherCache gatherCache;
static std::unordered_map<uintptr_t, std::string> labelCache;

static void resetGatheredFields() {
  items.clear();
  list.kind = ListKind::None;
  list.entries.clear();
  list.first = list.visible = list.total = 0;
  list.columns = 1;
  for (auto &view : garageLists) {
    view.entries.clear();
    view.kind = ListKind::None;
    view.first = view.visible = view.total = 0;
    view.scrollUp = view.scrollDown = {};
  }
  garageViewer = garageRoot = garageSkins = garageModal = false;
  garageViewerItem = -1;
  viewerArea = {-1, -1, 1, 1};
  garageSkinPrefix = garageSkinName = 0;
  mainMenuInitial = -1;
  optionsInitial = -1;
  inlineText = false;
  activeTextRectValid = false;
  activeTextRect = {};
  activeTextSignature = 0;
  pedalCalibration = nativeButtonAssignment = false;
  raceFinishItem = -1;
  raceResumeItem = -1;
}
void clearGatheredState() {
  resetGatheredFields();
  gatherCache.valid = false;
  labelCache.clear();
}
bool gather(const LfsBuildProfile &profile, uintptr_t modal, bool inGarageMode) {
  if (!profile.buttonCount || !profile.buttonTable) {
    clearGatheredState();
    return false;
  }
  const int count = *reinterpret_cast<const int *>(imageBase + profile.buttonCount);
  if (count < 0 || count > 1024) {
    clearGatheredState();
    return false;
  }
  auto native = reinterpret_cast<const NativeItem *>(imageBase + profile.buttonTable);
  if (gatherCache.valid && gatherCache.count == count && gatherCache.modal == modal &&
      gatherCache.inGarageMode == inGarageMode &&
      gatherCache.mainMenuSelection == mainMenuSelection &&
      (count == 0 ||
       std::memcmp(gatherCache.snapshot.data(), native, std::size_t(count) * sizeof(NativeItem)) == 0))
    return gatherCache.raceMenu;

  const bool garageContext = garageRoot || garageViewer || garageSkins || garageModal;
  resetGatheredFields();
  labelCache.clear();
  bool raceMenu = false;
  uintptr_t raceMenuCallback =
      profile.raceMenuCallback ? uintptr_t(imageBase + profile.raceMenuCallback) : 0;
  if (!raceMenuCallback && modal)
    raceMenuCallback = inferRaceMenuCallback(native, count, modal);
  bool viewerLight = false, viewerLod = false;
  for (int i = 0; modal && i < count; ++i) {
    const auto &n = native[i];
    if (n.owner != modal)
      continue;
    garageRoot |= n.type == 0 && hasCallback(n, profile.garageViewerCallback) && n.value == 1;
    garageSkins |= n.type == 0 && hasCallback(n, profile.garageSkinsModalCallback);
    viewerLight |= n.type == 0 && hasCallback(n, profile.garageViewerLightCallback);
    viewerLod |= n.type == 0 && hasCallback(n, profile.garageViewerLodCallback);
  }
  garageViewer = viewerLight && viewerLod && !garageRoot;
  garageModal = modal && inGarageMode && garageContext &&
                !garageRoot && !garageViewer && !garageSkins;
  unsigned listOwner = 0;
  const bool inNativeTextDialog = modal && profile.nativeTextDialog &&
                                  modal == uintptr_t(imageBase + profile.nativeTextDialog);
  for (int i = 0; i < count; ++i) {
    auto &n = native[i];
    auto r = n.rect;
    // Detect inline text editors across LFS (Mods Search/Author, Servers
    // Search, and standard modal dialog edit fields) while excluding static
    // type-14 labels whose extra/caret field is 0xFFFFFFFF.
    if (validMenuRect(r)) {
      const bool activeEditor = isNativeInlineTextField(
          n.owner, modal, n.type, n.callback, n.value, n.text, n.extra,
          inNativeTextDialog);
      bool legacyModsEditor = false;
      if (!activeEditor && modal && n.owner == modal && n.type == 14 &&
          !n.callback && n.value == 0 && i + 1 < count) {
        const auto &clear = native[i + 1];
        legacyModsEditor = clear.owner == modal && clear.type == 0 &&
            hasCallback(clear, profile.modsSearchClearCallback) &&
            (clear.value == 1 || clear.value == 2) &&
            std::abs(r.r - clear.rect.l) < .002f &&
            std::abs(r.t - clear.rect.t) < .002f &&
            std::abs(r.b - clear.rect.b) < .002f;
      }
      if (activeEditor || legacyModsEditor) {
        inlineText = true;
        if (!activeTextRectValid) {
          activeTextRect = r;
          activeTextRectValid = true;
          activeTextSignature =
              n.owner ^ (unsigned(n.type) << 24) ^
              (unsigned(std::lround(r.l * 1000.f)) * 31u) ^
              (unsigned(std::lround(r.t * 1000.f)) * 131u) ^
              (unsigned(std::lround(r.b * 1000.f)) * 257u);
        }
      }
    }
    if (!n.owner || !n.callback || !validMenuRect(r))
      continue;
    if ((garageRoot || garageViewer || garageSkins || garageModal) && n.owner != modal)
      continue;
    auto sig = n.callback ^ (n.owner * 16777619u) ^ (unsigned(n.type) << 24) ^
               unsigned(i * 31);
    if (n.owner == modal && hasCallback(n, profile.mainMenuCallback) &&
        n.type == 9 && (n.value == mainMenuSelection ||
                       (n.value == 5 && mainMenuInitial < 0)))
      mainMenuInitial = int(items.size());
    // LFS leaves ISS_GAME set and ISS_DIALOG clear in the race menu. Match
    // visible controls owned by this modal, not merely any driving HUD item.
    if (n.owner == modal && raceMenuCallback && n.callback == raceMenuCallback) {
      raceMenu = true;
      if (n.type == 3 && n.value == 5)
        raceFinishItem = int(items.size());
      if (n.type == 5 && n.value == 0)
        raceResumeItem = int(items.size());
    }
    ListKind kind = ListKind::None;
    const bool active = profile.selectedColour && n.colour == uintptr_t(imageBase) + profile.selectedColour;
    const bool optionsTab = nativeOptions::isCategory(n) ||
                           (profile.optionsWindow &&
                            n.owner == uintptr_t(imageBase) + profile.optionsWindow &&
                            hasCallback(n, profile.optionsNativeSelect) && n.type == 4 &&
                            n.value >= 1 && n.value <= 9);
    if (optionsTab && (active || optionsInitial < 0))
      optionsInitial = int(items.size());
    // LT+RT is a real pedal input while the native Axes / FF page is active.
    if (active && n.owner == modal && hasCallback(n, profile.controlsTabCallback) &&
        n.type == 0 && n.value == 5)
      pedalCalibration = true;
    if (active && n.owner == modal && n.type == 0 && hasCallback(n, profile.controlsAssignCallback))
      nativeButtonAssignment = true;
    if (garageRoot && n.type == 0 && hasCallback(n, profile.garageViewerCallback) && n.value == 1)
      garageViewerItem = int(items.size());
    if (garageRoot && n.type == 0 && hasCallback(n, profile.garageSkinPrefixCallback))
      garageSkinPrefix = n.text;
    if (garageRoot && n.type == 0 && hasCallback(n, profile.garageSkinsOpenCallback) && n.value == 0)
      garageSkinName = n.text;
    if (garageViewer)
      viewerArea.b = std::min(viewerArea.b, r.t);
    ListKind garageKind = ListKind::None;
    if (garageRoot && n.type == 0) {
      if (hasCallback(n, profile.garageSetupCallback1) || hasCallback(n, profile.garageSetupCallback2))
        garageKind = ListKind::Setups;
      else if (hasCallback(n, profile.garageColourCallback))
        garageKind = ListKind::Colours;
    } else if (garageSkins && n.type == 0 && hasCallback(n, profile.garageSkinsRowCallback)) {
      garageKind = ListKind::Skins;
    }
    if (garageKind != ListKind::None) {
      auto &view = garageList(garageKind);
      view.kind = garageKind;
      view.entries.push_back({int(items.size()), n.value, n.text});
    }
    // A preset is drawn as a marker and a swatch with the same action.
    bool selectedPreset = false;
    if (garageRoot && n.type == 2 && hasCallback(n, profile.garagePresetCallback)) {
      if (n.style != 1 || i == 0)
        continue;
      const auto &marker = native[i - 1];
      if (marker.callback != n.callback || marker.owner != n.owner ||
          marker.value != n.value || marker.style != 0)
        continue;
      r.l = marker.rect.l >= -1.01f && marker.rect.l < r.l ? marker.rect.l : r.l;
      selectedPreset = profile.selectedColour && marker.colour == uintptr_t(imageBase + profile.selectedColour);
    }
    if (hasCallback(n, profile.replaysListCallback) && n.type == 0 && r.r - r.l > .2f)
      kind = ListKind::Replays; // Use the name column, which shares a callback.
    if (hasCallback(n, profile.serversListCallback) && n.type == 0)
      kind = ListKind::Servers;
    if (hasCallback(n, profile.modsListCallback) && n.type == 0)
      kind = ListKind::Mods;
    if (kind != ListKind::None &&
        (listOwner == 0 || (listOwner == n.owner && list.kind == kind))) {
      list.kind = kind;
      listOwner = n.owner;
      list.entries.push_back({int(items.size()), n.value, n.text});
    }
    items.push_back(
        {r, i, sig, n.type,
         optionsTab || (hasCallback(n, profile.garageTabCallback) && n.type == 0),
         selectedPreset || active});
  }
  for (auto &view : garageLists) {
    if (view.entries.empty())
      continue;
    const Rect &first = items[view.entries.front().item].rect;
    const Rect &last = items[view.entries.back().item].rect;
    for (int i = 1; i + 1 < count; ++i) {
      const auto &bar = native[i], &up = native[i - 1], &down = native[i + 1];
      if (bar.type != 42 || bar.owner != modal || bar.callback ||
          bar.text >= bar.extra || bar.extra > bar.style || bar.style > 100000 ||
          bar.extra - bar.text != view.entries.size() ||
          up.type != 49 || down.type != 50 || up.owner != modal ||
          down.owner != modal || up.value != bar.value || down.value != bar.value ||
          !validMenuRect(up.rect) || !validMenuRect(down.rect) ||
          up.rect.r <= last.r || up.rect.l - last.r > (view.kind == ListKind::Skins ? .3f : .007f) ||
          std::abs(up.rect.t - first.t) > .003f ||
          std::abs(down.rect.b - last.b) > .003f)
        continue;
      view.first = int(bar.text);
      view.visible = int(bar.extra - bar.text);
      view.total = int(bar.style);
      view.scrollUp = up.rect;
      view.scrollDown = down.rect;
      break;
    }
  }
  if (listOwner) {
    for (int i = 0; i < count; ++i) {
      const auto &n = native[i];
      if (n.type == 42 && n.owner == listOwner && !n.callback &&
          n.text < n.extra && n.extra <= n.style && n.style <= 100000 &&
          validMenuRect(n.rect)) {
        list.first = int(n.text);
        list.visible = int(n.extra - n.text);
        list.total = int(n.style);
        break;
      }
    }
    if (list.kind == ListKind::Mods) {
      const auto top = items[list.entries.front().item].rect.y();
      list.columns = std::max(1, int(std::count_if(list.entries.begin(), list.entries.end(),
                                      [&](const ListItem &entry) {
        return std::abs(items[entry.item].rect.y() - top) < .002f;
      })));
    }
  } else if (modal && !garageRoot && !garageViewer && !garageSkins &&
             !garageModal && !inGarageMode) {
    // Structural fallback when list callbacks are unknown (e.g. partial AoB):
    // match uniform modal-owned type-0 groups adjacent to a type-42 scrollbar.
    const auto fb = detectFallbackScrollbarList(native, count, modal, items);
    if (fb.found) {
      list.entries.reserve(fb.itemIndices.size());
      for (int idx : fb.itemIndices) {
        const auto &n = native[items[idx].id];
        list.entries.push_back({idx, n.value, n.text});
      }
      list.columns = fb.columns;
      list.kind = fb.isGrid ? ListKind::Mods : ListKind::Replays;
      list.first = fb.first;
      list.visible = fb.visible;
      list.total = fb.total;
    }
  }
  gatherCache.count = count;
  gatherCache.modal = modal;
  gatherCache.inGarageMode = inGarageMode;
  gatherCache.mainMenuSelection = mainMenuSelection;
  gatherCache.raceMenu = raceMenu;
  if (count > 0)
    std::memcpy(gatherCache.snapshot.data(), native, std::size_t(count) * sizeof(NativeItem));
  gatherCache.valid = true;
  return raceMenu;
}
static std::atomic<int> synthPointerX{0}, synthPointerY{0};
static std::atomic<int> synthPointerActualX{0}, synthPointerActualY{0};
static std::atomic<bool> synthPointerHasActual{false};
static std::atomic<ULONGLONG> synthPointerTick{0};

void recordSyntheticPointer(int screenX, int screenY) {
  synthPointerHasActual.store(false);
  synthPointerX.store(screenX);
  synthPointerY.store(screenY);
  synthPointerTick.store(GetTickCount64());
}

void moveSyntheticCursor(int screenX, int screenY) {
  recordSyntheticPointer(screenX, screenY);
  SetCursorPos(screenX, screenY);
  POINT actual{};
  if (GetCursorPos(&actual)) {
    synthPointerActualX.store(actual.x);
    synthPointerActualY.store(actual.y);
    synthPointerHasActual.store(true);
  }
}

bool isRecentSyntheticPointer(int screenX, int screenY, ULONGLONG now) {
  const auto prevTick = synthPointerTick.load();
  if (!prevTick || now < prevTick || now - prevTick > 250)
    return false;
  auto nearPoint = [&](int x, int y) {
    return std::abs(screenX - x) <= 6 && std::abs(screenY - y) <= 6;
  };
  if (nearPoint(synthPointerX.load(), synthPointerY.load()))
    return true;
  return synthPointerHasActual.load() &&
         nearPoint(synthPointerActualX.load(), synthPointerActualY.load());
}

int itemAtPoint(float clientX, float clientY, float width, float height) {
  if (width <= 0.f || height <= 0.f || items.empty())
    return -1;
  const float nx = (clientX / width) * 2.f - 1.f;
  const float ny = (clientY / height) * 2.f - 1.f;
  int best = -1;
  float bestArea = std::numeric_limits<float>::max();
  for (int i = 0; i < int(items.size()); ++i) {
    const auto &r = items[i].rect;
    if (nx >= r.l && nx <= r.r && ny >= r.t && ny <= r.b) {
      const float area = (r.r - r.l) * (r.b - r.t);
      if (area < bestArea) {
        bestArea = area;
        best = i;
      }
    }
  }
  return best;
}

int nearestItemToPoint(float clientX, float clientY, float width, float height) {
  if (width <= 0.f || height <= 0.f || items.empty())
    return -1;
  const float nx = (clientX / width) * 2.f - 1.f;
  const float ny = (clientY / height) * 2.f - 1.f;
  int best = 0;
  float bestDist = std::numeric_limits<float>::max();
  for (int i = 0; i < int(items.size()); ++i) {
    const auto &r = items[i].rect;
    const float cx = std::clamp(nx, r.l, r.r);
    const float cy = std::clamp(ny, r.t, r.b);
    const float dx = nx - cx, dy = ny - cy;
    const float d2 = dx * dx + dy * dy;
    if (d2 < bestDist) {
      bestDist = d2;
      best = i;
    }
  }
  return best;
}

void releaseMouse() {
  if (mouseDown.exchange(false)) {
    INPUT i{};
    i.type = INPUT_MOUSE;
    i.mi.dwFlags = MOUSEEVENTF_LEFTUP;
    i.mi.dwExtraInfo = syntheticInputTag;
    SendInput(1, &i, sizeof(i));
  }
  cursorDragging.store(false);
  viewerDrag.store(false);
  colourDragging.store(false);
}
void clickAt(float x, float y, bool right, bool hold) {
  if (GetForegroundWindow() != window)
    return;
  RECT r{};
  if (!GetClientRect(window, &r) || r.right <= 0 || r.bottom <= 0)
    return;
  POINT p{LONG(std::clamp(x, 0.f, float(r.right - 1))),
          LONG(std::clamp(y, 0.f, float(r.bottom - 1)))};
  ClientToScreen(window, &p);
  moveSyntheticCursor(p.x, p.y);
  INPUT i{};
  i.type = INPUT_MOUSE;
  i.mi.dwFlags = right ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_LEFTDOWN;
  i.mi.dwExtraInfo = syntheticInputTag;
  SendInput(1, &i, sizeof(i));
  if (right) {
    i.mi.dwFlags = MOUSEEVENTF_RIGHTUP;
    i.mi.dwExtraInfo = syntheticInputTag;
    SendInput(1, &i, sizeof(i));
  } else {
    mouseDown = true;
    cursorDragging = hold;
    mouseRelease = ImGui::GetTime() + .075;
  }
}
void activate(const Item &item, float width, float height) {
  clickAt((item.rect.x() + 1) * .5f * width,
          (item.rect.y() + 1) * .5f * height);
  gate.blocked = 0xffff;
  stickArmed = false;
  if (cfg.diagnostics)
    log("Activate native item %d (%.3f, %.3f)", item.id, item.rect.x(),
        item.rect.y());
}
void wheel(int amount) {
  if (GetForegroundWindow() != window)
    return;
  INPUT i{};
  i.type = INPUT_MOUSE;
  i.mi.dwFlags = MOUSEEVENTF_WHEEL;
  i.mi.mouseData = (DWORD)amount;
  i.mi.dwExtraInfo = syntheticInputTag;
  SendInput(1, &i, sizeof(i));
}
POINT moveMenuCursor(float rx, float ry, float width, float height, float dt,
                     bool hoverAssist, int *hoveredOut) {
  POINT p{};
  GetCursorPos(&p);
  ScreenToClient(window, &p);
  const int initialHovered = hoverAssist ? itemAtPoint(float(p.x), float(p.y), width, height) : -1;
  const float speed = cfg.cursorSpeed * cursorSpeedScale(initialHovered >= 0);
  p.x = LONG(std::clamp(p.x + rx * speed * dt, 0.f, width - 1));
  p.y = LONG(std::clamp(p.y - ry * speed * dt, 0.f, height - 1));
  const int hovered = hoverAssist ? itemAtPoint(float(p.x), float(p.y), width, height) : -1;
  if (hoveredOut)
    *hoveredOut = hovered;
  if (hovered >= 0 && hovered < int(items.size())) {
    const auto &hr = items[hovered].rect;
    ImGui::GetForegroundDrawList()->AddRect(
        {(hr.l + 1) * width * .5f, (hr.t + 1) * height * .5f},
        {(hr.r + 1) * width * .5f, (hr.b + 1) * height * .5f},
        IM_COL32(65, 255, 196, 165), 3, 0, 2);
  }
  ImGui::GetForegroundDrawList()->AddCircle({float(p.x), float(p.y)}, 8,
                                            IM_COL32(70, 255, 205, 255), 0, 2);
  if ((rx || ry) && GetForegroundWindow() == window) {
    POINT screen = p;
    ClientToScreen(window, &screen);
    moveSyntheticCursor(screen.x, screen.y);
  }
  return p;
}
int listSlot(int item, const ListView &view) {
  const auto it = std::find_if(view.entries.begin(), view.entries.end(),
                               [&](const ListItem &entry) { return entry.item == item; });
  return it == view.entries.end() ? -1 : int(it - view.entries.begin());
}
std::string nativeLabel(uintptr_t addressValue) {
  if (!addressValue)
    return {};
  const auto cached = labelCache.find(addressValue);
  if (cached != labelCache.end())
    return cached->second;
  // Only the verified list label descriptors carry plain text here.
  MEMORY_BASIC_INFORMATION region{};
  auto address = reinterpret_cast<const char *>(addressValue);
  if (!VirtualQuery(address, &region, sizeof(region)) ||
      region.State != MEM_COMMIT || (region.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
    return {};
  auto room = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize - addressValue;
  char name[128]{};
  auto size = std::min(sizeof(name) - 1, size_t(room));
  if (!ReadProcessMemory(GetCurrentProcess(), address, name, size, nullptr))
    return {};
  std::string result(name);
  if (labelCache.size() < 256)
    labelCache.emplace(addressValue, result);
  return result;
}
static unsigned listLabel(const ListItem &entry) {
  auto name = nativeLabel(entry.text);
  if (name.empty())
    return 0;
  unsigned hash = 2166136261u;
  for (unsigned char c : name)
    hash = (hash ^ c) * 16777619u;
  return hash;
}
void rememberList(int slot) {
  const auto &entry = list.entries[slot];
  auto &saved = listSelections[size_t(list.kind)];
  saved = {entry.value, listLabel(entry), list.first};
}
int restoreList() {
  const auto &saved = listSelections[size_t(list.kind)];
  if (!saved.labelHash)
    return -1;
  for (int slot = 0; slot < int(list.entries.size()); ++slot)
    if (list.entries[slot].value == saved.value &&
        listLabel(list.entries[slot]) == saved.labelHash)
      return slot;
  int match = -1;
  for (int slot = 0; slot < int(list.entries.size()); ++slot)
    if (listLabel(list.entries[slot]) == saved.labelHash) {
      if (match >= 0)
        return -1;
      match = slot;
    }
  return match;
}
void cancelListScroll() {
  scrollTarget = -1;
  restoreAfterScroll = false;
  sentOffset = -1;
  scrollDirection = 0;
  scrollSteps = 0;
}
void beginListScroll(int target, int slot, ListKind kind) {
  const auto &view = kind >= ListKind::Setups ? garageList(kind) : list;
  if (target == view.first) {
    cancelListScroll();
    return;
  }
  scrollTarget = target;
  scrollSlot = slot;
  scrollKind = kind;
  sentOffset = -1;
  scrollDirection = target > view.first ? 1 : -1;
  scrollSteps = 0;
}
static void positionListPointer(float width, float height) {
  if (GetForegroundWindow() != window || list.entries.empty())
    return;
  RECT r{};
  if (!GetClientRect(window, &r) || r.right <= 0 || r.bottom <= 0)
    return;
  const auto &first = items[list.entries.front().item].rect;
  const auto &last = items[list.entries.back().item].rect;
  const float cx = (first.x() + 1.f) * width * .5f;
  const float cy = (first.y() + last.y() + 2.f) * height * .25f;
  POINT point{LONG(std::clamp(cx, 0.f, float(r.right - 1))),
              LONG(std::clamp(cy, 0.f, float(r.bottom - 1)))};
  ClientToScreen(window, &point);
  moveSyntheticCursor(point.x, point.y);
}
void updateListScroll(float width, float height, double time) {
  if (scrollTarget < 0)
    return;
  const bool garage = scrollKind >= ListKind::Setups;
  const auto &view = garage ? garageList(scrollKind) : list;
  if (view.kind != scrollKind || view.entries.empty()) {
    cancelListScroll();
    return;
  }
  if (!view.total ||
      listScrollComplete(view.first, scrollTarget, scrollDirection, scrollSteps) ||
      listScrollReversed(sentOffset, view.first, scrollDirection) ||
      (view.first == sentOffset && time - scrollSentAt >= .26)) {
    const int restored = restoreAfterScroll ? restoreList() : -1;
    int slot = restored;
    if (slot < 0)
      slot = std::min(scrollSlot, int(view.entries.size()) - 1);
    selected = view.entries[slot].item;
    if (!garage && (!restoreAfterScroll || restored >= 0))
      rememberList(slot);
    cancelListScroll();
    return;
  }
  if (view.first == sentOffset || time - scrollSentAt < .016)
    return;
  if (garage) {
    if (mouseDown)
      return;
    const auto &arrow = scrollDirection > 0 ? view.scrollDown : view.scrollUp;
    clickAt((arrow.x() + 1) * width * .5f, (arrow.y() + 1) * height * .5f);
    sentOffset = view.first;
    scrollSentAt = time;
    ++scrollSteps;
    return;
  }
  if (sentOffset == -1) {
    // The mods grid routes the wheel by the last processed mouse position.
    // Move inside it and let the window process that move before scrolling.
    positionListPointer(width, height);
    sentOffset = -2;
    scrollSentAt = time;
    return;
  }
  wheel(scrollDirection > 0 ? -WHEEL_DELTA : WHEEL_DELTA);
  sentOffset = list.first;
  scrollSentAt = time;
  ++scrollSteps;
}
const ListView &focusedList() {
  for (const auto &view : garageLists)
    if (listSlot(selected, view) >= 0)
      return view;
  return list;
}
bool moveList(Direction direction) {
  const auto &view = focusedList();
  const int slot = listSlot(selected, view);
  if (slot < 0)
    return false;
  if (direction == Direction::Left || direction == Direction::Right) {
    const int next = slot + (direction == Direction::Left ? -1 : 1);
    if (view.columns <= 1 || next < 0 || next >= int(view.entries.size()) ||
        next / view.columns != slot / view.columns)
      return false;
    selected = view.entries[next].item;
    return true;
  }
  const int step = direction == Direction::Up ? -1 : 1;
  const int row = slot / view.columns;
  int next = (row + step) * view.columns;
  if (next >= 0 && next < int(view.entries.size())) {
    next = std::min(next + slot % view.columns, int(view.entries.size()) - 1);
    selected = view.entries[next].item;
    return true;
  }
  const int rowStep =
      (view.columns > 1 && int(view.entries.size()) == view.visible) ? view.columns : 1;
  const int maxFirst = std::max(0, view.total - view.visible);
  const int target = std::clamp(view.first + step * rowStep, 0, maxFirst);
  if (!view.total || target == view.first)
    return false;
  beginListScroll(target, slot, view.kind);
  return true;
}
bool isGarageColourSlider(const LfsBuildProfile &profile, const Item &item) {
  if ((!garageRoot && !garageViewer) ||
      (item.nativeType != 38 && item.nativeType != 39) ||
      !profile.buttonTable)
    return false;
  const auto *native = reinterpret_cast<const NativeItem *>(imageBase + profile.buttonTable);
  const auto &entry = native[item.id];
  return hasCallback(entry, profile.garageColourSlider1) ||
         hasCallback(entry, profile.garageColourSlider2) ||
         hasCallback(entry, profile.garageViewerSlider);
}
int garageEntryFocus(const LfsBuildProfile &profile) {
  if (garageSkins) {
    const auto &view = garageList(ListKind::Skins);
    for (const auto &row : view.entries)
      if (!lastGarageSkin.empty() &&
          _stricmp(nativeLabel(row.text).c_str(), lastGarageSkin.c_str()) == 0)
        return row.item;
    if (!view.entries.empty())
      return view.entries.front().item;
    return -1;
  }
  const auto *native = reinterpret_cast<const NativeItem *>(imageBase + profile.buttonTable);
  for (int i = 0; i < int(items.size()); ++i) {
    const auto &n = native[items[i].id];
    if (n.callback == garageReturnCallback && n.type == garageReturnType &&
        n.value == garageReturnValue)
      return i;
  }
  for (const auto &row : garageList(ListKind::Setups).entries)
    if (items[row.item].active)
      return row.item;
  return -1;
}
int findShortcutItem(const LfsBuildProfile &profile, const ShortcutTarget &target,
                            uintptr_t owner) {
  if (!target.callback) {
    const auto &setups = garageList(ListKind::Setups).entries;
    const auto active = std::find_if(setups.begin(), setups.end(),
                                    [](const ListItem &row) { return items[row.item].active; });
    return active != setups.end() ? active->item
           : setups.empty() ? -1 : setups.front().item;
  }
  const auto callbackRva = resolveProfileRva(profile, target.callback);
  if (!callbackRva || !profile.buttonTable)
    return -1;
  const auto *native = reinterpret_cast<const NativeItem *>(imageBase + profile.buttonTable);
  for (int i = 0; i < int(items.size()); ++i) {
    const auto &n = native[items[i].id];
    if (n.owner == owner && hasCallback(n, callbackRva) &&
        n.type == target.type && n.value == target.value)
      return i;
  }
  return -1;
}
const ShortcutMenu &shortcutMenu(ShortcutScreen screen) {
  return shortcutMenus[std::size_t(screen)];
}
ShortcutScreen findShortcutScreen(const LfsBuildProfile &profile, uintptr_t modal,
                                         bool raceMenu) {
  if (!modal)
    return ShortcutScreen::None;
  if (mainMenuInitial >= 0)
    return ShortcutScreen::Main;
  if (raceMenu)
    return ShortcutScreen::Race;
  if (optionsInitial >= 0)
    return ShortcutScreen::Options;
  if (garageRoot)
    return ShortcutScreen::Garage;
  const auto &garage = shortcutMenu(ShortcutScreen::SinglePlayer).targets[1];
  return findShortcutItem(profile, garage, modal) >= 0 ? ShortcutScreen::SinglePlayer
                                                       : ShortcutScreen::None;
}
static constexpr ShortcutTarget axesTab{L"axes", axesLabel, &LfsBuildProfile::controlsTabCallback, 0, 5};
static constexpr ShortcutTarget driverTab{L"driver", {"Sürücü", "Driver"}, &LfsBuildProfile::optionsNativeSelect, 4, 6};

int nativeClutchItem(const LfsBuildProfile &profile, uintptr_t modal) {
  if (!profile.autoClutchCallback || !profile.buttonTable)
    return -1;
  if (profile.autoClutchValue) {
    // Verified builds expose this toggle only when the current car and gearbox support it.
    const ShortcutTarget toggle{L"auto-clutch", clutchLabel, &LfsBuildProfile::autoClutchCallback, 23,
                                unsigned(uintptr_t(imageBase) + profile.autoClutchValue)};
    return findShortcutItem(profile, toggle, modal);
  }
  const auto *native = reinterpret_cast<const NativeItem *>(imageBase + profile.buttonTable);
  return findAutoClutchItemIndex(native, 1024, items, modal, uintptr_t(imageBase),
                                 profile.autoClutchCallback, 0);
}

static bool editableGarageColourSelected() {
  const auto &colours = garageList(ListKind::Colours).entries;
  return std::any_of(colours.begin(), colours.end(),
                     [](const ListItem &colour) { return items[colour.item].active; });
}

int favoriteItem(const LfsBuildProfile &profile, FavoritePage destination,
                        ShortcutScreen source, uintptr_t modal) {
  switch (destination) {
  case FavoritePage::Options:
    if (source == ShortcutScreen::Main)
      return findShortcutItem(profile, shortcutMenu(source).targets[2], modal);
    if (source == ShortcutScreen::Race)
      return findShortcutItem(profile, shortcutMenu(source).targets[3], modal);
    break;
  case FavoritePage::Controls: {
    const auto &menu = shortcutMenu(ShortcutScreen::Options);
    const auto ownerRva = resolveProfileRva(profile, menu.ownerRva);
    return ownerRva ? findShortcutItem(profile, menu.targets[1], uintptr_t(imageBase) + ownerRva) : -1;
  }
  case FavoritePage::Driver: {
    const auto ownerRva = resolveProfileRva(profile, shortcutMenu(ShortcutScreen::Options).ownerRva);
    return ownerRva ? findShortcutItem(profile, driverTab, uintptr_t(imageBase) + ownerRva) : -1;
  }
  case FavoritePage::Axes:
    return findShortcutItem(profile, axesTab, modal);
  case FavoritePage::Colours:
    if (editableGarageColourSelected())
      return findShortcutItem(profile, shortcutMenu(ShortcutScreen::Garage).targets[3], modal);
    break;
  case FavoritePage::Skins:
    if (editableGarageColourSelected())
      return findShortcutItem(profile, shortcutMenu(ShortcutScreen::Garage).targets[5], modal);
    break;
  default:
    break;
  }
  return -1;
}

FavoritePage favoritePage(const LfsBuildProfile &profile, Favorite favorite,
                                 ShortcutScreen source, uintptr_t sourceOwner,
                                 ShortcutScreen screen, uintptr_t modal) {
  if (items.empty())
    return FavoritePage::Transition;
  if (favorite == Favorite::Skins) {
    if (garageSkins)
      return FavoritePage::Skins;
    if (screen != ShortcutScreen::Garage || modal != sourceOwner)
      return FavoritePage::Other;
    const int colours = favoriteItem(profile, FavoritePage::Colours, source, modal);
    return colours >= 0 && items[colours].active ? FavoritePage::Colours
                                                 : FavoritePage::Garage;
  }
  if (screen == source && screen != ShortcutScreen::Options && modal == sourceOwner)
    return FavoritePage::Entry;
  // Options draws the current page before its fixed-owner category bar. The
  // modal points to the page itself and changes when a category is selected.
  if (screen != ShortcutScreen::Options || optionsInitial < 0 ||
      !items[optionsInitial].active || !profile.buttonTable)
    return FavoritePage::Other;
  const auto *native = reinterpret_cast<const NativeItem *>(imageBase + profile.buttonTable);
  const bool ownsPage = std::any_of(items.begin(), items.begin() + optionsInitial,
      [&](const Item &item) { return native[item.id].owner == modal; });
  if (!ownsPage)
    return FavoritePage::Other;
  if (favorite == Favorite::Clutch) {
    const int driver = favoriteItem(profile, FavoritePage::Driver, source, modal);
    return driver >= 0 && items[driver].active ? FavoritePage::Driver : FavoritePage::Options;
  }
  const int controls = favoriteItem(profile, FavoritePage::Controls, source, modal);
  if (controls >= 0 && items[controls].active)
    return pedalCalibration ? FavoritePage::Axes : FavoritePage::Controls;
  return FavoritePage::Options;
}

ResolvedShortcuts findMenuShortcuts(const LfsBuildProfile &profile,
                                           ShortcutScreen screen, uintptr_t modal) {
  if (screen == ShortcutScreen::None)
    return {};
  const auto index = std::size_t(screen);
  const auto &menu = shortcutMenus[index];
  const auto ownerRva = resolveProfileRva(profile, menu.ownerRva);
  const auto owner = ownerRva ? uintptr_t(imageBase) + ownerRva : modal;
  return resolveShortcuts(menu, cfg.shortcuts[index], [&](const ShortcutTarget &target) {
    if (target.favorite != Favorite::None) {
      const auto page = favoritePage(profile, target.favorite, screen, modal, screen, modal);
      return favoriteItem(profile, nextFavoritePage(target.favorite, page), screen, modal);
    }
    return findShortcutItem(profile, target, owner);
  });
}
void adjustGarageColour(const LfsBuildProfile &profile, const Item &item,
                               int direction, float width, float height) {
  if (!profile.buttonTable)
    return;
  const auto *native = reinterpret_cast<const NativeItem *>(imageBase + profile.buttonTable);
  const auto &control = native[item.id];
  if (!control.extra || control.extra > 255)
    return;
  unsigned char rgb[3]{};
  if (!ReadProcessMemory(GetCurrentProcess(),
                         reinterpret_cast<const void *>(control.value), rgb,
                         item.nativeType == 38 ? 1 : 3, nullptr))
    return;
  const unsigned current = std::max({rgb[0], rgb[1], rgb[2]});
  if (current > control.extra ||
      (direction < 0 && !current) ||
      (direction > 0 && current == control.extra))
    return;
  const auto r = item.rect;
  const auto t = colourSliderPosition(current, control.extra, direction);
  // The colored bar has a small inset for the native thumb.
  const float left = (r.l + 1) * width * .5f;
  const float right = (r.r + 1) * width * .5f;
  const float inset = std::min((r.b - r.t) * height * .25f, (right - left) * .1f);
  const float span = right - left - 2 * inset;
  const float y = (r.y() + 1) * height * .5f;
  clickAt(left + inset + span * (float(current) / control.extra), y, false, true);
  if (cursorDragging) {
    colourDestination = {std::lround(left + inset + span * t), std::lround(y)};
    ClientToScreen(window, &colourDestination);
    colourDragging = true;
    colourMoved = false;
    colourDragTime = ImGui::GetTime() + .025;
  }
}
void moveGarageViewer(float x, float y, int zoom, float width,
                             float height, float dt, double time) {
  static double lastZoom = -1;
  static int lastDirection = 0;
  static float dragX = 0, dragY = 0;
  const float middleX = width * .5f, middleY = (viewerArea.y() + 1) * height * .5f;
  const float bottom = (viewerArea.b + 1) * height * .5f;
  if (bottom < 64 || GetForegroundWindow() != window)
    return;
  if (x || y) {
    if (!viewerDrag && !mouseDown) {
      dragX = middleX;
      dragY = middleY;
      clickAt(dragX, dragY, false, true);
      viewerDrag.store(cursorDragging.load());
    } else if (viewerDrag) {
      dragX += x * width * .28f * dt;
      dragY -= y * height * .28f * dt;
      if (dragX <= 8 || dragX >= width - 8 || dragY <= 8 || dragY >= bottom - 8) {
        // Restart the drag in the free viewing area on the next frame.
        releaseMouse();
      } else {
        POINT target{std::lround(dragX), std::lround(dragY)};
        ClientToScreen(window, &target);
        moveSyntheticCursor(target.x, target.y);
      }
    }
  } else if (viewerDrag) {
    releaseMouse();
  }
  if (zoom && (zoom != lastDirection || time >= lastZoom + .14)) {
    if (!mouseDown) {
      POINT target{std::lround(middleX), std::lround(middleY)};
      ClientToScreen(window, &target);
      moveSyntheticCursor(target.x, target.y);
    }
    wheel(zoom * WHEEL_DELTA);
    lastZoom = time;
  }
  lastDirection = zoom;
}
static std::atomic<ULONGLONG> synthKeyTick{0};
void recordSyntheticKey() {
  synthKeyTick.store(GetTickCount64());
}
bool isRecentSyntheticKey(ULONGLONG now) {
  const auto prev = synthKeyTick.load();
  return prev != 0 && now - prev <= 120;
}
void character(wchar_t ch) {
  if (GetForegroundWindow() != window)
    return;
  INPUT i[2]{};
  for (auto &e : i) {
    e.type = INPUT_KEYBOARD;
    e.ki.wScan = ch;
    e.ki.dwFlags = KEYEVENTF_UNICODE;
    e.ki.dwExtraInfo = syntheticInputTag;
  }
  i[1].ki.dwFlags |= KEYEVENTF_KEYUP;
  recordSyntheticKey();
  SendInput(2, i, sizeof(INPUT));
}
struct PendingKey {
  WORD vk;
  ULONGLONG until;
};
static std::mutex pendingKeysMutex;
static std::vector<PendingKey> pendingKeys;
void releaseKeys(bool all) {
  std::vector<WORD> toRelease;
  const auto now = GetTickCount64();
  {
    std::lock_guard<std::mutex> lock(pendingKeysMutex);
    for (auto it = pendingKeys.begin(); it != pendingKeys.end();) {
      if (all || now >= it->until) {
        toRelease.push_back(it->vk);
        it = pendingKeys.erase(it);
      } else
        ++it;
    }
  }
  for (WORD vk : toRelease) {
    INPUT i{};
    i.type = INPUT_KEYBOARD;
    i.ki.wVk = vk;
    i.ki.dwFlags = KEYEVENTF_KEYUP;
    i.ki.dwExtraInfo = syntheticInputTag;
    SendInput(1, &i, sizeof(i));
  }
}
void localKey(WORD vk) {
  if (GetForegroundWindow() != window)
    return;
  {
    std::lock_guard<std::mutex> lock(pendingKeysMutex);
    for (const auto &key : pendingKeys)
      if (key.vk == vk)
        return;
  }
  INPUT i{};
  i.type = INPUT_KEYBOARD;
  i.ki.wVk = vk;
  i.ki.dwExtraInfo = syntheticInputTag;
  recordSyntheticKey();
  if (SendInput(1, &i, sizeof(i))) {
    std::lock_guard<std::mutex> lock(pendingKeysMutex);
    for (const auto &key : pendingKeys)
      if (key.vk == vk)
        return;
    pendingKeys.push_back({vk, GetTickCount64() + 75});
  }
}
} // namespace pad
