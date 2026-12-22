#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace pad {
enum class Language : unsigned char {
  Turkish = 0,
  English = 1,
  German = 2,
  French = 3,
  Spanish = 4,
  PortugueseBR = 5,
  Polish = 6,
  Russian = 7
};

inline constexpr int languageCount = 8;

inline constexpr std::array<Language, languageCount> supportedLanguages{{
    Language::English,
    Language::Turkish,
    Language::German,
    Language::French,
    Language::Spanish,
    Language::PortugueseBR,
    Language::Polish,
    Language::Russian,
}};

struct LanguageSetting {
  bool automatic = true;
  Language language = Language::English;
};

struct LfsCodepageChoice {
  unsigned lfsCodepage = 0;
  unsigned winCodepage = 1252;
};

const char *translateUi(const char *turkish, const char *english, Language language);

inline bool eqAsciiIgnoreCase(std::string_view a, std::string_view b) {
  if (a.size() != b.size())
    return false;
  for (size_t i = 0; i < a.size(); ++i) {
    const char ca = (a[i] >= 'A' && a[i] <= 'Z') ? char(a[i] + 32) : a[i];
    const char cb = (b[i] >= 'A' && b[i] <= 'Z') ? char(b[i] + 32) : b[i];
    if (ca != cb)
      return false;
  }
  return true;
}

inline bool eqWideAsciiIgnoreCase(std::wstring_view a, std::wstring_view b) {
  if (a.size() != b.size())
    return false;
  for (size_t i = 0; i < a.size(); ++i) {
    const wchar_t ca = (a[i] >= L'A' && a[i] <= L'Z') ? wchar_t(a[i] + 32) : a[i];
    const wchar_t cb = (b[i] >= L'A' && b[i] <= L'Z') ? wchar_t(b[i] + 32) : b[i];
    if (ca != cb)
      return false;
  }
  return true;
}

inline constexpr Language languageFromLfsCodepage(unsigned char codepage) {
  switch (codepage) {
  case 1: return Language::Polish;
  case 2: return Language::Turkish;
  case 5: return Language::Russian;
  default: return Language::English;
  }
}

inline bool detectOptionsSidebarLanguage(unsigned char codepage, unsigned itemValue,
                                         std::string_view rawCaption, Language &out) {
  if (codepage == 5) {
    out = Language::Russian;
    return true;
  }
  if (codepage == 2) {
    out = Language::Turkish;
    return true;
  }
  if ((itemValue == 1 && rawCaption == "Ses") ||
      (itemValue == 2 && rawCaption == "Ekran") ||
      (itemValue == 7 && rawCaption == "Kontroller") ||
      (itemValue == 8 && rawCaption == "Oyun")) {
    out = Language::Turkish;
    return true;
  }
  if ((itemValue == 7 && rawCaption == "Sterowanie") ||
      (itemValue == 8 && rawCaption == "Aplikacja")) {
    out = Language::Polish;
    return true;
  }
  if ((itemValue == 7 && rawCaption == "Steuerung") ||
      (itemValue == 8 && rawCaption == "Spiel") ||
      (itemValue == 9 && rawCaption == "Sonstige")) {
    out = Language::German;
    return true;
  }
  if ((itemValue == 2 && rawCaption == "Ecran") ||
      (itemValue == 8 && rawCaption == "Jeu") ||
      (itemValue == 9 && rawCaption == "Divers")) {
    out = Language::French;
    return true;
  }
  if ((itemValue == 2 && rawCaption == "Pantalla") ||
      (itemValue == 8 && rawCaption == "Juego") ||
      (itemValue == 9 && rawCaption == "Otros")) {
    out = Language::Spanish;
    return true;
  }
  if ((itemValue == 8 && rawCaption == "Simulador") ||
      (itemValue == 9 && rawCaption == "Diversos") ||
      (itemValue == 8 && rawCaption == "Jogo") ||
      (itemValue == 9 && rawCaption == "Outras")) {
    out = Language::PortugueseBR;
    return true;
  }
  if ((itemValue == 7 && rawCaption == "Controls") ||
      (itemValue == 8 && rawCaption == "Game") ||
      (itemValue == 9 && rawCaption == "Misc")) {
    out = Language::English;
    return true;
  }
  return false;
}

inline bool tryParseLfsCfgLanguage(std::string_view cfgText, Language &out) {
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
        if (eqAsciiIgnoreCase(val, "turkish"))
          out = Language::Turkish;
        else if (eqAsciiIgnoreCase(val, "deutsch") || eqAsciiIgnoreCase(val, "german"))
          out = Language::German;
        else if (eqAsciiIgnoreCase(val, "french") || eqAsciiIgnoreCase(val, "francais"))
          out = Language::French;
        else if (eqAsciiIgnoreCase(val, "castellano") || eqAsciiIgnoreCase(val, "latino") ||
                 eqAsciiIgnoreCase(val, "spanish"))
          out = Language::Spanish;
        else if (eqAsciiIgnoreCase(val, "brazilian") || eqAsciiIgnoreCase(val, "portuguese"))
          out = Language::PortugueseBR;
        else if (eqAsciiIgnoreCase(val, "polski") || eqAsciiIgnoreCase(val, "polish"))
          out = Language::Polish;
        else if (eqAsciiIgnoreCase(val, "russian"))
          out = Language::Russian;
        else
          out = Language::English;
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

inline LanguageSetting parseLanguageSetting(std::wstring_view value) {
  while (!value.empty() && (value.front() == L' ' || value.front() == L'\t'))
    value.remove_prefix(1);
  while (!value.empty() && (value.back() == L' ' || value.back() == L'\t'))
    value.remove_suffix(1);
  if (value.empty() || eqWideAsciiIgnoreCase(value, L"auto"))
    return {true, Language::English};
  if (eqWideAsciiIgnoreCase(value, L"en"))
    return {false, Language::English};
  if (eqWideAsciiIgnoreCase(value, L"tr"))
    return {false, Language::Turkish};
  if (eqWideAsciiIgnoreCase(value, L"de"))
    return {false, Language::German};
  if (eqWideAsciiIgnoreCase(value, L"fr"))
    return {false, Language::French};
  if (eqWideAsciiIgnoreCase(value, L"es"))
    return {false, Language::Spanish};
  if (eqWideAsciiIgnoreCase(value, L"pt-br") || eqWideAsciiIgnoreCase(value, L"pt"))
    return {false, Language::PortugueseBR};
  if (eqWideAsciiIgnoreCase(value, L"pl"))
    return {false, Language::Polish};
  if (eqWideAsciiIgnoreCase(value, L"ru"))
    return {false, Language::Russian};
  return {true, Language::English};
}

inline Language parseLanguage(std::wstring_view value) {
  if (value.empty())
    return Language::Turkish;
  const auto setting = parseLanguageSetting(value);
  return setting.automatic ? Language::Turkish : setting.language;
}

inline constexpr const wchar_t *languageKey(Language language) {
  switch (language) {
  case Language::Turkish: return L"tr";
  case Language::English: return L"en";
  case Language::German: return L"de";
  case Language::French: return L"fr";
  case Language::Spanish: return L"es";
  case Language::PortugueseBR: return L"pt-br";
  case Language::Polish: return L"pl";
  case Language::Russian: return L"ru";
  }
  return L"en";
}

inline constexpr const wchar_t *languageSettingKey(bool automatic, Language language) {
  return automatic ? L"auto" : languageKey(language);
}

inline constexpr const char *languageShortCode(Language language) {
  switch (language) {
  case Language::Turkish: return "TR";
  case Language::English: return "EN";
  case Language::German: return "DE";
  case Language::French: return "FR";
  case Language::Spanish: return "ES";
  case Language::PortugueseBR: return "PT-BR";
  case Language::Polish: return "PL";
  case Language::Russian: return "RU";
  }
  return "EN";
}

inline constexpr const char *languageNativeName(Language language) {
  switch (language) {
  case Language::Turkish: return "Türkçe";
  case Language::English: return "English";
  case Language::German: return "Deutsch";
  case Language::French: return "Français";
  case Language::Spanish: return "Español";
  case Language::PortugueseBR: return "Português (BR)";
  case Language::Polish: return "Polski";
  case Language::Russian: return "Русский";
  }
  return "English";
}

inline constexpr const char *keyboardLayoutName(Language language) {
  switch (language) {
  case Language::Turkish: return "Türkçe Q";
  case Language::English: return "English QWERTY";
  case Language::German: return "Deutsch QWERTZ";
  case Language::French: return "Français AZERTY";
  case Language::Spanish: return "Español QWERTY";
  case Language::PortugueseBR: return "Português QWERTY";
  case Language::Polish: return "Polski QWERTY";
  case Language::Russian: return "Русский ЙЦУКЕН";
  }
  return "English QWERTY";
}

inline LfsCodepageChoice chooseLfsCodepage(std::wstring_view text, Language activeLanguage) {
  bool hasCyrillic = false;
  bool hasTurkish = false;
  bool hasPolish = false;
  bool hasNonAscii = false;
  for (wchar_t ch : text) {
    if (ch >= 0x80)
      hasNonAscii = true;
    if (ch >= 0x0400 && ch <= 0x04FF) {
      hasCyrillic = true;
      break;
    }
    if (ch == L'ğ' || ch == L'Ğ' || ch == L'ş' || ch == L'Ş' ||
        ch == L'ı' || ch == L'İ') {
      hasTurkish = true;
    } else if (ch == L'Ą' || ch == L'ą' || ch == L'Ć' || ch == L'ć' ||
               ch == L'Ę' || ch == L'ę' || ch == L'Ł' || ch == L'ł' ||
               ch == L'Ń' || ch == L'ń' || ch == L'Ś' || ch == L'ś' ||
               ch == L'Ź' || ch == L'ź' || ch == L'Ż' || ch == L'ż') {
      hasPolish = true;
    }
  }
  if (hasCyrillic)
    return {5, 1251};
  if (hasTurkish)
    return {2, 1254};
  if (hasPolish)
    return {1, 1250};
  if (hasNonAscii) {
    if (activeLanguage == Language::Russian)
      return {5, 1251};
    if (activeLanguage == Language::Turkish)
      return {2, 1254};
    if (activeLanguage == Language::Polish)
      return {1, 1250};
  }
  return {0, 1252};
}

struct LocalizedText {
  const char *turkish = nullptr;
  const char *english = nullptr;

  const char *get(Language language) const {
    return translateUi(turkish, english, language);
  }
};

inline constexpr std::array<std::wstring_view, 4> keyboardRows(
    Language language, bool uppercase, bool symbols) {
  if (symbols)
    return {L"1234567890", LR"(!"#$%&'()*+,)", LR"(-./:;<=>?@[\)", L"]^_`{|}~€£"};
  switch (language) {
  case Language::Turkish:
    return uppercase
        ? std::array<std::wstring_view, 4>{L"1234567890", L"QWERTYUIOPĞÜ", L"ASDFGHJKLŞİ", L"ZXCVBNMÖÇ.,"}
        : std::array<std::wstring_view, 4>{L"1234567890", L"qwertyuıopğü", L"asdfghjklşi", L"zxcvbnmöç.,"};
  case Language::German:
    return uppercase
        ? std::array<std::wstring_view, 4>{L"1234567890", L"QWERTZUIOPÜ", L"ASDFGHJKLÖÄ", L"YXCVBNMß.,"}
        : std::array<std::wstring_view, 4>{L"1234567890", L"qwertzuiopü", L"asdfghjklöä", L"yxcvbnmß.,"};
  case Language::French:
    return uppercase
        ? std::array<std::wstring_view, 4>{L"1234567890", L"AZERTYUIOPÉÈ", L"QSDFGHJKLMÀÙ", L"WXCVBNÇ.,'"}
        : std::array<std::wstring_view, 4>{L"1234567890", L"azertyuiopéè", L"qsdfghjklmàù", L"wxcvbnç.,'"};
  case Language::Spanish:
    return uppercase
        ? std::array<std::wstring_view, 4>{L"1234567890", L"QWERTYUIOPÁÉ", L"ASDFGHJKLÑÍÓ", L"ZXCVBNMÚÜ.,"}
        : std::array<std::wstring_view, 4>{L"1234567890", L"qwertyuiopáé", L"asdfghjklñíó", L"zxcvbnmúü.,"};
  case Language::PortugueseBR:
    return uppercase
        ? std::array<std::wstring_view, 4>{L"1234567890", L"QWERTYUIOPÁÉ", L"ASDFGHJKLÇÃÕ", L"ZXCVBNMÍÓÚ.,"}
        : std::array<std::wstring_view, 4>{L"1234567890", L"qwertyuiopáé", L"asdfghjklçãõ", L"zxcvbnmíóú.,"};
  case Language::Polish:
    return uppercase
        ? std::array<std::wstring_view, 4>{L"1234567890", L"QWERTYUIOPĄĆ", L"ASDFGHJKLĘŁŃ", L"ZXCVBNMÓŚŹŻ"}
        : std::array<std::wstring_view, 4>{L"1234567890", L"qwertyuiopąć", L"asdfghjklęłń", L"zxcvbnmóśźż"};
  case Language::Russian:
    return uppercase
        ? std::array<std::wstring_view, 4>{L"1234567890", L"ЙЦУКЕНГШЩЗХЪ", L"ФЫВАПРОЛДЖЭЁ", L"ЯЧСМИТЬБЮ.,"}
        : std::array<std::wstring_view, 4>{L"1234567890", L"йцукенгшщзхъ", L"фывапролджэё", L"ячсмитьбю.,"};
  default:
    return uppercase
        ? std::array<std::wstring_view, 4>{L"1234567890", L"QWERTYUIOP", L"ASDFGHJKL", L"ZXCVBNM.,"}
        : std::array<std::wstring_view, 4>{L"1234567890", L"qwertyuiop", L"asdfghjkl", L"zxcvbnm.,"};
  }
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
