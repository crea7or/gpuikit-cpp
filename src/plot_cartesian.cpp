#include "chart_internal.h"
namespace gpui_kit::plot_detail {
namespace {
constexpr float opacity = .22f, baseline_width = 1;
constexpr size_t density = 4;
double nice(double value) {
  if (value <= 0)
    return 0;
  constexpr double base = 10;
  auto step = std::pow(base, std::floor(std::log10(value)));
  auto result = std::ceil(value / step) * step;
  return std::isfinite(result) ? result : value;
}
std::string dash_pattern(const std::vector<float>& dash) {
  if (dash.empty())
    return {};
  std::string s = "stroke-dasharray='";
  for (auto v : dash)
    s += number(v) + " ";
  return s + "'";
}
bool valid(Candle c) {
  return std::isfinite(c.high) && std::isfinite(c.low) && std::isfinite(c.open) && std::isfinite(c.close) &&
         c.high >= std::max(c.open, c.close) && c.low <= std::min(c.open, c.close);
}
float value_pos(const ScaleLinear& scale, double value) {
  return *scale.tick(std::clamp(value, scale.low, scale.high));
}
}  // namespace
void Drawing::cartesian() {
  const auto& data = data_ref.get();
  const auto& style = style_ref.get();
  const auto& theme = theme_ref.get();
  bool candles = kind == KindOf::candlestick;
  bool horizontal = style.horizontal && kind == KindOf::bar;
  size_t count = candles ? data.candles.size() : 0;
  double low = 0, high = 0;
  bool banded = kind == KindOf::bar || candles;
  std::vector<std::vector<double>> rows;
  if (candles) {
    bool first = true;
    for (auto c : data.candles)
      if (valid(c)) {
        low = first ? c.low : std::min(low, c.low);
        high = first ? c.high : std::max(high, c.high);
        first = false;
      }
  } else
    for (auto& s : data.series) {
      count = std::max(count, s.values.size());
      banded |= s.kind == KindOf::bar;
      if (style.stacked)
        rows.push_back(s.values);
      else {
        auto range = ScaleLinear::fit(s.values, 0, 1);
        low = std::min(low, range.low);
        high = std::max(high, range.high);
      }
    }
  if (!count)
    return;
  auto stacks = stack_series(rows);
  for (auto& series : stacks)
    for (auto p : series)
      if (std::isfinite(p.end)) {
        low = std::min(low, p.end);
        high = std::max(high, p.end);
      }
  if (style.domain)
    std::tie(low, high) = *style.domain;
  else if (low == high) {
    low = std::min(0., low);
    high = std::max(1., high);
  } else if (!candles) {
    low = -nice(-low);
    high = nice(high);
  }
  auto& left = horizontal ? style.category_axis : style.value_axis;
  auto& bottom = horizontal ? style.value_axis : style.category_axis;
  if (left.visible && !left.inside) {
    auto w = std::min(gutter, box.w * half);
    box.x += w;
    box.w -= w;
  }
  if (bottom.visible && !bottom.inside)
    box.h -= std::min(row, box.h * half);
  float start = style.rtl ? box.right() : box.x, end = style.rtl ? box.x : box.right();
  ScaleLinear scale{low, high, horizontal ? start : box.bottom(), horizontal ? end : box.y};
  auto slots = std::max(count, style.band_count);
  ScaleBand band{slots,
                 horizontal ? box.y : start,
                 horizontal ? box.bottom() : end,
                 style.bar_padding,
                 style.bar_padding * half,
                 style.max_bar_width};
  auto ticks = std::clamp(style.value_axis.ticks, size_t(2), tick_limit);
  float x = box.x + (left.inside ? 1.f : -1.f) * gutter * half;
  float y = box.bottom() + (bottom.inside ? -1.f : 1.f) * row * half;
  auto dash = dash_pattern(style.dash);
  for (size_t i = 0; i < ticks; ++i) {
    auto value = std::lerp(low, high, double(i) / double(ticks - 1));
    auto p = value_pos(scale, value);
    if (style.grid) {
      if (horizontal)
        ink.line({p, box.y}, {p, box.bottom()}, theme.border, dash);
      else
        ink.line({box.x, p}, {box.right(), p}, theme.border, dash);
    }
    if (style.value_axis.visible)
      text(horizontal ? Point{p, y} : Point{x, p},
           style.value_axis.format ? style.value_axis.format(value) : number(value));
  }
  if (style.grid && style.grid_columns > 1) {
    auto columns = std::min(style.grid_columns, tick_limit);
    for (size_t i = 0; i < columns; ++i) {
      auto f = float(i) / float(columns - 1);
      if (horizontal) {
        auto at = std::lerp(box.y, box.bottom(), f);
        ink.line({box.x, at}, {box.right(), at}, theme.border, dash);
      } else {
        auto at = std::lerp(box.x, box.right(), f);
        ink.line({at, box.y}, {at, box.bottom()}, theme.border, dash);
      }
    }
  }
  auto reference = style.reference_line.value_or(0.);
  if (low < reference && high > reference) {
    float p = value_pos(scale, reference);
    if (horizontal)
      ink.line({p, box.y}, {p, box.bottom()}, theme.accent);
    else
      ink.line({box.x, p}, {box.right(), p}, theme.accent);
  }
  if (style.category_axis.visible) {
    auto labels = std::min(count, std::clamp(style.category_axis.ticks, size_t(1), tick_limit));
    for (size_t i = 0; i < labels; ++i) {
      size_t index = labels > 1 ? i * (count - 1) / (labels - 1) : 0;
      float p = banded ? *band.tick(index) + band.width() * half : *ScalePoint{slots, start, end}.tick(index);
      text(horizontal ? Point{x, p} : Point{p, y}, category(data, index));
    }
  }
  if (candles) {
    candle(scale, band);
    return;
  }
  const std::vector<StackPoint> empty;
  for (size_t j = 0; j < data.series.size(); ++j)
    trace(data.series[j], j, scale, band, banded ? slots : 0, style.stacked ? stacks[j] : empty);
}
void Drawing::trace(const PlotSeries& s,
                    size_t j,
                    const ScaleLinear& scale,
                    const ScaleBand& band,
                    size_t banded,
                    const std::vector<StackPoint>& stack) {
  const auto& data = data_ref.get();
  const auto& style = style_ref.get();
  const auto& appear = appear_ref.get();
  auto type = s.kind.value_or(kind);
  bool horizontal = style.horizontal && kind == KindOf::bar;
  bool bars = type == KindOf::bar;
  auto fill = s.color.value_or(color(j));
  std::vector<Point> points, base;
  auto finish = [&] {
    if (points.empty())
      return;
    auto path = curve(points, style.curve);
    if (type == KindOf::area) {
      std::ranges::reverse(base);
      auto lower = curve(base, style.curve);
      lower.front() = 'L';
      ink.path(path + lower + "Z", fill, 0, opacity);
    }
    ink.path(path, fill, style.stroke);
    if (style.dots || points.size() == 1)
      for (auto p : points)
        ink.dot(p, fill, radius);
    points.clear();
    base.clear();
  };
  auto slots = size_t(std::max(1.f, horizontal ? box.h : box.w));
  auto stride = s.values.size() > density * slots ? (s.values.size() + slots - 1) / slots : 1;
  float bar_offset = 0;
  float width = std::max(baseline_width, band.width());
  if (bars && !style.stacked) {
    auto groups = std::ranges::count_if(data.series, [&](auto& item) {
      return item.kind.value_or(kind) == KindOf::bar;
    });
    auto before = std::count_if(data.series.data(), &s, [&](auto& item) {
      return item.kind.value_or(kind) == KindOf::bar;
    });
    width /= float(groups);
    bar_offset = width * (float(before) + half - float(groups) * half);
  }
  auto emit = [&](size_t i) {
    auto v = s.values[i];
    auto p = stack.empty() ? StackPoint{0, v} : stack[i];
    if (!std::isfinite(p.end)) {
      finish();
      return;
    }
    float factor = appear.mark(progress, i, s.values.size());
    auto from = value_pos(scale, p.start), to = std::lerp(from, value_pos(scale, p.end), factor);
    float pos = banded ? *band.tick(i) + band.width() * half : *ScalePoint{band.count, band.start, band.end}.tick(i);
    unsigned tint = i < s.colors.size() ? s.colors[i] : fill;
    if (bars) {
      pos += bar_offset;
      if (v != 0 && std::abs(to - from) < style.min_length) {
        float dir = (v > 0) == (scale.end > scale.start) ? 1.f : -1.f;
        to = std::clamp(
            from + dir * style.min_length * factor, std::min(scale.start, scale.end), std::max(scale.start, scale.end));
      }
      float start = std::min(from, to), extent = std::abs(from - to);
      Rect rect =
          horizontal ? Rect{start, pos - width * half, extent, width} : Rect{pos - width * half, start, width, extent};
      ink.rect(rect, tint, style.corner_radius, s.gradient);
      marks.push_back({{j, i, v, rect.center(), tint}, rect});
    } else {
      Point point = horizontal ? Point{to, pos} : Point{pos, to};
      points.push_back(point);
      base.push_back(horizontal ? Point{from, pos} : Point{pos, from});
      marks.push_back({{j, i, v, point, tint}});
    }
    if (style.labels)
      text(horizontal ? Point{to, pos} : Point{pos, to - row * half}, number(v));
  };
  // Retain extrema in source order when many samples share a pixel.
  for (size_t i = 0; i < s.values.size(); i += stride) {
    if (stride == 1) {
      emit(i);
      continue;
    }
    size_t end = std::min(s.values.size(), i + stride), lo = i, hi = i;
    auto range = std::span(s.values).subspan(i, end - i);
    if (std::ranges::any_of(range, [](double v) {
          return !std::isfinite(v);
        })) {
      finish();
      continue;
    }
    for (size_t k = i + 1; k < end; ++k) {
      if (s.values[k] < s.values[lo])
        lo = k;
      if (s.values[k] > s.values[hi])
        hi = k;
    }
    emit(std::min(lo, hi));
    if (lo != hi)
      emit(std::max(lo, hi));
    if (end == s.values.size() && std::max(lo, hi) != end - 1)
      emit(end - 1);
  }
  finish();
}
void Drawing::candle(const ScaleLinear& scale, const ScaleBand& band) {
  const auto& data = data_ref.get();
  const auto& theme = theme_ref.get();
  const auto& appear = appear_ref.get();
  for (size_t i = 0; i < data.candles.size(); ++i) {
    auto c = data.candles[i];
    if (!valid(c))
      continue;
    auto start = *band.tick(i), width = std::max(baseline_width, band.width()), mid = start + width * half;
    auto fill = c.close < c.open ? theme.danger : theme.accent;
    auto from = value_pos(scale, c.open), factor = appear.mark(progress, i, data.candles.size());
    auto project = [&](double v) {
      return std::lerp(from, value_pos(scale, v), factor);
    };
    auto high = project(c.high), low = project(c.low), to = project(c.close);
    ink.line({mid, high}, {mid, low}, fill);
    ink.rect({start, std::min(from, to), width, std::max(baseline_width, std::abs(from - to))}, fill);
    marks.push_back({{0, i, c.close, {mid, to}, fill}, {start, high, width, std::max(baseline_width, low - high)}});
  }
}
}  // namespace gpui_kit::plot_detail
