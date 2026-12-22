#pragma once
#include "runtime_state.hpp"

namespace pad {
struct ControllerPoll {
  XINPUT_STATE state{};
  ControllerId oldSlot = -1;
  bool connected = false;
  bool lostPad = false;
  bool singlePad = false;
  bool native = false;
  int padCount = 0;
  std::uint32_t nativeVidPid = 0;
};

struct ScreenSelectionInfo {
  bool layoutChanged = false;
  bool newList = false;
  bool inList = false;
  bool screenChanged = false;
  bool enteredRaceMenu = false;
  bool raceFocusPreserved = false;
};

struct FrameInputs {
  std::uint16_t buttons = 0, pressed = 0, held = 0;
  float lx = 0, ly = 0;
  bool confirm = false, back = false, menuPressed = false;
  bool nav[4]{};
  unsigned diagnostic = 0;
  bool diagnosticAssign = false;
  bool diagnosticNext = false;
  bool diagnosticConfirm = false;
  bool diagnosticKeyboard = false;
};

struct QuickHubRuntime {
  double heldAt = 0;
  bool open = false;
  bool sticky = false;
  bool stickArmed = false;
  bool drain = false;
  bool chordConsumed = false;
  bool openedDuringHold = false;
  bool stickNavArmed = true;
  QuickAction action = QuickAction::None;
  QuickHubState hub;
  Repeat navRepeat[2];
#ifdef LFSPAD_DEV_DIAGNOSTICS
  bool diagnosticQuick = false;
#endif
};

struct DrivingRuntime {
  DrivingRumble rumble;
  bool hadTelemetry = false;
  bool hadWheelTelemetry = false;
  bool steeringArmed = false;
  ControllerId lastRumbleController = -1;
  unsigned telemetryOwner = 0;
  ULONGLONG ownDrivingStarted = 0;
  SteeringHelpState steeringHelp;
  SoftAbsState softAbs;
  unsigned steeringPlayer = 0;
  unsigned steeringGeneration = 0;
  std::string steeringCarCode;
  std::string redlineCarCode;
  float observedRedline = float(defaultCarRedlineRadPerSec);
  ControllerId lastTriggerController = -1;
  bool triggerFeedbackActive = false;
  DrivingHudSnapshot hudSnapshot;
  double rumblePreviewUntil = 0;
  ControllerId rumblePreviewSlot = -1;
};

// Internal state shared across runtime_*.cpp modules
extern bool autoCursorMode, rfsCursor;
extern HoldConfirm finishHold;
extern std::uint32_t screenStamp;
extern bool wasMenu, wasForeground, wasConnected, wasSelectionInList;
extern NativeItemIdentity prevNativeSelection;
extern QuickHubRuntime quickState;
extern DrivingRuntime drivingState;
#ifdef LFSPAD_DEV_DIAGNOSTICS
extern double diagnosticFinishUntil;
#endif

// runtime.cpp
void cancelFinishHold();

// runtime_settings.cpp
bool isBindingSetting();
void persistSettingsNow();
void scheduleSliderSave(double now);
void flushPendingSliderSave(double now, bool force = false);
void resetSettingsTriggers();
void handleSettingsPageInput(const LfsBuildProfile *profile, const ControllerPoll &ctrl,
                             const FrameInputs &in, unsigned nativeAction, double time);

// runtime_shortcuts.cpp
void updateQuickHubAndDrivingShortcuts(
    const SimState &sim, const ReplayState &replay, const ControllerPoll &ctrl,
    const FrameInputs &in, bool foreground, bool menu, bool playingReplay,
    bool recoveryConsumesConfirm, bool contextChanged, double time,
    float quickX, float quickY, bool secondaryModHeld, unsigned &quickHubCapture,
    unsigned &quickFilter, bool &quickAllowedOut, bool &onTrackBaseOut);

// runtime_menu.cpp
void resetMenuTransientState();
ScreenSelectionInfo updateScreenSelection(const LfsBuildProfile *profile, bool menu,
                                          bool raceMenu, bool wasGarageRoot,
                                          bool wasGarageViewer, bool foreground,
                                          bool allowAutoScroll);
void handleMenuNavigation(const LfsBuildProfile *profile, const SimState &sim,
                          const ControllerPoll &ctrl, const FrameInputs &in,
                          const ScreenSelectionInfo &scr, bool menu, bool raceMenu,
                          bool onTrack, bool reset, bool viewerReady, bool viewerArmed,
                          float quickX, float quickY, float width, float height,
                          float dt, double time, double diagnosticOrbitUntil,
                          bool &finishHint);

// runtime_driving.cpp
void updateDrivingAssistAndRumble(
    const SimState &sim, const ControllerPoll &ctrl, RaceSession session,
    bool onOptionsScreen, bool foreground, bool onTrack, bool menu,
    bool playingReplay, bool recoveryConsumesConfirm, bool menuPressed,
    bool lostAssignmentFocus, bool contextChanged, unsigned draining,
    bool wantTelemetryHud, float dt, double time, ULONGLONG tick,
    bool &assistDrivingOut, bool &rumbleDrivingOut);
} // namespace pad
