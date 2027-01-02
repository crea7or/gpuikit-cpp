#pragma once
#include <algorithm>
#include <chrono>
namespace gpui_kit::detail {
// Move an animation between 0 and 1 by elapsed time.
inline float advance_progress(
    float progress, bool forward, std::chrono::milliseconds elapsed, int duration_ms, bool reduced) {
  const auto step =
      reduced ? 1.f : std::max(0.f, static_cast<float>(elapsed.count()) / static_cast<float>(duration_ms));
  return std::clamp(progress + (forward ? step : -step), 0.f, 1.f);
}
}  // namespace gpui_kit::detail
