#pragma once
#include "language.hpp"
#include <array>
#include <cstddef>

namespace pad {
struct TranslationEntry {
  const char *en;
  // Order: DE, FR, ES, PT-BR, PL, RU
  std::array<const char *, 6> values;
};

const TranslationEntry *translationTable(std::size_t &count);
} // namespace pad
