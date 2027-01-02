#pragma once
#include <gpui_kit/chart.h>
#include <gpui_kit/backend.h>
#include "composition_internal.h"
#include <charconv>
#include <cmath>
#include <numbers>
namespace gpui_kit::plot_detail {
using namespace composition;
using gpui::Point;
using KindOf = PlotKind;
constexpr float tau = 2 * std::numbers::pi_v<float>, row = 20, gutter = 76, inset = 8, radius = 3;
constexpr size_t tick_limit = 64;
constexpr std::array palette{0x2477ceu, 0x139682u, 0xe48c27u, 0xaa60c9u, 0xda5966u, 0x478aafu};
inline unsigned color(size_t i) {
  return palette.at(i % palette.size());
}
inline std::string number(double value) {
  constexpr size_t capacity = 64;
  std::array<char, capacity> bytes{};
  constexpr int precision = 6;
  auto result = std::to_chars(bytes.data(), std::to_address(bytes.end()), value, std::chars_format::general, precision);
  return {bytes.data(), result.ptr};
}
inline std::string rgb(unsigned color) {
  constexpr auto mask = 0xffffffu, flag = 0x1000000u;
  constexpr size_t capacity = 8;
  constexpr int hexadecimal = 16;
  std::array<char, capacity> bytes{};
  std::to_chars(bytes.data(), std::to_address(bytes.end()), (color & mask) | flag, hexadecimal);
  bytes.front() = '#';
  return {bytes.data(), bytes.size() - 1};
}
inline std::string xy(Point p) {
  return number(p.x) + " " + number(p.y) + " ";
}
inline Point radial(Point center, float angle, float r) {
  return {center.x + r * std::sin(angle), center.y - r * std::cos(angle)};
}
inline std::string category(const PlotData& d, size_t i) {
  return i < d.labels.size() ? d.labels[i] : std::to_string(i + 1);
}
struct Mark {
  PlotHit hit;
  Rect box{};
  std::optional<PlotArc> arc = {};
  std::optional<SankeyLinkLayout> ribbon = {};
};
struct Label {
  Rect box;
  std::string text;
};
struct Canvas {
  std::string svg;
  size_t gradients{};
  void path(std::string_view d, unsigned color, float stroke = 0, float opacity = 1, std::string_view extra = {});
  void line(Point a, Point b, unsigned color, std::string_view extra = {});
  void rect(Rect, unsigned, float corner = 0, std::optional<unsigned> gradient = {});
  void dot(Point, unsigned, float);
};
std::string curve(std::span<const Point>, PlotCurve);
struct Drawing {
  std::reference_wrapper<const PlotData> data_ref;
  std::reference_wrapper<const PlotOptions> style_ref;
  std::reference_wrapper<const ThemeTokens> theme_ref;
  std::reference_wrapper<const PlotAppear> appear_ref;
  PlotKind kind;
  float progress;
  Rect box;
  Canvas ink;
  std::vector<Label> labels;
  std::vector<Mark> marks;
  void cartesian();
  void pie();
  void radar();
  void flows();
  void trace(const PlotSeries&, size_t, const ScaleLinear&, const ScaleBand&, size_t, const std::vector<StackPoint>&);
  void candle(const ScaleLinear&, const ScaleBand&);
  void text(Point p, std::string title, float width = gutter);
};
}  // namespace gpui_kit::plot_detail
namespace gpui_kit {
struct Plot::Frame {
  Rect viewport;
  unsigned border{}, accent{}, danger{};
  float progress{}, spread{};
  gpui::Bitmap image;
  std::vector<plot_detail::Label> labels;
  std::vector<plot_detail::Mark> marks;
  Rect area;
};
}  // namespace gpui_kit
