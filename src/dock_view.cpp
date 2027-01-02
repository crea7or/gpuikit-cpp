#include "dock_internal.h"
namespace gpui_kit {
using namespace docking;
namespace {
constexpr float zone = .35f, tab_width = 146, threshold = 4;
constexpr Id close_id = 1, zoom_id = 2, toggle_id = 3, divider_id = 4, edge_id = 5, menu_id = 6;
bool vertical_edge(Side where) {
  return where == Side::bottom;
}
bool left_edge(Side where, bool rtl) {
  return physical(where, rtl) == Side::left;
}
}  // namespace
DockEdge dock_edge(Rect area, float x, float y) {
  if (x < area.x + area.w * zone)
    return Edge::left;
  if (x > area.right() - area.w * zone)
    return Edge::right;
  if (y < area.y + area.h * zone)
    return Edge::top;
  if (y > area.bottom() - area.h * zone)
    return Edge::bottom;
  return Edge::center;
}
Rect dock_indicator(Rect area, DockEdge edge) {
  if (edge == Edge::center)
    return area;
  bool vertical = edge == Edge::top || edge == Edge::bottom;
  auto extent = span_axis(area, vertical) * half;
  return composition::axis(area, edge == Edge::right || edge == Edge::bottom ? extent : 0, extent, vertical, false);
}
void DockArea::paint_node(
    Scene& s, PaneNode& n, Rect area, const ThemeTokens& t, Id focus, Side where, bool collapsed) {
  if (area.is_empty())
    return;
  if (!n.children.empty()) {
    auto& split = splits[n.id];
    split.axis = n.axis;
    split.rtl = rtl;
    std::vector<ResizablePanel> items;
    for (auto& child : n.children) {
      ResizablePanel item{child.id, child.size};
      item.hidden = !visible(child);
      items.push_back(item);
    }
    split.reset(std::move(items));
    auto boxes = split.layout(area);
    bool vertical = n.axis == SplitAxis::vertical;
    bool hidden = std::ranges::any_of(split.panels(), &ResizablePanel::hidden);
    size_t prev = n.children.size();
    for (size_t i = 0; i < n.children.size(); ++i) {
      if (split.panels()[i].hidden)
        continue;
      if (!hidden && !collapsed)
        n.children[i].size = span_axis(boxes[i], vertical);
      paint_node(s, n.children[i], boxes[i], t, focus, where, collapsed);
      if (!locked && !collapsed && prev != n.children.size()) {
        auto r = boxes[prev];
        auto key = n.children[prev].id;
        auto id = control(base, key, divider_id);
        auto pos = vertical ? r.bottom() - area.y : rtl ? area.right() - r.x : r.right() - area.x;
        auto box = seam(area, pos, vertical, rtl);
        hits.push_back({Action::divider, id, n.id, key, box, where});
        ResizeHandle{id, box, vertical}.paint(s, t, drag && drag->hit.id == id, focus == id, span_axis(r, vertical));
      }
      prev = i;
    }
    return;
  }
  auto* tab = current(n);
  auto root = control(base, n.id);
  auto start = s.nodes.size();
  auto bg = label(root, area, t, tab ? tab->title + " pane" : "Empty pane", Role::group);
  bg.text.clear();
  bg.fillOpacity = 1;
  bg.color = t.surface;
  bg.borderWidth = 1;
  bg.borderColor = t.border;
  s.add(std::move(bg));
  if (!collapsed)
    hits.push_back({Action::body, root, n.id, 0, area, where});
  auto button =
      [&](Action action, Id id, Id panel, Rect r, std::string text, std::string title, bool selected = false) {
        auto node = Button{id, text, false, selected}.present(r, t, focus == id);
        node.accessibleName = std::move(title);
        node.ellipsis = true;
        node.parent = root;
        if (action == Action::tab) {
          node.role = Role::tab;
          node.selected = selected;
        }
        s.add(std::move(node));
        hits.push_back({action, id, n.id, panel, r, where});
      };
  if (collapsed) {
    button(Action::toggle, control(base, n.id, toggle_id), 0, area, tab ? tab->title : "Open", "Open dock");
    return;
  }
  auto body = area;
  if (tab && (tab->title_bar || n.tabs.size() > 1)) {
    float h = std::min(strip, area.h);
    body.y += h;
    body.h -= h;
    float available = area.w;
    auto tool = [&](Action action, Id suffix, std::string text, std::string title) {
      if (available < 2 * h)
        return;
      available -= h;
      button(action,
             control(base, n.id, suffix),
             tab->id,
             composition::axis(area, available, h, false, rtl).intersect({area.x, area.y, area.w, h}),
             text,
             title);
    };
    auto* d = side(state, where);
    if (!locked && d && d->collapsible && !enlarged)
      tool(Action::toggle, toggle_id, "-", "Collapse dock");
    if (auto v = views.find(tab->id); v != views.end() && v->second.menu)
      tool(Action::menu, menu_id, "...", "Panel menu");
    if (!locked && tab->zoomable)
      tool(Action::zoom, zoom_id, enlarged ? "=" : "+", enlarged ? "Restore pane" : "Zoom pane");
    auto header = composition::axis(area, 0, available, false, rtl);
    header.h = h;
    auto count = std::ranges::count_if(n.tabs, shown);
    auto width = std::min(available, std::clamp(available / float(count), 2 * h, tab_width));
    auto before = std::count_if(n.tabs.data(), tab, shown);
    float x = std::min(0.f, available - (float(before) + 1) * width);
    bool protected_last = count == 1 && !(allow_empty && where == Side::center && !enlarged) &&
                          last_visible(state, {&n, where, size_t(tab - n.tabs.data())});
    for (auto& p : n.tabs) {
      if (p.hidden)
        continue;
      auto box = composition::axis(header, x, width, false, rtl);
      x += width;
      bool closable = close_buttons && p.closable && !locked && !protected_last;
      auto r = composition::axis(box, 0, closable ? std::max(0.f, width - h) : width, false, rtl).intersect(header);
      if (!r.is_empty()) {
        button(Action::tab, control(base, p.id), p.id, r, p.title, p.title, &p == tab);
        hits.back().index = size_t(&p - n.tabs.data());
      }
      if (closable) {
        auto c = composition::axis(box, width - h, h, false, rtl).intersect(header);
        if (!c.is_empty())
          button(Action::close, control(base, p.id, close_id), p.id, c, "x", "Close " + p.title);
      }
    }
  }
  if (!tab || body.is_empty())
    return;
  auto it = views.find(tab->id);
  if (it != views.end() && it->second.content)
    slot(s, it->second.content, body, t, root);
  else
    s.add(label(0, body, t, "Unavailable panel: " + tab->type));
  clip(s, start + 1, area, root);
}
void DockArea::paint(Scene& s, Id first, Rect area, const ThemeTokens& t, Id focus) {
  if (!first || first > max_key * stride)
    throw std::invalid_argument("invalid dock id range");
  bounds = area;
  base = first;
  hits.clear();
  splits.clear();
  group_node(s, base, area, t, name);
  auto start = s.nodes.size();
  if (enlarged) {
    auto p = locate(state, enlarged, true);
    paint_node(s, *p.node, area, t, focus, p.where, false);
  } else {
    auto draw = [&](Side where) {
      auto* d = side(state, where);
      if (!d || !visible(d->root))
        return;
      bool vertical = vertical_edge(where), left = left_edge(where, rtl);
      float available = span_axis(area, vertical);
      float size =
          std::clamp(d->open ? d->size : strip, 0.f, std::max(0.f, available - (vertical ? min_height : min_width)));
      auto panel = composition::axis(area, 0, size, vertical, !left);
      if (vertical)
        panel.y = area.bottom() - size;
      auto edge = seam(area, left ? size : available - size, vertical, false);
      area = composition::axis(area, left ? size : 0, available - size, vertical, false);
      paint_node(s, d->root, panel, t, focus, where, !d->open);
      if (!locked) {
        auto id = control(base, d->root.id, edge_id);
        hits.push_back({Action::edge, id, d->root.id, 0, edge, where});
        ResizeHandle{id, edge, vertical}.paint(s, t, drag && drag->hit.id == id, focus == id, size);
      }
    };
    if (state.span_bottom)
      draw(Side::bottom);
    draw(Side::left);
    draw(Side::right);
    if (!state.span_bottom)
      draw(Side::bottom);
    paint_node(s, state.center, area, t, focus, Side::center, false);
  }
  if (preview)
    for (auto& hit : hits)
      if (hit.action == Action::body && hit.group == preview->group) {
        auto mark = label(0, dock_indicator(hit.box, preview->edge), t, "");
        mark.color = t.accent;
        mark.fillOpacity = zone;
        s.add(std::move(mark));
      }
  clip(s, start, bounds, first);
}
std::optional<DockTarget> DockArea::target(float x, float y) const {
  if (locked || enlarged)
    return {};
  for (auto& h : hits)
    if (h.action == Action::tab && h.box.contains(x, y)) {
      return DockTarget{h.group, Edge::center, h.index};
    }
  for (auto& h : hits)
    if (h.action == Action::body && h.box.contains(x, y)) {
      auto edge = y < h.box.y + strip ? Edge::center : dock_edge(h.box, x, y);
      return DockTarget{h.group, edge};
    }
  return {};
}
bool DockArea::adjust(const Hit& hit, float delta) {
  if (locked || delta == 0)
    return false;
  if (hit.action == Action::edge) {
    auto* d = side(state, hit.side);
    auto value = (d->open ? d->size : strip) + delta;
    if (!d->open || value < pane_minimum * half) {
      if (!d->collapsible || (!d->open && delta < 0))
        return false;
      auto held = drag;
      d->size = std::max(pane_minimum, value);
      d->open = !d->open;
      auto events = reconcile(d->open ? 0 : center_focus(state));
      drag = held;
      return notify(std::move(events));
    }
    return resize(hit.side, value);
  }
  auto it = splits.find(hit.group);
  if (it == splits.end() || !it->second.resize(hit.panel, delta))
    return false;
  std::vector<float> sizes;
  for (auto& p : it->second.panels())
    sizes.push_back(p.size);
  return set_sizes(hit.group, sizes);
}
bool DockArea::handle(const Event& e, Id id) {
  if (cancelled(e)) {
    preview.reset();
    return std::exchange(drag, {}).has_value();
  }
  if (drag && (e.dragging() || e.kind == Kind::up)) {
    auto g = *drag;
    auto h = g.hit;
    if (e.dragging()) {
      if (h.action == Action::tab) {
        if (!drag->moved && std::hypot(e.x - g.x, e.y - g.y) < threshold)
          return false;
        drag->moved = true;
        preview = target(e.x, e.y);
        return true;
      }
      if (h.action == Action::edge) {
        auto* d = side(state, h.side);
        float desired = vertical_edge(h.side)    ? bounds.bottom() - e.y
                        : left_edge(h.side, rtl) ? e.x - bounds.x
                                                 : bounds.right() - e.x;
        if (!d->open && desired < pane_minimum * half)
          return false;
        return adjust(h, desired - (d->open ? d->size : strip));
      }
      drag->x = e.x;
      drag->y = e.y;
      auto delta = h.box.w < h.box.h ? e.x - g.x : e.y - g.y;
      if (rtl && h.box.w < h.box.h)
        delta = -delta;
      return adjust(h, delta);
    }
    drag.reset();
    preview.reset();
    if (h.action != Action::tab)
      return true;
    if (g.moved) {
      if (auto dst = target(e.x, e.y))
        return move(h.panel, *dst);
      return true;
    }
    return h.box.contains(e.x, e.y) && select(h.panel);
  }
  auto it = std::ranges::find(hits, id, &Hit::id);
  if (it == hits.end() || it->action == Action::body)
    return false;
  auto h = *it;
  if (h.action == Action::divider || h.action == Action::edge) {
    if (locked)
      return false;
    if (e.kind == Kind::down) {
      drag = Gesture{h, e.x, e.y};
      return true;
    }
    bool vertical = h.box.h < h.box.w;
    auto delta = arrow(e, vertical, h.action == Action::edge ? !left_edge(h.side, rtl) : rtl);
    if (vertical && h.action == Action::edge)
      delta = -delta;
    return adjust(h, delta);
  }
  if (h.action == Action::tab) {
    if (e.kind == Kind::mouse_press && e.code == unsigned(gpui::MouseButton::middle))
      return close(h.panel);
    if (e.kind == Kind::down && !locked && !enlarged) {
      drag = Gesture{h, e.x, e.y};
      return true;
    }
    if (e.kind == Kind::key_down) {
      if (e.code == key_code::del)
        return close(h.panel);
      if (auto delta = arrow(e, false, rtl); delta != 0) {
        auto p = locate(state, h.panel);
        auto& tabs = p.node->tabs;
        for (size_t i = 1; i < tabs.size(); ++i) {
          auto& next = tabs[(p.index + (delta > 0 ? i : tabs.size() - i)) % tabs.size()];
          if (!next.hidden)
            return select(next.id);
        }
      }
    }
  }
  if (!is_activation(e))
    return false;
  if (h.action == Action::tab)
    return select(h.panel);
  if (h.action == Action::close)
    return close(h.panel);
  if (h.action == Action::zoom)
    return zoom(h.group);
  if (h.action == Action::menu) {
    auto fn = views.at(h.panel).menu;
    fn(h.box);
    return true;
  }
  return toggle(h.side);
}
}  // namespace gpui_kit
