#pragma once
#include "controllers.hpp"
#include "rumble.hpp"
#include <SDL3/SDL.h>
#include <cstdint>
#include <map>
#include <mutex>
#include <vector>

namespace pad {
struct NativeController {
  SDL_Gamepad *gamepad;
  SDL_Joystick *joystick;
  std::uint32_t vidpid;
  SDL_GamepadType type;
  SDL_Haptic *haptic = nullptr;
  bool hapticProbed = false;
  LedColor lastLed{};
  bool hasLed = false;
  std::uint64_t lastEffectTick = 0;
  float lastLeftForce = -1.f, lastRightForce = -1.f;
  bool lastLeftPulse = false;
  std::uint16_t lastTrigLeft = 0, lastTrigRight = 0;
  std::uint64_t lastTrigTick = 0;
  bool trigActive = false;
};

extern std::mutex controllerMutex, nativeDevicesMutex;
extern std::map<SDL_JoystickID, NativeController> controllers;
extern std::vector<std::uint32_t> nativeDevices;

inline SDL_JoystickID joystickId(ControllerId controller) {
  return SDL_JoystickID(controller - 4);
}

HMODULE xinputModule();
bool wgiSlotSupportsImpulseTriggers(int slot);
bool tryWriteActiveWgiMainVibration(int slot, std::uint16_t left, std::uint16_t right);
void setWgiTriggerVibration(int slot, std::uint16_t mainLeft, std::uint16_t mainRight,
                            std::uint16_t trigLeft, std::uint16_t trigRight);
void stopAllWgiTriggerFeedback();
} // namespace pad
