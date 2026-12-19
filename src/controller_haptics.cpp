#include "runtime.hpp"
#include "controller_internal.hpp"
#include "controller_axes.hpp"
#include <algorithm>
#include <cmath>
#include <mutex>

namespace pad {
ControllerId automaticRumbleController(ControllerId fallback,
                                       ControllerId previous, float deadzone) {
  const int threshold = int(deadzone * 32767);
  RumbleControllerChoice choice{previous};
  XINPUT_STATE state{};
  for (int i = 0; i < 4; ++i)
    if (readXInputController(i, state) == ERROR_SUCCESS)
      choice.observe(i, drivingInputActive(state.Gamepad.sThumbLX, threshold,
                                            state.Gamepad.bLeftTrigger, state.Gamepad.bRightTrigger));

  std::lock_guard<std::mutex> lock(controllerMutex);
  for (const auto &entry : controllers) {
    auto *gamepad = entry.second.gamepad;
    if (!gamepad || !SDL_GamepadConnected(gamepad))
      continue;
    choice.observe(ControllerId(entry.first) + 4, drivingInputActive(
        SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX), threshold,
        controllerTrigger(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER)),
        controllerTrigger(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER))));
  }
  return choice.select(fallback);
}

static bool rumbleNative(NativeController &device, std::uint16_t left, std::uint16_t right) {
  if (!device.haptic) {
    if (device.gamepad ? SDL_RumbleGamepad(device.gamepad, left, right, rumbleTimeout)
                       : SDL_RumbleJoystick(device.joystick, left, right, rumbleTimeout))
      return true;
    if (!left && !right)
      return false;
    if (device.hapticProbed)
      return false;
    device.hapticProbed = true;
    // SDL's force feedback API applies to raw joysticks. The handle is
    // opened from the selected joystick, never from a system-wide index.
    if (!SDL_WasInit(SDL_INIT_HAPTIC) && !SDL_InitSubSystem(SDL_INIT_HAPTIC))
      return false;
    auto *haptic = SDL_OpenHapticFromJoystick(device.joystick);
    if (!haptic)
      return false;
    if (!SDL_InitHapticRumble(haptic)) {
      SDL_CloseHaptic(haptic);
      return false;
    }
    device.haptic = haptic;
  }
  if (!left && !right)
    return SDL_StopHapticRumble(device.haptic);
  return SDL_PlayHapticRumble(device.haptic, std::max(left, right) / 65535.f,
                              rumbleTimeout);
}

DWORD setControllerVibration(ControllerId controller, std::uint16_t left,
                             std::uint16_t right) {
  if (isNativeController(controller)) {
    // The watchdog can run while the render thread is inside a device update.
    std::unique_lock<std::mutex> lock(controllerMutex, std::try_to_lock);
    if (!lock.owns_lock())
      return ERROR_BUSY;
    const auto found = controllers.find(joystickId(controller));
    if (found == controllers.end() || !SDL_JoystickConnected(found->second.joystick))
      return ERROR_DEVICE_NOT_CONNECTED;
    return rumbleNative(found->second, left, right) ? ERROR_SUCCESS : ERROR_NOT_SUPPORTED;
  }
  if (tryWriteActiveWgiMainVibration(int(controller), left, right))
    return ERROR_SUCCESS;
  static const auto set = reinterpret_cast<decltype(&XInputSetState)>(
      GetProcAddress(xinputModule(), "XInputSetState"));
  XINPUT_VIBRATION vibration{left, right};
  return set && controller >= 0 ? set(DWORD(controller), &vibration) : ERROR_NOT_SUPPORTED;
}

ControllerHardwareCaps controllerHardwareCaps(ControllerId controller) {
  ControllerHardwareCaps caps;
  if (controller < 0)
    return caps;
  if (!isNativeController(controller)) {
    XINPUT_STATE state{};
    if (readXInputController(int(controller), state) != ERROR_SUCCESS)
      return caps;
    caps.connected = true;
    caps.native = false;
    caps.triggerRumble = wgiSlotSupportsImpulseTriggers(int(controller));
    return caps;
  }
  std::lock_guard<std::mutex> lock(controllerMutex);
  const auto found = controllers.find(joystickId(controller));
  if (found == controllers.end() || !found->second.gamepad ||
      !SDL_GamepadConnected(found->second.gamepad))
    return caps;
  const auto &device = found->second;
  caps.connected = true;
  caps.native = true;
  const auto props = SDL_GetGamepadProperties(device.gamepad);
  caps.rgbLed = SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false);
  caps.triggerRumble =
      SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_TRIGGER_RUMBLE_BOOLEAN, false);
  const bool wireless =
      SDL_GetGamepadConnectionState(device.gamepad) == SDL_JOYSTICK_CONNECTION_WIRELESS;
  caps.adaptiveTriggers = device.type == SDL_GAMEPAD_TYPE_PS5 && (!wireless || caps.rgbLed);
  caps.bluetoothRestricted =
      (device.type == SDL_GAMEPAD_TYPE_PS4 || device.type == SDL_GAMEPAD_TYPE_PS5) &&
      wireless && !caps.rgbLed;
  return caps;
}

bool setControllerTriggerFeedback(ControllerId controller,
                                  std::uint16_t mainLeft,
                                  std::uint16_t mainRight,
                                  std::uint16_t leftRumble,
                                  std::uint16_t rightRumble,
                                  float leftForce, bool leftPulse,
                                  float rightForce) {
  if (controller < 0)
    return true;
  if (!isNativeController(controller)) {
    setWgiTriggerVibration(int(controller), mainLeft, mainRight, leftRumble, rightRumble);
    return true;
  }
  std::unique_lock<std::mutex> lock(controllerMutex, std::try_to_lock);
  if (!lock.owns_lock())
    return false;
  const auto found = controllers.find(joystickId(controller));
  if (found == controllers.end() || !found->second.gamepad ||
      !SDL_GamepadConnected(found->second.gamepad))
    return true;
  auto &device = found->second;
  const auto now = GetTickCount64();
  const auto props = SDL_GetGamepadProperties(device.gamepad);
  const bool hasTriggerRumble =
      SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_TRIGGER_RUMBLE_BOOLEAN, false);
  const bool rgbLed =
      SDL_GetBooleanProperty(props, SDL_PROP_GAMEPAD_CAP_RGB_LED_BOOLEAN, false);
  const bool wireless =
      SDL_GetGamepadConnectionState(device.gamepad) == SDL_JOYSTICK_CONNECTION_WIRELESS;
  const bool wantTrig = leftRumble != 0 || rightRumble != 0;
  const auto diff16 = [](std::uint16_t a, std::uint16_t b) {
    return a > b ? a - b : b - a;
  };
  const bool trigChanged = diff16(leftRumble, device.lastTrigLeft) > 2048 ||
                           diff16(rightRumble, device.lastTrigRight) > 2048;
  bool ok = true;
  if (!hasTriggerRumble) {
    device.trigActive = false;
  } else if ((wantTrig && (trigChanged || now - device.lastTrigTick >= 50)) ||
             (!wantTrig && device.trigActive)) {
    if (SDL_RumbleGamepadTriggers(device.gamepad, leftRumble, rightRumble,
                                  wantTrig ? rumbleTimeout : 0)) {
      device.lastTrigLeft = leftRumble;
      device.lastTrigRight = rightRumble;
      device.lastTrigTick = now;
      device.trigActive = wantTrig;
    } else if (!wantTrig) {
      ok = false;
    }
  }
  if (device.type == SDL_GAMEPAD_TYPE_PS5 && (!wireless || rgbLed)) {
    const bool turningOff = leftForce <= 0.05f && rightForce <= 0.05f;
    const bool wasOff = device.lastLeftForce <= 0.05f && device.lastRightForce <= 0.05f;
    const bool changed = std::abs(leftForce - device.lastLeftForce) > 0.08f ||
                         std::abs(rightForce - device.lastRightForce) > 0.08f ||
                         leftPulse != device.lastLeftPulse;
    if ((turningOff && !wasOff) ||
        (!turningOff && (changed || now - device.lastEffectTick >= 50))) {
      const auto effect = buildDualSenseTriggerEffect(leftForce, leftPulse, rightForce);
      if (SDL_SendGamepadEffect(device.gamepad, effect.data(), int(effect.size()))) {
        device.lastEffectTick = now;
        device.lastLeftForce = leftForce;
        device.lastRightForce = rightForce;
        device.lastLeftPulse = leftPulse;
      } else if (turningOff) {
        ok = false;
      }
    }
  }
  return ok;
}

bool stopAllTriggerFeedback(bool blocking) {
  stopAllWgiTriggerFeedback();
  std::unique_lock<std::mutex> lock(controllerMutex, std::defer_lock);
  if (blocking)
    lock.lock();
  else
    lock.try_lock();
  if (!lock.owns_lock())
    return false;
  bool allOk = true;
  for (auto &entry : controllers) {
    auto &device = entry.second;
    if (!device.gamepad || !SDL_GamepadConnected(device.gamepad))
      continue;
    if (device.trigActive) {
      if (SDL_RumbleGamepadTriggers(device.gamepad, 0, 0, 0)) {
        device.lastTrigLeft = device.lastTrigRight = 0;
        device.trigActive = false;
      } else {
        allOk = false;
      }
    }
    if (device.type == SDL_GAMEPAD_TYPE_PS5 &&
        (device.lastLeftForce > 0.05f || device.lastRightForce > 0.05f)) {
      const auto effect = buildDualSenseTriggerEffect(0.f, false, 0.f);
      if (SDL_SendGamepadEffect(device.gamepad, effect.data(), int(effect.size()))) {
        device.lastLeftForce = 0.f;
        device.lastRightForce = 0.f;
        device.lastLeftPulse = false;
      } else {
        allOk = false;
      }
    }
  }
  return allOk;
}

void setControllerLed(ControllerId controller, std::uint8_t r,
                      std::uint8_t g, std::uint8_t b) {
  if (!isNativeController(controller))
    return;
  std::unique_lock<std::mutex> lock(controllerMutex, std::try_to_lock);
  if (!lock.owns_lock())
    return;
  const auto found = controllers.find(joystickId(controller));
  if (found == controllers.end() || !found->second.gamepad ||
      !SDL_GamepadConnected(found->second.gamepad))
    return;
  auto &device = found->second;
  const LedColor next{r, g, b};
  if (device.hasLed && device.lastLed == next)
    return;
  if (SDL_SetGamepadLED(device.gamepad, r, g, b)) {
    device.lastLed = next;
    device.hasLed = true;
  }
}
} // namespace pad
