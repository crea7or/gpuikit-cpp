#include "chart_internal.h"
namespace gpui_kit::plot_detail {
void Canvas::path(std::string_view d, unsigned color, float stroke, float opacity, std::string_view extra) {
  svg += "<path d='";
  svg += d;
  if (stroke > 0)
    svg += "' fill='none' stroke='" + rgb(color) + "' stroke-width='" + number(stroke) + "' stroke-linejoin='round";
  else
    svg += "' fill='" + rgb(color);
  svg += "' opacity='" + number(opacity) + "' ";
  svg += extra;
  svg += "/>";
}
void Canvas::line(Point a, Point b, unsigned color, std::string_view extra) {
  path("M" + xy(a) + "L" + xy(b), color, 1, 1, extra);
}
void Canvas::rect(Rect r, unsigned color, float corner, std::optional<unsigned> gradient) {
  auto fill = rgb(color);
  if (gradient) {
    auto id = "g" + std::to_string(++gradients);
    svg += "<defs><linearGradient id='" + id + "' x2='0%' y2='100%'><stop stop-color='" + fill +
           "'/><stop offset='1' stop-color='" + rgb(*gradient) + "'/></linearGradient></defs>";
    fill = "url(#" + id + ")";
  }
  svg += "<rect x='" + number(r.x) + "' y='" + number(r.y) + "' width='" + number(r.w) + "' height='" + number(r.h) +
         "' rx='" + number(corner) + "' fill='" + fill + "'/>";
}
void Canvas::dot(Point p, unsigned color, float size) {
  svg +=
      "<circle cx='" + number(p.x) + "' cy='" + number(p.y) + "' r='" + number(size) + "' fill='" + rgb(color) + "'/>";
}
void Drawing::text(Point p, std::string title, float width) {
  labels.push_back({{p.x - width * half, p.y - row * half, width, row}, std::move(title)});
}
// Solve the tridiagonal system for the first controls of a natural cubic spline.
std::string curve(std::span<const Point> points, PlotCurve shape) {
  if (points.empty())
    return {};
  std::string path = "M" + xy(points.front());
  constexpr size_t minimum = 3;
  if (points.size() < minimum || shape != PlotCurve::natural) {
    for (size_t i = 1; i < points.size(); ++i) {
      if (shape == PlotCurve::step_after)
        path += "H" + number(points[i].x) + " ";
      path += "L" + xy(points[i]);
    }
    return path;
  }
  size_t n = points.size() - 1;
  constexpr float interior = 4, last = 7, weight = 8;
  std::vector<Point> controls(n);
  std::vector<float> diagonal(n);
  for (size_t i = 0; i < n; ++i) {
    bool tail = i + 1 == n;
    constexpr float endpoint = 2;
    float coefficient = tail ? endpoint : 1.f;
    float factor = i ? coefficient / diagonal[i - 1] : 0;
    diagonal[i] = (i ? (tail ? last : interior) : 2) - factor;
    auto solve = [&](float Point::* field) {
      return ((tail ? weight
               : i  ? interior
                    : 1) *
                  (points[i].*field) +
              (tail ? 1.f : endpoint) * (points[i + 1].*field) - (i ? coefficient * (controls[i - 1].*field) : 0)) /
             diagonal[i];
    };
    controls[i] = {solve(&Point::x), solve(&Point::y)};
  }
  for (size_t i = n - 1; i > 0; --i) {
    controls[i - 1].x -= controls[i].x / diagonal[i - 1];
    controls[i - 1].y -= controls[i].y / diagonal[i - 1];
  }
  for (size_t i = 0; i < n; ++i) {
    auto p = points[i + 1];
    auto c = controls[i];
    Point next = i + 1 < n ? Point{2 * p.x - controls[i + 1].x, 2 * p.y - controls[i + 1].y}
                           : Point{(p.x + c.x) * half, (p.y + c.y) * half};
    path += "C" + xy(c) + xy(next) + xy(p);
  }
  return path;
}
namespace {
std::string arc_to(Point center, float r, float a, float b) {
  auto segment = "A" + number(r) + " " + number(r) + (a < b ? " 0 0 1 " : " 0 0 0 ");
  return segment + xy(radial(center, (a + b) * half, r)) + segment + xy(radial(center, b, r));
}
constexpr float tint = .24f, ring = .36f;
}  // namespace
void Drawing::pie() {
  const auto& data = data_ref.get();
  const auto& style = style_ref.get();
  const auto& theme = theme_ref.get();
  if (data.series.empty())
    return;
  auto& series = data.series.front();
  auto center = box.center();
  float size = std::min(box.w, box.h) * (style.labels ? ring : half);
  auto arcs = pie_arcs(series.values, center, size, size * style.inner_radius);
  std::array<std::vector<std::pair<Point, size_t>>, 2> sides;
  for (auto a : arcs) {
    if (style.slice_radii) {
      auto [inner, outer] = style.slice_radii(a.index, size);
      if (std::isfinite(outer) && outer > 0)
        a.outer = std::min(size, outer);
      if (std::isfinite(inner) && inner >= 0)
        a.inner = inner;
      a.inner = std::min(a.inner, a.outer);
    }
    auto pad = std::min(style.pad_angle, a.end - a.start) * half;
    a.start = (a.start + pad) * progress;
    a.end = (a.end - pad) * progress;
    unsigned fill = a.index < series.colors.size() ? series.colors[a.index] : color(a.index);
    auto path = "M" + xy(radial(center, a.start, a.outer)) + arc_to(center, a.outer, a.start, a.end);
    if (a.inner > 0)
      path += "L" + xy(radial(center, a.end, a.inner)) + arc_to(center, a.inner, a.end, a.start);
    else
      path += "L" + xy(center);
    ink.path(path + "Z", fill);
    marks.push_back({{0, a.index, series.values[a.index], a.centroid(), fill}, {}, a});
    if (style.labels) {
      auto p = radial(center, (a.start + a.end) * half, a.outer);
      sides.at(p.x > center.x ? 1 : 0).emplace_back(p, a.index);
    }
  }
  for (auto& side : sides) {
    std::ranges::sort(side, {}, [](auto& p) {
      return p.first.y;
    });
    auto count = std::min(side.size(), size_t(box.h / row));
    float top = box.y + row * half;
    for (size_t i = 0; i < count; ++i) {
      auto [p, index] = side[i];
      float y = std::clamp(p.y, top, std::max(top, box.bottom() - (float(count - i) - half) * row));
      bool right = p.x > center.x;
      float x = right ? box.right() - gutter * half : box.x + gutter * half;
      ink.line(p, {right ? x - gutter * half : x + gutter * half, y}, theme.border);
      text({x, y}, category(data, index));
      top = y + row;
    }
  }
}
void Drawing::radar() {
  const auto& data = data_ref.get();
  const auto& style = style_ref.get();
  const auto& theme = theme_ref.get();
  size_t count = data.labels.size();
  double max = 0;
  for (auto& s : data.series) {
    count = std::max(count, s.values.size());
    max = std::max(max, ScaleLinear::fit(s.values, 0, 1).high);
  }
  constexpr size_t triangle = 3;
  if (count < triangle)
    return;
  auto center = box.center();
  float size = std::min(box.w, box.h) * ring;
  auto point = [&](size_t i, float factor) {
    return radial(center, tau * float(i) / float(count) * (style.rtl ? -1.f : 1.f), size * factor);
  };
  auto levels = std::clamp(style.grid_levels, size_t(1), tick_limit);
  for (size_t level = 1; style.grid && level <= levels; ++level) {
    std::vector<Point> polygon;
    for (size_t i = 0; i < count; ++i)
      polygon.push_back(point(i, float(level) / float(levels)));
    ink.path(curve(polygon, PlotCurve::linear) + "Z", theme.border, 1);
  }
  constexpr float offset = 1.18f;
  for (size_t i = 0; i < count; ++i) {
    if (style.grid)
      ink.line(center, point(i, 1), theme.border);
    if (style.category_axis.visible) {
      auto p = point(i, offset);
      if (std::abs(p.x - center.x) > inset)
        p.x += std::copysign(gutter * half - inset, p.x - center.x);
      text(p, category(data, i));
    }
  }
  auto [low, high] = style.domain.value_or(std::pair{0., max});
  ScaleLinear scale{low, high, 0, progress};
  for (size_t j = 0; j < data.series.size(); ++j) {
    auto& s = data.series[j];
    auto fill = s.color.value_or(color(j));
    std::vector<Point> points;
    for (size_t i = 0; i < s.values.size(); ++i) {
      auto fraction = scale.tick(s.values[i]);
      if (!fraction)
        continue;
      auto p = point(i, std::clamp(*fraction, 0.f, 1.f));
      points.push_back(p);
      marks.push_back({{j, i, s.values[i], p, fill}});
    }
    if (points.empty())
      continue;
    auto path = curve(points, PlotCurve::linear) + "Z";
    ink.path(path, fill, 0, tint);
    ink.path(path, fill, style.stroke);
    for (auto p : points)
      ink.dot(p, fill, radius);
  }
}
void Drawing::flows() {
  const auto& data = data_ref.get();
  const auto& style = style_ref.get();
  auto graph = style.sankey.layout(data.labels.size(), data.links, box);
  constexpr float opacity = .46f;
  for (size_t i = 0; i < graph.links.size(); ++i) {
    auto link = graph.links[i];
    if (style.rtl) {
      link.source.x = box.right() - (link.source.x - box.x);
      link.target.x = box.right() - (link.target.x - box.x);
    }
    auto a = link.source, b = link.target;
    auto mid = (a.x + b.x) * half;
    auto edge = [&](Point from, Point to) {
      return "C" + xy({mid, from.y}) + xy({mid, to.y}) + xy(to);
    };
    auto p = link.source_width * half, q = link.target_width * half;
    auto path = "M" + xy({a.x, a.y - p}) + edge({a.x, a.y - p}, {b.x, b.y - q}) + "L" + xy({b.x, b.y + q}) +
                edge({b.x, b.y + q}, {a.x, a.y + p}) + "Z";
    auto fill = color(data.links[i].source);
    ink.path(path, fill, 0, opacity * progress);
    marks.push_back({{0, i, data.links[i].value, {mid, (a.y + b.y) * half}, fill, true}, {}, {}, link});
  }
  for (size_t i = 0; i < graph.nodes.size(); ++i) {
    auto r = graph.nodes[i].bounds;
    if (style.rtl)
      r.x = box.right() - (r.right() - box.x);
    ink.rect(r, color(i));
    marks.push_back({{0, i, graph.nodes[i].value, r.center(), color(i)}, r});
    if (style.labels)
      text({r.center().x > box.center().x ? r.x - gutter * half : r.right() + gutter * half, r.center().y},
           data.labels[i]);
  }
}
}  // namespace gpui_kit::plot_detail
