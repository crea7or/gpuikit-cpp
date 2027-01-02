#include "chart_internal.h"
namespace gpui_kit {
using namespace plot_detail;
namespace {
constexpr float tooltip_width = 172, near_point = 18, one = 1;
bool ribbon_hit(const SankeyLinkLayout& l, Point p) {
  auto a = l.source, b = l.target;
  if (a.x == b.x)
    return false;
  auto x = (p.x - a.x) / (b.x - a.x);
  if (x < 0 || x > 1)
    return false;
  // Invert the horizontal component of the cubic used to draw the ribbon.
  float low = 0, high = 1;
  constexpr int steps = 14;
  constexpr float cubic = 3;
  for (int i = 0; i < steps; ++i) {
    float t = (low + high) * half;
    if (t * (1 + half - t * (1 + half - t)) < x)
      low = t;
    else
      high = t;
  }
  float f = low * low * (cubic - 2 * low);
  return std::abs(p.y - std::lerp(a.y, b.y, f)) <= std::lerp(l.source_width, l.target_width, f) * half;
}
std::string description(const PlotData& data, PlotKind kind, const PlotHit& mark) {
  auto i = mark.index;
  if (mark.link) {
    auto link = data.links[i];
    return data.labels[link.source] + " → " + data.labels[link.target] + "  " + number(mark.value);
  }
  if (kind == KindOf::candlestick) {
    auto c = data.candles[i];
    return category(data, i) + "   O " + number(c.open) + "   H " + number(c.high) + "   L " + number(c.low) + "   C " +
           number(c.close);
  }
  auto name = mark.series < data.series.size() ? data.series[mark.series].name : "";
  return category(data, i) + "   " + name + "  " + number(mark.value);
}
}  // namespace
Plot::Plot(PlotKind type) : kind(type) {}
void Plot::clear_cache() {
  frame.reset();
  active.reset();
}
void Plot::reset(PlotData next) {
  for (auto& s : next.series)
    if (s.kind && *s.kind != KindOf::line && *s.kind != KindOf::area && *s.kind != KindOf::bar)
      throw std::invalid_argument("invalid Cartesian layer");
  source = std::move(next);
  clear_cache();
}
void Plot::configure(PlotOptions next) {
  if (next.domain) {
    auto [a, b] = *next.domain;
    if (!std::isfinite(a) || !std::isfinite(b) || a >= b)
      throw std::invalid_argument("invalid axis domain");
  }
  for (float v : {next.inner_radius,
                  next.pad_angle,
                  next.bar_padding,
                  next.max_bar_width,
                  next.min_length,
                  next.corner_radius,
                  next.stroke,
                  next.sankey.padding,
                  next.sankey.width})
    if (!std::isfinite(v) || v < 0)
      throw std::invalid_argument("invalid plot dimension");
  if (next.stroke == 0 || next.inner_radius > 1 || next.bar_padding > 1)
    throw std::invalid_argument("invalid plot ratio");
  for (auto d : next.dash)
    if (!std::isfinite(d) || d <= 0)
      throw std::invalid_argument("invalid grid dash");
  style = std::move(next);
  clear_cache();
}
size_t Plot::mark_count() const {
  return frame ? frame->marks.size() : 0;
}
std::optional<size_t> Plot::find(Point p) const {
  if (!interactive || !frame || !bounds.contains(p.x, p.y))
    return {};
  p = p.relative_to(bounds.top_left());
  std::optional<size_t> result;
  float best = near_point;
  for (size_t i = frame->marks.size(); i > 0; --i) {
    auto& m = frame->marks[i - 1];
    if (m.arc) {
      if (m.arc->contains(p))
        return i - 1;
    } else if (m.ribbon) {
      if (ribbon_hit(*m.ribbon, p))
        return i - 1;
    } else if (!m.box.is_empty()) {
      if (m.box.contains(p.x, p.y))
        return i - 1;
    } else {
      float distance = p.relative_to(m.hit.position).magnitude();
      if (distance <= best) {
        best = distance;
        result = i - 1;
      }
    }
  }
  return result;
}
std::optional<PlotHit> Plot::hit_test(Point p) const {
  auto i = find(p);
  if (!i)
    return {};
  auto hit = frame->marks[*i].hit;
  hit.position.x += bounds.x;
  hit.position.y += bounds.y;
  return hit;
}
std::optional<PlotHit> Plot::hover() const {
  if (!interactive || !active)
    return {};
  auto hit = frame->marks[*active].hit;
  hit.position.x += bounds.x;
  hit.position.y += bounds.y;
  return hit;
}
bool Plot::update(std::optional<size_t> index) {
  if (index == active)
    return false;
  active = index;
  if (auto fn = hovered)
    fn(hover());
  return true;
}
bool Plot::handle(const gpui::Event& e) {
  if (!interactive || !mark_count())
    return false;
  if (e.kind == Kind::move)
    return update(find({e.x, e.y}));
  if (e.kind == Kind::leave || e.kind == Kind::cancel)
    return update({});
  if (e.kind == Kind::key_down) {
    if (e.code == key_code::escape)
      return update({});
    if (e.code == key_code::home)
      return update(0);
    if (e.code == key_code::end)
      return update(mark_count() - 1);
    if (e.code == key_code::left || e.code == key_code::right) {
      bool advance = (e.code == key_code::right) != style.rtl;
      return update(active    ? (*active + (advance ? 1 : mark_count() - 1)) % mark_count()
                    : advance ? 0
                              : mark_count() - 1);
    }
  }
  if (!is_activation(e))
    return false;
  auto hit = e.kind == Kind::up ? hit_test({e.x, e.y}) : hover();
  if (!hit)
    return false;
  if (auto fn = selected)
    fn(*hit);
  return true;
}
bool Plot::paint(Scene& scene, Id id, Rect area, const ThemeTokens& t, Id focus, Time elapsed) {
  if (!id)
    throw std::invalid_argument("chart requires a stable id");
  if (area.is_empty() || !std::isfinite(area.w) || !std::isfinite(area.h) || area.w > gpui::Image::maxEdge ||
      area.h > gpui::Image::maxEdge || std::ceil(area.w) * std::ceil(area.h) > gpui::Image::maxPixels) {
    clear_cache();
    return false;
  }
  bounds = area;
  if (generation != appear.generation) {
    age = {};
    generation = appear.generation;
  }
  if (appear.duration > age)
    age += std::clamp(elapsed, Time{}, appear.duration - age);
  if (appear.scope && appear.scope->completed == generation)
    age = appear.duration;
  auto progress = appear.progress(age, t.reduced_motion);
  if (progress == 1 && appear.scope)
    appear.scope->completed = generation;
  Rect viewport{0, 0, area.w, area.h};
  if (!std::isfinite(appear.stagger))
    throw std::invalid_argument("invalid stagger");
  if (!frame || frame->viewport != viewport || frame->progress != progress || frame->spread != appear.stagger ||
      frame->border != t.border || frame->accent != t.accent || frame->danger != t.danger) {
    constexpr float quarter = .25f;
    auto pad = std::min({inset, area.w * quarter, area.h * quarter});
    Drawing d{source, style, t, appear, kind, progress, {pad, pad, area.w - 2 * pad, area.h - 2 * pad}, {}, {}, {}};
    d.ink.svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 " + number(area.w) + " " + number(area.h) + "'>";
    switch (kind) {
      case KindOf::pie:
        d.pie();
        break;
      case KindOf::radar:
        d.radar();
        break;
      case KindOf::sankey:
        d.flows();
        break;
      default:
        d.cartesian();
        break;
    }
    d.ink.svg += "</svg>";
    auto image = icon(d.ink.svg, unsigned(std::ceil(area.w)), unsigned(std::ceil(area.h)));
    if (!image)
      throw std::runtime_error("chart rendering failed");
    frame = std::make_shared<Frame>(Frame{viewport,
                                          t.border,
                                          t.accent,
                                          t.danger,
                                          progress,
                                          appear.stagger,
                                          std::move(image),
                                          std::move(d.labels),
                                          std::move(d.marks),
                                          d.box});
    if (active && *active >= mark_count())
      active.reset();
  }
  if (!interactive)
    active.reset();
  auto root = label(id, area, t, name, Role::image);
  root.text.clear();
  root.image = frame->image;
  root.hitTest = root.tabStop = root.focusable = interactive;
  if (focus == id && interactive) {
    root.borderWidth = one;
    root.borderColor = t.accent;
  }
  auto hit = hover();
  if (hit)
    root.ariaValue = description(source, kind, *hit);
  scene.add(std::move(root));
  auto start = scene.nodes.size();
  for (auto& l : frame->labels) {
    auto r = l.box;
    r.x += area.x;
    r.y += area.y;
    r.w = std::min(r.w, area.w);
    r.x = std::clamp(r.x, area.x, std::max(area.x, area.right() - r.w));
    auto n = label(0, r, t, l.text);
    n.foreground = t.muted;
    n.align = gpui::TextAlign::center;
    scene.add(std::move(n));
  }
  if (!mark_count())
    scene.add(label(0, area, t, "No data"));
  if (hit) {
    auto p = hit->position;
    auto rule = [&](Rect r, unsigned tint) {
      auto n = label(0, r, t, "");
      n.color = tint;
      n.fillOpacity = 1;
      scene.add(std::move(n));
    };
    if (crosshair && kind != KindOf::pie && kind != KindOf::sankey) {
      rule({p.x, area.y + frame->area.y, one, frame->area.h}, t.muted);
      rule({area.x + frame->area.x, p.y, frame->area.w, one}, t.muted);
    }
    float w = std::min(area.w, kind == KindOf::candlestick ? 2 * tooltip_width : tooltip_width);
    auto height = std::min(area.h, plot_detail::row + 2 * inset);
    Rect tooltip{std::clamp(p.x - w * half, area.x, std::max(area.x, area.right() - w)),
                 std::max(area.y, p.y - height - inset),
                 w,
                 height};
    if (auto custom = tooltip_content) {
      custom(scene, tooltip, t, *hit);
    } else {
      auto title = tooltip_text ? tooltip_text(*hit) : description(source, kind, *hit);
      auto n = label(0, tooltip, t, title);
      n.color = t.surface;
      n.fillOpacity = 1;
      n.borderColor = t.border;
      n.borderWidth = 1;
      n.radius = t.radius;
      scene.add(std::move(n));
      rule({tooltip.x, tooltip.y, radius, tooltip.h}, hit->color);
    }
  }
  clip(scene, start, area, id, true);
  return progress < 1;
}
}  // namespace gpui_kit
