#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace pad {
enum class Language { Turkish, English };

inline constexpr Language languageFromLfsCodepage(unsigned char codepage) {
  return codepage == 2 ? Language::Turkish : Language::English;
}

inline bool tryParseLfsCfgLanguage(std::string_view cfgText, Language &out) {
  auto eqAsciiIgnoreCase = [](std::string_view a, std::string_view b) {
    if (a.size() != b.size())
      return false;
    for (size_t i = 0; i < a.size(); ++i) {
      const char ca = (a[i] >= 'A' && a[i] <= 'Z') ? char(a[i] + 32) : a[i];
      const char cb = (b[i] >= 'A' && b[i] <= 'Z') ? char(b[i] + 32) : b[i];
      if (ca != cb)
        return false;
    }
    return true;
  };
  size_t pos = 0;
  while (pos < cfgText.size()) {
    size_t nl = cfgText.find('\n', pos);
    if (nl == std::string_view::npos)
      nl = cfgText.size();
    std::string_view line = cfgText.substr(pos, nl - pos);
    pos = nl + 1;
    if (!line.empty() && line.back() == '\r')
      line.remove_suffix(1);
    while (!line.empty() && (line.front() == ' ' || line.front() == '\t'))
      line.remove_prefix(1);
    if (line.empty() || line.front() == ';' || line.front() == '#' ||
        (line.size() >= 2 && line[0] == '/' && line[1] == '/'))
      continue;
    if (line.size() > 8 && line.substr(0, 8) == "Language" &&
        (line[8] == ' ' || line[8] == '\t')) {
      std::string_view val = line.substr(8);
      while (!val.empty() && (val.front() == ' ' || val.front() == '\t'))
        val.remove_prefix(1);
      size_t end = 0;
      while (end < val.size() && val[end] != ' ' && val[end] != '\t' &&
             val[end] != ';')
        ++end;
      val = val.substr(0, end);
      if (!val.empty()) {
        out = eqAsciiIgnoreCase(val, "turkish") ? Language::Turkish : Language::English;
        return true;
      }
    }
  }
  return false;
}

inline Language parseLfsCfgLanguage(std::string_view cfgText,
                                    Language fallback = Language::English) {
  Language parsed = fallback;
  return tryParseLfsCfgLanguage(cfgText, parsed) ? parsed : fallback;
}

inline constexpr Language parseLanguage(std::wstring_view value) {
  return value == L"en" ? Language::English : Language::Turkish;
}

inline constexpr const wchar_t *languageKey(Language language) {
  return language == Language::English ? L"en" : L"tr";
}

struct LocalizedText {
  const char *turkish = nullptr;
  const char *english = nullptr;

  constexpr const char *get(Language language) const {
    return language == Language::English ? english : turkish;
  }
};

inline constexpr std::array<std::wstring_view, 4> keyboardRows(
    Language language, bool uppercase, bool symbols) {
  if (symbols)
    return {L"1234567890", LR"(!"#$%&'()*+,)", LR"(-./:;<=>?@[\)", L"]^_`{|}~€£"};
  if (language == Language::English)
    return uppercase
        ? std::array<std::wstring_view, 4>{L"1234567890", L"QWERTYUIOP", L"ASDFGHJKL", L"ZXCVBNM.,"}
        : std::array<std::wstring_view, 4>{L"1234567890", L"qwertyuiop", L"asdfghjkl", L"zxcvbnm.,"};
  return uppercase
      ? std::array<std::wstring_view, 4>{L"1234567890", L"QWERTYUIOPĞÜ", L"ASDFGHJKLŞİ", L"ZXCVBNMÖÇ.,"}
      : std::array<std::wstring_view, 4>{L"1234567890", L"qwertyuıopğü", L"asdfghjklşi", L"zxcvbnmöç.,"};
}

struct KeyboardKey {
  float x, width;
  float center() const { return x + width * .5f; }
};

inline KeyboardKey keyboardKey(int row, int column, int count) {
  // Units are standard key widths. The same geometry drives focus and drawing.
  if (row < 4)
    return {(12.f - count) * .5f + column, 1.f};
  constexpr KeyboardKey footer[]{{3.f, 4.25f}, {7.25f, 1.45f}, {1.5f, 1.5f},
                                 {0.f, 1.5f}, {8.7f, 1.65f}, {10.35f, 1.65f}};
  return footer[column];
}

inline constexpr int keyboardFooterOrder[]{3, 2, 0, 1, 4, 5};

inline int nearestKeyboardKey(int row, int count, float x) {
  int best = 0;
  for (int i = 1; i < count; ++i) {
    const auto distance = [row, count, x](int column) {
      const auto key = keyboardKey(row, column, count);
      return std::abs(x - std::clamp(x, key.x, key.x + key.width));
    };
    const float candidate = distance(i), current = distance(best);
    if (candidate < current || (candidate == current &&
        std::abs(x - keyboardKey(row, i, count).center()) <
        std::abs(x - keyboardKey(row, best, count).center())))
      best = i;
  }
  return best;
}
} // namespace pad
