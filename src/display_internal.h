#pragma once
#include <gpui_kit/display.h>
#include <algorithm>
#include <cmath>
namespace gpui_kit::detail {
inline constexpr auto half = .5f;
inline constexpr auto full = 100.f;
inline constexpr auto white = 0xffffffU;
inline constexpr auto byte_mask = 255U;
inline constexpr auto green = 8U, red = 16U;
inline float percentage(float value) {
  return std::isnan(value) ? 0.f : std::clamp(value, 0.f, full);
}
inline gpui::Element passive(Id id, Rect box, const ThemeTokens& theme, std::string text = {}) {
  gpui::Element node{id, box, std::move(text), gpui::Role::label, theme.surface};
  node.hitTest = node.tabStop = false;
  node.fillOpacity = 0;
  node.radius = 0;
  node.fontSize = theme.font_size;
  node.foreground = theme.foreground;
  node.align = gpui::TextAlign::center;
  return node;
}
inline unsigned contrast(unsigned rgb) {
  constexpr double crossover = .179, threshold = .04045, scale = 12.92, offset = .055, gamma = 2.4;
  const auto channel = [&](unsigned shift) {
    const double x = double((rgb >> shift) & byte_mask) / byte_mask;
    return x <= threshold ? x / scale : std::pow((x + offset) / (1 + offset), gamma);
  };
  constexpr auto r = .2126, g = .7152, b = .0722;
  return r * channel(red) + g * channel(green) + b * channel(0) > crossover ? 0 : white;
}
inline float cycle(Time elapsed, Time duration) {
  duration = std::max(duration, Time{1});
  return static_cast<float>((std::max(elapsed, Time::zero()) % duration).count()) /
         static_cast<float>(duration.count());
}
inline size_t next_byte(std::string_view text, size_t i) {
  ++i;
  while (i < text.size() && gpui::is_utf8_continuation(text[i]))
    ++i;
  return i;
}
gpui::Bitmap transform_image(gpui::Bitmap image, float degrees, bool square);
}  // namespace gpui_kit::detail
