#include "runtime.hpp"
#include <xinput.h>

namespace pad {
static SRWLOCK telemetryLock = SRWLOCK_INIT;
static DrivingTelemetry latest;

void observeOutSim(const char *data, int size) {
  RumbleSample sample;
  if (!data || !decodeOutSim(data, size, sample))
    return;
  AcquireSRWLockExclusive(&telemetryLock);
  const bool firstPacket = !latest.received;
  latest = {sample, GetTickCount64()};
  ReleaseSRWLockExclusive(&telemetryLock);
  if (firstPacket)
    log("OutSim Pack2 stream observed");
}

DrivingTelemetry drivingTelemetry() {
  AcquireSRWLockShared(&telemetryLock);
  const auto sample = latest;
  ReleaseSRWLockShared(&telemetryLock);
  return sample;
}

static SRWLOCK motorsLock = SRWLOCK_INIT;
static HANDLE watchdogTimer = nullptr;
static bool watchdogActive = false;
static constexpr DWORD idleWatchdogMs = 0x7fffffffu;
static ControllerId motorSlot = -1;
static MotorLevels motorLevelsSent;
static ULONGLONG lastCommand = 0, lastWrite = 0;
static ControllerId declinedSlot = -1;
static ULONGLONG declinedAt = 0;
static DWORD declinedError = ERROR_NOT_SUPPORTED;
static bool diagnosticLease = false;

static DWORD clearMotors() {
  if (motorSlot < 0)
    return ERROR_SUCCESS;
  const DWORD result = setControllerVibration(motorSlot, 0, 0);
  if (result == ERROR_BUSY)
    return result; // Retry on the next frame or watchdog callback.
  if (!setControllerTriggerFeedback(motorSlot, 0, 0, 0, 0, 0.f, false, 0.f))
    return ERROR_BUSY; // Retry clearing triggers on the next frame or watchdog callback.
  if (diagnosticLease)
    log("Rumble stop: device=%lld status=%lu", static_cast<long long>(motorSlot), result);
  motorSlot = -1;
  motorLevelsSent = {};
  if (watchdogTimer && watchdogActive) {
    ChangeTimerQueueTimer(nullptr, watchdogTimer, idleWatchdogMs, idleWatchdogMs);
    watchdogActive = false;
  }
  return result;
}

static VOID CALLBACK watchdog(PVOID, BOOLEAN) {
  AcquireSRWLockExclusive(&motorsLock);
  if (motorSlot >= 0 && GetTickCount64() - lastCommand >= rumbleTimeout)
    clearMotors();
  ReleaseSRWLockExclusive(&motorsLock);
}

void stopMotors() {
  AcquireSRWLockExclusive(&motorsLock);
  clearMotors();
  ReleaseSRWLockExclusive(&motorsLock);
}

void shutdownMotors() {
  HANDLE timer = nullptr;
  AcquireSRWLockExclusive(&motorsLock);
  clearMotors();
  timer = watchdogTimer;
  watchdogTimer = nullptr;
  watchdogActive = false;
  ReleaseSRWLockExclusive(&motorsLock);
  if (timer)
    DeleteTimerQueueTimer(nullptr, timer, INVALID_HANDLE_VALUE);
}

DWORD driveMotors(ControllerId slot, MotorLevels levels, HWND window, bool diagnostic,
                  bool keepAliveForTriggers) {
  if (slot < 0 || (!levels.left && !levels.right && !keepAliveForTriggers)) {
    stopMotors();
    return ERROR_SUCCESS;
  }
  AcquireSRWLockExclusive(&motorsLock);
  if (stopping.load() || GetForegroundWindow() != window) {
    clearMotors();
    ReleaseSRWLockExclusive(&motorsLock);
    return ERROR_CANCELLED;
  }
  if (!watchdogTimer &&
      !CreateTimerQueueTimer(&watchdogTimer, nullptr, watchdog, nullptr,
                             idleWatchdogMs, idleWatchdogMs, WT_EXECUTEDEFAULT)) {
    ReleaseSRWLockExclusive(&motorsLock);
    return ERROR_NOT_READY;
  }
  const auto now = GetTickCount64();
  if (motorSlot != slot && clearMotors() == ERROR_BUSY) {
    ReleaseSRWLockExclusive(&motorsLock);
    return ERROR_BUSY;
  }
  if (slot == declinedSlot && now - declinedAt < 1000) {
    const auto error = declinedError;
    ReleaseSRWLockExclusive(&motorsLock);
    return error;
  }
  lastCommand = now;
  DWORD result = ERROR_SUCCESS;
  if (keepAliveForTriggers && !levels.left && !levels.right) {
    if (motorSlot == slot && (motorLevelsSent.left || motorLevelsSent.right)) {
      result = setControllerVibration(slot, 0, 0);
      if (result == ERROR_SUCCESS) {
        motorLevelsSent = {};
        lastWrite = now;
      } else if (result != ERROR_BUSY) {
        declinedSlot = slot;
        declinedAt = now;
        declinedError = result;
        clearMotors();
      }
    } else if (motorSlot < 0) {
      motorSlot = slot;
      diagnosticLease = diagnostic;
      motorLevelsSent = {};
    }
  } else if (rumbleWriteDue(motorSlot >= 0, motorLevelsSent, levels, now - lastWrite)) {
    result = setControllerVibration(slot, levels.left, levels.right);
    if (diagnostic && motorSlot != slot)
      log("Rumble start: device=%lld left=%u right=%u status=%lu", static_cast<long long>(slot),
          levels.left, levels.right, result);
    if (result == ERROR_SUCCESS) {
      declinedSlot = -1;
      motorSlot = slot;
      diagnosticLease = diagnostic;
      motorLevelsSent = levels;
      lastWrite = now;
    } else if (result != ERROR_BUSY) {
      declinedSlot = slot;
      declinedAt = now;
      declinedError = result;
      clearMotors();
    }
  }
  if (motorSlot >= 0 && !watchdogActive &&
      ChangeTimerQueueTimer(nullptr, watchdogTimer, 40, 40))
    watchdogActive = true;
  ReleaseSRWLockExclusive(&motorsLock);
  return result;
}
} // namespace pad
