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
  // Tab 0: General & Vibration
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
  case rumbleSetting:
    cfg.rumbleStrength = std::clamp(cfg.rumbleStrength + direction * 10, 0, 100);
    if (cfg.rumbleStrength > 0)
      rumbleZeroNotice = false;
    nativeOptions::syncSlider(2, float(cfg.rumbleStrength));
    break;
  case rumbleModeSetting:
    cfg.rumbleMode = RumbleMode((int(cfg.rumbleMode) + 3 + direction) % 3);
    break;
  case triggerFeedbackSetting:
    cfg.triggerFeedback = !cfg.triggerFeedback;
    break;
  case gamepadLedSetting:
    cfg.gamepadLed = !cfg.gamepadLed;
    break;
  // Tab 1: Driving & Pedals
  case drivingPresetSetting: {
    const int cur = detectDrivingPreset(cfg);
    const int next = cur < 0 ? (direction > 0 ? 0 : 3) : ((cur + direction + 4) % 4);
    applyDrivingPreset(DrivingPreset(next), cfg);
    syncAllSliders();
    break;
  }
  case steeringHelpSetting:
    cfg.steeringHelp = SteeringHelp((int(cfg.steeringHelp) + 4 + direction) % 4);
    break;
  case steeringSetting:
    cfg.steeringCurve = SteeringCurve((int(cfg.steeringCurve) + 3 + direction) % 3);
    break;
  case steeringDeadzoneSetting:
    cfg.steeringDeadzone = std::clamp(cfg.steeringDeadzone + direction * .01f, 0.f, .25f);
    nativeOptions::syncSlider(3, std::round(cfg.steeringDeadzone * 100.f));
    break;
  case throttleCurveSetting:
    cfg.throttleCurve = PedalCurve((int(cfg.throttleCurve) + 3 + direction) % 3);
    break;
  case brakeCurveSetting:
    cfg.brakeCurve = PedalCurve((int(cfg.brakeCurve) + 3 + direction) % 3);
    break;
  case triggerDeadzoneSetting:
    cfg.triggerDeadzone = std::clamp(cfg.triggerDeadzone + direction * .01f, 0.f, .15f);
    nativeOptions::syncSlider(4, std::round(cfg.triggerDeadzone * 100.f));
    break;
  case brakeAssistSetting:
    cfg.brakeAssist = !cfg.brakeAssist;
    break;
  // Tab 2: Shortcuts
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
  default:
    if (row >= firstDrivingShortcutSetting && row < firstBindingSetting) {
      const int slot = row - firstDrivingShortcutSetting;
      cfg.drivingShortcuts[slot] = cycleDrivingShortcut(cfg.drivingShortcuts[slot], direction);
    } else if (row >= firstBindingSetting && row < settingCount) {
      const int action = row - firstBindingSetting;
      const int count = int(physical.size());
      rebind(cfg.bindings, action, (cfg.bindings[action] + direction + count) % count);
    }
    break;
  }
}

static void focusedSettingHelp(SettingsView view, int row, const char *&titleOut,
                               const char *&line1Out, const char *&line2Out) {
  if (view == SettingsView::General) {
    switch (row) {
    case 0:
      titleOut = text("Kontrolcü seçimi", "Controller selection");
      line1Out = text("Otomatik mod bağlı XInput kolunu önce seçer.",
                      "Auto picks a connected XInput pad first.");
      line2Out = text("Birden fazla kolda sabit yuva seçin.",
                      "Pick a fixed slot if you have multiple pads.");
      return;
    case 1:
      titleOut = text("Menü ölü bölgesi", "Menu deadzone");
      line1Out = text("Menülerde küçük analog sapmasını yok sayar.",
                      "Ignores small stick drift in menus.");
      line2Out = text("Sürüşü etkilemez. LT/RT: hızlı adım.",
                      "Does not affect driving. LT/RT: fast step.");
      return;
    case 2:
      titleOut = text("İmleç hızı", "Cursor speed");
      line1Out = text("Sağ analog imlecinin hızını ayarlar.",
                      "Sets the right-stick pointer speed.");
      line2Out = text("Düğme üzerinde yavaşlar.",
                      "Slows down when hovering a button.");
      return;
    case 3:
      titleOut = text("Sürüş titreşimi", "Driving vibration");
      line1Out = text("Titreşim şiddetini ayarlar (0 = kapalı).",
                      "Sets rumble strength (0 = off).");
      line2Out = text("X ile deneyin. LT/RT: 5x hızlı adım.",
                      "Press X to test. LT/RT: 5x fast step.");
      return;
    case 4:
      titleOut = text("Titreşim profili", "Vibration preset");
      line1Out = text("Dengeli: hafif efekt | Tam: güçlü efekt.",
                      "Balanced: mild | Full: strong effects.");
      line2Out = text("Tutuş ve fren: sadece yol ve lastik.",
                      "Grip & brake: road and tyre feedback only.");
      return;
    case 5:
      titleOut = text("Tetik titreşimi", "Trigger haptics");
      line1Out = text("Fren kilidi ve kaymada tetik titrer.",
                      "Feedback on brake lockup and rear slip.");
      line2Out = text("Xbox Impulse (WGI) ve USB DualSense.",
                      "Xbox Impulse (WGI) and USB DualSense.");
      return;
    default:
      titleOut = text("Kontrolcü LED", "Controller LED");
      line1Out = text("Devir, pit ve ABS durumunu gösterir.",
                      "Shows RPM, pit limiter, and ABS state.");
      line2Out = text("DualSense / DS4 için USB kablosu gerekir.",
                      "Needs USB on DualSense / DS4.");
      return;
    }
  }
  if (view == SettingsView::Driving) {
    switch (row) {
    case 0:
      titleOut = text("Hazır şablon", "Driving preset");
      line1Out = text("Direksiyon, pedal, Soft-ABS ve titreşim",
                      "Sets steering, pedals, Soft-ABS, and rumble");
      line2Out = text("ayarlarını tek seferde değiştirir.",
                      "to a preset together.");
      return;
    case 1:
      titleOut = text("Direksiyon yardımı", "Steering assist");
      line1Out = text("Hıza ve kaymaya göre dönüşü dengeler.",
                      "Adjusts steering for speed and slip.");
      line2Out = text("Park hızında tam dönüşü korur.",
                      "Keeps full lock at parking speed.");
      return;
    case 2:
      titleOut = text("Direksiyon eğrisi", "Steering curve");
      line1Out = text("Yumuşak modlar merkezde daha hassastır.",
                      "Soft modes slow movement near center.");
      line2Out = text("Düzlükte küçük düzeltmeleri kolaylaştırır.",
                      "Helps with small corrections on straights.");
      return;
    case 3:
      titleOut = text("Direksiyon ölü bölgesi", "Steering deadzone");
      line1Out = text("Sürüşte sol analog merkez boşluğu.",
                      "Filters left-stick drift while driving.");
      line2Out = text("LT/RT ile 5% adımlarla değişir.",
                      "Use LT/RT for 5% steps.");
      return;
    case 4:
      titleOut = text("Gaz eğrisi", "Throttle curve");
      line1Out = text("Düşük gazı daha yumuşak açar.",
                      "Smooths power at low throttle.");
      line2Out = text("Ayrı pedallar (SplitTriggers=1) gerekir.",
                      "Needs SplitTriggers=1 (separate pedals).");
      return;
    case 5:
      titleOut = text("Fren eğrisi", "Brake curve");
      line1Out = text("Frenin başta kilitlenmesini zorlaştırır.",
                      "Helps avoid early lockup on braking.");
      line2Out = text("Ayrı pedallar (SplitTriggers=1) gerekir.",
                      "Needs SplitTriggers=1 (separate pedals).");
      return;
    case 6:
      titleOut = text("Tetik ölü bölgesi", "Trigger deadzone");
      line1Out = text("Tetiklerin başındaki boşluğu yok sayar.",
                      "Ignores small resting noise on triggers.");
      line2Out = text("Gevşek yaylarda kendiliğinden freni önler.",
                      "Stops accidental drag on worn triggers.");
      return;
    default:
      titleOut = text("Fren kilidi desteği (Soft-ABS)", "Soft-ABS assist");
      line1Out = text("Ön lastik kilitlenirken freni yumuşatır.",
                      "Eases brake pressure on front lockup.");
      line2Out = text("OutSim ve ayrı pedallar gerekir.",
                      "Needs OutSim and separate pedals.");
      return;
    }
  }
  if (view == SettingsView::Shortcuts) {
    if (row == 0) {
      titleOut = text("Hızlı işlem menüsü", "Quick actions button");
      line1Out = text("Kısa basış Hızlı Menüyü açar / kapatır.",
                      "Short tap toggles the Quick Hub.");
      line2Out = text("Basılı tutup D-pad ile kısayol çalıştırın.",
                      "Hold + D-pad runs chord shortcuts.");
    } else if (row == 1) {
      titleOut = text("İkincil tuş katmanı", "Secondary button layer");
      line1Out = text("LFS Kontroller'de Tuş + D-pad/Sağ analog",
                      "Bind Mod+button/D-pad/R-stick in LFS");
      line2Out = text("atayabilirsiniz (ör. ETS2 tarzı vites).",
                      "Controls (e.g. ETS2-style shifting).");
    } else if (row == 2) {
      titleOut = text("Uzun basış katmanı", "Long-press layer");
      line1Out = text("0.3 sn basılı tutunca ikinci bir sanal tuş",
                      "Holding 0.3s sends a separate virtual");
      line2Out = text("çalışır; kısa basış değişmez.",
                      "button; short taps stay normal.");
    } else if (row == 3) {
      titleOut = text("Sürüş kısayolları modu", "Driving shortcuts mode");
      line1Out = text("D-pad + kısayol: sinyal/far ve kombinasyon.",
                      "D-pad + chord: direct lights and combos.");
      line2Out = text("Yalnızca kısayol: D-pad LFS'ye kalır.",
                      "Chord only: keeps D-pad free for LFS.");
    } else {
      titleOut = text("Sürüş kısayol yuvası", "Driving shortcut slot");
      line1Out = text("Sol/Sağ ile seçin, X ile kategori atlayın.",
                      "Left/Right to pick, X jumps category.");
      line2Out = text("Y tüm yuvaları varsayılana döndürür.",
                      "Press Y to reset all slots.");
    }
    return;
  }
  titleOut = text("Menü tuş ataması", "Menu button binding");
  line1Out = text("A veya X ile tuş yakalayın; çakışan tuşlar",
                  "Press A or X to bind; duplicates swap");
  line2Out = text("yer değiştirir. Y: varsayılana dön.",
                  "automatically. Y resets defaults.");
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

void paintNativeSettings(float contentTop) {
  using namespace nativeOptions;
  settingsFocusValid = false;

  constexpr float labelL = -0.64f, labelR = -0.26f, ctrlL = -0.25f, ctrlR = 0.13f,
                  rightL = 0.17f, rightR = 0.48f, infoR = 0.62f,
                  arrowW = 0.030f, sliderInset = 0.004f;

  // Top 4-tab bar (LB / RB)
  constexpr float tabH = 0.044f, tabGap = 0.008f;
  const float tabTotalW = infoR - labelL;
  const float tabW = (tabTotalW - tabGap * 3.f) * 0.25f;
  const struct {
    const char *caption;
    unsigned action;
    SettingsView view;
  } tabs[] = {
      {text("Genel & Titreşim", "General & Haptics"), SelectTabGeneral, SettingsView::General},
      {text("Sürüş & Pedallar", "Driving & Pedals"), SelectTabDriving, SettingsView::Driving},
      {text("Kısayollar", "Shortcuts"), SelectTabShortcuts, SettingsView::Shortcuts},
      {text("Menü Tuşları", "Menu Buttons"), SelectTabBindings, SettingsView::Bindings},
  };
  for (int i = 0; i < 4; ++i) {
    const float tx0 = labelL + float(i) * (tabW + tabGap);
    const bool active = settingsNav.view == tabs[i].view;
    button({tx0, contentTop, tx0 + tabW, contentTop + tabH}, tabs[i].caption,
           tabs[i].action, active ? Tone::FrostedLight : Tone::FrostedDark, false);
  }

  const float bodyTop = contentTop + 0.058f;
  const int focusRow = settingsNav.currentRow();
  auto recordFocus = [&](bool focused, Rect r) {
    if (focused) {
      settingsFocusRect = r;
      settingsFocusValid = true;
    }
  };

  float y = bodyTop;
  float rowPitch = 0.050f, pillH = 0.043f, hdrPitch = 0.042f, sectionGap = 0.018f;
  auto sectionHeader = [&](const char *title) {
    label({labelL, y, ctrlR, y + hdrPitch - 0.004f}, title, Tone::Header);
    y += hdrPitch;
  };
  auto pillRow = [&](int localRow, int settingRow, const char *name, const char *val,
                     bool enabled = true) {
    const Tone tone = enabled ? Tone::FrostedDark : Tone::Dark;
    label({labelL, y, labelR, y + pillH}, name, enabled ? Tone::Label : Tone::Info);
    const Rect r{ctrlL, y, ctrlR, y + pillH};
    button({ctrlL, y, ctrlL + arrowW, y + pillH}, "\xE2\x80\xB9", Decrease + settingRow, tone);
    button({ctrlL + arrowW + 0.003f, y, ctrlR - arrowW - 0.003f, y + pillH},
           val, ToggleRow + settingRow, tone);
    button({ctrlR - arrowW, y, ctrlR, y + pillH}, "\xE2\x80\xBA", Increase + settingRow, tone);
    recordFocus(focusRow == localRow, r);
    y += rowPitch;
  };
  auto sliderRow = [&](int localRow, int settingRow, const char *name, unsigned slot,
                       float val, float minV, float maxV) {
    label({labelL, y, labelR, y + pillH}, name, Tone::Label);
    const float sy0 = y + sliderInset, sy1 = y + pillH - sliderInset;
    button({ctrlL, sy0, ctrlL + arrowW, sy1}, "\xE2\x80\xB9", Decrease + settingRow, Tone::FrostedDark);
    slider({ctrlL + arrowW, sy0, ctrlR - arrowW, sy1}, slot, val, minV, maxV);
    button({ctrlR - arrowW, sy0, ctrlR, sy1}, "\xE2\x80\xBA", Increase + settingRow, Tone::FrostedDark);
    recordFocus(focusRow == localRow, {ctrlL, sy0, ctrlR, sy1});
    y += rowPitch;
  };

  if (settingsNav.view == SettingsView::General) {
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
    const char *rumbleModeOptions[]{text("Dengeli", "Balanced"),
                                    text("Tutuş ve fren", "Grip & brake"),
                                    text("Tam", "Full")};
    sectionHeader(text("GENEL", "GENERAL"));
    pillRow(0, controllerSetting, text("Kontrolcü:", "Controller:"), ctrlVal);
    sliderRow(1, deadzoneSetting, deadzoneLbl, 0, float(deadzonePct), 10.f, 45.f);
    sliderRow(2, cursorSpeedSetting, speedLbl, 1, cfg.cursorSpeed, 200.f, 2400.f);
    y += sectionGap;
    sectionHeader(text("TİTREŞİM VE DONANIM", "HAPTICS & HARDWARE"));
    sliderRow(3, rumbleSetting, rumbleLbl, 2, float(cfg.rumbleStrength), 0.f, 100.f);
    pillRow(4, rumbleModeSetting, text("Titreşim profili:", "Vibration preset:"),
            rumbleModeOptions[unsigned(cfg.rumbleMode)]);
    pillRow(5, triggerFeedbackSetting, text("Tetik titreşimi:", "Trigger haptics:"),
            cfg.triggerFeedback ? text("Açık", "On") : text("Kapalı", "Off"));
    pillRow(6, gamepadLedSetting, text("Kontrolcü LED:", "Controller LED:"),
            cfg.gamepadLed ? text("Açık", "On") : text("Kapalı", "Off"));
  } else if (settingsNav.view == SettingsView::Driving) {
    const int curPreset = detectDrivingPreset(cfg);
    const char *presetNames[]{text("Yol / GT", "Road / GT"), "Formula", "Drift",
                              text("Ham (Saf)", "Raw (Off)")};
    const char *presetVal = curPreset >= 0 ? presetNames[curPreset] : text("Özel", "Custom");
    const char *steeringHelpOptions[]{text("Kapalı", "Off"), text("Dengeli", "Balanced"),
                                      text("Güçlü", "Strong"), "Drift"};
    const char *steeringOptions[]{text("Doğrusal", "Linear"), text("Yumuşak", "Soft"),
                                  text("Çok yumuşak", "Extra soft")};
    const char *pedalOptions[]{text("Doğrusal", "Linear"), text("Yumuşak", "Soft"),
                               text("Kademeli", "Progressive")};
    const int steerDzPct = int(std::round(cfg.steeringDeadzone * 100.f));
    const int trigDzPct = int(std::round(cfg.triggerDeadzone * 100.f));
    char steerDzLbl[64], trigDzLbl[64];
    std::snprintf(steerDzLbl, sizeof(steerDzLbl),
                  text("Direksiyon ölü bölgesi (%d%%):", "Steering deadzone (%d%%):"), steerDzPct);
    std::snprintf(trigDzLbl, sizeof(trigDzLbl),
                  text("Tetik ölü bölgesi (%d%%):", "Trigger deadzone (%d%%):"), trigDzPct);
    sectionHeader(text("SÜRÜŞ VE DİREKSİYON", "STEERING & ASSIST"));
    pillRow(0, drivingPresetSetting, text("Hazır şablon:", "Driving preset:"), presetVal);
    pillRow(1, steeringHelpSetting, text("Direksiyon yardımı:", "Steering assist:"),
            steeringHelpOptions[unsigned(cfg.steeringHelp)]);
    pillRow(2, steeringSetting, text("Direksiyon eğrisi:", "Steering curve:"),
            steeringOptions[unsigned(cfg.steeringCurve)]);
    sliderRow(3, steeringDeadzoneSetting, steerDzLbl, 3, float(steerDzPct), 0.f, 25.f);
    y += sectionGap;
    sectionHeader(text("PEDALLAR", "PEDALS"));
    pillRow(4, throttleCurveSetting, text("Gaz eğrisi:", "Throttle curve:"),
            pedalOptions[unsigned(cfg.throttleCurve)]);
    pillRow(5, brakeCurveSetting, text("Fren eğrisi:", "Brake curve:"),
            pedalOptions[unsigned(cfg.brakeCurve)]);
    sliderRow(6, triggerDeadzoneSetting, trigDzLbl, 4, float(trigDzPct), 0.f, 15.f);
    pillRow(7, brakeAssistSetting, text("Fren kilidi desteği:", "Soft-ABS assist:"),
            cfg.brakeAssist ? text("Açık", "On") : text("Kapalı", "Off"));
  } else if (settingsNav.view == SettingsView::Shortcuts) {
    rowPitch = 0.044f;
    pillH = 0.039f;
    hdrPitch = 0.034f;
    sectionGap = 0.012f;
    const char *longPressOptions[]{text("Kapalı", "Off"), "A / B / X / Y",
                                   text("Tüm tuşlar", "All buttons")};
    const char *drivingShortcutModeOptions[]{text("D-pad + kısayol", "D-pad + chord"),
                                             text("Yalnızca kısayol", "Chord only"),
                                             text("Kapalı", "Off")};
    sectionHeader(text("KATMANLAR", "LAYERS"));
    pillRow(0, quickMenuSetting, text("Hızlı işlem menüsü:", "Quick actions:"), quickButtonCaption());
    pillRow(1, secondaryModifierSetting, text("İkincil tuş katmanı:", "Secondary layer:"),
            secondaryModifierCaption());
    pillRow(2, longPressModeSetting, text("Uzun basış katmanı:", "Long-press layer:"),
            longPressOptions[cfg.longPressMode]);
    pillRow(3, drivingShortcutsModeSetting, text("Sürüş kısayolları:", "Driving shortcuts:"),
            drivingShortcutModeOptions[unsigned(cfg.drivingShortcutsMode)]);

    const bool directActive = cfg.drivingShortcutsMode == DrivingShortcutMode::DirectDpad;
    const bool chordActive =
        cfg.drivingShortcutsMode != DrivingShortcutMode::Off && cfg.quickButton != 0;
    auto drawSlot = [&](int localRow, int slot, const char *slotLabel, bool enabledRow) {
      const int scIndex = cfg.drivingShortcuts[slot];
      const char *caption = (scIndex >= 0 && scIndex < int(drivingShortcuts.size()))
          ? drivingShortcuts[scIndex].label.get(cfg.language)
          : text("Kapalı", "Off");
      pillRow(localRow, firstDrivingShortcutSetting + slot, slotLabel, caption, enabledRow);
    };

    y += sectionGap;
    sectionHeader(directActive ? text("DOĞRUDAN D-PAD", "DIRECT D-PAD")
                               : text("DOĞRUDAN D-PAD (MOD KAPALI)", "DIRECT D-PAD (INACTIVE)"));
    const char *directLabels[] = {
        text("D-pad Yukarı:", "D-pad Up:"), text("D-pad Aşağı:", "D-pad Down:"),
        text("D-pad Sol:", "D-pad Left:"), text("D-pad Sağ:", "D-pad Right:")};
    for (int i = 0; i < 4; ++i)
      drawSlot(4 + i, i, directLabels[i], directActive);

    y += sectionGap;
    sectionHeader(chordActive ? text("KISAYOL + D-PAD", "CHORD + D-PAD")
                              : text("KISAYOL + D-PAD (PASİF)", "CHORD + D-PAD (INACTIVE)"));
    const char *dirs[] = {text("Yukarı", "Up"), text("Aşağı", "Down"),
                          text("Sol", "Left"), text("Sağ", "Right")};
    const char *modName = cfg.quickButton ? quickButtonCaption() : text("Kısayol", "Chord");
    for (int i = 0; i < 4; ++i) {
      char chordLabel[48];
      std::snprintf(chordLabel, sizeof(chordLabel), "%s + %s:", modName, dirs[i]);
      drawSlot(8 + i, 4 + i, chordLabel, chordActive);
    }
  } else {
    rowPitch = 0.050f;
    pillH = 0.043f;
    hdrPitch = 0.042f;
    sectionHeader(text("MENÜ TUŞ ATAMALARI", "MENU BUTTON BINDINGS"));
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
      const bool capturingRow = bindingCapture.active() && focusRow == i;
      label({labelL, y, labelR, y + pillH}, actionNames[i], Tone::Label);
      button({ctrlL, y, -0.220f, y + pillH}, "\xE2\x80\xB9", Decrease + row, Tone::FrostedDark);
      button({-0.217f, y, 0.015f, y + pillH},
             capturingRow ? "..." : buttonCaption(cfg.bindings[i]), Assign + row, Tone::FrostedDark);
      button({0.018f, y, 0.048f, y + pillH}, "\xE2\x80\xBA", Increase + row, Tone::FrostedDark);
      button({0.055f, y, ctrlR, y + pillH}, text("Ata", "Assign"), Assign + row,
             capturingRow ? Tone::FrostedLight : Tone::Dark);
      recordFocus(focusRow == i, {ctrlL, y, ctrlR, y + pillH});
      y += rowPitch;
    }
  }

  // Right Live Help & Actions Card (no gamepad column switching required)
  const char *helpTitle = "", *helpLine1 = "", *helpLine2 = "";
  focusedSettingHelp(settingsNav.view, focusRow, helpTitle, helpLine1, helpLine2);

  char padLine[64], buildLine[80], statusLine[112];
  if (!settingsConnected)
    std::snprintf(padLine, sizeof(padLine), "%s", text("Kontrolcü bağlı değil", "No controller connected"));
  else if (isNativeController(activeSlot))
    std::snprintf(padLine, sizeof(padLine), "%s",
                  playStationCaptions ? "PlayStation" : text("Yerel gamepad", "Native gamepad"));
  else
    std::snprintf(padLine, sizeof(padLine), text("XInput %d", "XInput %d"), int(activeSlot) + 1);

  if (settingsProfileVersion) {
    if (!settingsCarCode.empty())
      std::snprintf(buildLine, sizeof(buildLine), "LfsPad v" LFSPAD_VERSION " · %s · LFS %s · %s",
                    padLine, settingsProfileVersion, settingsCarCode.c_str());
    else
      std::snprintf(buildLine, sizeof(buildLine), "LfsPad v" LFSPAD_VERSION " · %s · LFS %s",
                    padLine, settingsProfileVersion);
  } else {
    std::snprintf(buildLine, sizeof(buildLine), "LfsPad v" LFSPAD_VERSION " · %s", padLine);
  }

  static ULONGLONG lastSplitCheck = 0;
  static bool splitTriggersEnabled = true;
  const auto nowTick = GetTickCount64();
  if (lastSplitCheck == 0 || nowTick - lastSplitCheck >= 1000) {
    lastSplitCheck = nowTick;
    splitTriggersEnabled =
        GetPrivateProfileIntW(L"Input", L"SplitTriggers", 1, path(L"LfsPad.ini").c_str()) != 0;
  }

  if (missingSlot)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Seçtiğiniz kontrolcüyü bağlayın.", "Connect the selected controller."));
  else if (settingsSaveFailed)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Ayarlar kaydedilemedi.", "Could not save settings."));
  else if (bindingCapture.active())
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  bindingCapture.phase == BindingCapture::Phase::Release
                      ? text("Basılı tuşları bırakın.", "Release all buttons.")
                      : text("Atamak istediğiniz tuşa basın.", "Press the button to assign."));
  else if (settingsNav.view == SettingsView::General && rumbleZeroNotice)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Önce sürüş titreşimini artırın.", "Increase driving vibration first."));
  else if (settingsNav.view == SettingsView::General && vibrationPreviewResult == ERROR_SUCCESS)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Titreşim testi gönderildi.", "Vibration test sent."));
  else if (settingsNav.view == SettingsView::General && vibrationPreviewResult != ERROR_CANCELLED)
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Sürücü titreşim komutunu reddetti.", "Driver rejected vibration command."));
  else if (settingsNav.view == SettingsView::General && settingsConnected) {
    const auto hw = controllerHardwareCaps(activeSlot);
    if (hw.bluetoothRestricted)
      std::snprintf(statusLine, sizeof(statusLine), "%s",
                    text("PlayStation Bluetooth: tetik ve LED için USB.",
                         "PlayStation Bluetooth: use USB for triggers/LED."));
    else if (hw.adaptiveTriggers)
      std::snprintf(statusLine, sizeof(statusLine), "%s",
                    text("USB DualSense: adaptif tetik ve LED hazır.",
                         "USB DualSense: adaptive triggers and LED ready."));
    else if (!hw.native && hw.triggerRumble)
      std::snprintf(statusLine, sizeof(statusLine), "%s",
                    text("Xbox / WGI: tetik titreşimi hazır.",
                         "Xbox / WGI: trigger rumble ready."));
    else
      std::snprintf(statusLine, sizeof(statusLine), "%s",
                    text("Değişiklikler otomatik kaydedilir.", "Changes save automatically."));
  } else if (settingsNav.view == SettingsView::Driving && !splitTriggersEnabled) {
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Pedal eğrileri için SplitTriggers=1 olmalı.",
                       "Set SplitTriggers=1 for pedal curves."));
  } else if (settingsNav.view == SettingsView::Shortcuts && focusRow >= 4) {
    const int scIdx = cfg.drivingShortcuts[focusRow - 4];
    if (scIdx >= 0 && scIdx < int(drivingShortcuts.size())) {
      const auto &sc = drivingShortcuts[scIdx];
      const auto &cat = drivingShortcutCategories[unsigned(sc.category)];
      std::snprintf(statusLine, sizeof(statusLine),
                    sc.guardConfirm ? text("%s | Tuş: %s (2x onay)", "%s | Key: %s (2x confirm)")
                                    : text("%s | Tuş: %s", "%s | Key: %s"),
                    cat.label.get(cfg.language), sc.keyHint);
    } else {
      std::snprintf(statusLine, sizeof(statusLine), "%s",
                    text("Boş yuva. Sol/Sağ veya X ile seçin.", "Empty slot. Use Left/Right or X."));
    }
  } else if (settingsNav.view == SettingsView::Shortcuts &&
             cfg.quickButton == 0 && cfg.drivingShortcutsMode == DrivingShortcutMode::ChordOnly) {
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Kısayol modu için Hızlı menü tuşunu açın.",
                       "Set a Quick actions button for chord mode."));
  } else if (settingsNav.view == SettingsView::Shortcuts &&
             cfg.secondaryModifier > 0 && cfg.quickButton > 0 &&
             secondaryModMasks[cfg.secondaryModifier] == quickMasks[cfg.quickButton]) {
    std::snprintf(statusLine, sizeof(statusLine),
                  text("%s ortak: Kısayol ve İkincil katman açık.",
                       "%s shared: Chord and Secondary layer active."),
                  secondaryModifierCaption());
  } else {
    std::snprintf(statusLine, sizeof(statusLine), "%s",
                  text("Değişiklikler otomatik kaydedilir.", "Changes save automatically."));
  }

  float iy = bodyTop;
  label({rightL, iy, infoR, iy + 0.044f}, helpTitle, Tone::Header);
  iy += 0.050f;
  label({rightL, iy, infoR, iy + 0.040f}, helpLine1, Tone::Info);
  iy += 0.042f;
  label({rightL, iy, infoR, iy + 0.040f}, helpLine2, Tone::Info);
  iy += 0.064f;
  label({rightL, iy, infoR, iy + 0.040f}, buildLine, Tone::Info);
  iy += 0.042f;
  label({rightL, iy, infoR, iy + 0.040f}, statusLine, Tone::Info);

  const float actY = bodyTop + 0.27f;
  if (settingsNav.view == SettingsView::General) {
    button({rightL, actY, rightR, actY + 0.048f},
           text("Titreşimi dene (X)", "Test vibration (X)"), TestVibration, Tone::FrostedLight);
  } else if (settingsNav.view == SettingsView::Shortcuts) {
    button({rightL, actY, rightR, actY + 0.048f},
           text("Varsayılanlara dön (Y)", "Reset defaults (Y)"),
           ResetDrivingShortcuts, Tone::FrostedLight);
  } else if (settingsNav.view == SettingsView::Bindings) {
    button({rightL, actY, rightR, actY + 0.048f},
           text("Varsayılanlara dön (Y)", "Reset defaults (Y)"),
           ResetBindings, Tone::FrostedLight);
  }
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
  setActiveLanguage(cfg.language);
  const float w = area.r - area.l;
  const float availH = area.b - area.t;
  const float labelR = area.l + w * 0.56f;
  const float ctrlL = area.l + w * 0.58f;
  const bool compact = availH < 0.215f;
  const float hdrH = compact ? 0.034f : 0.040f;
  const float pillH = compact ? 0.042f : 0.048f;
  const float pitch = compact ? 0.048f : 0.056f;
  float y = area.t;
  label({area.l, y, area.r, y + hdrH}, "LfsPad", Tone::Header);
  y += hdrH + (compact ? 0.004f : 0.008f);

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
  y += pitch;

  char langVal[64]{};
  if (cfg.languageAuto)
    std::snprintf(langVal, sizeof(langVal), text("Otomatik (%s)", "Auto (%s)"),
                  languageShortCode(cfg.language));
  else
    std::snprintf(langVal, sizeof(langVal), "%s", languageNativeName(cfg.language));
  label({area.l, y, labelR, y + pillH}, text("Dil:", "Language:"), Tone::Label);
  inlineButton({ctrlL, y, area.r, y + pillH}, langVal, InlineCycleLanguage,
               Tone::FrostedDark);
}
} // namespace pad
