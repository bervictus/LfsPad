#include "runtime_internal.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace pad {
namespace {
int bottomJumpReturn = -1;
bool menuTriggersArmed = false;
bool wasLtDown = false, wasRtDown = false;
Repeat menuTriggerRepeat[2];
Repeat sliderFastRepeat[2];
} // namespace

void resetMenuTransientState() {
  bottomJumpReturn = -1;
  menuTriggersArmed = false;
  wasLtDown = wasRtDown = false;
  menuTriggerRepeat[0] = {};
  menuTriggerRepeat[1] = {};
  sliderFastRepeat[0] = {};
  sliderFastRepeat[1] = {};
}

ScreenSelectionInfo updateScreenSelection(const LfsBuildProfile *profile, bool menu,
                                          bool raceMenu, bool wasGarageRoot,
                                          bool wasGarageViewer, bool foreground,
                                          bool allowAutoScroll) {
  ScreenSelectionInfo out;
  std::uint32_t stamp = 2166136261u;
  for (const auto &item : items) {
    stamp = (stamp ^ item.signature) * 16777619u;
    unsigned f[4];
    std::memcpy(f, &item.rect, 16);
    for (auto x : f)
      stamp = (stamp ^ x) * 16777619u;
  }
  out.layoutChanged = stamp != screenStamp;
  out.newList = list.kind != previousList;
  out.inList = list.kind != ListKind::None;
  const bool garageScrolling = scrollTarget >= 0 && scrollKind >= ListKind::Setups &&
                               (garageRoot || garageSkins);
  static bool wasRaceMenu = false;
  out.enteredRaceMenu = raceMenu && !wasRaceMenu;
  out.screenChanged = out.newList || wasGarageViewer != garageViewer ||
                      (out.layoutChanged && !out.inList && !garageScrolling);
  screenStamp = stamp;
  if (out.screenChanged || (menu && !wasMenu)) {
    const bool keepColour = editingGarageColour && wasGarageRoot && garageRoot;
    adjustingSlider = false;
    editingGarageColour = false;
    selected = initialMenuFocus(items);
    // The entry screen has news links before its menu buttons. Recognise its
    // actual callback/value, rather than applying a geometry guess to lists.
    if (mainMenuInitial >= 0)
      selected = mainMenuInitial;
    if (optionsInitial >= 0)
      selected = optionsInitial;
    if (raceMenu && !out.enteredRaceMenu) {
      const int nativeCount = (profile && profile->buttonTable && profile->buttonCount)
          ? *reinterpret_cast<const int *>(imageBase + profile->buttonCount)
          : 0;
      const auto *nativeTable = (profile && profile->buttonTable)
          ? reinterpret_cast<const NativeItem *>(imageBase + profile->buttonTable)
          : nullptr;
      const auto res = resolveRaceMenuSelection(
          false, prevNativeSelection, items, nativeTable, nativeCount, raceResumeItem);
      selected = res.selected;
      out.raceFocusPreserved = res.raceFocusPreserved;
    } else if (out.enteredRaceMenu && raceResumeItem >= 0) {
      selected = raceResumeItem;
    }
    if (profile && (garageRoot || garageSkins)) {
      const int entry = garageRoot && wasGarageViewer && garageViewerItem >= 0
                            ? garageViewerItem : garageEntryFocus(*profile);
      if (entry >= 0) {
        selected = entry;
        adjustingSlider = editingGarageColour =
            keepColour && isGarageColourSlider(*profile, items[entry]);
      }
    }
    for (auto &r : repeat)
      r = {};
  }
  if (out.newList || !foreground || !menu) {
    cancelListScroll();
  }
  if (shouldRestoreListFocus(menu, out.inList, scrollTarget >= 0, out.newList,
                             out.layoutChanged, wasSelectionInList, selected,
                             int(items.size()))) {
    const int restored = restoreList();
    if (restored >= 0)
      selected = list.entries[restored].item;
    else if (out.newList) {
      selected = list.entries.front().item;
      const auto &saved = listSelections[size_t(list.kind)];
      if (allowAutoScroll && foreground && saved.labelHash && list.total &&
          saved.first != list.first && saved.first <= list.total - list.visible) {
        beginListScroll(saved.first, 0, list.kind);
        restoreAfterScroll = true;
      }
    }
  }
  if (selected >= int(items.size()) || (selected >= 0 && !items[selected].focusable))
    selected = initialMenuFocus(items);
  wasRaceMenu = raceMenu;
  return out;
}

void handleMenuNavigation(const LfsBuildProfile *profile, const SimState &sim,
                          const ControllerPoll &ctrl, const FrameInputs &in,
                          const ScreenSelectionInfo &scr, bool menu, bool raceMenu,
                          bool onTrack, bool reset, bool viewerReady, bool viewerArmed,
                          float quickX, float quickY, float width, float height,
                          float dt, double time, double diagnosticOrbitUntil,
                          bool &finishHint) {
  (void)diagnosticOrbitUntil;
  const auto &pad = ctrl.state.Gamepad;
  const bool cursorChanged = (in.pressed & binding(CursorMode)) != 0;
  if (cursorChanged) {
    cursorMode = !cursorMode;
    autoCursorMode = false;
    cancelListScroll();
    releaseMouse();
  }
  const bool viewerMotion = viewerReady && viewerArmed &&
                            !cursorChanged && !in.back && !in.menuPressed &&
                            !adjustingSlider && !in.confirm && !in.nav[0] &&
                            !in.nav[1] && !in.nav[2] && !in.nav[3];
  if (!cursorMode && !garageViewer && !adjustingSlider && !cursorChanged &&
      !in.confirm && !in.back && !in.menuPressed &&
      ctrl.connected && ctrl.singlePad && (quickX != 0.f || quickY != 0.f)) {
    cursorMode = true;
    autoCursorMode = true;
    cancelListScroll();
    releaseMouse();
  }
  if (viewerMotion) {
#ifdef LFSPAD_DEV_DIAGNOSTICS
    const float orbitX = time < diagnosticOrbitUntil ? .65f : quickX;
    const int zoom = (in.diagnostic & (1u << 12)) ? 1
                   : (in.diagnostic & (1u << 13)) ? -1
                   : triggerDirection(pad.bLeftTrigger, pad.bRightTrigger);
#else
    const float orbitX = quickX;
    const int zoom = triggerDirection(pad.bLeftTrigger, pad.bRightTrigger);
#endif
    moveGarageViewer(orbitX, quickY, zoom, width, height, dt, time);
  } else if (viewerDrag) {
    releaseMouse();
  }

  auto finishConfirmed = [&](bool onFinish) {
    finishHint = onFinish;
    if (!onFinish || reset || in.back || in.menuPressed || cursorChanged ||
        mouseDown || in.diagnosticNext) {
      cancelFinishHold();
      return false;
    }
#ifdef LFSPAD_DEV_DIAGNOSTICS
    // Test the held path through the same timer as the XInput button.
    const bool testPress = (in.diagnostic & (1u << 15)) != 0;
    if (testPress)
      diagnosticFinishUntil = time + HoldConfirm::duration + .20;
    const bool testHeld = time < diagnosticFinishUntil;
#else
    constexpr bool testPress = false;
    constexpr bool testHeld = false;
#endif
    const bool completed = finishHold.update(
        in.confirm || testPress,
        (in.held & binding(Confirm)) || testHeld,
        true, time);
#ifdef LFSPAD_DEV_DIAGNOSTICS
    if (completed)
      diagnosticFinishUntil = 0;
#endif
    return completed;
  };

  if (reset || scr.screenChanged || cursorMode || adjustingSlider || scr.inList)
    bottomJumpReturn = -1;
  const bool trigAllowed = !reset && !viewerMotion && !cursorChanged &&
      ctrl.connected && GetForegroundWindow() == window;
  if (!trigAllowed) {
    menuTriggersArmed = false;
    wasLtDown = wasRtDown = false;
  } else if (pad.bLeftTrigger <= triggerNeutral && pad.bRightTrigger <= triggerNeutral) {
    menuTriggersArmed = true;
  }
  const bool ltDown = trigAllowed && menuTriggersArmed &&
                      pad.bLeftTrigger > 120 && pad.bRightTrigger < 40;
  const bool rtDown = trigAllowed && menuTriggersArmed &&
                      pad.bRightTrigger > 120 && pad.bLeftTrigger < 40;
  const bool ltPage = menuTriggerRepeat[0].update(ltDown, time, true);
  const bool rtPage = menuTriggerRepeat[1].update(rtDown, time, true);
  const bool ltEdge = ltDown && !wasLtDown;
  const bool rtEdge = rtDown && !wasRtDown;
  wasLtDown = ltDown;
  wasRtDown = rtDown;

  bool backOut = in.back;
  if (cursorMode) {
    int hovered = -1;
    float rx = analog(pad.sThumbRX, cfg.deadzone),
          ry = analog(pad.sThumbRY, cfg.deadzone);
    const auto p = moveMenuCursor(rx, ry, width, height, dt, true, &hovered);
    bool onFinish = false;
    if (raceFinishItem >= 0) {
      const auto &r = items[raceFinishItem].rect;
      const auto a = pixel(r.l, r.t), b = pixel(r.r, r.b);
      onFinish = p.x >= a.x && p.x < b.x && p.y >= a.y && p.y < b.y;
    }
    if (finishConfirmed(onFinish))
      activate(items[raceFinishItem], width, height);
    else if (in.confirm && !onFinish && !mouseDown)
      clickAt(float(p.x), float(p.y), false, !raceMenu);
    if (cursorDragging && !(in.buttons & binding(Confirm)))
      releaseMouse();
    if ((in.pressed & binding(Secondary)) && !onFinish)
      clickAt(float(p.x), float(p.y), true);
    if (autoCursorMode && (in.nav[0] || in.nav[1] || in.nav[2] || in.nav[3])) {
      cursorMode = autoCursorMode = false;
      releaseMouse();
      if (!items.empty())
        selected = hovered >= 0 ? hovered
                                : nearestItemToPoint(float(p.x), float(p.y), width, height);
    } else {
      if (in.nav[0] || ltPage)
        wheel(WHEEL_DELTA);
      if (in.nav[1] || rtPage)
        wheel(-WHEEL_DELTA);
    }
  } else {
    const bool scrolling = scrollTarget >= 0;
    if (scrolling)
      updateListScroll(width, height, time);
    if (colourDragging && time >= colourDragTime &&
        GetForegroundWindow() == window && !in.confirm && !in.back) {
      if (colourMoved) {
        releaseMouse();
      } else {
        moveSyntheticCursor(colourDestination.x, colourDestination.y);
        colourMoved = true;
        colourDragTime = time + .025;
      }
    }
    if (!scrolling) {
      const bool onNativeSlider =
          selected >= 0 && selected < int(items.size()) && items[selected].nativeType == 40;
      const bool onGarageSlider = selected >= 0 && selected < int(items.size()) &&
          profile && isGarageColourSlider(*profile, items[selected]);
      const bool onSlider = onNativeSlider || onGarageSlider;
      if (onSlider) {
        if (in.nav[2] != in.nav[3] && !mouseDown) {
          if (onGarageSlider) {
            editingGarageColour = true;
            adjustGarageColour(*profile, items[selected], in.nav[2] ? -1 : 1, width, height);
          } else {
            const int arrow = sliderArrow(items, selected, in.nav[2] ? -1 : 1);
            if (arrow >= 0) {
              const auto r = items[arrow].rect;
              clickAt((r.x() + 1) * width * .5f, (r.y() + 1) * height * .5f);
            }
          }
        }
        const bool ltFast = sliderFastRepeat[0].update(ltDown, time, true);
        const bool rtFast = sliderFastRepeat[1].update(rtDown, time, true);
        if (ltFast != rtFast && !mouseDown) {
          if (onGarageSlider) {
            editingGarageColour = true;
            adjustGarageColour(*profile, items[selected], ltFast ? -4 : 4, width, height);
          } else {
            const int arrow = sliderArrow(items, selected, ltFast ? -1 : 1);
            if (arrow >= 0) {
              const auto r = items[arrow].rect;
              clickAt((r.x() + 1) * width * .5f, (r.y() + 1) * height * .5f);
            }
          }
        }
      } else {
        sliderFastRepeat[0] = {};
        sliderFastRepeat[1] = {};
      }
      const int oldSelection = selected;
      for (int i = 0; i < 4; ++i) {
        if (onSlider && (i == 2 || i == 3))
          continue;
        if (in.nav[i] && !moveList(Direction(i)))
          selected = neighbour(items, selected, (Direction)i);
      }
      if (selected != oldSelection) {
        bottomJumpReturn = -1;
        editingGarageColour = false;
      }
      const int slot = listSlot(selected);
      if (slot >= 0 && (selected != oldSelection || in.confirm))
        rememberList(slot);
      const bool onFinish = raceFinishItem >= 0 && selected == raceFinishItem;
      if (finishConfirmed(onFinish))
        activate(items[raceFinishItem], width, height);
      else if (in.confirm && !onFinish && !onSlider && selected >= 0 && !mouseDown &&
               scrollTarget < 0)
        activate(items[selected], width, height);
      else if (scr.inList && !onSlider && !mouseDown && scrollTarget < 0 && !backOut &&
               (ltPage != rtPage)) {
        const int d = ltPage ? -1 : 1;
        const int slotNow = std::max(0, listSlot(selected));
        const int targetPos = pageOffset(list.first, list.visible, list.total, d);
        if (targetPos != list.first)
          beginListScroll(targetPos, slotNow, list.kind);
        else if (!list.entries.empty()) {
          const int edge = d < 0 ? 0 : int(list.entries.size()) - 1;
          selected = list.entries[edge].item;
          rememberList(edge);
        }
      } else if (!scr.inList && !onSlider && !pedalCalibration && !mouseDown &&
                 scrollTarget < 0 && !backOut && (ltEdge != rtEdge)) {
        const auto jump =
            jumpBottomAction(items, selected, ltEdge ? -1 : 1, bottomJumpReturn);
        if (jump.target >= 0) {
          selected = jump.target;
          bottomJumpReturn = jump.nextReturnItem;
        }
      }
    }
#ifdef LFSPAD_DEV_DIAGNOSTICS
    if (in.diagnosticNext && !items.empty() && scrollTarget < 0)
      selected = (selected + 1) % int(items.size());
#endif
  }
  if (backOut && escapeFromBack(menu, raceMenu || (sim.flags & 16), onTrack))
    simKey("esc");
  for (int d : {-1, 1})
    if ((in.pressed & binding(d < 0 ? PreviousTab : NextTab)) ||
        (in.diagnostic & (1u << (d < 0 ? 10 : 11)))) {
      int tab = nextTab(items, d);
      if (tab >= 0) {
        selected = tab;
        activate(items[tab], width, height);
      } else if (scr.inList && !cursorMode && !backOut) {
        if (scrollTarget >= 0 || mouseDown)
          continue;
        const int slot = std::max(0, listSlot(selected));
        const int targetPos = pageOffset(list.first, list.visible, list.total, d);
        if (targetPos != list.first)
          beginListScroll(targetPos, slot, list.kind);
        else {
          const int edge = d < 0 ? 0 : int(list.entries.size()) - 1;
          selected = list.entries[edge].item;
          rememberList(edge);
        }
      } else
        localKey(d < 0 ? VK_PRIOR : VK_NEXT);
    }
}
} // namespace pad
