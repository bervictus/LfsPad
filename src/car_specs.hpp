#pragma once
#include <array>
#include <cstddef>
#include <cstdio>
#include <string>
#include <string_view>

namespace pad {
inline constexpr double defaultCarWheelbase = 2.65;
inline constexpr double defaultCarRedlineRadPerSec = 785.0;

struct CarSpec {
  const char *code;
  double wheelbase;
  double baseLatAccel;
  bool openWheel;
  double redlineRadPerSec;
};

inline constexpr std::array<CarSpec, 20> officialCarSpecs{{
    {"MRT", 1.54, 18.0, true, 1310.0},
    {"UF1", 2.04, 13.5, false, 760.0},
    {"UFR", 2.04, 17.0, false, 940.0},
    {"LX4", 2.26, 14.5, false, 920.0},
    {"LX6", 2.26, 15.0, false, 920.0},
    {"RAC", 2.34, 14.5, false, 760.0},
    {"XFG", 2.47, 13.5, false, 820.0},
    {"XFR", 2.47, 17.5, false, 920.0},
    {"FBM", 2.50, 18.5, true, 965.0},
    {"XRG", 2.55, 13.5, false, 760.0},
    {"XRT", 2.55, 14.5, false, 785.0},
    {"XRR", 2.55, 19.5, false, 840.0},
    {"RB4", 2.57, 14.5, false, 785.0},
    {"FXO", 2.60, 14.0, false, 785.0},
    {"FXR", 2.60, 19.5, false, 840.0},
    {"FZ5", 2.62, 15.0, false, 840.0},
    {"FZR", 2.62, 19.5, false, 840.0},
    {"FOX", 2.65, 20.0, true, 920.0},
    {"FO8", 2.75, 22.5, true, 965.0},
    {"BF1", 3.12, 28.0, true, 2040.0},
}};

inline bool isAsciiUpperAlnum(unsigned char ch) {
  return (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9');
}

inline std::string decodeCarCode(const unsigned char cname[4]) {
  if (!cname)
    return {};
  if (cname[3] == 0 && isAsciiUpperAlnum(cname[0]) && isAsciiUpperAlnum(cname[1]) &&
      isAsciiUpperAlnum(cname[2])) {
    return std::string{char(cname[0]), char(cname[1]), char(cname[2])};
  }
  const unsigned modId = unsigned(cname[0]) | (unsigned(cname[1]) << 8) | (unsigned(cname[2]) << 16);
  if (!modId)
    return {};
  char hex[7]{};
  std::snprintf(hex, sizeof(hex), "%02X%02X%02X", cname[2], cname[1], cname[0]);
  return std::string(hex);
}

inline bool validCarProfileKey(std::string_view key) {
  if (key.size() < 3 || key.size() > 6)
    return false;
  for (unsigned char ch : key)
    if (!isAsciiUpperAlnum(ch))
      return false;
  return true;
}

inline const CarSpec *findCarSpec(std::string_view code) {
  for (const auto &spec : officialCarSpecs)
    if (code == spec.code)
      return &spec;
  return nullptr;
}

inline double carWheelbase(std::string_view code) {
  const auto *spec = findCarSpec(code);
  return spec ? spec->wheelbase : defaultCarWheelbase;
}

inline double carRedlineRadPerSec(std::string_view code) {
  const auto *spec = findCarSpec(code);
  return spec ? spec->redlineRadPerSec : defaultCarRedlineRadPerSec;
}

inline float normalizedRpm(float engineSpeed, float redlineRadPerSec) {
  if (engineSpeed <= 80.f)
    return 0.f;
  const float denom = redlineRadPerSec > 280.f ? (redlineRadPerSec - 80.f) : 200.f;
  const float norm = (engineSpeed - 80.f) / denom;
  return norm < 0.f ? 0.f : norm > 1.f ? 1.f : norm;
}
} // namespace pad
