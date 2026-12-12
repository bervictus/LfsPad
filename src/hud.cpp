#include "runtime_state.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace pad {
ImVec2 pixel(float x, float y) {
  auto s = ImGui::GetIO().DisplaySize;
  return {(x + 1) * s.x * .5f, (y + 1) * s.y * .5f};
}
void label(float x, float y, const char *s, ImU32 col) {
  ImGui::GetForegroundDrawList()->AddText({x, y}, col, s);
}
RECT hitRect(ImVec2 a, ImVec2 b) {
  return {LONG(a.x), LONG(a.y), LONG(b.x), LONG(b.y)};
}
void hudLabel(float x, float y, const char *value, ImU32 colour) {
  label(x + 1, y + 1, value, IM_COL32(0, 0, 0, 240));
  label(x - 1, y + 1, value, IM_COL32(0, 0, 0, 185));
  label(x, y, value, colour);
}

float glyphWidth(int button) {
  return (button >= PadLB && button <= PadL3) || button == PadLT ||
         button == PadRT ? 32.f : 24.f;
}

void drawButtonGlyph(float x, float y, int button, ImU32 colour) {
  auto *draw = ImGui::GetForegroundDrawList();
  const float w = glyphWidth(button);
  const ImVec2 c{x + w * .5f, y + 11};
  constexpr ImU32 shadow = IM_COL32(0, 0, 0, 225);
  const auto line = [&](ImVec2 a, ImVec2 b) {
    draw->AddLine(a, b, shadow, 4);
    draw->AddLine(a, b, colour, 1.5f);
  };
  const auto circle = [&](float radius) {
    draw->AddCircle(c, radius, shadow, 24, 4);
    draw->AddCircle(c, radius, colour, 24, 1.5f);
  };
  const auto caption = [&](const char *value) {
    const auto size = ImGui::CalcTextSize(value);
    hudLabel(c.x - size.x * .5f, c.y - size.y * .5f, value, colour);
  };
  if (button <= PadY) {
    if (!playStationCaptions) {
      circle(9);
      caption(buttonNames[button]);
    } else if (button == PadA) {
      line({c.x - 6, c.y - 6}, {c.x + 6, c.y + 6});
      line({c.x + 6, c.y - 6}, {c.x - 6, c.y + 6});
    } else if (button == PadB) {
      circle(7);
    } else if (button == PadX) {
      draw->AddRect({c.x - 6, c.y - 6}, {c.x + 6, c.y + 6}, shadow, 0, 0, 4);
      draw->AddRect({c.x - 6, c.y - 6}, {c.x + 6, c.y + 6}, colour, 0, 0, 1.5f);
    } else {
      const ImVec2 a{c.x, c.y - 7}, b{c.x + 7, c.y + 6}, d{c.x - 7, c.y + 6};
      draw->AddTriangle(a, b, d, shadow, 4);
      draw->AddTriangle(a, b, d, colour, 1.5f);
    }
  } else if (button == PadDirections || (button >= PadUp && button <= PadRight)) {
    const ImVec2 cross[]{{c.x-4,c.y-9},{c.x+4,c.y-9},{c.x+4,c.y-4},
        {c.x+9,c.y-4},{c.x+9,c.y+4},{c.x+4,c.y+4},{c.x+4,c.y+9},
        {c.x-4,c.y+9},{c.x-4,c.y+4},{c.x-9,c.y+4},{c.x-9,c.y-4},{c.x-4,c.y-4}};
    draw->AddPolyline(cross, 12, shadow, ImDrawFlags_Closed, 4);
    draw->AddPolyline(cross, 12, colour, ImDrawFlags_Closed, 1.4f);
    if (button != PadDirections) {
      static constexpr ImVec2 tips[]{{0,-6},{0,6},{-6,0},{6,0}};
      const auto tip = tips[button - PadUp];
      draw->AddCircleFilled({c.x + tip.x, c.y + tip.y}, 2, colour, 10);
    }
  } else if (button == PadLeftStick || button == PadRightStick) {
    circle(9);
    caption(button == PadLeftStick ? "L" : "R");
  } else {
    const ImVec2 a{x + 2, y + 2}, b{x + w - 2, y + 20};
    draw->AddRect(a, b, shadow, 5, 0, 4);
    draw->AddRect(a, b, colour, 5, 0, 1.3f);
    if (button == PadStart) {
      for (int i = -1; i <= 1; ++i)
        line({c.x - 5, c.y + i * 3}, {c.x + 5, c.y + i * 3});
    } else if (button == PadBack) {
      draw->AddRect({c.x - 6, c.y - 2}, {c.x + 2, c.y + 4}, colour);
      draw->AddRect({c.x - 2, c.y - 4}, {c.x + 6, c.y + 2}, colour);
    } else if (button == PadLT || button == PadRT) {
      caption(button == PadLT ? (playStationCaptions ? "L2" : "LT")
                             : (playStationCaptions ? "R2" : "RT"));
    } else {
      caption(buttonCaption(button));
    }
  }
}

// On-demand instructions still identify the necessary button in plain text
// when the player hides the routine icon overlay.
const char *hudButtonCaption(int button) {
  switch (button) {
  case PadLT: return playStationCaptions ? "L2" : "LT";
  case PadRT: return playStationCaptions ? "R2" : "RT";
  case PadDirections: return "D-pad";
  case PadLeftStick: return text("Sol analog", "Left stick");
  case PadRightStick: return text("Sağ analog", "Right stick");
  default: return buttonCaption(button);
  }
}

float hudButtonWidth(int button) {
  return cfg.controllerIcons ? glyphWidth(button)
                             : ImGui::CalcTextSize(hudButtonCaption(button)).x;
}

void drawHudButton(float x, float y, int button, ImU32 colour) {
  if (cfg.controllerIcons)
    drawButtonGlyph(x, y, button, colour);
  else
    hudLabel(x, y + (22 - ImGui::GetFontSize()) * .5f, hudButtonCaption(button), colour);
}


void drawCornerHints(float width, float height, bool right,
                            std::initializer_list<HudHint> hints) {
  constexpr float gap = 13, margin = 19, lineHeight = 27;
  const float budget = (width - 3 * margin) * .5f;
  if (budget < 115)
    return;
  constexpr int maxHints = 8;
  std::array<float, maxHints> widths{}, offsets{};
  std::array<int, maxHints> rows{};
  IM_ASSERT(hints.size() <= rows.size());
  int row = 0, i = 0;
  for (const auto &hint : hints) {
    if (!hint.action)
      continue;
    if (i >= maxHints)
      break;
    float w = ImGui::CalcTextSize(hint.action).x;
    if (hint.button >= 0)
      w += hudButtonWidth(hint.button) + 4;
    if (hint.second >= 0)
      w += hudButtonWidth(hint.second) + 4;
    if (widths[row] > 0 && widths[row] + gap + w > budget && row + 1 < maxHints)
      ++row;
    offsets[i] = widths[row] > 0 ? widths[row] + gap : 0;
    rows[i] = row;
    widths[row] = offsets[i] + w;
    ++i;
  }
  const int count = i;
  if (!count)
    return;

  // Keep each group pinned to its side, raising it only if it covers an
  // actionable game button near the bottom edge.
  const float groupHeight = (row + 1) * lineHeight;
  float y = height - margin - groupHeight;
  float best = std::numeric_limits<float>::infinity(), chosen = y;
  for (int step = 0; step < 4 && y >= margin; ++step, y -= 40) {
    float overlap = 0;
    for (const auto &item : items) {
      auto a = pixel(item.rect.l, item.rect.t);
      auto b = pixel(item.rect.r, item.rect.b);
      for (int r = 0; r <= row; ++r) {
        const float left = right ? width - margin - widths[r] : margin;
        const float top = y + r * lineHeight;
        overlap += std::max(0.f, std::min(left + widths[r], b.x) - std::max(left, a.x)) *
                   std::max(0.f, std::min(top + 22, b.y) - std::max(top, a.y));
      }
    }
    if (overlap < best) {
      chosen = y;
      best = overlap;
    }
    if (overlap == 0)
      break;
  }
  i = 0;
  auto *draw = ImGui::GetForegroundDrawList();
  draw->PushClipRect({right ? width * .5f : 0, 0},
                     {right ? width : width * .5f, height}, true);
  for (const auto &hint : hints) {
    if (!hint.action)
      continue;
    if (i >= count)
      break;
    const auto r = rows[i];
    float x = (right ? std::max(width - margin - widths[r], width * .5f + 2) : margin) + offsets[i++];
    const float top = chosen + r * lineHeight;
    for (int button : {hint.button, hint.second}) {
      if (button >= 0) {
        drawHudButton(x, top, button, hint.colour);
        x += hudButtonWidth(button) + 4;
      }
    }
    hudLabel(x, top + (22 - ImGui::GetFontSize()) * .5f, hint.action, hint.colour);
  }
  draw->PopClipRect();
}

void panel(float l, float t, float r, float b) {
  auto d = ImGui::GetForegroundDrawList();
  d->AddRectFilled({l, t}, {r, b}, IM_COL32(12, 19, 28, 242), 12);
  d->AddRect({l, t}, {r, b}, IM_COL32(78, 223, 186, 240), 12, 0, 2);
}
void drawMenuShortcuts(float width, float height, const ResolvedShortcuts &shortcuts,
                              int selection, Favorite favorite, bool waiting) {
  const auto hint = [&](int direction) {
    const auto &entry = shortcuts[direction];
    const ImU32 colour = entry.item < 0 ? IM_COL32(151, 160, 171, 240)
        : (entry.favorite == Favorite::None ? entry.item == selection : entry.favorite == favorite)
                                  ? IM_COL32(105, 243, 211, 255)
                                  : IM_COL32(245, 245, 245, 255);
    return HudHint{PadUp + direction, entry.label ? entry.label->get(cfg.language) : nullptr,
                   -1, colour};
  };
  drawCornerHints(width, height, false, {
      hint(0), hint(1), {cfg.bindings[SettingsModifier], waiting
          ? text("İptal", "Cancel") : text("Bırak", "Release")}});
  drawCornerHints(width, height, true, {
      hint(2), hint(3), {cfg.bindings[Back], text("İptal", "Cancel")}});

}

static void drawMeterAxis(float x, float y, float width, const char *name,
                          float value, bool available, bool centered) {
  hudLabel(x, y, name, meterMuted);
  char percent[16] = "-";
  if (available)
    std::snprintf(percent, sizeof(percent), "%ld%%", std::lround(value * 100.f));
  hudLabel(x + width - ImGui::CalcTextSize(percent).x, y, percent);
  auto draw = ImGui::GetForegroundDrawList();
  draw->AddLine({x, y + 18}, {x + width, y + 18}, IM_COL32(0, 0, 0, 210), 4);
  draw->AddLine({x, y + 18}, {x + width, y + 18}, meterMuted, 1);
  const float neutral = centered ? width * .5f : 0;
  const float amount = value * (centered ? width * .5f : width);
  if (available && amount != 0)
    draw->AddRectFilled({x + neutral + std::min(0.f, amount), y + 17},
                        {x + neutral + std::max(0.f, amount), y + 20},
                        meterActive, 1);
  if (centered)
    draw->AddLine({x + neutral, y + 15}, {x + neutral, y + 21}, meterMuted);
}
void drawControllerCheck(float l, float t, float w, const ControllerCheck &check,
                                const XINPUT_GAMEPAD &pad, bool connected, ControllerId slot) {
  const auto screen = ImGui::GetIO().DisplaySize;
  if (screen.x > 0 && screen.y > 0) {
    ImGui::GetForegroundDrawList()->AddRectFilled({0, 0}, screen, IM_COL32(0, 0, 0, 120));
    nextOverlayShield = hitRect({0, 0}, screen);
  }
  panel(l, t, l + w, t + settingsHeight);
  label(l + 22, t + 16, text("Kontrolcümü test et", "Test my controller"));
  char xinput[20]{};
  if (connected && !isNativeController(slot))
    std::snprintf(xinput, sizeof(xinput), "XInput %d", int(slot) + 1);
  const char *source = !connected ? text("Kontrolcü bağlı değil", "No controller connected")
      : playStationCaptions ? "PlayStation"
      : isNativeController(slot) ? text("Yerel gamepad", "Native gamepad") : xinput;
  label(l + 22, t + 43, source, meterMuted);
  const char *leftTrigger = playStationCaptions ? "L2" : "LT";
  const char *rightTrigger = playStationCaptions ? "R2" : "RT";
  const char *steps[] = {
      buttonCaption(PadUp), buttonCaption(PadDown), buttonCaption(PadLeft), buttonCaption(PadRight),
      leftTrigger, rightTrigger, text("Düşük frekans titreşimi", "Low-frequency vibration"),
      text("Yüksek frekans titreşimi", "High-frequency vibration"),
  };
  const char *results[] = {
      "-", text("Geçti", "Passed"), text("Atlandı", "Skipped"),
      text("Hissedilmedi", "Not felt"), text("Komut başarısız", "Command failed"),
  };
  for (std::size_t i = 0; i < check.results.size(); ++i) {
    const float y = t + 76.f + float(i) * 23.f;
    const auto result = check.results[i];
    if (!check.interrupted && i == std::size_t(check.step))
      ImGui::GetForegroundDrawList()->AddRectFilled({l + 14, y - 2}, {l + w - 14, y + 19},
                                                     IM_COL32(35, 110, 94, 255), 4);
    const bool directionDown = connected && i <= std::size_t(CheckStep::Right) &&
                               (pad.wButtons & physical[PadUp + i]);
    label(l + 22, y, steps[i], directionDown ? meterActive : IM_COL32_WHITE);
    const auto *caption = results[std::size_t(result)];
    const auto colour = result == CheckResult::Passed ? meterActive
        : result == CheckResult::NoOutput || result == CheckResult::NotFelt ? meterWarning
                                                                           : meterMuted;
    label(l + w - 24 - ImGui::CalcTextSize(caption).x, y, caption, colour);
  }
  const float barWidth = (w - 68) * .5f;
  drawMeterAxis(l + 22, t + 270, barWidth, leftTrigger, pad.bLeftTrigger / 255.f, connected, false);
  drawMeterAxis(l + 46 + barWidth, t + 270, barWidth, rightTrigger, pad.bRightTrigger / 255.f,
                connected, false);
  const auto step = std::size_t(check.step);
  const auto *confirm = buttonCaption(PadA);
  const auto *skip = buttonCaption(PadX);
  char prompt[160]{};
  if (check.complete() || check.interrupted) {
    label(l + 22, t + 312, check.complete() ? text("Test tamamlandı", "Test complete")
                                            : text("Test durdu", "Test interrupted"));
    if (connected)
      std::snprintf(prompt, sizeof(prompt), text("%s ile yeniden başlat", "%s to restart"), confirm);
  } else if (check.step <= CheckStep::Right) {
    std::snprintf(prompt, sizeof(prompt), text("Yönleri ve tetikleri bırak, sonra %s yönüne bas.",
                                              "Release the triggers and D-pad, then press %s."), steps[step]);
  } else if (!check.testingMotor()) {
    std::snprintf(prompt, sizeof(prompt), text("İki tetiği bırak, sonra yalnız %s tuşunu sonuna kadar sık.",
                                              "Release both triggers, then squeeze %s fully."), steps[step]);
  } else if (check.motor == MotorPhase::Pulsing) {
    std::snprintf(prompt, sizeof(prompt), "%s", text("Titreşim gönderiliyor", "Sending vibration"));
  } else if (check.motor == MotorPhase::Feedback) {
    std::snprintf(prompt, sizeof(prompt), text("Titreşimi hissettin mi?  %s Evet   %s Hayır",
                                              "Did you feel it?  %s Yes   %s No"), confirm, skip);
  } else {
    std::snprintf(prompt, sizeof(prompt), text("Kısa titreşim için %s tuşuna bas.",
                                              "Press %s for a short vibration."), confirm);
  }
  label(l + 22, t + 338, prompt);
  char footer[120];
  const bool canSkip = !check.complete() && !check.interrupted && check.motor == MotorPhase::Ready;
  if (canSkip)
    std::snprintf(footer, sizeof(footer), text("%s Atla   %s Geri", "%s Skip   %s Back"),
                  skip, buttonCaption(PadB));
  else
    std::snprintf(footer, sizeof(footer), text("%s Geri", "%s Back"), buttonCaption(PadB));
  label(l + 22, t + 377, footer, meterMuted);
  const auto drawButton = [&](int slot, float x, const char *caption, OverlayClick action) {
    const ImVec2 a{x, t + 370}, b{x + 122, t + 402};
    nextOverlayTargets[slot] = {hitRect(a, b), action};
    auto *draw = ImGui::GetForegroundDrawList();
    draw->AddRectFilled(a, b, IM_COL32(47, 55, 65, 255), 4);
    label(x + (122 - ImGui::CalcTextSize(caption).x) / 2, t + 376, caption);
  };
  drawButton(0, l + w - 144, text("Geri", "Back"), OverlayClick::CtrlCheckBack);
  if ((check.complete() || check.interrupted) && connected)
    drawButton(1, l + w - 278, text("Yeniden başlat", "Restart"), OverlayClick::CtrlCheckRestart);
}

static void drawMeterButtons(float x, float y, float width,
                             std::uint16_t available, std::uint16_t down,
                             std::uint16_t suppressed) {
  const float cell = width / 5;
  for (int i = 0; i < 10; ++i) {
    const auto mask = 1u << i;
    if (!(available & mask))
      continue;
    const auto button = meterButtonOrder[i];
    const float left = x + (i % 5) * cell + (cell - glyphWidth(button)) * .5f;
    const float top = y + (i / 5) * 23.f;
    drawButtonGlyph(left, top, button,
                    (suppressed & mask) ? meterWarning
                    : (down & mask) ? meterActive : meterMuted);
  }
}
void drawInputMeter(float width, float y, const XINPUT_GAMEPAD &gamepad,
                           bool connected, ControllerId slot, bool singlePad,
                           const DrivingInputSample &sample) {
  constexpr float column = meterColumn;
  const float left = meterMargin, right = width - meterMargin - column;
  char slotText[48];
  std::snprintf(slotText, sizeof(slotText), "%s", text("Kontrolcü bekleniyor", "Waiting for controller"));
  if (connected) {
    if (isNativeController(slot))
      std::snprintf(slotText, sizeof(slotText), "%s", text("Yerel gamepad / adaptör", "Native gamepad / adapter"));
    else
      std::snprintf(slotText, sizeof(slotText), text("Kontrolcü %d", "Controller %d"), int(slot) + 1);
  }
  hudLabel(left, y, slotText, meterActive);
  const char *status = !connected ? text("Kontrolcü bağlı değil", "Controller disconnected")
                       : !singlePad || sample.ambiguous ? text("Birden çok cihaz", "Multiple devices")
                       : !sample.tick ? text("LFS’den veri bekleniyor", "Waiting for LFS input")
                       : sample.axesFiltered ? text("Eksenler sıfırda", "Axes at neutral")
                       : sample.buttonsFiltered ? text("Tuş filtresi açık", "Buttons filtered")
                       : text("Oyunun gördüğü", "Seen by LFS");
  hudLabel(right, y, status, sample.tick ? meterActive : meterWarning);
  drawMeterAxis(left, y + 22, column, text("Direksiyon", "Steering"),
                axisFraction(gamepad.sThumbLX, -32768, 32767), connected, true);
  drawMeterAxis(left, y + 46, column, text("Gaz (RT)", "Throttle (RT)"),
                gamepad.bRightTrigger / 255.f, connected, false);
  drawMeterAxis(left, y + 70, column, text("Fren (LT)", "Brake (LT)"),
                gamepad.bLeftTrigger / 255.f, connected, false);
  drawMeterAxis(right, y + 22, column, text("Sol X", "Left X"), sample.steering,
                sample.steeringAvailable, true);
  if (sample.splitPedals) {
    drawMeterAxis(right, y + 46, column, text("Gaz (RT)", "Throttle (RT)"), sample.throttle, true, false);
    drawMeterAxis(right, y + 70, column, text("Fren (LT)", "Brake (LT)"), sample.brake, true, false);
  } else {
    drawMeterAxis(right, y + 46, column, text("Ortak Z (LT/RT)", "Combined Z (LT/RT)"), sample.triggers,
                  sample.triggersAvailable, true);
  }

  const auto raw = gamepad.wButtons;
  char direction[40];
  std::snprintf(direction, sizeof(direction), "D-pad  %s%s%s%s%s",
                raw & XINPUT_GAMEPAD_DPAD_UP ? "↑" : "",
                raw & XINPUT_GAMEPAD_DPAD_DOWN ? "↓" : "",
                raw & XINPUT_GAMEPAD_DPAD_LEFT ? "←" : "",
                raw & XINPUT_GAMEPAD_DPAD_RIGHT ? "→" : "",
                (raw & 0xf) ? "" : connected ? text("Nötr", "Neutral") : "-");
  hudLabel(left, y + 94, direction, (raw & 0xf) ? meterActive : meterMuted);
  static const char *povNames[] = {"↑", "↑→", "→", "↓→", "↓", "↓←", "←", "↑←"};
  const bool povMoved = sample.povAvailable && sample.pov < 36000;
  const char *pov = !sample.povAvailable ? "-" : !povMoved ? text("Nötr", "Neutral")
                         : povNames[((sample.pov + 2250) / 4500) % 8];
  std::snprintf(direction, sizeof(direction), "D-pad  %s", pov);
  hudLabel(right, y + 94, direction, povMoved ? meterActive : meterMuted);

  if (cfg.controllerIcons) {
    std::uint16_t rawDown = 0;
    for (int i = 0; i < 10; ++i)
      if (raw & physical[meterButtonOrder[i]])
        rawDown |= 1u << i;
    drawMeterButtons(left, y + 114, column, connected ? 0x3ff : 0, rawDown, 0);
    drawMeterButtons(right, y + 114, column, sample.buttonsAvailable,
                     sample.buttonsDown, sample.buttonsSuppressed);
  }
}
static std::string drivingToastText;
static double drivingToastUntil = 0;
static IndicatorToggleTracker indicatorTracker;
static HeadlightFlashState headlightFlash;
static DangerousShortcutGuard dangerousGuard;
static std::uint32_t lastObservedLights = 0;

void resetDrivingShortcutRuntime() {
  indicatorTracker.reset();
  headlightFlash.reset();
  dangerousGuard.reset();
  lastObservedLights = 0;
}
void observeDrivingLights(std::uint32_t showLights, double now) {
  lastObservedLights = showLights;
  indicatorTracker.observeShowLights(showLights, now);
}
void pollDrivingShortcutEffects(double now) {
  if (const char *cmd = headlightFlash.pollRestore(now)) {
    if (simCommand(cmd) && cfg.diagnostics)
      log("Driving shortcut flash restore: %s", cmd);
  }
}

void showDrivingToast(std::string message, double now, double duration) {
  drivingToastText = std::move(message);
  drivingToastUntil = now + duration;
}

void executeDrivingShortcut(int index, double now) {
  if (index < 0 || index >= int(drivingShortcuts.size()))
    return;
  const auto &sc = drivingShortcuts[index];
  if (!dangerousGuard.checkOrArm(index, now)) {
    char confirmMsg[128];
    std::snprintf(confirmMsg, sizeof(confirmMsg),
                  text("Onay için tekrar bas: %s", "Press again to confirm: %s"),
                  sc.label.get(cfg.language));
    showDrivingToast(confirmMsg, now, DangerousShortcutGuard::confirmWindowSeconds);
    return;
  }
  if (sc.guardConfirm)
    clearDrivingToast();
  if (index == shortcutIndexHeadFlash) {
    const auto previousFlash = headlightFlash;
    const char *cmd = headlightFlash.trigger(lastObservedLights, now);
    if (cmd && simCommand(cmd)) {
      if (cfg.diagnostics)
        log("Driving shortcut: %s (%s)", sc.key, cmd);
    } else if (cmd) {
      headlightFlash = previousFlash;
    }
    return;
  }
  const auto previous = indicatorTracker;
  const char *command = indicatorTracker.commandForShortcut(index, now);
  if (command && simCommand(command)) {
    if (cfg.diagnostics)
      log("Driving shortcut: %s (%s)", sc.key, command);
  } else {
    indicatorTracker = previous;
  }
}

void clearDrivingToast() { drivingToastUntil = 0; }
bool drivingToastVisible(double now) { return !drivingToastText.empty() && now < drivingToastUntil; }
void drawDrivingToast(float width, float height) {
  const auto textW = ImGui::CalcTextSize(drivingToastText.c_str()).x;
  const float w = std::min(width - 40.f, std::max(150.f, textW + 28.f));
  const float h = 34.f;
  const float l = (width - w) * .5f;
  const float t = height - h - 18.f;
  auto *draw = ImGui::GetForegroundDrawList();
  draw->AddRectFilled({l, t}, {l + w, t + h}, IM_COL32(15, 22, 32, 215), 7);
  draw->AddRect({l, t}, {l + w, t + h}, IM_COL32(65, 255, 196, 190), 7, 0, 1.5f);
  label(l + (w - textW) * .5f, t + 7.f, drivingToastText.c_str());
}

void drawDrivingTelemetryHud(float width, float height, const DrivingHudSnapshot &hud) {
  constexpr float w = 276.f, h = 116.f;
  if (width < w + 24.f || height < h + 80.f)
    return;
  const float l = (width - w) * .5f;
  const float t = height - h - 60.f;
  panel(l, t, l + w, t + h);
  auto *draw = ImGui::GetForegroundDrawList();

  const char *modeNames[] = {text("Kapalı", "Off"), text("Dengeli", "Balanced"),
                             text("Güçlü", "Strong"), text("Drift", "Drift")};
  const unsigned modeIdx = std::min(unsigned(hud.assistMode), 3u);
  char header[48];
  std::snprintf(header, sizeof(header), "%s · %s",
                hud.carCode[0] ? hud.carCode.data() : "LFS", modeNames[modeIdx]);
  hudLabel(l + 12.f, t + 7.f, header, hud.assistActive ? meterActive : meterMuted);

  // Gear pill + Shift-light RPM bar (top strip)
  char gearTxt[4] = "-";
  if (hud.freshTelemetry) {
    if (hud.gear == 0)
      std::snprintf(gearTxt, sizeof(gearTxt), "R");
    else if (hud.gear == 1)
      std::snprintf(gearTxt, sizeof(gearTxt), "N");
    else
      std::snprintf(gearTxt, sizeof(gearTxt), "%u", unsigned(hud.gear - 1));
  }
  const float gearX = l + 12.f, gearY = t + 27.f;
  draw->AddRectFilled({gearX, gearY}, {gearX + 20.f, gearY + 18.f},
                      hud.shiftLight ? IM_COL32(215, 42, 62, 240) : IM_COL32(34, 44, 56, 235), 4);
  const auto gearW = ImGui::CalcTextSize(gearTxt).x;
  hudLabel(gearX + (20.f - gearW) * .5f, gearY + 1.f, gearTxt, IM_COL32_WHITE);

  const float rpmL = gearX + 26.f, rpmW = 148.f, rpmY = gearY + 5.f;
  draw->AddRectFilled({rpmL, rpmY}, {rpmL + rpmW, rpmY + 8.f}, IM_COL32(34, 44, 56, 230), 3);
  if (hud.freshTelemetry && hud.rpmNormalized > 0.01f) {
    const float fill = std::clamp(hud.rpmNormalized, 0.f, 1.f);
    const ImU32 rpmCol = hud.shiftLight ? IM_COL32(255, 58, 72, 255)
        : fill > 0.80f ? meterWarning : meterActive;
    draw->AddRectFilled({rpmL, rpmY}, {rpmL + rpmW * fill, rpmY + 8.f}, rpmCol, 3);
  }
  if (hud.pitLimiter) {
    const float pitX = l + w - 42.f, pitY = t + 7.f;
    draw->AddRectFilled({pitX, pitY}, {pitX + 30.f, pitY + 15.f}, IM_COL32(32, 115, 225, 235), 3);
    hudLabel(pitX + 4.f, pitY - 1.f, "PIT", IM_COL32_WHITE);
  }

  // Steering assist & countersteer bar (left column)
  const float barL = l + 12.f, barW = 174.f, barY = t + 55.f, barCenter = barL + barW * .5f;
  const float halfW = barW * .5f;
  draw->AddRectFilled({barL, barY}, {barL + barW, barY + 8.f}, IM_COL32(34, 44, 56, 230), 3);
  const float lim = std::clamp(hud.lockLimit, 0.f, 1.f) * halfW;
  draw->AddRectFilled({barCenter - lim, barY + 1.f}, {barCenter + lim, barY + 7.f},
                      IM_COL32(78, 223, 186, 110), 2);
  draw->AddLine({barCenter - lim, barY - 2.f}, {barCenter - lim, barY + 10.f}, meterActive, 1.5f);
  draw->AddLine({barCenter + lim, barY - 2.f}, {barCenter + lim, barY + 10.f}, meterActive, 1.5f);
  draw->AddLine({barCenter, barY - 2.f}, {barCenter, barY + 10.f}, meterMuted, 1.f);

  if (std::abs(hud.correction) > .005f) {
    const float corr = std::clamp(hud.correction, -1.f, 1.f) * halfW;
    draw->AddRectFilled({barCenter + std::min(0.f, corr), barY + 2.f},
                        {barCenter + std::max(0.f, corr), barY + 6.f}, meterWarning, 1);
  }
  const float sent = std::clamp(hud.sentSteering, -1.f, 1.f) * halfW;
  draw->AddRectFilled({barCenter + sent - 1.5f, barY - 3.f},
                      {barCenter + sent + 1.5f, barY + 11.f}, IM_COL32_WHITE, 1);

  char stats[48];
  const long lockPct = std::lround(hud.lockLimit * 100.f);
  const long corrPct = std::lround(hud.correction * 100.f);
  if (corrPct != 0)
    std::snprintf(stats, sizeof(stats), text("Kilit %ld%%  Karşı %+ld%%", "Lock %ld%%  CS %+ld%%"),
                  lockPct, corrPct);
  else
    std::snprintf(stats, sizeof(stats), text("Kilit %ld%%", "Lock %ld%%"), lockPct);
  hudLabel(barL, t + 69.f, stats, IM_COL32(226, 235, 244, 255));

  // Motor levels micro-bars
  const float motorY = t + 95.f, motorW = 76.f;
  auto drawMotorBar = [&](float x, const char *tag, float level) {
    hudLabel(x, motorY - 5.f, tag, meterMuted);
    const float bx = x + 13.f, bw = motorW - 13.f;
    draw->AddRectFilled({bx, motorY}, {bx + bw, motorY + 5.f}, IM_COL32(34, 44, 56, 220), 2);
    if (level > .01f)
      draw->AddRectFilled({bx, motorY}, {bx + bw * std::clamp(level, 0.f, 1.f), motorY + 5.f},
                          hud.frontBrakeLockup ? IM_COL32(255, 110, 90, 255) : meterActive, 2);
  };
  drawMotorBar(barL, "L", hud.rumbleLeft);
  drawMotorBar(barL + 94.f, "R", hud.rumbleRight);

  // 4-wheel grip / lockup box (right column)
  const float wx0 = l + 208.f, wy0 = t + 26.f;
  if (!hud.freshTelemetry) {
    hudLabel(wx0 + 18.f, wy0 + 26.f, "-", meterMuted);
    return;
  }
  if (!hud.hasWheels) {
    hudLabel(wx0 + 4.f, wy0 + 26.f, "InSim", meterMuted);
    return;
  }
  // OutSim wheel indices: 0=RL, 1=RR, 2=FL, 3=FR
  constexpr int layoutOrder[4] = {2, 3, 0, 1};
  for (int i = 0; i < 4; ++i) {
    const int wheelIdx = layoutOrder[i];
    const int col = i % 2, row = i / 2;
    const float px = wx0 + col * 32.f;
    const float py = wy0 + row * 40.f;
    const bool touching = hud.wheelTouching[wheelIdx];
    const float slip = hud.wheelSlip[wheelIdx];
    const bool isFront = wheelIdx >= 2;
    ImU32 fill = IM_COL32(62, 72, 84, 190);
    if (touching) {
      if (isFront && hud.frontBrakeLockup && slip >= .20f)
        fill = IM_COL32(255, 76, 76, 255);
      else if (slip >= .65f)
        fill = IM_COL32(255, 116, 78, 255);
      else if (slip >= .30f)
        fill = meterWarning;
      else
        fill = meterActive;
    }
    draw->AddRectFilled({px, py}, {px + 18.f, py + 28.f}, fill, 4);
    draw->AddRect({px, py}, {px + 18.f, py + 28.f}, IM_COL32(12, 19, 28, 220), 4, 0, 1.5f);
  }
  if (hud.frontBrakeLockup || hud.softAbsActive) {
    const char *absTag = "ABS";
    const float tw = ImGui::CalcTextSize(absTag).x;
    const float badgeX = wx0 + 25.f - tw * .5f;
    const float badgeY = wy0 + 28.f;
    draw->AddRectFilled({badgeX - 4.f, badgeY}, {badgeX + tw + 4.f, badgeY + 15.f},
                        hud.softAbsActive ? IM_COL32(225, 130, 32, 240) : IM_COL32(220, 48, 48, 240), 3);
    hudLabel(badgeX, badgeY - 1.f, absTag, IM_COL32_WHITE);
  }
}

void drawQuickMenu(float width, float height, QuickAction selection,
                          const QuickHubState &hub, bool sticky) {
  const bool hasLists = cfg.drivingShortcutsMode != DrivingShortcutMode::Off;
  const float w = std::min(hasLists ? 520.f : 390.f, width - 24.f);
  const float l = (width - w) * .5f;
  const float h = hub.tab == 0 ? (hasLists ? 156.f : 126.f) : 292.f;
  const float t = std::max(18.f, std::min(height * .42f, height - h - 22.f));
  panel(l, t, l + w, t + h);
  auto *draw = ImGui::GetForegroundDrawList();

  float contentTop = t + 12.f;
  if (hasLists) {
    const char *tabNames[] = {
        text("Hızlı", "Quick"),
        drivingShortcutCategories[0].label.get(cfg.language),
        text("Görüş", "View"),
        drivingShortcutCategories[2].label.get(cfg.language),
        drivingShortcutCategories[3].label.get(cfg.language),
    };
    const float tabsLeft = l + 12.f, tabsWidth = w - 24.f;
    const float tabW = tabsWidth / QuickHubState::tabCount;
    for (int i = 0; i < QuickHubState::tabCount; ++i) {
      const float x0 = tabsLeft + i * tabW + 2.f, x1 = tabsLeft + (i + 1) * tabW - 2.f;
      const bool active = hub.tab == i;
      draw->AddRectFilled({x0, t + 10.f}, {x1, t + 36.f},
                          active ? IM_COL32(35, 110, 94, 255) : IM_COL32(36, 44, 56, 220), 5);
      const auto tw = ImGui::CalcTextSize(tabNames[i]).x;
      label(x0 + ((x1 - x0) - tw) * .5f, t + 14.f, tabNames[i],
            active ? IM_COL32_WHITE : meterMuted);
    }
    contentTop = t + 44.f;
  }

  if (hub.tab == 0) {
    auto option = [&](float x, float y, const char *name, QuickAction action) {
      label(x - ImGui::CalcTextSize(name).x * .5f, y, name,
            action == selection ? IM_COL32(70, 255, 205, 255)
                                : IM_COL32(230, 239, 248, 255));
    };
    option(width * .5f, contentTop + 2.f, text("↑ Kamera", "↑ Camera"), QuickAction::Camera);
    option(l + w * .23f, contentTop + 38.f, text("← Ayna", "← Mirrors"), QuickAction::Mirror);
    option(l + w * .77f, contentTop + 38.f, text("Pit bilgisi →", "Pit info →"), QuickAction::Pit);
    char hint[160];
    if (sticky)
      std::snprintf(hint, sizeof(hint),
                    text("Sağ analog + %s: uygula   |   %s/%s: sekme   |   %s/%s: kapat",
                         "Right stick + %s: apply   |   %s/%s: tab   |   %s/%s: close"),
                    buttonCaption(PadA), buttonCaption(PadLB), buttonCaption(PadRB),
                    buttonCaption(PadB), quickButtonCaption());
    else if (hasLists)
      std::snprintf(hint, sizeof(hint),
                    text("%s bırak: uygula   |   %s/%s: tüm kısayollar",
                         "Release %s: apply   |   %s/%s: all shortcuts"),
                    quickButtonCaption(), buttonCaption(PadLB), buttonCaption(PadRB));
    else
      std::snprintf(hint, sizeof(hint),
                    text("%s tuşunu bırak: uygula   |   Ortada: iptal",
                         "Release %s to apply   |   Center stick to cancel"),
                    quickButtonCaption());
    label(width * .5f - ImGui::CalcTextSize(hint).x * .5f, contentTop + 76.f, hint, meterMuted);
    return;
  }

  const auto &cat = drivingShortcutCategories[hub.tab - 1];
  const int selRow = std::clamp(hub.row[hub.tab - 1], 0, cat.count - 1);
  constexpr int visibleRows = 7;
  const int start = std::clamp(selRow - visibleRows / 2, 0, std::max(0, cat.count - visibleRows));
  const int end = std::min(cat.count, start + visibleRows);
  for (int r = start; r < end; ++r) {
    const float y = contentTop + float(r - start) * 29.f;
    if (r == selRow)
      draw->AddRectFilled({l + 14.f, y - 1.f}, {l + w - 14.f, y + 25.f},
                          IM_COL32(35, 110, 94, 255), 5);
    const int scIdx = cat.first + r;
    const auto &sc = drivingShortcuts[scIdx];
    const bool liveOn = drivingShortcutLiveActive(scIdx, lastObservedLights, indicatorTracker.state);
    label(l + 22.f, y + 2.f, sc.label.get(cfg.language),
          r == selRow ? IM_COL32_WHITE : IM_COL32(226, 235, 244, 255));
    char rightHint[48];
    if (sc.guardConfirm)
      std::snprintf(rightHint, sizeof(rightHint), "%s · 2x", sc.keyHint);
    else
      std::snprintf(rightHint, sizeof(rightHint), "%s", sc.keyHint);
    const auto keyW = ImGui::CalcTextSize(rightHint).x;
    if (liveOn)
      draw->AddCircleFilled({l + w - 24.f - keyW - 10.f, y + 12.f}, 4.f, meterActive, 12);
    const ImU32 keyColour = sc.guardConfirm && r == selRow ? meterWarning
        : r == selRow ? IM_COL32(190, 255, 232, 255) : meterMuted;
    label(l + w - 24.f - keyW, y + 2.f, rightHint, keyColour);
  }
  char footer[128];
  std::snprintf(footer, sizeof(footer),
                text("%s Uygula   |   %s/%s Sekme   |   %s / %s Kapat",
                     "%s Trigger   |   %s/%s Tab   |   %s / %s Close"),
                buttonCaption(PadA), buttonCaption(PadLB), buttonCaption(PadRB),
                buttonCaption(PadB), quickButtonCaption());
  label(width * .5f - ImGui::CalcTextSize(footer).x * .5f, t + h - 30.f, footer, meterMuted);
}
void applyQuickAction(QuickAction action) {
  switch (action) {
  case QuickAction::Camera:
    simCommand("/press v");
    break;
  case QuickAction::Pit:
    simCommand("/press f12");
    break;
  case QuickAction::Mirror:
    simCommand("/shift m");
    break;
  case QuickAction::None:
    return;
  }
  if (cfg.diagnostics)
    log("Quick action: %u", unsigned(action));
}
void drawReplay(float width, float height, const ReplayState &replay) {
  char clock[64];
  const unsigned now = replay.position / 1000, total = replay.duration / 1000;
  if (replay.seeking)
    std::snprintf(clock, sizeof(clock), "%s", text("Tekrar sarılıyor...", "Seeking..."));
  else
    std::snprintf(clock, sizeof(clock), "%u:%02u / %u:%02u",
                  now / 60, now % 60, total / 60, total % 60);
  if (!cfg.controllerIcons) {
    drawCornerHints(width, height, true, {{-1, clock}});
    return;
  }
  drawCornerHints(width, height, false, {
      {cfg.bindings[Confirm], replay.paused ? text("Oynat", "Play") : text("Duraklat", "Pause")},
      {cfg.bindings[Back], text("Menü", "Menu")}});
  drawCornerHints(width, height, true, {{-1, clock}, {PadLT, "-5 s"}, {PadRT, "+5 s"}});
}
void drawRecovery(float width, float height, RecoveryPhase phase,
                         RaceSession session, bool connected, bool canResume) {
  if (width < 64)
    return;
  const char *title = text("Kontrolcü bağlantısı kesildi", "Controller disconnected");
  const char *detail = text("Kontrolcüyü yeniden bağla", "Reconnect your controller");
  char hint[96];
  switch (phase) {
  case RecoveryPhase::Pausing:
    detail = text("Oyun duraklatılıyor...", "Pausing the game...");
    break;
  case RecoveryPhase::Paused:
    if (connected) {
      title = text("Kontrolcü yeniden bağlandı", "Controller reconnected");
      if (session == RaceSession::Unknown)
        detail = text("Oyun durumu doğrulanıyor...", "Checking game state...");
      else if (canResume) {
        std::snprintf(hint, sizeof(hint), text("%s: Devam et", "%s: Resume"), bindingName(Confirm));
        detail = hint;
      } else
        detail = text("Devam etmek için açık menüyü kapat", "Close the menu to resume");
    } else
      detail = text("Oyun duraklatıldı. Kontrolcüyü yeniden bağla.", "Game paused. Reconnect your controller.");
    break;
  case RecoveryPhase::Resuming:
    title = text("Kontrolcü yeniden bağlandı", "Controller reconnected");
    detail = text("Sürüşe dönülüyor...", "Resuming the race...");
    break;
  default:
    if (session == RaceSession::Multiplayer)
      detail = text("Çevrimiçi yarış sürüyor", "Online race still running");
    break;
  }
  const float w = std::min(width - 20, std::max(ImGui::CalcTextSize(title).x,
                                               ImGui::CalcTextSize(detail).x) + 32);
  const float l = (width - w) * .5f, t = height * .28f;
  panel(l, t, l + w, t + 72);
  auto d = ImGui::GetForegroundDrawList();
  d->PushClipRect({l, t}, {l + w, t + 72}, true);
  label(l + 16, t + 12, title, IM_COL32(255, 210, 90, 255));
  label(l + 16, t + 42, detail);
  d->PopClipRect();
}
void drawFinishHold(const Item &item, float width, float progress) {
  if (width < 64)
    return;
  auto button = pixel(item.rect.l, item.rect.t);
  const auto *hint = text("Yarışı bitirmek için basılı tut", "Hold to end the race");
  const float buttonWidth = hudButtonWidth(cfg.bindings[Confirm]);
  const float w = std::min(buttonWidth + ImGui::CalcTextSize(hint).x + 30, width - 20);
  const float left = std::clamp(button.x, 10.f, std::max(10.f, width - w - 10));
  const float top = std::max(10.f, button.y - 54);
  auto draw = ImGui::GetForegroundDrawList();
  draw->PushClipRect({left, top}, {left + w, top + 44}, true);
  drawHudButton(left + 12, top + 4, cfg.bindings[Confirm], IM_COL32(245, 245, 245, 255));
  hudLabel(left + 16 + buttonWidth, top + 6, hint);
  const float right = left + w - 12;
  draw->AddRectFilled({left + 12, top + 34}, {right, top + 38},
                      IM_COL32(75, 87, 100, 255), 2);
  if (progress > 0)
    draw->AddRectFilled({left + 12, top + 34},
                        {left + 12 + (right - left - 12) * progress, top + 38},
                        IM_COL32(65, 255, 196, 255), 2);
  draw->PopClipRect();
}
void drawUnsavedSettingsPrompt(float width, float height, int choice) {
  if (width < 120 || height < 120)
    return;
  const float w = std::min(width - 24.f, 464.f), h = 158.f;
  const float l = (width - w) * .5f, t = (height - h) * .5f;
  auto *draw = ImGui::GetForegroundDrawList();
  draw->AddRectFilled({0, 0}, {width, height}, IM_COL32(0, 0, 0, 120));
  panel(l, t, l + w, t + h);
  nextOverlayShield = hitRect({0, 0}, {width, height});
  label(l + 22, t + 16, text("Kaydedilmemiş değişiklikler", "Unsaved changes"), meterWarning);
  label(l + 22, t + 48,
        text("Ayarları kaydetmeden çıkmak istiyor musun?",
             "Leave LfsPad settings without saving changes?"));

  const char *captions[] = {
      text("Kaydet ve çık", "Save & leave"),
      text("Vazgeç", "Discard"),
      text("Kal", "Stay"),
  };
  const OverlayClick actions[] = {
      OverlayClick::UnsavedSave,
      OverlayClick::UnsavedDiscard,
      OverlayClick::UnsavedStay,
  };
  const float btnW = (w - 64.f) / 3.f;
  const float btnY0 = t + 98.f, btnY1 = t + 134.f;
  for (int i = 0; i < 3; ++i) {
    const float bx0 = l + 22.f + float(i) * (btnW + 10.f);
    const ImVec2 a{bx0, btnY0}, b{bx0 + btnW, btnY1};
    const bool focus = choice == i;
    nextOverlayTargets[i] = {hitRect(a, b), actions[i]};
    draw->AddRectFilled(a, b, focus ? IM_COL32(36, 104, 90, 255) : IM_COL32(47, 55, 65, 255), 5);
    if (focus)
      draw->AddRect(a, b, meterActive, 5, 0, 1.5f);
    const auto tw = ImGui::CalcTextSize(captions[i]).x;
    label(bx0 + (btnW - tw) * .5f, btnY0 + 8.f, captions[i]);
  }
}
} // namespace pad
