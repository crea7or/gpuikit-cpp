#pragma once
#include <gpui_kit/dock.h>
#include "composition_internal.h"
#include <cmath>
#include <set>
namespace gpui_kit::docking {
using namespace composition;
using Side = DockPlacement;
using Edge = DockEdge;
constexpr float band = 8, step = 10, strip = 32;
constexpr Id stride = 8;
constexpr Id max_key = (std::numeric_limits<Id>::max() / stride - 2) / 2;
inline Id control(Id base, Id key, Id action = 0) {
  return base + key * stride + action;
}
inline float span_axis(Rect box, bool vertical) {
  return vertical ? box.h : box.w;
}
inline Rect seam(Rect area, float pos, bool vertical, bool rtl) {
  return composition::axis(area, pos - band * half, band, vertical, rtl);
}
inline float arrow(const Event& e, bool vertical, bool rtl) {
  if (e.kind != Kind::key_down)
    return 0;
  auto sign = rtl && !vertical ? -step : step;
  if (e.code == (vertical ? key_code::up : key_code::left))
    return -sign;
  return e.code == (vertical ? key_code::down : key_code::right) ? sign : 0;
}
inline bool cancelled(const Event& e) {
  return e.kind == Kind::cancel || e.kind == Kind::leave || (e.kind == Kind::move && !e.dragging()) ||
         (e.kind == Kind::key_down && e.code == key_code::escape);
}
inline bool shown(const PanelState& p) {
  return !p.hidden;
}
inline bool visible(const PaneNode& n) {
  return std::ranges::any_of(n.tabs, shown) || std::ranges::any_of(n.children, visible);
}
inline PanelState* current(PaneNode& n) {
  if (n.active < n.tabs.size() && !n.tabs[n.active].hidden)
    return &n.tabs[n.active];
  auto p = std::ranges::find_if(n.tabs, shown);
  return p == n.tabs.end() ? nullptr : &*p;
}
inline Dock* side(DockAreaState& s, Side where) {
  auto* d = where == Side::left     ? &s.left
            : where == Side::right  ? &s.right
            : where == Side::bottom ? &s.bottom
                                    : nullptr;
  return d && *d ? &**d : nullptr;
}
constexpr std::array sides{Side::left, Side::right, Side::bottom};
template <class F>
void visit(PaneNode& n, const F& fn) {
  fn(n);
  for (auto& child : n.children)
    visit(child, fn);
}
template <class F>
void each(DockAreaState& state, const F& fn) {
  visit(state.center, [&](auto& n) {
    fn(n, Side::center);
  });
  for (auto where : sides)
    if (auto* d = side(state, where))
      visit(d->root, [&](auto& n) {
        fn(n, where);
      });
}
struct Location {
  PaneNode* node{};
  Side where{};
  size_t index{};
  PanelState& panel() const { return node->tabs[index]; }
};
inline Location locate(DockAreaState& state, Id id, bool group = false) {
  Location result;
  each(state, [&](PaneNode& n, Side where) {
    if (group) {
      if (n.id == id)
        result = {&n, where};
      return;
    }
    auto it = std::ranges::find(n.tabs, id, &PanelState::id);
    if (it != n.tabs.end())
      result = {&n, where, size_t(it - n.tabs.begin())};
  });
  return result;
}
inline bool open(DockAreaState& s, Side where) {
  auto* d = side(s, where);
  return !d || d->open;
}
inline bool last_visible(DockAreaState& state, Location p) {
  size_t count = 0;
  each(state, [&](auto& n, Side where) {
    if (where == p.where)
      count += size_t(std::ranges::count_if(n.tabs, shown));
  });
  return count == 1 && !p.panel().hidden;
}
inline Id center_focus(DockAreaState& s) {
  Id id = 0;
  visit(s.center, [&](auto& n) {
    if (!id)
      if (auto* p = current(n))
        id = p->id;
  });
  return id;
}
inline Side physical(Side where, bool rtl) {
  if (!rtl || where == Side::bottom || where == Side::center)
    return where;
  return where == Side::left ? Side::right : Side::left;
}
}  // namespace gpui_kit::docking
