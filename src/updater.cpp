#include "runtime_state.hpp"
#include "update_check.hpp"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <mutex>
#include <winhttp.h>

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

static std::mutex checkMutex;
static HANDLE checkThread = nullptr;
static std::atomic<bool> checkDone{false};
static std::atomic<bool> checkCancel{false};
static HINTERNET activeSession = nullptr;
static HINTERNET activeConnect = nullptr;
static HINTERNET activeRequest = nullptr;
static ReleaseCheckResult checkResult{};

static void closeHandleSlot(HINTERNET &slot) {
  HINTERNET handle = nullptr;
  {
    std::lock_guard<std::mutex> lock(checkMutex);
    handle = slot;
    slot = nullptr;
  }
  if (handle)
    WinHttpCloseHandle(handle);
}

static void abortActiveWinHttp() {
  closeHandleSlot(activeRequest);
  closeHandleSlot(activeConnect);
  closeHandleSlot(activeSession);
}

static bool isSafeExistingFilePath(const std::wstring &filePath) {
  if (filePath.empty())
    return false;
  for (wchar_t ch : filePath) {
    if (ch == L'"' || ch < 0x20)
      return false;
  }
  const DWORD attrs = GetFileAttributesW(filePath.c_str());
  if (attrs == INVALID_FILE_ATTRIBUTES ||
      (attrs & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)))
    return false;
  std::wstring current = filePath;
  for (;;) {
    const auto slash = current.find_last_of(L"\\/");
    if (slash == std::wstring::npos)
      break;
    current.resize(slash);
    if (current.empty())
      break;
    if (current.size() == 2 && current[1] == L':') {
      const std::wstring driveRoot = current + L"\\";
      const DWORD rootAttrs = GetFileAttributesW(driveRoot.c_str());
      return rootAttrs != INVALID_FILE_ATTRIBUTES &&
             (rootAttrs & FILE_ATTRIBUTE_DIRECTORY) &&
             !(rootAttrs & FILE_ATTRIBUTE_REPARSE_POINT);
    }
    if (current.size() <= 2 && current[0] == L'\\')
      break;
    const DWORD dirAttrs = GetFileAttributesW(current.c_str());
    if (dirAttrs == INVALID_FILE_ATTRIBUTES ||
        !(dirAttrs & FILE_ATTRIBUTE_DIRECTORY) ||
        (dirAttrs & FILE_ATTRIBUTE_REPARSE_POINT))
      return false;
  }
  return true;
}

static bool validSha256HexLower(std::string_view value) {
  if (value.size() != 64)
    return false;
  for (char ch : value) {
    if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f')))
      return false;
  }
  return true;
}

static bool hasUpdateWorker() {
  const auto worker = path(L"addons\\LfsPad\\update\\update.ps1");
  return isSafeExistingFilePath(worker);
}

static bool crackHttpsUrl(std::wstring_view url, std::wstring &hostOut, std::wstring &pathOut) {
  if (url.empty() || url.size() > 2048)
    return false;
  URL_COMPONENTSW uc{};
  uc.dwStructSize = sizeof(uc);
  wchar_t hostBuf[256]{};
  wchar_t pathBuf[2048]{};
  wchar_t extraBuf[1024]{};
  uc.lpszHostName = hostBuf;
  uc.dwHostNameLength = _countof(hostBuf);
  uc.lpszUrlPath = pathBuf;
  uc.dwUrlPathLength = _countof(pathBuf);
  uc.lpszExtraInfo = extraBuf;
  uc.dwExtraInfoLength = _countof(extraBuf);
  if (!WinHttpCrackUrl(url.data(), DWORD(url.size()), 0, &uc))
    return false;
  if (uc.nScheme != INTERNET_SCHEME_HTTPS || uc.nPort != INTERNET_DEFAULT_HTTPS_PORT ||
      uc.dwUserNameLength != 0 || uc.dwPasswordLength != 0 || !uc.dwHostNameLength)
    return false;
  hostOut.assign(uc.lpszHostName, uc.dwHostNameLength);
  if (!allowedUpdateHost(hostOut))
    return false;
  pathOut.assign(uc.lpszUrlPath, uc.dwUrlPathLength);
  if (uc.dwExtraInfoLength)
    pathOut.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
  if (pathOut.empty())
    pathOut = L"/";
  return true;
}

static bool fetchGitHubReleasesJson(std::string &bodyOut) {
  bodyOut.clear();
  std::wstring userAgent = L"LfsPad/";
  const std::string ver = LFSPAD_VERSION;
  userAgent.append(ver.begin(), ver.end());

  HINTERNET session = WinHttpOpen(userAgent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session)
    session = WinHttpOpen(userAgent.c_str(), WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                          WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session)
    return false;
  {
    std::lock_guard<std::mutex> lock(checkMutex);
    if (checkCancel.load()) {
      WinHttpCloseHandle(session);
      return false;
    }
    activeSession = session;
  }

  WinHttpSetTimeouts(session, 15000, 15000, 15000, 15000);
  DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
  if (!WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols))) {
    protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
    WinHttpSetOption(session, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof(protocols));
  }

  std::wstring currentHost = L"api.github.com";
  std::wstring currentPath = L"/repos/bervictus/LfsPad/releases?per_page=100";
  const ULONGLONG deadline = GetTickCount64() + 30000;
  constexpr DWORD maxPayloadBytes = 1024u * 1024u;
  bool ok = false;

  for (int redirect = 0; redirect < 5 && !checkCancel.load() && GetTickCount64() < deadline;
       ++redirect) {
    HINTERNET connect = WinHttpConnect(session, currentHost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connect)
      break;
    {
      std::lock_guard<std::mutex> lock(checkMutex);
      if (checkCancel.load()) {
        WinHttpCloseHandle(connect);
        break;
      }
      activeConnect = connect;
    }

    HINTERNET request = WinHttpOpenRequest(
        connect, L"GET", currentPath.c_str(), nullptr, WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE | WINHTTP_FLAG_REFRESH);
    if (!request) {
      closeHandleSlot(activeConnect);
      break;
    }
    {
      std::lock_guard<std::mutex> lock(checkMutex);
      if (checkCancel.load()) {
        WinHttpCloseHandle(request);
        break;
      }
      activeRequest = request;
    }

    DWORD redirectPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
    WinHttpSetOption(request, WINHTTP_OPTION_REDIRECT_POLICY, &redirectPolicy, sizeof(redirectPolicy));
    static constexpr wchar_t headers[] =
        L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n";

    bool sent = WinHttpSendRequest(request, headers, DWORD(-1), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
                WinHttpReceiveResponse(request, nullptr);
    DWORD statusCode = 0;
    DWORD statusSize = sizeof(statusCode);
    if (sent && !WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                     WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize,
                                     WINHTTP_NO_HEADER_INDEX)) {
      sent = false;
    }

    if (!sent || checkCancel.load()) {
      closeHandleSlot(activeRequest);
      closeHandleSlot(activeConnect);
      break;
    }

    if (statusCode == 301 || statusCode == 302 || statusCode == 303 ||
        statusCode == 307 || statusCode == 308) {
      wchar_t location[2048]{};
      DWORD locBytes = sizeof(location);
      const bool hasLoc = WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION,
                                              WINHTTP_HEADER_NAME_BY_INDEX, location, &locBytes,
                                              WINHTTP_NO_HEADER_INDEX);
      closeHandleSlot(activeRequest);
      closeHandleSlot(activeConnect);
      if (!hasLoc || !location[0])
        break;
      std::wstring nextHost, nextPath;
      if (location[0] == L'/' && location[1] != L'/') {
        nextHost = currentHost;
        nextPath = location;
      } else if (!crackHttpsUrl(location, nextHost, nextPath)) {
        break;
      }
      currentHost = std::move(nextHost);
      currentPath = std::move(nextPath);
      continue;
    }

    if (statusCode != 200) {
      closeHandleSlot(activeRequest);
      closeHandleSlot(activeConnect);
      break;
    }

    wchar_t lenBuf[32]{};
    DWORD lenBufBytes = sizeof(lenBuf);
    if (WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                            lenBuf, &lenBufBytes, WINHTTP_NO_HEADER_INDEX)) {
      wchar_t *end = nullptr;
      const unsigned long long contentLength = std::wcstoull(lenBuf, &end, 10);
      if (end != lenBuf && contentLength > maxPayloadBytes) {
        closeHandleSlot(activeRequest);
        closeHandleSlot(activeConnect);
        break;
      }
    }

    bool readOk = true;
    while (!checkCancel.load() && GetTickCount64() < deadline) {
      DWORD available = 0;
      if (!WinHttpQueryDataAvailable(request, &available)) {
        readOk = false;
        break;
      }
      if (!available)
        break;
      if (available > maxPayloadBytes || bodyOut.size() + available > maxPayloadBytes) {
        readOk = false;
        break;
      }
      const std::size_t oldSize = bodyOut.size();
      bodyOut.resize(oldSize + available);
      DWORD bytesRead = 0;
      if (!WinHttpReadData(request, bodyOut.data() + oldSize, available, &bytesRead)) {
        readOk = false;
        break;
      }
      bodyOut.resize(oldSize + bytesRead);
    }
    closeHandleSlot(activeRequest);
    closeHandleSlot(activeConnect);
    ok = readOk && !checkCancel.load() && GetTickCount64() < deadline && !bodyOut.empty();
    break;
  }

  abortActiveWinHttp();
  if (!ok)
    bodyOut.clear();
  return ok;
}

static DWORD WINAPI checkThreadProc(LPVOID) {
  std::string json;
  ReleaseCheckResult outcome{};
  if (fetchGitHubReleasesJson(json))
    outcome = evaluateGitHubReleasesJson(json, LFSPAD_VERSION);
  if (!checkCancel.load()) {
    std::lock_guard<std::mutex> lock(checkMutex);
    checkResult = std::move(outcome);
  }
  checkDone.store(true);
  return 0;
}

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

bool updateBusy() { return updateWorker != nullptr || checkThread != nullptr; }
void closeUpdateWorker() {
  checkCancel.store(true);
  abortActiveWinHttp();
  if (checkThread) {
    WaitForSingleObject(checkThread, 1500);
    CloseHandle(checkThread);
    checkThread = nullptr;
  }
  checkDone.store(false);
  if (updateWorker) {
    CloseHandle(updateWorker);
    updateWorker = nullptr;
  }
}

bool startUpdate(bool install, bool automatic) {
  if (updateBusy())
    return false;
  if (!install) {
    if (automatic && !hasUpdateWorker())
      return false;
    checkCancel.store(false);
    checkDone.store(false);
    {
      std::lock_guard<std::mutex> lock(checkMutex);
      checkResult = {};
    }
    HANDLE thread = CreateThread(nullptr, 0, checkThreadProc, nullptr, 0, nullptr);
    if (thread) {
      checkThread = thread;
      updateAutomatic = automatic;
      updateAccept = false;
      updateView = UpdateView::Checking;
      return true;
    }
    log("Update check thread could not start: %lu", GetLastError());
    return false;
  }

  const auto worker = path(L"addons\\LfsPad\\update\\update.ps1");
  if (!hasUpdateWorker())
    return false;
  const std::string runningVer = LFSPAD_VERSION;
  if (!validUpdateVersion(runningVer) || !validUpdateVersion(updateVersion) ||
      !validSha256HexLower(updateHash)) {
    log("Update worker blocked: invalid update parameters");
    return false;
  }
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
      L" -RunningVersion " + std::wstring(runningVer.begin(), runningVer.end()) +
      L" -RequestId " + request;
  if (automatic)
    command += L" -Automatic";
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
    updateView = UpdateView::Downloading;
    return true;
  }
  log("Update worker could not start: %lu", GetLastError());
  return false;
}

void pollUpdate(bool safeToExit, ULONGLONG now) {
  if (checkThread && checkDone.load()) {
    WaitForSingleObject(checkThread, INFINITE);
    CloseHandle(checkThread);
    checkThread = nullptr;
    checkDone.store(false);
    ReleaseCheckResult outcome{};
    {
      std::lock_guard<std::mutex> lock(checkMutex);
      outcome = checkResult;
    }
    if (updateView == UpdateView::Checking) {
      if (outcome.status == ReleaseCheckStatus::Offer) {
        updateVersion = outcome.version;
        updateHash = outcome.hash;
        updateView = UpdateView::Offer;
        updateAccept = true;
      } else if (outcome.status == ReleaseCheckStatus::Current) {
        updateView = updateAutomatic ? UpdateView::Idle : UpdateView::Current;
      } else {
        updateView = !updateAutomatic ? UpdateView::Failed : UpdateView::Idle;
      }
    }
  }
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
    updateView = UpdateView::Failed;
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
