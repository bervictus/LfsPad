#include "runtime_state.hpp"
#include <algorithm>

namespace pad {
UpdateView updateView = UpdateView::Idle;
static HANDLE updateWorker = nullptr;
bool updateAutomatic = false;
static bool updateExitSent = false, updateCloseSent = false;
bool updateAccept = true;
static ULONGLONG updateExitSentAt = 0;
static std::wstring updateRequest;
std::string updateVersion;
static std::string updateHash;

static std::string readUpdateSignal(const wchar_t *suffix) {
  const auto signal = updateRequest + suffix;
  const auto file = CreateFileW(signal.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
  if (file == INVALID_HANDLE_VALUE)
    return {};
  BY_HANDLE_FILE_INFORMATION info{};
  char payload[128]{};
  DWORD length = 0;
  const bool read = GetFileInformationByHandle(file, &info) &&
      !(info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
      !info.nFileSizeHigh && info.nFileSizeLow < sizeof(payload) &&
      ReadFile(file, payload, sizeof(payload), &length, nullptr);
  CloseHandle(file);
  return read ? std::string(payload, length) : std::string{};
}

static bool parseUpdateOffer(const std::string &result) {
  return parseUpdateOfferPayload(result, updateVersion, updateHash);
}

bool updateBusy() { return updateWorker != nullptr; }
void closeUpdateWorker() {
  if (updateWorker) {
    CloseHandle(updateWorker);
    updateWorker = nullptr;
  }
}

bool startUpdate(bool install, bool automatic) {
  if (updateWorker)
    return false;
  const auto worker = path(L"addons\\LfsPad\\update\\update.ps1");
  if (worker.empty() || GetFileAttributesW(worker.c_str()) == INVALID_FILE_ATTRIBUTES)
    return false;
  wchar_t system[MAX_PATH]{};
  const auto length = GetSystemDirectoryW(system, _countof(system));
  if (!length || length >= _countof(system))
    return false;
  const std::wstring powershell = std::wstring(system) +
      L"\\WindowsPowerShell\\v1.0\\powershell.exe";
  static unsigned sequence = 0;
  const auto request = std::to_wstring(GetCurrentProcessId()) + L"-" +
      std::to_wstring(GetTickCount64()) + L"-" + std::to_wstring(++sequence);
  updateRequest = path((L"addons\\LfsPad\\update\\request-" + request).c_str());
  if (updateRequest.empty())
    return false;
  std::wstring command = L"\"" + powershell +
      L"\" -NoLogo -NoProfile -NonInteractive -ExecutionPolicy RemoteSigned -File \"" +
      worker + L"\" -GamePid " + std::to_wstring(GetCurrentProcessId()) +
      L" -RunningVersion " L"" LFSPAD_VERSION L" -RequestId " + request;
  if (automatic)
    command += L" -Automatic";
  if (install)
    command += L" -Phase Install -TargetVersion " +
        std::wstring(updateVersion.begin(), updateVersion.end()) + L" -ExpectedArchiveHash " +
        std::wstring(updateHash.begin(), updateHash.end());
  STARTUPINFOW startup{};
  startup.cb = sizeof(startup);
  PROCESS_INFORMATION process{};
  if (CreateProcessW(powershell.c_str(), command.data(), nullptr, nullptr, FALSE,
                     CREATE_NO_WINDOW, nullptr, system, &startup, &process)) {
    CloseHandle(process.hThread);
    updateWorker = process.hProcess;
    updateAutomatic = automatic;
    updateExitSent = updateCloseSent = false;
    updateExitSentAt = 0;
    updateAccept = false;
    updateView = install ? UpdateView::Downloading : UpdateView::Checking;
    return true;
  }
  log("Update worker could not start: %lu", GetLastError());
  return false;
}

void pollUpdate(bool safeToExit, ULONGLONG now) {
  static ULONGLONG nextPoll = 0;
  if (!updateWorker || now < nextPoll)
    return;
  nextPoll = now + 180;
  if (WaitForSingleObject(updateWorker, 0) != WAIT_TIMEOUT) {
    CloseHandle(updateWorker);
    updateWorker = nullptr;
    updateExitSent = updateCloseSent = false;
    updateExitSentAt = 0;
    const auto result = readUpdateSignal(L".result");
    DeleteFileW((updateRequest + L".result").c_str());
    if (updateView == UpdateView::Checking && parseUpdateOffer(result)) {
      updateView = UpdateView::Offer;
      updateAccept = true;
    } else if (updateView == UpdateView::Checking && result == "current")
      updateView = updateAutomatic ? UpdateView::Idle : UpdateView::Current;
    else
      updateView = updateView == UpdateView::Downloading || !updateAutomatic
          ? UpdateView::Failed : UpdateView::Idle;
  } else if (updateView == UpdateView::Downloading) {
    if (!updateExitSent && safeToExit && readUpdateSignal(L".ready") == "ready") {
      nativeOptions::closeForExit();
      updateExitSent = simCommand("/exit");
      if (updateExitSent) {
        updateExitSentAt = now;
        log("LfsPad update verified; sent LFS a clean exit request");
      } else if (!updateCloseSent && window) {
        PostMessageW(window, WM_CLOSE, 0, 0);
        updateExitSent = updateCloseSent = true;
        updateExitSentAt = now;
        log("LfsPad update verified; posted WM_CLOSE (InSim unavailable)");
      }
    } else if (updateExitSent && !updateCloseSent && window && now - updateExitSentAt >= 3000) {
      nativeOptions::closeForExit();
      PostMessageW(window, WM_CLOSE, 0, 0);
      updateCloseSent = true;
      log("LfsPad update exit fallback: posted WM_CLOSE");
    }
  }
}

void drawUpdate(float width, float height, bool canInstallOffer) {
  const float w = std::min(width - 24, 570.f), h = 194;
  const float l = (width - w) / 2, t = (height - h) / 2;
  auto *draw = ImGui::GetForegroundDrawList();
  draw->AddRectFilled({0, 0}, {width, height}, IM_COL32(0, 0, 0, 105));
  panel(l, t, l + w, t + h);
  nextOverlayShield = hitRect({0, 0}, {width, height});
  label(l + 22, t + 16, text("LfsPad güncellemesi", "LfsPad update"));
  draw->AddLine({l + 22, t + 47}, {l + w - 22, t + 47}, IM_COL32(255, 181, 79, 255), 2);
  const bool offer = updateView == UpdateView::Offer;
  if (offer) {
    const auto version = std::string("LfsPad ") + updateVersion +
        text(" yüklenebilir.", " is available.");
    label(l + 22, t + 62, version.c_str());
    label(l + 22, t + 91,
          canInstallOffer
              ? text("Oyun kurulumdan sonra yeniden açılacak.",
                     "LFS will reopen after installation.")
              : text("Yüklemek için ana menüye dön.",
                     "Return to the main menu to install."));
  } else {
    const char *message = updateView == UpdateView::Checking
        ? text("GitHub denetleniyor...", "Checking GitHub...")
        : updateView == UpdateView::Downloading
        ? text("Paket indiriliyor ve doğrulanıyor...", "Downloading and verifying the package...")
        : updateView == UpdateView::Current
        ? text("LfsPad güncel.", "LfsPad is up to date.")
        : text("Güncelleme tamamlanamadı. Tekrar dene.", "The update could not finish. Try again.");
    label(l + 22, t + 63, message);
  }
  if (updateView == UpdateView::Checking || updateView == UpdateView::Downloading)
    return;
  const auto button = [&](int slot, float x, const char *caption, bool focus, OverlayClick action) {
    const ImVec2 a{x, t + 136}, b{x + 122, t + 172};
    nextOverlayTargets[slot] = {hitRect(a, b), action};
    draw->AddRectFilled(a, b, focus ? IM_COL32(36, 104, 90, 255) : IM_COL32(47, 55, 65, 255), 4);
    label(x + (122 - ImGui::CalcTextSize(caption).x) / 2, t + 142, caption);
  };
  const bool showLater = offer && canInstallOffer;
  button(0, l + w - (showLater ? 278 : 144), text("Tamam", "OK"),
         !showLater || updateAccept, OverlayClick::UpdateAccept);
  if (showLater)
    button(1, l + w - 144, text("Daha sonra", "Later"), !updateAccept, OverlayClick::UpdateLater);
}
} // namespace pad
