#include "dock_internal.h"
namespace gpui_kit {
using namespace docking;
namespace {
float weight(const ResizablePanel& p, float average) {
  return p.size > 0 ? p.size : average;
}
float length(const ResizablePanel& p, float average, double scale) {
  return float(std::clamp(weight(p, average) * (p.fixed ? 1. : scale), double(p.minimum), double(p.maximum)));
}
}  // namespace
void ResizeHandle::paint(Scene& scene, const ThemeTokens& t, bool active, bool focused, float value) const {
  auto node = label(id, bounds, t, vertical ? "Resize height" : "Resize width", Role::slider);
  node.text.clear();
  node.ariaValue = std::to_string(std::lround(value));
  node.hitTest = node.focusable = node.tabStop = true;
  node.fillOpacity = 0;
  scene.add(std::move(node));
  auto line = label(0, composition::axis(bounds, (band - 2) * half, 2, vertical, false), t, "");
  line.color = active || focused ? t.accent : t.border;
  line.fillOpacity = 1;
  scene.add(std::move(line));
}
void ResizablePanelGroup::reset(std::vector<ResizablePanel> data) {
  std::set<Id> ids;
  for (auto& p : data)
    if (!p.id || !ids.insert(p.id).second || !std::isfinite(p.size) || p.size < 0 || !std::isfinite(p.minimum) ||
        p.minimum < 0 || !std::isfinite(p.maximum) || p.maximum < p.minimum)
      throw std::invalid_argument("invalid resizable pane");
  items = std::move(data);
  boxes.clear();
  pressed = 0;
}
bool ResizablePanelGroup::hide(Id id, bool hidden) {
  auto it = std::ranges::find(items, id, &ResizablePanel::id);
  if (it == items.end() || it->hidden == hidden)
    return false;
  it->hidden = hidden;
  pressed = 0;
  boxes.clear();
  return true;
}
std::span<const Rect> ResizablePanelGroup::layout(Rect area) {
  frame = area;
  boxes.assign(items.size(), {});
  bool vertical = axis == SplitAxis::vertical;
  float total = std::max(0.f, span_axis(area, vertical));
  double sum = 0;
  size_t count = 0;
  for (auto& p : items)
    if (!p.hidden && p.size > 0 && !p.fixed) {
      sum += p.size;
      ++count;
    }
  float average = count ? float(sum / double(count)) : total / float(std::max(size_t(1), items.size()));
  auto used = [&](double scale) {
    double result = 0;
    for (auto& p : items)
      if (!p.hidden)
        result += length(p, average, scale);
    return result;
  };
  double low = 0, high = 1;
  auto floor = used(0);
  if (floor < total) {
    // A pane can remain at its minimum while a neighbour is already capped.
    // Keep growing through that plateau until no flexible pane can expand.
    while (used(high) < total && std::ranges::any_of(items, [&](const auto& p) {
             return !p.hidden && !p.fixed && weight(p, average) > 0 && length(p, average, high) < p.maximum;
           }))
      high *= 2;
    constexpr int precision = 32;
    for (int i = 0; i < precision; ++i) {
      auto mid = (high + low) * half;
      if (used(mid) < total)
        low = mid;
      else
        high = mid;
    }
  }
  float start = 0;
  for (size_t i = 0; i < items.size(); ++i) {
    auto& p = items[i];
    if (p.hidden)
      continue;
    auto amount = length(p, average, low);
    if (floor > total)
      amount = float(amount * total / floor);
    amount = std::min(amount, std::max(0.f, total - start));
    boxes[i] = composition::axis(area, start, amount, vertical, rtl);
    start += amount;
  }
  return boxes;
}
bool ResizablePanelGroup::resize(Id id, float delta) {
  if (disabled || boxes.empty() || !std::isfinite(delta))
    return false;
  auto it = std::ranges::find(items, id, &ResizablePanel::id);
  if (it == items.end() || it->hidden)
    return false;
  auto other = std::find_if(it + 1, items.end(), [](auto& p) {
    return !p.hidden;
  });
  if (other == items.end())
    return false;
  auto size = [&](auto pos) {
    return span_axis(boxes[size_t(pos - items.begin())], axis == SplitAxis::vertical);
  };
  auto a = size(it), b = size(other);
  float lo = std::max(it->minimum - a, b - other->maximum), hi = std::min(it->maximum - a, b - other->minimum);
  if (lo > 0 || hi < 0)
    return false;
  delta = std::clamp(delta, lo, hi);
  if (delta == 0)
    return false;
  // Keep the combined preference when a hidden sibling stretches this pair.
  bool hidden = std::ranges::any_of(items, &ResizablePanel::hidden);
  auto scale = hidden && it->size > 0 && other->size > 0 && !it->fixed && !other->fixed
                   ? (it->size + other->size) / (a + b)
                   : 1.f;
  for (auto pos = items.begin(); pos != items.end(); ++pos)
    if (!pos->hidden && (!hidden || pos->size == 0))
      pos->size = size(pos);
  it->size = (a + delta) * scale;
  other->size = (b - delta) * scale;
  layout(frame);
  if (auto fn = changed)
    fn();
  return true;
}
void ResizablePanelGroup::paint(Scene& scene, Id root, Rect area, const ThemeTokens& t, Id focus) {
  layout(area);
  group_node(scene, root, area, t, "Resizable panes");
  size_t start = scene.nodes.size();
  bool vertical = axis == SplitAxis::vertical;
  size_t previous = items.size();
  for (size_t i = 0; i < items.size(); ++i)
    if (!items[i].hidden)
      slot(scene, items[i].content, boxes[i], t, root);
  for (size_t i = 0; i < items.size(); ++i) {
    if (items[i].hidden || disabled)
      continue;
    if (previous != items.size()) {
      auto r = boxes[previous];
      auto key = items[previous].id;
      float pos = vertical ? r.bottom() - area.y : rtl ? area.right() - r.x : r.right() - area.x;
      ResizeHandle{key, seam(area, pos, vertical, rtl), vertical}.paint(
          scene, t, pressed == key, focus == key, span_axis(r, vertical));
    }
    previous = i;
  }
  clip(scene, start, area, root);
}
bool ResizablePanelGroup::handle(const Event& e, Id target) {
  if (disabled || cancelled(e) || e.kind == Kind::up)
    return std::exchange(pressed, 0) != 0;
  bool vertical = axis == SplitAxis::vertical;
  auto pos = vertical ? e.y : rtl ? -e.x : e.x;
  if (pressed && e.dragging())
    return resize(pressed, pos - std::exchange(origin, pos));
  if (auto delta = arrow(e, vertical, rtl); delta != 0)
    return resize(target, delta);
  if (e.kind != Kind::down || boxes.empty())
    return false;
  auto it = std::ranges::find(items, target, &ResizablePanel::id);
  if (it == items.end() || it->hidden || std::none_of(it + 1, items.end(), [](auto& p) {
        return !p.hidden;
      }))
    return false;
  pressed = target;
  origin = pos;
  return true;
}
}  // namespace gpui_kit
