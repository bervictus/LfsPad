#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <d3d11.h>
#include <dxgi.h>
#include <string>
#include <windows.h>
#include <winsock2.h>
#include "controllers.hpp"
#include "lfs_profile.hpp"
#include "rumble.hpp"
namespace pad {
extern HMODULE self;
extern std::atomic<bool> captureButtons;
extern std::atomic<bool> captureRaceAxes;
#ifdef LFSPAD_DEV_DIAGNOSTICS
extern std::atomic<unsigned> diagnosticDrivingPov;
#endif
extern std::atomic<unsigned> captureQuickInput;
extern std::atomic<bool> monitorInput;
extern std::atomic<int> pedalSlot;
extern std::atomic<std::uint64_t> nativePedals;
extern std::atomic<std::uint64_t> steeringAssist;
extern std::atomic<std::uint64_t> steeringDeadzone;
extern std::atomic<std::uint64_t> pedalConfig;
extern std::atomic<std::uint64_t> secondaryLayerButtons;
extern std::atomic<std::uint64_t> tapReplayButtons;
extern std::atomic<bool> stopping;
std::wstring path(const wchar_t *name);
inline HMODULE loadSystemLibrary(const wchar_t *name) {
  wchar_t system[MAX_PATH];
  const auto length = GetSystemDirectoryW(system, _countof(system));
  if (!length || length >= _countof(system))
    return nullptr;
  const auto library = std::wstring(system, length) + L"\\" + name;
  return LoadLibraryExW(library.c_str(), nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
}
void log(const char *fmt, ...);
const LfsBuildProfile *activeBuildProfile();
void frame(IDXGISwapChain *swap);
void releaseTarget();
void observeOutSim(const char *data, int size);
DrivingTelemetry drivingTelemetry();
DrivingTelemetry pollInSimCarTelemetry(bool enabled);
DWORD driveMotors(ControllerId slot, MotorLevels levels, HWND window, bool diagnostic,
                  bool keepAliveForTriggers = false);
void stopMotors();
void shutdownMotors();
struct DrivingInputSample {
  ULONGLONG tick = 0;
  float steering = 0, rawSteering = 0, triggers = 0, throttle = 0, brake = 0;
  bool steeringAvailable = false, triggersAvailable = false, povAvailable = false;
  bool splitPedals = false;
  bool buttonsFiltered = false, axesFiltered = false, ambiguous = false;
  std::uint32_t pov = 0xffffffff;
  std::uint16_t buttonsAvailable = 0, buttonsDown = 0, buttonsSuppressed = 0;
};
DrivingInputSample drivingInputSample(ULONGLONG since);
struct SimState {
  bool known = false;
  unsigned short flags = 0;
  unsigned mode = 0, subMode = 0;
  unsigned localPlayer = 0, viewedPlayer = 0, localPlayerGeneration = 0;
  std::array<char, 8> carCode{};
};
struct ReplayState {
  bool active = false, multiplayer = false, paused = false, seeking = false;
  bool confirmedAbsent = false;
  unsigned position = 0, duration = 0;
};
unsigned short inSimPort();
SimState pollSim();
ReplayState replayState();
bool seekReplay(int direction);
bool simCommand(const char *command);
void simKey(const char *key);
void localKey(WORD virtualKey);
} // namespace pad
