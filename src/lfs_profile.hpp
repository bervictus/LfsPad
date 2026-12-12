#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

namespace pad {
// Build-specific executable hashes and RVAs for supported 32-bit LFS releases.
struct LfsBuildProfile {
  const char *version = nullptr;
  std::array<unsigned char, 32> sha256{};

  // Core menu / modal / text globals
  std::uintptr_t buttonCount = 0;
  std::uintptr_t buttonTable = 0;
  std::uintptr_t modal = 0;
  std::uintptr_t exitFlag = 0;
  std::uintptr_t nativeTextDialog = 0;
  std::uintptr_t selectedColour = 0;

  // Native Options RVAs
  std::uintptr_t optionsWindow = 0;
  std::uintptr_t optionsRoot = 0;
  std::uintptr_t optionsRender = 0;
  std::uintptr_t optionsSelect = 0;
  std::uintptr_t optionsRenderOperand = 0;
  std::uintptr_t optionsSelectOperand = 0;
  std::uintptr_t optionsNativeSelect = 0;
  std::uintptr_t optionsSelected = 0;
  std::uintptr_t optionsDisplayed = 0;
  std::uintptr_t windowClose = 0;
  std::uintptr_t windowKey = 0;
  std::uintptr_t windowMouse = 0;
  std::uintptr_t windowAttachChild = 0;
  std::uintptr_t buttonRegister = 0;
  std::uintptr_t paletteHeader = 0;
  std::uintptr_t paletteNormal = 0;
  std::uintptr_t paletteBlack = 0;

  // Screen, list, garage, and controls callback RVAs
  std::uintptr_t mainMenuCallback = 0;
  std::uintptr_t raceMenuCallback = 0;
  std::uintptr_t singlePlayerNavCallback = 0;
  std::uintptr_t singlePlayerGoCallback = 0;
  std::uintptr_t controlsTabCallback = 0;
  std::uintptr_t controlsAssignCallback = 0;
  std::uintptr_t autoClutchCallback = 0;
  std::uintptr_t autoClutchValue = 0;
  std::uintptr_t garageOkCallback = 0;
  std::uintptr_t garageTabCallback = 0;
  std::uintptr_t garageViewerCallback = 0;
  std::uintptr_t garageSkinsOpenCallback = 0;
  std::uintptr_t garageSkinPrefixCallback = 0;
  std::uintptr_t garageSkinsModalCallback = 0;
  std::uintptr_t garageSkinsRowCallback = 0;
  std::uintptr_t garageSetupCallback1 = 0;
  std::uintptr_t garageSetupCallback2 = 0;
  std::uintptr_t garageColourCallback = 0;
  std::uintptr_t garagePresetCallback = 0;
  std::uintptr_t garageViewerLightCallback = 0;
  std::uintptr_t garageViewerLodCallback = 0;
  std::uintptr_t garageColourSlider1 = 0;
  std::uintptr_t garageColourSlider2 = 0;
  std::uintptr_t garageViewerSlider = 0;
  std::uintptr_t modsSearchClearCallback = 0;
  std::uintptr_t replaysListCallback = 0;
  std::uintptr_t serversListCallback = 0;
  std::uintptr_t modsListCallback = 0;
};

using ProfileRva = std::uintptr_t LfsBuildProfile::*;

inline constexpr std::uintptr_t resolveProfileRva(const LfsBuildProfile &profile,
                                                  ProfileRva member) {
  return member ? profile.*member : 0;
}

inline constexpr std::array<LfsBuildProfile, 7> lfsProfiles{{
    {
        "0.8C38",
        {0x77, 0x60, 0x6E, 0x57, 0x88, 0x5F, 0xEC, 0x33, 0xCD, 0xDA, 0xBD,
         0xFD, 0x22, 0x71, 0xD2, 0xF1, 0x81, 0xC6, 0x58, 0x06, 0xC2, 0xD7,
         0xEC, 0x00, 0x49, 0x65, 0x4B, 0xD5, 0x48, 0x7D, 0x8A, 0x52},
        0x28c994, // buttonCount
        0x28ca20, // buttonTable
        0x49c298, // modal
        0x49ce38, // exitFlag
        0x95ec20, // nativeTextDialog
        0x43b330, // selectedColour
        0x49129c, // optionsWindow
        0x491298, // optionsRoot
        0x1112b0, // optionsRender
        0x111820, // optionsSelect
        0x111222, // optionsRenderOperand
        0x11130e, // optionsSelectOperand
        0x111760, // optionsNativeSelect
        0x2af52c, // optionsSelected
        0x2af530, // optionsDisplayed
        0x128ab0, // windowClose
        0x12ba40, // windowKey
        0x12baf0, // windowMouse
        0x1289a0, // windowAttachChild
        0x2ce80,  // buttonRegister
        0x43b378, // paletteHeader
        0x43b380, // paletteNormal
        0x43b32c, // paletteBlack
        0x84750,  // mainMenuCallback
        0x8e310,  // raceMenuCallback
        0xac200,  // singlePlayerNavCallback
        0xac0c0,  // singlePlayerGoCallback
        0x10aba0, // controlsTabCallback
        0x10abc0, // controlsAssignCallback
        0xc8eb0,  // autoClutchCallback
        0x2805b8, // autoClutchValue
        0xb3e00,  // garageOkCallback
        0x141220, // garageTabCallback
        0xb1780,  // garageViewerCallback
        0xb5740,  // garageSkinsOpenCallback
        0x141340, // garageSkinPrefixCallback
        0x13dba0, // garageSkinsModalCallback
        0x13dbe0, // garageSkinsRowCallback
        0xb4420,  // garageSetupCallback1
        0xb4440,  // garageSetupCallback2
        0xb4650,  // garageColourCallback
        0xb4640,  // garagePresetCallback
        0xb2dd0,  // garageViewerLightCallback
        0xb2de0,  // garageViewerLodCallback
        0xb4870,  // garageColourSlider1
        0xb4920,  // garageColourSlider2
        0xb2e00,  // garageViewerSlider
        0x4c950,  // modsSearchClearCallback
        0x1372d0, // replaysListCallback
        0xa6d60,  // serversListCallback
        0xf3f60,  // modsListCallback
    },
    {
        "0.8C39",
        {0xB7, 0xE3, 0xBB, 0x23, 0x28, 0x8C, 0x90, 0x7F, 0x50, 0x60, 0x07,
         0x5B, 0xCD, 0xD9, 0xAC, 0xCF, 0x9B, 0x7B, 0xB2, 0x6E, 0xD5, 0x7A,
         0xD7, 0x6B, 0xBE, 0x3A, 0x34, 0x04, 0xDA, 0x76, 0xE8, 0x81},
        0x28c994, // buttonCount
        0x28ca20, // buttonTable
        0x49c298, // modal
        0,        // exitFlag
        0x95ec40, // nativeTextDialog
        0x43b330, // selectedColour
        0x49129c, // optionsWindow
        0x491298, // optionsRoot
        0x111600, // optionsRender
        0x111b70, // optionsSelect
        0x111572, // optionsRenderOperand
        0x11165e, // optionsSelectOperand
        0x111ab0, // optionsNativeSelect
        0x2af52c, // optionsSelected
        0x2af530, // optionsDisplayed
        0x128e40, // windowClose
        0x12bdd0, // windowKey
        0x12be80, // windowMouse
        0x128d30, // windowAttachChild
        0x02cea0, // buttonRegister
        0x43b378, // paletteHeader
        0x43b380, // paletteNormal
        0x43b32c, // paletteBlack
        0x084d80, // mainMenuCallback
        0x08e940, // raceMenuCallback
        0x0ac8b0, // singlePlayerNavCallback
        0x0ac770, // singlePlayerGoCallback
        0x10af00, // controlsTabCallback
        0x10af20, // controlsAssignCallback
        0x0c9550, // autoClutchCallback
        0x2805bc, // autoClutchValue
        0x0b44a0, // garageOkCallback
        0x1415a0, // garageTabCallback
        0x0b1e20, // garageViewerCallback
        0x0b5dd0, // garageSkinsOpenCallback
        0x1416c0, // garageSkinPrefixCallback
        0x13df20, // garageSkinsModalCallback
        0x13df60, // garageSkinsRowCallback
        0x0b4ab0, // garageSetupCallback1
        0x0b4ad0, // garageSetupCallback2
        0x0b4ce0, // garageColourCallback
        0x0b4cd0, // garagePresetCallback
        0x0b3470, // garageViewerLightCallback
        0x0b3480, // garageViewerLodCallback
        0x0b4f00, // garageColourSlider1
        0x0b4fb0, // garageColourSlider2
        0x0b34a0, // garageViewerSlider
        0x04c960, // modsSearchClearCallback
        0x137650, // replaysListCallback
        0x0a7410, // serversListCallback
        0x0f47c0, // modsListCallback
    },
    {
        "0.8C40",
        {0xA3, 0xE1, 0xC4, 0xF0, 0xE2, 0xA5, 0x34, 0x3F, 0xE8, 0xDD, 0x00,
         0x8E, 0xB6, 0xB7, 0x7B, 0xB9, 0x67, 0x12, 0x8C, 0xD1, 0xF2, 0xC4,
         0xB6, 0x3E, 0x8E, 0xC2, 0xA1, 0x13, 0x90, 0x11, 0x40, 0xE7},
        0x28d994, // buttonCount
        0x28da20, // buttonTable
        0x49d294, // modal
        0x49de2c, // exitFlag
        0x95fc38, // nativeTextDialog
        0x43c330, // selectedColour
        0x492294, // optionsWindow
        0x492290, // optionsRoot
        0x111b40, // optionsRender
        0x1120b0, // optionsSelect
        0x111ab2, // optionsRenderOperand
        0x111b9e, // optionsSelectOperand
        0x111ff0, // optionsNativeSelect
        0x2b052c, // optionsSelected
        0x2b0530, // optionsDisplayed
        0x1293c0, // windowClose
        0x12c350, // windowKey
        0x12c400, // windowMouse
        0x1292b0, // windowAttachChild
        0x02cea0, // buttonRegister
        0x43c378, // paletteHeader
        0x43c380, // paletteNormal
        0x43c32c, // paletteBlack
        0x084f50, // mainMenuCallback
        0x08eb10, // raceMenuCallback
        0x0aca60, // singlePlayerNavCallback
        0x0ac920, // singlePlayerGoCallback
        0x10b430, // controlsTabCallback
        0x10b450, // controlsAssignCallback
        0x0c9730, // autoClutchCallback
        0x2815bc, // autoClutchValue
        0x0b4680, // garageOkCallback
        0x141af0, // garageTabCallback
        0x0b1ff0, // garageViewerCallback
        0x0b5fb0, // garageSkinsOpenCallback
        0x141c10, // garageSkinPrefixCallback
        0x13e470, // garageSkinsModalCallback
        0x13e4b0, // garageSkinsRowCallback
        0x0b4c90, // garageSetupCallback1
        0x0b4cb0, // garageSetupCallback2
        0x0b4ec0, // garageColourCallback
        0x0b4eb0, // garagePresetCallback
        0x0b3640, // garageViewerLightCallback
        0x0b3650, // garageViewerLodCallback
        0x0b50e0, // garageColourSlider1
        0x0b5190, // garageColourSlider2
        0x0b3670, // garageViewerSlider
        0x04ca80, // modsSearchClearCallback
        0x137bb0, // replaysListCallback
        0x0a75b0, // serversListCallback
        0x0f4960, // modsListCallback
    },
    {
        "0.8C41",
        {0xB5, 0x92, 0x12, 0x80, 0x78, 0xE3, 0x3D, 0x30, 0xD3, 0x97, 0x1E,
         0xE1, 0xFA, 0x81, 0xA4, 0xBC, 0x61, 0x32, 0x29, 0x31, 0x2F, 0x12,
         0x67, 0xD1, 0x09, 0x69, 0x42, 0xA8, 0xE7, 0x49, 0x92, 0x3E},
        0x28d9f4, // buttonCount
        0x28da80, // buttonTable
        0x49d2fc, // modal
        0x49de98, // exitFlag
        0x95fcb0, // nativeTextDialog
        0x43c398, // selectedColour
        0x4922fc, // optionsWindow
        0x4922f8, // optionsRoot
        0x111cb0, // optionsRender
        0x112220, // optionsSelect
        0x111c22, // optionsRenderOperand
        0x111d0e, // optionsSelectOperand
        0x112160, // optionsNativeSelect
        0x2b0590, // optionsSelected
        0x2b0594, // optionsDisplayed
        0x129770, // windowClose
        0x12c700, // windowKey
        0x12c7b0, // windowMouse
        0x129660, // windowAttachChild
        0x02cea0, // buttonRegister
        0x43c3e0, // paletteHeader
        0x43c3e8, // paletteNormal
        0x43c394, // paletteBlack
        0x085010, // mainMenuCallback
        0x08ebd0, // raceMenuCallback
        0x0acbb0, // singlePlayerNavCallback
        0x0aca70, // singlePlayerGoCallback
        0x10b5a0, // controlsTabCallback
        0x10b5c0, // controlsAssignCallback
        0x0c9860, // autoClutchCallback
        0x2815d0, // autoClutchValue
        0x0b47c0, // garageOkCallback
        0x141ee0, // garageTabCallback
        0x0b2140, // garageViewerCallback
        0x0b60f0, // garageSkinsOpenCallback
        0x142000, // garageSkinPrefixCallback
        0x13e860, // garageSkinsModalCallback
        0x13e8a0, // garageSkinsRowCallback
        0x0b4dd0, // garageSetupCallback1
        0x0b4df0, // garageSetupCallback2
        0x0b5000, // garageColourCallback
        0x0b4ff0, // garagePresetCallback
        0x0b3790, // garageViewerLightCallback
        0x0b37a0, // garageViewerLodCallback
        0x0b5220, // garageColourSlider1
        0x0b52d0, // garageColourSlider2
        0x0b37c0, // garageViewerSlider
        0x04ca80, // modsSearchClearCallback
        0x137fa0, // replaysListCallback
        0x0a7700, // serversListCallback
        0x0f4a80, // modsListCallback
    },
    {
        "0.8C43",
        {0xE5, 0xE8, 0x5A, 0x95, 0xB9, 0xB7, 0x35, 0xAF, 0x45, 0xA8, 0xCD,
         0xDA, 0xB4, 0x27, 0x3C, 0x9C, 0xDC, 0xA4, 0x86, 0x8D, 0x47, 0xC1,
         0xA1, 0x79, 0x52, 0x36, 0x2B, 0xC6, 0x5D, 0x0D, 0x5E, 0xAC},
        0x28da34, // buttonCount
        0x28dac0, // buttonTable
        0x49d344, // modal
        0x49dee0, // exitFlag
        0x95fd00, // nativeTextDialog
        0x43c3dc, // selectedColour
        0x492348, // optionsWindow
        0x492344, // optionsRoot
        0x111a60, // optionsRender
        0x111fd0, // optionsSelect
        0x1119d2, // optionsRenderOperand
        0x111abe, // optionsSelectOperand
        0x111f10, // optionsNativeSelect
        0x2b05d4, // optionsSelected
        0x2b05d8, // optionsDisplayed
        0x1295b0, // windowClose
        0x12c550, // windowKey
        0x12c600, // windowMouse
        0x1294a0, // windowAttachChild
        0x02cea0, // buttonRegister
        0x43c424, // paletteHeader
        0x43c42c, // paletteNormal
        0x43c3d8, // paletteBlack
        0x085040, // mainMenuCallback
        0x08ec00, // raceMenuCallback
        0x0acbe0, // singlePlayerNavCallback
        0x0acaa0, // singlePlayerGoCallback
        0x10b370, // controlsTabCallback
        0x10b390, // controlsAssignCallback
        0x0c9860, // autoClutchCallback
        0x2815e4, // autoClutchValue
        0x0b47e0, // garageOkCallback
        0x141de0, // garageTabCallback
        0x0b2160, // garageViewerCallback
        0x0b6110, // garageSkinsOpenCallback
        0x141f00, // garageSkinPrefixCallback
        0x13e760, // garageSkinsModalCallback
        0x13e7a0, // garageSkinsRowCallback
        0x0b4df0, // garageSetupCallback1
        0x0b4e10, // garageSetupCallback2
        0x0b5020, // garageColourCallback
        0x0b5010, // garagePresetCallback
        0x0b37b0, // garageViewerLightCallback
        0x0b37c0, // garageViewerLodCallback
        0x0b5240, // garageColourSlider1
        0x0b52f0, // garageColourSlider2
        0x0b37e0, // garageViewerSlider
        0x04ca80, // modsSearchClearCallback
        0x137dc0, // replaysListCallback
        0x0a7730, // serversListCallback
        0x0f4a80, // modsListCallback
    },
    {
        "0.8C45",
        {0x69, 0x70, 0x8C, 0x8E, 0x19, 0x1C, 0xCA, 0x1D, 0xA7, 0xC6, 0xEB,
         0xD4, 0x37, 0xBF, 0x90, 0xBE, 0x26, 0x59, 0xA4, 0x8D, 0x91, 0x23,
         0xA2, 0x24, 0x3B, 0x02, 0xAC, 0xDF, 0x9E, 0xD1, 0x43, 0x85},
        0x28ea34, // buttonCount
        0x28eac0, // buttonTable
        0x49e34c, // modal
        0x49eee8, // exitFlag
        0x960d10, // nativeTextDialog
        0x43d3e4, // selectedColour
        0x493350, // optionsWindow
        0x49334c, // optionsRoot
        0x111a60, // optionsRender
        0x111fd0, // optionsSelect
        0x1119d2, // optionsRenderOperand
        0x111abe, // optionsSelectOperand
        0x111f10, // optionsNativeSelect
        0x2b15dc, // optionsSelected
        0x2b15e0, // optionsDisplayed
        0x1295b0, // windowClose
        0x12c550, // windowKey
        0x12c600, // windowMouse
        0x1294a0, // windowAttachChild
        0x02cea0, // buttonRegister
        0x43d42c, // paletteHeader
        0x43d434, // paletteNormal
        0x43d3e0, // paletteBlack
        0x085040, // mainMenuCallback
        0x08ec00, // raceMenuCallback
        0x0acbe0, // singlePlayerNavCallback
        0x0acaa0, // singlePlayerGoCallback
        0x10b370, // controlsTabCallback
        0x10b390, // controlsAssignCallback
        0x0c9860, // autoClutchCallback
        0x2825e4, // autoClutchValue
        0x0b47e0, // garageOkCallback
        0x141de0, // garageTabCallback
        0x0b2160, // garageViewerCallback
        0x0b6110, // garageSkinsOpenCallback
        0x141f00, // garageSkinPrefixCallback
        0x13e760, // garageSkinsModalCallback
        0x13e7a0, // garageSkinsRowCallback
        0x0b4df0, // garageSetupCallback1
        0x0b4e10, // garageSetupCallback2
        0x0b5020, // garageColourCallback
        0x0b5010, // garagePresetCallback
        0x0b37b0, // garageViewerLightCallback
        0x0b37c0, // garageViewerLodCallback
        0x0b5240, // garageColourSlider1
        0x0b52f0, // garageColourSlider2
        0x0b37e0, // garageViewerSlider
        0x04ca30, // modsSearchClearCallback
        0x137dc0, // replaysListCallback
        0x0a7730, // serversListCallback
        0x0f4a80, // modsListCallback
    },
    {
        "0.8D",
        {0xB6, 0xC3, 0x56, 0x84, 0xC8, 0xE6, 0x71, 0x9B, 0x61, 0x21, 0x6B,
         0x70, 0x9D, 0x2E, 0x6F, 0x67, 0x61, 0x58, 0x7B, 0x01, 0xEC, 0xA2,
         0x4F, 0x36, 0xC3, 0x40, 0x1B, 0xF4, 0x48, 0xD9, 0x99, 0x4A},
        0x28ea34, // buttonCount
        0x28eac0, // buttonTable
        0x49e34c, // modal
        0x49eee8, // exitFlag
        0x960d10, // nativeTextDialog
        0x43d3e4, // selectedColour
        0x493350, // optionsWindow
        0x49334c, // optionsRoot
        0x111a60, // optionsRender
        0x111fd0, // optionsSelect
        0x1119d2, // optionsRenderOperand
        0x111abe, // optionsSelectOperand
        0x111f10, // optionsNativeSelect
        0x2b15dc, // optionsSelected
        0x2b15e0, // optionsDisplayed
        0x1295b0, // windowClose
        0x12c550, // windowKey
        0x12c600, // windowMouse
        0x1294a0, // windowAttachChild
        0x02cea0, // buttonRegister
        0x43d42c, // paletteHeader
        0x43d434, // paletteNormal
        0x43d3e0, // paletteBlack
        0x085040, // mainMenuCallback
        0x08ec00, // raceMenuCallback
        0x0acbe0, // singlePlayerNavCallback
        0x0acaa0, // singlePlayerGoCallback
        0x10b370, // controlsTabCallback
        0x10b390, // controlsAssignCallback
        0x0c9860, // autoClutchCallback
        0x2825e4, // autoClutchValue
        0x0b47e0, // garageOkCallback
        0x141de0, // garageTabCallback
        0x0b2160, // garageViewerCallback
        0x0b6110, // garageSkinsOpenCallback
        0x141f00, // garageSkinPrefixCallback
        0x13e760, // garageSkinsModalCallback
        0x13e7a0, // garageSkinsRowCallback
        0x0b4df0, // garageSetupCallback1
        0x0b4e10, // garageSetupCallback2
        0x0b5020, // garageColourCallback
        0x0b5010, // garagePresetCallback
        0x0b37b0, // garageViewerLightCallback
        0x0b37c0, // garageViewerLodCallback
        0x0b5240, // garageColourSlider1
        0x0b52f0, // garageColourSlider2
        0x0b37e0, // garageViewerSlider
        0x04ca30, // modsSearchClearCallback
        0x137dc0, // replaysListCallback
        0x0a7730, // serversListCallback
        0x0f4a80, // modsListCallback
    },
}};

inline const LfsBuildProfile *findLfsProfile(const std::array<unsigned char, 32> &digest) {
  for (const auto &profile : lfsProfiles)
    if (std::equal(profile.sha256.begin(), profile.sha256.end(), digest.begin()))
      return &profile;
  return nullptr;
}
} // namespace pad
