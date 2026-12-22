#include "core.hpp"
#include "car_specs.hpp"
#include "driving_presets.hpp"
#include "driving_shortcuts.hpp"
#include "i18n.hpp"
#include "lfs_profile.hpp"
#include "insim_packets.hpp"
#include "lfs_scanner.hpp"
#include <limits>
#include "rumble.hpp"
#include "steering_help.hpp"
#include "update_check.hpp"
#include <cstdlib>
#include <iostream>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

static std::array<unsigned char, 32> sha256Digest(const unsigned char *data, std::size_t len) {
  static constexpr std::uint32_t k[64] = {
      0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
      0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
      0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
      0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
      0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
      0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
      0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
      0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
  std::uint32_t h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
  auto rotr = [](std::uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); };
  std::vector<unsigned char> msg(data, data + len);
  msg.push_back(0x80);
  while ((msg.size() % 64) != 56)
    msg.push_back(0);
  const std::uint64_t bits = std::uint64_t(len) * 8ull;
  for (int i = 7; i >= 0; --i)
    msg.push_back(static_cast<unsigned char>((bits >> (i * 8)) & 0xffu));
  for (std::size_t off = 0; off < msg.size(); off += 64) {
    std::uint32_t w[64]{};
    for (int i = 0; i < 16; ++i) {
      w[i] = (std::uint32_t(msg[off + i * 4]) << 24) |
             (std::uint32_t(msg[off + i * 4 + 1]) << 16) |
             (std::uint32_t(msg[off + i * 4 + 2]) << 8) |
             std::uint32_t(msg[off + i * 4 + 3]);
    }
    for (int i = 16; i < 64; ++i) {
      const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
      const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
      w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
    for (int i = 0; i < 64; ++i) {
      const std::uint32_t S1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
      const std::uint32_t ch = (e & f) ^ ((~e) & g);
      const std::uint32_t temp1 = hh + S1 + ch + k[i] + w[i];
      const std::uint32_t S0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
      const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
      const std::uint32_t temp2 = S0 + maj;
      hh = g;
      g = f;
      f = e;
      e = d + temp1;
      d = c;
      c = b;
      b = a;
      a = temp1 + temp2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
  }
  std::array<unsigned char, 32> out{};
  for (int i = 0; i < 8; ++i) {
    out[i * 4] = static_cast<unsigned char>((h[i] >> 24) & 0xffu);
    out[i * 4 + 1] = static_cast<unsigned char>((h[i] >> 16) & 0xffu);
    out[i * 4 + 2] = static_cast<unsigned char>((h[i] >> 8) & 0xffu);
    out[i * 4 + 3] = static_cast<unsigned char>(h[i] & 0xffu);
  }
  return out;
}
static int checks = 0;
void check(bool b, const char *label) {
  ++checks;
  if (!b) {
    std::cerr << label << '\n';
    std::exit(1);
  }
}
int main() {
  using namespace pad;
  check(parseLanguage(languageKey(Language::English)) == Language::English &&
            parseLanguage(L"") == Language::Turkish, "saved and legacy language settings");
  check(keyboardRows(Language::English, false, false)[1] == L"qwertyuiop" &&
            keyboardRows(Language::Turkish, true, false)[2] == L"ASDFGHJKLŞİ",
        "English and Turkish keyboard layouts");
  check(keyboardKey(1, 0, 10).x == 1 && keyboardKey(1, 0, 12).x == 0,
        "short keyboard rows are centered");
  check(nearestKeyboardKey(4, 6, 5.f) == 0 && nearestKeyboardKey(4, 6, 9.5f) == 4 &&
            nearestKeyboardKey(4, 6, 11.9f) == 5, "keyboard footer follows displayed key geometry");
  check(nativeTextEntry(true, false, 0) && nativeTextEntry(false, true, 0x8000) &&
            !nativeTextEntry(false, false, 0x8000), "native and InSim text entry");
  check(!escapeFromBack(false, false, true) && !escapeFromBack(true, false, true) &&
            escapeFromBack(true, true, true) && escapeFromBack(true, false, false),
        "Back closes menus without opening the race menu from the track");
  InputDrain releaseDrain;
  check(releaseDrain.update(true, true, triggerAxisMask | 1u) == (triggerAxisMask | 1u),
        "menu records controls held at handoff");
  check(releaseDrain.update(true, false, leftStickMask | 1u) == 1u,
        "held menu button does not block new steering after releasing pedals");
  check(!releaseDrain.update(true, false, leftStickMask | 2u),
        "a newly pressed driving button does not extend a menu drain");
  releaseDrain.update(true, true, rightStickMask);
  check(!releaseDrain.update(false, false, rightStickMask), "disconnect or blur drops old capture");
  const unsigned char stateDatagram[28]{7, 5, 1};
  const unsigned char batchedDatagram[]{1, 3, 1, 0, 2, 64, 1, 0, 3, 0, 0, 0};
  const unsigned char zeroPacket[]{0, 0, 0, 0};
  check(validInSimDatagram(stateDatagram, sizeof(stateDatagram)) &&
            validInSimDatagram(batchedDatagram, sizeof(batchedDatagram)),
        "complete InSim datagrams can contain one or more packets");
  check(!validInSimDatagram(zeroPacket, sizeof(zeroPacket)) &&
            !validInSimDatagram(stateDatagram, 0) &&
            !validInSimDatagram(stateDatagram, 2) &&
            !validInSimDatagram(batchedDatagram, sizeof(batchedDatagram) - 1),
        "reject empty and truncated datagrams without reusing their bytes");
  const auto invalidMotorLevels = motorLevels(
      std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), 100);
  check(!invalidMotorLevels.left && !invalidMotorLevels.right,
        "invalid rumble calculations do not reach the controller");
  check(pedalAxis(0, 0, 65535, false) == 0 &&
            pedalAxis(255, 0, 65535, false) == 65535,
        "each pedal reports zero released and full scale fully pressed");
  check(pedalAxis(96, 0, 65535, false) == 24672 &&
            pedalAxis(192, 0, 65535, false) == 49344,
        "simultaneous throttle and brake retain their independent levels");
  check(pedalAxis(255, -1000, 1000, true) == -1000 &&
            pedalAxis(160, 0, 65535, true) == 0,
        "suppressed pedals return the released endpoint");
  check(pedalAxis(255, INT32_MIN, INT32_MAX, false) == INT32_MAX,
        "pedal conversion uses a wide intermediate");
  check(languageFromLfsCodepage(2) == Language::Turkish &&
            languageFromLfsCodepage(1) == Language::Polish &&
            languageFromLfsCodepage(5) == Language::Russian &&
            languageFromLfsCodepage(0) == Language::English,
        "LFS Options codepage maps TR (2), PL (1), RU (5), and EN (0)");
  {
    Language out = Language::English;
    check(!tryParseLfsCfgLanguage("; Language Turkish\nOutSimMode 1\n", out) &&
              out == Language::English,
          "commented Language line in cfg.txt is ignored");
    check(tryParseLfsCfgLanguage("WindowLeft 0\r\n  Language   turkish\r\n", out) &&
              out == Language::Turkish,
          "Language Turkish in cfg.txt switches LfsPad to Turkish");
    check(parseLfsCfgLanguage("Language French\n", Language::Turkish) ==
              Language::French &&
              parseLfsCfgLanguage("Language Deutsch\n", Language::English) ==
              Language::German &&
              parseLfsCfgLanguage("Language Castellano\n", Language::English) ==
              Language::Spanish &&
              parseLfsCfgLanguage("Language Latino\n", Language::English) ==
              Language::Spanish &&
              parseLfsCfgLanguage("Language Brazilian\n", Language::English) ==
              Language::PortugueseBR &&
              parseLfsCfgLanguage("Language Portuguese\n", Language::English) ==
              Language::PortugueseBR &&
              parseLfsCfgLanguage("Language Polski\n", Language::English) ==
              Language::Polish &&
              parseLfsCfgLanguage("Language Russian\n", Language::English) ==
              Language::Russian,
          "cfg.txt language maps all 8 supported languages");
    check(parseLfsCfgLanguage("OutSimMode 2\n", Language::Turkish) ==
              Language::Turkish,
          "missing cfg.txt Language preserves fallback");

    const auto autoSetting = parseLanguageSetting(L"auto");
    check(autoSetting.automatic &&
              std::wstring_view(languageSettingKey(true, Language::German)) == L"auto",
          "auto language setting round-trips");
    for (Language lang : supportedLanguages) {
      const auto parsed = parseLanguageSetting(languageKey(lang));
      check(!parsed.automatic && parsed.language == lang,
            "manual language setting round-trips for all 8 languages");
      const auto rows = keyboardRows(lang, false, false);
      const auto upperRows = keyboardRows(lang, true, false);
      for (int r = 0; r < 4; ++r)
        check(!rows[r].empty() && rows[r].size() <= 12 &&
                  !upperRows[r].empty() && upperRows[r].size() <= 12,
              "localized keyboard rows fit within 12 columns");
    }
    check(!parseLanguageSetting(L"pt").automatic &&
              parseLanguageSetting(L"pt").language == Language::PortugueseBR,
          "pt alias maps to PortugueseBR");

    Language detected = Language::English;
    check(detectOptionsSidebarLanguage(0, 7, "Controls", detected) && detected == Language::English &&
              detectOptionsSidebarLanguage(2, 7, "Kontroller", detected) && detected == Language::Turkish &&
              detectOptionsSidebarLanguage(0, 7, "Steuerung", detected) && detected == Language::German &&
              detectOptionsSidebarLanguage(0, 8, "Jeu", detected) && detected == Language::French &&
              detectOptionsSidebarLanguage(0, 2, "Pantalla", detected) && detected == Language::Spanish &&
              detectOptionsSidebarLanguage(0, 8, "Simulador", detected) && detected == Language::PortugueseBR &&
              detectOptionsSidebarLanguage(0, 7, "Sterowanie", detected) && detected == Language::Polish &&
              detectOptionsSidebarLanguage(5, 7, "", detected) && detected == Language::Russian,
          "Options sidebar language detector identifies all 8 languages");

    check(chooseLfsCodepage(L"Hello", Language::English).lfsCodepage == 0 &&
              chooseLfsCodepage(L"Sürüş", Language::Turkish).winCodepage == 1254 &&
              chooseLfsCodepage(L"Jazda i Pedały", Language::Polish).winCodepage == 1250 &&
              chooseLfsCodepage(L"Руль и педали", Language::Russian).winCodepage == 1251 &&
              chooseLfsCodepage(L"Café", Language::French).winCodepage == 1252,
          "chooseLfsCodepage selects CP1252/1250/1254/1251 accurately");

    auto extractFmt = [](const char *s) {
      std::string spec;
      for (std::size_t i = 0; s && s[i]; ++i) {
        if (s[i] != '%')
          continue;
        ++i;
        if (!s[i])
          break;
        if (s[i] == '%') {
          spec += "%%";
          continue;
        }
        spec += '%';
        while (s[i] && (s[i] == '+' || s[i] == '-' || s[i] == ' ' || s[i] == '#' ||
                        s[i] == '0' || (s[i] >= '1' && s[i] <= '9') || s[i] == '.'))
          spec += s[i++];
        if (s[i] == 'l' || s[i] == 'h')
          spec += s[i++];
        if (s[i])
          spec += s[i];
        spec += '|';
      }
      return spec;
    };
    std::size_t entryCount = 0;
    const auto *entries = translationTable(entryCount);
    check(entryCount >= 280, "i18n translation table covers all UI strings");
    for (std::size_t i = 0; i < entryCount; ++i) {
      const bool isLiteralPercent =
          std::string_view(entries[i].en) == "Use LT/RT for 5% steps.";
      const std::string enFmt = extractFmt(entries[i].en);
      for (int col = 0; col < 6; ++col) {
        const char *val = entries[i].values[col];
        check(val != nullptr && *val != '\0', "i18n entry is non-empty");
        if (!isLiteralPercent)
          check(extractFmt(val) == enFmt, "i18n printf specifiers match English");
      }
    }
    check(std::string_view(translateUi("Dil:", "Language:", Language::German)) == "Sprache:" &&
              std::string_view(translateUi("Dil:", "Language:", Language::Russian)) == "Язык:",
          "translateUi resolves German and Russian strings");
  }
  {
    const Rect leftItems[]{{-0.56f, -0.78f, 0.14f, -0.10f},
                           {0.20f, -0.78f, 0.90f, -0.30f}};
    const Rect block = findNativeFreeBlock(leftItems, 2, 0.72f, 0.16f);
    check(validMenuRect(block) && rectFreeOfItems(block, leftItems, 2, 0.008f) &&
              block.t > -0.10f,
          "findNativeFreeBlock places below left items without collision");

    const Rect fullLeft[]{{-0.56f, -0.78f, 0.14f, 0.66f},
                          {0.20f, -0.78f, 0.90f, -0.40f}};
    const Rect rightCol = findNativeFreeBlock(fullLeft, 2, 0.72f, 0.16f);
    check(validMenuRect(rightCol) &&
              rectFreeOfItems(rightCol, fullLeft, 2, 0.008f) &&
              rightCol.l >= 0.19f,
          "findNativeFreeBlock falls back to free right column");

    const Rect nativeTabs[]{{-0.56f, -0.82f, -0.32f, -0.76f},
                            {-0.31f, -0.82f, -0.07f, -0.76f}};
    const Rect gpTab = findControlsGamepadTabRect(nativeTabs, 2);
    check(validMenuRect(gpTab) && rectFreeOfItems(gpTab, nativeTabs, 2, 0.002f) &&
              gpTab.l > -0.07f && std::fabs(gpTab.t - (-0.82f)) < 0.01f,
          "Gamepad sub-tab aligns onto native Controls tab row");

    const Rect fullRowTabs[]{{-0.56f, -0.82f, 0.20f, -0.76f},
                               {0.21f, -0.82f, 0.90f, -0.76f}};
    const Rect wrappedTab = findControlsGamepadTabRect(fullRowTabs, 2);
    check(validMenuRect(wrappedTab) &&
              rectFreeOfItems(wrappedTab, fullRowTabs, 2, 0.002f) &&
              wrappedTab.t > -0.76f,
          "Gamepad sub-tab wraps to next row when native row is full");

    const Rect subTabCandidate{0.30f, -0.17f, 0.44f, -0.12f};
    const Rect lowerLabel{0.28f, -0.12f, 0.45f, -0.07f};
    const Rect trueOverlap{0.35f, -0.15f, 0.45f, -0.10f};
    check(rectFreeOfItems(subTabCandidate, &lowerLabel, 1, -0.004f) &&
              !rectFreeOfItems(subTabCandidate, &trueOverlap, 1, -0.004f),
          "adjacent-row label does not block Gamepad sub-tab while real overlap does");
  }
  std::array<char, 280> outSim{};
  std::memcpy(outSim.data(), "LFST", 4);
  auto putFloat = [&](int offset, float value) {
    std::memcpy(outSim.data() + offset, &value, sizeof(value));
  };
  putFloat(48, 20.f);
  putFloat(20, .3f);
  putFloat(80, -.12f);
  putFloat(72, .8f);
  putFloat(96, 400.f);
  outSim[92] = 3;
  outSim[112 + 29] = char(200);
  outSim[112 + 30] = 1;
  putFloat(112 + 36, .2f);
  putFloat(112 + 2 * 40 + 4, .18f);
  putFloat(112 + 3 * 40 + 4, .16f);
  RumbleSample drive;
  check(decodeOutSim(outSim.data(), outSim.size(), drive) &&
            drive.velocity[0] == 20.f && drive.engineSpeed == 400.f &&
            drive.gear == 3 && drive.wheels[0].slip == 200 && drive.wheels[0].touching &&
            drive.yawRate == .3f && drive.hasSteeringAngle && drive.steeringAngle == -.12f &&
            drive.wheels[0].tanSlipAngle == .2f &&
            std::abs(drive.wheels[2].steer - .18f) < 1e-6f &&
            std::abs(drive.wheels[3].steer - .16f) < 1e-6f,
        "OutSim decodes steering, motion, engine and wheel steer data at the documented offsets");
  RumbleSample partial;
  putFloat(80, INFINITY);
  putFloat(112, INFINITY);
  putFloat(112 + 36, INFINITY);
  check(decodeOutSim(outSim.data(), outSim.size(), partial) &&
            !partial.hasSteeringAngle && partial.wheels[0].deflection == 0.f &&
            partial.wheels[0].tanSlipAngle == 0.f && partial.velocity[0] == 20.f,
        "invalid wheel or steering fields keep valid chassis motion available");
  putFloat(80, -.12f);
  putFloat(112, 0.f);
  putFloat(112 + 36, .2f);
  check(!decodeOutSim(outSim.data(), 279, drive), "partial OutSim packet ignored");
  outSim[3] = 'X';
  check(!decodeOutSim(outSim.data(), outSim.size(), drive), "other datagrams ignored");
  outSim[3] = 'T';
  putFloat(96, INFINITY);
  check(!decodeOutSim(outSim.data(), outSim.size(), drive), "invalid telemetry ignored");
  DrivingRumble rumble;
  auto sliding = rumble.update(drive, 100, 100, 100);
  check(sliding.right > sliding.left && sliding.left > 0,
        "sliding wheel favours the high-frequency motor");
  drive.wheels[0].touching = false;
  const auto engineOnly = rumble.update(drive, 100, 100, 100);
  check(engineOnly.right < sliding.right, "airborne wheels do not produce tyre rumble");
  drive.wheels[0].touching = true;
  drive.wheels[0].slip = 0;
  drive.time = 10;
  rumble.update(drive, 110, 110, 100);
  drive.wheels[0].deflection = .02f;
  drive.time = 20;
  const auto bump = rumble.update(drive, 120, 120, 100);
  check(bump.right > engineOnly.right, "suspension movement produces road rumble");
  drive.acceleration[0] = 90.f;
  drive.time = 30;
  const auto impact = rumble.update(drive, 130, 130, 100);
  check(impact.left == 65535 && impact.right > bump.right,
        "impact produces a capped low-frequency pulse");
  const auto faded = rumble.update(drive, 130, 130 + rumbleTimeout, 100);
  check(!faded.left && !faded.right && !rumble.lastPacket,
        "stale telemetry stops both motors and resets the mixer");
  const auto mute = rumble.update(drive, 200, 200, 0);
  check(!mute.left && !mute.right, "zero intensity mutes both motors");
  const auto half = motorLevels(1.5f, -.2f, 50);
  check(half.left == 32768 && !half.right, "motor output respects configured intensity");
  DrivingRumble gearRumble;
  drive.acceleration = {};
  auto inGear = gearRumble.update(drive, 200, 200, 100);
  drive.gear = 4;
  drive.time += 10;
  auto shifted = gearRumble.update(drive, 210, 210, 100);
  check(shifted.left > inGear.left && shifted.right > inGear.right,
        "a driving gear change produces a distinct pulse");
  std::array<unsigned char, 96> carInfo{24, 69, rumbleCarRequest, 7};
  auto putInfoFloat = [&](int offset, float value) {
    std::memcpy(carInfo.data() + offset, &value, sizeof(value));
  };
  putInfoFloat(40, 5.f);
  putInfoFloat(44, 20.f);
  putInfoFloat(68, 4200.f);
  carInfo[64] = 1;
  carInfo[65] = 4;
  const std::uint32_t expectedLights = (1u << 5) | (1u << 6);
  std::memcpy(carInfo.data() + 80, &expectedLights, sizeof(expectedLights));
  RumbleSample fallback;
  check(decodeInSimRumble(carInfo.data(), carInfo.size(), 7, 125, fallback) &&
            !fallback.hasWheels && fallback.velocity[1] == 20.f &&
            fallback.engineSpeed > 439.f && fallback.engineSpeed < 441.f &&
            fallback.gear == 4 && fallback.time == 125 &&
            fallback.showLights == expectedLights,
        "InSim decodes speed, engine, gear and ShowLights without OutSim wheel data");
  check(!decodeInSimRumble(carInfo.data(), carInfo.size(), 8, 125, fallback),
        "InSim reply for another player is ignored");
  carInfo[2] = 3;
  check(!decodeInSimRumble(carInfo.data(), carInfo.size(), 7, 125, fallback),
        "InSim reply for another request is ignored");
  carInfo[2] = rumbleCarRequest;
  carInfo[64] = 0;
  RumbleSample stopped;
  check(decodeInSimRumble(carInfo.data(), carInfo.size(), 7, 125, stopped) &&
            stopped.engineSpeed == 0,
        "engine vibration stops with ignition off");
  const DrivingTelemetry fullTelemetry{drive, 80}, basicTelemetry{fallback, 140};
  check(selectDrivingTelemetry(fullTelemetry, basicTelemetry, 144).sample.hasWheels,
        "fresh OutSim keeps detailed wheel feedback");
  const auto chaseTelemetry = selectDrivingTelemetry(fullTelemetry, basicTelemetry, 145);
  check(chaseTelemetry.fresh(145) && !chaseTelemetry.sample.hasWheels,
        "fresh InSim takes over after the camera stops producing OutSim");
  check(!selectDrivingTelemetry(fullTelemetry, basicTelemetry, 320).fresh(320),
        "losing both telemetry sources stops rumble");
  DrivingRumble chase;
  chase.update(drive, 80, 80, 100);
  const auto chaseLevels = chase.update(fallback, 140, 145, 100);
  check(chaseLevels.left > 0 && chaseLevels.right > 0 && !chase.impact && !chase.shift,
        "chase telemetry preserves engine and side slip without spurious switch pulses");
  check(!rumbleWriteDue(true, chaseLevels, chaseLevels, 99) &&
            rumbleWriteDue(true, chaseLevels, chaseLevels, 100),
        "unchanged active motors get a periodic refresh");
  check(!rumbleWriteDue(true, chaseLevels, {100, 100}, 19) &&
            rumbleWriteDue(true, chaseLevels, {100, 100}, 20),
        "changing active motors respect the update rate limit");
  std::vector<Item> items = {{{0, 0, 1, 1}, 0, 0},
                             {{0, 2, 1, 3}, 1, 0},
                             {{2, 0, 3, 1}, 2, 0},
                             {{4, 1, 5, 2}, 3, 0}};
  check(neighbour(items, 0, Direction::Down) == 1, "aligned down");
  check(neighbour(items, 0, Direction::Right) == 2, "aligned right");
  check(neighbour(items, 0, Direction::Up) == 0, "no edge wrap");
  check(neighbour({}, 0, Direction::Up) == -1, "empty screen");
  check(neighbour(items, -1, Direction::Up) == 0, "lost selection");
  check(menuShortcutDirection(1u, 1u) == int(Direction::Up) &&
            menuShortcutDirection(2u, 2u) == int(Direction::Down),
        "vertical chord chooses the corresponding shortcut");
  check(menuShortcutDirection(4u, 4u) == int(Direction::Left) &&
            menuShortcutDirection(8u, 8u) == int(Direction::Right),
        "horizontal chord chooses the corresponding shortcut");
  check(menuShortcutDirection(5u, 4u) == -1,
        "a diagonal chord cannot pick a shortcut");
  check(menuShortcutDirection(8u, 0u) == -1 &&
            menuShortcutDirection(0u, 4u) == -1,
        "a shortcut requires a fresh held direction");
  ButtonGate shortcutGate;
  shortcutGate.update(0, false);
  check(shortcutGate.update(0x1001, false) == 0x1001,
        "confirm and direction can arrive in the same shortcut frame");
  shortcutGate.blocked |= 0x1001;
  check(!shortcutGate.held(0x1001) && shortcutGate.update(0x1001, false) == 0,
        "a held shortcut and confirm cannot repeat after leaving the layer");
  shortcutGate.update(0, false);
  check(shortcutGate.update(0x1000, false) == 0x1000,
        "fresh confirm can open the focused shortcut target");
  Repeat r;
  check(r.update(true, 0), "first repeat");
  check(!r.update(true, .1), "delay");
  check(r.update(true, .36), "held repeat");
  check(!r.update(false, .4), "release");
  check(r.update(true, .41), "repress");
  Repeat fast;
  check(fast.update(true, 1., true), "list initial movement");
  check(fast.update(true, 1.95, true), "list repeat after holding");
  check(fast.update(true, 2.0, true), "list repeat accelerates");
  HoldConfirm hold;
  check(!hold.update(true, false, true, 0), "tap cannot confirm race finish");
  check(!hold.update(false, true, true, 1), "held on arrival does not arm");
  check(!hold.update(true, true, true, 1.1), "fresh press starts hold");
  check(!hold.update(false, true, true, 1.79), "hold below 700 ms does not confirm");
  check(hold.progress(1.45) > .49f && hold.progress(1.45) < .51f,
        "finish progress reflects elapsed time");
  check(hold.update(false, true, true, 1.81), "full hold confirms finish");
  check(!hold.update(false, true, true, 3), "continued hold cannot confirm twice");
  hold.update(true, true, true, 4);
  check(!hold.update(false, false, true, 4.5), "releasing early cancels finish");
  check(!hold.update(false, true, true, 5), "cancelled hold requires a fresh press");
  hold.update(true, true, true, 6);
  check(!hold.update(false, true, false, 7), "lost target cancels after deadline");
  check(!hold.update(false, true, true, 8), "returning to target cannot complete old hold");
  check(pageOffset(0, 30, 88, 1) == 30, "skip one visible page");
  check(pageOffset(45, 30, 88, 1) == 58, "clamp to last page");
  check(pageOffset(5, 30, 88, -1) == 0, "clamp to first page");
  check(seekTime(1000, 25000, -1) == 0, "seek clamps to start");
  check(seekTime(23800, 25000, 1) == 25000, "seek clamps to end");
  check(seekTime(12345, 25000, 1) == 17345, "five second replay step");
  check(triggerDirection(80, 0) == -1 && triggerDirection(0, 50) == 1,
        "replay trigger directions");
  check(triggerDirection(100, 100) == 0 && triggerDirection(40, 0) == 0,
        "replay trigger ambiguity and thresholds");
  check(raceSession(true, 1, false, false) == RaceSession::Unknown,
        "game flag alone does not distinguish MPR from live session");
  check(raceSession(true, 1, false, true) == RaceSession::Offline,
        "live offline session identified");
  check(raceSession(true, 513, false, true) == RaceSession::Multiplayer,
        "live multiplayer session identified");
  check(raceSession(true, 1, true, false) == RaceSession::Outside &&
            raceSession(true, 2, false, false) == RaceSession::Outside,
        "offline and multiplayer replay excluded");
  const auto offline = RaceSession::Offline;
  const auto online = RaceSession::Multiplayer;
  PadRecovery recovery;
  check(recovery.update(offline, false, false, false, true, false, 0) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Idle,
        "launching without a pad cannot pause");
  check(recovery.update(offline, true, false, false, true, false, 1) ==
            RecoveryAction::Pause && recovery.blocksPad(),
        "active pad loss requests offline pause");
  check(recovery.update(offline, false, true, false, true, true, 1.25) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Pausing,
        "resume cannot run before pause acknowledgement");
  check(recovery.update(offline, false, true, true, true, true, 1.5) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Paused,
        "confirm on acknowledgement cannot resume");
  check(recovery.update(offline, false, true, true, true, false, 2) ==
            RecoveryAction::None && recovery.blocksPad(),
        "reconnect alone waits for confirmation");
  check(recovery.update(RaceSession::Unknown, false, true, false, false, true, 2.1) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Paused,
        "lost InSim state cannot clear or resume an owned pause");
  check(recovery.update(offline, false, true, true, true, true, 2.3) ==
            RecoveryAction::Resume && recovery.blocksPad(),
        "fresh confirm resumes and blocks pad until acknowledgement");
  check(recovery.update(offline, false, true, false, true, false, 2.4) ==
            RecoveryAction::None && !recovery.blocksPad(),
        "unpause acknowledgement frees driving input");
  check(recovery.update(online, true, false, false, true, false, 3) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Warning &&
            !recovery.blocksPad(),
        "multiplayer loss warns without pausing or capturing");
  check(recovery.update(online, false, true, false, true, true, 3.1) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Idle,
        "multiplayer reconnect clears warning without confirm");
  check(recovery.update(offline, true, false, true, true, false, 4) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Warning,
        "already manually paused session must not toggle");
  check(recovery.update(offline, false, true, true, true, true, 4.1) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Idle,
        "manual pause is not resumed on reconnection");
  check(recovery.update(offline, true, false, false, false, false, 5) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Waiting,
        "loss without foreground defers pause");
  check(recovery.update(offline, false, false, false, true, false, 6) ==
            RecoveryAction::Pause,
        "foreground restores pause eligibility");
  check(recovery.update(offline, false, false, false, true, false, 8) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Warning,
        "timeout warns and avoids resending a toggle");
  check(recovery.update(RaceSession::Outside, false, false, false, false, false, 9) ==
            RecoveryAction::None && recovery.phase == RecoveryPhase::Idle,
        "leaving the race clears recovery");
  check(quickDirection(-.8f, .3f) == QuickAction::Mirror &&
            quickDirection(.9f, .5f) == QuickAction::Pit &&
            quickDirection(.3f, .8f) == QuickAction::Camera,
        "quick menu follows the dominant stick direction");
  check(quickDirection(.4f, .4f) == QuickAction::None &&
            quickDirection(.2f, -.8f) == QuickAction::None,
        "quick menu cancels in the center and down");
  check(analog(0, .2f) == 0, "center");
  check(analog(1000, .2f) == 0, "deadzone");
  check(analog(-32768, .2f) == -1, "negative endpoint");
  check(analog(32767, .2f) == 1, "positive endpoint");
  ButtonGate g;
  check(g.update(0x1000, false) == 0, "held on connection blocked");
  g.update(0, false);
  check(g.update(0x1000, false) == 0x1000, "fresh confirm");
  check(g.update(0x1000, true) == 0, "transition blocks held confirm");
  check(g.update(0x1000, false) == 0, "still blocked");
  g.update(0, false);
  check(g.update(0x1000, false) == 0x1000, "released confirm restored");
  check(!menuCapture(false, 0, 0, false),
        "unknown state does not capture driving");
  check(menuCapture(true, 256, 0, false), "main menu");
  check(!menuCapture(true, 1, 0, false), "driving");
  check(menuCapture(true, 17, 0, false), "escape dialog");
  check(menuCapture(true, 1, 3, false), "garage");
  check(menuCapture(true, 1, 0, true), "text entry");
  check(menuCapture(true, 2177, 0, true), "race menu with driving InSim flags");
  check(!menuCapture(true, 2177, 0, false),
        "same flags after resuming driving");
  check(menuCapture(false, 0, 0, true),
        "native race menu while InSim is offline");
  check(axisCenter(0, 65535) == 32768, "combined trigger axis rests at center");
  check(axisCenter(-32768, 32767) == 0, "signed steering axis rests at zero");
  check(curvedSteering(40000, 0, 65535, {}) == 40000,
        "default steering curve leaves raw data intact");
  for (auto curve : {SteeringCurve::Soft, SteeringCurve::ExtraSoft}) {
    check(curvedSteering(0, 0, 65535, {curve}) == 0 &&
              curvedSteering(32768, 0, 65535, {curve}) == 32768 &&
              curvedSteering(65535, 0, 65535, {curve}) == 65535,
          "soft steering preserves center and both steering locks");
    auto previous = curvedSteering(-32768, -32768, 32767, {curve});
    bool monotonic = true;
    for (int value = -32767; value <= 32767; value += 29) {
      auto shaped = curvedSteering(value, -32768, 32767, {curve});
      monotonic &= shaped >= previous;
      previous = shaped;
    }
    check(monotonic, "soft steering remains monotonic through center");
  }
  check(curvedSteering(16000, -32768, 32767, {SteeringCurve::ExtraSoft}) <
            curvedSteering(16000, -32768, 32767, {SteeringCurve::Soft}) &&
            curvedSteering(16000, -32768, 32767, {SteeringCurve::Soft}) < 16000 &&
            curvedSteering(-16000, -32768, 32767, {SteeringCurve::Soft}) ==
                -curvedSteering(16000, -32768, 32767, {SteeringCurve::Soft}),
        "softness scales small motions symmetrically");
  check(curvedSteering(-5, 0, 65535, {SteeringCurve::Soft}) == -5 &&
            curvedSteering(5, 5, 5, {SteeringCurve::Soft}) == 5,
        "unverified samples and degenerate ranges pass through");
  const auto xbox = steeringRequest({SteeringCurve::Soft, fullSteering}, true, 0);
  const auto dualSense = steeringRequest({SteeringCurve::ExtraSoft, 700, -420, 340}, false, 0x0ce6054c);
  check(requestedSteering(xbox, true, 0).curve == SteeringCurve::Soft &&
            requestedSteering(xbox, true, 0).limit == fullSteering &&
            !requestedSteering(xbox, false, 0x0ce6054c).active() &&
            requestedSteering(dualSense, false, 0x0ce6054c).curve == SteeringCurve::ExtraSoft &&
            requestedSteering(dualSense, false, 0x0ce6054c).limit == 700 &&
            requestedSteering(dualSense, false, 0x0ce6054c).correction == -420 &&
            requestedSteering(dualSense, false, 0x0ce6054c).softening == 340 &&
            !requestedSteering(dualSense, false, 0x05c4054c).active() &&
            !steeringRequest({SteeringCurve::Soft, 700}, false, 0),
        "steering only reaches the selected controller transport and VID/PID");
  const auto speedOnly = steeringRequest({SteeringCurve::Linear, 700}, true, 0);
  check(speedOnly && requestedSteering(speedOnly, true, 0).limit == 700 &&
            !steeringRequest({}, true, 0),
        "speed steering also works with the linear curve and can be turned off");
  const auto clampedReq = steeringRequest({SteeringCurve::ExtraSoft, 2000, 800, 900}, false, 0x0ce6054c);
  const auto clampedDecoded = requestedSteering(clampedReq, false, 0x0ce6054c);
  check(clampedDecoded.curve == SteeringCurve::ExtraSoft &&
            clampedDecoded.limit == fullSteering &&
            clampedDecoded.correction == 511 &&
            clampedDecoded.softening == 511 &&
            !requestedSteering(clampedReq, false, 0x05c4054c).active(),
        "steeringRequest clamps out-of-range fields without corrupting VID/PID");
  const SteeringResponse compression{SteeringCurve::Linear, 650};
  check(curvedSteering(-1000, -1000, 1000, compression) == -650 &&
            curvedSteering(1000, -1000, 1000, compression) == 650 &&
            curvedSteering(0, -1000, 1000, compression) == 0 &&
            curvedSteering(200, -1000, 1000, compression) == 130,
        "assist scales full lock proportionally and keeps linear center smoothness");
  check(curvedSteering(500, 500, 3500, compression) == 1025 &&
            curvedSteering(3500, 500, 3500, compression) == 2975,
        "compressed steering respects a calibrated unsigned range");
  const SteeringResponse highSpeedLock{SteeringCurve::Linear, 180};
  check(curvedSteering(-1000, -1000, 1000, highSpeedLock) == -180 &&
            curvedSteering(1000, -1000, 1000, highSpeedLock) == 180 &&
            curvedSteering(500, -1000, 1000, highSpeedLock) == 90,
        "high-speed lock limit smoothly caps full stick travel down to 18%");
  bool assistMonotonic = true;
  auto previous = curvedSteering(-1000, -1000, 1000, highSpeedLock);
  for (int value = -999; value <= 1000; ++value) {
    const auto next = curvedSteering(value, -1000, 1000, highSpeedLock);
    assistMonotonic &= next >= previous;
    previous = next;
  }
  check(assistMonotonic, "compression never reverses steering as the stick is pushed farther");
  const SteeringResponse counter{SteeringCurve::Linear, 700, 120};
  check(curvedSteering(0, -1000, 1000, counter) == 120 &&
            curvedSteering(-900, -1000, 1000, counter) ==
                curvedSteering(-900, -1000, 1000, {SteeringCurve::Linear, 700}),
        "countersteering only biases small inputs and yields to a deliberate correction");
  const SteeringResponse slideRecovery{SteeringCurve::Linear, 650, 320, 240};
  check(curvedSteering(1000, -1000, 1000, slideRecovery) == 1000 &&
            curvedSteering(-1000, -1000, 1000, slideRecovery) == -650 &&
            curvedSteering(700, -1000, 1000, slideRecovery) > curvedSteering(700, -1000, 1000, compression),
        "driver corrections regain steering range only in the direction that recovers the slide");
  check(curvedSteering(-450, -1000, 1000, {SteeringCurve::ExtraSoft, 580, 420, 340}) <= 0,
        "moderate opposing input is not reversed by the strongest correction");

  RumbleSample car;
  car.gear = 2;
  car.hasWheels = true;
  for (auto &wheel : car.wheels)
    wheel.touching = true;
  SteeringHelpState assist;
  auto driveHelp = [&](SteeringHelp mode, double axis = 0., bool fresh = true) {
    SteeringResponse result;
    for (int frame = 0; frame < 30; ++frame)
      result = assist.update(mode, SteeringCurve::Linear, car, fresh, axis, .02);
    return result;
  };
  check(!driveHelp(SteeringHelp::Balanced).active(), "full steering is available when parking");
  car.velocity = {0.f, 14.f, 0.f};
  car.gear = 0;
  const auto roadResponse = driveHelp(SteeringHelp::Balanced);
  check(roadResponse.softening == 50 && roadResponse.limit >= 640 && roadResponse.limit <= 700 &&
            curvedSteering(300, -1000, 1000, roadResponse) < 235,
        "small movements are softened and Ackermann-limited at 50 km/h even without a forward gear");
  car.gear = 2;
  car.velocity = {0.f, 40.f, 0.f};
  const unsigned clean40Bal = driveHelp(SteeringHelp::Balanced).limit;
  const unsigned clean40Str = driveHelp(SteeringHelp::Strong).limit;
  check(clean40Bal >= 310 && clean40Bal <= 360 &&
            clean40Str >= 230 && clean40Str <= 280 &&
            clean40Str < clean40Bal,
        "physics Ackermann + peak-slip limit scales down cleanly around 144 km/h");
  for (auto &wheel : car.wheels) {
    wheel.slip = 250;
    wheel.tanSlipAngle = .02f;
  }
  check(driveHelp(SteeringHelp::Balanced).limit == clean40Bal,
        "wheelspin alone does not reduce steering below peak grip target");
  car.wheels[2].tanSlipAngle = car.wheels[3].tanSlipAngle = .35f;
  const unsigned scrub40Bal = driveHelp(SteeringHelp::Balanced).limit;
  const unsigned scrub40Str = driveHelp(SteeringHelp::Strong).limit;
  check(scrub40Bal < clean40Bal && scrub40Bal >= 180 &&
            scrub40Str < clean40Str && scrub40Str >= 140,
        "excess front tyre slip trims only over-angle scrub without blocking turn-in");
  for (auto &wheel : car.wheels)
    wheel.tanSlipAngle = 0.f;
  car.velocity = {0.f, 55.6f, 0.f};
  const unsigned cruiseBal = driveHelp(SteeringHelp::Balanced).limit;
  const unsigned cruiseStr = driveHelp(SteeringHelp::Strong).limit;
  check(cruiseBal >= 285 && cruiseBal <= 340 &&
            cruiseStr >= 210 && cruiseStr <= 265,
        "200 km/h cruising yields physical target angle for linear steering racks");
  check(std::abs(targetWheelAngle(55.6, 16.0, false) -
                 (std::atan((2.65 * 16.0) / (55.6 * 55.6)) + 0.155)) < 1e-9,
        "targetWheelAngle uses adaptive peakLatAccel directly without double-counting aero downforce");

  // Countersteer inversion scales through learned cubic and high-lock steering racks cleanly.
  {
    RumbleSample slideCar;
    slideCar.gear = 2;
    slideCar.velocity = {3.2f, 20.f, 0.f};
    auto runRackCountersteer = [&](double a, double b) {
      SteeringHelpState s;
      s.polarity = 1;
      s.rackA = a;
      s.rackB = b;
      SteeringResponse r;
      for (int f = 0; f < 30; ++f)
        r = s.update(SteeringHelp::Balanced, SteeringCurve::Linear, slideCar, true, 0., .02, 0.);
      return r.correction;
    };
    const int linearCorr = runRackCountersteer(SteeringHelpState::defaultRackLock, 0.);
    const int cubicCorr = runRackCountersteer(0.07, 0.49);
    const int highLockCorr = runRackCountersteer(0.90, 0.);
    check(linearCorr > 0 && cubicCorr > linearCorr && cubicCorr <= 500 &&
              highLockCorr > 0 && highLockCorr < linearCorr,
          "countersteer scales inversely with rack linearity and high-lock racks within 10-bit bounds");
  }

  // 1. Cubic Turn Compensation = 1.00 (k = 0.875, 32 deg XF GTI) at 200 km/h:
  // steady-state 2x2 RLS identifies (a, b), avoids crashing on gentle turns,
  // stabilizes limit around ~0.57 without oscillation, and hits targetWheelAngle within +-0.5 deg.
  {
    SteeringHelpState wtcAssist;
    RumbleSample wtcCar = car;
    wtcCar.hasSteeringAngle = true;
    wtcCar.velocity = {0.f, 55.6f, 0.f};
    const double expectedAngle = targetWheelAngle(55.6, 12.5, true);
    const double trueA = 0.56 * (1. - .875);
    const double trueB = 0.56 * .875;
    double currentU = 0.30;
    SteeringResponse resp;
    // First cruise with gentle turns (0.28..0.40) to verify rack does not crash to minimum lock.
    for (int f = 0; f < 60; ++f) {
      const double uGentle = 0.30;
      wtcCar.steeringAngle = float(-(trueA * uGentle + trueB * uGentle * uGentle * uGentle));
      resp = wtcAssist.update(SteeringHelp::Strong, SteeringCurve::Linear, wtcCar, true, 0.4, .0167, uGentle);
    }
    check(wtcAssist.rackGain() >= 0.40 && resp.limit < fullSteering,
          "gentle turns under Turn Compensation = 1.00 do not collapse steering rack lock or reset limit to 100%");
    // Now sweep to full stick hold and verify convergence + stability.
    unsigned minLim = fullSteering, maxLim = 0;
    currentU = double(resp.limit) / fullSteering;
    for (int f = 0; f < 180; ++f) {
      wtcCar.steeringAngle = float(-(trueA * currentU + trueB * currentU * currentU * currentU));
      resp = wtcAssist.update(SteeringHelp::Strong, SteeringCurve::Linear, wtcCar, true, 1.0, .0167, currentU);
      currentU = double(resp.limit) / fullSteering;
      if (f >= 120) {
        minLim = std::min(minLim, resp.limit);
        maxLim = std::max(maxLim, resp.limit);
      }
    }
    const double finalWheelAngle = trueA * currentU + trueB * currentU * currentU * currentU;
    check(wtcAssist.rackA < 0.15 && wtcAssist.rackB > 0.35 &&
              currentU >= 0.50 && currentU <= 0.65 && maxLim - minLim <= 5 &&
              std::abs(finalWheelAngle - expectedAngle) < 0.009,
          "cubic RLS identification stabilizes XF GTI Turn Compensation = 1.00 near 57% lock (~7.5 deg) without oscillation");
    // 4. Non-linear rack reduces artificial center softening proportionally to rackA / (rackA + rackB).
    SteeringHelpState linearAssist;
    SteeringResponse linearResp;
    for (int f = 0; f < 60; ++f)
      linearResp = linearAssist.update(SteeringHelp::Strong, SteeringCurve::Linear, wtcCar, true, 0., .0167, 0.);
    check(resp.softening < linearResp.softening / 2,
          "Turn Compensation = 1.00 scales down center softening to avoid double-softening");
  }
  // 2. High-lock drift car (52 deg = 0.90 rad) under both Turn Compensation = 1.00 (k=0.90) and 0.00 (k=0.0).
  {
    const double expectedAngle = targetWheelAngle(55.6, 12.5, true);
    for (double k : {0.90, 0.0}) {
      SteeringHelpState driftAssist;
      RumbleSample driftCar = car;
      driftCar.hasSteeringAngle = true;
      driftCar.velocity = {0.f, 55.6f, 0.f};
      const double trueA = 0.90 * (1. - k);
      const double trueB = 0.90 * k;
      double u = 0.35;
      SteeringResponse resp;
      for (int f = 0; f < 180; ++f) {
        driftCar.steeringAngle = float(-(trueA * u + trueB * u * u * u));
        resp = driftAssist.update(SteeringHelp::Strong, SteeringCurve::Linear, driftCar, true, 1.0, .0167, u);
        u = double(resp.limit) / fullSteering;
      }
      const double actualAngle = trueA * u + trueB * u * u * u;
      check(std::abs(actualAngle - expectedAngle) < 0.009,
            "high-lock 52 deg drift rack converges to physical target wheel angle with and without Turn Compensation");
    }
  }
  // 3. 33ms (2-frame) telemetry latency + rapid left/right stick flicks do not corrupt cubic calibration.
  {
    SteeringHelpState latencyAssist;
    RumbleSample latCar = car;
    latCar.hasSteeringAngle = true;
    latCar.velocity = {0.f, 55.6f, 0.f};
    const double trueA = 0.56 * (1. - .875), trueB = 0.56 * .875;
    const double expectedAngle = targetWheelAngle(55.6, 12.5, true);
    double pipe[2]{0., 0.};
    SteeringResponse resp;
    for (int f = 0; f < 360; ++f) {
      const double raw = f < 120 ? 0.45 : (f < 240 ? (((f / 10) % 2) ? 1.0 : -1.0) : 1.0);
      const double uSent = raw * latencyAssist.limit;
      const double uDelayed = pipe[0];
      pipe[0] = pipe[1];
      pipe[1] = uSent;
      latCar.steeringAngle = float(-(trueA * uDelayed + trueB * uDelayed * uDelayed * uDelayed));
      resp = latencyAssist.update(SteeringHelp::Strong, SteeringCurve::Linear, latCar, true, raw, .0167, uSent);
    }
    const double uFinal = double(resp.limit) / fullSteering;
    const double actualAngle = trueA * uFinal + trueB * uFinal * uFinal * uFinal;
    check(std::abs(actualAngle - expectedAngle) < 0.009,
          "steady-state gate prevents 33ms latency and rapid stick flicks from corrupting cubic calibration");
  }
  // 5. Low-speed calibration (< 5 m/s) still calibrates rack while keeping 100% full lock.
  {
    SteeringHelpState pitAssist;
    RumbleSample pitCar = car;
    pitCar.hasSteeringAngle = true;
    pitCar.velocity = {0.f, 3.5f, 0.f};
    const double trueA = 0.56 * (1. - .875), trueB = 0.56 * .875;
    SteeringResponse resp;
    for (int f = 0; f < 80; ++f) {
      const double u = 0.85;
      pitCar.steeringAngle = float(-(trueA * u + trueB * u * u * u));
      resp = pitAssist.update(SteeringHelp::Strong, SteeringCurve::Linear, pitCar, true, u, .0167, u);
    }
    check(resp.limit == fullSteering && pitAssist.rackB > 0.30,
          "low-speed driving below 5 m/s calibrates cubic rack while keeping 100% parking lock");
  }
  // High-downforce car test (~3.3g lateral accel): adaptive grip expands steering limit upward.
  {
    SteeringHelpState aeroAssist;
    RumbleSample aeroCar = car;
    aeroCar.velocity = {0.f, 55.6f, 0.f};
    SteeringResponse baseline;
    for (int f = 0; f < 30; ++f)
      baseline = aeroAssist.update(SteeringHelp::Strong, SteeringCurve::Linear, aeroCar, true, 0., .02, 0.);
    aeroCar.acceleration = {32.f, 0.f, 0.f};
    SteeringResponse downforce = baseline;
    for (int f = 0; f < 40; ++f)
      downforce = aeroAssist.update(SteeringHelp::Strong, SteeringCurve::Linear, aeroCar, true, 0., .02, 0.);
    check(downforce.limit > baseline.limit,
          "adaptive peak lateral acceleration expands available wheel angle for high-downforce cars");
  }
  car.velocity = {0.f, 12.f, 0.f};
  car.yawRate = -.22f;
  for (auto &wheel : car.wheels)
    wheel.slip = 50;
  driveHelp(SteeringHelp::Balanced, .35);
  check(assist.polarity == 0, "one observed turn cannot enable directional assistance");
  car.yawRate = .22f;
  driveHelp(SteeringHelp::Balanced, -.35);
  check(assist.polarity == 1, "two steady turns verify a normal steering axis");
  car.velocity = {6.f, 20.f, 0.f};
  car.wheels[0].slip = car.wheels[1].slip = 255;
  car.wheels[0].tanSlipAngle = car.wheels[1].tanSlipAngle = .4f;
  check(driveHelp(SteeringHelp::Balanced).correction == 320,
        "confirmed rear slide and yaw generate a bounded correction into the slide");
  car.heading = 1.57079633f;
  car.velocity = {-20.f, -6.f, 0.f};
  car.yawRate = -.22f;
  check(driveHelp(SteeringHelp::Strong).correction == -420,
        "slide correction follows car heading and works in both directions");
  car.yawRate = .22f;
  const auto recovering = driveHelp(SteeringHelp::Strong).correction;
  check(recovering < 0 && recovering > -420,
        "countersteer eases when yaw reverses and stays present while the car is still sliding");
  car.yawRate = -.22f;
  for (auto &wheel : car.wheels)
    wheel.touching = false;
  check(driveHelp(SteeringHelp::Strong).correction == 0,
        "directional assistance stops if wheel data shows the car is airborne");
  car.wheels[2].touching = true;
  const auto sparseWheels = driveHelp(SteeringHelp::Balanced);
  check(sparseWheels.correction < 0 && sparseWheels.correction >= -320,
        "a vehicle with incomplete axle data still gets a bounded correction");
  check(!driveHelp(SteeringHelp::Strong, 0., false).active(),
        "a stale feed returns progressively to normal steering");
  car.hasWheels = false;
  const auto fallbackResponse = driveHelp(SteeringHelp::Balanced);
  check(fallbackResponse.limit < fullSteering && fallbackResponse.correction == sparseWheels.correction,
        "InSim alone uses the same chassis-based correction without inferring tyre slip");
  car.heading = 0.f;
  car.velocity = {0.3f, 20.f, 0.f};
  check(driveHelp(SteeringHelp::Balanced).correction == 0,
        "once the chassis is aligned the correction returns to zero even if the car is still turning");
  car.velocity = {0.f, -20.f, 0.f};
  check(!driveHelp(SteeringHelp::Balanced).active(), "reverse gets full lock without countersteer");
  check(!driveHelp(SteeringHelp::Off).active() && assist.polarity == 0,
        "turning assistance off clears its state");
  car.hasWheels = true;
  car.gear = 2;
  car.heading = 0.f;
  car.velocity = {0.f, 12.f, 0.f};
  for (auto &wheel : car.wheels)
    wheel.slip = 50;
  car.yawRate = .22f;
  driveHelp(SteeringHelp::Balanced, .35);
  car.yawRate = -.22f;
  driveHelp(SteeringHelp::Balanced, -.35);
  check(assist.polarity == -1, "an inverted steering axis can be identified safely");
  driveHelp(SteeringHelp::Off);
  car.hasSteeringAngle = true;
  car.velocity = {};
  car.yawRate = 0.f;
  car.steeringAngle = -.05f;
  driveHelp(SteeringHelp::Balanced, .16);
  check(assist.polarity == 0, "one direct angle cannot enable countersteer by itself");
  car.steeringAngle = .05f;
  check(!driveHelp(SteeringHelp::Balanced, -.16).active() && assist.polarity == 1,
        "direct steering angle learns both directions even when parked without reducing lock");
  check(axisCenter(-10, -3) == -6, "negative calibrated axis center");
  check(axisFraction(32768, 0, 65535) == 0.f, "unsigned axis at rest");
  check(axisFraction(0, 0, 65535) == -1.f &&
            axisFraction(65535, 0, 65535) == 1.f,
        "unsigned axis endpoints reach both ends");
  check(axisFraction(-16384, -32768, 32767) == -.5f,
        "raw XInput steering uses its full signed range");
  check(axisFraction(-8, -10, -3) == -.5f, "calibrated axis fraction");
  check(axisFraction(120, -100, 100) == 1.f &&
            axisFraction(-120, -100, 100) == -1.f,
        "out of range readings are clamped");
  check(axisFraction(INT32_MIN, INT32_MIN, INT32_MAX) == -1.f &&
            axisFraction(INT32_MAX, INT32_MIN, INT32_MAX) == 1.f,
        "wide range uses a safe intermediate");
  check(axisCenter(2000000000, 2100000000) == 2050000000,
        "calibrated center without integer overflow");
  g.update(0, true);
  check(g.update(0x1000, true) == 0, "reconnect while held");
  check(g.held(0x1000) == 0, "held direction suppressed on reconnect");
  g.update(0, false);
  check(g.update(0x1000, false) == 0x1000, "reconnected fresh button");
  std::vector<Item> tabs = {{{0, 0, 1, 1}, 10, 0, 0, true, true},
                            {{1, 0, 2, 1}, 11, 0, 0, true, false},
                            {{2, 0, 3, 1}, 12, 0, 0, true, false}};
  check(nextTab(tabs, 1) == 1, "next native tab");
  check(nextTab(tabs, -1) == 2, "tab wrap backwards");
  check(nextTab(items, 1) == -1, "page fallback without tabs");
  std::vector<Item> slider = {{{0, 0, 1, 1}, 63, 0, 44},
                              {{1, 0, 4, 1}, 64, 0, 40},
                              {{4, 0, 5, 1}, 65, 0, 43},
                              {{4, 2, 5, 3}, 69, 0, 43}};
  check(sliderArrow(slider, 1, -1) == 0, "decrease correct slider");
  check(sliderArrow(slider, 1, 1) == 2, "increase correct slider");
  check(sliderArrow(slider, 0, 1) == -1, "button is not slider");
  std::array<int, 8> bindings{0, 1, 2, 3, 4, 5, 6, 8};
  rebind(bindings, 0, 1);
  check(bindings[0] == 1 && bindings[1] == 0, "swapped confirm preserves back");
  rebind(bindings, 3, 9);
  check(bindings[3] == 9 && bindings[0] == 1, "unused button assignment");
  rebind(bindings, 0, 9);
  check(bindings[0] == 9 && bindings[3] == 1,
        "reassign occupied custom button");
  const std::array<std::uint16_t, 14> assignable = {
      0x1000, 0x2000, 0x4000, 0x8000, 0x0100, 0x0200, 0x0010, 0x0020, 0x0080, 0x0040,
      0x0001, 0x0002, 0x0004, 0x0008};
  BindingCapture capture;
  check(capture.update(assignable[2], assignable) == -1,
        "inactive capture ignores input");
  capture.begin();
  check(capture.update(assignable[2], assignable) == -1 &&
            capture.phase == BindingCapture::Phase::Release,
        "opening X cannot assign itself");
  check(capture.update(0, assignable) == -1 &&
            capture.phase == BindingCapture::Phase::Ready,
        "release arms capture");
  check(capture.update(assignable[0] | assignable[1], assignable) == -1 &&
            capture.phase == BindingCapture::Phase::Release,
        "multiple buttons require release and a new press");
  check(capture.update(assignable[1], assignable) == -1,
        "remaining held button cannot complete a chord assignment");
  check(capture.update(0, assignable) == -1 &&
            capture.update(0x0005, assignable) == -1 &&
            capture.update(0x0004, assignable) == -1 && capture.active(),
        "diagonal D-pad input requires a fresh cardinal press");
  for (int i = 0; i < int(assignable.size()); ++i) {
    capture.begin();
    capture.update(0, assignable);
    check(capture.update(assignable[i], assignable) == i && !capture.active(),
          "each physical button is assignable on its own");
  }
  capture.begin();
  capture.update(0, assignable);
  capture.cancel();
  check(capture.update(assignable[6], assignable) == -1 && !capture.active(),
        "cancel discards the pending assignment");
  NativeButtonAssignmentGate nativeAssignment;
  check(!nativeAssignment.update(true, true, assignable[0]) &&
            !nativeAssignment.update(true, false, assignable[0]) &&
            nativeAssignment.update(true, false, 0),
        "native driving assignment waits for the opening button to be released");
  check(nativeAssignment.update(true, false, assignable[12]) &&
            !nativeAssignment.update(false, false, assignable[12]) &&
            !nativeAssignment.update(true, true, assignable[12]),
        "native assignment forwards a fresh D-pad direction only inside the binding prompt");
  check(colourSliderPosition(0, 160, -1) > 0.f &&
            colourSliderPosition(160, 160, 1) < 1.f,
        "colour clicks stay inside both ends of the slider");
  check(colourSliderPosition(80, 160, 1) > .5f &&
            colourSliderPosition(80, 160, -1) < .5f,
        "colour step moves in the requested direction");
  GarageViewInput view;
  check(view.update(true, true, true, true) == (rightStickMask | triggerAxisMask) &&
            !view.armed,
        "entering the viewer with both controls held does not orbit or zoom");
  view.update(true, false, false, false);
  check(view.armed, "a neutral frame arms the viewer");
  view.update(true, false, true, true);
  check(view.update(false, true, true, true) == (rightStickMask | triggerAxisMask) &&
            !view.armed,
        "both held viewer axes are filtered after exiting");
  check(view.update(false, false, false, true) == triggerAxisMask &&
            view.update(false, false, false, false) == 0,
        "axes resume independently when released");
  check(view.update(false, false, true, true) == 0,
        "fresh movement outside the viewer passes through");
  const auto *matchedProfile = findLfsProfile(lfsProfiles[0].sha256);
  check(matchedProfile == &lfsProfiles[0] &&
            std::string(matchedProfile->version) == "0.8C38" &&
            matchedProfile->buttonCount == 0x28c994 &&
            matchedProfile->buttonTable == 0x28ca20 &&
            matchedProfile->modal == 0x49c298 &&
            matchedProfile->optionsWindow == 0x49129c &&
            matchedProfile->mainMenuCallback == 0x84750 &&
            matchedProfile->raceMenuCallback == 0x8e310 &&
            matchedProfile->paletteBlack == 0x43b32c,
        "central build profile resolves all verified 0.8C38 RVAs");
  const auto *matched08C39 = findLfsProfile(lfsProfiles[1].sha256);
  check(matched08C39 == &lfsProfiles[1] &&
            std::string(matched08C39->version) == "0.8C39" &&
            matched08C39->buttonCount == 0x28c994 &&
            matched08C39->buttonTable == 0x28ca20 &&
            matched08C39->modal == 0x49c298 &&
            matched08C39->nativeTextDialog == 0x95ec40 &&
            matched08C39->optionsWindow == 0x49129c &&
            matched08C39->optionsRender == 0x111600 &&
            matched08C39->optionsRenderOperand == 0x111572 &&
            matched08C39->optionsSelect == 0x111b70 &&
            matched08C39->optionsSelectOperand == 0x11165e &&
            matched08C39->mainMenuCallback == 0x084d80 &&
            matched08C39->raceMenuCallback == 0x08e940 &&
            matched08C39->autoClutchValue == 0x2805bc &&
            matched08C39->paletteBlack == 0x43b32c,
        "central build profile resolves all verified 0.8C39 RVAs");
  const auto *matched08C40 = findLfsProfile(lfsProfiles[2].sha256);
  check(matched08C40 == &lfsProfiles[2] &&
            std::string(matched08C40->version) == "0.8C40" &&
            matched08C40->buttonCount == 0x28d994 &&
            matched08C40->buttonTable == 0x28da20 &&
            matched08C40->modal == 0x49d294 &&
            matched08C40->nativeTextDialog == 0x95fc38 &&
            matched08C40->optionsWindow == 0x492294 &&
            matched08C40->optionsRender == 0x111b40 &&
            matched08C40->optionsRenderOperand == 0x111ab2 &&
            matched08C40->optionsSelect == 0x1120b0 &&
            matched08C40->optionsSelectOperand == 0x111b9e &&
            matched08C40->mainMenuCallback == 0x084f50 &&
            matched08C40->raceMenuCallback == 0x08eb10 &&
            matched08C40->autoClutchValue == 0x2815bc &&
            matched08C40->paletteBlack == 0x43c32c,
        "central build profile resolves all verified 0.8C40 RVAs");
  const auto *matched08C41 = findLfsProfile(lfsProfiles[3].sha256);
  check(matched08C41 == &lfsProfiles[3] &&
            std::string(matched08C41->version) == "0.8C41" &&
            matched08C41->buttonCount == 0x28d9f4 &&
            matched08C41->buttonTable == 0x28da80 &&
            matched08C41->modal == 0x49d2fc &&
            matched08C41->exitFlag == 0x49de98 &&
            matched08C41->nativeTextDialog == 0x95fcb0 &&
            matched08C41->optionsWindow == 0x4922fc &&
            matched08C41->optionsRender == 0x111cb0 &&
            matched08C41->optionsRenderOperand == 0x111c22 &&
            matched08C41->optionsSelect == 0x112220 &&
            matched08C41->optionsSelectOperand == 0x111d0e &&
            matched08C41->windowClose == 0x129770 &&
            matched08C41->mainMenuCallback == 0x085010 &&
            matched08C41->raceMenuCallback == 0x08ebd0 &&
            matched08C41->autoClutchValue == 0x2815d0 &&
            matched08C41->paletteBlack == 0x43c394,
        "central build profile resolves all verified 0.8C41 RVAs");
  const auto *matched08C43 = findLfsProfile(lfsProfiles[4].sha256);
  check(matched08C43 == &lfsProfiles[4] &&
            std::string(matched08C43->version) == "0.8C43" &&
            matched08C43->buttonCount == 0x28da34 &&
            matched08C43->buttonTable == 0x28dac0 &&
            matched08C43->modal == 0x49d344 &&
            matched08C43->exitFlag == 0x49dee0 &&
            matched08C43->nativeTextDialog == 0x95fd00 &&
            matched08C43->optionsWindow == 0x492348 &&
            matched08C43->optionsRender == 0x111a60 &&
            matched08C43->optionsRenderOperand == 0x1119d2 &&
            matched08C43->optionsSelect == 0x111fd0 &&
            matched08C43->optionsSelectOperand == 0x111abe &&
            matched08C43->windowClose == 0x1295b0 &&
            matched08C43->windowAttachChild == 0x1294a0 &&
            matched08C43->mainMenuCallback == 0x085040 &&
            matched08C43->raceMenuCallback == 0x08ec00 &&
            matched08C43->autoClutchValue == 0x2815e4 &&
            matched08C43->paletteBlack == 0x43c3d8 &&
            matched08C43->garageViewerSlider == 0x0b37e0,
        "central build profile resolves all verified 0.8C43 RVAs");
  const auto *matched08C45 = findLfsProfile(lfsProfiles[5].sha256);
  check(matched08C45 == &lfsProfiles[5] &&
            std::string(matched08C45->version) == "0.8C45" &&
            matched08C45->buttonCount == 0x28ea34 &&
            matched08C45->buttonTable == 0x28eac0 &&
            matched08C45->modal == 0x49e34c &&
            matched08C45->exitFlag == 0x49eee8 &&
            matched08C45->nativeTextDialog == 0x960d10 &&
            matched08C45->optionsWindow == 0x493350 &&
            matched08C45->optionsRender == 0x111a60 &&
            matched08C45->optionsRenderOperand == 0x1119d2 &&
            matched08C45->optionsSelect == 0x111fd0 &&
            matched08C45->optionsSelectOperand == 0x111abe &&
            matched08C45->windowClose == 0x1295b0 &&
            matched08C45->windowAttachChild == 0x1294a0 &&
            matched08C45->mainMenuCallback == 0x085040 &&
            matched08C45->raceMenuCallback == 0x08ec00 &&
            matched08C45->autoClutchValue == 0x2825e4 &&
            matched08C45->paletteBlack == 0x43d3e0 &&
            matched08C45->modsSearchClearCallback == 0x04ca30 &&
            matched08C45->garageViewerSlider == 0x0b37e0,
        "central build profile resolves all verified 0.8C45 RVAs");
  const auto *matched08D = findLfsProfile(lfsProfiles[6].sha256);
  check(matched08D == &lfsProfiles[6] && std::string(matched08D->version) == "0.8D" &&
            matched08D->buttonCount == 0x28ea34 && matched08D->autoClutchValue == 0x2825e4 &&
            matched08D->modsListCallback == 0x0f4a80,
        "central build profile resolves verified 0.8D RVAs");
  auto wrongDigest = lfsProfiles[0].sha256;
  wrongDigest[0] ^= 0xff;
  check(findLfsProfile(wrongDigest) == nullptr,
        "unrecognized executable digest returns no profile");
  check(resolveProfileRva(lfsProfiles[0], nullptr) == 0,
        "null profile member resolves to zero");
  SettingsNavigation nav;
  check(nav.view == SettingsView::General && nav.currentRow() == 0 &&
            nav.rowCount() == 7 && nav.tabCount == 4,
        "settings navigation initializes cleanly on General tab");
  nav.moveVertical(-1);
  check(nav.currentRow() == 6, "General tab wraps upward to last row");
  nav.moveVertical(1);
  check(nav.currentRow() == 0, "General tab wraps downward to first row");
  nav.setRow(4);
  nav.switchTab(1);
  check(nav.view == SettingsView::Driving && nav.rowCount() == 8 && nav.currentRow() == 0,
        "switchTab moves from General to Driving");
  nav.moveVertical(-1);
  check(nav.currentRow() == 7, "Driving tab wraps upward across 8 rows");
  nav.switchTab(1);
  check(nav.view == SettingsView::Shortcuts && nav.rowCount() == 12 && nav.currentRow() == 0,
        "switchTab moves from Driving to Shortcuts");
  nav.setRow(9);
  nav.switchTab(1);
  check(nav.view == SettingsView::Bindings && nav.rowCount() == 8 && nav.currentRow() == 0,
        "switchTab moves from Shortcuts to Bindings");
  nav.switchTab(1);
  check(nav.view == SettingsView::General && nav.currentRow() == 4,
        "switchTab wraps back to General and remembers its row");
  nav.selectTab(SettingsView::Shortcuts);
  check(nav.currentRow() == 9, "selectTab remembers Shortcuts row");
  nav.switchTab(-1);
  check(nav.view == SettingsView::Driving && nav.currentRow() == 7,
        "switchTab(-1) steps backward to Driving with preserved row");
  nav.reset();
  check(nav.view == SettingsView::General && nav.currentRow() == 0,
        "reset returns SettingsNavigation to General row 0");

  int totalCatCount = 0;
  for (std::size_t c = 0; c < drivingShortcutCategories.size(); ++c) {
    check(drivingShortcutCategories[c].first == totalCatCount &&
              drivingShortcutCategories[c].count > 0,
          "driving shortcut categories are contiguous");
    totalCatCount += drivingShortcutCategories[c].count;
  }
  check(totalCatCount == int(drivingShortcuts.size()) && drivingShortcuts.size() == 38 &&
            drivingShortcutCategories.size() == 3,
        "driving shortcut catalog covers all 38 commands cleanly");
  for (int i = 0; i < int(drivingShortcuts.size()); ++i) {
    const auto &sc = drivingShortcuts[i];
    const std::string_view cmd = sc.command;
    check(sc.key && *sc.key && sc.label.turkish && sc.label.english &&
              sc.keyHint && *sc.keyHint &&
              (cmd.rfind("/press ", 0) == 0 || cmd.rfind("/shift ", 0) == 0 ||
               cmd.rfind("/ctrl ", 0) == 0 || cmd.rfind("/light ", 0) == 0),
          "driving shortcut has valid labels, key hint and LFS command");
    for (int j = i + 1; j < int(drivingShortcuts.size()); ++j)
      check(std::string_view(sc.key) != drivingShortcuts[j].key,
            "driving shortcut keys are unique");
  }
  DrivingShortcutSlots customSlots = defaultDrivingShortcutSlots;
  customSlots[0] = drivingShortcutNone;
  customSlots[7] = findDrivingShortcutByKey(L"enter_pits");
  const auto formattedSlots = formatDrivingShortcutSlots(customSlots);
  check(parseDrivingShortcutSlots(formattedSlots) == customSlots,
        "driving shortcut slots round-trip cleanly including off and race actions");
  const auto legacyParsed = parseDrivingShortcutSlots(
      L"head_toggle,msg_f1,ind_left,head_cycle,head_flash,head_beam,fog_front,fog_rear");
  check(parseDrivingShortcutSlots(L"bad,tokens") == defaultDrivingShortcutSlots &&
            legacyParsed[0] == 4 && legacyParsed[1] == drivingShortcutNone &&
            legacyParsed[2] == 0 && legacyParsed[3] == drivingShortcutNone &&
            legacyParsed[4] == shortcutIndexHeadFlash,
        "invalid records fall back while legacy removed shortcut keys turn Off gracefully");
  check(cycleDrivingShortcut(drivingShortcutNone, -1) == int(drivingShortcuts.size()) - 1 &&
            cycleDrivingShortcut(int(drivingShortcuts.size()) - 1, 1) == drivingShortcutNone &&
            cycleDrivingShortcut(0, 1) == 1,
        "cycleDrivingShortcut wraps smoothly across Off and all 22 actions");
  check(drivingShortcutsUseDirectDpad(DrivingShortcutMode::DirectDpad, defaultDrivingShortcutSlots) &&
            !drivingShortcutsUseDirectDpad(DrivingShortcutMode::ChordOnly, defaultDrivingShortcutSlots) &&
            !drivingShortcutsUseDirectDpad(DrivingShortcutMode::DirectDpad,
                                           {drivingShortcutNone, drivingShortcutNone,
                                            drivingShortcutNone, drivingShortcutNone,
                                            8, 5, 6, 7}),
        "direct D-pad POV filtering only triggers when bare D-pad slots are active");
  check(resolveDrivingShortcutTrigger(DrivingShortcutMode::DirectDpad, defaultDrivingShortcutSlots,
                                      false, 4u, 4u) == 0 && // Left -> ind_left
            resolveDrivingShortcutTrigger(DrivingShortcutMode::DirectDpad, defaultDrivingShortcutSlots,
                                          false, 8u, 8u) == 1 && // Right -> ind_right
            resolveDrivingShortcutTrigger(DrivingShortcutMode::DirectDpad, defaultDrivingShortcutSlots,
                                          false, 1u, 1u) == 4 && // Up -> head_toggle
            resolveDrivingShortcutTrigger(DrivingShortcutMode::DirectDpad, defaultDrivingShortcutSlots,
                                          false, 2u, 2u) == 2 && // Down -> ind_hazard
            resolveDrivingShortcutTrigger(DrivingShortcutMode::DirectDpad, defaultDrivingShortcutSlots,
                                          true, 1u, 1u) == shortcutIndexHeadFlash && // Chord+Up -> head_flash
            resolveDrivingShortcutTrigger(DrivingShortcutMode::DirectDpad, defaultDrivingShortcutSlots,
                                          true, 4u, 4u) == 6 &&  // Chord+Left -> fog_front
            resolveDrivingShortcutTrigger(DrivingShortcutMode::DirectDpad, defaultDrivingShortcutSlots,
                                          false, 5u, 1u) == drivingShortcutNone && // Diagonal ignored
            resolveDrivingShortcutTrigger(DrivingShortcutMode::ChordOnly, defaultDrivingShortcutSlots,
                                          false, 4u, 4u) == drivingShortcutNone &&
            resolveDrivingShortcutTrigger(DrivingShortcutMode::ChordOnly, defaultDrivingShortcutSlots,
                                          true, 2u, 2u) == 5 &&
            resolveDrivingShortcutTrigger(DrivingShortcutMode::Off, defaultDrivingShortcutSlots,
                                          true, 1u, 1u) == drivingShortcutNone,
        "driving shortcut resolver handles direct, chord, diagonal, chord-only and off modes");

  QuickHubState hub;
  check(hub.tab == 0 && hub.activeShortcutIndex() == quickHubFavorites[0],
        "QuickHubState starts on Favorites tab highlighting first favorite");
  hub.moveRow(-1);
  check(hub.activeShortcutIndex() == quickHubFavorites.back(),
        "Favorites tab wraps upward to last favorite shortcut");
  hub.moveRow(1);
  hub.switchTab(1);
  check(hub.tab == 1 && hub.activeShortcutIndex() == 0,
        "switching to Lights tab highlights first light shortcut");
  hub.moveRow(-1);
  check(hub.activeShortcutIndex() == shortcutIndexLightsOff,
        "Lights tab wraps upward to last light shortcut (lights_off)");
  hub.switchTab(1);
  check(hub.tab == 2 && hub.activeShortcutIndex() == 12,
        "View/HUD tab begins at first view shortcut");
  hub.switchTab(1);
  check(hub.tab == 3 && hub.activeShortcutIndex() == shortcutIndexPitLimiter,
        "Race tab begins at first race shortcut (pit_limiter)");
  hub.moveRow(-1);
  check(hub.activeShortcutIndex() == 37, "Race tab wraps upward to vote_end");
  hub.reset();
  check(hub.tab == 0 && hub.activeShortcutIndex() == quickHubFavorites[0],
        "reset returns hub to Favorites tab while preserving cursor positions");

  std::string offerVersion, offerHash;
  const std::string sampleHash(64, 'a');
  check(validUpdateVersion("0.5.1") && validUpdateVersion("0.5.1.1") &&
            validUpdateVersion("123456789.123456789.123456789.123456789") &&
            !validUpdateVersion("0.5.01") && !validUpdateVersion("0.5") &&
            !validUpdateVersion("0.5.1.1.1") && !validUpdateVersion(".0.5.1") &&
            !validUpdateVersion("0.5.1.") && !validUpdateVersion("0..5.1") &&
            !validUpdateVersion("1234567890.0.0.0"),
        "update version validator supports 3-part and 4-part versions strictly");
  check(parseUpdateOfferPayload("offer 0.5.1.1 " + sampleHash, offerVersion, offerHash) &&
            offerVersion == "0.5.1.1" && offerHash == sampleHash &&
            !parseUpdateOfferPayload("offer 0.5.1.1.1 " + sampleHash, offerVersion, offerHash) &&
            !parseUpdateOfferPayload("offer 0.5.1 " + std::string(64, 'A'), offerVersion, offerHash) &&
            !parseUpdateOfferPayload("current", offerVersion, offerHash),
        "update offer payload parser handles 4-part releases and rejects invalid hashes");
  check(lfsProfiles[0].exitFlag == 0x49ce38 && lfsProfiles[2].exitFlag == 0x49de2c,
        "verified LFS exit flags are recorded for 0.8C38 and 0.8C40");

  {
    using Fn = int (*)();
    Fn origState = reinterpret_cast<Fn>(0x1001);
    Fn origFormat = reinterpret_cast<Fn>(0x1002);
    Fn hookState = reinterpret_cast<Fn>(0x2001);
    Fn hookFormat = reinterpret_cast<Fn>(0x2002);
    Fn externalWrap = reinterpret_cast<Fn>(0x3001);
    void *table[2] = {reinterpret_cast<void *>(origState), reinterpret_cast<void *>(origFormat)};
    auto mockPatch = [](void **slot, void *val, void **old) -> bool {
      if (*slot != val) {
        *old = *slot;
        *slot = val;
      }
      return true;
    };
    Fn savedState = nullptr, savedFormat = nullptr;
    check(hookVtableSlot(table + 0, hookState, savedState, mockPatch) &&
              hookVtableSlot(table + 1, hookFormat, savedFormat, mockPatch) &&
              savedState == origState && savedFormat == origFormat &&
              table[0] == reinterpret_cast<void *>(hookState) &&
              table[1] == reinterpret_cast<void *>(hookFormat),
          "hookVtableSlot records original pointers and installs hooks cleanly");

    // Simulate another overlay/plugin wrapping slot[0] while slot[1] remains hooked.
    table[0] = reinterpret_cast<void *>(externalWrap);
    check(!hookVtableSlot(table + 0, hookState, savedState, mockPatch) &&
              !hookVtableSlot(table + 1, hookFormat, savedFormat, mockPatch) &&
              savedState == origState && savedFormat == origFormat &&
              table[0] == reinterpret_cast<void *>(externalWrap) &&
              table[1] == reinterpret_cast<void *>(hookFormat),
          "hookVtableSlot preserves saved originals when another module wraps a slot");

    Fn unrecorded = nullptr;
    check(!hookVtableSlot(table + 1, hookFormat, unrecorded, mockPatch) && unrecorded == nullptr,
          "hookVtableSlot refuses to store our own hook pointer as original");
  }

  {
    ParsedVersion v051, v0510, v0511, v082, v0100, badVer;
    check(parseComparableVersion("0.5.1", v051) &&
              parseComparableVersion("0.5.1.0", v0510) &&
              parseComparableVersion("0.5.1.1", v0511) &&
              parseComparableVersion("0.8.2", v082) &&
              parseComparableVersion("0.10.0", v0100) &&
              compareVersions(v051, v0510) == 0 &&
              compareVersions(v0511, v051) > 0 &&
              compareVersions(v082, v0100) < 0 &&
              !parseComparableVersion("0.5.01", badVer) &&
              !parseComparableVersion("0.5", badVer),
          "native version parser compares 3-part and 4-part SemVer consistently");
    check(allowedUpdateHost(L"API.GITHUB.COM") &&
              allowedUpdateHost(L"github.com") &&
              allowedUpdateHost(L"release-assets.githubusercontent.com") &&
              allowedUpdateHost(L"Objects.GitHubUserContent.com") &&
              !allowedUpdateHost(L"evil-github.com") &&
              !allowedUpdateHost(L"example.com") &&
              !allowedUpdateHost(L""),
          "update host allowlist accepts GitHub CDN hosts only");

    const std::string hexUpper = "0123456789ABCDEF" + std::string(48, 'B');
    const std::string hexLower = "0123456789abcdef" + std::string(48, 'b');
    const std::string validFeed = R"([
      {"tag_name":"v9.9.9","draft":true,"prerelease":false,"assets":[]},
      {"tag_name":"not-a-version","draft":false,"prerelease":false,"assets":[]},
      {"tag_name":"v0.8.1","draft":false,"prerelease":false,"assets":[]},
      {
        "tag_name":"v0.9.0",
        "draft":false,
        "prerelease":true,
        "body":"Line 1 \"quoted\" \\ \u00FC",
        "author":{"login":"bervictus","nested":{"k":[1,true,null]}},
        "assets":[
          {"name":"LfsPad-0.9.0-rfs-setup.exe","state":"uploaded","size":3000000,"digest":"sha256:)" + std::string(64, 'c') + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v0.9.0/LfsPad-0.9.0-rfs-setup.exe"},
          {"name":"LfsPad-0.9.0-rfs-win32.zip","state":"uploaded","size":1500000,"digest":"sha256:)" + hexUpper + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v0.9.0/LfsPad-0.9.0-rfs-win32.zip","uploader":{"id":1}}
        ]
      }
    ])";
    const auto offer = evaluateGitHubReleasesJson(validFeed, "0.8.2");
    check(offer.status == ReleaseCheckStatus::Offer &&
              offer.version == "0.9.0" && offer.hash == hexLower,
          "GitHub release parser skips drafts, selects highest version, and normalizes SHA-256");

    const std::string cleanFeed = R"([{
      "tag_name":"v1.0.0",
      "draft":false,
      "prerelease":false,
      "assets":[
        {"name":"LfsPad-1.0.0-setup.exe","state":"uploaded","size":3000000,"digest":"sha256:)" + std::string(64, 'c') + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v1.0.0/LfsPad-1.0.0-setup.exe"},
        {"name":"LfsPad-1.0.0-win32.zip","state":"uploaded","size":1500000,"digest":"sha256:)" + hexUpper + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v1.0.0/LfsPad-1.0.0-win32.zip"}
      ]
    }])";
    const auto cleanOffer = evaluateGitHubReleasesJson(cleanFeed, "0.13.1");
    check(cleanOffer.status == ReleaseCheckStatus::Offer &&
              cleanOffer.version == "1.0.0" && cleanOffer.hash == hexLower,
          "GitHub release parser accepts clean LfsPad-<version>-win32.zip asset names");

    const std::string mixedStableFeed = R"([
      {"tag_name":"v1.1.0","draft":false,"prerelease":true,"assets":[
        {"name":"LfsPad-1.1.0-win32.zip","state":"uploaded","size":1500000,"digest":"sha256:)" + hexUpper + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v1.1.0/LfsPad-1.1.0-win32.zip"}
      ]},
      {"tag_name":"v1.0.3","draft":false,"prerelease":false,"assets":[
        {"name":"LfsPad-1.0.3-win32.zip","state":"uploaded","size":1500000,"digest":"sha256:)" + std::string(64, 'e') + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v1.0.3/LfsPad-1.0.3-win32.zip"}
      ]}
    ])";
    const auto preOnlyFeed = R"([{"tag_name":"v1.1.0","draft":false,"prerelease":true,"assets":[
      {"name":"LfsPad-1.1.0-win32.zip","state":"uploaded","size":1500000,"digest":"sha256:)" + hexUpper + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v1.1.0/LfsPad-1.1.0-win32.zip"}
    ]}])";
    const auto stableChoice = evaluateGitHubReleasesJson(mixedStableFeed, "1.0.2");
    check(stableChoice.status == ReleaseCheckStatus::Offer &&
              stableChoice.version == "1.0.3" &&
              evaluateGitHubReleasesJson(preOnlyFeed, "1.0.2").status == ReleaseCheckStatus::Current &&
              evaluateGitHubReleasesJson(preOnlyFeed, "0.13.1").status == ReleaseCheckStatus::Offer,
          "stable 1.x builds ignore prereleases while 0.x can still upgrade through prereleases");

    const auto current = evaluateGitHubReleasesJson(validFeed, "0.9.0");
    check(current.status == ReleaseCheckStatus::Current &&
              evaluateGitHubReleasesJson("[]", "0.8.2").status == ReleaseCheckStatus::Current,
          "GitHub release parser reports Current when no newer published release exists");

    const std::string wrongUrl = R"([{"tag_name":"v0.9.0","draft":false,"prerelease":false,"assets":[
      {"name":"LfsPad-0.9.0-rfs-win32.zip","state":"uploaded","size":2000,"digest":"sha256:)" + std::string(64, 'a') + R"(","browser_download_url":"https://example.com/LfsPad-0.9.0-rfs-win32.zip"}
    ]}])";
    const std::string oversized = R"([{"tag_name":"v0.9.0","draft":false,"prerelease":false,"assets":[
      {"name":"LfsPad-0.9.0-rfs-win32.zip","state":"uploaded","size":26000000,"digest":"sha256:)" + std::string(64, 'a') + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v0.9.0/LfsPad-0.9.0-rfs-win32.zip"}
    ]}])";
    const std::string duplicateAsset = R"([{"tag_name":"v0.9.0","draft":false,"prerelease":false,"assets":[
      {"name":"LfsPad-0.9.0-rfs-win32.zip","state":"uploaded","size":2000,"digest":"sha256:)" + std::string(64, 'a') + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v0.9.0/LfsPad-0.9.0-rfs-win32.zip"},
      {"name":"LfsPad-0.9.0-rfs-win32.zip","state":"uploaded","size":2000,"digest":"sha256:)" + std::string(64, 'a') + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v0.9.0/LfsPad-0.9.0-rfs-win32.zip"}
    ]}])";
    const std::string nonUploaded = R"([{"tag_name":"v0.9.0","draft":false,"prerelease":false,"assets":[
      {"name":"LfsPad-0.9.0-rfs-win32.zip","state":"starter","size":2000,"digest":"sha256:)" + std::string(64, 'a') + R"(","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v0.9.0/LfsPad-0.9.0-rfs-win32.zip"}
    ]}])";
    const std::string badDigest = R"([{"tag_name":"v0.9.0","draft":false,"prerelease":false,"assets":[
      {"name":"LfsPad-0.9.0-rfs-win32.zip","state":"uploaded","size":2000,"digest":"sha256:xyz","browser_download_url":"https://github.com/bervictus/LfsPad/releases/download/v0.9.0/LfsPad-0.9.0-rfs-win32.zip"}
    ]}])";
    std::string deepJson(40, '[');
    deepJson += std::string(40, ']');
    check(evaluateGitHubReleasesJson(wrongUrl, "0.8.2").status == ReleaseCheckStatus::Error &&
              evaluateGitHubReleasesJson(oversized, "0.8.2").status == ReleaseCheckStatus::Error &&
              evaluateGitHubReleasesJson(duplicateAsset, "0.8.2").status == ReleaseCheckStatus::Error &&
              evaluateGitHubReleasesJson(nonUploaded, "0.8.2").status == ReleaseCheckStatus::Error &&
              evaluateGitHubReleasesJson(badDigest, "0.8.2").status == ReleaseCheckStatus::Error &&
              evaluateGitHubReleasesJson("{", "0.8.2").status == ReleaseCheckStatus::Error &&
              evaluateGitHubReleasesJson(deepJson, "0.8.2").status == ReleaseCheckStatus::Error,
          "GitHub release parser rejects wrong URLs, oversized/duplicate/unready assets, bad digests, and malformed JSON");
  }

  // v0.10.0 driving & feel features: motor floor, rumble modes, brake lockup,
  // car detection/wheelbase, Drift assist, car-aware profiles, steering deadzone.
  {
    std::array<char, 280> outSim{};
    std::memcpy(outSim.data(), "LFST", 4);
    auto putF = [&](int off, float val) { std::memcpy(outSim.data() + off, &val, sizeof(val)); };
    putF(40, 22.f);  // velocity[1]
    putF(72, 0.2f);  // throttle
    putF(76, 0.85f); // brake
    putF(80, 0.f);   // steeringAngle
    putF(88, 0.45f); // handbrake
    putF(96, 300.f); // engineSpeed
    outSim[92] = 3;
    RumbleSample brakeSample;
    check(decodeOutSim(outSim.data(), outSim.size(), brakeSample) &&
              std::abs(brakeSample.brake - 0.85f) < 1e-5f &&
              std::abs(brakeSample.handbrake - 0.45f) < 1e-5f,
          "decodeOutSim decodes brake and handbrake inputs");
    putF(76, INFINITY);
    check(!decodeOutSim(outSim.data(), outSim.size(), brakeSample),
          "decodeOutSim rejects non-finite brake input");

    const auto deadband = motorLevels(0.03f, 0.05f, 100);
    const auto scaledDeadband = motorLevels(0.06f, 0.10f, 50);
    check(deadband.left == 0 && deadband.right > 0 &&
              scaledDeadband.left == 0 && scaledDeadband.right > 0,
          "motorLevels snaps sub-floor motor levels below 4% to zero");

    RumbleSample cruise;
    cruise.time = 100;
    cruise.velocity = {0.f, 25.f, 0.f};
    cruise.engineSpeed = 700.f;
    cruise.throttle = 1.0f;
    cruise.gear = 3;
    cruise.hasWheels = true;
    for (auto &w : cruise.wheels) {
      w.touching = true;
      w.slip = 10;
    }
    DrivingRumble gripMode, balMode, fullMode;
    const auto gripLevels = gripMode.update(cruise, 100, 100, 100, RumbleMode::GripAndBrake);
    const auto balLevels = balMode.update(cruise, 100, 100, 100, RumbleMode::Balanced);
    const auto fullLevels = fullMode.update(cruise, 100, 100, 100, RumbleMode::Full);
    check(gripLevels.left == 0 && gripLevels.right == 0 &&
              fullLevels.left > balLevels.left && fullLevels.right > balLevels.right,
          "GripAndBrake mutes steady engine hum while Full boosts rumble above Balanced");

    RumbleSample lockSample = cruise;
    lockSample.time = 120;
    lockSample.throttle = 0.f;
    lockSample.brake = 0.90f;
    lockSample.wheels[2].slip = lockSample.wheels[3].slip = 210; // Front wheels locking
    const auto lockLevels = gripMode.update(lockSample, 120, 120, 100, RumbleMode::GripAndBrake);
    check(gripMode.lockup > 0.7f && lockLevels.left > 0 && lockLevels.right > 0,
          "front brake lockup triggers dedicated ABS tactile rumble in GripAndBrake mode");

    check(shapeDrivingMotor(0.03f) == 0.f &&
              shapeDrivingMotor(std::numeric_limits<float>::quiet_NaN()) == 0.f &&
              shapeDrivingMotor(0.08f) > 0.25f &&
              shapeDrivingMotor(0.50f) > shapeDrivingMotor(0.08f) &&
              shapeDrivingMotor(1.0f) == 1.f,
          "shapeDrivingMotor boosts light driving rumble past ERM spin-up floor monotonically");
    const auto cruiseDefault = balMode.update(cruise, 100, 100, 50, RumbleMode::Balanced);
    DrivingRumble inSimMode;
    const auto inSimDefault = inSimMode.update(fallback, 140, 145, 50, RumbleMode::Balanced);
    RumbleSample idleSample = cruise;
    idleSample.velocity = {};
    idleSample.engineSpeed = 70.f;
    idleSample.throttle = 0.f;
    DrivingRumble idleMode;
    const auto idleDefault = idleMode.update(idleSample, 150, 150, 50, RumbleMode::Balanced);
    check(cruiseDefault.left >= 10000 && cruiseDefault.right >= 7000 &&
              inSimDefault.left >= 10000 && inSimDefault.right >= 7000 &&
              idleDefault.left == 0 && idleDefault.right == 0,
          "50% driving strength delivers tactile OutSim/InSim rumble while idle stays silent");
    RumbleSample frontLockSample = cruise;
    frontLockSample.throttle = 0.f;
    frontLockSample.brake = 1.f;
    frontLockSample.wheels[0].slip = 0;
    frontLockSample.wheels[1].slip = 0;
    frontLockSample.wheels[2].slip = 220;
    frontLockSample.wheels[3].slip = 220;
    DrivingRumble frontLockRumble;
    frontLockRumble.update(frontLockSample, 160, 160, 100, RumbleMode::Balanced);
    const auto frontLockTrig =
        computeTriggerHaptics(frontLockRumble.lockup, frontLockRumble.rearSlipLevel, 100);
    check(frontLockRumble.lockup > 0.1f && frontLockRumble.rearSlipLevel == 0.f &&
              frontLockTrig.left > 0 && frontLockTrig.right == 0,
          "front brake lockup drives left trigger without vibrating right throttle trigger");
    const MotorLevels steadyMotor{12000, 8000};
    check(!rumbleWriteDue(true, steadyMotor, {12300, 7900}, 20) &&
              rumbleWriteDue(true, steadyMotor, {12600, 8000}, 20) &&
              rumbleWriteDue(true, {0, 0}, {100, 0}, 20) &&
              rumbleWriteDue(true, {100, 0}, {0, 0}, 20) &&
              rumbleWriteDue(true, steadyMotor, {12300, 7900}, 100),
          "rumbleWriteDue filters sub-deadband noise while sending spin-up, stop, and periodic refreshes");

    const unsigned char cnameXfg[4]{'X', 'F', 'G', 0};
    const unsigned char cnameBf1[4]{'B', 'F', '1', 0};
    const unsigned char cnameMod[4]{0xC3, 0xB2, 0xA1, 0x01};
    const unsigned char cnameEmpty[4]{0, 0, 0, 0};
    check(decodeCarCode(cnameXfg) == "XFG" &&
              decodeCarCode(cnameBf1) == "BF1" &&
              decodeCarCode(cnameMod) == "A1B2C3" &&
              decodeCarCode(cnameEmpty).empty() &&
              carWheelbase("MRT") == 1.54 &&
              carWheelbase("BF1") == 3.12 &&
              carWheelbase("A1B2C3") == defaultCarWheelbase,
          "decodeCarCode and carWheelbase resolve official cars, mod IDs, and fallbacks");

    RumbleSample driftCar;
    driftCar.gear = 2;
    driftCar.hasWheels = true;
    for (auto &w : driftCar.wheels)
      w.touching = true;
    driftCar.velocity = {0.f, 55.6f, 0.f};
    SteeringHelpState driftAssist;
    driftAssist.polarity = 1;
    SteeringResponse driftCruise;
    for (int f = 0; f < 30; ++f)
      driftCruise = driftAssist.update(SteeringHelp::Drift, SteeringCurve::Linear, driftCar, true, 0., .02);
    check(driftCruise.limit >= 420 && driftCruise.limit <= fullSteering,
          "Drift mode retains generous steering lock at speed");

    // 60 deg slide angle (~1.05 rad): Drift stays strongly supportive while Balanced fades earlier.
    driftCar.velocity = {17.3f, 10.0f, 0.f}; // atan2(17.3, 10) ~= 1.047 rad
    driftCar.yawRate = -0.35f;
    driftCar.wheels[0].slip = driftCar.wheels[1].slip = 240;
    driftCar.wheels[0].tanSlipAngle = driftCar.wheels[1].tanSlipAngle = 0.35f;
    SteeringHelpState balSlide;
    balSlide.polarity = 1;
    SteeringResponse driftSlideResp, balSlideResp;
    for (int f = 0; f < 40; ++f) {
      driftSlideResp = driftAssist.update(SteeringHelp::Drift, SteeringCurve::Linear, driftCar, true, 0., .02);
      balSlideResp = balSlide.update(SteeringHelp::Balanced, SteeringCurve::Linear, driftCar, true, 0., .02);
    }
    check(driftSlideResp.correction > balSlideResp.correction && driftSlideResp.correction <= 500,
          "Drift mode sustains stronger bounded countersteer through deep drift angles");

    RumbleSample speedCar;
    speedCar.velocity = {0.f, 20.f, 0.f};
    SteeringHelpState mrtAssist, bf1Assist;
    SteeringResponse mrtResp, bf1Resp;
    for (int f = 0; f < 40; ++f) {
      mrtResp = mrtAssist.update(SteeringHelp::Balanced, SteeringCurve::Linear, speedCar, true, 0., .02, 0., carWheelbase("MRT"));
      bf1Resp = bf1Assist.update(SteeringHelp::Balanced, SteeringCurve::Linear, speedCar, true, 0., .02, 0., carWheelbase("BF1"));
    }
    check(targetWheelAngle(20., 16., false, carWheelbase("MRT")) <
              targetWheelAngle(20., 16., false, carWheelbase("BF1")) &&
              mrtResp.limit < bf1Resp.limit,
          "real car wheelbase scales Ackermann steering angle between MRT and BF1");

    const SteeringResponse dzOnly{SteeringCurve::Linear, fullSteering, 0, 0, 100};
    check(dzOnly.active() &&
              curvedSteering(0, -1000, 1000, dzOnly) == 0 &&
              curvedSteering(100, -1000, 1000, dzOnly) == 0 &&
              curvedSteering(-100, -1000, 1000, dzOnly) == 0 &&
              curvedSteering(550, -1000, 1000, dzOnly) == 500 &&
              curvedSteering(1000, -1000, 1000, dzOnly) == 1000 &&
              curvedSteering(-1000, -1000, 1000, dzOnly) == -1000,
          "steering deadzone zeroes small noise cleanly and rescales full lock linearly");
    const auto dzX = steeringDeadzoneRequest(80, true, 0);
    const auto dzNative = steeringDeadzoneRequest(120, false, 0x0ce6054c);
    check(requestedSteeringDeadzone(dzX, true, 0) == 80 &&
              requestedSteeringDeadzone(dzX, false, 0x0ce6054c) == 0 &&
              requestedSteeringDeadzone(dzNative, false, 0x0ce6054c) == 120 &&
              requestedSteeringDeadzone(dzNative, false, 0x05c4054c) == 0 &&
              steeringDeadzoneRequest(0, true, 0) == 0,
          "steeringDeadzoneRequest isolates XInput and VID/PID native controllers");
  }

  // Package 2: AoB PE32 scanner + InputSettings equality (unsaved guard).
  {
    std::vector<unsigned char> pe(0x8000, 0xCC);
    auto put16 = [&](std::size_t off, std::uint16_t v) { std::memcpy(pe.data() + off, &v, 2); };
    auto put32 = [&](std::size_t off, std::uint32_t v) { std::memcpy(pe.data() + off, &v, 4); };
    auto putRel32 = [&](std::size_t instrRva, std::size_t dispOff, std::size_t targetRva) {
      const std::int32_t rel = std::int32_t(std::int64_t(targetRva) - std::int64_t(instrRva + 5));
      std::memcpy(pe.data() + dispOff, &rel, 4);
    };
    const std::uint32_t baseVa = 0x400000;
    put16(0x00, 0x5A4D);     // MZ
    put32(0x3C, 0x80);       // e_lfanew
    put32(0x80, 0x00004550); // PE\0\0
    put16(0x84, 0x014C);     // x86
    put16(0x86, 2);          // 2 sections
    put16(0x94, 0xE0);       // SizeOfOptionalHeader
    put16(0x98, 0x010B);     // PE32
    put32(0x98 + 28, baseVa);
    put32(0x98 + 56, std::uint32_t(pe.size()));
    const std::size_t sec0 = 0x98 + 0xE0;
    std::memcpy(pe.data() + sec0, ".text\0\0\0", 8);
    put32(sec0 + 8, 0x2000);
    put32(sec0 + 12, 0x1000);
    put32(sec0 + 16, 0x2000);
    put32(sec0 + 20, 0x1000);
    const std::size_t sec1 = sec0 + 40;
    std::memcpy(pe.data() + sec1, ".data\0\0\0", 8);
    put32(sec1 + 8, 0x4000);
    put32(sec1 + 12, 0x3000);
    put32(sec1 + 16, 0x4000);
    put32(sec1 + 20, 0x3000);

    const std::size_t optionsRender = 0x1200;
    const std::size_t optionsSelect = 0x1500;
    const std::size_t buttonAdd = 0x1600;
    const std::size_t openOptions = 0x1700;
    const std::size_t windowKeySite = 0x1800;
    const std::size_t exitSite = 0x1900;
    const std::size_t optionsNativeSelect = 0x1A00;
    const std::size_t windowClose = 0x1B00;
    const std::size_t windowAttachChild = 0x1C00;
    const std::size_t buttonRegister = 0x1D00;
    const std::size_t windowMouse = 0x1E00;
    const std::size_t windowKey = 0x1F00;
    const std::size_t raceMenuSite = 0x2000;
    const std::size_t mainMenuSite = 0x2100;
    const std::size_t raceHelper = 0x2200;

    const std::size_t selectedColour = 0x30F4;
    const std::size_t paletteBlack = selectedColour - 4;
    const std::size_t paletteNormal = selectedColour + 0x50;
    const std::size_t paletteHeader = paletteNormal - 8;
    const std::size_t optionsRoot = 0x3200;
    const std::size_t optionsWindow = optionsRoot + 4;
    const std::size_t optionsSelected = 0x3210;
    const std::size_t optionsDisplayed = 0x3214;
    const std::size_t buttonCount = 0x3220;
    const std::size_t buttonTable = 0x3230;
    const std::size_t modal = 0x3240;
    const std::size_t exitFlag = 0x3244;
    const std::size_t raceFlag = 0x3248;
    const std::size_t mainData1 = 0x324C;
    const std::size_t mainData2 = 0x3250;

    // Anchor 1: optionsRender
    const unsigned char renderPrologue[] = {
        0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x08, 0x80, 0x7E, 0x08, 0x00, 0x74, 0x1C, 0x8B,
        0xCE, 0xE8, 0,    0,    0,    0,    0x8B, 0x46, 0x04, 0x85, 0xC0, 0x75, 0x59, 0x39,
        0x46, 0x24, 0x75, 0x3B, 0x56, 0xE8, 0,    0,    0,    0,    0x83, 0xC4, 0x04};
    std::memcpy(pe.data() + optionsRender, renderPrologue, sizeof(renderPrologue));
    putRel32(optionsRender + 0x21, optionsRender + 0x22, windowClose);
    const unsigned char dispChunk[] = {0xA1, 0, 0, 0, 0, 0xC7, 0x05, 0, 0, 0, 0, 0, 0, 0, 0};
    std::memcpy(pe.data() + optionsRender + 0x29, dispChunk, sizeof(dispChunk));
    put32(optionsRender + 0x29 + 7, baseVa + optionsDisplayed);
    const unsigned char rootChunk[] = {
        0xC7, 0x05, 0, 0, 0, 0, 0, 0, 0, 0, 0x33, 0xC0, 0x5E, 0x5D, 0xC3, 0x8B, 0xCE, 0xE8, 0, 0, 0, 0};
    std::memcpy(pe.data() + optionsRender + 0x4C, rootChunk, sizeof(rootChunk));
    put32(optionsRender + 0x4C + 2, baseVa + optionsRoot);
    const std::size_t optionsSelectOperand = optionsRender + 0x4C + 18;
    putRel32(optionsRender + 0x4C + 17, optionsSelectOperand, optionsSelect);
    const unsigned char catChunk[] = {
        0x68, 0, 0, 0, 0, 0xBF, 0, 0, 0, 0, 0xBB, 0, 0, 0, 0, 0x8B,
        0xC7, 0x0F, 0x45, 0xC3, 0x50, 0x6A, 0x04, 0x6A, 0x00, 0x6A, 0x00, 0xFF, 0x35, 0, 0, 0,
        0, 0x51, 0x8B, 0xCE, 0xC7, 0x04, 0x24, 0x66, 0x66, 0x26, 0xBF, 0xE8, 0, 0, 0, 0};
    const std::size_t catOff = optionsRender + 0x90;
    std::memcpy(pe.data() + catOff, catChunk, sizeof(catChunk));
    put32(catOff + 1, baseVa + optionsNativeSelect);
    put32(catOff + 6, baseVa + selectedColour);
    put32(catOff + 11, baseVa + paletteNormal);
    putRel32(catOff + 43, catOff + 44, buttonAdd);

    // optionsSelect
    const unsigned char selPrefix[] = {
        0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x24, 0xA3, 0, 0, 0, 0, 0xA3,
        0,    0,    0,    0,    0x8B, 0x46, 0x24, 0x48, 0x83, 0xF8, 0x08, 0x0F, 0x87};
    std::memcpy(pe.data() + optionsSelect, selPrefix, sizeof(selPrefix));
    put32(optionsSelect + 7, baseVa + optionsSelected);
    put32(optionsSelect + 12, baseVa + optionsDisplayed);
    const unsigned char attachChunk[] = {0x8B, 0xD0, 0x8B, 0xCE, 0xE8, 0, 0, 0, 0};
    std::memcpy(pe.data() + optionsSelect + 0x24, attachChunk, sizeof(attachChunk));
    putRel32(optionsSelect + 0x24 + 4, optionsSelect + 0x24 + 5, windowAttachChild);

    // buttonAdd
    const unsigned char addPrefix[] = {
        0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x51, 0xA1, 0, 0, 0, 0, 0x56,
        0x8B, 0xF1, 0x3D, 0x00, 0x04, 0x00, 0x00, 0x74, 0x74, 0xF3, 0x0F, 0x10, 0x45,
        0x08, 0x6B, 0xC8, 0x34, 0x8B, 0x45, 0x0C, 0x81, 0xC1, 0, 0, 0, 0};
    std::memcpy(pe.data() + buttonAdd, addPrefix, sizeof(addPrefix));
    put32(buttonAdd + 8, baseVa + buttonCount);
    put32(buttonAdd + 35, baseVa + buttonTable);
    const unsigned char regChunk[] = {0xFF, 0x05, 0, 0, 0, 0, 0xE8, 0, 0, 0, 0};
    std::memcpy(pe.data() + buttonAdd + 0x60, regChunk, sizeof(regChunk));
    put32(buttonAdd + 0x60 + 2, baseVa + buttonCount);
    putRel32(buttonAdd + 0x60 + 6, buttonAdd + 0x60 + 7, buttonRegister);

    // Anchor 2: openOptions
    const unsigned char openChunk[] = {
        0x51, 0x68, 0, 0, 0, 0, 0x68, 0, 0, 0, 0, 0x8B, 0xD1, 0xB9, 0, 0,
        0,    0,    0x68, 0, 0, 0, 0, 0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x14};
    std::memcpy(pe.data() + openOptions, openChunk, sizeof(openChunk));
    put32(openOptions + 2, baseVa + windowMouse);
    put32(openOptions + 14, baseVa + optionsWindow);
    const std::size_t optionsRenderOperand = openOptions + 19;
    put32(optionsRenderOperand, baseVa + optionsRender);

    // Anchor 3: windowKey + modal
    const unsigned char keyChunk[] = {
        0x68, 0, 0, 0, 0, 0x68, 0, 0, 0, 0, 0x0F, 0x11, 0x07, 0x68, 0, 0,
        0,    0, 0x8B, 0xCF, 0x0F, 0x11, 0x47, 0x10, 0xE8, 0, 0, 0, 0, 0x83, 0xC4, 0x14,
        0x89, 0x3D, 0, 0, 0, 0};
    std::memcpy(pe.data() + windowKeySite, keyChunk, sizeof(keyChunk));
    put32(windowKeySite + 1, baseVa + windowMouse);
    put32(windowKeySite + 6, baseVa + windowKey);
    put32(windowKeySite + 34, baseVa + modal);

    // Anchor 4: exitFlag
    const unsigned char exitChunk[] = {
        0x83, 0x7F, 0x04, 0x00, 0x0F, 0x85, 0x17, 0x0C, 0x00, 0x00, 0x83, 0x3D,
        0,    0,    0,    0,    0x00, 0x74, 0x09, 0x57, 0xE8, 0,    0,    0,    0};
    std::memcpy(pe.data() + exitSite, exitChunk, sizeof(exitChunk));
    put32(exitSite + 12, baseVa + exitFlag);
    putRel32(exitSite + 20, exitSite + 21, windowClose);

    // Anchor 5: raceMenuCallback
    const unsigned char raceChunk[] = {
        0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x56,
        0x0F, 0xB6, 0x35, 0,    0,    0,    0,    0xC6, 0x05, 0,
        0,    0,    0,    0x00, 0xE8, 0,    0,    0,    0,    0x8B,
        0x4D, 0x10, 0x49, 0x83, 0xF9, 0x0D, 0x0F, 0x87, 0x95, 0x01,
        0x00, 0x00, 0xFF, 0x24, 0x8D, 0,    0,    0,    0};
    std::memcpy(pe.data() + raceMenuSite, raceChunk, sizeof(raceChunk));
    put32(raceMenuSite + 13, baseVa + raceFlag);
    put32(raceMenuSite + 19, baseVa + raceFlag);
    putRel32(raceMenuSite + 24, raceMenuSite + 25, raceHelper);

    // Anchor 6: mainMenuCallback
    const unsigned char mainChunk[] = {
        0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x51, 0x8B, 0x45, 0x10,
        0x48, 0xC7, 0x05, 0,    0,    0,    0,    0x10, 0x00, 0x00,
        0x00, 0xC7, 0x05, 0,    0,    0,    0,    0x0C, 0x00, 0x00,
        0x00, 0x56, 0x83, 0xF8, 0x07, 0x0F, 0x87, 0x4C, 0x01, 0x00,
        0x00, 0xFF, 0x24, 0x85, 0,    0,    0,    0};
    std::memcpy(pe.data() + mainMenuSite, mainChunk, sizeof(mainChunk));
    put32(mainMenuSite + 13, baseVa + mainData1);
    put32(mainMenuSite + 23, baseVa + mainData2);

    // 24 optional screen, list, controls, text-dialog, and garage anchors.
    const std::size_t modsListSite = 0x2300;
    const std::size_t replaysListSite = 0x2340;
    const std::size_t serversListSite = 0x2380;
    const std::size_t controlsTabSite = 0x23D0;
    const std::size_t controlsAssignSite = 0x2400;
    const std::size_t nativeTextSite = 0x2440;
    const std::size_t nativeTextDialog = 0x3300;
    const std::size_t modsSearchClearSite = 0x2460;
    const std::size_t garageOkSite = 0x24A0;
    const std::size_t garageTabTarget = 0x24D0;
    const std::size_t garageTabSite = 0x24E0;
    const std::size_t garageViewerSite = 0x2520;
    const std::size_t garageViewerLightTarget = 0x2560;
    const std::size_t garageViewerLightSite = 0x2570;
    const std::size_t garageViewerLodTarget = 0x25A0;
    const std::size_t garageViewerLodSite = 0x25B0;
    const std::size_t garageViewerSliderTarget = 0x25E0;
    const std::size_t garageViewerSliderSite = 0x25F0;
    const std::size_t garageSetup1Site = 0x2620;
    const std::size_t garageSetup2Target = 0x2660;
    const std::size_t garageSetup2Site = 0x2670;
    const std::size_t garagePresetSite = 0x26F0;
    const std::size_t garageColourTarget = 0x2700;
    const std::size_t garageColourSite = 0x2710;
    const std::size_t garageColourSlider1Target = 0x2780;
    const std::size_t garageColourSlider1Site = 0x2790;
    const std::size_t garageColourSlider2Target = 0x27B0;
    const std::size_t garageColourSlider2Site = 0x27C0;
    const std::size_t garageSkinPrefixTarget = 0x27F0;
    const std::size_t garageSkinPrefixSite = 0x2800;
    const std::size_t garageSkinsOpenTarget = 0x2820;
    const std::size_t garageSkinsOpenSite = 0x2830;
    const std::size_t garageSkinsModalSite = 0x2860;
    const std::size_t garageSkinsRowSite = 0x2890;
    const std::size_t autoClutchTarget = 0x28B0;
    const std::size_t autoClutchSite = 0x28C0;

    auto writeBytes = [&](std::size_t off, std::initializer_list<unsigned char> bytes) {
      std::copy(bytes.begin(), bytes.end(), pe.data() + off);
    };
    writeBytes(modsListSite, {
        0x55, 0x8B, 0xEC, 0xA1, 0, 0, 0, 0, 0x85, 0xC0, 0x74, 0x4D, 0x8B, 0x4D,
        0x10, 0x3B, 0x0D, 0, 0, 0, 0, 0x7D, 0x42, 0x56, 0x69, 0xF1, 0xC4, 0x00,
        0x00, 0x00, 0x03, 0xF0, 0x80, 0x7E, 0x03, 0x00, 0x75, 0x32, 0x8D, 0x4E, 0x04});
    writeBytes(replaysListSite, {
        0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x81, 0xEC, 0xB4, 0x00, 0x00,
        0x00, 0x53, 0x8B, 0x5D, 0x10, 0x56, 0x57, 0x8B, 0x7D, 0x08, 0x39,
        0x5F, 0x3C, 0x75, 0x14, 0x6A, 0x00, 0x6A, 0x00, 0x57, 0xE8});
    writeBytes(serversListSite, {
        0x55, 0x8B, 0xEC, 0x53, 0x8B, 0x5D, 0x08, 0x57, 0x80, 0x7B, 0x34, 0x00, 0x74, 0x21,
        0xE8, 0, 0, 0, 0, 0x8B, 0xCB, 0xE8, 0, 0, 0, 0, 0x33, 0xD2,
        0x6A, 0x02, 0x6A, 0x00, 0x8D, 0x4A, 0x60, 0xE8, 0, 0, 0, 0, 0x83, 0xC4,
        0x08, 0xC6, 0x43, 0x34, 0x00, 0x69, 0x7D, 0x10, 0x94, 0x00, 0x00, 0x00});
    writeBytes(controlsTabSite, {
        0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x10, 0xA3, 0, 0, 0, 0, 0x8B,
        0x45, 0x08, 0xC7, 0x40, 0x34, 0xFF, 0xFF, 0xFF, 0xFF, 0x5D, 0xC3});
    writeBytes(controlsAssignSite, {
        0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x33, 0xD2, 0x8B, 0x45, 0x10, 0x89, 0x41,
        0x2C, 0x66, 0x90, 0x80, 0xBA, 0, 0, 0, 0, 0x00, 0x0F, 0x95, 0xC0,
        0x88, 0x44, 0x11, 0x3C, 0x42, 0x81, 0xFA, 0xA0, 0x05, 0x00, 0x00});
    writeBytes(nativeTextSite, {
        0x0F, 0x45, 0xC8, 0xC7, 0x05, 0, 0, 0, 0, 0, 0, 0, 0, 0x89, 0x0D});
    put32(nativeTextSite + 5, baseVa + modal);
    put32(nativeTextSite + 9, baseVa + nativeTextDialog);
    writeBytes(modsSearchClearSite, {
        0x55, 0x8B, 0xEC, 0x51, 0x83, 0x7D, 0x10, 0x01, 0xB9, 0, 0, 0, 0, 0xB8, 0,
        0, 0, 0, 0x0F, 0x45, 0xC1, 0xC6, 0x00, 0x00, 0xE8, 0, 0, 0, 0, 0xE8,
        0, 0, 0, 0, 0x8B, 0x4D, 0x08, 0x0F, 0xB6, 0x41, 0x3C, 0x39, 0x45, 0x10});
    writeBytes(garageOkSite, {
        0x55, 0x8B, 0xEC, 0x51, 0x8B, 0x0D, 0, 0, 0, 0, 0x8B, 0xC1, 0x2B, 0x05,
        0, 0, 0, 0, 0x56, 0x57, 0x3D, 0xE8, 0x03, 0x00, 0x00, 0x0F, 0x82});
    writeBytes(garageTabSite, {
        0xB8, 0, 0, 0, 0, 0xBA, 0, 0, 0, 0,
        0x83, 0xFF, 0x08, 0x75, 0x04, 0x85, 0xC9, 0x75, 0x7D, 0x3B, 0x3D, 0,
        0, 0, 0, 0x0F, 0x28, 0xC2, 0x68, 0, 0, 0, 0, 0x0F, 0x45, 0xC2});
    put32(garageTabSite + 1, baseVa + selectedColour);
    put32(garageTabSite + 6, baseVa + paletteBlack);
    put32(garageTabSite + 29, baseVa + garageTabTarget);
    writeBytes(garageViewerSite, {
        0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x20, 0x53, 0x8B, 0x1D, 0, 0, 0, 0, 0x56, 0x57,
        0x85, 0xDB, 0x74, 0x08, 0x8D, 0xBB, 0x94, 0x02, 0x00, 0x00, 0xEB, 0x02, 0x33, 0xFF, 0x83,
        0x7D, 0x10, 0x00, 0x8B, 0x75, 0x08, 0xC6, 0x86, 0x42, 0x02, 0x00, 0x00, 0x00, 0x0F, 0x84});
    writeBytes(garageViewerLightSite, {
        0x3B, 0x3D, 0, 0, 0, 0, 0xF3, 0x0F, 0x58, 0xD1, 0x68, 0, 0, 0, 0,
        0xB8, 0, 0, 0, 0, 0x8B, 0xD7, 0x0F, 0x45, 0xC3});
    put32(garageViewerLightSite + 11, baseVa + garageViewerLightTarget);
    put32(garageViewerLightSite + 16, baseVa + selectedColour);
    writeBytes(garageViewerLodSite, {
        0x0F, 0xB6, 0x86, 0x44, 0x02, 0x00, 0x00, 0x8D, 0x57, 0x01, 0x68, 0,
        0, 0, 0, 0x3B, 0xF8, 0xB9, 0, 0, 0, 0,
        0xB8, 0, 0, 0, 0, 0x0F, 0x45, 0xC8});
    put32(garageViewerLodSite + 11, baseVa + garageViewerLodTarget);
    put32(garageViewerLodSite + 18, baseVa + selectedColour);
    put32(garageViewerLodSite + 23, baseVa + paletteBlack);
    writeBytes(garageViewerSliderSite, {
        0x68, 0, 0, 0, 0, 0x6A, 0x02, 0xF3, 0x0F, 0x10, 0x40, 0x18, 0x0F, 0x28,
        0xD9, 0xF3, 0x0F, 0x59, 0x05, 0, 0, 0, 0, 0x68, 0x80, 0x00, 0x00, 0x00});
    put32(garageViewerSliderSite + 1, baseVa + garageViewerSliderTarget);
    writeBytes(garageSetup1Site, {
        0x55, 0x8B, 0xEC, 0x51, 0x8B, 0x4D, 0x10, 0x33, 0xD2, 0xE8, 0, 0, 0, 0, 0x59, 0x5D,
        0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
        0x55, 0x8B, 0xEC, 0x51, 0x8B, 0x4D, 0x08, 0x56, 0x69, 0x75, 0x10, 0x84, 0x00, 0x00, 0x00});
    writeBytes(garageSetup2Site, {
        0xBA, 0, 0, 0, 0, 0x81, 0xC1, 0, 0, 0, 0,
        0x85, 0xF6, 0xF3, 0x0F, 0x11, 0x41, 0x04, 0xF3, 0x0F, 0x58, 0xC2, 0x89, 0x41, 0x14,
        0xB8, 0, 0, 0, 0, 0x0F, 0x44, 0xC2, 0xC7, 0x01, 0x00, 0x00, 0x40,
        0x3F, 0xF3, 0x0F, 0x11, 0x49, 0x08, 0x89, 0x59, 0x10, 0xF3, 0x0F, 0x11, 0x41, 0x0C,
        0xC7, 0x41, 0x18, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x41, 0x1C, 0x00, 0x00, 0x00, 0x00,
        0xC7, 0x41, 0x20, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x41, 0x24, 0x00, 0x00, 0x00, 0x00,
        0x89, 0x41, 0x28, 0x89, 0x79, 0x2C, 0xC7, 0x41, 0x30, 0, 0, 0, 0, 0xFF,
        0x05, 0, 0, 0, 0, 0xE8});
    put32(garageSetup2Site + 1, baseVa + paletteBlack);
    put32(garageSetup2Site + 7, baseVa + buttonTable);
    put32(garageSetup2Site + 26, baseVa + selectedColour);
    put32(garageSetup2Site + 89, baseVa + garageSetup2Target);
    put32(garageSetup2Site + 95, baseVa + buttonCount);
    writeBytes(garagePresetSite, {
        0x55, 0x8B, 0xEC, 0x33, 0xD2, 0x8B, 0x4D, 0x10, 0x5D, 0xE9});
    writeBytes(garageColourSite, {
        0x85, 0xD2, 0xBA, 0, 0, 0, 0, 0xF3, 0x0F, 0x11, 0x41, 0x04, 0xF3, 0x0F,
        0x58, 0x05, 0, 0, 0, 0, 0x89, 0x41, 0x14, 0xB8, 0, 0, 0, 0,
        0x0F, 0x44, 0xC2, 0xC7, 0x01, 0x33, 0x33, 0x73, 0xBF, 0xF3, 0x0F, 0x11, 0x49, 0x08, 0x89,
        0x59, 0x10, 0xF3, 0x0F, 0x11, 0x41, 0x0C, 0xC7, 0x41, 0x18, 0x00, 0x00, 0x00, 0x00, 0xC7,
        0x41, 0x1C, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x41, 0x20, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x41,
        0x24, 0x00, 0x00, 0x00, 0x00, 0x89, 0x41, 0x28, 0x89, 0x79, 0x2C, 0xC7, 0x41, 0x30, 0,
        0, 0, 0, 0xFF, 0x05, 0, 0, 0, 0, 0xE8});
    put32(garageColourSite + 3, baseVa + paletteBlack);
    put32(garageColourSite + 24, baseVa + selectedColour);
    put32(garageColourSite + 87, baseVa + garageColourTarget);
    put32(garageColourSite + 93, baseVa + buttonCount);
    writeBytes(garageColourSlider1Site, {
        0x8B, 0x7C, 0x24, 0x5C, 0x85, 0xC9, 0x74, 0x05, 0x83, 0xC7, 0x20, 0xEB, 0x03,
        0x83, 0xC7, 0x10, 0x85, 0xC9, 0xB8, 0, 0, 0, 0, 0x0F, 0x45, 0xC2});
    put32(garageColourSlider1Site + 19, baseVa + garageColourSlider1Target);
    writeBytes(garageColourSlider2Site, {
        0xF3, 0x0F, 0x10, 0x05, 0, 0, 0, 0, 0xBA, 0, 0,
        0, 0, 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x34, 0xF3, 0x0F, 0x10,
        0x05, 0, 0, 0, 0, 0xF3, 0x0F, 0x11, 0x44, 0x24, 0x38});
    put32(garageColourSlider2Site + 9, baseVa + garageColourSlider2Target);
    writeBytes(garageSkinPrefixSite, {
        0xF3, 0x0F, 0x11, 0x44, 0x24, 0x14, 0x68, 0, 0, 0, 0,
        0x68, 0, 0, 0, 0, 0x6A, 0x00, 0x6A, 0x00, 0x6A,
        0x00, 0x50, 0x51, 0x8B, 0xCE, 0xC7, 0x04, 0x24, 0x0B, 0xD7, 0x63, 0x3F, 0xE8});
    put32(garageSkinPrefixSite + 7, baseVa + garageSkinPrefixTarget);
    put32(garageSkinPrefixSite + 12, baseVa + paletteBlack);
    writeBytes(garageSkinsOpenSite, {
        0xF3, 0x0F, 0x10, 0x4C, 0x24, 0x14, 0x33, 0xD2, 0x68, 0, 0, 0, 0,
        0x68, 0, 0, 0, 0, 0x6A, 0x00, 0x6A, 0x00, 0x6A, 0x00, 0x50,
        0x51, 0x8B, 0xCE, 0xC7, 0x04, 0x24, 0x0B, 0xD7, 0x63, 0x3F, 0xE8});
    put32(garageSkinsOpenSite + 9, baseVa + garageSkinsOpenTarget);
    put32(garageSkinsOpenSite + 14, baseVa + paletteBlack);
    writeBytes(garageSkinsModalSite, {
        0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x8B, 0x45, 0x10, 0x83, 0xE8, 0x01, 0x74, 0x1B, 0x83, 0xE8,
        0x01, 0x75, 0x28, 0x8B, 0x4D, 0x08, 0xC7, 0x81, 0xC0, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00});
    writeBytes(garageSkinsRowSite, {
        0x55, 0x8B, 0xEC, 0x53, 0x56, 0x8B, 0x75, 0x08, 0x57, 0x8B, 0x7D,
        0x10, 0x69, 0xD7, 0x84, 0x00, 0x00, 0x00, 0x03, 0x56, 0x38});
    writeBytes(autoClutchSite, {
        0x68, 0, 0, 0, 0, 0x68, 0, 0, 0, 0,
        0x6A, 0x17, 0xFF, 0x75, 0x14, 0x50, 0xFF, 0x75, 0x10, 0x51, 0x8B, 0xCF});
    put32(autoClutchSite + 1, baseVa + autoClutchTarget);
    put32(autoClutchSite + 6, baseVa + paletteBlack);

    LfsBuildProfile scanned;
    check(discoverLfsProfileFromImage(pe.data(), pe.size(), baseVa, scanned) &&
              std::string(scanned.version) == "auto (AoB)" &&
              scanned.optionsRender == optionsRender &&
              scanned.optionsSelect == optionsSelect &&
              scanned.optionsRenderOperand == optionsRenderOperand &&
              scanned.optionsSelectOperand == optionsSelectOperand &&
              scanned.optionsNativeSelect == optionsNativeSelect &&
              scanned.optionsWindow == optionsWindow &&
              scanned.optionsRoot == optionsRoot &&
              scanned.optionsSelected == optionsSelected &&
              scanned.optionsDisplayed == optionsDisplayed &&
              scanned.buttonCount == buttonCount &&
              scanned.buttonTable == buttonTable &&
              scanned.buttonRegister == buttonRegister &&
              scanned.windowClose == windowClose &&
              scanned.windowAttachChild == windowAttachChild &&
              scanned.windowKey == windowKey &&
              scanned.windowMouse == windowMouse &&
              scanned.selectedColour == selectedColour &&
              scanned.paletteBlack == paletteBlack &&
              scanned.paletteNormal == paletteNormal &&
              scanned.paletteHeader == paletteHeader &&
              scanned.modal == modal &&
              scanned.exitFlag == exitFlag &&
              scanned.raceMenuCallback == raceMenuSite &&
              scanned.mainMenuCallback == mainMenuSite &&
              scanned.modsListCallback == modsListSite &&
              scanned.replaysListCallback == replaysListSite &&
              scanned.serversListCallback == serversListSite &&
              scanned.controlsTabCallback == controlsTabSite &&
              scanned.controlsAssignCallback == controlsAssignSite &&
              scanned.nativeTextDialog == nativeTextDialog &&
              scanned.modsSearchClearCallback == modsSearchClearSite &&
              scanned.garageOkCallback == garageOkSite &&
              scanned.garageTabCallback == garageTabTarget &&
              scanned.garageViewerCallback == garageViewerSite &&
              scanned.garageViewerLightCallback == garageViewerLightTarget &&
              scanned.garageViewerLodCallback == garageViewerLodTarget &&
              scanned.garageViewerSlider == garageViewerSliderTarget &&
              scanned.garageSetupCallback1 == garageSetup1Site &&
              scanned.garageSetupCallback2 == garageSetup2Target &&
              scanned.garagePresetCallback == garagePresetSite &&
              scanned.garageColourCallback == garageColourTarget &&
              scanned.garageColourSlider1 == garageColourSlider1Target &&
              scanned.garageColourSlider2 == garageColourSlider2Target &&
              scanned.garageSkinPrefixCallback == garageSkinPrefixTarget &&
              scanned.garageSkinsOpenCallback == garageSkinsOpenTarget &&
              scanned.garageSkinsModalCallback == garageSkinsModalSite &&
              scanned.garageSkinsRowCallback == garageSkinsRowSite &&
              scanned.autoClutchCallback == autoClutchTarget,
          "AoB PE32 scanner extracts all core and 24 optional RVAs accurately");

    // Missing optional anchors (including all 24 newly added optional anchors) still succeed cleanly.
    for (std::size_t optSite : {exitSite, raceMenuSite, mainMenuSite, modsListSite,
                                replaysListSite, serversListSite, controlsTabSite,
                                controlsAssignSite, nativeTextSite, modsSearchClearSite,
                                garageOkSite, garageTabSite, garageViewerSite,
                                garageViewerLightSite, garageViewerLodSite,
                                garageViewerSliderSite, garageSetup1Site, garageSetup2Site,
                                garagePresetSite, garageColourSite, garageColourSlider1Site,
                                garageColourSlider2Site, garageSkinPrefixSite,
                                garageSkinsOpenSite, garageSkinsModalSite,
                                garageSkinsRowSite, autoClutchSite}) {
      pe[optSite] = 0x90;
    }
    LfsBuildProfile noExitScanned;
    check(discoverLfsProfileFromImage(pe.data(), pe.size(), baseVa, noExitScanned) &&
              noExitScanned.exitFlag == 0 && noExitScanned.raceMenuCallback == 0 &&
              noExitScanned.mainMenuCallback == 0 &&
              noExitScanned.modsListCallback == 0 && noExitScanned.replaysListCallback == 0 &&
              noExitScanned.serversListCallback == 0 && noExitScanned.controlsTabCallback == 0 &&
              noExitScanned.controlsAssignCallback == 0 && noExitScanned.nativeTextDialog == 0 &&
              noExitScanned.modsSearchClearCallback == 0 && noExitScanned.garageOkCallback == 0 &&
              noExitScanned.garageTabCallback == 0 && noExitScanned.garageViewerCallback == 0 &&
              noExitScanned.garageViewerLightCallback == 0 &&
              noExitScanned.garageViewerLodCallback == 0 &&
              noExitScanned.garageViewerSlider == 0 &&
              noExitScanned.garageSetupCallback1 == 0 &&
              noExitScanned.garageSetupCallback2 == 0 &&
              noExitScanned.garagePresetCallback == 0 &&
              noExitScanned.garageColourCallback == 0 &&
              noExitScanned.garageColourSlider1 == 0 &&
              noExitScanned.garageColourSlider2 == 0 &&
              noExitScanned.garageSkinPrefixCallback == 0 &&
              noExitScanned.garageSkinsOpenCallback == 0 &&
              noExitScanned.garageSkinsModalCallback == 0 &&
              noExitScanned.garageSkinsRowCallback == 0 &&
              noExitScanned.autoClutchCallback == 0 &&
              noExitScanned.optionsRender == optionsRender,
          "AoB PE32 scanner tolerates missing optional anchors while preserving core RVAs");

    // Structural pause-menu fallback inference tests
    struct TestNativeItem {
      Rect rect;
      unsigned value = 0;
      unsigned char type = 0;
      unsigned owner = 0, callback = 0;
    };
    const std::uintptr_t fakeModal = 0x770000;
    const TestNativeItem pauseItems[] = {
        {{-0.2f, -0.3f, 0.2f, -0.2f}, 0, 5, unsigned(fakeModal), 0x48ec00u},
        {{-0.2f, -0.1f, 0.2f,  0.0f}, 1, 5, unsigned(fakeModal), 0x48ec00u},
        {{-0.2f,  0.1f, 0.2f,  0.2f}, 5, 3, unsigned(fakeModal), 0x48ec00u},
    };
    const TestNativeItem unrelatedItems[] = {
        {{-0.2f, -0.3f, 0.2f, -0.2f}, 0, 0, unsigned(fakeModal), 0x481000u},
        {{-0.2f, -0.1f, 0.2f,  0.0f}, 1, 0, unsigned(fakeModal), 0x481000u},
        {{-0.2f,  0.1f, 0.2f,  0.2f}, 0, 5, unsigned(fakeModal), 0x482000u},
    };
    check(inferRaceMenuCallback(pauseItems, 3, fakeModal) == 0x48ec00u &&
              inferRaceMenuCallback(unrelatedItems, 3, fakeModal) == 0 &&
              inferRaceMenuCallback(pauseItems, 3, 0) == 0,
          "inferRaceMenuCallback identifies pause menu modal structurally without false positives");

    // Corrupted palette stride rejected cleanly.
    put32(catOff + 11, baseVa + paletteNormal + 4);
    check(!discoverLfsProfileFromImage(pe.data(), pe.size(), baseVa, scanned),
          "AoB PE32 scanner rejects broken paletteNormal stride invariant");

    // InputSettings equality (settings unsaved-changes guard).
    InputSettings pA, pB;
    check(pA == pB, "identical InputSettings compare equal");
    pA.deadzone = .25f;
    check(pA != pB, "editing deadzone marks InputSettings dirty");
    pA.deadzone = .24f;
    check(pA == pB, "reverting deadzone clears InputSettings dirty state");
    pA.steeringDeadzone = .05f;
    check(pA != pB, "editing steeringDeadzone marks InputSettings dirty");
    pA.steeringDeadzone = 0.f;
    pA.telemetryHud = true;
    check(pA != pB, "toggling telemetryHud marks InputSettings dirty");

    // DirectInput DIDFT_ANYINSTANCE button resolution (c_dfDIJoystick2 compatibility).
    constexpr unsigned anyInstanceButton = 0x80FFFF0Cu;
    check(directInputButtonInstance(anyInstanceButton, 0) == 0 &&
              directInputButtonInstance(anyInstanceButton, 6) == 6 &&
              directInputButtonInstance(anyInstanceButton, 7) == 7 &&
              (1u << directInputButtonInstance(anyInstanceButton, 6)) == (1u << 6) &&
              (1u << directInputButtonInstance(anyInstanceButton, 7)) == (1u << 7),
          "c_dfDIJoystick2 DIDFT_ANYINSTANCE buttons resolve sequentially for XInput masks");
    check(playStationButtonIndex(unsigned(directInputButtonInstance(anyInstanceButton, 8))) == 6 &&
              playStationButtonIndex(unsigned(directInputButtonInstance(anyInstanceButton, 9))) == 7,
          "c_dfDIJoystick2 DIDFT_ANYINSTANCE buttons map PlayStation Share/Options to 6/7");
    check(directInputButtonInstance((7u << 8) | 0x0Cu, 2) == 7,
          "explicit DirectInput button instance overrides sequential fallback");

    // Indicator & hazard repeat-press toggle tracker + IS_AII ShowLights sync.
    IndicatorToggleTracker ind;
    check(std::string(ind.commandForShortcut(0, 1.0)) == "/press 7" &&
              ind.state == IndicatorState::Left &&
              std::string(ind.commandForShortcut(0, 1.5)) == "/press 0" &&
              ind.state == IndicatorState::Off &&
              std::string(ind.commandForShortcut(0, 2.0)) == "/press 7" &&
              ind.state == IndicatorState::Left,
          "left indicator toggles ON and OFF on repeat presses");
    ind.reset();
    check(std::string(ind.commandForShortcut(1, 1.0)) == "/press 8" &&
              ind.state == IndicatorState::Right &&
              std::string(ind.commandForShortcut(1, 1.5)) == "/press 0" &&
              ind.state == IndicatorState::Off,
          "right indicator toggles ON and OFF on repeat presses");
    ind.reset();
    check(std::string(ind.commandForShortcut(2, 1.0)) == "/press 9" &&
              ind.state == IndicatorState::Hazard &&
              std::string(ind.commandForShortcut(2, 1.5)) == "/press 0" &&
              ind.state == IndicatorState::Off,
          "hazard lights toggle ON and OFF on repeat presses");
    ind.reset();
    check(std::string(ind.commandForShortcut(0, 1.0)) == "/press 7" &&
              std::string(ind.commandForShortcut(1, 1.4)) == "/press 8" &&
              ind.state == IndicatorState::Right &&
              std::string(ind.commandForShortcut(1, 1.9)) == "/press 0" &&
              ind.state == IndicatorState::Off,
          "switching left directly to right activates right and repeats off");
    ind.reset();
    ind.commandForShortcut(0, 1.0);
    check(std::string(ind.commandForShortcut(3, 1.2)) == "/press 0" &&
              ind.state == IndicatorState::Off &&
              std::string(ind.commandForShortcut(0, 1.4)) == "/press 7",
          "explicit indicators-off clears tracked indicator state");
    ind.reset();
    ind.commandForShortcut(0, 10.0); // Left ON
    ind.observeShowLights(IndicatorToggleTracker::dlSignalL, 10.4);
    ind.observeShowLights(0, 11.2); // Blink OFF phase (< 1.5s hold)
    check(ind.state == IndicatorState::Left,
          "blink-off phase does not clear active indicator prematurely");
    ind.observeShowLights(0, 12.1); // Auto-cancel (> 1.5s without DL_SIGNAL_L)
    check(ind.state == IndicatorState::Off &&
              std::string(ind.commandForShortcut(0, 12.2)) == "/press 7",
          "auto-cancelled indicator re-arms so next press turns it back ON");
    ind.commandForShortcut(0, 13.0); // Turn OFF (/press 0)
    ind.observeShowLights(IndicatorToggleTracker::dlSignalL, 13.1); // Stale packet inside 0.35s grace
    check(ind.state == IndicatorState::Off,
          "stale ShowLights packet inside grace window does not flip state back ON");
    ind.observeShowLights(IndicatorToggleTracker::dlSignalR, 14.0); // External keyboard press
    check(ind.state == IndicatorState::Right &&
              std::string(ind.commandForShortcut(1, 14.2)) == "/press 0",
          "external keyboard indicator activation allows immediate gamepad toggle OFF");

    // Explicit lights-off resets tracked indicators too.
    ind.reset();
    ind.commandForShortcut(2, 1.0);
    check(std::string(ind.commandForShortcut(shortcutIndexLightsOff, 1.2)) == "/light all off" &&
              ind.state == IndicatorState::Off &&
              std::string(ind.commandForShortcut(2, 1.4)) == "/press 9",
          "lights-all-off clears tracked indicator state");

    // Category jumping across Off -> Lights -> View/HUD -> Race & Pit.
    check(jumpDrivingShortcutCategory(drivingShortcutNone, 1) == 0 &&
              jumpDrivingShortcutCategory(4, 1) == 12 &&
              jumpDrivingShortcutCategory(15, 1) == 25 &&
              jumpDrivingShortcutCategory(28, 1) == drivingShortcutNone &&
              jumpDrivingShortcutCategory(drivingShortcutNone, -1) == 25,
          "jumpDrivingShortcutCategory steps cleanly across Off and all 3 categories");

    // Headlight flash state machine (pulse & restore).
    HeadlightFlashState flash;
    check(std::string(flash.trigger(0u, 1.0)) == "/light head high" && flash.active &&
              flash.pollRestore(1.1) == nullptr &&
              std::string(flash.pollRestore(1.3)) == "/light head off" && !flash.active,
          "headlight flash turns high beam on briefly then restores headlights off");
    check(std::string(flash.trigger(dlDipped, 2.0)) == "/light head high" &&
              flash.trigger(dlDipped, 2.1) == nullptr &&
              flash.pollRestore(2.26) == nullptr &&
              std::string(flash.pollRestore(2.40)) == "/light head low",
          "headlight flash extends window on re-trigger and restores dipped beam cleanly");
    check(std::string(flash.trigger(dlFullBeam, 3.0)) == "/light head low" &&
              std::string(flash.pollRestore(3.3)) == "/light head high",
          "headlight flash dips full beams briefly then restores high beam");

    // Dangerous shortcut 2x confirmation guard.
    DangerousShortcutGuard guard;
    const int enterPitsIdx = findDrivingShortcutByKey(L"enter_pits");
    const int resetCarIdx = findDrivingShortcutByKey(L"reset_car");
    const int pitLimIdx = findDrivingShortcutByKey(L"pit_limiter");
    check(enterPitsIdx >= 0 && resetCarIdx >= 0 && pitLimIdx == shortcutIndexPitLimiter &&
              findDrivingShortcutByKey(L"head_flash") == shortcutIndexHeadFlash &&
              findDrivingShortcutByKey(L"live_settings") >= 0 &&
              findDrivingShortcutByKey(L"hud_toggle") >= 0 &&
              findDrivingShortcutByKey(L"auto_gears") >= 0 &&
              findDrivingShortcutByKey(L"ignition") >= 0 &&
              findDrivingShortcutByKey(L"msg_f1") == -2,
          "core and expanded driving shortcuts resolve while removed ones return unknown");
    check(guard.checkOrArm(pitLimIdx, 1.0) &&
              !guard.checkOrArm(enterPitsIdx, 1.0) &&
              guard.checkOrArm(enterPitsIdx, 2.0) &&
              !guard.checkOrArm(resetCarIdx, 5.0) &&
              !guard.checkOrArm(resetCarIdx, 7.5) && // Expired (> 2.0s) re-arms cleanly
              guard.checkOrArm(resetCarIdx, 8.0),
          "dangerous shortcuts require repeat press within 2.0s while safe shortcuts fire immediately");

    // Live indicator/light active dots.
    check(drivingShortcutLiveActive(0, dlSignalL, IndicatorState::Left) &&
              !drivingShortcutLiveActive(1, dlSignalL, IndicatorState::Left) &&
              drivingShortcutLiveActive(2, dlSignalL | dlSignalR, IndicatorState::Hazard) &&
              drivingShortcutLiveActive(4, dlDipped, IndicatorState::Off) &&
              drivingShortcutLiveActive(5, dlFullBeam, IndicatorState::Off) &&
              drivingShortcutLiveActive(6, dlFogFront, IndicatorState::Off) &&
              drivingShortcutLiveActive(7, dlFogRear, IndicatorState::Off) &&
              drivingShortcutLiveActive(9, dlSidelights, IndicatorState::Off) &&
              drivingShortcutLiveActive(shortcutIndexPitLimiter, dlPitSpeed, IndicatorState::Off),
          "drivingShortcutLiveActive reports live ShowLights and indicator status accurately");

    // Package A: Pedal curves, trigger deadzone, atomic packing, and Soft-ABS.
    check(shapedPedal(0, PedalCurve::Linear, 0) == 0 &&
              shapedPedal(255, PedalCurve::Linear, 0) == 255 &&
              shapedPedal(128, PedalCurve::Soft, 0) < 128 &&
              shapedPedal(128, PedalCurve::Progressive, 0) < shapedPedal(128, PedalCurve::Soft, 0) &&
              shapedPedal(20, PedalCurve::Linear, 100) == 0 &&
              shapedPedal(255, PedalCurve::Linear, 100, 750) == 191,
          "shapedPedal applies Soft/Progressive curves, trigger deadzone and cap accurately");
    const PedalResponse pedalCfg{PedalCurve::Soft, PedalCurve::Progressive, 80, 780};
    const auto xinputPedReq = pedalConfigRequest(pedalCfg, true, 0);
    const auto dsPedReq = pedalConfigRequest(pedalCfg, false, 0x0ce6054c);
    check(requestedPedalConfig(xinputPedReq, true, 0).throttleCurve == PedalCurve::Soft &&
              requestedPedalConfig(xinputPedReq, true, 0).brakeCurve == PedalCurve::Progressive &&
              requestedPedalConfig(xinputPedReq, true, 0).triggerDeadzone == 80 &&
              requestedPedalConfig(xinputPedReq, true, 0).brakeCap == 780 &&
              !requestedPedalConfig(xinputPedReq, false, 0x0ce6054c).active() &&
              !requestedPedalConfig(dsPedReq, false, 0x05c4054c).active() &&
              requestedPedalConfig(dsPedReq, false, 0x0ce6054c).brakeCap == 780,
          "pedalConfigRequest isolates devices and preserves all pedal response fields");
    SoftAbsState softAbs;
    check(softAbs.update(false, true, 0.9f, 0.9f, 30.f, .02) == 1000u && !softAbs.active,
          "Soft-ABS leaves brake cap at 100% when disabled");
    const unsigned absCap = softAbs.update(true, true, 0.85f, 0.80f, 30.f, .02);
    check(softAbs.active && absCap >= 550u && absCap < 900u,
          "Soft-ABS reduces brake pressure cap smoothly under front wheel lockup");
    for (int i = 0; i < 20; ++i)
      softAbs.update(true, true, 0.85f, 0.05f, 30.f, .02);
    check(!softAbs.active && softAbs.cap > 0.98f,
          "Soft-ABS recovers cleanly once front tyres regain grip");

    // Package B: Trigger haptics, DualSense effects, RGB Shift LED.
    const auto trigHap = computeTriggerHaptics(0.75f, 0.50f, 80);
    check(trigHap.left > 0 && trigHap.right > 0 && trigHap.leftPulse &&
              computeTriggerHaptics(0.75f, 0.50f, 0).left == 0,
          "computeTriggerHaptics scales lockup/slip forces and disables at zero strength");
    const auto dsPacket = buildDualSenseTriggerEffect(0.7f, true, 0.4f);
    const auto dsOff = buildDualSenseTriggerEffect(0.f, false, 0.f);
    check(dsPacket[0] == 0x0c && dsPacket[10] == 0x01 && dsPacket[21] == 0x06 &&
              dsOff[10] == 0x00 && dsOff[21] == 0x00,
          "buildDualSenseTriggerEffect encodes DualSense resistance and ABS pulse modes");
    check(computeGamepadLed(false, true, 0, 500.f, false) == LedColor{0, 0, 0} &&
              computeGamepadLed(true, false, 0, 0.f, false) == LedColor{0, 48, 42} &&
              computeGamepadLed(true, true, dlPitSpeed, 300.f, false) == LedColor{24, 110, 255} &&
              computeGamepadLed(true, true, 1u, 650.f, false) == LedColor{255, 0, 48} &&
              computeGamepadLed(true, true, 1u, 650.f, true) == LedColor{255, 24, 24},
          "computeGamepadLed maps off/menu/pit/shift/ABS states to distinct RGB colors");

    // Package C: Driving presets & InputSettings dirty checks.
    InputSettings presetCfg;
    applyDrivingPreset(DrivingPreset::Formula, presetCfg);
    check(presetCfg.steeringHelp == SteeringHelp::Strong &&
              presetCfg.steeringCurve == SteeringCurve::ExtraSoft &&
              presetCfg.brakeCurve == PedalCurve::Progressive && presetCfg.brakeAssist,
          "Formula driving preset configures strong assist, progressive brake and Soft-ABS");
    applyDrivingPreset(DrivingPreset::Raw, presetCfg);
    check(presetCfg.steeringHelp == SteeringHelp::Off &&
              presetCfg.steeringCurve == SteeringCurve::Linear &&
              presetCfg.throttleCurve == PedalCurve::Linear &&
              presetCfg.brakeCurve == PedalCurve::Linear && !presetCfg.brakeAssist,
          "Raw driving preset resets curves and assists to linear/off");
    InputSettings dirtyA, dirtyB;
    dirtyA.triggerDeadzone = 0.08f;
    check(dirtyA != dirtyB, "editing triggerDeadzone marks InputSettings dirty");
    dirtyA.triggerDeadzone = 0.f;
    dirtyA.telemetryHud = true;
    check(dirtyA != dirtyB, "editing telemetryHud marks InputSettings dirty");
    dirtyA.telemetryHud = false;
    dirtyA.secondaryModifier = 1;
    check(dirtyA != dirtyB, "changing secondaryModifier marks InputSettings dirty");
    applyDrivingPreset(DrivingPreset::RoadGt, dirtyA);
    check(dirtyA.secondaryModifier == 1,
          "applyDrivingPreset preserves secondaryModifier preference");

    // Universal 16-button secondary driving layer & ETS2-style stick shifting.
    SecondaryLayerState secLayer;
    constexpr std::uint16_t xiLb = 0x0100, xiRb = 0x0200, xiA = 0x1000, xiB = 0x2000,
                              xiDpadUp = 0x0001;
    constexpr unsigned diLb = 1u << 4, diRb = 1u << 5, diA = 1u << 0, diB = 1u << 1;
    {
      const auto offRes = secLayer.update(false, xiLb, diLb, xiLb | xiA, 0.f, 0.8f, 1.0);
      check(offRes.virtualMask == 0 && offRes.suppressDirectInput == 0,
            "secondary layer stays inactive when disabled");

      // Clutch-safe pre-held test: holding A before LB preserves A unsuppressed for clutch.
      secLayer.update(true, xiLb, diLb, xiA, 0.f, 0.f, 1.0);
      const auto preRes = secLayer.update(true, xiLb, diLb, xiLb | xiA, 0.f, 0.75f, 1.1);
      check((preRes.virtualMask & (1u << 0)) == 0 &&
                (preRes.virtualMask & (1u << 12)) != 0 &&
                (preRes.suppressDirectInput & diA) == 0 &&
                (preRes.suppressDirectInput & diLb) != 0 &&
                (preRes.suppressDirectInput & rightStickMask) != 0,
            "pre-held button stays unsuppressed while modifier + RS Up fires virtual slot 12");
      secLayer.update(true, xiLb, diLb, 0, 0.f, 0.f, 1.3);
      secLayer.reset();

      // Modifier + A + RB + D-pad Up activates virtual slots 0, 5, 8 and suppresses raw inputs.
      secLayer.update(true, xiLb, diLb, xiLb, 0.f, 0.f, 2.0);
      const auto comboRes =
          secLayer.update(true, xiLb, diLb, xiLb | xiA | xiRb | xiDpadUp, 0.f, 0.f, 2.05);
      check(comboRes.virtualMask == ((1u << 0) | (1u << 5) | (1u << 8)) &&
                (comboRes.suppressDirectInput & (diLb | diA | diRb | drivingPovMask)) ==
                    (diLb | diA | diRb | drivingPovMask),
            "modifier + buttons/D-pad maps to virtual slots 0/5/8 and suppresses raw DirectInput");

      // Releasing modifier before B drains raw B until B is physically released.
      secLayer.reset();
      secLayer.update(true, xiLb, diLb, xiLb, 0.f, 0.f, 3.0);
      secLayer.update(true, xiLb, diLb, xiLb | xiB, 0.f, 0.f, 3.02);
      const auto drainRes = secLayer.update(true, xiLb, diLb, xiB, 0.f, 0.f, 3.05);
      const auto relRes = secLayer.update(true, xiLb, diLb, 0, 0.f, 0.f, 3.08);
      check(drainRes.virtualMask == 0 && (drainRes.suppressDirectInput & diB) != 0 &&
                (relRes.suppressDirectInput & diB) == 0,
            "releasing modifier early drains held chord button until physically released");

      // Dominant-axis guard rejects diagonal input and enforces 90ms flick pulse.
      secLayer.reset();
      secLayer.update(true, xiLb, diLb, xiLb, 0.f, 0.f, 4.0);
      const auto diagRes = secLayer.update(true, xiLb, diLb, xiLb, 0.55f, 0.62f, 4.02);
      const auto upRes = secLayer.update(true, xiLb, diLb, xiLb, 0.0f, 0.70f, 4.04);
      const auto snapRes = secLayer.update(true, xiLb, diLb, 0, 0.0f, 0.30f, 4.07);
      const auto expiredRes = secLayer.update(true, xiLb, diLb, 0, 0.0f, 0.0f, 4.14);
      check(diagRes.virtualMask == 0 &&
                upRes.virtualMask == (1u << 12) &&
                snapRes.virtualMask == (1u << 12) &&
                (snapRes.suppressDirectInput & rightStickMask) != 0 &&
                expiredRes.virtualMask == 0 &&
                (expiredRes.suppressDirectInput & rightStickMask) == 0,
            "dominant-axis guard and 90ms minimum pulse handle fast stick flicks cleanly");

      // Pressing modifier and chord button on the same frame still fires virtual chord.
      secLayer.reset();
      secLayer.update(true, xiLb, diLb, 0, 0.f, 0.f, 5.0);
      const auto sameFrame = secLayer.update(true, xiLb, diLb, xiLb | xiA, 0.f, 0.f, 5.02);
      check((sameFrame.virtualMask & (1u << 0)) != 0 &&
                (sameFrame.suppressDirectInput & (diLb | diA)) == (diLb | diA),
            "same-frame modifier + button activates secondary chord instead of leaking raw button");

      // Filtered right-stick hold preserves resting angle only for isolated right-stick driving filter.
      check(shouldHoldFilteredAxis(true, false, rightStickMask, rightStickMask) &&
                shouldHoldFilteredAxis(true, false, rightStickMask | triggerAxisMask, rightStickMask) &&
                !shouldHoldFilteredAxis(true, false, rightStickMask | triggerAxisMask,
                                        rightStickMask | triggerAxisMask) &&
                !shouldHoldFilteredAxis(true, true, rightStickMask, rightStickMask) &&
                !shouldHoldFilteredAxis(false, false, rightStickMask, rightStickMask) &&
                !shouldHoldFilteredAxis(true, false, leftStickMask, leftStickMask),
            "shouldHoldFilteredAxis isolates right-stick driving hold from full axis capture");

      // Releasing LB alone with resting drift releases rightStickMask immediately without snapping.
      secLayer.reset();
      secLayer.update(true, xiLb, diLb, 0, 0.14f, -0.10f, 6.0);
      const auto driftHold = secLayer.update(true, xiLb, diLb, xiLb, 0.14f, -0.10f, 6.02);
      const auto driftRelease = secLayer.update(true, xiLb, diLb, 0, 0.14f, -0.10f, 6.04);
      check((driftHold.suppressDirectInput & rightStickMask) != 0 &&
                (driftRelease.suppressDirectInput & rightStickMask) == 0,
            "releasing LB with unmoved drifted right stick clears suppression immediately");

      // Flicking RS during LB hold continues draining through spring-back until RS returns near rest.
      secLayer.reset();
      secLayer.update(true, xiLb, diLb, 0, 0.06f, -0.05f, 7.0);
      secLayer.update(true, xiLb, diLb, xiLb, 0.06f, -0.05f, 7.02);
      const auto flickHold = secLayer.update(true, xiLb, diLb, xiLb, 0.06f, 0.75f, 7.04);
      const auto springBackMid = secLayer.update(true, xiLb, diLb, 0, 0.06f, 0.20f, 7.06);
      const auto springBackRest = secLayer.update(true, xiLb, diLb, 0, 0.06f, -0.04f, 7.14);
      check((flickHold.virtualMask & (1u << 12)) != 0 &&
                (springBackMid.suppressDirectInput & rightStickMask) != 0 &&
                (springBackRest.suppressDirectInput & rightStickMask) == 0,
            "drifted RS flick stays suppressed through spring-back until returning near rest");

      // Deadzone-scaled release clears worn-stick hysteresis while keeping large return suppressed.
      const float releaseDz = 0.24f * 0.6f;
      secLayer.reset();
      secLayer.update(true, xiLb, diLb, 0, -0.02f, 0.f, 8.0, releaseDz);
      secLayer.update(true, xiLb, diLb, xiLb, -0.02f, 0.f, 8.02, releaseDz);
      secLayer.update(true, xiLb, diLb, xiLb, 0.78f, 0.f, 8.04, releaseDz);
      const auto largeReturn =
          secLayer.update(true, xiLb, diLb, 0, 0.20f, 0.f, 8.06, releaseDz);
      const auto settledDrift =
          secLayer.update(true, xiLb, diLb, 0, 0.11f, 0.f, 8.10, releaseDz);
      check((largeReturn.suppressDirectInput & rightStickMask) != 0 &&
                (settledDrift.suppressDirectInput & rightStickMask) == 0,
            "deadzone-scaled release clears worn-stick hysteresis after flick");
    }
    const auto xinputSecReq = virtualButtonsRequest(0x0F55A55Au, true, 0);
    const auto dsSecReq = virtualButtonsRequest(0x01234567u, false, 0x0ce6054c);
    check(requestedVirtualButtons(xinputSecReq, true, 0) == 0x0F55A55Au &&
              requestedVirtualButtons(xinputSecReq, false, 0x0ce6054c) == 0u &&
              requestedVirtualButtons(dsSecReq, false, 0x0ce6054c) == 0x01234567u &&
              requestedVirtualButtons(dsSecReq, false, 0x05c4054c) == 0u &&
              virtualButtonsRequest(0u, true, 0) == 0u,
          "virtualButtonsRequest encodes 28 virtual slots and isolates device IDs");

    // Shared Quick + Secondary modifier D-pad filtering.
    DrivingShortcutSlots partialSlots = defaultDrivingShortcutSlots;
    partialSlots[4] = drivingShortcutNone; // Chord+Up unassigned
    check(secondaryDpadMaskFilter(true, true, DrivingShortcutMode::DirectDpad,
                                  defaultDrivingShortcutSlots) == 0xF0FFu &&
              secondaryDpadMaskFilter(true, true, DrivingShortcutMode::ChordOnly,
                                      partialSlots) == 0xF1FFu &&
              secondaryDpadMaskFilter(false, true, DrivingShortcutMode::DirectDpad,
                                      defaultDrivingShortcutSlots) == 0xFFFFu &&
              secondaryDpadMaskFilter(true, false, DrivingShortcutMode::DirectDpad,
                                      defaultDrivingShortcutSlots) == 0xFFFFu &&
              secondaryDpadMaskFilter(true, true, DrivingShortcutMode::Off,
                                      defaultDrivingShortcutSlots) == 0xFFFFu,
          "secondaryDpadMaskFilter masks assigned chord D-pad slots cleanly while preserving unassigned/assignment states");

    // Long-press layer (Tap vs Hold >= 0.32s) + InputSettings longPressMode dirty check.
    dirtyA = dirtyB;
    dirtyA.longPressMode = 1;
    check(dirtyA != dirtyB, "changing longPressMode marks InputSettings dirty");
    applyDrivingPreset(DrivingPreset::RoadGt, dirtyA);
    check(dirtyA.longPressMode == 1, "applyDrivingPreset preserves longPressMode preference");

    LongPressLayerState lpLayer;
    check(lpLayer.update(false, 0xF000u, false, xiA, 1.0).holdVirtualMask == 0,
          "long-press layer stays inactive when disabled");
    // Short tap (< 0.32s) suppresses raw input while held, then replays physical tap for 90ms.
    lpLayer.update(true, 0xF000u, false, 0, 1.9);
    const auto lpDown = lpLayer.update(true, 0xF000u, false, xiA, 2.0);
    const auto lpHoldWait = lpLayer.update(true, 0xF000u, false, xiA, 2.20);
    const auto lpTapRel = lpLayer.update(true, 0xF000u, false, 0, 2.22);
    const auto lpTapEnd = lpLayer.update(true, 0xF000u, false, 0, 2.33);
    check(lpDown.holdVirtualMask == 0 && lpDown.tapPhysicalMask == 0 &&
              (lpDown.suppressDirectInput & diA) != 0 &&
              lpHoldWait.holdVirtualMask == 0 &&
              lpTapRel.holdVirtualMask == 0 && lpTapRel.tapPhysicalMask == (1u << 0) &&
              (lpTapRel.suppressDirectInput & diA) == 0 &&
              lpTapEnd.tapPhysicalMask == 0,
          "short tap (<0.32s) suppresses early edge then replays 90ms physical tap");
    // Long press (>= 0.32s) fires virtual Hold+A without tapping physical A.
    const auto lpStart = lpLayer.update(true, 0xF000u, false, xiA, 3.0);
    const auto lpHeld = lpLayer.update(true, 0xF000u, false, xiA, 3.33);
    const auto lpHeldRel = lpLayer.update(true, 0xF000u, false, 0, 3.36);
    const auto lpHeldEnd = lpLayer.update(true, 0xF000u, false, 0, 3.46);
    check(lpStart.holdVirtualMask == 0 &&
              lpHeld.holdVirtualMask == (1u << 0) && lpHeld.tapPhysicalMask == 0 &&
              (lpHeld.suppressDirectInput & diA) != 0 &&
              lpHeldRel.holdVirtualMask == (1u << 0) && lpHeldRel.tapPhysicalMask == 0 &&
              lpHeldEnd.holdVirtualMask == 0 && lpHeldEnd.tapPhysicalMask == 0,
          "long press (>=0.32s) triggers virtual Hold+A cleanly without physical tap replay");
    // blockNewPress=true (SecondaryModifier held) ignores new presses on eligible buttons.
    const auto lpBlocked = lpLayer.update(true, 0xF000u, true, xiB, 4.0);
    check(lpBlocked.holdVirtualMask == 0 && lpBlocked.suppressDirectInput == 0,
          "long-press ignores button presses while SecondaryModifier is held");
    // A button already held when enabling after reset or across modifier drop cannot emit phantom tap.
    lpLayer.reset();
    const auto lpPre = lpLayer.update(true, 0xF000u, false, xiA, 5.0);
    const auto lpPreRel = lpLayer.update(true, 0xF000u, false, 0, 5.05);
    check(lpPre.suppressDirectInput == 0 && lpPreRel.tapPhysicalMask == 0,
          "button held during reset cannot replay phantom tap on release");
    lpLayer.reset();
    lpLayer.update(true, 0xF000u, false, 0, 6.0);
    lpLayer.update(true, 0xF000u, true, xiB, 6.02);
    const auto lpDrop = lpLayer.update(true, 0xF000u, false, xiB, 6.05);
    const auto lpDropRel = lpLayer.update(true, 0xF000u, false, 0, 6.08);
    check(lpDrop.suppressDirectInput == 0 && lpDropRel.tapPhysicalMask == 0,
          "chord button still held after modifier release cannot arm phantom tap or Hold+B");

    // v0.12.1: per-car redline RPM & LED scaling.
    const float bf1Redline = float(carRedlineRadPerSec("BF1"));
    const float xfgRedline = float(carRedlineRadPerSec("XFG"));
    check(bf1Redline > 1900.f && xfgRedline >= 800.f &&
              carRedlineRadPerSec("UNKNOWN") == defaultCarRedlineRadPerSec &&
              normalizedRpm(60.f, bf1Redline) == 0.f &&
              normalizedRpm(1000.f, bf1Redline) < 0.55f &&
              normalizedRpm(bf1Redline, bf1Redline) == 1.f &&
              computeGamepadLed(true, true, 0u, 600.f, false, bf1Redline) == LedColor{16, 140, 110} &&
              computeGamepadLed(true, true, 0u, 1700.f, false, bf1Redline) == LedColor{255, 165, 0} &&
              computeGamepadLed(true, true, 0u, 660.f, false, xfgRedline) == LedColor{255, 165, 0},
          "carRedlineRadPerSec and normalizedRpm scale HUD RPM bar and LED threshold per car");

    // v0.12.2 fix: Xbox Impulse Triggers VID/PID check excludes non-Impulse XInput pads and Xbox 360.
    check(supportsXboxImpulseTriggers(0x045E, 0x02D1) &&
              supportsXboxImpulseTriggers(0x045E, 0x02EA) &&
              supportsXboxImpulseTriggers(0x045E, 0x0B00) &&
              supportsXboxImpulseTriggers(0x045E, 0x0B12) &&
              supportsXboxImpulseTriggers(0x045E, 0x0B13) &&
              !supportsXboxImpulseTriggers(0x046D, 0xC21F) &&
              !supportsXboxImpulseTriggers(0x046D, 0xC21D) &&
              !supportsXboxImpulseTriggers(0x045E, 0x028E) &&
              !supportsXboxImpulseTriggers(0x045E, 0x0719) &&
              !supportsXboxImpulseTriggers(0, 0),
          "supportsXboxImpulseTriggers identifies Xbox One/Series and excludes non-Impulse XInput and Xbox 360");

    // v0.13.0: MenuInputMode auto-handoff, hover cursor slowdown & neighbour grid transition.
    MenuInputMode inputMode;
    bool consumeWake = false;
    check(inputMode.isGamepad() &&
              !inputMode.onPointerMove(100, 100) &&
              !inputMode.onPointerMove(103, 102) && // Below 8 px threshold
              inputMode.isGamepad() &&
              inputMode.onPointerMove(112, 100) && // Exceeds threshold -> switches to Keyboard/Mouse
              !inputMode.isGamepad() &&
              !inputMode.onGamepadActivity(false, false, consumeWake) &&
              !consumeWake &&
              inputMode.onGamepadActivity(true, true, consumeWake) && // Woken by Confirm -> consume first click
              inputMode.isGamepad() && consumeWake,
          "MenuInputMode switches between Gamepad and Keyboard/Mouse with jitter filtering and wake safety");
    inputMode.onKeyboardOrClick(240, 180, true);
    check(!inputMode.isGamepad() &&
              inputMode.onGamepadActivity(true, false, consumeWake) &&
              inputMode.isGamepad() && !consumeWake,
          "MenuInputMode keyboard/click forces KeyboardMouse mode and nav wakes without consuming confirm");
    check(cursorSpeedScale(false) == 1.0f && cursorSpeedScale(true) < 0.65f,
          "cursorSpeedScale softens pointer speed when hovering over an item");

    // List scroll overshoot, reversal, and max-step termination guards.
    check(listScrollComplete(1, 1, 1, 0) &&
              listScrollComplete(3, 1, 1, 1) &&  // Multi-row wheel overshot target downward
              listScrollComplete(0, 2, -1, 1) && // Multi-row wheel overshot target upward
              !listScrollComplete(0, 1, 1, 1) &&
              !listScrollComplete(4, 2, -1, 1) &&
              listScrollComplete(0, 5, 1, 16), // Max-step cap terminates bounded scroll
          "listScrollComplete stops cleanly on exact target, overshoot, or max step cap");
    check(!listScrollReversed(-1, 3, 1) &&
              listScrollReversed(3, 2, 1) &&
              listScrollReversed(2, 5, -1) &&
              !listScrollReversed(0, 3, 1) &&
              !listScrollReversed(3, 3, 1),
          "listScrollReversed catches opposite-direction list scroll jumps");

    // Universal inline LFS text editor detection and collision-free keyboard placement.
    check(isNativeInlineTextField(0x1000u, 0x1000u, 14u, 0u, 0u, 0x8AC770u, 0u) &&
              isNativeInlineTextField(0x1000u, 0x1000u, 14u, 0u, 0u, 0x8AC770u, 96u) &&
              isNativeInlineTextField(0x1000u, 0x1000u, 22u, 0u, 0u, 0x8AC770u, 4u) &&
              isNativeInlineTextField(0u, 0x2000u, 14u, 0u, 0u, 0x8AC770u, 2u, true) &&
              !isNativeInlineTextField(0u, 0x2000u, 14u, 0u, 0u, 0x8AC770u, 2u, false) &&
              !isNativeInlineTextField(0x1000u, 0x1000u, 14u, 0u, 0u, 0x8AC770u, 0xFFFFFFFFu) &&
              !isNativeInlineTextField(0x1000u, 0x1000u, 14u, 0u, 0u, 0x8AC770u, 97u) &&
              !isNativeInlineTextField(0x1000u, 0x1000u, 14u, 0x1234u, 0u, 0x8AC770u, 0u) &&
              !isNativeInlineTextField(0x1000u, 0x1000u, 14u, 0u, 1u, 0x8AC770u, 0u) &&
              !isNativeInlineTextField(0x1000u, 0x1000u, 14u, 0u, 0u, 0u, 0u) &&
              !isNativeInlineTextField(0x9999u, 0x1000u, 14u, 0u, 0u, 0x8AC770u, 0u),
          "isNativeInlineTextField detects active inline/password editors and rejects static labels");

    const float kbHeight = 300.f;
    const float kbScreenH = 1080.f;
    const float kbBottom = kbScreenH - kbHeight - 21.f;
    const Rect topField{-0.5f, -0.80f, 0.5f, -0.72f};
    const Rect centerDialog{-0.4f, -0.10f, 0.4f, 0.00f};
    const Rect bottomSearch{0.0f, 0.90f, 0.7f, 0.96f};
    const float placedAbove = keyboardTopPosition(kbScreenH, kbHeight, true, bottomSearch);
    const float searchTopPx = (bottomSearch.t + 1.f) * .5f * kbScreenH;
    check(keyboardTopPosition(kbScreenH, kbHeight, false, bottomSearch) == kbBottom &&
              keyboardTopPosition(kbScreenH, kbHeight, true, topField) == kbBottom &&
              keyboardTopPosition(kbScreenH, kbHeight, true, centerDialog) == kbBottom &&
              placedAbove + kbHeight <= searchTopPx - 15.f &&
              keyboardTopPosition(320.f, 300.f, true, centerDialog) == 14.f,
          "keyboardTopPosition stays at bottom unless it would cover a bottom text box");
  }

  // Milestone D (1.0.4.1) regression tests:
  {
    // 1.0.4.1 version compatibility checks.
    std::string verOut, hashOut;
    const std::string hotfixHash(64, 'f');
    check(validUpdateVersion("1.0.4.1") &&
              parseUpdateOfferPayload("offer 1.0.4.1 " + hotfixHash, verOut, hashOut) &&
              verOut == "1.0.4.1" && hashOut == hotfixHash,
          "1.0.4.1 4-part hotfix version validates and parses cleanly");

#ifdef _WIN32
    // Read-only PE-mapped AoB verification against C:\LFS\LFS.exe (guarded so CI stays green).
    HANDLE lfsFile = CreateFileW(L"C:\\LFS\\LFS.exe", GENERIC_READ,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                 nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lfsFile != INVALID_HANDLE_VALUE) {
      LARGE_INTEGER fileSize{};
      std::vector<unsigned char> raw;
      if (GetFileSizeEx(lfsFile, &fileSize) && fileSize.QuadPart > 0 &&
          fileSize.QuadPart <= 128LL * 1024 * 1024) {
        raw.resize(std::size_t(fileSize.QuadPart));
        std::size_t totalRead = 0;
        while (totalRead < raw.size()) {
          DWORD chunk = 0;
          const DWORD toRead = DWORD(std::min<std::size_t>(raw.size() - totalRead, 1u << 20));
          if (!ReadFile(lfsFile, raw.data() + totalRead, toRead, &chunk, nullptr) || chunk == 0)
            break;
          totalRead += chunk;
        }
        raw.resize(totalRead);
      }
      CloseHandle(lfsFile);
      if (raw.size() >= 0x100 && readLe16(raw.data()) == 0x5A4D) {
        const std::uint32_t peOff = readLe32(raw.data() + 0x3C);
        if (peOff >= 0x40 && peOff <= raw.size() - 0xF8 &&
            readLe32(raw.data() + peOff) == 0x00004550) {
          const std::uint16_t numSec = readLe16(raw.data() + peOff + 6);
          const std::uint16_t optSize = readLe16(raw.data() + peOff + 20);
          const std::size_t optOff = std::size_t(peOff) + 24;
          if (optSize >= 0x60 && optOff + optSize <= raw.size() &&
              readLe16(raw.data() + optOff) == 0x010B) {
            const std::uint32_t sizeOfImage = readLe32(raw.data() + optOff + 56);
            const std::uint32_t sizeOfHeaders = readLe32(raw.data() + optOff + 60);
            const std::size_t secTable = optOff + optSize;
            if (sizeOfImage >= 0x1000 && sizeOfImage <= 256u * 1024u * 1024u &&
                secTable + std::size_t(numSec) * 40 <= raw.size()) {
              std::vector<unsigned char> mapped(sizeOfImage, 0);
              const std::size_t hdrCopy =
                  std::min<std::size_t>({sizeOfHeaders, raw.size(), mapped.size()});
              std::memcpy(mapped.data(), raw.data(), hdrCopy);
              for (std::uint16_t s = 0; s < numSec; ++s) {
                const unsigned char *sec = raw.data() + secTable + std::size_t(s) * 40;
                const std::uint32_t va = readLe32(sec + 12);
                const std::uint32_t rsize = readLe32(sec + 16);
                const std::uint32_t rptr = readLe32(sec + 20);
                if (rsize && rptr < raw.size() && va < mapped.size()) {
                  const std::size_t copyLen =
                      std::min<std::size_t>({rsize, raw.size() - rptr, mapped.size() - va});
                  std::memcpy(mapped.data() + va, raw.data() + rptr, copyLen);
                }
              }
              LfsBuildProfile liveDiscovered;
              check(discoverLfsProfileFromImage(mapped.data(), mapped.size(), 0, liveDiscovered),
                    "read-only PE-mapped C:\\LFS\\LFS.exe AoB discovery succeeds");
              const auto digest = sha256Digest(raw.data(), raw.size());
              if (const auto *refPtr = findLfsProfile(digest)) {
                 const auto &ref = *refPtr;
                check(liveDiscovered.buttonCount == ref.buttonCount &&
                          liveDiscovered.buttonTable == ref.buttonTable &&
                          liveDiscovered.modal == ref.modal &&
                          liveDiscovered.exitFlag == ref.exitFlag &&
                          liveDiscovered.nativeTextDialog == ref.nativeTextDialog &&
                          liveDiscovered.selectedColour == ref.selectedColour &&
                          liveDiscovered.optionsWindow == ref.optionsWindow &&
                          liveDiscovered.optionsRoot == ref.optionsRoot &&
                          liveDiscovered.optionsRender == ref.optionsRender &&
                          liveDiscovered.optionsSelect == ref.optionsSelect &&
                          liveDiscovered.optionsRenderOperand == ref.optionsRenderOperand &&
                          liveDiscovered.optionsSelectOperand == ref.optionsSelectOperand &&
                          liveDiscovered.optionsNativeSelect == ref.optionsNativeSelect &&
                          liveDiscovered.optionsSelected == ref.optionsSelected &&
                          liveDiscovered.optionsDisplayed == ref.optionsDisplayed &&
                          liveDiscovered.windowClose == ref.windowClose &&
                          liveDiscovered.windowKey == ref.windowKey &&
                          liveDiscovered.windowMouse == ref.windowMouse &&
                          liveDiscovered.windowAttachChild == ref.windowAttachChild &&
                          liveDiscovered.buttonRegister == ref.buttonRegister &&
                          liveDiscovered.paletteHeader == ref.paletteHeader &&
                          liveDiscovered.paletteNormal == ref.paletteNormal &&
                          liveDiscovered.paletteBlack == ref.paletteBlack &&
                          liveDiscovered.mainMenuCallback == ref.mainMenuCallback &&
                          liveDiscovered.raceMenuCallback == ref.raceMenuCallback &&
                          liveDiscovered.controlsTabCallback == ref.controlsTabCallback &&
                          liveDiscovered.controlsAssignCallback == ref.controlsAssignCallback &&
                          liveDiscovered.autoClutchCallback == ref.autoClutchCallback &&
                          liveDiscovered.autoClutchValue == ref.autoClutchValue &&
                          liveDiscovered.garageOkCallback == ref.garageOkCallback &&
                          liveDiscovered.garageTabCallback == ref.garageTabCallback &&
                          liveDiscovered.garageViewerCallback == ref.garageViewerCallback &&
                          liveDiscovered.garageSkinsOpenCallback == ref.garageSkinsOpenCallback &&
                          liveDiscovered.garageSkinPrefixCallback == ref.garageSkinPrefixCallback &&
                          liveDiscovered.garageSkinsModalCallback == ref.garageSkinsModalCallback &&
                          liveDiscovered.garageSkinsRowCallback == ref.garageSkinsRowCallback &&
                          liveDiscovered.garageSetupCallback1 == ref.garageSetupCallback1 &&
                          liveDiscovered.garageSetupCallback2 == ref.garageSetupCallback2 &&
                          liveDiscovered.garageColourCallback == ref.garageColourCallback &&
                          liveDiscovered.garagePresetCallback == ref.garagePresetCallback &&
                          liveDiscovered.garageViewerLightCallback == ref.garageViewerLightCallback &&
                          liveDiscovered.garageViewerLodCallback == ref.garageViewerLodCallback &&
                          liveDiscovered.garageColourSlider1 == ref.garageColourSlider1 &&
                          liveDiscovered.garageColourSlider2 == ref.garageColourSlider2 &&
                          liveDiscovered.garageViewerSlider == ref.garageViewerSlider &&
                          liveDiscovered.modsSearchClearCallback == ref.modsSearchClearCallback &&
                          liveDiscovered.replaysListCallback == ref.replaysListCallback &&
                          liveDiscovered.serversListCallback == ref.serversListCallback &&
                          liveDiscovered.modsListCallback == ref.modsListCallback,
                      "read-only C:\\LFS\\LFS.exe AoB matches its lfsProfiles RVAs");
              }
            }
          }
        }
      }
    }
#endif

    // Bug #1: Structural scrollbar (type == 42) fallback list detection (zero list RVAs).
    struct TestNative {
      Rect rect{};
      unsigned value = 0, text = 0, extra = 0, style = 0;
      unsigned char type = 0;
      unsigned owner = 0, callback = 0;
    };
    const std::uintptr_t listModal = 0x550000u;
    auto pushNativeItem = [](std::vector<TestNative> &natives, std::vector<Item> &outItems,
                             Rect r, unsigned val, unsigned char type, unsigned owner,
                             unsigned cb) {
      const int id = int(natives.size());
      natives.push_back({r, val, val + 1u, 0, 0, type, owner, cb});
      if (owner && cb && validMenuRect(r))
        outItems.push_back({r, id, cb ^ unsigned(id), type, false, false});
    };
    // 1a. 1-column list after an empty type-42 scrollbar, ignoring narrow/non-uniform/unrelated items.
    {
      std::vector<TestNative> natives;
      std::vector<Item> listItems;
      // Empty scrollbar (no qualifying type-0 items adjacent) must be skipped.
      natives.push_back({{0.80f, -0.80f, 0.84f, -0.40f}, 0, 0, 3, 10, 42, unsigned(listModal), 0});
      // Valid scrollbar for 3 visible rows (first=2, visible=3, total=18).
      natives.push_back({{0.40f, -0.20f, 0.44f, 0.40f}, 0, 2, 5, 18, 42, unsigned(listModal), 0});
      // Unrelated modal-owned header/button outside scrollbar band and non-uniform button.
      pushNativeItem(natives, listItems, {-0.50f, -0.60f, 0.30f, -0.50f}, 0, 0, unsigned(listModal), 0x1111u);
      pushNativeItem(natives, listItems, {-0.50f, -0.15f, -0.40f, -0.05f}, 1, 0, unsigned(listModal), 0x2222u);
      // Narrow row buttons (width 0.08) + wide name column (width 0.70) matching visibleCount=3.
      for (int row = 0; row < 3; ++row) {
        const float t = -0.15f + row * 0.16f;
        pushNativeItem(natives, listItems, {-0.50f, t, 0.20f, t + 0.12f}, unsigned(row), 0, unsigned(listModal), 0x3333u);
        pushNativeItem(natives, listItems, {0.22f, t, 0.30f, t + 0.12f}, unsigned(row), 0, unsigned(listModal), 0x4444u);
      }
      // Wrong owner and wrong type items inside band must be ignored.
      pushNativeItem(natives, listItems, {-0.50f, 0.34f, 0.20f, 0.44f}, 99, 0, 0x999999u, 0x3333u);
      pushNativeItem(natives, listItems, {-0.50f, 0.34f, 0.20f, 0.44f}, 99, 5, unsigned(listModal), 0x3333u);
      const auto fb = detectFallbackScrollbarList(natives.data(), int(natives.size()), listModal, listItems);
      check(fb.found && !fb.isGrid && fb.columns == 1 && fb.first == 2 && fb.visible == 3 &&
                fb.total == 18 && fb.itemIndices.size() == 3 &&
                natives[listItems[fb.itemIndices[0]].id].callback == 0x3333u,
            "fallback scrollbar detects 1-column list, skips empty bar, and prefers wider name column");
    }
    // 1b. Multi-column grid (Mods-style 2x2 grid) computes columns automatically.
    {
      std::vector<TestNative> natives;
      std::vector<Item> gridItems;
      natives.push_back({{0.60f, -0.30f, 0.64f, 0.30f}, 0, 4, 8, 24, 42, unsigned(listModal), 0});
      for (int row = 0; row < 2; ++row) {
        for (int col = 0; col < 2; ++col) {
          const float l = -0.40f + col * 0.45f;
          const float t = -0.25f + row * 0.25f;
          pushNativeItem(natives, gridItems, {l, t, l + 0.40f, t + 0.20f}, unsigned(row * 2 + col), 0,
                         unsigned(listModal), 0x5555u);
        }
      }
      const auto fb = detectFallbackScrollbarList(natives.data(), int(natives.size()), listModal, gridItems);
      check(fb.found && fb.isGrid && fb.columns == 2 && fb.first == 4 && fb.visible == 4 &&
                fb.total == 24 && fb.itemIndices.size() == 4,
            "fallback scrollbar detects multi-column grid and computes columns automatically");
    }
    // 1b-2. Row-indexed grid: scrollbar visible count is rows, not cells (3 cols x 4 rows).
    {
      std::vector<TestNative> natives;
      std::vector<Item> gridItems;
      natives.push_back({{0.60f, -0.30f, 0.64f, 0.30f}, 0, 0, 4, 20, 42, unsigned(listModal), 0});
      for (int row = 0; row < 4; ++row) {
        for (int col = 0; col < 3; ++col) {
          const float l = -0.60f + col * 0.30f;
          const float t = -0.30f + row * 0.15f;
          pushNativeItem(natives, gridItems, {l, t, l + 0.25f, t + 0.12f}, unsigned(row * 3 + col), 0,
                         unsigned(listModal), 0x5555u);
        }
      }
      const auto fb = detectFallbackScrollbarList(natives.data(), int(natives.size()), listModal, gridItems);
      check(fb.found && fb.isGrid && fb.columns == 3 && fb.itemIndices.size() == 12,
            "fallback scrollbar accepts row-indexed multi-column grids");
    }
    // 1c. Rejects non-uniform items / zero valid bars cleanly.
    {
      std::vector<TestNative> natives;
      std::vector<Item> badItems;
      natives.push_back({{0.60f, -0.30f, 0.64f, 0.30f}, 0, 0, 2, 10, 42, unsigned(listModal), 0});
      pushNativeItem(natives, badItems, {-0.40f, -0.20f, 0.10f, -0.10f}, 0, 0, unsigned(listModal), 0x6666u);
      pushNativeItem(natives, badItems, {-0.40f,  0.00f, 0.35f,  0.10f}, 1, 0, unsigned(listModal), 0x6666u);
      const auto fb = detectFallbackScrollbarList(natives.data(), int(natives.size()), listModal, badItems);
      check(!fb.found, "fallback scrollbar rejects non-uniform items");
    }

    // Bug #2: layoutChanged focus restoration gating.
    check(!shouldRestoreListFocus(true, true, false, false, true, false, 3, 10) &&
              shouldRestoreListFocus(true, true, false, false, true, true, 3, 10) &&
              shouldRestoreListFocus(true, true, false, false, true, false, -1, 10) &&
              shouldRestoreListFocus(true, true, false, false, true, false, 10, 10) &&
              shouldRestoreListFocus(true, true, false, true, false, false, 3, 10) &&
              !shouldRestoreListFocus(true, true, true, true, true, true, 3, 10) &&
              !shouldRestoreListFocus(false, true, false, true, true, true, 3, 10),
          "shouldRestoreListFocus only restores on layoutChanged when focus was in list or out-of-bounds");

    // Bug #4: raceMenu focus + finishHold preservation vs enteredRaceMenu fallback.
    {
      std::vector<TestNative> natives = {
          {{-0.2f, -0.4f, 0.2f, -0.3f}, 0, 0, 0, 0, 5, unsigned(listModal), 0x48ec00u}, // 0: Resume
          {{-0.2f, -0.2f, 0.2f, -0.1f}, 1, 0, 0, 0, 5, unsigned(listModal), 0x48ec00u}, // 1: New dynamic item
          {{-0.2f,  0.0f, 0.2f,  0.1f}, 5, 0, 0, 0, 3, unsigned(listModal), 0x48ec00u}, // 2: Finish
      };
      std::vector<Item> raceItems = {
          {natives[0].rect, 0, 1, 5},
          {natives[1].rect, 1, 2, 5},
          {natives[2].rect, 2, 3, 3},
      };
      const NativeItemIdentity prevFinish{unsigned(listModal), 0x48ec00u, 3, 5, true};
      const auto entered = resolveRaceMenuSelection(true, prevFinish, raceItems, natives.data(),
                                                    int(natives.size()), 0);
      const auto preserved = resolveRaceMenuSelection(false, prevFinish, raceItems, natives.data(),
                                                      int(natives.size()), 0);
      const NativeItemIdentity prevMissing{unsigned(listModal), 0x48ec00u, 5, 99, true};
      const auto fallback = resolveRaceMenuSelection(false, prevMissing, raceItems, natives.data(),
                                                     int(natives.size()), 0);
      const std::vector<Item> emptyItems;
      const auto emptyRes = resolveRaceMenuSelection(false, prevMissing, emptyItems, natives.data(),
                                                     int(natives.size()), 0);
      check(entered.selected == 0 && !entered.raceFocusPreserved &&
                preserved.selected == 2 && preserved.raceFocusPreserved &&
                fallback.selected == 0 && !fallback.raceFocusPreserved &&
                emptyRes.selected == -1 && !emptyRes.raceFocusPreserved &&
                !shouldResetFrameInputs(true, preserved.raceFocusPreserved, false) &&
                shouldResetFrameInputs(true, entered.raceFocusPreserved, false) &&
                shouldResetFrameInputs(true, preserved.raceFocusPreserved, true),
            "raceMenu preserves matching native item and finishHold without interrupting dynamic layout changes");
    }

    // Bug #5: pedalsArmed neutral threshold.
    check(pedalNeutralThreshold(0.f) == 30 &&
              pedalNeutralThreshold(0.05f) == 30 &&
              pedalNeutralThreshold(0.15f) == 38 &&
              pedalsWithinNeutral(30, 15, 0.f) &&
              !pedalsWithinNeutral(31, 0, 0.f) &&
              pedalsWithinNeutral(38, 38, 0.15f) &&
              !pedalsWithinNeutral(39, 0, 0.15f),
          "pedalsWithinNeutral uses max(30, round(triggerDeadzone * 255)) threshold");

    // Bug #6: quickButtonSupported vs onTrackBase.
    {
      const bool base = isOnTrackBase(true, false, false, false, true, false, 1, 0, true, true, false);
      const bool xinputQuick = isQuickButtonSupported(false, false);
      const bool psQuick = isQuickButtonSupported(true, knownPlayStationButtonLayout(0x0ce6054c));
      const bool genericDiQuick = isQuickButtonSupported(true, knownPlayStationButtonLayout(0x046dc29a));
      check(base && xinputQuick && psQuick && !genericDiQuick &&
                !isOnTrackBase(true, true, false, false, true, false, 1, 0, true, true, false) &&
                !isOnTrackBase(true, false, false, false, false, false, 1, 0, true, true, false),
            "non-PlayStation DirectInput pads allow onTrackBase shortcuts without enabling Quick Hub");
    }

    // Bug #12: safeUpdateExit guard.
    {
      const bool ctxMenu = isSafeUpdateContext(true, false, 0, false, false, false, false, false, false, false);
      const bool ctxOnTrack = isSafeUpdateContext(false, false, 1, false, false, false, false, false, false, false);
      const bool ctxFlag1 = isSafeUpdateContext(true, false, 1, false, false, false, false, false, false, false);
      check(ctxMenu && !ctxOnTrack && !ctxFlag1 &&
                !isSafeUpdateExit(false, ctxMenu, false, false, false, false, false) &&
                !isSafeUpdateExit(true, ctxOnTrack, false, false, false, false, false) &&
                !isSafeUpdateExit(true, ctxMenu, true, false, false, false, false) &&
                !isSafeUpdateExit(true, ctxMenu, false, true, false, false, false) &&
                !isSafeUpdateExit(true, ctxMenu, false, false, true, false, false) &&
                !isSafeUpdateExit(true, ctxMenu, false, false, false, true, false) &&
                !isSafeUpdateExit(true, ctxMenu, false, false, false, false, true) &&
                isSafeUpdateExit(true, ctxMenu, false, false, false, false, false) &&
                isSafeUpdateExit(false, ctxMenu, false, false, false, false, false, true) &&
                !isSafeUpdateExit(false, ctxMenu, true, false, false, false, false, true),
            "safeUpdateExit requires sim.known, safeUpdateContext, and neither raceMenu nor garage");
    }
  }

  // Milestone E (1.0.5.1) regression tests:
  {
    check(!shouldRecordPhysicalMouseMove(false, false, true) &&
              !shouldRecordPhysicalMouseMove(true, false, false) &&
              !shouldRecordPhysicalMouseMove(false, true, false) &&
              shouldRecordPhysicalMouseMove(false, false, false),
          "overlay mouse moves inside virtual keyboard do not trigger KeyboardMouse switch");

    ParsedVersion v1051{}, v105{}, v111{}, v110{};
    check(validUpdateVersion("1.0.5.1") &&
              parseComparableVersion("1.0.5.1", v1051) &&
              parseComparableVersion("1.0.5", v105) &&
              compareVersions(v1051, v105) > 0,
          "1.0.5.1 4-part hotfix version validates cleanly and sorts newer than 1.0.5");
    check(validUpdateVersion("1.1.1") &&
              parseComparableVersion("1.1.1", v111) &&
              parseComparableVersion("1.1.0", v110) &&
              compareVersions(v111, v110) > 0,
          "1.1.1 version validates cleanly and sorts newer than 1.1.0");
  }

  // Easy menu navigation: auxiliary arrow filtering, big-button priority, initial focus, and LT/RT jump.
  {
    std::vector<Item> sliderMenu = {
        {{-0.60f, -0.40f, -0.56f, -0.34f}, 10, 0, 44},  // dec '<'
        {{-0.56f, -0.40f, -0.20f, -0.34f}, 11, 0, 40},  // slider
        {{-0.20f, -0.40f, -0.16f, -0.34f}, 12, 0, 43},  // inc '>'
        {{0.10f, -0.45f, 0.60f, -0.29f}, 13, 0, 0},     // large right button
        {{0.62f, -0.90f, 0.66f, -0.84f}, 14, 0, 49},    // scroll up
        {{0.62f, 0.84f, 0.66f, 0.90f}, 15, 0, 50},      // scroll down
    };
    markAuxiliaryMenuItems(sliderMenu, true);
    check(!sliderMenu[0].focusable && sliderMenu[1].focusable && !sliderMenu[2].focusable &&
              sliderMenu[3].focusable && !sliderMenu[4].focusable && !sliderMenu[5].focusable &&
              sliderArrow(sliderMenu, 1, -1) == 0 && sliderArrow(sliderMenu, 1, 1) == 2 &&
              neighbour(sliderMenu, 1, Direction::Right) == 3 &&
              neighbour(sliderMenu, 1, Direction::Left) == 1,
          "auxiliary slider/scroll arrows are unfocusable while sliderArrow still locates them");

    std::vector<Item> priorityMenu = {
        {{-0.90f, -0.90f, -0.86f, -0.84f}, 0, 0, 0},  // tiny corner icon
        {{-0.30f, -0.20f, 0.30f, 0.00f}, 1, 0, 0},    // large button A
        {{0.33f, -0.16f, 0.38f, -0.10f}, 2, 0, 0},    // small '?' right of A
        {{-0.30f, 0.05f, 0.30f, 0.25f}, 3, 0, 0},     // large button B below A
        {{0.02f, 0.01f, 0.06f, 0.04f}, 4, 0, 0},      // tiny chip between A and B
    };
    check(initialMenuFocus(priorityMenu) == 1,
          "initialMenuFocus picks prominent large button over tiny top-left corner icon");
    check(neighbour(priorityMenu, 1, Direction::Down) == 3 &&
              neighbour(priorityMenu, 1, Direction::Right) == 2,
          "neighbour prefers large aligned target over off-axis micro button while keeping direct '?' reachable");

    // Track Select screen: 'South City' active card + stacked column down to 'Layout Square' + bottom 'iptal'/'tamam'.
    std::vector<Item> trackMenu = {
        {{0.56f, -0.78f, 0.99f, -0.58f}, 0, 0, 0, false, false},  // 0: Blackwood
        {{0.56f, -0.56f, 0.99f, -0.36f}, 1, 0, 0, false, true},   // 1: South City (active)
        {{0.56f, 0.56f, 0.99f, 0.76f}, 2, 0, 0, false, false},    // 2: Rockingham
        {{0.56f, 0.78f, 0.99f, 0.98f}, 3, 0, 0, false, false},    // 3: Layout Square (stacked card, NOT bottom corner)
        {{-1.00f, 0.85f, -0.75f, 1.00f}, 4, 0, 0, false, false},  // 4: bottom-left 'iptal'
        {{-0.75f, 0.85f, -0.51f, 1.00f}, 5, 0, 0, false, false},  // 5: bottom 'tamam'
    };
    const auto trackInit = initialMenuFocus(trackMenu);
    const auto jRight = jumpBottomAction(trackMenu, trackInit, 1, -1);
    const auto jLeftFromRight = jumpBottomAction(trackMenu, jRight.target, -1, jRight.nextReturnItem);
    const auto jToggleBack = jumpBottomAction(trackMenu, jLeftFromRight.target, -1, jLeftFromRight.nextReturnItem);
    check(trackInit == 1, "Track Select initial focus picks active South City");
    check(!isBottomCornerAction(trackMenu, 3), "Track Select excludes stacked Layout Square from bottom actions");
    check(bottomJumpHints(trackMenu) == BottomJumpHints::Both, "Track Select reports both bottom actions");
    check(jRight.target == 5 && jRight.nextReturnItem == 1, "Track Select RT jumps to tamam");
    check(jLeftFromRight.target == 4 && jLeftFromRight.nextReturnItem == 1, "Track Select LT steps from tamam to iptal");
    check(jToggleBack.target == 1 && jToggleBack.nextReturnItem == -1,
          "Track Select LT from iptal toggles back to South City");

    // Main Menu with single bottom-left 'çıkış' + upper menu buttons.
    std::vector<Item> mainMenu = {
        {{0.55f, -0.35f, 0.98f, -0.25f}, 0, 0, 0},  // upper button
        {{-1.00f, 0.85f, -0.75f, 1.00f}, 1, 0, 0},  // bottom-left 'çıkış'
    };
    const auto mainRtIgnored = jumpBottomAction(mainMenu, 0, 1, -1);
    const auto mainLtToExit = jumpBottomAction(mainMenu, 0, -1, -1);
    const auto mainLtBack = jumpBottomAction(mainMenu, mainLtToExit.target, -1, mainLtToExit.nextReturnItem);
    check(initialMenuFocus(mainMenu) == 0 &&
              bottomJumpHints(mainMenu) == BottomJumpHints::LeftOnly &&
              mainRtIgnored.target == -1 &&
              mainLtToExit.target == 1 && mainLtToExit.nextReturnItem == 0 &&
              mainLtBack.target == 0 && mainLtBack.nextReturnItem == -1,
          "Main Menu LT toggles bottom-left exit button while RT ignores nonexistent right button");

    // Join Specific Server screen: bottom-left 'geri' + bottom-right 'yürü'.
    std::vector<Item> joinMenu = {
        {{-0.25f, -0.68f, 0.30f, -0.58f}, 0, 0, 0},  // server name field
        {{-1.00f, 0.85f, -0.75f, 1.00f}, 1, 0, 0},   // bottom-left 'geri'
        {{0.75f, 0.85f, 1.00f, 1.00f}, 2, 0, 0},     // bottom-right 'yürü'
    };
    const auto joinRtGo = jumpBottomAction(joinMenu, 0, 1, -1);
    const auto joinRtBack = jumpBottomAction(joinMenu, joinRtGo.target, 1, joinRtGo.nextReturnItem);
    const auto joinLtBack = jumpBottomAction(joinMenu, 0, -1, -1);
    check(initialMenuFocus(joinMenu) == 0 &&
              bottomJumpHints(joinMenu) == BottomJumpHints::Both &&
              joinRtGo.target == 2 && joinRtBack.target == 0 &&
              joinLtBack.target == 1,
          "Join Server jumps to bottom-left geri (LT) and bottom-right yürü (RT) and toggles back");

    Repeat menuRepeat;
    check(menuRepeat.update(true, 0.0, true) &&
              !menuRepeat.update(true, 0.20, true) &&
              menuRepeat.update(true, 0.27, true) &&
              menuRepeat.update(true, 0.80, true) &&
              menuRepeat.update(true, 0.85, true),
          "Repeat accelerates smoothly across regular menus");
  }

  {
    check(nonExclusiveFallbackFlags(true, true, 0x09u, true, false) == 0x0Au &&
              nonExclusiveFallbackFlags(true, true, 0x19u, true, false) == 0x1Au &&
              nonExclusiveFallbackFlags(true, true, 0x05u, true, true) == 0x06u &&
              nonExclusiveFallbackFlags(true, true, 0x05u, true, false) == 0u &&
              nonExclusiveFallbackFlags(true, true, 0x0Au, true, true) == 0u &&
              nonExclusiveFallbackFlags(true, true, 0x06u, true, true) == 0u &&
              nonExclusiveFallbackFlags(false, true, 0x09u, true, true) == 0u &&
              nonExclusiveFallbackFlags(true, false, 0x09u, true, true) == 0u &&
              nonExclusiveFallbackFlags(true, true, 0x09u, false, true) == 0u,
          "nonExclusiveFallbackFlags strips DISCL_EXCLUSIVE only for denied supported gamepads");

    ParsedVersion v111{}, v1111{};
    check(validUpdateVersion("1.1.1.1") &&
              parseComparableVersion("1.1.1", v111) &&
              parseComparableVersion("1.1.1.1", v1111) &&
              compareVersions(v1111, v111) > 0,
          "1.1.1.1 version validates cleanly and sorts newer than 1.1.1");

    const auto lowStrengthTrig = computeTriggerHaptics(0.90f, 0.f, 5);
    const auto lowStrengthMain = motorLevels(0.5f, 0.5f, 5);
    TriggerHaptics dsOnlyActive{};
    dsOnlyActive.leftForce = 0.2f;
    TriggerHaptics dsOnlyIdle{};
    dsOnlyIdle.leftForce = 0.04f;
    check(lowStrengthMain.left == 0 && lowStrengthMain.right == 0 &&
              lowStrengthTrig.left != 0 &&
              shouldKeepRumbleLeaseAlive(lowStrengthMain, lowStrengthTrig) &&
              shouldKeepRumbleLeaseAlive({}, dsOnlyActive) &&
              !shouldKeepRumbleLeaseAlive({}, dsOnlyIdle) &&
              !shouldKeepRumbleLeaseAlive({}, {}),
          "shouldKeepRumbleLeaseAlive retains watchdog for trigger-only haptics and clears idle state");

    check(!canCloseStickyQuickHubWithQuickButton(0, DrivingShortcutMode::Off) &&
              !canCloseStickyQuickHubWithQuickButton(4, DrivingShortcutMode::Off) &&
              !canCloseStickyQuickHubWithQuickButton(4, DrivingShortcutMode::DirectDpad) &&
              canCloseStickyQuickHubWithQuickButton(8, DrivingShortcutMode::Off) &&
              canCloseStickyQuickHubWithQuickButton(9, DrivingShortcutMode::Off) &&
              !canCloseStickyQuickHubWithQuickButton(8, DrivingShortcutMode::DirectDpad) &&
              !canCloseStickyQuickHubWithQuickButton(9, DrivingShortcutMode::ChordOnly) &&
              canCloseStickyQuickHubWithQuickButton(1, DrivingShortcutMode::DirectDpad) &&
              canCloseStickyQuickHubWithQuickButton(2, DrivingShortcutMode::DirectDpad) &&
              canCloseStickyQuickHubWithQuickButton(3, DrivingShortcutMode::DirectDpad) &&
              canCloseStickyQuickHubWithQuickButton(5, DrivingShortcutMode::DirectDpad) &&
              canCloseStickyQuickHubWithQuickButton(6, DrivingShortcutMode::DirectDpad) &&
              canCloseStickyQuickHubWithQuickButton(7, DrivingShortcutMode::DirectDpad),
          "canCloseStickyQuickHubWithQuickButton matches sticky Quick Hub close rules");

    InputSettings presetCheck{};
    applyDrivingPreset(DrivingPreset::RoadGt, presetCheck);
    check(detectDrivingPreset(presetCheck) == int(DrivingPreset::RoadGt), "detectDrivingPreset RoadGt");
    applyDrivingPreset(DrivingPreset::Formula, presetCheck);
    check(detectDrivingPreset(presetCheck) == int(DrivingPreset::Formula), "detectDrivingPreset Formula");
    applyDrivingPreset(DrivingPreset::Drift, presetCheck);
    check(detectDrivingPreset(presetCheck) == int(DrivingPreset::Drift), "detectDrivingPreset Drift");
    applyDrivingPreset(DrivingPreset::Raw, presetCheck);
    check(detectDrivingPreset(presetCheck) == int(DrivingPreset::Raw), "detectDrivingPreset Raw");
    presetCheck.brakeAssist = true;
    check(detectDrivingPreset(presetCheck) == -1, "detectDrivingPreset returns Custom (-1) when modified");

    std::vector<Item> denseCols = {
        {{-0.60f, -0.40f, -0.20f, -0.32f}, 0, 0, 0}, // left col top
        {{-0.60f, -0.28f, -0.20f, -0.20f}, 1, 0, 0}, // left col second
        {{-0.15f, -0.36f,  0.45f, -0.28f}, 2, 0, 0}, // right col larger, slightly lower
    };
    check(neighbour(denseCols, 0, Direction::Down) == 1 &&
              neighbour(denseCols, 1, Direction::Up) == 0 &&
              neighbour(denseCols, 0, Direction::Right) == 2,
          "neighbour stays within aligned column on vertical navigation");

    std::vector<Item> confirmTrack = {
        {{0.55f, -0.35f, 0.98f, -0.25f}, 0, 0, 0},
        {{-1.00f, 0.85f, -0.75f, 1.00f}, 1, 0, 0},
        {{-0.75f, 0.85f, -0.51f, 1.00f}, 2, 0, 0},
    };
    std::vector<Item> confirmJoin = {
        {{-0.25f, -0.68f, 0.30f, -0.58f}, 0, 0, 0},
        {{-1.00f, 0.85f, -0.75f, 1.00f}, 1, 0, 0},
        {{0.75f, 0.85f, 1.00f, 1.00f}, 2, 0, 0},
    };
    std::vector<Item> confirmMain = {
        {{0.55f, -0.35f, 0.98f, -0.25f}, 0, 0, 0},
        {{-1.00f, 0.85f, -0.75f, 1.00f}, 1, 0, 0},
    };
    check(primaryBottomConfirmAction(confirmTrack, false, false, false, false) == 2 &&
              primaryBottomConfirmAction(confirmJoin, false, false, false, false) == 2 &&
              primaryBottomConfirmAction(confirmMain, true, false, false, false) == -1 &&
              primaryBottomConfirmAction(confirmTrack, false, false, false, true) == -1 &&
              primaryBottomConfirmAction(confirmTrack, false, true, false, false) == -1 &&
              primaryBottomConfirmAction(confirmTrack, false, false, true, false) == -1,
          "primaryBottomConfirmAction selects OK/Go only on safe non-main sub-screens");
  }

  std::cout << checks << " checks passed\n";
}
