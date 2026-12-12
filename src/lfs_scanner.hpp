#pragma once
#include "lfs_profile.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace pad {
inline std::uint32_t readLe32(const unsigned char *p) {
  std::uint32_t v = 0;
  std::memcpy(&v, p, sizeof(v));
  return v;
}

inline std::uint16_t readLe16(const unsigned char *p) {
  std::uint16_t v = 0;
  std::memcpy(&v, p, sizeof(v));
  return v;
}

inline std::vector<std::size_t> findPatternMatches(const unsigned char *buf, std::size_t len,
                                                     const int *pattern, std::size_t patLen,
                                                     std::size_t maxHits = 8) {
  std::vector<std::size_t> hits;
  if (!buf || !pattern || !patLen || len < patLen)
    return hits;
  const std::size_t limit = len - patLen;
  for (std::size_t i = 0; i <= limit; ++i) {
    bool ok = true;
    for (std::size_t j = 0; j < patLen; ++j) {
      if (pattern[j] >= 0 && buf[i + j] != static_cast<unsigned char>(pattern[j])) {
        ok = false;
        break;
      }
    }
    if (ok) {
      hits.push_back(i);
      if (hits.size() >= maxHits)
        break;
    }
  }
  return hits;
}

inline bool findPeTextSection(const unsigned char *image, std::size_t imageSize,
                              std::uintptr_t &textRva, std::size_t &textSize,
                              std::uintptr_t &imageBaseVa) {
  if (!image || imageSize < 0x100)
    return false;
  if (readLe16(image) != 0x5A4D) // 'MZ'
    return false;
  const std::uint32_t peOff = readLe32(image + 0x3C);
  if (peOff < 0x40 || peOff > imageSize - 0xF8)
    return false;
  if (readLe32(image + peOff) != 0x00004550) // 'PE\0\0'
    return false;
  const std::uint16_t machine = readLe16(image + peOff + 4);
  const std::uint16_t numSections = readLe16(image + peOff + 6);
  const std::uint16_t optSize = readLe16(image + peOff + 20);
  if (machine != 0x014C || optSize < 0x60)
    return false;
  const std::size_t optOff = std::size_t(peOff) + 24;
  if (optOff + optSize > imageSize || readLe16(image + optOff) != 0x010B) // PE32
    return false;
  imageBaseVa = readLe32(image + optOff + 28);
  const std::uint32_t sizeOfImage = readLe32(image + optOff + 56);
  if (sizeOfImage > imageSize)
    return false;
  const std::size_t secTableOff = optOff + optSize;
  if (secTableOff + std::size_t(numSections) * 40 > imageSize)
    return false;
  for (std::uint16_t i = 0; i < numSections; ++i) {
    const unsigned char *sec = image + secTableOff + std::size_t(i) * 40;
    if (std::memcmp(sec, ".text\0\0\0", 8) == 0) {
      const std::uint32_t vsize = readLe32(sec + 8);
      const std::uint32_t va = readLe32(sec + 12);
      const std::uint32_t rsize = readLe32(sec + 16);
      const std::size_t span = std::max(std::size_t(vsize), std::size_t(rsize));
      if (!va || !span || std::size_t(va) + span > imageSize)
        return false;
      textRva = va;
      textSize = std::min(std::size_t(vsize ? vsize : rsize), imageSize - std::size_t(va));
      return textSize >= 0x100;
    }
  }
  return false;
}

inline bool discoverLfsProfileFromImage(const unsigned char *image, std::size_t imageSize,
                                        std::uintptr_t runtimeBaseVa, LfsBuildProfile &out) {
  out = {};
  std::uintptr_t textRva = 0, headerBaseVa = 0;
  std::size_t textSize = 0;
  if (!findPeTextSection(image, imageSize, textRva, textSize, headerBaseVa))
    return false;
  const std::uintptr_t baseVa = runtimeBaseVa ? runtimeBaseVa : headerBaseVa;
  const unsigned char *text = image + textRva;

  auto isCodeRva = [&](std::uintptr_t rva) -> bool {
    return rva >= textRva && rva < textRva + textSize;
  };
  auto isDataRva = [&](std::uintptr_t rva) -> bool {
    return rva > 0 && rva < imageSize && !isCodeRva(rva);
  };
  auto vaToRva = [&](std::uint32_t va, std::uintptr_t &rvaOut) -> bool {
    if (va < baseVa || std::uintptr_t(va) - baseVa >= imageSize)
      return false;
    rvaOut = std::uintptr_t(va) - baseVa;
    return true;
  };
  auto followRel32 = [&](std::uintptr_t callInstrRva, std::uintptr_t &targetOut) -> bool {
    if (!isCodeRva(callInstrRva) || callInstrRva + 5 > textRva + textSize)
      return false;
    if (image[callInstrRva] != 0xE8)
      return false;
    std::int32_t rel = 0;
    std::memcpy(&rel, image + callInstrRva + 1, sizeof(rel));
    const std::int64_t dst = std::int64_t(callInstrRva) + 5 + std::int64_t(rel);
    if (dst < std::int64_t(textRva) || dst >= std::int64_t(textRva + textSize))
      return false;
    targetOut = std::uintptr_t(dst);
    return true;
  };

  // Anchor 1: optionsRender
  static constexpr int patOptionsRender[] = {
      0x55, 0x8B, 0xEC, 0x56, 0x8B, 0x75, 0x08, 0x80, 0x7E, 0x08, 0x00, 0x74, 0x1C, 0x8B,
      0xCE, 0xE8, -1,   -1,   -1,   -1,   0x8B, 0x46, 0x04, 0x85, 0xC0, 0x75, 0x59, 0x39,
      0x46, 0x24, 0x75, 0x3B, 0x56, 0xE8, -1,   -1,   -1,   -1,   0x83, 0xC4, 0x04};
  const auto renderHits =
      findPatternMatches(text, textSize, patOptionsRender, std::size(patOptionsRender), 2);
  if (renderHits.size() != 1)
    return false;
  const std::uintptr_t optionsRender = textRva + renderHits[0];

  std::uintptr_t windowClose = 0;
  if (!followRel32(optionsRender + 0x21, windowClose))
    return false;

  // Locate optionsDisplayed + optionsRoot + optionsSelectOperand inside optionsRender prologue
  const std::size_t scanOff = renderHits[0] + 0x26;
  const std::size_t scanLen = std::min<std::size_t>(0x60, textSize - scanOff);

  static constexpr int patDisplayed[] = {
      0xA1, -1, -1, -1, -1, 0xC7, 0x05, -1, -1, -1, -1, 0x00, 0x00, 0x00, 0x00};
  const auto dispHits = findPatternMatches(text + scanOff, scanLen, patDisplayed,
                                           std::size(patDisplayed), 2);
  if (dispHits.empty())
    return false;
  std::uintptr_t optionsDisplayed = 0;
  if (!vaToRva(readLe32(text + scanOff + dispHits[0] + 7), optionsDisplayed) ||
      !isDataRva(optionsDisplayed))
    return false;

  static constexpr int patRootAndSelect[] = {
      0xC7, 0x05, -1, -1, -1, -1, 0x00, 0x00, 0x00, 0x00, 0x33,
      0xC0, 0x5E, 0x5D, 0xC3, 0x8B, 0xCE, 0xE8, -1, -1, -1, -1};
  const auto rootHits = findPatternMatches(text + scanOff, scanLen, patRootAndSelect,
                                           std::size(patRootAndSelect), 2);
  if (rootHits.size() != 1)
    return false;
  std::uintptr_t optionsRoot = 0;
  if (!vaToRva(readLe32(text + scanOff + rootHits[0] + 2), optionsRoot) ||
      !isDataRva(optionsRoot))
    return false;
  const std::uintptr_t optionsSelectCall = textRva + scanOff + rootHits[0] + 17;
  const std::uintptr_t optionsSelectOperand = optionsSelectCall + 1;
  std::uintptr_t optionsSelect = 0;
  if (!followRel32(optionsSelectCall, optionsSelect))
    return false;

  // Inspect optionsSelect for optionsSelected & windowAttachChild
  static constexpr int patSelectPrefix[] = {
      0x56, 0x8B, 0xF1, 0x8B, 0x46, 0x24, 0xA3, -1, -1, -1, -1, 0xA3,
      -1,   -1,   -1,   -1,   0x8B, 0x46, 0x24, 0x48, 0x83, 0xF8, 0x08, 0x0F, 0x87};
  if (optionsSelect + 0x58 > textRva + textSize ||
      findPatternMatches(image + optionsSelect, std::size(patSelectPrefix), patSelectPrefix,
                         std::size(patSelectPrefix), 1).empty())
    return false;
  std::uintptr_t optionsSelected = 0, optionsDisplayedCheck = 0;
  if (!vaToRva(readLe32(image + optionsSelect + 7), optionsSelected) ||
      !vaToRva(readLe32(image + optionsSelect + 12), optionsDisplayedCheck) ||
      !isDataRva(optionsSelected) || optionsDisplayedCheck != optionsDisplayed)
    return false;
  static constexpr int patAttach[] = {0x8B, 0xD0, 0x8B, 0xCE, 0xE8, -1, -1, -1, -1};
  const auto attachHits = findPatternMatches(image + optionsSelect + 0x18, 0x40, patAttach,
                                             std::size(patAttach), 2);
  if (attachHits.empty())
    return false;
  std::uintptr_t windowAttachChild = 0;
  if (!followRel32(optionsSelect + 0x18 + attachHits[0] + 4, windowAttachChild))
    return false;

  // Inspect optionsRender category button loop for optionsNativeSelect, colours, buttonAdd
  const std::size_t catOff = std::min<std::size_t>(renderHits[0] + 0x70, textSize);
  const std::size_t catLen = std::min<std::size_t>(0x1E0, textSize - catOff);
  static constexpr int patCategoryLoop[] = {
      0x68, -1, -1, -1, -1, 0xBF, -1, -1, -1, -1, 0xBB, -1, -1, -1, -1, 0x8B, 0xC7,
      0x0F, 0x45, 0xC3, 0x50, 0x6A, 0x04, 0x6A, 0x00, 0x6A, 0x00, 0xFF, 0x35, -1, -1,
      -1,   -1,   0x51, 0x8B, 0xCE, 0xC7, 0x04, 0x24, 0x66, 0x66, 0x26, 0xBF, 0xE8,
      -1,   -1,   -1,   -1};
  const auto catHits = findPatternMatches(text + catOff, catLen, patCategoryLoop,
                                          std::size(patCategoryLoop), 2);
  if (catHits.empty())
    return false;
  const unsigned char *catPtr = text + catOff + catHits[0];
  std::uintptr_t optionsNativeSelect = 0, selectedColour = 0, paletteNormal = 0, buttonAdd = 0;
  if (!vaToRva(readLe32(catPtr + 1), optionsNativeSelect) || !isCodeRva(optionsNativeSelect) ||
      !vaToRva(readLe32(catPtr + 6), selectedColour) || !isDataRva(selectedColour) ||
      !vaToRva(readLe32(catPtr + 11), paletteNormal) || !isDataRva(paletteNormal))
    return false;
  if (paletteNormal <= selectedColour || paletteNormal - selectedColour != 0x50)
    return false;
  const std::uintptr_t paletteBlack = selectedColour - 4;
  const std::uintptr_t paletteHeader = paletteNormal - 8;
  if (!isDataRva(paletteBlack) || !isDataRva(paletteHeader) ||
      !followRel32(textRva + catOff + catHits[0] + 43, buttonAdd))
    return false;

  // Follow buttonAdd for buttonCount, buttonTable, buttonRegister
  static constexpr int patButtonAdd[] = {
      0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x51, 0xA1, -1, -1, -1, -1, 0x56,
      0x8B, 0xF1, 0x3D, 0x00, 0x04, 0x00, 0x00, 0x74, -1, 0xF3, 0x0F, 0x10, 0x45,
      0x08, 0x6B, 0xC8, 0x34, 0x8B, 0x45, 0x0C, 0x81, 0xC1, -1, -1, -1, -1};
  if (buttonAdd + 0xB0 > textRva + textSize ||
      findPatternMatches(image + buttonAdd, std::size(patButtonAdd), patButtonAdd,
                         std::size(patButtonAdd), 1).empty())
    return false;
  std::uintptr_t buttonCount = 0, buttonTable = 0, buttonRegister = 0;
  if (!vaToRva(readLe32(image + buttonAdd + 8), buttonCount) || !isDataRva(buttonCount) ||
      !vaToRva(readLe32(image + buttonAdd + 35), buttonTable) || !isDataRva(buttonTable))
    return false;
  static constexpr int patRegCall[] = {0xFF, 0x05, -1, -1, -1, -1, 0xE8, -1, -1, -1, -1};
  const auto regHits = findPatternMatches(image + buttonAdd + 0x40, 0x70, patRegCall,
                                          std::size(patRegCall), 4);
  for (std::size_t hit : regHits) {
    std::uintptr_t countCheck = 0;
    if (vaToRva(readLe32(image + buttonAdd + 0x40 + hit + 2), countCheck) &&
        countCheck == buttonCount &&
        followRel32(buttonAdd + 0x40 + hit + 6, buttonRegister))
      break;
  }
  if (!buttonRegister)
    return false;

  // Anchor 2: openOptions -> windowMouse, optionsWindow, optionsRenderOperand
  const std::uint32_t renderVa = std::uint32_t(baseVa + optionsRender);
  const std::uint32_t windowVa = std::uint32_t(baseVa + optionsRoot + 4);
  const int patOpenOptions[] = {
      0x51, 0x68, -1,   -1,   -1,   -1,   0x68, -1,   -1,   -1,   -1,
      0x8B, 0xD1, 0xB9,
      int(windowVa & 0xFF), int((windowVa >> 8) & 0xFF),
      int((windowVa >> 16) & 0xFF), int((windowVa >> 24) & 0xFF),
      0x68,
      int(renderVa & 0xFF), int((renderVa >> 8) & 0xFF),
      int((renderVa >> 16) & 0xFF), int((renderVa >> 24) & 0xFF),
      0xE8, -1, -1, -1, -1, 0x83, 0xC4, 0x14};
  const auto openHits =
      findPatternMatches(text, textSize, patOpenOptions, std::size(patOpenOptions), 2);
  if (openHits.size() != 1)
    return false;
  std::uintptr_t windowMouse = 0;
  if (!vaToRva(readLe32(text + openHits[0] + 2), windowMouse) || !isCodeRva(windowMouse))
    return false;
  const std::uintptr_t optionsWindow = optionsRoot + 4;
  const std::uintptr_t optionsRenderOperand = textRva + openHits[0] + 19;
  if (image[optionsRenderOperand - 1] != 0x68 || image[optionsSelectOperand - 1] != 0xE8)
    return false;

  // Anchor 3: windowKey & modal
  const std::uint32_t mouseVa = std::uint32_t(baseVa + windowMouse);
  const int patWindowKeyModal[] = {
      0x68,
      int(mouseVa & 0xFF), int((mouseVa >> 8) & 0xFF),
      int((mouseVa >> 16) & 0xFF), int((mouseVa >> 24) & 0xFF),
      0x68, -1,   -1,   -1,   -1,   0x0F, 0x11, 0x07, 0x68, -1,   -1,
      -1,   -1,   0x8B, 0xCF, 0x0F, 0x11, 0x47, 0x10, 0xE8, -1,   -1,
      -1,   -1,   0x83, 0xC4, 0x14, 0x89, 0x3D, -1,   -1,   -1,   -1};
  const auto keyHits =
      findPatternMatches(text, textSize, patWindowKeyModal, std::size(patWindowKeyModal), 2);
  if (keyHits.size() != 1)
    return false;
  std::uintptr_t windowKey = 0, modal = 0;
  if (!vaToRva(readLe32(text + keyHits[0] + 6), windowKey) || !isCodeRva(windowKey) ||
      !vaToRva(readLe32(text + keyHits[0] + 34), modal) || !isDataRva(modal))
    return false;

  // Anchor 4 (optional): exitFlag referencing windowClose
  static constexpr int patExitFlag[] = {
      0x83, 0x7F, 0x04, 0x00, 0x0F, 0x85, -1,   -1,   -1,   -1,   0x83, 0x3D,
      -1,   -1,   -1,   -1,   0x00, 0x74, 0x09, 0x57, 0xE8, -1,   -1,   -1,   -1};
  const auto exitHits = findPatternMatches(text, textSize, patExitFlag, std::size(patExitFlag), 8);
  std::uintptr_t exitFlag = 0;
  bool exitConflict = false;
  for (std::size_t hit : exitHits) {
    std::uintptr_t callTarget = 0, flagCandidate = 0;
    if (followRel32(textRva + hit + 20, callTarget) && callTarget == windowClose &&
        vaToRva(readLe32(text + hit + 12), flagCandidate) && isDataRva(flagCandidate)) {
      if (!exitFlag)
        exitFlag = flagCandidate;
      else if (exitFlag != flagCandidate)
        exitConflict = true;
    }
  }
  if (exitConflict)
    exitFlag = 0;

  // Anchor 5 (optional): raceMenuCallback (in-race ESC / pause menu)
  static constexpr int patRaceMenu[] = {
      0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x88, 0x00, 0x00, 0x00, 0x56,
      0x0F, 0xB6, 0x35, -1,   -1,   -1,   -1,   0xC6, 0x05, -1,
      -1,   -1,   -1,   0x00, 0xE8, -1,   -1,   -1,   -1,   0x8B,
      0x4D, 0x10, 0x49, 0x83, 0xF9, 0x0D, 0x0F, 0x87, -1,   -1,
      -1,   -1,   0xFF, 0x24, 0x8D, -1,   -1,   -1,   -1};
  const auto raceHits =
      findPatternMatches(text, textSize, patRaceMenu, std::size(patRaceMenu), 2);
  std::uintptr_t raceMenuCallback = 0;
  if (raceHits.size() == 1) {
    std::uintptr_t flagA = 0, flagB = 0, helperTarget = 0;
    const std::uintptr_t candidate = textRva + raceHits[0];
    if (vaToRva(readLe32(text + raceHits[0] + 13), flagA) && isDataRva(flagA) &&
        vaToRva(readLe32(text + raceHits[0] + 19), flagB) && flagB == flagA &&
        followRel32(candidate + 24, helperTarget))
      raceMenuCallback = candidate;
  }

  // Anchor 6 (optional): mainMenuCallback
  static constexpr int patMainMenu[] = {
      0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x51, 0x8B, 0x45, 0x10,
      0x48, 0xC7, 0x05, -1,   -1,   -1,   -1,   0x10, 0x00, 0x00,
      0x00, 0xC7, 0x05, -1,   -1,   -1,   -1,   0x0C, 0x00, 0x00,
      0x00, 0x56, 0x83, 0xF8, 0x07, 0x0F, 0x87, -1,   -1,   -1,
      -1,   0xFF, 0x24, 0x85, -1,   -1,   -1,   -1};
  const auto mainHits =
      findPatternMatches(text, textSize, patMainMenu, std::size(patMainMenu), 2);
  std::uintptr_t mainMenuCallback = 0;
  if (mainHits.size() == 1) {
    std::uintptr_t d1 = 0, d2 = 0;
    if (vaToRva(readLe32(text + mainHits[0] + 13), d1) && isDataRva(d1) &&
        vaToRva(readLe32(text + mainHits[0] + 23), d2) && isDataRva(d2))
      mainMenuCallback = textRva + mainHits[0];
  }

  // Optional screen, list, controls, text-dialog, and garage AoB anchors.
  auto findUniquePrologue = [&](const int *pat, std::size_t patLen) -> std::uintptr_t {
    const auto hits = findPatternMatches(text, textSize, pat, patLen, 2);
    if (hits.size() != 1)
      return 0;
    const std::uintptr_t rva = textRva + hits[0];
    return isCodeRva(rva) ? rva : 0;
  };
  auto findUniqueImm32Rva = [&](const int *pat, std::size_t patLen, std::size_t immOffset,
                                bool expectData) -> std::uintptr_t {
    const auto hits = findPatternMatches(text, textSize, pat, patLen, 2);
    if (hits.size() != 1)
      return 0;
    std::uintptr_t rva = 0;
    if (!vaToRva(readLe32(text + hits[0] + immOffset), rva))
      return 0;
    return (expectData ? isDataRva(rva) : isCodeRva(rva)) ? rva : 0;
  };

#define LFS_PAT_LE32(v)                                                                 \
  int((v) & 0xFF), int(((v) >> 8) & 0xFF), int(((v) >> 16) & 0xFF), int(((v) >> 24) & 0xFF)

  const std::uint32_t modalVa = std::uint32_t(baseVa + modal);
  const std::uint32_t selectedColourVa = std::uint32_t(baseVa + selectedColour);
  const std::uint32_t paletteBlackVa = std::uint32_t(baseVa + paletteBlack);
  const std::uint32_t buttonTableVa = std::uint32_t(baseVa + buttonTable);
  const std::uint32_t buttonCountVa = std::uint32_t(baseVa + buttonCount);

  static constexpr int patModsList[] = {
      0x55, 0x8B, 0xEC, 0xA1, -1,   -1,   -1,   -1,   0x85, 0xC0, 0x74, 0x4D, 0x8B, 0x4D,
      0x10, 0x3B, 0x0D, -1,   -1,   -1,   -1,   0x7D, 0x42, 0x56, 0x69, 0xF1, 0xC4, 0x00,
      0x00, 0x00, 0x03, 0xF0, 0x80, 0x7E, 0x03, 0x00, 0x75, 0x32, 0x8D, 0x4E, 0x04};
  const std::uintptr_t modsListCallback =
      findUniquePrologue(patModsList, std::size(patModsList));

  static constexpr int patReplaysList[] = {
      0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x81, 0xEC, 0xB4, 0x00, 0x00,
      0x00, 0x53, 0x8B, 0x5D, 0x10, 0x56, 0x57, 0x8B, 0x7D, 0x08, 0x39,
      0x5F, 0x3C, 0x75, 0x14, 0x6A, 0x00, 0x6A, 0x00, 0x57, 0xE8};
  const std::uintptr_t replaysListCallback =
      findUniquePrologue(patReplaysList, std::size(patReplaysList));

  static constexpr int patServersList[] = {
      0x55, 0x8B, 0xEC, 0x53, 0x8B, 0x5D, 0x08, 0x57, 0x80, 0x7B, 0x34, 0x00, 0x74, 0x21,
      0xE8, -1,   -1,   -1,   -1,   0x8B, 0xCB, 0xE8, -1,   -1,   -1,   -1,   0x33, 0xD2,
      0x6A, 0x02, 0x6A, 0x00, 0x8D, 0x4A, 0x60, 0xE8, -1,   -1,   -1,   -1,   0x83, 0xC4,
      0x08, 0xC6, 0x43, 0x34, 0x00, 0x69, 0x7D, 0x10, 0x94, 0x00, 0x00, 0x00};
  const std::uintptr_t serversListCallback =
      findUniquePrologue(patServersList, std::size(patServersList));

  static constexpr int patControlsTab[] = {
      0x55, 0x8B, 0xEC, 0x8B, 0x45, 0x10, 0xA3, -1,   -1,   -1,   -1, 0x8B,
      0x45, 0x08, 0xC7, 0x40, 0x34, 0xFF, 0xFF, 0xFF, 0xFF, 0x5D, 0xC3};
  const std::uintptr_t controlsTabCallback =
      findUniquePrologue(patControlsTab, std::size(patControlsTab));

  static constexpr int patControlsAssign[] = {
      0x55, 0x8B, 0xEC, 0x8B, 0x4D, 0x08, 0x33, 0xD2, 0x8B, 0x45, 0x10, 0x89, 0x41,
      0x2C, 0x66, 0x90, 0x80, 0xBA, -1,   -1,   -1,   -1,   0x00, 0x0F, 0x95, 0xC0,
      0x88, 0x44, 0x11, 0x3C, 0x42, 0x81, 0xFA, 0xA0, 0x05, 0x00, 0x00};
  const std::uintptr_t controlsAssignCallback =
      findUniquePrologue(patControlsAssign, std::size(patControlsAssign));

  const int patNativeTextDialog[] = {
      0x0F, 0x45, 0xC8, 0xC7, 0x05, LFS_PAT_LE32(modalVa), -1, -1, -1, -1, 0x89, 0x0D};
  const std::uintptr_t nativeTextDialog =
      findUniqueImm32Rva(patNativeTextDialog, std::size(patNativeTextDialog), 9, true);

  static constexpr int patModsSearchClear[] = {
      0x55, 0x8B, 0xEC, 0x51, 0x83, 0x7D, 0x10, 0x01, 0xB9, -1,   -1,   -1,   -1,   0xB8, -1,
      -1,   -1,   -1,   0x0F, 0x45, 0xC1, 0xC6, 0x00, 0x00, 0xE8, -1,   -1,   -1,   -1,   0xE8,
      -1,   -1,   -1,   -1,   0x8B, 0x4D, 0x08, 0x0F, 0xB6, 0x41, 0x3C, 0x39, 0x45, 0x10};
  const std::uintptr_t modsSearchClearCallback =
      findUniquePrologue(patModsSearchClear, std::size(patModsSearchClear));

  static constexpr int patGarageOk[] = {
      0x55, 0x8B, 0xEC, 0x51, 0x8B, 0x0D, -1,   -1,   -1,   -1,   0x8B, 0xC1, 0x2B, 0x05,
      -1,   -1,   -1,   -1,   0x56, 0x57, 0x3D, 0xE8, 0x03, 0x00, 0x00, 0x0F, 0x82};
  const std::uintptr_t garageOkCallback =
      findUniquePrologue(patGarageOk, std::size(patGarageOk));

  const int patGarageTab[] = {
      0xB8, LFS_PAT_LE32(selectedColourVa), 0xBA, LFS_PAT_LE32(paletteBlackVa),
      0x83, 0xFF, 0x08, 0x75, 0x04, 0x85, 0xC9, 0x75, 0x7D, 0x3B, 0x3D, -1,
      -1,   -1,   -1,   0x0F, 0x28, 0xC2, 0x68, -1,   -1,   -1,   -1,   0x0F, 0x45, 0xC2};
  const std::uintptr_t garageTabCallback =
      findUniqueImm32Rva(patGarageTab, std::size(patGarageTab), 29, false);

  static constexpr int patGarageViewer[] = {
      0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x20, 0x53, 0x8B, 0x1D, -1,   -1,   -1,   -1,   0x56, 0x57,
      0x85, 0xDB, 0x74, 0x08, 0x8D, 0xBB, 0x94, 0x02, 0x00, 0x00, 0xEB, 0x02, 0x33, 0xFF, 0x83,
      0x7D, 0x10, 0x00, 0x8B, 0x75, 0x08, 0xC6, 0x86, 0x42, 0x02, 0x00, 0x00, 0x00, 0x0F, 0x84};
  const std::uintptr_t garageViewerCallback =
      findUniquePrologue(patGarageViewer, std::size(patGarageViewer));

  const int patGarageViewerLight[] = {
      0x3B, 0x3D, -1, -1, -1, -1, 0xF3, 0x0F, 0x58, 0xD1, 0x68, -1, -1, -1, -1,
      0xB8, LFS_PAT_LE32(selectedColourVa), 0x8B, 0xD7, 0x0F, 0x45, 0xC3};
  const std::uintptr_t garageViewerLightCallback =
      findUniqueImm32Rva(patGarageViewerLight, std::size(patGarageViewerLight), 11, false);

  const int patGarageViewerLod[] = {
      0x0F, 0xB6, 0x86, 0x44, 0x02, 0x00, 0x00, 0x8D, 0x57, 0x01, 0x68, -1,
      -1,   -1,   -1,   0x3B, 0xF8, 0xB9, LFS_PAT_LE32(selectedColourVa),
      0xB8, LFS_PAT_LE32(paletteBlackVa), 0x0F, 0x45, 0xC8};
  const std::uintptr_t garageViewerLodCallback =
      findUniqueImm32Rva(patGarageViewerLod, std::size(patGarageViewerLod), 11, false);

  static constexpr int patGarageViewerSlider[] = {
      0x68, -1,   -1,   -1,   -1,   0x6A, 0x02, 0xF3, 0x0F, 0x10, 0x40, 0x18, 0x0F, 0x28,
      0xD9, 0xF3, 0x0F, 0x59, 0x05, -1,   -1,   -1,   -1,   0x68, 0x80, 0x00, 0x00, 0x00};
  const std::uintptr_t garageViewerSlider =
      findUniqueImm32Rva(patGarageViewerSlider, std::size(patGarageViewerSlider), 1, false);

  static constexpr int patGarageSetup1[] = {
      0x55, 0x8B, 0xEC, 0x51, 0x8B, 0x4D, 0x10, 0x33, 0xD2, 0xE8, -1,   -1,   -1,   -1,   0x59, 0x5D,
      0xC3, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC,
      0x55, 0x8B, 0xEC, 0x51, 0x8B, 0x4D, 0x08, 0x56, 0x69, 0x75, 0x10, 0x84, 0x00, 0x00, 0x00};
  const std::uintptr_t garageSetupCallback1 =
      findUniquePrologue(patGarageSetup1, std::size(patGarageSetup1));

  const int patGarageSetup2[] = {
      0xBA, LFS_PAT_LE32(paletteBlackVa), 0x81, 0xC1, LFS_PAT_LE32(buttonTableVa),
      0x85, 0xF6, 0xF3, 0x0F, 0x11, 0x41, 0x04, 0xF3, 0x0F, 0x58, 0xC2, 0x89, 0x41, 0x14,
      0xB8, LFS_PAT_LE32(selectedColourVa), 0x0F, 0x44, 0xC2, 0xC7, 0x01, 0x00, 0x00, 0x40,
      0x3F, 0xF3, 0x0F, 0x11, 0x49, 0x08, 0x89, 0x59, 0x10, 0xF3, 0x0F, 0x11, 0x41, 0x0C,
      0xC7, 0x41, 0x18, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x41, 0x1C, 0x00, 0x00, 0x00, 0x00,
      0xC7, 0x41, 0x20, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x41, 0x24, 0x00, 0x00, 0x00, 0x00,
      0x89, 0x41, 0x28, 0x89, 0x79, 0x2C, 0xC7, 0x41, 0x30, -1,   -1,   -1,   -1,   0xFF,
      0x05, LFS_PAT_LE32(buttonCountVa), 0xE8};
  const std::uintptr_t garageSetupCallback2 =
      findUniqueImm32Rva(patGarageSetup2, std::size(patGarageSetup2), 89, false);

  static constexpr int patGaragePreset[] = {
      0x55, 0x8B, 0xEC, 0x33, 0xD2, 0x8B, 0x4D, 0x10, 0x5D, 0xE9};
  const std::uintptr_t garagePresetCallback =
      findUniquePrologue(patGaragePreset, std::size(patGaragePreset));

  const int patGarageColour[] = {
      0x85, 0xD2, 0xBA, LFS_PAT_LE32(paletteBlackVa), 0xF3, 0x0F, 0x11, 0x41, 0x04, 0xF3, 0x0F,
      0x58, 0x05, -1,   -1,   -1,   -1,   0x89, 0x41, 0x14, 0xB8, LFS_PAT_LE32(selectedColourVa),
      0x0F, 0x44, 0xC2, 0xC7, 0x01, 0x33, 0x33, 0x73, 0xBF, 0xF3, 0x0F, 0x11, 0x49, 0x08, 0x89,
      0x59, 0x10, 0xF3, 0x0F, 0x11, 0x41, 0x0C, 0xC7, 0x41, 0x18, 0x00, 0x00, 0x00, 0x00, 0xC7,
      0x41, 0x1C, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x41, 0x20, 0x00, 0x00, 0x00, 0x00, 0xC7, 0x41,
      0x24, 0x00, 0x00, 0x00, 0x00, 0x89, 0x41, 0x28, 0x89, 0x79, 0x2C, 0xC7, 0x41, 0x30, -1,
      -1,   -1,   -1,   0xFF, 0x05, LFS_PAT_LE32(buttonCountVa), 0xE8};
  const std::uintptr_t garageColourCallback =
      findUniqueImm32Rva(patGarageColour, std::size(patGarageColour), 87, false);

  static constexpr int patGarageColourSlider1[] = {
      0x8B, 0x7C, 0x24, 0x5C, 0x85, 0xC9, 0x74, 0x05, 0x83, 0xC7, 0x20, 0xEB, 0x03,
      0x83, 0xC7, 0x10, 0x85, 0xC9, 0xB8, -1,   -1,   -1,   -1,   0x0F, 0x45, 0xC2};
  const std::uintptr_t garageColourSlider1 =
      findUniqueImm32Rva(patGarageColourSlider1, std::size(patGarageColourSlider1), 19, false);

  static constexpr int patGarageColourSlider2[] = {
      0xF3, 0x0F, 0x10, 0x05, -1,   -1,   -1,   -1,   0xBA, -1,   -1,
      -1,   -1,   0xF3, 0x0F, 0x11, 0x44, 0x24, 0x34, 0xF3, 0x0F, 0x10,
      0x05, -1,   -1,   -1,   -1,   0xF3, 0x0F, 0x11, 0x44, 0x24, 0x38};
  const std::uintptr_t garageColourSlider2 =
      findUniqueImm32Rva(patGarageColourSlider2, std::size(patGarageColourSlider2), 9, false);

  const int patGarageSkinPrefix[] = {
      0xF3, 0x0F, 0x11, 0x44, 0x24, 0x14, 0x68, -1,   -1,   -1,   -1,
      0x68, LFS_PAT_LE32(paletteBlackVa), 0x6A, 0x00, 0x6A, 0x00, 0x6A,
      0x00, 0x50, 0x51, 0x8B, 0xCE, 0xC7, 0x04, 0x24, 0x0B, 0xD7, 0x63, 0x3F, 0xE8};
  const std::uintptr_t garageSkinPrefixCallback =
      findUniqueImm32Rva(patGarageSkinPrefix, std::size(patGarageSkinPrefix), 7, false);

  const int patGarageSkinsOpen[] = {
      0xF3, 0x0F, 0x10, 0x4C, 0x24, 0x14, 0x33, 0xD2, 0x68, -1,   -1,   -1,   -1,
      0x68, LFS_PAT_LE32(paletteBlackVa), 0x6A, 0x00, 0x6A, 0x00, 0x6A, 0x00, 0x50,
      0x51, 0x8B, 0xCE, 0xC7, 0x04, 0x24, 0x0B, 0xD7, 0x63, 0x3F, 0xE8};
  const std::uintptr_t garageSkinsOpenCallback =
      findUniqueImm32Rva(patGarageSkinsOpen, std::size(patGarageSkinsOpen), 9, false);

  static constexpr int patGarageSkinsModal[] = {
      0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8, 0x8B, 0x45, 0x10, 0x83, 0xE8, 0x01, 0x74, 0x1B, 0x83, 0xE8,
      0x01, 0x75, 0x28, 0x8B, 0x4D, 0x08, 0xC7, 0x81, 0xC0, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00};
  const std::uintptr_t garageSkinsModalCallback =
      findUniquePrologue(patGarageSkinsModal, std::size(patGarageSkinsModal));

  static constexpr int patGarageSkinsRow[] = {
      0x55, 0x8B, 0xEC, 0x53, 0x56, 0x8B, 0x75, 0x08, 0x57, 0x8B, 0x7D,
      0x10, 0x69, 0xD7, 0x84, 0x00, 0x00, 0x00, 0x03, 0x56, 0x38};
  const std::uintptr_t garageSkinsRowCallback =
      findUniquePrologue(patGarageSkinsRow, std::size(patGarageSkinsRow));

  const int patAutoClutch[] = {
      0x68, -1,   -1,   -1,   -1,   0x68, LFS_PAT_LE32(paletteBlackVa),
      0x6A, 0x17, 0xFF, 0x75, 0x14, 0x50, 0xFF, 0x75, 0x10, 0x51, 0x8B, 0xCF};
  static constexpr int patAutoClutchValue[] = {0x88, 0x46, 0x0b, 0xa0, -1, -1, -1, -1, 0x88, 0x46, 0x0c, 0xa0, -1, -1, -1, -1, 0x88, 0x46, 0x0d, 0xa0, -1, -1, -1, -1, 0x88, 0x46, 0x0e};
  const std::uintptr_t autoClutchValue =
      findUniqueImm32Rva(patAutoClutchValue, std::size(patAutoClutchValue), 12, true);

  const std::uintptr_t autoClutchCallback =
      findUniqueImm32Rva(patAutoClutch, std::size(patAutoClutch), 1, false);

#undef LFS_PAT_LE32

  out.version = "auto (AoB)";
  out.buttonCount = buttonCount;
  out.buttonTable = buttonTable;
  out.modal = modal;
  out.exitFlag = exitFlag;
  out.nativeTextDialog = nativeTextDialog;
  out.mainMenuCallback = mainMenuCallback;
  out.raceMenuCallback = raceMenuCallback;
  out.controlsTabCallback = controlsTabCallback;
  out.controlsAssignCallback = controlsAssignCallback;
  out.autoClutchCallback = autoClutchCallback;
  out.autoClutchValue = autoClutchValue;
  out.garageOkCallback = garageOkCallback;
  out.garageTabCallback = garageTabCallback;
  out.garageViewerCallback = garageViewerCallback;
  out.garageSkinsOpenCallback = garageSkinsOpenCallback;
  out.garageSkinPrefixCallback = garageSkinPrefixCallback;
  out.garageSkinsModalCallback = garageSkinsModalCallback;
  out.garageSkinsRowCallback = garageSkinsRowCallback;
  out.garageSetupCallback1 = garageSetupCallback1;
  out.garageSetupCallback2 = garageSetupCallback2;
  out.garageColourCallback = garageColourCallback;
  out.garagePresetCallback = garagePresetCallback;
  out.garageViewerLightCallback = garageViewerLightCallback;
  out.garageViewerLodCallback = garageViewerLodCallback;
  out.garageColourSlider1 = garageColourSlider1;
  out.garageColourSlider2 = garageColourSlider2;
  out.garageViewerSlider = garageViewerSlider;
  out.modsSearchClearCallback = modsSearchClearCallback;
  out.replaysListCallback = replaysListCallback;
  out.serversListCallback = serversListCallback;
  out.modsListCallback = modsListCallback;
  out.selectedColour = selectedColour;
  out.optionsWindow = optionsWindow;
  out.optionsRoot = optionsRoot;
  out.optionsRender = optionsRender;
  out.optionsSelect = optionsSelect;
  out.optionsRenderOperand = optionsRenderOperand;
  out.optionsSelectOperand = optionsSelectOperand;
  out.optionsNativeSelect = optionsNativeSelect;
  out.optionsSelected = optionsSelected;
  out.optionsDisplayed = optionsDisplayed;
  out.windowClose = windowClose;
  out.windowKey = windowKey;
  out.windowMouse = windowMouse;
  out.windowAttachChild = windowAttachChild;
  out.buttonRegister = buttonRegister;
  out.paletteHeader = paletteHeader;
  out.paletteNormal = paletteNormal;
  out.paletteBlack = paletteBlack;
  return true;
}
} // namespace pad
