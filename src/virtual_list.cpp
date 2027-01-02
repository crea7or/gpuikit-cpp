#include <gpui_kit/data.h>
#include "composition_internal.h"
namespace gpui_kit {
using namespace composition;
std::string IndexPath::element_id() const {
  return "index-path(" + std::to_string(section) + "," + std::to_string(row) + "," + std::to_string(column) + ")";
}
void AutoScroll::update(float y, Rect b) {
  constexpr float zone = 16, ramp = 96, minimum = 12, maximum = 64;
  float d = y > b.bottom() - zone ? y - b.bottom() + zone : std::min(0.f, y - b.y - zone);
  delta = d == 0 ? 0 : std::copysign(minimum + (maximum - minimum) * std::min(1.f, std::abs(d) / ramp), d);
}
void ScrollSurface::resize(Rect content, Rect view) {
  x.resize(content.w, view.w);
  y.resize(horizontal_only ? 0 : content.h, view.h);
}
void ScrollSurface::reveal(Rect r) {
  x.show(r.x, r.right());
  y.show(r.y, r.bottom());
  stretch = 0;
}
gpui::Point ScrollSurface::wheel(float dx, float dy, bool precise) {
  if (horizontal_only && dx == 0)
    return {0, float(x.wheel(dy))};
  // Pull back an active stretch before moving the content. Once return
  // animation begins, a reverse wheel moves the viewport immediately.
  if (precise && bounce && !reduced_motion && dy * stretch < 0 && !returning) {
    auto pull = std::copysign(std::min(std::abs(dy), std::abs(stretch) / half), dy);
    dy -= pull;
    stretch += pull * half;
  }
  returning = false;
  auto remainder = gpui::Point{float(x.wheel(dx)), float(y.wheel(dy))};
  if (precise && bounce && !reduced_motion && y.limit() > 0) {
    constexpr float maximum = 64;
    stretch = std::clamp(stretch + remainder.y * half, -maximum, maximum);
    remainder.y = 0;
  } else
    stretch = 0;
  return remainder;
}
bool ScrollSurface::advance(std::chrono::milliseconds dt) {
  constexpr float decay = 80, epsilon = .1f;
  returning = true;
  stretch *= std::exp(-float(std::max(dt.count(), decltype(dt)::rep{})) / decay);
  if (reduced_motion || std::abs(stretch) < epsilon)
    stretch = 0;
  return stretch != 0;
}
bool ScrollSurface::handle(const Event& e, Id first, Id target, Rect box) {
  if (e.kind == Kind::wheel) {
    auto d = e.scroll ? e.scroll->pixel_delta(row, {box.w, box.h}) : gpui::Point{e.x * row, e.y * row};
    auto rest = wheel(-d.x, -d.y, e.scroll && e.scroll->precise);
    return rest.x != -d.x || rest.y != -d.y;
  }
  bool vertical = y.dragging() || (!x.dragging() && target == first + 1);
  auto& bar = vertical ? y : x;
  auto at = vertical ? e.y - box.y : e.x - box.x;
  auto length = vertical ? box.h : box.w;
  if (e.kind == Kind::down && (target == first || target == first + 1))
    bar.press(at, length);
  else if (bar.dragging()) {
    if (e.kind == Kind::move)
      bar.drag(at, length);
    else if (e.kind == Kind::up || e.kind == Kind::cancel)
      bar.cancel();
    else
      return false;
  } else
    return false;
  return true;
}
void ScrollSurface::paint(
    Scene& s, Id first, Rect box, Rect content, const ThemeTokens& t, const Content& render, bool rtl) {
  resize(content, box);
  content.x = box.x - float(x.offset());
  content.y = box.y - float(y.offset()) - stretch;
  auto begin = s.nodes.size();
  render(s, content, t);
  if (reveal_focus) {
    auto nodes = std::span(s.nodes).subspan(begin);
    auto it = std::ranges::find(nodes, reveal_focus, &Element::id);
    if (it != nodes.end()) {
      auto r = it->bounds;
      reveal({r.x - content.x, r.y - content.y, r.w, r.h});
      reveal_focus = 0;
      auto dx = box.x - float(x.offset()) - content.x, dy = box.y - float(y.offset()) - content.y;
      for (auto& child : nodes) {
        if (child.deferredPaint)
          continue;
        child.bounds.x += dx;
        child.bounds.y += dy;
        if (child.clip) {
          child.clip->x += dx;
          child.clip->y += dy;
        }
      }
    }
  }
  clip(s, begin, box);
  constexpr float thickness = 6;
  for (bool vertical : {false, true}) {
    auto& bar = vertical ? y : x;
    if (bar.limit() == 0)
      continue;
    auto [pos, len] = bar.thumb(vertical ? box.h : box.w);
    Rect track = vertical ? Rect{rtl ? box.x : box.right() - thickness, box.y, thickness, box.h}
                          : Rect{box.x, box.bottom() - thickness, box.w, thickness};
    auto n = label(first + Id(vertical),
                   axis(track, float(pos), float(len), vertical, false),
                   t,
                   vertical ? "Vertical scroll" : "Horizontal scroll",
                   Role::slider);
    n.text.clear();
    n.hitTest = true;
    n.color = t.muted;
    n.fillOpacity = 1;
    n.aria_numeric_value(bar.offset()).aria_min_numeric_value(0).aria_max_numeric_value(bar.limit());
    s.add(std::move(n));
  }
}
void VirtualList::reset(std::span<const Row> items, double gap, double scale) {
  if (!(gap >= 0 && scale > 0 && std::isfinite(gap) && std::isfinite(scale)))
    throw std::invalid_argument("list metrics");
  auto old = visible().first;
  auto key = old < keys.size() ? keys[old] : Id{};
  auto shift = start(old);
  VirtualList next;
  next.spacing = gap;
  next.viewport = viewport;
  next.pending = pending;
  next.positions.reserve(items.size());
  for (auto [id, h] : items) {
    auto end = next.edges.back() + std::max(1., std::round(h * scale)) / scale + gap;
    if (!id || !(h > 0) || !std::isfinite(end) || !next.positions.emplace(id, next.keys.size()).second)
      throw std::invalid_argument("list row");
    next.keys.push_back(id);
    next.edges.push_back(end);
  }
  next.bar.resize(next.extent(), viewport);
  next.bar.wheel(next.positions.contains(key) ? next.start(next.positions.at(key)) - shift : offset());
  *this = std::move(next);
  resize(viewport);
}
void VirtualList::resize(double view) {
  bar.resize(extent(), view);
  viewport = view;
  if (pending && view > 0)
    reveal(std::exchange(pending, Id{}));
}
bool VirtualList::reveal(Id id) {
  auto it = positions.find(id);
  if (it == positions.end())
    return false;
  pending = viewport > 0 ? 0 : id;
  if (viewport == 0)
    return true;
  auto i = it->second;
  bar.show(edges[i], edges[i + 1] - spacing);
  return true;
}
double VirtualList::wheel(double d) {
  pending = 0;
  return bar.wheel(d);
}
VisibleRange VirtualList::visible() const {
  if (viewport == 0 || keys.empty())
    return {};
  auto first = size_t(std::upper_bound(edges.begin(), edges.end(), offset() + spacing) - edges.begin() - 1);
  auto end = size_t(std::lower_bound(edges.begin(), edges.end(), offset() + viewport) - edges.begin());
  return {first, std::min(keys.size(), end + 1)};
}
void VirtualList::paint(Scene& s, Rect box, const ThemeTokens& t, const Renderer& render, bool horizontal, bool rtl) {
  resize(horizontal ? box.w : box.h);
  auto [first, end] = visible();
  auto begin = s.nodes.size();
  for (auto i = first; i < end; ++i)
    render(s, keys[i], axis(box, float(start(i)), float(length(i)), !horizontal, rtl), t);
  clip(s, begin, box);
}
}  // namespace gpui_kit
