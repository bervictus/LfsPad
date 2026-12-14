#include "runtime_state.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace pad {
void syncAllSliders() {
  nativeOptions::syncSlider(0, std::round(cfg.deadzone * 100.f));
  nativeOptions::syncSlider(1, cfg.cursorSpeed);
  nativeOptions::syncSlider(2, float(cfg.rumbleStrength));
  nativeOptions::syncSlider(3, std::round(cfg.steeringDeadzone * 100.f));
  nativeOptions::syncSlider(4, std::round(cfg.triggerDeadzone * 100.f));
}
void adjustSetting(int row, int direction) {
  switch (row) {
  case controllerSetting:
    cfg.slot = (cfg.slot + 1 + direction + 6) % 6 - 1;
    missingSlot = false;
    break;
  case deadzoneSetting:
    cfg.deadzone = std::clamp(cfg.deadzone + direction * .01f, .1f, .45f);
    nativeOptions::syncSlider(0, std::round(cfg.deadzone * 100.f));
    break;
  case cursorSpeedSetting:
    cfg.cursorSpeed =
        std::clamp(cfg.cursorSpeed + direction * 50.f, 200.f, 2400.f);
    nativeOptions::syncSlider(1, cfg.cursorSpeed);
    break;
  case quickMenuSetting:
    cfg.quickButton =
        (cfg.quickButton + direction + int(quickMasks.size())) % int(quickMasks.size());
    break;
  case secondaryModifierSetting:
    cfg.secondaryModifier =
        (cfg.secondaryModifier + direction + int(secondaryModMasks.size())) %
        int(secondaryModMasks.size());
    break;
  case longPressModeSetting:
    cfg.longPressMode = (cfg.longPressMode + direction + 3) % 3;
    break;
  case drivingShortcutsModeSetting:
    cfg.drivingShortcutsMode =
        DrivingShortcutMode((int(cfg.drivingShortcutsMode) + 3 + direction) % 3);
    break;
  case rumbleSetting:
    cfg.rumbleStrength = std::clamp(cfg.rumbleStrength + direction * 10, 0, 100);
    if (cfg.rumbleStrength > 0)
      rumbleZeroNotice = false;
    nativeOptions::syncSlider(2, float(cfg.rumbleStrength));
    break;
  case steeringSetting:
    cfg.steeringCurve = SteeringCurve((int(cfg.steeringCurve) + 3 + direction) % 3);
    break;
  case steeringHelpSetting:
    cfg.steeringHelp = SteeringHelp((int(cfg.steeringHelp) + 4 + direction) % 4);
    break;
  default:
    if (row >= firstDrivingFeelSetting && row < settingCount) {
      const int feelRow = row - firstDrivingFeelSetting;
      if (feelRow == 0) {
        cfg.steeringDeadzone = std::clamp(cfg.steeringDeadzone + direction * .01f, 0.f, .25f);
        nativeOptions::syncSlider(3, std::round(cfg.steeringDeadzone * 100.f));
      } else if (feelRow == 1)
        cfg.throttleCurve = PedalCurve((int(cfg.throttleCurve) + 3 + direction) % 3);
      else if (feelRow == 2)
        cfg.brakeCurve = PedalCurve((int(cfg.brakeCurve) + 3 + direction) % 3);
      else if (feelRow == 3) {
        cfg.triggerDeadzone = std::clamp(cfg.triggerDeadzone + direction * .01f, 0.f, .15f);
        nativeOptions::syncSlider(4, std::round(cfg.triggerDeadzone * 100.f));
      } else if (feelRow == 4)
        cfg.brakeAssist = !cfg.brakeAssist;
      else if (feelRow == 5)
        cfg.rumbleMode = RumbleMode((int(cfg.rumbleMode) + 3 + direction) % 3);
      else if (feelRow == 6)
        cfg.triggerFeedback = !cfg.triggerFeedback;
      else
        cfg.gamepadLed = !cfg.gamepadLed;
    } else if (row >= firstDrivingShortcutSetting && row < firstDrivingFeelSetting) {
      const int slot = row - firstDrivingShortcutSetting;
      cfg.drivingShortcuts[slot] = cycleDrivingShortcut(cfg.drivingShortcuts[slot], direction);
    } else if (row >= firstBindingSetting && row < firstDrivingShortcutSetting) {
      const int action = row - firstBindingSetting;
      const int count = int(physical.size());
      rebind(cfg.bindings, action, (cfg.bindings[action] + direction + count) % count);
    }
    break;
  }
}

static void formatVersionLabel(char *verVal, std::size_t size) {
  if (updateView == UpdateView::Offer)
    std::snprintf(verVal, size, text("Güncelleme var: v%s", "Update ready: v%s"),
                  updateVersion.c_str());
  else if (updateView == UpdateView::Checking)
    std::snprintf(verVal, size, "%s", text("Denetleniyor...", "Checking..."));
  else if (updateView == UpdateView::Current)
    std::snprintf(verVal, size, text("v%s (güncel)", "v%s (up to date)"), LFSPAD_VERSION);
  else if (updateView == UpdateView::Failed)
    std::snprintf(verVal, size, "%s", text("Denetim başarısız", "Check failed"));
  else
    std::snprintf(verVal, size, text("v%s - denetle", "v%s - check"), LFSPAD_VERSION);
}

static void paintMainSettings(float contentTop) {
  using namespace nativeOptions;
  constexpr float labelL = -0.64f, labelR = -0.26f, ctrlL = -0.25f, ctrlR = 0.15f,
                  rightL = 0.20f, rightR = 0.52f, infoR = 0.92f, rowPitch = 0.052f,
                  pillH = 0.045f, sectionGap = 0.032f, arrowW = 0.030f,
                  sliderInset = 0.004f;
  auto recordFocus = [&](bool focused, Rect r) {
    if (focused) {
      settingsFocusRect = r;
      settingsFocusValid = true;
    }
  };
  auto isLeftFocus = [&](int row) {
    return settingsNav.column == SettingsColumn::Left && settingsNav.leftRow == row;
  };
  auto isRightFocus = [&](int row) {
    return settingsNav.column == SettingsColumn::Right && settingsNav.rightRow == row;
  };

  float y = contentTop;
  auto sectionHeader = [&](const char *title) {
    label({labelL, y, ctrlR, y + pillH}, title, Tone::Header);
    y += rowPitch;
  };
  auto pillRow = [&](int row, const char *name, const char *val) {
    label({labelL, y, labelR, y + pillH}, name, Tone::Label);
    const Rect r{ctrlL, y, ctrlR, y + pillH};
    button(r, val, ToggleRow + row, Tone::FrostedDark);
    recordFocus(isLeftFocus(row), r);
    y += rowPitch;
  };
  auto sliderRow = [&](int row, const char *name, unsigned slot, float val, float minV, float maxV) {
    label({labelL, y, labelR, y + pillH}, name, Tone::Label);
    const float sy0 = y + sliderInset, sy1 = y + pillH - sliderInset;
    button({ctrlL, sy0, ctrlL + arrowW, sy1}, "\xE2\x80\xB9", Decrease + row, Tone::FrostedDark);
    slider({ctrlL + arrowW, sy0, ctrlR - arrowW, sy1}, slot, val, minV, maxV);
    button({ctrlR - arrowW, sy0, ctrlR, sy1}, "\xE2\x80\xBA", Increase + row, Tone::FrostedDark);
    recordFocus(isLeftFocus(row), {ctrlL, sy0, ctrlR, sy1});
    y += rowPitch;
  };

  char ctrlVal[64], deadzoneLbl[64], speedLbl[64], rumbleLbl[64];
  if (cfg.slot == nativePreference)
    std::snprintf(ctrlVal, sizeof(ctrlVal), "%s", text("Yerel gamepad", "Native gamepad"));
  else if (cfg.slot >= 0)
    std::snprintf(ctrlVal, sizeof(ctrlVal), "%d", cfg.slot + 1);
  else
    std::snprintf(ctrlVal, sizeof(ctrlVal), "%s", text("Otomatik", "Auto"));

  const int deadzonePct = int(cfg.deadzone * 100.f + .5f);
  std::snprintf(deadzoneLbl, sizeof(deadzoneLbl),
                text("Menü ölü bölgesi (%d%%):", "Menu deadzone (%d%%):"), deadzonePct);
  std::snprintf(speedLbl, sizeof(speedLbl),
                text("İmleç hızı (%.0f):", "Cursor speed (%.0f):"), cfg.cursorSpeed);
  std::snprintf(rumbleLbl, sizeof(rumbleLbl),
                text("Sürüş titreşimi (%d%%):", "Driving vibration (%d%%):"), cfg.rumbleStrength);

  const char *steeringOptions[]{text("Doğrusal", "Linear"), text("Yumuşak", "Soft"),
                                text("Çok yumuşak", "Extra soft")};
  const char *steeringHelpOptions[]{text("Kapalı", "Off"), text("Dengeli", "Balanced"),
                                    text("Güçlü", "Strong"), text("Drift", "Drift")};
  const char *drivingShortcutModeOptions[]{text("D-pad + kısayol", "D-pad + chord"),
                                           text("Yalnızca kısayol", "Chord only"),
                                           text("Kapalı", "Off")};
  const char *longPressOptions[]{text("Kapalı", "Off"), "A / B / X / Y",
                                 text("Tüm tuşlar", "All buttons")};

  sectionHeader(text("GENEL", "GENERAL"));
  pillRow(controllerSetting, text("Kontrolcü:", "Controller:"), ctrlVal);
  sliderRow(deadzoneSetting, deadzoneLbl, 0, float(deadzonePct), 10.f, 45.f);
  sliderRow(cursorSpeedSetting, speedLbl, 1, cfg.cursorSpeed, 200.f, 2400.f);

  y += sectionGap;
  sectionHeader(text("SÜRÜŞ", "DRIVING"));
  sliderRow(rumbleSetting, rumbleLbl, 2, float(cfg.rumbleStrength), 0.f, 100.f);
  pillRow(steeringSetting, text("Direksiyon eğrisi:", "Steering curve:"),
          steeringOptions[unsigned(cfg.steeringCurve)]);
  pillRow(steeringHelpSetting, text("Direksiyon yardımı:", "Steering assist:"),
          steeringHelpOptions[unsigned(cfg.steeringHelp)]);
  pillRow(quickMenuSetting, text("Hızlı işlem menüsü:", "Quick actions:"), quickButtonCaption());
  pillRow(secondaryModifierSetting, text("İkincil tuş katmanı:", "Secondary layer:"),
          secondaryModifierCaption());
  pillRow(longPressModeSetting, text("Uzun basış katmanı:", "Long-press layer:"),
          longPressOptions[cfg.longPressMode]);
  pillRow(drivingShortcutsModeSetting, text("Sürüş kısayolları:", "Driving shortcuts:"),
          drivingShortcutModeOptions[unsigned(cfg.drivingShortcutsMode)]);

  // Right info block + AYARLAR actions column
  char padLine[64], buildLine[80], statusLine[96];
  if (!settingsConnected)
    std::snprintf(padLine, sizeof(padLine), "%s", text("Kontrolcü bağlı değil", "No controller connected"));
  else if (isNativeController(activeSlot))
    std::snprintf(padLine, sizeof(padLine), "%s",
                  playStationCaptions ? "PlayStation" : text("Yerel gamepad", "Native gamepad"));
  else
    std::snprintf(padLine, sizeof(padLine), text("Kontrolcü: XInput %d", "Controller: XInput %d"),
                  int(activeSlot) + 1);

  if (settingsProfileVersion) {
    if (!settingsCarCode.empty())
      std::snprintf(buildLine, sizeof(buildLine), "LFS %s · %s",
                    settingsProfileVersion, settingsCarCode.c_str());
    else
      std::snprintf(buildLine, sizeof(buildLine), "LFS %s", settingsProfileVersion);
  } else {
    if (!settingsCarCode.empty())
      std::snprintf(buildLine, sizeof(buildLine), "%s · %s",
                    text("LFS uyumlu mod", "LFS fallback mode"), settingsCarCode.c_str());
    else
      std::snprintf(buildLine, sizeof(buildLine), "%s", text("LFS uyumlu mod", "LFS fallback mode"));
  }

  if (missingSlot)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Seçtiğin kontrolcüyü bağla.", "Connect the selected controller."));
  else if (settingsSaveFailed)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Ayarlar kaydedilemedi.", "Settings could not be saved."));
  else if (rumbleZeroNotice)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Önce sürüş titreşimini artır.", "Increase driving vibration first."));
  else if (vibrationPreviewResult == ERROR_SUCCESS)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Titreşim komutu gönderildi.", "Vibration test sent."));
  else if (vibrationPreviewResult != ERROR_CANCELLED)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Titreşim sürücüsü reddetti.", "Vibration driver rejected command."));
  else if (cfg.quickButton == 0 && cfg.drivingShortcutsMode == DrivingShortcutMode::ChordOnly)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Kısayol modu için Hızlı menü tuşu açılmalı.",
                       "Enable a Quick actions button for chord mode."));
  else if (cfg.secondaryModifier > 0 && cfg.quickButton > 0 &&
           secondaryModMasks[cfg.secondaryModifier] == quickMasks[cfg.quickButton])
    std::snprintf(statusLine, sizeof(statusLine),
                  text("%s ortak: Kısayol+D-pad ve İkincil katman aktif.",
                       "%s shared: Chord+D-pad & Secondary layer active."),
                  secondaryModifierCaption());
  else if (updateView == UpdateView::Offer)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Kurmak için ana menüye dön.", "Return to main menu to install."));
  else if (cfg.secondaryModifier > 0 && cfg.longPressMode > 0)
    std::snprintf(statusLine, sizeof(statusLine),
                  text("Kontroller'de %s+tuş ve basılı tutarak ata.",
                       "Bind %s+btn or 0.3s hold in Controls."),
                  secondaryModifierCaption());
  else if (cfg.secondaryModifier > 0)
    std::snprintf(statusLine, sizeof(statusLine),
                  text("Kontroller'de %s + tuş/D-pad/Sağ analog ata.",
                       "Bind %s + button/D-pad/R-stick in Controls."),
                  secondaryModifierCaption());
  else if (cfg.longPressMode > 0)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Kontroller'de tuşa 0.3 sn basılı tutarak ata.",
                       "Hold a button 0.3s in Controls to bind."));
  else
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Tüm değişiklikler anında kaydedilir.", "All changes are saved automatically."));

  const char *infoLines[] = {
      "LfsPad v" LFSPAD_VERSION,
      padLine,
      buildLine,
      statusLine,
      text("LB/RB ile sütun değiştir.", "Use LB/RB to switch column."),
  };
  float iy = contentTop;
  for (const char *line : infoLines) {
    label({rightL, iy, infoR, iy + 0.040f}, line, Tone::Info);
    iy += 0.044f;
  }

  float ry = contentTop + 0.25f;
  label({rightL, ry, rightR, ry + pillH}, text("AYARLAR", "SETTINGS"), Tone::Header);
  ry += rowPitch;

  struct RightBtn {
    const char *caption;
    unsigned act;
    Tone tone;
  };
  const RightBtn rightButtons[] = {
      {text("Tuş atamaları", "Button bindings"), OpenBindings, Tone::FrostedLight},
      {text("Sürüş kısayolları", "Driving shortcuts"), OpenDrivingShortcuts, Tone::FrostedLight},
      {text("Sürüş hissi ve donanım", "Driving feel & haptics"), OpenDrivingFeel, Tone::FrostedLight},
      {text("Titreşimi dene", "Test vibration"), TestVibration, Tone::FrostedLight},
  };
  for (int i = 0; i < int(std::size(rightButtons)); ++i) {
    const Rect r{rightL, ry, rightR, ry + pillH};
    button(r, rightButtons[i].caption, rightButtons[i].act, rightButtons[i].tone);
    recordFocus(isRightFocus(i), r);
    ry += rowPitch;
  }
}

static void paintBindingsSettings(float contentTop) {
  using namespace nativeOptions;
  constexpr float labelL = -0.64f, labelR = -0.26f, ctrlL = -0.25f, ctrlR = 0.15f,
                  rightL = 0.20f, rightR = 0.52f, infoR = 0.92f, rowPitch = 0.054f,
                  pillH = 0.047f, rPitch = 0.049f, rPillH = 0.044f, sectionGap = 0.034f;
  auto recordFocus = [&](bool focused, Rect r) {
    if (focused) {
      settingsFocusRect = r;
      settingsFocusValid = true;
    }
  };
  auto isLeftFocus = [&](int row) {
    return settingsNav.column == SettingsColumn::Left && settingsNav.leftRow == row;
  };
  auto isRightFocus = [&](int row) {
    return settingsNav.column == SettingsColumn::Right && settingsNav.rightRow == row;
  };

  float y = contentTop;
  label({labelL, y, ctrlR, y + rPillH}, text("TUŞ ATAMALARI", "BUTTON BINDINGS"), Tone::Header);
  y += rPitch;

  const char *actionNames[] = {
      text("Onay:", "Confirm:"),
      text("Geri:", "Back:"),
      text("Sağ tıklama / sil:", "Right click / delete:"),
      text("Klavye / büyük harf:", "Keyboard / case:"),
      text("Önceki sekme:", "Previous tab:"),
      text("Sonraki sekme:", "Next tab:"),
      text("Menü / metni onayla:", "Menu / submit:"),
      text("İmleç modu:", "Cursor mode:"),
  };
  for (int i = 0; i < 8; ++i) {
    const int row = firstBindingSetting + i;
    const bool capturingRow = bindingCapture.active() && settingsNav.leftRow == i;
    label({labelL, y, labelR, y + pillH}, actionNames[i], Tone::Label);
    button({ctrlL, y, -0.220f, y + pillH}, "\xE2\x80\xB9", Decrease + row, Tone::FrostedDark);
    button({-0.217f, y, 0.015f, y + pillH},
           capturingRow ? "..." : buttonCaption(cfg.bindings[i]), Assign + row, Tone::FrostedDark);
    button({0.018f, y, 0.048f, y + pillH}, "\xE2\x80\xBA", Increase + row, Tone::FrostedDark);
    button({0.055f, y, ctrlR, y + pillH}, text("Ata", "Assign"), Assign + row,
           capturingRow ? Tone::FrostedLight : Tone::Dark);
    recordFocus(isLeftFocus(i), {ctrlL, y, ctrlR, y + pillH});
    y += rowPitch;
  }

  const char *captureStatus = text("X veya Ata ile tuş yakala.", "Press X or Assign to capture.");
  if (bindingCapture.active())
    captureStatus = bindingCapture.phase == BindingCapture::Phase::Release
        ? text("Basılı tuşları bırak.", "Release the buttons.")
        : text("Atamak istediğin tuşa bas.", "Press the button to assign.");

  const char *infoLines[] = {
      text("Tuş atamaları", "Button bindings"),
      captureStatus,
      text("Sol/sağ ile listeden seç.", "Use left/right to cycle."),
      text("Çakışan tuşlar yer değiştirir.", "Occupied buttons swap."),
  };
  float iy = contentTop;
  for (const char *line : infoLines) {
    label({rightL, iy, infoR, iy + 0.040f}, line, Tone::Info);
    iy += 0.044f;
  }

  float ry = contentTop + 0.30f;
  label({rightL, ry, rightR, ry + rPillH}, text("İŞLEMLER", "ACTIONS"), Tone::Header);
  ry += rPitch;

  const Rect resetRect{rightL, ry, rightR, ry + rPillH};
  button(resetRect, text("Varsayılanlara dön", "Reset defaults"), ResetBindings, Tone::FrostedLight);
  recordFocus(isRightFocus(0), resetRect);
  ry += rPitch;

  const Rect backRect{rightL, ry, rightR, ry + rPillH};
  button(backRect, text("Geri", "Back"), BackToMain, Tone::FrostedLight);
  recordFocus(isRightFocus(1), backRect);
}

static void paintDrivingShortcutsSettings(float contentTop) {
  using namespace nativeOptions;
  constexpr float labelL = -0.64f, labelR = -0.26f, ctrlL = -0.25f, ctrlR = 0.15f,
                  rightL = 0.20f, rightR = 0.52f, infoR = 0.92f, rowPitch = 0.052f,
                  pillH = 0.046f, rPitch = 0.049f, rPillH = 0.044f, sectionGap = 0.034f,
                  arrowW = 0.030f;
  auto recordFocus = [&](bool focused, Rect r) {
    if (focused) {
      settingsFocusRect = r;
      settingsFocusValid = true;
    }
  };
  auto isLeftFocus = [&](int row) {
    return settingsNav.column == SettingsColumn::Left && settingsNav.leftRow == row;
  };
  auto isRightFocus = [&](int row) {
    return settingsNav.column == SettingsColumn::Right && settingsNav.rightRow == row;
  };

  const bool directActive = cfg.drivingShortcutsMode == DrivingShortcutMode::DirectDpad;
  const bool chordActive =
      cfg.drivingShortcutsMode != DrivingShortcutMode::Off && cfg.quickButton != 0;

  float y = contentTop;
  auto drawSlotRow = [&](int slot, const char *slotLabel, bool enabledRow) {
    const int row = firstDrivingShortcutSetting + slot;
    const int scIndex = cfg.drivingShortcuts[slot];
    const char *caption = (scIndex >= 0 && scIndex < int(drivingShortcuts.size()))
        ? drivingShortcuts[scIndex].label.get(cfg.language)
        : text("Kapalı", "Off");
    const Tone btnTone = enabledRow ? Tone::FrostedDark : Tone::Dark;
    label({labelL, y, labelR, y + pillH}, slotLabel, enabledRow ? Tone::Label : Tone::Info);
    button({ctrlL, y, ctrlL + arrowW, y + pillH}, "\xE2\x80\xB9", Decrease + row, btnTone);
    button({ctrlL + arrowW + 0.003f, y, ctrlR - arrowW - 0.003f, y + pillH},
           caption, ToggleRow + row, btnTone);
    button({ctrlR - arrowW, y, ctrlR, y + pillH}, "\xE2\x80\xBA", Increase + row, btnTone);
    recordFocus(isLeftFocus(slot), {ctrlL, y, ctrlR, y + pillH});
    y += rowPitch;
  };

  label({labelL, y, ctrlR, y + rPillH},
        directActive ? text("DOĞRUDAN D-PAD", "DIRECT D-PAD")
                     : text("DOĞRUDAN D-PAD (MOD KAPALI)", "DIRECT D-PAD (INACTIVE)"),
        directActive ? Tone::Header : Tone::Info);
  y += rPitch;
  const char *directLabels[] = {
      text("D-pad Yukarı:", "D-pad Up:"),
      text("D-pad Aşağı:", "D-pad Down:"),
      text("D-pad Sol:", "D-pad Left:"),
      text("D-pad Sağ:", "D-pad Right:"),
  };
  for (int i = 0; i < 4; ++i)
    drawSlotRow(i, directLabels[i], directActive);

  y += sectionGap;
  label({labelL, y, ctrlR, y + rPillH},
        chordActive ? text("KISAYOL + D-PAD", "CHORD + D-PAD")
                    : text("KISAYOL + D-PAD (PASİF)", "CHORD + D-PAD (INACTIVE)"),
        chordActive ? Tone::Header : Tone::Info);
  y += rPitch;
  const char *dirs[] = {text("Yukarı", "Up"), text("Aşağı", "Down"),
                        text("Sol", "Left"), text("Sağ", "Right")};
  const char *modName = cfg.quickButton ? quickButtonCaption() : text("Kısayol", "Chord");
  for (int i = 0; i < 4; ++i) {
    char chordLabel[48];
    std::snprintf(chordLabel, sizeof(chordLabel), "%s + %s:", modName, dirs[i]);
    drawSlotRow(4 + i, chordLabel, chordActive);
  }

  char infoDetail[96], infoQuick[96];
  const int focusSc = settingsNav.column == SettingsColumn::Left
      ? cfg.drivingShortcuts[std::clamp(settingsNav.leftRow, 0, 7)]
      : drivingShortcutNone;
  if (focusSc >= 0 && focusSc < int(drivingShortcuts.size())) {
    const auto &sc = drivingShortcuts[focusSc];
    const auto &cat = drivingShortcutCategories[unsigned(sc.category)];
    std::snprintf(infoDetail, sizeof(infoDetail),
                  sc.guardConfirm ? text("%s · Tuş: %s (2x onay)", "%s · Key: %s (2x confirm)")
                                  : text("%s · Tuş: %s", "%s · Key: %s"),
                  cat.label.get(cfg.language), sc.keyHint);
  } else {
    std::snprintf(infoDetail, sizeof(infoDetail), "%s",
                  text("Sol/sağ ile seç, X ile kategori atla.",
                       "Left/right to cycle, X to jump category."));
  }
  if (cfg.quickButton == 0)
    std::snprintf(infoQuick, sizeof(infoQuick), "%s",
                  text("Hızlı işlem menüsü kapalı: kısayollar pasif.",
                       "Quick actions off: chord shortcuts disabled."));
  else if (cfg.secondaryModifier > 0 &&
           secondaryModMasks[cfg.secondaryModifier] == quickMasks[cfg.quickButton])
    std::snprintf(infoQuick, sizeof(infoQuick),
                  text("%s + D-pad aktif (Hızlı Menü için ayrı tuş seç).",
                       "%s + D-pad active (separate button opens Quick Hub)."),
                  quickButtonCaption());
  else
    std::snprintf(infoQuick, sizeof(infoQuick),
                  text("Pistte %s + LB/RB tüm 38 komutu açar.",
                       "On track, %s + LB/RB opens all 38 commands."),
                  quickButtonCaption());
  const char *infoLines[] = {
      text("Sürüş kısayolları (38 LFS komutu)", "Driving shortcuts (38 LFS commands)"),
      infoDetail,
      infoQuick,
      text("Yalnızca pistte aktifken gönderilir.", "Sent only while driving on track."),
  };
  float iy = contentTop;
  for (const char *line : infoLines) {
    label({rightL, iy, infoR, iy + 0.040f}, line, Tone::Info);
    iy += 0.044f;
  }

  float ry = contentTop + 0.30f;
  label({rightL, ry, rightR, ry + rPillH}, text("İŞLEMLER", "ACTIONS"), Tone::Header);
  ry += rPitch;

  const Rect resetRect{rightL, ry, rightR, ry + rPillH};
  button(resetRect, text("Varsayılanlara dön", "Reset defaults"), ResetDrivingShortcuts, Tone::FrostedLight);
  recordFocus(isRightFocus(0), resetRect);
  ry += rPitch;

  const Rect backRect{rightL, ry, rightR, ry + rPillH};
  button(backRect, text("Geri", "Back"), BackToMain, Tone::FrostedLight);
  recordFocus(isRightFocus(1), backRect);
}

static void paintDrivingFeelSettings(float contentTop) {
  using namespace nativeOptions;
  constexpr float labelL = -0.64f, labelR = -0.26f, ctrlL = -0.25f, ctrlR = 0.15f,
                  rightL = 0.20f, rightR = 0.52f, infoR = 0.92f, rowPitch = 0.052f,
                  pillH = 0.045f, rPitch = 0.047f, rPillH = 0.042f, sectionGap = 0.028f,
                  arrowW = 0.030f, sliderInset = 0.004f;
  auto recordFocus = [&](bool focused, Rect r) {
    if (focused) {
      settingsFocusRect = r;
      settingsFocusValid = true;
    }
  };
  auto isLeftFocus = [&](int row) {
    return settingsNav.column == SettingsColumn::Left && settingsNav.leftRow == row;
  };
  auto isRightFocus = [&](int row) {
    return settingsNav.column == SettingsColumn::Right && settingsNav.rightRow == row;
  };

  const char *pedalOptions[]{text("Doğrusal", "Linear"),
                             text("Yumuşak", "Soft"),
                             text("Kademeli", "Progressive")};
  const char *rumbleModeOptions[]{text("Dengeli", "Balanced"),
                                  text("Tutuş ve fren", "Grip & brake"),
                                  text("Tam", "Full")};
  const int steerDzPct = int(std::round(cfg.steeringDeadzone * 100.f));
  const int trigDzPct = int(std::round(cfg.triggerDeadzone * 100.f));
  char steerDzLbl[64], trigDzLbl[64];
  std::snprintf(steerDzLbl, sizeof(steerDzLbl),
                text("Direksiyon ölü bölgesi (%d%%):", "Steering deadzone (%d%%):"), steerDzPct);
  std::snprintf(trigDzLbl, sizeof(trigDzLbl),
                text("Tetik ölü bölgesi (%d%%):", "Trigger deadzone (%d%%):"), trigDzPct);

  float y = contentTop;
  auto pillRow = [&](int feelIdx, const char *name, const char *val) {
    const int row = firstDrivingFeelSetting + feelIdx;
    label({labelL, y, labelR, y + pillH}, name, Tone::Label);
    button({ctrlL, y, ctrlL + arrowW, y + pillH}, "\xE2\x80\xB9", Decrease + row, Tone::FrostedDark);
    button({ctrlL + arrowW + 0.003f, y, ctrlR - arrowW - 0.003f, y + pillH},
           val, ToggleRow + row, Tone::FrostedDark);
    button({ctrlR - arrowW, y, ctrlR, y + pillH}, "\xE2\x80\xBA", Increase + row, Tone::FrostedDark);
    recordFocus(isLeftFocus(feelIdx), {ctrlL, y, ctrlR, y + pillH});
    y += rowPitch;
  };
  auto sliderRow = [&](int feelIdx, const char *name, unsigned slot, float val, float minV, float maxV) {
    const int row = firstDrivingFeelSetting + feelIdx;
    label({labelL, y, labelR, y + pillH}, name, Tone::Label);
    const float sy0 = y + sliderInset, sy1 = y + pillH - sliderInset;
    button({ctrlL, sy0, ctrlL + arrowW, sy1}, "\xE2\x80\xB9", Decrease + row, Tone::FrostedDark);
    slider({ctrlL + arrowW, sy0, ctrlR - arrowW, sy1}, slot, val, minV, maxV);
    button({ctrlR - arrowW, sy0, ctrlR, sy1}, "\xE2\x80\xBA", Increase + row, Tone::FrostedDark);
    recordFocus(isLeftFocus(feelIdx), {ctrlL, sy0, ctrlR, sy1});
    y += rowPitch;
  };

  label({labelL, y, ctrlR, y + rPillH}, text("DİREKSİYON VE PEDALLAR", "STEERING & PEDALS"), Tone::Header);
  y += rPitch;
  sliderRow(0, steerDzLbl, 3, float(steerDzPct), 0.f, 25.f);
  pillRow(1, text("Gaz eğrisi:", "Throttle curve:"), pedalOptions[unsigned(cfg.throttleCurve)]);
  pillRow(2, text("Fren eğrisi:", "Brake curve:"), pedalOptions[unsigned(cfg.brakeCurve)]);
  sliderRow(3, trigDzLbl, 4, float(trigDzPct), 0.f, 15.f);
  pillRow(4, text("Fren kilidi desteği:", "Soft-ABS assist:"),
          cfg.brakeAssist ? text("Açık", "On") : text("Kapalı", "Off"));

  y += sectionGap;
  label({labelL, y, ctrlR, y + rPillH}, text("TİTREŞİM VE DONANIM", "HAPTICS & HARDWARE"), Tone::Header);
  y += rPitch;
  pillRow(5, text("Titreşim profili:", "Vibration preset:"),
          rumbleModeOptions[unsigned(cfg.rumbleMode)]);
  pillRow(6, text("Tetik titreşimi:", "Trigger haptics:"),
          cfg.triggerFeedback ? text("Açık", "On") : text("Kapalı", "Off"));
  pillRow(7, text("Kontrolcü LED:", "Controller LED:"),
          cfg.gamepadLed ? text("Açık", "On") : text("Kapalı", "Off"));

  const auto hw = settingsConnected ? controllerHardwareCaps(activeSlot) : ControllerHardwareCaps{};
  char hwLine[96]{};
  if (!hw.connected) {
    std::snprintf(hwLine, sizeof(hwLine), "%s",
                  text("Kontrolcü bağlı değil.", "No controller connected."));
  } else if (hw.bluetoothRestricted) {
    std::snprintf(hwLine, sizeof(hwLine), "%s",
                  text("PlayStation Bluetooth: tetik/LED için USB bağla.",
                       "PlayStation Bluetooth: use USB for triggers/LED."));
  } else if (hw.adaptiveTriggers) {
    std::snprintf(hwLine, sizeof(hwLine), "%s",
                  text("USB DualSense: adaptif tetik ve LED hazır.",
                       "USB DualSense: adaptive triggers & LED ready."));
  } else if (hw.native && (hw.rgbLed || hw.triggerRumble)) {
    std::snprintf(hwLine, sizeof(hwLine),
                  text("Yerel kol: %s%shazır.", "Native pad: %s%sready."),
                  hw.triggerRumble ? text("tetik ", "triggers ") : "",
                  hw.rgbLed ? "LED " : "");
  } else if (!hw.native && hw.triggerRumble) {
    std::snprintf(hwLine, sizeof(hwLine), "%s",
                  text("Xbox / WGI: tetik titreşimi destekleniyor.",
                       "Xbox / WGI: trigger rumble ready."));
  } else {
    std::snprintf(hwLine, sizeof(hwLine), "%s",
                  text("XInput: standart gövde titreşimi.",
                       "XInput: standard rumble only."));
  }
  static ULONGLONG lastSplitCheck = 0;
  static bool splitTriggersEnabled = true;
  const auto nowTick = GetTickCount64();
  if (lastSplitCheck == 0 || nowTick - lastSplitCheck >= 1000) {
    lastSplitCheck = nowTick;
    splitTriggersEnabled =
        GetPrivateProfileIntW(L"Input", L"SplitTriggers", 1, path(L"LfsPad.ini").c_str()) != 0;
  }
  const char *pedalNote = !splitTriggersEnabled
      ? text("Uyarı: Pedal eğrileri ve Soft-ABS için Ayrılmış pedallar açık olmalı.",
             "Note: Enable Split pedals for pedal curves & Soft-ABS.")
      : text("Yumuşak/Kademeli viraj ve fren hassasiyeti sağlar.",
             "Soft/Progressive improves throttle & brake control.");
  const char *infoLines[] = {
      text("Sürüş hissi ve donanım", "Driving feel & haptics"),
      pedalNote,
      hwLine,
      text("Hazır şablonları sağdan tek tıkla uygulayabilirsin.",
           "Apply one-click driving presets on the right."),
  };
  float iy = contentTop;
  for (const char *line : infoLines) {
    label({rightL, iy, infoR, iy + 0.040f}, line, Tone::Info);
    iy += 0.044f;
  }

  float ry = contentTop + 0.30f;
  label({rightL, ry, rightR, ry + rPillH}, text("HAZIR ŞABLONLAR", "PRESETS"), Tone::Header);
  ry += rPitch;

  const struct {
    const char *caption;
    unsigned act;
  } presets[] = {
      {text("Şablon: Yol / GT", "Preset: Road / GT"), ApplyPresetRoad},
      {text("Şablon: Formula", "Preset: Formula"), ApplyPresetFormula},
      {text("Şablon: Drift", "Preset: Drift"), ApplyPresetDrift},
      {text("Şablon: Ham (Saf)", "Preset: Raw (Off)"), ApplyPresetRaw},
  };
  for (int i = 0; i < 4; ++i) {
    const Rect r{rightL, ry, rightR, ry + rPillH};
    button(r, presets[i].caption, presets[i].act, Tone::FrostedLight);
    recordFocus(isRightFocus(i), r);
    ry += rPitch;
  }
  const Rect backRect{rightL, ry, rightR, ry + rPillH};
  button(backRect, text("Geri", "Back"), BackToMain, Tone::FrostedLight);
  recordFocus(isRightFocus(4), backRect);
}

void paintNativeSettings(float contentTop) {
  settingsFocusValid = false;
  if (settingsNav.view == SettingsView::Main)
    paintMainSettings(contentTop);
  else if (settingsNav.view == SettingsView::Bindings)
    paintBindingsSettings(contentTop);
  else if (settingsNav.view == SettingsView::DrivingShortcuts)
    paintDrivingShortcutsSettings(contentTop);
  else
    paintDrivingFeelSettings(contentTop);
}

void paintNativeDisplayExtras(Rect area) {
  using namespace nativeOptions;
  const float w = area.r - area.l;
  const float labelR = area.l + w * 0.56f;
  const float ctrlL = area.l + w * 0.58f;
  const float hdrH = 0.040f, pillH = 0.048f, pitch = 0.056f;
  float y = area.t;
  label({area.l, y, area.r, y + hdrH}, "LfsPad", Tone::Header);
  y += hdrH + 0.008f;

  label({area.l, y, labelR, y + pillH},
        text("Telemetri göstergesi:", "Telemetry HUD:"), Tone::Label);
  inlineButton({ctrlL, y, area.r, y + pillH},
               cfg.telemetryHud ? text("Açık", "On") : text("Kapalı", "Off"),
               InlineToggleTelemetry,
               cfg.telemetryHud ? Tone::FrostedLight : Tone::Dark);
  y += pitch;

  label({area.l, y, labelR, y + pillH},
        text("Kontrolcü simgeleri:", "Controller icons:"), Tone::Label);
  inlineButton({ctrlL, y, area.r, y + pillH},
               cfg.controllerIcons ? text("Açık", "On") : text("Kapalı", "Off"),
               InlineToggleControllerIcons,
               cfg.controllerIcons ? Tone::FrostedLight : Tone::Dark);
}

void paintNativeMiscExtras(Rect area) {
  using namespace nativeOptions;
  const float w = area.r - area.l;
  const float labelR = area.l + w * 0.56f;
  const float ctrlL = area.l + w * 0.58f;
  const float hdrH = 0.040f, pillH = 0.048f, pitch = 0.056f;
  float y = area.t;
  label({area.l, y, area.r, y + hdrH}, "LfsPad", Tone::Header);
  y += hdrH + 0.008f;

  label({area.l, y, labelR, y + pillH},
        text("Açılışta güncelleme:", "Check on launch:"), Tone::Label);
  inlineButton({ctrlL, y, area.r, y + pillH},
               cfg.autoUpdate ? text("Açık", "On") : text("Kapalı", "Off"),
               InlineToggleAutoUpdate,
               cfg.autoUpdate ? Tone::FrostedLight : Tone::Dark);
  y += pitch;

  char verVal[80]{};
  formatVersionLabel(verVal, sizeof(verVal));
  label({area.l, y, labelR, y + pillH}, text("Sürüm:", "Version:"), Tone::Label);
  inlineButton({ctrlL, y, area.r, y + pillH}, verVal, InlineCheckUpdates,
               Tone::FrostedLight);
}
} // namespace pad
