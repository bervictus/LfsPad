#pragma once
#include <cstdint>
#include <windows.h>
#include <xinput.h>

namespace pad {
using ControllerId = std::int64_t;
inline constexpr int nativePreference = 4;
inline constexpr bool isNativeController(ControllerId controller) {
  return controller >= 4;
}
void updateNativeControllers(double time);
int nativeControllerCount();
ControllerId soleUnmappedController();
bool controllerUsesPlayStationButtons(ControllerId controller);
ControllerId automaticRumbleController(ControllerId fallback,
                                       ControllerId previous, float deadzone);
ControllerId controllerForPreference(int preference, ControllerId previous);
DWORD readController(ControllerId controller, XINPUT_STATE &state);
DWORD readXInputController(int slot, XINPUT_STATE &state);
struct ControllerHardwareCaps {
  bool connected = false;
  bool native = false;
  bool bluetoothRestricted = false;
  bool adaptiveTriggers = false;
  bool triggerRumble = false;
  bool rgbLed = false;
  bool gyro = false;
};
ControllerHardwareCaps controllerHardwareCaps(ControllerId controller);
DWORD setControllerVibration(ControllerId controller, std::uint16_t left,
                             std::uint16_t right);
void setControllerTriggerFeedback(ControllerId controller,
                                  std::uint16_t mainLeft,
                                  std::uint16_t mainRight,
                                  std::uint16_t leftRumble,
                                  std::uint16_t rightRumble,
                                  float leftForce, bool leftPulse,
                                  float rightForce);
void stopAllTriggerFeedback(bool blocking = false);
void setControllerLed(ControllerId controller, std::uint8_t r,
                      std::uint8_t g, std::uint8_t b);
bool readControllerGyro(ControllerId controller, bool enable,
                        float &yawRateRadPerSec);
std::uint32_t controllerVidPid(ControllerId controller);
bool isMappedNativeDevice(std::uint32_t vidpid);
} // namespace pad
