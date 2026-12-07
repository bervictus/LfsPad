#pragma once
#include "core.hpp"
#include <array>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

namespace pad {
struct ParsedVersion {
  std::array<std::uint32_t, 4> parts{};
};

inline bool parseComparableVersion(std::string_view text, ParsedVersion &out) {
  if (!validUpdateVersion(text))
    return false;
  out = {};
  std::size_t index = 0;
  std::size_t pos = 0;
  while (pos <= text.size() && index < out.parts.size()) {
    const auto dot = text.find('.', pos);
    const auto end = dot == std::string_view::npos ? text.size() : dot;
    std::uint32_t value = 0;
    for (std::size_t i = pos; i < end; ++i)
      value = value * 10u + std::uint32_t(text[i] - '0');
    out.parts[index++] = value;
    if (dot == std::string_view::npos)
      break;
    pos = dot + 1;
  }
  return true;
}

inline int compareVersions(const ParsedVersion &a, const ParsedVersion &b) {
  for (std::size_t i = 0; i < a.parts.size(); ++i) {
    if (a.parts[i] < b.parts[i])
      return -1;
    if (a.parts[i] > b.parts[i])
      return 1;
  }
  return 0;
}

inline bool allowedUpdateHost(std::wstring_view host) {
  static constexpr std::wstring_view allowed[] = {
      L"api.github.com", L"github.com",
      L"release-assets.githubusercontent.com", L"objects.githubusercontent.com"};
  auto eqIgnoreAsciiCase = [](std::wstring_view a, std::wstring_view b) {
    if (a.size() != b.size())
      return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
      wchar_t ca = a[i];
      wchar_t cb = b[i];
      if (ca >= L'A' && ca <= L'Z')
        ca = wchar_t(ca - L'A' + L'a');
      if (cb >= L'A' && cb <= L'Z')
        cb = wchar_t(cb - L'A' + L'a');
      if (ca != cb)
        return false;
    }
    return true;
  };
  for (const auto item : allowed)
    if (eqIgnoreAsciiCase(host, item))
      return true;
  return false;
}

enum class ReleaseCheckStatus { Current, Offer, Error };

struct ReleaseCheckResult {
  ReleaseCheckStatus status = ReleaseCheckStatus::Error;
  std::string version;
  std::string hash;
};

namespace detail {
class JsonCursor {
public:
  static constexpr int maxDepth = 32;
  explicit JsonCursor(std::string_view input) : s(input) {}

  void skipWs() {
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\r' || s[p] == '\n'))
      ++p;
  }
  bool atEnd() {
    skipWs();
    return p == s.size();
  }
  bool consume(char ch) {
    skipWs();
    if (p < s.size() && s[p] == ch) {
      ++p;
      return true;
    }
    return false;
  }
  char peek() {
    skipWs();
    return p < s.size() ? s[p] : '\0';
  }
  bool readBool(bool &value) {
    skipWs();
    if (s.substr(p, 4) == "true") {
      p += 4;
      value = true;
      return true;
    }
    if (s.substr(p, 5) == "false") {
      p += 5;
      value = false;
      return true;
    }
    return false;
  }
  bool readNull() {
    skipWs();
    if (s.substr(p, 4) == "null") {
      p += 4;
      return true;
    }
    return false;
  }
  bool readString(std::string &out) {
    skipWs();
    if (p >= s.size() || s[p] != '"')
      return false;
    ++p;
    out.clear();
    while (p < s.size()) {
      const unsigned char c = static_cast<unsigned char>(s[p++]);
      if (c == '"')
        return true;
      if (c < 0x20)
        return false;
      if (c != '\\') {
        out.push_back(char(c));
        continue;
      }
      if (p >= s.size())
        return false;
      const char esc = s[p++];
      switch (esc) {
      case '"': out.push_back('"'); break;
      case '\\': out.push_back('\\'); break;
      case '/': out.push_back('/'); break;
      case 'b': out.push_back('\b'); break;
      case 'f': out.push_back('\f'); break;
      case 'n': out.push_back('\n'); break;
      case 'r': out.push_back('\r'); break;
      case 't': out.push_back('\t'); break;
      case 'u': {
        std::uint32_t cp = 0;
        if (!readHex4(cp))
          return false;
        if (cp >= 0xD800 && cp <= 0xDBFF) {
          if (p + 2 <= s.size() && s[p] == '\\' && s[p + 1] == 'u') {
            p += 2;
            std::uint32_t low = 0;
            if (!readHex4(low) || low < 0xDC00 || low > 0xDFFF)
              return false;
            cp = 0x10000u + (((cp - 0xD800u) << 10) | (low - 0xDC00u));
          } else {
            return false;
          }
        } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
          return false;
        }
        appendUtf8(cp, out);
        break;
      }
      default:
        return false;
      }
    }
    return false;
  }
  bool readNonNegativeInt(std::uint64_t &value, bool &isInt) {
    skipWs();
    if (p >= s.size())
      return false;
    const std::size_t start = p;
    if (s[p] == '-') {
      isInt = false;
      return skipNumberBody();
    }
    if (!std::isdigit(static_cast<unsigned char>(s[p])))
      return false;
    if (s[p] == '0') {
      ++p;
      if (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p])))
        return false;
    } else {
      while (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p])))
        ++p;
    }
    const std::size_t digitsEnd = p;
    if (p < s.size() && (s[p] == '.' || s[p] == 'e' || s[p] == 'E')) {
      p = start;
      isInt = false;
      return skipNumberBody();
    }
    std::uint64_t acc = 0;
    for (std::size_t i = start; i < digitsEnd; ++i) {
      const unsigned digit = unsigned(s[i] - '0');
      if (acc > (UINT64_MAX - digit) / 10u) {
        isInt = false;
        return true;
      }
      acc = acc * 10u + digit;
    }
    value = acc;
    isInt = true;
    return true;
  }
  bool skipValue(int depth) {
    if (depth >= maxDepth)
      return false;
    const char ch = peek();
    if (ch == '"') {
      std::string dummy;
      return readString(dummy);
    }
    if (ch == '{') {
      ++p;
      if (consume('}'))
        return true;
      std::string key;
      for (;;) {
        if (!readString(key) || !consume(':'))
          return false;
        if (!skipValue(depth + 1))
          return false;
        if (consume('}'))
          return true;
        if (!consume(','))
          return false;
      }
    }
    if (ch == '[') {
      ++p;
      if (consume(']'))
        return true;
      for (;;) {
        if (!skipValue(depth + 1))
          return false;
        if (consume(']'))
          return true;
        if (!consume(','))
          return false;
      }
    }
    if (ch == 't' || ch == 'f') {
      bool b = false;
      return readBool(b);
    }
    if (ch == 'n')
      return readNull();
    return skipNumberBody();
  }

private:
  std::string_view s;
  std::size_t p = 0;

  bool readHex4(std::uint32_t &out) {
    if (p + 4 > s.size())
      return false;
    out = 0;
    for (int i = 0; i < 4; ++i) {
      const char ch = s[p++];
      unsigned nibble = 0;
      if (ch >= '0' && ch <= '9')
        nibble = unsigned(ch - '0');
      else if (ch >= 'a' && ch <= 'f')
        nibble = unsigned(ch - 'a' + 10);
      else if (ch >= 'A' && ch <= 'F')
        nibble = unsigned(ch - 'A' + 10);
      else
        return false;
      out = (out << 4) | nibble;
    }
    return true;
  }
  static void appendUtf8(std::uint32_t cp, std::string &out) {
    if (cp <= 0x7Fu) {
      out.push_back(char(cp));
    } else if (cp <= 0x7FFu) {
      out.push_back(char(0xC0u | (cp >> 6)));
      out.push_back(char(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0xFFFFu) {
      out.push_back(char(0xE0u | (cp >> 12)));
      out.push_back(char(0x80u | ((cp >> 6) & 0x3Fu)));
      out.push_back(char(0x80u | (cp & 0x3Fu)));
    } else {
      out.push_back(char(0xF0u | (cp >> 18)));
      out.push_back(char(0x80u | ((cp >> 12) & 0x3Fu)));
      out.push_back(char(0x80u | ((cp >> 6) & 0x3Fu)));
      out.push_back(char(0x80u | (cp & 0x3Fu)));
    }
  }
  bool skipNumberBody() {
    skipWs();
    if (p < s.size() && s[p] == '-')
      ++p;
    if (p >= s.size() || !std::isdigit(static_cast<unsigned char>(s[p])))
      return false;
    if (s[p] == '0') {
      ++p;
      if (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p])))
        return false;
    } else {
      while (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p])))
        ++p;
    }
    if (p < s.size() && s[p] == '.') {
      ++p;
      if (p >= s.size() || !std::isdigit(static_cast<unsigned char>(s[p])))
        return false;
      while (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p])))
        ++p;
    }
    if (p < s.size() && (s[p] == 'e' || s[p] == 'E')) {
      ++p;
      if (p < s.size() && (s[p] == '+' || s[p] == '-'))
        ++p;
      if (p >= s.size() || !std::isdigit(static_cast<unsigned char>(s[p])))
        return false;
      while (p < s.size() && std::isdigit(static_cast<unsigned char>(s[p])))
        ++p;
    }
    return true;
  }
};

struct ReleaseCandidate {
  bool hasDraft = false, draft = false;
  bool hasPrerelease = false, prerelease = false;
  std::string tagName;
  std::string version;
  ParsedVersion parsedVersion;
  bool validVersion = false;
  int matchingAssetCount = 0;
  bool winningAssetValid = false;
  std::string winningHash;
};

struct ParsedAsset {
  std::string name;
  std::string state;
  std::string downloadUrl;
  std::string digest;
  std::uint64_t size = 0;
  bool validSize = false;
};

inline bool normalizeSha256Digest(std::string_view digest, std::string &hexOut) {
  constexpr std::string_view prefix = "sha256:";
  if (digest.size() != prefix.size() + 64 || digest.substr(0, prefix.size()) != prefix)
    return false;
  hexOut.clear();
  hexOut.reserve(64);
  for (std::size_t i = prefix.size(); i < digest.size(); ++i) {
    char ch = digest[i];
    if (ch >= 'A' && ch <= 'F')
      ch = char(ch - 'A' + 'a');
    else if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f')))
      return false;
    hexOut.push_back(ch);
  }
  return true;
}

inline bool parseReleaseAssetObject(JsonCursor &c, std::vector<ParsedAsset> &assets, int depth) {
  if (depth >= JsonCursor::maxDepth || !c.consume('{'))
    return false;
  ParsedAsset asset;
  if (!c.consume('}')) {
    std::string key;
    for (;;) {
      if (!c.readString(key) || !c.consume(':'))
        return false;
      if (key == "name" && c.peek() == '"') {
        if (!c.readString(asset.name))
          return false;
      } else if (key == "state" && c.peek() == '"') {
        if (!c.readString(asset.state))
          return false;
      } else if (key == "browser_download_url" && c.peek() == '"') {
        if (!c.readString(asset.downloadUrl))
          return false;
      } else if (key == "digest" && c.peek() == '"') {
        if (!c.readString(asset.digest))
          return false;
      } else if (key == "size") {
        if (c.peek() == 'n') {
          if (!c.readNull())
            return false;
        } else {
          if (!c.readNonNegativeInt(asset.size, asset.validSize))
            return false;
        }
      } else {
        if (!c.skipValue(depth + 1))
          return false;
      }
      if (c.consume('}'))
        break;
      if (!c.consume(','))
        return false;
    }
  }
  assets.push_back(std::move(asset));
  return true;
}

inline bool parseReleaseObject(JsonCursor &c, ReleaseCandidate &out) {
  if (!c.consume('{'))
    return false;
  std::vector<ParsedAsset> assets;
  if (!c.consume('}')) {
    std::string key;
    for (;;) {
      if (!c.readString(key) || !c.consume(':'))
        return false;
      if (key == "draft" && (c.peek() == 't' || c.peek() == 'f')) {
        if (!c.readBool(out.draft))
          return false;
        out.hasDraft = true;
      } else if (key == "prerelease" && (c.peek() == 't' || c.peek() == 'f')) {
        if (!c.readBool(out.prerelease))
          return false;
        out.hasPrerelease = true;
      } else if (key == "tag_name" && c.peek() == '"') {
        if (!c.readString(out.tagName))
          return false;
      } else if (key == "assets" && c.peek() == '[') {
        c.consume('[');
        if (!c.consume(']')) {
          for (;;) {
            if (!parseReleaseAssetObject(c, assets, 2))
              return false;
            if (c.consume(']'))
              break;
            if (!c.consume(','))
              return false;
          }
        }
      } else {
        if (!c.skipValue(1))
          return false;
      }
      if (c.consume('}'))
        break;
      if (!c.consume(','))
        return false;
    }
  }
  if (out.tagName.size() >= 2 && out.tagName[0] == 'v') {
    const std::string_view ver = std::string_view(out.tagName).substr(1);
    if (parseComparableVersion(ver, out.parsedVersion)) {
      out.version.assign(ver.data(), ver.size());
      out.validVersion = true;
    }
  }
  if (out.validVersion) {
    constexpr std::uint64_t maxArchiveSize = 24ull * 1024ull * 1024ull;
    const std::string primaryName = "LfsPad-" + out.version + "-win32.zip";
    const std::string legacyName = "LfsPad-" + out.version + "-rfs-win32.zip";
    for (const auto &asset : assets) {
      if (asset.name != primaryName && asset.name != legacyName)
        continue;
      const std::string expectedUrl =
          "https://github.com/bervictus/LfsPad/releases/download/" + out.tagName + "/" + asset.name;
      ++out.matchingAssetCount;
      std::string hex;
      if (out.matchingAssetCount == 1 && asset.state == "uploaded" &&
          asset.downloadUrl == expectedUrl && asset.validSize &&
          asset.size > 0 && asset.size <= maxArchiveSize &&
          normalizeSha256Digest(asset.digest, hex)) {
        out.winningAssetValid = true;
        out.winningHash = std::move(hex);
      } else {
        out.winningAssetValid = false;
        out.winningHash.clear();
      }
    }
  }
  return true;
}
} // namespace detail

inline ReleaseCheckResult evaluateGitHubReleasesJson(std::string_view json,
                                                   std::string_view runningVersion) {
  ParsedVersion current{};
  if (!parseComparableVersion(runningVersion, current))
    return {};
  const bool allowPrerelease = current.parts[0] == 0;
  detail::JsonCursor cursor(json);
  if (!cursor.consume('['))
    return {};

  bool hasBest = false;
  detail::ReleaseCandidate best{};
  if (!cursor.consume(']')) {
    for (;;) {
      detail::ReleaseCandidate candidate;
      if (!detail::parseReleaseObject(cursor, candidate))
        return {};
      if (candidate.hasDraft && !candidate.draft &&
          candidate.hasPrerelease && (allowPrerelease || !candidate.prerelease) &&
          candidate.validVersion) {
        if (!hasBest || compareVersions(candidate.parsedVersion, best.parsedVersion) > 0) {
          best = std::move(candidate);
          hasBest = true;
        }
      }
      if (cursor.consume(']'))
        break;
      if (!cursor.consume(','))
        return {};
    }
  }
  if (!cursor.atEnd())
    return {};
  if (!hasBest || compareVersions(best.parsedVersion, current) <= 0)
    return {ReleaseCheckStatus::Current, {}, {}};
  if (!best.hasPrerelease || best.matchingAssetCount != 1 || !best.winningAssetValid)
    return {ReleaseCheckStatus::Error, {}, {}};
  return {ReleaseCheckStatus::Offer, std::move(best.version), std::move(best.winningHash)};
}
} // namespace pad
