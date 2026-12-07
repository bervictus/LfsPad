#include "runtime_state.hpp"
#include <algorithm>
#include <cstdio>

namespace pad {
std::string utf8(const std::wstring &s) {
  int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0,
                              nullptr, nullptr);
  std::string out(n, 0);
  WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n,
                      nullptr, nullptr);
  return out;
}
std::string profileCaption() {
  if (!profiles.current().name.empty())
    return utf8(profiles.current().name);
  if (!profiles.active)
    return text("Varsayılan", "Default");
  return std::string(text("Oyuncu ", "Player ")) + std::to_string(profiles.active + 1);
}

void finishProfileName(bool apply) {
  if (apply) {
    profiles.current().name = normalizeProfileName(profileNameDraft);
    profiles.enabled = true;
  }
  profileNaming = false;
  blockMenuInput();
}

void moveKeyboard(KeyboardSelection &keys, const bool (&nav)[4], bool next) {
  const auto rows = keyboardRows(cfg.language, keys.upper, keys.symbols);
  const auto columns = [&](int row) { return row == 4 ? 6 : int(rows[row].size()); };
  keys.col = std::clamp(keys.col, 0, columns(keys.row) - 1);
  if (nav[0] != nav[1]) {
    if (keys.preferredX < 0)
      keys.preferredX = keyboardKey(keys.row, keys.col, columns(keys.row)).center();
    keys.row = (keys.row + (nav[0] ? 4 : 1)) % 5;
    keys.col = nearestKeyboardKey(keys.row, columns(keys.row), keys.preferredX);
  }
  if (nav[2] != (nav[3] || next)) {
    const int count = columns(keys.row), step = nav[2] ? count - 1 : 1;
    if (keys.row < 4)
      keys.col = (keys.col + step) % count;
    else {
      const auto position = std::find(std::begin(keyboardFooterOrder),
                                      std::end(keyboardFooterOrder), keys.col);
      keys.col = keyboardFooterOrder[(position - std::begin(keyboardFooterOrder) + step) % count];
    }
    keys.preferredX = -1;
  }
}

void closeGameKeyboard(bool submit) {
  if (submit || gameTextEntry)
    simKey(submit ? "enter" : "esc");
  keyboard = manualKeyboard = false;
  dismissedText = true;
  blockMenuInput();
}

void keyAction() {
  auto &keys = profileNaming ? profileKeys : gameKeys;
  const auto rows = keyboardRows(cfg.language, keys.upper, keys.symbols);
  const auto insert = [&](wchar_t key) {
    if (!profileNaming)
      character(key);
    else if (profileNameDraft.size() < profileNameLimit && profileNameCharacter(key))
      profileNameDraft += key;
  };
  if (keys.row < 4) {
    insert(rows[keys.row][keys.col]);
    return;
  }
  switch (keys.col) {
  case 0:
    insert(L' ');
    break;
  case 1:
    if (!profileNaming)
      localKey(VK_BACK);
    else if (!profileNameDraft.empty())
      profileNameDraft.pop_back();
    break;
  case 2:
    keys.upper = !keys.upper;
    keys.preferredX = -1;
    break;
  case 3:
    keys.symbols = !keys.symbols;
    keys.preferredX = -1;
    break;
  case 4:
  case 5:
    if (profileNaming)
      finishProfileName(keys.col == 4);
    else
      closeGameKeyboard(keys.col == 4);
    break;
  }
}
bool selectClickedKey(KeyboardSelection &keys, OverlayClick click) {
  const int key = int(click) - int(OverlayClick::KeyboardFirst);
  if (key < 0 || key >= 60)
    return false;
  keys.row = key / 12;
  keys.col = key % 12;
  keys.preferredX = -1;
  return true;
}
void drawKeyboard(float width, float height) {
  const auto &keys = profileNaming ? profileKeys : gameKeys;
  const float cw = std::min((width - 44) / 12, 68.f);
  const float ch = std::clamp(height * .062f, 29.f, 54.f);
  const float w = cw * 12 + 28, l = (width - w) / 2;
  const float h = ch * 5 + (profileNaming ? 100.f : 70.f);
  const float t = keyboardTopPosition(height, h, !profileNaming && activeTextRectValid,
                                      activeTextRect);
  panel(l, t, l + w, t + h);
  nextOverlayShield = hitRect({l, t}, {l + w, t + h});
  char hint[160];
  if (profileNaming)
    std::snprintf(hint, sizeof(hint), "%s", text("Profil adı", "Profile name"));
  else
    std::snprintf(hint, sizeof(hint), "%s", text("Türkçe Q", "English QWERTY"));
  label(l + 16, t + 10, hint);
  std::snprintf(hint, sizeof(hint), text("%s Sil   %s Büyük/küçük   %s Tamam", "%s Delete   %s Change case   %s Done"),
                profileNaming ? buttonCaption(PadX) : bindingName(Secondary),
                profileNaming ? buttonCaption(PadY) : bindingName(Keyboard),
                profileNaming ? buttonCaption(PadStart) : bindingName(Menu));
  const float hintWidth = ImGui::CalcTextSize(hint).x;
  if (hintWidth + 180 < w)
    label(l + w - 16 - hintWidth, t + 10, hint, IM_COL32(192, 205, 220, 255));
  const auto rows = keyboardRows(cfg.language, keys.upper, keys.symbols);
  auto d = ImGui::GetForegroundDrawList();
  for (int row = 0; row < 5; ++row) {
    int count = row == 4 ? 6 : int(rows[row].size());
    for (int col = 0; col < count; ++col) {
      const auto key = keyboardKey(row, col, count);
      const float x = l + 14 + key.x * cw, y = t + 41 + row * ch, cell = key.width * cw;
      const bool selectedKey = row == keys.row && col == keys.col;
      const bool done = row == 4 && col == 4;
      const ImVec2 from{x + 3, y + 3}, to{x + cell - 3, y + ch - 3};
      const int index = row * 12 + col;
      nextOverlayTargets[index + 2] = {hitRect(from, to),
          OverlayClick(int(OverlayClick::KeyboardFirst) + index)};
      d->AddRectFilled(from, to, selectedKey ? IM_COL32(35, 120, 101, 255)
                          : done ? IM_COL32(33, 75, 83, 255) : IM_COL32(45, 53, 66, 255), 6);
      if (selectedKey)
        d->AddRect(from, to, IM_COL32(119, 244, 207, 255), 6, 0, 2);
      const char *special[] = {text("Boşluk", "Space"), text("Sil", "Delete"),
                               keys.upper ? "AA" : "Aa", keys.symbols ? "ABC" : "#+=",
                               text("Tamam", "Done"), text("İptal", "Cancel")};
      const auto caption = row == 4 ? std::string(special[col])
                                    : utf8(std::wstring(1, rows[row][col]));
      const bool available = !profileNaming || row == 4 || profileNameCharacter(rows[row][col]);
      const auto size = ImGui::CalcTextSize(caption.c_str());
      label(x + (cell - size.x) * .5f, y + (ch - size.y) * .5f, caption.c_str(),
            available ? IM_COL32_WHITE : IM_COL32(145, 155, 165, 255));
    }
  }
  if (profileNaming) {
    const auto draft = profileNameDraft.empty() ? profileCaption() : utf8(profileNameDraft);
    label(l + 20, t + 64 + ch * 5, draft.c_str());
    char length[16];
    std::snprintf(length, sizeof(length), "%u/%u", unsigned(profileNameDraft.size()),
                  unsigned(profileNameLimit));
    label(l + w - 20 - ImGui::CalcTextSize(length).x, t + 64 + ch * 5, length);
  }
}
} // namespace pad
