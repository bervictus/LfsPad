#pragma once
#include "core.hpp"
#include "lfs_profile.hpp"
#include <cstdint>

namespace pad {
// The menu descriptor layout of the verified 32-bit LFS executables.
struct NativeItem {
  Rect rect;
  unsigned value, text, extra, style;
  unsigned char type, pad[3], codepage, pad2[3];
  unsigned colour, owner, callback;
};
static_assert(sizeof(NativeItem) == 52);

namespace nativeOptions {
enum Action : unsigned {
  None = 0,
  Save = 1,
  Cancel = 2,
  OpenBindings = 3,
  BackToMain = 4,
  ResetBindings = 5,
  OpenShortcuts = 6,
  OpenControllerCheck = 7,
  OpenProfileRename = 8,
  TestVibration = 9,
  OpenAutoClutch = 10,
  CheckUpdates = 11,
  OpenDrivingShortcuts = 12,
  ResetDrivingShortcuts = 13,
  ResetMenuShortcuts = 14,
  OpenDrivingFeel = 15,
  ApplyPresetRoad = 16,
  ApplyPresetFormula = 17,
  ApplyPresetDrift = 18,
  ApplyPresetRaw = 19,
  ToggleRow = 100,
  Decrease = 200,
  Increase = 300,
  Assign = 400,
};
enum class Tone : unsigned char { Dark, FrostedDark, FrostedLight, Header, Label, Info };
bool install(unsigned char *image, const LfsBuildProfile &profile);
void uninstall();
bool hasExitFlag();
bool canOpen();
bool active();
void open();
void leave();
void closeForExit();
bool isCategory(const NativeItem &item);
unsigned takeAction();
void label(Rect rect, const char *caption, Tone tone);
void button(Rect rect, const char *caption, unsigned action = None,
            Tone tone = Tone::FrostedDark, bool category = false);
void slider(Rect rect, unsigned slot, float value, float minValue, float maxValue);
void syncSlider(unsigned slot, float value);
bool takeSliderValue(unsigned slot, float &value);
void resetSliders();
}
void paintNativeSettings();
}
