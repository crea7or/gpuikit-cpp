#include "dock_internal.h"
namespace gpui_kit {
using namespace docking;
namespace {
void normalize(PaneNode& n) {
  if (!n.tabs.empty()) {
    n.active = std::min(n.active, n.tabs.size() - 1);
    return;
  }
  n.active = 0;
  for (auto& child : n.children)
    normalize(child);
  std::erase_if(n.children, [](auto& child) {
    return child.tabs.empty() && child.children.empty();
  });
  if (n.children.size() == 1) {
    auto child = std::move(n.children.front());
    child.size = n.size;
    n = std::move(child);
    return;
  }
  std::vector<PaneNode> flat;
  for (auto& child : n.children) {
    if (child.children.empty() || child.axis != n.axis) {
      flat.push_back(std::move(child));
      continue;
    }
    float sum = 0;
    for (auto& sub : child.children)
      sum += sub.size;
    for (auto& sub : child.children) {
      if (sum > 0 && child.size > 0)
        sub.size = sub.size / sum * child.size;
      flat.push_back(std::move(sub));
    }
  }
  n.children = std::move(flat);
}
void normalize(DockAreaState& s) {
  normalize(s.center);
  for (auto where : sides)
    if (auto* d = side(s, where)) {
      normalize(d->root);
      d->size = std::max(pane_minimum, d->size);
    }
}
void remove_tab(Location p) {
  auto& n = *p.node;
  n.tabs.erase(n.tabs.begin() + std::ptrdiff_t(p.index));
  if (n.active && (p.index < n.active || n.active == n.tabs.size()))
    --n.active;
}
Id fresh(DockAreaState& state, Id reserved) {
  std::set<Id> taken{reserved};
  each(state, [&](auto& n, Side) {
    taken.insert(n.id);
    for (auto& p : n.tabs)
      taken.insert(p.id);
  });
  Id id = 1;
  while (taken.contains(id) || taken.contains(id + 1))
    ++id;
  return id;
}
void add_tab(PaneNode& n, PanelState p, size_t index, bool activate) {
  n.tabs.insert(n.tabs.begin() + std::ptrdiff_t(index), std::move(p));
  if (activate)
    n.active = index;
  else if (n.tabs.size() > 1 && n.active >= index)
    ++n.active;
}
}  // namespace
bool DockArea::notify(Events events) {
  for (auto& f : events)
    f();
  return true;
}
DockArea::Events DockArea::reconcile(Id focus) {
  Events events;
  std::vector<Id> next;
  Id large = 0;
  each(state, [&](auto& n, Side where) {
    if (!open(state, where))
      return;
    if (auto* p = current(n)) {
      next.push_back(p->id);
      if (n.id == enlarged && p->zoomable)
        large = p->id;
    }
  });
  if (!large)
    enlarged = 0;
  if (enlarged)
    next = {large};
  auto toggle_event = [&](Id id, bool value, bool zoom_event) {
    auto it = views.find(id);
    if (it == views.end())
      return;
    auto fn = zoom_event ? it->second.zoomed : it->second.active;
    if (fn)
      events.emplace_back([fn, value] {
        fn(value);
      });
  };
  for (auto id : displayed)
    if (std::ranges::find(next, id) == next.end())
      toggle_event(id, false, false);
  for (auto id : next)
    if (std::ranges::find(displayed, id) == displayed.end())
      toggle_event(id, true, false);
  if (large != large_panel) {
    toggle_event(large_panel, false, true);
    toggle_event(large, true, true);
  }
  large_panel = large;
  displayed = std::move(next);
  drag.reset();
  preview.reset();
  hits.clear();
  splits.clear();
  if (focus && request_focus)
    events.emplace_back([fn = request_focus, control_id = control(base, focus)] {
      fn(control_id);
    });
  if (changed)
    events.push_back(changed);
  return events;
}
void DockArea::restore(DockAreaState layout, const PanelRegistry& registry) {
  (void)layout.encode();
  normalize(layout);
  std::map<Id, DockPanel> built;
  auto previous = views;
  std::map<Id, PanelState> prior;
  each(state, [&](auto& n, Side) {
    for (auto& p : n.tabs)
      prior.emplace(p.id, p);
  });
  each(layout, [&](auto& n, Side) {
    for (auto& p : n.tabs) {
      auto old = prior.find(p.id);
      if (old != prior.end() && old->second.type == p.type && old->second.payload == p.payload &&
          previous.contains(p.id)) {
        built.emplace(p.id, previous.at(p.id));
        previous.erase(p.id);
      } else if (auto it = registry.find(p.type); it != registry.end() && it->second)
        built.emplace(p.id, it->second(p));
    }
  });
  Events events;
  for (auto& [id, view] : previous) {
    std::erase(displayed, id);
    if (view.removed)
      events.push_back(view.removed);
  }
  std::erase_if(displayed, [&](Id id) {
    return !views.contains(id);
  });
  views = std::move(built);
  state = std::move(layout);
  enlarged = 0;
  auto more = reconcile();
  events.insert(events.end(), more.begin(), more.end());
  notify(std::move(events));
}
DockAreaState DockArea::dump() const {
  auto out = state;
  auto snapshot = views;
  each(out, [&](auto& n, Side) {
    for (auto& p : n.tabs)
      if (auto it = snapshot.find(p.id); it != snapshot.end() && it->second.save)
        p.payload = it->second.save();
  });
  return out;
}
bool DockArea::select(Id id) {
  auto p = locate(state, id);
  if (!p.node || p.panel().hidden || !open(state, p.where) || (enlarged && enlarged != p.node->id) ||
      p.node->active == p.index)
    return false;
  p.node->active = p.index;
  return notify(reconcile(id));
}
bool DockArea::hide(Id id, bool hidden) {
  auto p = locate(state, id);
  if (!p.node || p.panel().hidden == hidden)
    return false;
  p.panel().hidden = hidden;
  return notify(reconcile(hidden ? center_focus(state) : 0));
}
bool DockArea::close(Id id) {
  auto p = locate(state, id);
  if (locked || !p.node || !p.panel().closable || !open(state, p.where) ||
      ((!(allow_empty && p.where == Side::center) || enlarged) && last_visible(state, p)))
    return false;
  auto old = views.extract(id);
  std::erase(displayed, id);
  remove_tab(p);
  normalize(state);
  auto events = reconcile(center_focus(state));
  if (old && old.mapped().removed)
    events.push_back(old.mapped().removed);
  return notify(std::move(events));
}
bool DockArea::zoom(Id group) {
  auto p = locate(state, group, true);
  if (locked || !p.node || !open(state, p.where))
    return false;
  auto* tab = current(*p.node);
  if (!tab || !tab->zoomable)
    return false;
  enlarged = enlarged == group ? 0 : group;
  return notify(reconcile(tab->id));
}
bool DockArea::toggle(DockPlacement where) {
  auto* d = side(state, where);
  if (locked || !d || !d->collapsible)
    return false;
  d->open = !d->open;
  return notify(reconcile(d->open ? 0 : center_focus(state)));
}
bool DockArea::resize(DockPlacement where, float size) {
  auto* d = side(state, where);
  if (locked || !d || !std::isfinite(size))
    return false;
  float limit = bounds.h - min_height;
  if (where != Side::bottom) {
    auto* other = side(state, where == Side::left ? Side::right : Side::left);
    limit = bounds.w - min_width - (other && other->open ? other->size : 0);
  }
  size = std::clamp(size, pane_minimum, std::max(pane_minimum, limit));
  if (d->size == size)
    return false;
  d->size = size;
  if (auto fn = changed)
    fn();
  return true;
}
bool DockArea::set_sizes(Id split, std::span<const float> sizes) {
  auto* n = locate(state, split, true).node;
  if (locked || !n || sizes.empty() || n->children.size() != sizes.size() || std::ranges::any_of(sizes, [](float s) {
        return !std::isfinite(s) || s < 0;
      }))
    return false;
  bool dirty = false;
  for (size_t i = 0; i < sizes.size(); ++i)
    if (n->children[i].size != sizes[i]) {
      n->children[i].size = sizes[i];
      dirty = true;
    }
  if (dirty)
    if (auto fn = changed)
      fn();
  return dirty;
}
bool DockArea::move(Id id, DockTarget target) {
  auto p = locate(state, id);
  auto dst = locate(state, target.group, true);
  if (locked || enlarged || !p.node || !dst.node || !dst.node->children.empty() || !open(state, dst.where) ||
      !open(state, p.where) || p.panel().hidden)
    return false;
  auto& n = *dst.node;
  auto index = target.index.value_or(n.tabs.size());
  bool same = p.node == &n;
  if (index > n.tabs.size() ||
      (same && (!target.index || index == p.index || index == p.index + 1) && target.edge == Edge::center))
    return false;
  if ((same && target.edge != Edge::center && std::ranges::count_if(n.tabs, shown) < 2) ||
      (p.where != dst.where && last_visible(state, p) && !(allow_empty && p.where == Side::center)))
    return false;
  auto tab = p.panel();
  remove_tab(p);
  if (target.edge == Edge::center || n.tabs.empty()) {
    if (same && index > p.index)
      --index;
    add_tab(n, std::move(tab), index, true);
  } else {
    auto new_id = fresh(state, id);
    PaneNode group{new_id, {std::move(tab)}};
    PaneNode split;
    split.id = new_id + 1;
    split.size = n.size;
    split.axis = target.edge == Edge::left || target.edge == Edge::right ? SplitAxis::horizontal : SplitAxis::vertical;
    bool first = target.edge == Edge::top || target.edge == Edge::left;
    if (split.axis == SplitAxis::horizontal && rtl)
      first = !first;
    group.size = n.size = n.size > 0 ? n.size * half : 1.f;
    split.children.push_back(std::move(n));
    split.children.push_back(std::move(group));
    if (first)
      std::swap(split.children.front(), split.children.back());
    n = std::move(split);
  }
  normalize(state);
  return notify(reconcile(id));
}
bool DockArea::insert(PanelState panel, DockPanel view, Id group, bool activate) {
  auto* n = locate(state, group, true).node;
  auto id = panel.id;
  if (locked || !id || id > max_key || !n || !n->children.empty() || locate(state, id).node ||
      locate(state, id, true).node)
    return false;
  add_tab(*n, std::move(panel), n->tabs.size(), activate);
  views.emplace(id, std::move(view));
  return notify(reconcile());
}
bool DockArea::transfer(DockArea& dest, Id id, Id group) {
  if (this == &dest)
    return move(id, {group});
  auto p = locate(state, id);
  auto dst = locate(dest.state, group, true);
  if (locked || dest.locked || enlarged || dest.enlarged || !p.node || !dst.node || !dst.node->children.empty() ||
      !open(state, p.where) || p.panel().hidden || !open(dest.state, dst.where) || locate(dest.state, id).node ||
      locate(dest.state, id, true).node || (last_visible(state, p) && !(allow_empty && p.where == Side::center)))
    return false;
  add_tab(*dst.node, p.panel(), dst.node->tabs.size(), true);
  remove_tab(p);
  normalize(state);
  dest.views.insert(views.extract(id));
  if (std::erase(displayed, id))
    dest.displayed.push_back(id);
  auto events = reconcile(center_focus(state));
  auto other = dest.reconcile(id);
  events.insert(events.end(), other.begin(), other.end());
  return notify(std::move(events));
}
}  // namespace gpui_kit
