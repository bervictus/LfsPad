#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace pad {
// Assigning an occupied button swaps the two actions, preserving access to all
// actions while the user edits a mapping.
template <std::size_t N>
inline void rebind(std::array<int, N> &bindings, int action, int button) {
  for (int i = 0; i < int(bindings.size()); ++i)
    if (i != action && bindings[i] == button)
      bindings[i] = bindings[action];
  bindings[action] = button;
}
struct BindingCapture {
  enum class Phase { Idle, Release, Ready };
  Phase phase = Phase::Idle;

  void begin() { phase = Phase::Release; }
  void cancel() { phase = Phase::Idle; }
  bool active() const { return phase != Phase::Idle; }

  template <std::size_t N>
  int update(std::uint16_t buttons,
             const std::array<std::uint16_t, N> &assignable) {
    if (!active())
      return -1;
    int button = -1;
    for (int i = 0; i < int(assignable.size()); ++i) {
      if (!(buttons & assignable[i]))
        continue;
      if (button >= 0) {
        phase = Phase::Release;
        return -1;
      }
      button = i;
    }
    if (button < 0) {
      phase = Phase::Ready;
      return -1;
    }
    if (phase != Phase::Ready)
      return -1;
    cancel();
    return button;
  }
};
struct NativeButtonAssignmentGate {
  bool armed = false;

  bool update(bool assigning, bool reset, std::uint16_t buttons) {
    if (!assigning || reset)
      armed = false;
    if (assigning && !buttons)
      armed = true;
    return armed;
  }
};

struct Rect {
  float l, t, r, b;
  float x() const { return (l + r) * .5f; }
  float y() const { return (t + b) * .5f; }
};
inline float colourSliderPosition(unsigned component, unsigned maximum,
                                  int direction) {
  if (!maximum)
    return .5f;
  const float value = float(component) / float(maximum);
  return std::clamp(value + direction * .025f, .001f, .999f);
}
inline constexpr unsigned rightStickMask = 1u << 16;
inline constexpr unsigned triggerAxisMask = 1u << 17;
inline constexpr unsigned leftStickMask = 1u << 18;
inline constexpr unsigned drivingPovMask = 1u << 19;
// On return to driving, suppress only controls that were already held.
// Fresh inputs are never added to a drain after the menu has closed.
struct InputDrain {
  unsigned held = 0;
  unsigned update(bool valid, bool capturing, unsigned current) {
    held = !valid ? 0 : capturing ? current : held & current;
    return held;
  }
};
struct GarageViewInput {
  bool armed = false;
  unsigned heldAxes = 0;

  unsigned update(bool viewer, bool reset, bool stickMoved, bool triggerHeld) {
    if (reset || !viewer)
      armed = false;
    const unsigned moved = (stickMoved ? rightStickMask : 0) |
                           (triggerHeld ? triggerAxisMask : 0);
    if (viewer && !moved && !reset)
      armed = true;
    heldAxes = viewer ? moved : heldAxes & moved;
    return viewer ? rightStickMask | triggerAxisMask : heldAxes;
  }
};
struct Item {
  Rect rect{};
  int id = 0;
  std::uint32_t signature = 0;
  unsigned nativeType = 0;
  bool tab = false, active = false;
  bool focusable = true;
};
inline float rectWidth(const Rect &r) { return std::max(0.f, r.r - r.l); }
inline float rectHeight(const Rect &r) { return std::max(0.f, r.b - r.t); }
inline float rectArea(const Rect &r) { return rectWidth(r) * rectHeight(r); }
enum class Direction { Up, Down, Left, Right };
inline int menuShortcutDirection(unsigned heldDirections, unsigned pressedDirections) {
  constexpr unsigned directions = 0xf;
  heldDirections &= directions;
  if (!heldDirections || (heldDirections & (heldDirections - 1)) ||
      !(heldDirections & pressedDirections))
    return -1;
  for (int i = 0; i < 4; ++i)
    if (heldDirections == (1u << i))
      return i;
  return -1;
}
struct ShortcutInputDrain {
  bool stickHeld = false;
  std::uint16_t buttonsHeld = 0;

  void update(bool editor, bool panel, bool stickMoved, std::uint16_t editorButtons) {
    stickHeld = stickMoved && (stickHeld || editor || panel);
    buttonsHeld = editor ? editorButtons : buttonsHeld & editorButtons;
  }
};
inline std::int32_t axisCenter(std::int32_t minimum, std::int32_t maximum) {
  return std::int32_t(minimum + (std::int64_t(maximum) - minimum + 1) / 2);
}
inline std::int32_t pedalAxis(std::uint8_t trigger, std::int32_t minimum,
                            std::int32_t maximum, bool suppressed) {
  const auto span = std::int64_t(maximum) - minimum;
  return std::int32_t(minimum + (suppressed ? 0 : (span * trigger + 127) / 255));
}
inline float axisFraction(std::int32_t value, std::int32_t minimum,
                         std::int32_t maximum) {
  const auto center = axisCenter(minimum, maximum);
  const auto delta = std::int64_t(value) - center;
  const auto span = delta < 0 ? std::int64_t(center) - minimum
                              : std::int64_t(maximum) - center;
  return span > 0 ? std::clamp(float(delta) / float(span), -1.f, 1.f) : 0.f;
}
inline int nextTab(const std::vector<Item> &items, int direction) {
  int first = -1, last = -1, active = -1, before = -1, after = -1;
  for (int i = 0; i < int(items.size()); ++i)
    if (items[i].tab) {
      if (first < 0)
        first = i;
      if (items[i].active || active < 0) {
        active = i;
        before = last;
        after = -1;
      } else if (after < 0)
        after = i;
      last = i;
    }
  if (first == last)
    return -1;
  return direction < 0 ? (before >= 0 ? before : last)
                       : (after >= 0 ? after : first);
}
inline int sliderArrow(const std::vector<Item> &items, int selected,
                       int direction) {
  if (selected < 0 || selected >= int(items.size()) ||
      items[selected].nativeType != 40)
    return -1;
  int id = items[selected].id + direction;
  for (int i = 0; i < int(items.size()); ++i)
    if (items[i].id == id && items[i].nativeType == (direction < 0 ? 44u : 43u))
      return i;
  return -1;
}
inline void markAuxiliaryMenuItems(std::vector<Item> &items, bool hasScrollableList) {
  for (int i = 0; i < int(items.size()); ++i) {
    if (items[i].nativeType != 40)
      continue;
    const int dec = sliderArrow(items, i, -1);
    if (dec >= 0)
      items[dec].focusable = false;
    const int inc = sliderArrow(items, i, 1);
    if (inc >= 0)
      items[inc].focusable = false;
  }
  if (hasScrollableList) {
    for (auto &item : items)
      if (item.nativeType == 49 || item.nativeType == 50)
        item.focusable = false;
  }
  if (!items.empty() &&
      std::none_of(items.begin(), items.end(), [](const Item &item) { return item.focusable; })) {
    for (auto &item : items)
      item.focusable = true;
  }
}
inline bool isBottomCornerAction(const std::vector<Item> &items, int index) {
  if (index < 0 || index >= int(items.size()) || items[index].tab)
    return false;
  const Rect &r = items[index].rect;
  const float w = rectWidth(r), h = rectHeight(r);
  if (r.b < 0.84f || r.t < 0.72f || h < 0.06f || h > 0.26f || w < 0.14f || w > 0.70f)
    return false;
  for (int j = 0; j < int(items.size()); ++j) {
    if (j == index || !items[j].focusable)
      continue;
    const Rect &other = items[j].rect;
    if (other.b <= r.t + 0.05f && r.t - other.b <= 0.08f &&
        std::abs(other.l - r.l) < 0.03f && std::abs(other.r - r.r) < 0.03f &&
        std::abs(rectHeight(other) - h) < 0.04f)
      return false;
  }
  return true;
}
inline std::vector<int> bottomActionButtons(const std::vector<Item> &items) {
  const bool anyFocusable =
      std::any_of(items.begin(), items.end(), [](const Item &item) { return item.focusable; });
  std::vector<int> bottoms;
  for (int i = 0; i < int(items.size()); ++i)
    if ((!anyFocusable || items[i].focusable) && isBottomCornerAction(items, i))
      bottoms.push_back(i);
  std::sort(bottoms.begin(), bottoms.end(), [&](int ia, int ib) {
    const float xa = items[ia].rect.x(), xb = items[ib].rect.x();
    return std::abs(xa - xb) > 0.002f ? xa < xb : ia < ib;
  });
  return bottoms;
}
inline int initialMenuFocus(const std::vector<Item> &items) {
  if (items.empty())
    return -1;
  const bool anyFocusable =
      std::any_of(items.begin(), items.end(), [](const Item &item) { return item.focusable; });
  bool anyNonBottom = false;
  for (int i = 0; i < int(items.size()); ++i)
    if ((!anyFocusable || items[i].focusable) && !isBottomCornerAction(items, i)) {
      anyNonBottom = true;
      break;
    }
  float maxArea = 0.f;
  for (int i = 0; i < int(items.size()); ++i)
    if ((!anyFocusable || items[i].focusable) &&
        (!anyNonBottom || !isBottomCornerAction(items, i)))
      maxArea = std::max(maxArea, rectArea(items[i].rect));
  const float threshold = maxArea > 1e-6f ? maxArea * 0.85f : -1.f;
  int best = -1;
  for (int i = 0; i < int(items.size()); ++i) {
    if (anyFocusable && !items[i].focusable)
      continue;
    if (anyNonBottom && isBottomCornerAction(items, i))
      continue;
    if (rectArea(items[i].rect) < threshold)
      continue;
    if (best < 0) {
      best = i;
      continue;
    }
    if (items[i].active != items[best].active) {
      if (items[i].active)
        best = i;
      continue;
    }
    const auto &a = items[i].rect, &b = items[best].rect;
    const bool better = std::abs(a.y() - b.y()) > 0.03f ? a.y() < b.y() : a.x() < b.x();
    if (better)
      best = i;
  }
  return best >= 0 ? best : 0;
}
// Prefer aligned neighbours with balanced priority toward larger buttons.
inline int neighbour(const std::vector<Item> &items, int selected,
                     Direction dir) {
  if (items.empty())
    return -1;
  const bool anyFocusable =
      std::any_of(items.begin(), items.end(), [](const Item &item) { return item.focusable; });
  if (selected < 0 || selected >= int(items.size()))
    return initialMenuFocus(items);
  float maxArea = 0.f;
  for (const auto &item : items)
    if (!anyFocusable || item.focusable)
      maxArea = std::max(maxArea, rectArea(item.rect));
  auto a = items[selected].rect;
  float best = std::numeric_limits<float>::max();
  int result = selected;
  for (int i = 0; i < int(items.size()); ++i) {
    if (i == selected || (anyFocusable && !items[i].focusable))
      continue;
    auto b = items[i].rect;
    float dx = b.x() - a.x(), dy = b.y() - a.y();
    bool vertical = dir == Direction::Up || dir == Direction::Down;
    float forward = vertical ? dy : dx,
          side = vertical ? std::abs(dx) : std::abs(dy);
    if (dir == Direction::Up || dir == Direction::Left)
      forward = -forward;
    if (forward < .002f)
      continue;
    bool overlap =
        vertical ? (b.r > a.l && b.l < a.r) : (b.b > a.t && b.t < a.b);
    float gap = 0.f;
    if (!overlap)
      gap = vertical ? std::max(0.f, std::max(a.l - b.r, b.l - a.r))
                     : std::max(0.f, std::max(a.t - b.b, b.t - a.b));
    const float relArea = maxArea > 1e-6f ? std::clamp(rectArea(b) / maxArea, 0.f, 1.f) : 1.f;
    float score = forward + side * 2.5f + (overlap ? 0.f : (0.35f + gap * 4.0f));
    score -= 0.06f * std::sqrt(relArea);
    if (!overlap && relArea < 0.14f)
      score += 0.08f;
    if (score < best) {
      best = score;
      result = i;
    }
  }
  return result;
}
struct BottomJumpResult {
  int target = -1;
  int nextReturnItem = -1;
};
enum class BottomJumpHints : unsigned char { None = 0, LeftOnly = 1, RightOnly = 2, Both = 3 };
inline BottomJumpHints bottomJumpHints(const std::vector<Item> &items) {
  const auto bottoms = bottomActionButtons(items);
  if (bottoms.empty())
    return BottomJumpHints::None;
  if (bottoms.size() >= 2)
    return BottomJumpHints::Both;
  return items[bottoms[0]].rect.x() < 0.f ? BottomJumpHints::LeftOnly
                                          : BottomJumpHints::RightOnly;
}
inline BottomJumpResult jumpBottomAction(const std::vector<Item> &items, int selected,
                                         int direction, int returnItem) {
  const auto bottoms = bottomActionButtons(items);
  if (bottoms.empty() || direction == 0)
    return {-1, returnItem};
  const auto validIdx = [&](int idx) {
    return idx >= 0 && idx < int(items.size()) && items[idx].focusable;
  };
  if (bottoms.size() == 1) {
    const int b = bottoms[0];
    const bool onLeft = items[b].rect.x() < 0.f;
    if ((onLeft && direction > 0) || (!onLeft && direction < 0))
      return {-1, returnItem};
    if (selected == b)
      return (validIdx(returnItem) && returnItem != selected)
                 ? BottomJumpResult{returnItem, -1}
                 : BottomJumpResult{-1, -1};
    return {b, validIdx(selected) ? selected : -1};
  }
  const auto found = std::find(bottoms.begin(), bottoms.end(), selected);
  if (found == bottoms.end())
    return {direction < 0 ? bottoms.front() : bottoms.back(),
            validIdx(selected) ? selected : -1};
  const std::size_t pos = std::size_t(found - bottoms.begin());
  if (direction < 0) {
    if (pos > 0)
      return {bottoms[pos - 1], returnItem};
    return (validIdx(returnItem) && returnItem != selected)
               ? BottomJumpResult{returnItem, -1}
               : BottomJumpResult{-1, -1};
  }
  if (pos + 1 < bottoms.size())
    return {bottoms[pos + 1], returnItem};
  return (validIdx(returnItem) && returnItem != selected)
             ? BottomJumpResult{returnItem, -1}
             : BottomJumpResult{-1, -1};
}

inline constexpr std::uintptr_t syntheticInputTag = 0x4C465350u;

inline constexpr float cursorSpeedScale(bool hoveringItem) {
  return hoveringItem ? 0.52f : 1.0f;
}

enum class InputSource : unsigned char { Gamepad = 0, KeyboardMouse = 1 };

struct MenuInputMode {
  static constexpr int pointerThresholdPx = 8;
  InputSource source = InputSource::Gamepad;
  int anchorX = 0, anchorY = 0;
  bool hasAnchor = false;

  bool isGamepad() const { return source == InputSource::Gamepad; }

  bool onPointerMove(int x, int y) {
    if (!hasAnchor) {
      anchorX = x;
      anchorY = y;
      hasAnchor = true;
      return false;
    }
    const int dx = x > anchorX ? x - anchorX : anchorX - x;
    const int dy = y > anchorY ? y - anchorY : anchorY - y;
    if (dx + dy < pointerThresholdPx)
      return false;
    anchorX = x;
    anchorY = y;
    source = InputSource::KeyboardMouse;
    return true;
  }

  void onKeyboardOrClick(int x = 0, int y = 0, bool hasPoint = false) {
    source = InputSource::KeyboardMouse;
    if (hasPoint) {
      anchorX = x;
      anchorY = y;
      hasAnchor = true;
    }
  }

  bool onGamepadActivity(bool anyInput, bool confirmPressed, bool &consumeConfirmOut) {
    consumeConfirmOut = false;
    if (!anyInput)
      return false;
    if (source == InputSource::KeyboardMouse) {
      source = InputSource::Gamepad;
      hasAnchor = false;
      consumeConfirmOut = confirmPressed;
      return true;
    }
    return false;
  }

  void resetToGamepad() {
    source = InputSource::Gamepad;
    hasAnchor = false;
  }
};
struct Repeat {
  bool was = false;
  double next = 0, start = 0;
  bool update(bool down, double now, bool accelerate = false) {
    if (!down) {
      was = false;
      return false;
    }
    if (!was) {
      was = true;
      start = now;
      next = now + .26;
      return true;
    }
    if (now >= next) {
      next = now + (accelerate && now - start >= .75 ? .045 : .095);
      return true;
    }
    return false;
  }
};
struct HoldConfirm {
  static constexpr double duration = .70;
  double began = -1;

  void cancel() { began = -1; }
  float progress(double now) const {
    return began < 0 ? 0.f
                     : float(std::clamp((now - began) / duration, 0., 1.));
  }
  bool update(bool pressed, bool held, bool eligible, double now) {
    if (!eligible || !held) {
      cancel();
      return false;
    }
    if (pressed)
      began = now;
    if (progress(now) < 1.f)
      return false;
    cancel();
    return true;
  }
};
inline int pageOffset(int first, int visible, int total, int direction) {
  return std::clamp(first + visible * direction, 0, std::max(0, total - visible));
}
inline std::uint32_t seekTime(std::uint32_t position, std::uint32_t duration,
                              int direction) {
  return std::uint32_t(std::clamp(std::int64_t(position) + direction * 5000,
                                  std::int64_t(0), std::int64_t(duration)));
}
enum class QuickAction { None, Camera, Pit, Mirror };
inline QuickAction quickDirection(float x, float y) {
  if (std::max(std::abs(x), std::abs(y)) < .55f)
    return QuickAction::None;
  if (std::abs(x) > std::abs(y))
    return x < 0 ? QuickAction::Mirror : QuickAction::Pit;
  return y > 0 ? QuickAction::Camera : QuickAction::None;
}
inline int triggerDirection(unsigned left, unsigned right) {
  return left >= 50 && right <= 30 ? -1 : right >= 50 && left <= 30 ? 1 : 0;
}
enum class RaceSession { Outside, Unknown, Offline, Multiplayer };
enum class RecoveryPhase { Idle, Waiting, Warning, Pausing, Paused, Resuming };
enum class RecoveryAction { None, Pause, Resume };

inline RaceSession raceSession(bool known, std::uint16_t flags,
                               bool replay, bool noReplay) {
  if (!known)
    return RaceSession::Unknown;
  if (!(flags & 1) || (flags & (2 | 256)) || replay)
    return RaceSession::Outside;
  if (flags & 512)
    return RaceSession::Multiplayer;
  return noReplay ? RaceSession::Offline : RaceSession::Unknown;
}

struct PadRecovery {
  RecoveryPhase phase = RecoveryPhase::Idle;
  double deadline = 0;

  bool blocksPad() const {
    return phase == RecoveryPhase::Pausing || phase == RecoveryPhase::Paused ||
           phase == RecoveryPhase::Resuming;
  }

  RecoveryAction update(RaceSession session, bool lost, bool connected,
                        bool paused, bool canToggle, bool confirm, double now) {
    if (session == RaceSession::Outside) {
      phase = RecoveryPhase::Idle;
      return RecoveryAction::None;
    }
    if (session == RaceSession::Multiplayer) {
      phase = !connected && (lost || phase != RecoveryPhase::Idle)
                  ? RecoveryPhase::Warning : RecoveryPhase::Idle;
      return RecoveryAction::None;
    }
    if (phase == RecoveryPhase::Idle && lost)
      phase = RecoveryPhase::Waiting;

    const auto cleared = connected ? RecoveryPhase::Idle : RecoveryPhase::Warning;
    const bool offline = session == RaceSession::Offline;
    switch (phase) {
    case RecoveryPhase::Waiting:
      if (offline && paused)
        phase = cleared;
      else if (offline && canToggle) {
        phase = RecoveryPhase::Pausing;
        deadline = now + 1.5;
        return RecoveryAction::Pause;
      } else if (connected && !lost)
        phase = RecoveryPhase::Idle;
      break;
    case RecoveryPhase::Warning:
      phase = cleared;
      break;
    case RecoveryPhase::Pausing:
      if (offline && paused)
        phase = RecoveryPhase::Paused;
      else if (now >= deadline)
        phase = cleared;
      break;
    case RecoveryPhase::Paused:
      if (offline && !paused)
        phase = cleared;
      else if (offline && canToggle && connected && confirm && !lost) {
        phase = RecoveryPhase::Resuming;
        deadline = now + 1.5;
        return RecoveryAction::Resume;
      }
      break;
    case RecoveryPhase::Resuming:
      if (offline && !paused)
        phase = connected ? RecoveryPhase::Idle : RecoveryPhase::Waiting;
      else if (offline && now >= deadline)
        phase = RecoveryPhase::Paused;
      break;
    case RecoveryPhase::Idle:
      break;
    }
    return RecoveryAction::None;
  }
};
inline float analog(short v, float deadzone) {
  float f = std::clamp(float(v) / 32767.f, -1.f, 1.f), m = std::abs(f);
  return m <= deadzone ? 0.f
                       : std::copysign((m - deadzone) / (1.f - deadzone), f);
}
// A transition, focus loss or reconnection requires all held buttons to be
// released.
struct ButtonGate {
  std::uint16_t previous = 0, blocked = 0xffff;
  std::uint16_t update(std::uint16_t buttons, bool reset) {
    if (reset) {
      blocked = 0xffff;
      previous = buttons;
      return 0;
    }
    blocked &= buttons;
    auto pressed = std::uint16_t(buttons & ~previous & ~blocked);
    previous = buttons;
    return pressed;
  }
  std::uint16_t held(std::uint16_t b) const { return b & ~blocked; }
};
inline constexpr unsigned triggerNeutral = 30;
inline bool validMenuRect(const Rect &r) {
  return std::isfinite(r.l) && std::isfinite(r.t) && std::isfinite(r.r) &&
         std::isfinite(r.b) && r.r - r.l >= .001f && r.b - r.t >= .001f &&
         r.l >= -1.01f && r.r <= 1.01f && r.t >= -1.01f && r.b <= 1.01f;
}
inline bool rectsOverlap(const Rect &a, const Rect &b, float pad = 0.0f) {
  return !(a.r + pad <= b.l || b.r + pad <= a.l || a.b + pad <= b.t ||
           b.b + pad <= a.t);
}
inline bool rectFreeOfItems(const Rect &cand, const Rect *items, int count,
                            float pad = 0.008f) {
  if (!validMenuRect(cand))
    return false;
  for (int i = 0; i < count; ++i) {
    if (validMenuRect(items[i]) && rectsOverlap(cand, items[i], pad))
      return false;
  }
  return true;
}
inline Rect findNativeFreeBlock(const Rect *items, int count, float width,
                                float height, float minTop = -0.78f,
                                float maxBottom = 0.74f, float gap = 0.014f,
                                float pad = 0.008f) {
  constexpr float cols[]{-0.62f, 0.20f, 0.30f, -0.18f};
  for (float x : cols) {
    const float w = std::min(width, 0.95f - x);
    if (w < 0.20f)
      continue;
    float lowestBottom = minTop - gap;
    for (int i = 0; i < count; ++i) {
      const Rect &r = items[i];
      if (!validMenuRect(r))
        continue;
      if (r.r + pad > x && r.l - pad < x + w && r.b > minTop - 0.04f)
        lowestBottom = std::max(lowestBottom, r.b);
    }
    const Rect preferred{x, lowestBottom + gap, x + w,
                         lowestBottom + gap + height};
    if (preferred.b <= maxBottom &&
        rectFreeOfItems(preferred, items, count, pad))
      return preferred;
    const Rect topSlot{x, minTop, x + w, minTop + height};
    if (topSlot.b <= maxBottom && rectFreeOfItems(topSlot, items, count, pad))
      return topSlot;
    for (int i = 0; i < count; ++i) {
      const Rect &r = items[i];
      if (!validMenuRect(r) || r.b + gap + height > maxBottom)
        continue;
      const float y = std::max(minTop, r.b + gap);
      const Rect slot{x, y, x + w, y + height};
      if (slot.b <= maxBottom && rectFreeOfItems(slot, items, count, pad))
        return slot;
    }
  }
  return {};
}
inline Rect findControlsGamepadTabRect(const Rect *tabRects, int count,
                                       float minWidth = 0.135f,
                                       float gap = 0.008f,
                                       float maxRight = 0.95f) {
  if (count <= 0)
    return {-0.56f, -0.78f, -0.56f + minWidth, -0.71f};
  const Rect &last = tabRects[count - 1];
  const float h = std::max(0.045f, last.b - last.t);
  float rowMinL = last.l;
  float rowMaxR = last.r;
  float rowTop = last.t;
  float rowBottom = last.b;
  float sumW = 0.0f;
  int rowCount = 0;
  for (int i = 0; i < count; ++i) {
    const Rect &r = tabRects[i];
    if (!validMenuRect(r))
      continue;
    if (std::fabs(r.t - last.t) < 0.03f) {
      rowMinL = std::min(rowMinL, r.l);
      rowMaxR = std::max(rowMaxR, r.r);
      rowTop = std::min(rowTop, r.t);
      rowBottom = std::max(rowBottom, r.b);
      sumW += r.r - r.l;
      ++rowCount;
    }
  }
  const float tabW = rowCount > 0 ? std::max(minWidth, sumW / float(rowCount))
                                  : minWidth;
  if (rowMaxR + gap + minWidth <= maxRight) {
    const float r = std::min(maxRight, rowMaxR + gap + tabW);
    const Rect sameRow{rowMaxR + gap, rowTop, r, rowBottom};
    if (rectFreeOfItems(sameRow, tabRects, count, 0.002f))
      return sameRow;
  }
  const float nextT = rowBottom + gap;
  return {rowMinL, nextT, std::min(maxRight, rowMinL + tabW), nextT + h};
}
// Identifies the in-race pause menu callback structurally when AoB cannot
// locate raceMenuCallback directly (requires Resume type 5/val 0 plus another
// pause-menu action sharing the same modal-owned callback).
template <typename ItemT>
inline std::uintptr_t inferRaceMenuCallback(const ItemT *items, int count, std::uintptr_t modal) {
  if (!items || count <= 0 || !modal)
    return 0;
  for (int i = 0; i < count; ++i) {
    const auto &resume = items[i];
    if (resume.owner != modal || !resume.callback || resume.type != 5 || resume.value != 0 ||
        !validMenuRect(resume.rect))
      continue;
    for (int j = 0; j < count; ++j) {
      if (j == i)
        continue;
      const auto &other = items[j];
      if (other.owner != modal || other.callback != resume.callback ||
          !validMenuRect(other.rect))
        continue;
      if ((other.type == 5 && other.value != 0) || (other.type == 3 && other.value == 5))
        return static_cast<std::uintptr_t>(resume.callback);
    }
  }
  return 0;
}
inline bool menuCapture(bool stateKnown, std::uint16_t flags, unsigned mode,
                        bool nativeMenu) {
  return nativeMenu ||
         (stateKnown &&
          (!(flags & 1) || (flags & (16 | 256 | 32768)) || mode != 0));
}
inline bool nativeTextEntry(bool knownDialog, bool stateKnown, std::uint16_t flags) {
  return knownDialog || (stateKnown && (flags & 0x8000));
}
inline bool listScrollComplete(int current, int target, int direction, int steps) {
  return current == target || steps >= 16 ||
         (direction > 0 && current >= target) ||
         (direction < 0 && current <= target);
}
inline bool listScrollReversed(int previous, int current, int direction) {
  return previous >= 0 &&
         ((direction > 0 && current < previous) ||
          (direction < 0 && current > previous));
}
inline constexpr unsigned maxTextEditorCaret = 96u;
inline bool isNativeInlineTextField(unsigned owner, std::uintptr_t modal, unsigned type,
                                    unsigned callback, unsigned value, unsigned textPtr,
                                    unsigned extra, bool allowZeroOwner = false) {
  if (!textPtr || callback || value || (type != 14u && type != 22u) ||
      extra > maxTextEditorCaret)
    return false;
  return (modal != 0 && owner == static_cast<unsigned>(modal)) ||
         (allowZeroOwner && owner == 0);
}
inline float keyboardTopPosition(float screenHeight, float panelHeight, bool hasTextRect,
                                 const Rect &textRect) {
  const float bottomT = std::max(8.f, screenHeight - panelHeight - 21.f);
  if (!hasTextRect || screenHeight <= 0.f)
    return bottomT;
  const float textTopPx = (textRect.t + 1.f) * .5f * screenHeight;
  const float textBotPx = (textRect.b + 1.f) * .5f * screenHeight;
  if (textBotPx <= bottomT - 12.f)
    return bottomT;
  const float aboveT = textTopPx - panelHeight - 16.f;
  return aboveT >= 8.f ? aboveT : 14.f;
}
inline bool escapeFromBack(bool inMenu, bool raceMenu, bool onTrack) {
  return inMenu && (raceMenu || !onTrack);
}

enum class SettingsView : unsigned char { Main, Bindings, DrivingShortcuts, DrivingFeel };
enum class SettingsColumn : unsigned char { Left, Right };

struct SettingsNavigation {
  static constexpr int mainLeftCount = 10, mainRightCount = 4,
                       bindingsLeftCount = 8, bindingsRightCount = 2,
                       drivingLeftCount = 8, drivingRightCount = 2,
                       drivingFeelLeftCount = 8, drivingFeelRightCount = 5;
  SettingsView view = SettingsView::Main;
  SettingsColumn column = SettingsColumn::Left;
  int leftRow = 0, rightRow = 0, savedMainLeftRow = 0, returnRightRow = 0;

  int leftCount() const {
    return view == SettingsView::Main ? mainLeftCount
        : view == SettingsView::Bindings ? bindingsLeftCount
        : view == SettingsView::DrivingShortcuts ? drivingLeftCount
                                                 : drivingFeelLeftCount;
  }
  int rightCount() const {
    return view == SettingsView::Main ? mainRightCount
        : view == SettingsView::Bindings ? bindingsRightCount
        : view == SettingsView::DrivingShortcuts ? drivingRightCount
                                                 : drivingFeelRightCount;
  }
  void reset() {
    view = SettingsView::Main;
    column = SettingsColumn::Left;
    leftRow = rightRow = savedMainLeftRow = returnRightRow = 0;
  }
  void openBindings() {
    savedMainLeftRow = leftRow;
    returnRightRow = 0;
    view = SettingsView::Bindings;
    column = SettingsColumn::Left;
    leftRow = 0;
    rightRow = 0;
  }
  void openDrivingShortcuts() {
    savedMainLeftRow = leftRow;
    returnRightRow = 1;
    view = SettingsView::DrivingShortcuts;
    column = SettingsColumn::Left;
    leftRow = 0;
    rightRow = 0;
  }
  void openDrivingFeel() {
    savedMainLeftRow = leftRow;
    returnRightRow = 2;
    view = SettingsView::DrivingFeel;
    column = SettingsColumn::Left;
    leftRow = 0;
    rightRow = 0;
  }
  void backToMain() {
    view = SettingsView::Main;
    column = SettingsColumn::Right;
    leftRow = std::clamp(savedMainLeftRow, 0, mainLeftCount - 1);
    rightRow = std::clamp(returnRightRow, 0, mainRightCount - 1);
  }
  void switchColumn() {
    column = column == SettingsColumn::Left ? SettingsColumn::Right
                                            : SettingsColumn::Left;
  }
  void moveVertical(int step) {
    if (!step)
      return;
    if (column == SettingsColumn::Left) {
      const int count = leftCount();
      leftRow = (leftRow + count + step) % count;
    } else {
      const int count = rightCount();
      rightRow = (rightRow + count + step) % count;
    }
  }
  bool moveHorizontal(int step, bool leftCanAdjust) {
    if (!step)
      return false;
    if (column == SettingsColumn::Left) {
      if (leftCanAdjust)
        return true;
      if (step > 0) {
        column = SettingsColumn::Right;
        rightRow = std::clamp(rightRow, 0, rightCount() - 1);
      }
      return false;
    }
    if (step < 0)
      column = SettingsColumn::Left;
    return false;
  }
};

inline bool validUpdateVersion(std::string_view version) {
  if (version.empty() || version.size() > 39)
    return false;
  int parts = 0;
  std::size_t pos = 0;
  while (pos <= version.size()) {
    const auto dot = version.find('.', pos);
    const auto end = dot == std::string_view::npos ? version.size() : dot;
    const auto part = version.substr(pos, end - pos);
    if (part.empty() || part.size() > 9)
      return false;
    if (part.size() > 1 && part.front() == '0')
      return false;
    for (const char ch : part)
      if (ch < '0' || ch > '9')
        return false;
    ++parts;
    if (dot == std::string_view::npos)
      break;
    pos = dot + 1;
    if (pos == version.size())
      return false;
  }
  return parts == 3 || parts == 4;
}

inline bool parseUpdateOfferPayload(std::string_view result, std::string &versionOut,
                                    std::string &hashOut) {
  if (result.size() < 6 || result.substr(0, 6) != "offer ")
    return false;
  const auto space = result.find(' ', 6);
  if (space == std::string_view::npos)
    return false;
  const auto version = result.substr(6, space - 6);
  const auto hash = result.substr(space + 1);
  if (!validUpdateVersion(version) || hash.size() != 64 ||
      hash.find_first_not_of("0123456789abcdef") != std::string_view::npos)
    return false;
  versionOut.assign(version.data(), version.size());
  hashOut.assign(hash.data(), hash.size());
  return true;
}

template <typename Fn>
inline bool hookVtableSlot(void **slot, Fn hook, Fn &original,
                           bool (*patchSlot)(void **, void *, void **)) {
  if (!slot || !patchSlot)
    return false;
  void *const hookPtr = reinterpret_cast<void *>(hook);
  // Already hooked (even if another module wraps the slot later) or already
  // pointing at our own hook: never overwrite the saved original pointer.
  if (original || *slot == hookPtr)
    return false;
  return patchSlot(slot, hookPtr, reinterpret_cast<void **>(&original)) &&
         original != nullptr && reinterpret_cast<void *>(original) != hookPtr;
}

struct FallbackListResult {
  bool found = false;
  bool isGrid = false;
  int first = 0, visible = 0, total = 0, columns = 1;
  std::vector<int> itemIndices;
};

template <typename NativeT>
inline FallbackListResult detectFallbackScrollbarList(
    const NativeT *native, int count, std::uintptr_t modal,
    const std::vector<Item> &items) {
  FallbackListResult result;
  if (!native || count <= 0 || !modal || items.empty())
    return result;
  struct CandidateGroup {
    unsigned callback = 0;
    float w = 0.f, h = 0.f;
    std::vector<int> indices;
  };
  bool hasBest = false;
  int bestDiff = 0;
  float bestWidth = 0.f;
  std::size_t bestCount = 0;
  int bestFirst = 0, bestVisible = 0, bestTotal = 0;
  std::vector<int> bestIndices;

  for (int i = 0; i < count; ++i) {
    const auto &bar = native[i];
    if (bar.type != 42 || bar.owner != modal || bar.callback ||
        bar.text >= bar.extra || bar.extra > bar.style ||
        bar.style > 100000 || !validMenuRect(bar.rect))
      continue;
    const int visibleCount = int(bar.extra - bar.text);
    std::vector<CandidateGroup> groups;
    for (int idx = 0; idx < int(items.size()); ++idx) {
      const int id = items[idx].id;
      if (id < 0 || id >= count)
        continue;
      const auto &n = native[id];
      if (n.owner != modal || n.type != 0 || !n.callback)
        continue;
      if (n.rect.r > bar.rect.l + 0.02f ||
          n.rect.t < bar.rect.t - 0.08f ||
          n.rect.b > bar.rect.b + 0.08f)
        continue;
      const float w = n.rect.r - n.rect.l;
      const float h = n.rect.b - n.rect.t;
      bool grouped = false;
      for (auto &group : groups) {
        if (group.callback == n.callback &&
            std::abs(w - group.w) <= 0.015f &&
            std::abs(h - group.h) <= 0.015f) {
          group.indices.push_back(idx);
          grouped = true;
          break;
        }
      }
      if (!grouped) {
        CandidateGroup group;
        group.callback = n.callback;
        group.w = w;
        group.h = h;
        group.indices.push_back(idx);
        groups.push_back(std::move(group));
      }
    }
    for (auto &group : groups) {
      const bool minCountOk = group.indices.size() >= 2 ||
                              (group.indices.size() >= 1 && visibleCount == 1);
      const float groupTop = items[group.indices.front()].rect.y();
      const int cols = std::max(1, int(std::count_if(
          group.indices.begin(), group.indices.end(),
          [&](int idx) { return std::abs(items[idx].rect.y() - groupTop) < .002f; })));
      const std::size_t maxEntries = std::size_t(visibleCount) * std::size_t(cols);
      if (!minCountOk || group.indices.size() > maxEntries)
        continue;
      const int effectiveCount =
          (cols > 1 && group.indices.size() > std::size_t(visibleCount))
              ? int((group.indices.size() + std::size_t(cols) - 1) / std::size_t(cols))
              : int(group.indices.size());
      const int diff = std::abs(visibleCount - effectiveCount);
      const bool better =
          !hasBest || diff < bestDiff ||
          (diff == bestDiff &&
           (group.w > bestWidth + 1e-4f ||
            (std::abs(group.w - bestWidth) <= 1e-4f &&
             group.indices.size() > bestCount)));
      if (better) {
        hasBest = true;
        bestDiff = diff;
        bestWidth = group.w;
        bestCount = group.indices.size();
        bestFirst = int(bar.text);
        bestVisible = visibleCount;
        bestTotal = int(bar.style);
        bestIndices = std::move(group.indices);
      }
    }
  }
  if (hasBest) {
    result.found = true;
    result.itemIndices = std::move(bestIndices);
    const auto top = items[result.itemIndices.front()].rect.y();
    result.columns = std::max(1, int(std::count_if(
        result.itemIndices.begin(), result.itemIndices.end(),
        [&](int idx) { return std::abs(items[idx].rect.y() - top) < .002f; })));
    result.isGrid = result.columns > 1;
    result.first = bestFirst;
    result.visible = bestVisible;
    result.total = bestTotal;
  }
  return result;
}

inline bool shouldRestoreListFocus(bool menu, bool inList, bool scrolling,
                                   bool newList, bool layoutChanged,
                                   bool wasSelectionInList, int selected,
                                   int itemCount) {
  if (!menu || !inList || scrolling || (!newList && !layoutChanged))
    return false;
  return newList || wasSelectionInList || selected < 0 || selected >= itemCount;
}

struct NativeItemIdentity {
  unsigned owner = 0;
  unsigned callback = 0;
  unsigned char type = 0;
  unsigned value = 0;
  bool valid = false;
};

struct RaceMenuSelectionResult {
  int selected = -1;
  bool raceFocusPreserved = false;
};

template <typename NativeT>
inline RaceMenuSelectionResult resolveRaceMenuSelection(
    bool enteredRaceMenu, const NativeItemIdentity &prevSelection,
    const std::vector<Item> &items, const NativeT *nativeTable,
    int nativeCount, int raceResumeItem) {
  if (enteredRaceMenu) {
    const int fallback = items.empty() ? -1 : (raceResumeItem >= 0 ? raceResumeItem : 0);
    return {fallback, false};
  }
  if (prevSelection.valid && nativeTable && nativeCount > 0) {
    for (int i = 0; i < int(items.size()); ++i) {
      const int id = items[i].id;
      if (id < 0 || id >= nativeCount)
        continue;
      const auto &n = nativeTable[id];
      if (n.owner == prevSelection.owner &&
          n.callback == prevSelection.callback &&
          n.type == prevSelection.type &&
          n.value == prevSelection.value) {
        return {i, true};
      }
    }
  }
  const int fallback = items.empty() ? -1 : (raceResumeItem >= 0 ? raceResumeItem : 0);
  return {fallback, false};
}

inline bool shouldResetFrameInputs(bool screenChanged, bool raceFocusPreserved,
                                   bool contextChanged) {
  return (screenChanged && !raceFocusPreserved) || contextChanged;
}

inline int pedalNeutralThreshold(float triggerDeadzone) {
  return std::max(30, int(std::lround(triggerDeadzone * 255.f)));
}

inline bool pedalsWithinNeutral(unsigned leftTrigger, unsigned rightTrigger,
                                float triggerDeadzone) {
  const int threshold = pedalNeutralThreshold(triggerDeadzone);
  return int(leftTrigger) <= threshold && int(rightTrigger) <= threshold;
}

inline bool isOnTrackBase(bool foreground, bool menu, bool playingReplay,
                          bool recoveryConsumesConfirm, bool simKnown,
                          bool replayActive, unsigned short simFlags,
                          unsigned simMode, bool connected, bool singlePad,
                          bool diagnostics) {
  return foreground && !menu && !playingReplay && !recoveryConsumesConfirm &&
         simKnown && !replayActive && (simFlags & 1) &&
         !(simFlags & (8 | 16 | 256 | 32768)) && simMode == 0 &&
         ((connected && singlePad) || diagnostics);
}

inline bool isQuickButtonSupported(bool native, bool playStationLayout) {
  return !native || playStationLayout;
}

inline bool isSafeUpdateContext(bool menu, bool nativeText, unsigned short simFlags,
                                bool settings, bool keyboard, bool rfsCursor,
                                bool cursorMode, bool adjustingSlider,
                                bool nativeButtonAssignment, bool pedalCalibration) {
  return menu && !nativeText && !(simFlags & (1 | 2 | 512)) &&
         !settings && !keyboard && !rfsCursor && !cursorMode && !adjustingSlider &&
         !nativeButtonAssignment && !pedalCalibration;
}

inline bool isSafeUpdateExit(bool simKnown, bool safeUpdateContext, bool raceMenu,
                             bool garageRoot, bool garageViewer, bool garageSkins,
                             bool garageModal, bool onMainMenu = false) {
  return (simKnown || onMainMenu) && safeUpdateContext && !raceMenu &&
         !garageRoot && !garageViewer && !garageSkins && !garageModal;
}

inline bool shouldRecordPhysicalMouseMove(bool syntheticMsg,
                                          bool recentSyntheticPointer,
                                          bool overOverlay) {
  return !syntheticMsg && !recentSyntheticPointer && !overOverlay;
}
} // namespace pad
