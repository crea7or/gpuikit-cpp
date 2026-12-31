#pragma once
#include <source_location>
#include <stdexcept>
#include <string>

namespace test_support {
inline void require(bool ok, const char* expression, std::source_location location = std::source_location::current()) {
  if (!ok)
    throw std::runtime_error(std::string(location.file_name()) + "(" + std::to_string(location.line()) + ") " +
                             expression);
}
}  // namespace test_support
// Stringize the failing expression while evaluating it once.
#define REQUIRE(...) test_support::require(static_cast<bool>((__VA_ARGS__)), #__VA_ARGS__)
