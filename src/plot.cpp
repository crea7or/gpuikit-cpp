#include <gpui_kit/chart.h>
#include <algorithm>
#include <cmath>
#include <numbers>
namespace gpui_kit {
namespace {
constexpr float turn = 2 * std::numbers::pi_v<float>, half = .5f;
size_t closest(size_t count, float pos, float origin, float step) {
  if (!count || step == 0 || !std::isfinite(pos))
    return 0;
  return size_t(std::clamp(std::round((pos - origin) / step), 0.f, float(count - 1)));
}
}  // namespace
ScaleLinear ScaleLinear::fit(std::span<const double> values, float start, float end) {
  ScaleLinear result{0, 0, start, end};
  bool first = true;
  for (auto v : values)
    if (std::isfinite(v)) {
      result.low = first ? v : std::min(result.low, v);
      result.high = first ? v : std::max(result.high, v);
      first = false;
    }
  return result;
}
std::optional<float> ScaleLinear::tick(double v) const {
  if (low == high || !std::isfinite(v))
    return {};
  double ratio =
      std::isfinite(high - low) ? (v - low) / (high - low) : (v * half - low * half) / (high * half - low * half);
  auto pos = std::lerp(double(start), double(end), ratio);
  if (!std::isfinite(pos) || std::abs(pos) > std::numeric_limits<float>::max())
    return {};
  return float(pos);
}
std::optional<float> ScalePoint::tick(size_t i) const {
  if (i >= count)
    return {};
  return std::lerp(start, end, count == 1 ? half : float(i) / float(count - 1));
}
size_t ScalePoint::nearest(float x) const {
  return closest(count, x, start, count > 1 ? (end - start) / float(count - 1) : 0);
}
float ScaleBand::step() const {
  if (!count)
    return 0;
  return (end - start) / std::max(1.f, float(count) - std::clamp(inner, 0.f, 1.f) + 2 * std::max(0.f, outer));
}
float ScaleBand::width() const {
  return std::clamp(std::abs(step()) * (1 - std::clamp(inner, 0.f, 1.f)), 0.f, std::max(0.f, maximum));
}
std::optional<float> ScaleBand::tick(size_t i) const {
  if (i >= count)
    return {};
  return start + (end - start - step() * float(count - 1)) * half + float(i) * step() - width() * half;
}
size_t ScaleBand::nearest(float x) const {
  return closest(count, x, tick(0).value_or(0) + width() * half, step());
}
gpui::Point PlotArc::centroid() const {
  float angle = (start + end) * half, r = (inner + outer) * half;
  return {center.x + std::sin(angle) * r, center.y - std::cos(angle) * r};
}
bool PlotArc::contains(gpui::Point p) const {
  float dx = p.x - center.x, dy = p.y - center.y;
  float r = std::hypot(dx, dy), angle = std::atan2(dx, -dy);
  if (angle < 0)
    angle += turn;
  return r >= inner && r <= outer && angle >= start && angle < end;
}
std::vector<PlotArc> pie_arcs(std::span<const double> values, gpui::Point center, float outer, float inner) {
  std::vector<PlotArc> result;
  auto max = ScaleLinear::fit(values, 0, 1).high;
  if (max <= 0 || outer <= 0)
    return result;
  double total = 0;
  for (auto v : values)
    if (v > 0 && std::isfinite(v))
      total += v / max;
  double sum = 0;
  for (size_t i = 0; i < values.size(); ++i) {
    auto v = values[i];
    if (v <= 0 || !std::isfinite(v))
      continue;
    auto start = float(sum / total) * turn;
    sum += v / max;
    result.push_back({i, start, float(sum / total) * turn, std::clamp(inner, 0.f, outer), outer, center});
  }
  return result;
}
std::vector<std::vector<StackPoint>> stack_series(std::span<const std::vector<double>> data) {
  std::vector<std::vector<StackPoint>> result;
  std::vector<double> positive, negative;
  for (auto& row : data) {
    auto& stack = result.emplace_back();
    for (size_t i = 0; i < row.size(); ++i) {
      auto v = row[i];
      auto& totals = v < 0 ? negative : positive;
      if (i >= totals.size())
        totals.resize(row.size());
      auto& sum = totals[i];
      stack.push_back({sum, sum + v});
      if (std::isfinite(sum + v))
        sum += v;
    }
  }
  return result;
}
float PlotAppear::progress(Time elapsed, bool reduced) const {
  if (!generation || reduced || duration.count() <= 0)
    return 1;
  return std::clamp(float(elapsed.count()) / float(duration.count()), 0.f, 1.f);
}
float PlotAppear::mark(float progress, size_t index, size_t count) const {
  constexpr float limit = .95f;
  float spread = std::clamp(stagger, 0.f, limit);
  if (count <= 1 || progress >= 1)
    return progress;
  return std::clamp((progress - spread * float(index) / float(count - 1)) / (1 - spread), 0.f, 1.f);
}
}  // namespace gpui_kit
