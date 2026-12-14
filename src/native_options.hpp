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
  Cancel = 2,
  OpenBindings = 3,
  BackToMain = 4,
  ResetBindings = 5,
  TestVibration = 6,
  OpenDrivingShortcuts = 8,
  ResetDrivingShortcuts = 9,
  OpenDrivingFeel = 10,
  ApplyPresetRoad = 11,
  ApplyPresetFormula = 12,
  ApplyPresetDrift = 13,
  ApplyPresetRaw = 14,
  ToggleRow = 100,
  Decrease = 200,
  Increase = 300,
  Assign = 400,
};
enum InlineAction : unsigned {
  InlineNone = 0,
  InlineToggleTelemetry = 1,
  InlineToggleControllerIcons = 2,
  InlineToggleAutoUpdate = 3,
  InlineCheckUpdates = 4,
};
enum class Tone : unsigned char { Dark, FrostedDark, FrostedLight, Header, Label, Info };

bool install(unsigned char *image, const LfsBuildProfile &profile);
void uninstall();
bool hasExitFlag();
bool active();
void leave();
void closeForExit();
bool tryLiveCodepage(unsigned char &codepage);
unsigned takeAction();
unsigned takeInlineAction();
void label(Rect rect, const char *caption, Tone tone);
void button(Rect rect, const char *caption, unsigned action = None,
            Tone tone = Tone::FrostedDark, bool category = false);
void inlineButton(Rect rect, const char *caption, unsigned action,
                  Tone tone = Tone::FrostedDark);
void slider(Rect rect, unsigned slot, float value, float minValue, float maxValue);
void syncSlider(unsigned slot, float value);
bool takeSliderValue(unsigned slot, float &value);
void resetSliders();
} // namespace nativeOptions

void paintNativeSettings(float contentTop);
void paintNativeDisplayExtras(Rect area);
void paintNativeMiscExtras(Rect area);
} // namespace pad
