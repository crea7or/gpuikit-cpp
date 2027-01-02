#include "branch_cases.h"
#include "../src/key_codes.h"
#include <cmath>
namespace {
using namespace cases;
using gpui::Scene;
using Edge = DockEdge;
using Side = DockPlacement;
constexpr float unit = pane_minimum, wide = unit * 8, high = unit * 6, half_unit = unit / 2, delta = 10;
constexpr Rect frame{0, 0, wide, high};
constexpr Id root = 100, first = 10, second = 11, third = 12, group = 20, tools = 21, tool = 22, console_group = 23,
             console_id = 24, unknown = 999;
constexpr Id stride = 8, divider = 4, edge = 5;
constexpr auto invalid = std::numeric_limits<float>::infinity();
constexpr Id key_id(Id id, Id suffix = 0) {
  return root + stride * id + suffix;
}
const Event click{Kind::activate};
Event drag(float x, float y) {
  Event e{Kind::move, x, y};
  e.code = unsigned(gpui::MouseButton::left);
  return e;
}
bool near(float a, float b) {
  constexpr float tolerance = .01f;
  return std::abs(a - b) < tolerance;
}
const gpui::Element& node(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
Scene draw(DockArea& d, Rect r = frame) {
  Scene s;
  d.paint(s, root, r, *Theme{}.snapshot());
  return s;
}
DockAreaState layout() {
  DockAreaState a;
  a.center = {group, {{first, "text", "One", "quoted \"data\"\nλ"}, {second, "text", "Two"}}};
  a.left = Dock{{tools, {{tool, "missing", "Tools", "preserve"}}}, 2 * unit};
  a.bottom = Dock{{console_group, {{console_id, "text", "Output"}}}, unit};
  return a;
}
// gpui-base resizable/mod.rs: mixed sizing, hidden slots, losing capture and dynamic removal.
void resizable() {
  ResizablePanelGroup g;
  int changes = 0;
  g.changed = [&] {
    ++changes;
  };
  fails([&] {
    g.reset({{0}});
  });
  fails([&] {
    g.reset({{1}, {1}});
  });
  fails([&] {
    g.reset({{1, -1}});
  });
  fails([&] {
    g.reset({{1, 1, -1}});
  });
  fails([&] {
    g.reset({{1, 1, 2, 1}});
  });
  fails([&] {
    g.reset({{1, 1, invalid}});
  });
  fails([&] {
    g.reset({{1, invalid}});
  });
  fails([&] {
    g.reset({{1, 1, 1, invalid}});
  });
  REQUIRE(!g.resize(first, 1));
  g.reset({{first, unit, unit, unit * 2, true}, {second, unit}, {third, unit}});
  REQUIRE(g.layout(frame)[0].w == unit);
  REQUIRE(near(g.layout(view)[1].w, (view.w - unit) / 2));
  REQUIRE(!g.resize(unknown, 1) && !g.resize(third, 1) && !g.resize(first, -1) && !g.resize(first, invalid));
  REQUIRE(g.resize(first, wide) && g.panels()[0].size == unit * 2 && changes == 1);
  REQUIRE(!g.resize(first, 1) && !g.hide(unknown, true));
  g.reset({{first, unit * 2}, {second, unit * 2}, {third, unit * 2}});
  REQUIRE(g.hide(second, true) && !g.hide(second, true));
  REQUIRE(near(g.layout(view)[0].w, unit * 3) && !g.resize(second, 1));
  REQUIRE(g.resize(first, unit) && near(g.layout(view)[0].w, unit * 4));
  REQUIRE(g.hide(second, false) && near(g.layout(view)[1].w, unit * 2));
  g.reset({{first}, {second}});
  REQUIRE(near(g.layout(box)[0].w, half_unit) && !g.resize(first, 1));
  REQUIRE(!g.handle({Kind::down}, third) && !g.handle({Kind::down}, second));
  REQUIRE(g.handle({Kind::down}, first));
  g.reset({});
  REQUIRE(!g.handle(drag(1, 0), first));
  g.reset({{first}, {second}});
  auto t = Theme{}.snapshot();
  for (auto axis : {SplitAxis::horizontal, SplitAxis::vertical}) {
    g.axis = axis;
    g.rtl = true;
    Scene s;
    g.paint(s, root, view, *t, first);
    REQUIRE(node(s, first).role == gpui::Role::slider);
    REQUIRE(g.handle({Kind::down}, first));
    Scene held;
    g.paint(held, root, view, *t);
    REQUIRE(g.handle(drag(-delta, delta), 0));
    REQUIRE(g.handle({Kind::up}, first));
    REQUIRE(g.handle(key(axis == SplitAxis::vertical ? key_code::up : key_code::right), first));
    REQUIRE(!g.handle(click, first));
    for (auto kind : {Kind::cancel, Kind::leave, Kind::move}) {
      REQUIRE(g.handle({Kind::down}, first) && g.handle({kind}, 0) && !g.handle(drag(1, 1), 0));
    }
  }
  g.disabled = true;
  Scene disabled;
  g.paint(disabled, root, view, *t);
  REQUIRE(!g.handle({Kind::down}, first) && !g.resize(first, delta));
  g.reset({{first, 0, 1, unit}, {second, 0, 1, unit}});
  REQUIRE(near(g.layout(frame)[1].h, unit));
}
// gpui-base dock/state.rs and state_convert.rs: optional docks, opaque payload and canonicalization.
void persistence() {
  auto s = layout();
  auto text = s.encode();
  REQUIRE(DockAreaState::decode(text) == s);
  for (size_t i = 0; i + 1 < text.size(); ++i)
    fails([&] {
      (void)DockAreaState::decode(text.substr(0, i));
    });
  fails([&] {
    (void)DockAreaState::decode(text + " garbage");
  });
  fails([&] {
    (void)DockAreaState::decode("bad");
  });
  DockArea d;
  d.restore(s);
  REQUIRE(d.dump() == s);
  s.center.active = unknown;
  s.left->size = 0;
  d.restore(s);
  REQUIRE(d.dump().center.active == 1 && d.dump().left->size == unit);
  s.center.id = tool;
  fails([&] {
    d.restore(s);
  });
  s = layout();
  s.center.children.push_back({third});
  fails([&] {
    d.restore(s);
  });
  s = layout();
  s.center.size = -1;
  fails([&] {
    d.restore(s);
  });
  s.center.size = invalid;
  fails([&] {
    d.restore(s);
  });
  s.center.size = 0;
  s.center.id = 0;
  fails([&] {
    d.restore(s);
  });
  s = layout();
  s.center.id = std::numeric_limits<Id>::max();
  fails([&] {
    d.restore(s);
  });
  s = layout();
  s.center = {1, {}, 0, SplitAxis::horizontal, {{2}, {3, {}, 0, SplitAxis::horizontal, {s.center}}}};
  d.restore(s);
  REQUIRE(d.dump().center.id == group);
  constexpr Id depth = 70;
  for (Id i = 0; i < depth; ++i)
    s.center = {root + i, {}, 0, SplitAxis::horizontal, {std::move(s.center)}};
  fails([&] {
    d.restore(s);
  });
}
// gpui-base dock/active.rs, dock_area.rs: handoff, removal, reselect and focus.
void lifetime() {
  std::vector<int> events;
  int built = 0;
  PanelRegistry reg{{"text", [&](const PanelState& p) {
                       ++built;
                       DockPanel v;
                       v.active = [&, id = int(p.id)](bool on) {
                         events.push_back(on ? id : -id);
                       };
                       v.removed = [&] {
                         events.push_back(0);
                       };
                       v.zoomed = [&](bool on) {
                         events.push_back(on ? 1 : -1);
                       };
                       v.save = [] {
                         return "saved";
                       };
                       return v;
                     }}};
  auto a = layout();
  a.bottom.reset();
  a.left.reset();
  DockArea d;
  d.restore(a, reg);
  d.restore(a, reg);
  REQUIRE(built == 2 && events == std::vector<int>{int(first)});
  REQUIRE(!d.select(first) && !d.select(unknown));
  Id focused{};
  d.request_focus = [&](Id id) {
    focused = id;
  };
  draw(d);
  REQUIRE(d.select(second) && events == std::vector<int>{int(first), -int(first), int(second)} &&
          focused == key_id(second));
  REQUIRE(d.dump().center.tabs.back().payload == "saved");
  REQUIRE(d.zoom(group) && events.back() == 1 && d.zoomed() == group);
  REQUIRE(d.zoom(group) && events.back() == -1);
  REQUIRE(d.hide(second, true) && !d.select(second) && !d.hide(second, true) && !d.hide(unknown, true));
  REQUIRE(!d.close(first) && d.hide(second, false));
  REQUIRE(d.close(first) && events.back() == 0 && !d.close(second));
  REQUIRE(!d.close(unknown) && !d.zoom(unknown));
  d.allow_empty = true;
  REQUIRE(d.zoom(group) && !d.close(second) && d.zoom(group));
  REQUIRE(d.close(second) && d.dump().center.tabs.empty());
  REQUIRE(!d.zoom(group));
  REQUIRE(d.insert({third, "text", "Three"}, {}, group, false));
  REQUIRE(!d.insert({third, "text", "Again"}, {}, group) && !d.insert({0, "", ""}, {}, group) &&
          !d.insert({group, "", ""}, {}, group));
  d.restore(a, reg);
  events.clear();
  d.allow_empty = false;
  DockArea other;
  other.restore({{tools}});
  REQUIRE(!d.transfer(other, first, unknown) && d.transfer(other, first, tools));
  REQUIRE(events == std::vector<int>{int(second)} && other.dump().center.tabs.front().payload == "saved");
  REQUIRE(!d.transfer(other, second, tools));
  other.restore({{tools}});
  REQUIRE(events.back() == 0);
  auto owner = std::make_unique<DockArea>();
  owner->restore(a);
  owner->changed = [&] {
    owner.reset();
  };
  REQUIRE(owner->select(second) && !owner);
}
// gpui-base dock/layout/edit.rs, normalize.rs and drag.rs.
void edits() {
  DockArea d;
  d.restore(layout());
  REQUIRE(!d.move(first, {unknown}) && !d.move(unknown, {group}) && !d.move(first, {group}) &&
          !d.move(first, {group, Edge::center, unknown}));
  REQUIRE(d.move(second, {group, Edge::center, 0}) && d.dump().center.tabs.front().id == second);
  REQUIRE(d.move(second, {group, Edge::left}));
  auto a = d.dump();
  auto split = a.center.id;
  REQUIRE(a.center.children.size() == 2 && a.center.children.front().tabs.front().id == second);
  REQUIRE(!d.move(first, {group, Edge::top}) && !d.move(tool, {group}));
  REQUIRE(!d.set_sizes(split, std::array{unit}) && !d.set_sizes(split, std::array{unit, -1.f}) &&
          !d.set_sizes(split, std::array{invalid, unit}));
  REQUIRE(d.set_sizes(split, std::array{unit, unit * 2}) && !d.set_sizes(split, std::array{unit, unit * 2}));
  REQUIRE(!d.insert({third, "", ""}, {}, split) && d.insert({third, "", ""}, {}, group, false));
  REQUIRE(d.move(third, {group, Edge::bottom}));
  auto nested = d.dump();
  REQUIRE(nested.center.children.back().axis == SplitAxis::vertical);
  REQUIRE(DockAreaState::decode(nested.encode()) == nested);
  draw(d);
  REQUIRE(d.dump().center.children.back().size > unit);
  REQUIRE(d.move(third, {group}) && d.move(third, {group, Edge::right}));
  REQUIRE(d.dump().center.children.size() == 3);
  REQUIRE(d.move(third, {tools}) && d.transfer(d, third, group));
  REQUIRE(d.hide(third, true) && !d.move(third, {tools}) && d.hide(third, false));
  d.locked = true;
  REQUIRE(!d.move(first, {tools}) && !d.zoom(group) && !d.toggle(Side::left) && !d.close(first) &&
          !d.resize(Side::left, 1));
  REQUIRE(!d.target(0, 0) && !d.insert({third, "", ""}, {}, group));
  draw(d);
  d.locked = false;
  REQUIRE(d.zoom(group) && !d.target(0, 0) && !d.move(first, {tools}));
  draw(d);
  REQUIRE(d.zoom(group));
  REQUIRE(d.toggle(Side::left) && !d.move(tool, {group}) && !d.move(first, {tools}) && !d.zoom(tools));
  REQUIRE(!d.toggle(Side::center) && !d.resize(Side::center, 0) && !d.resize(Side::left, invalid));
  constexpr float boundary = 35;
  Rect square{0, 0, unit, unit};
  REQUIRE(dock_edge(square, boundary, boundary) == Edge::center);
  REQUIRE(dock_edge(square, 1, 1) == Edge::left && dock_edge(square, unit, 1) == Edge::right);
  REQUIRE(dock_edge(square, half_unit, 1) == Edge::top && dock_edge(square, half_unit, unit) == Edge::bottom);
  REQUIRE(dock_indicator(square, Edge::top).h == half_unit && dock_indicator(square, Edge::bottom).y == half_unit);
  REQUIRE(dock_indicator(square, Edge::left).w == half_unit && dock_indicator(square, Edge::right).x == half_unit);
  REQUIRE(dock_indicator(square, Edge::center).w == unit);
}

// gpui-component dock/dock.rs and tab_panel.rs: live hit regions, collapsed strips, drag and close.
void interaction() {
  DockArea d;
  d.close_buttons = true;
  auto a = layout();
  a.right = Dock{{third, {{unknown, "text", "Details"}}}};
  a.span_bottom = true;
  int changed = 0;
  d.changed = [&] {
    ++changed;
  };
  d.restore(a);
  auto s = draw(d);
  REQUIRE(node(s, key_id(console_group)).bounds.w == wide);
  REQUIRE(node(s, key_id(first)).selected.value());
  REQUIRE(!d.handle(click, 0) && !d.handle(click, key_id(group)));
  REQUIRE(d.handle(key(key_code::right), key_id(first)));
  draw(d);
  REQUIRE(d.handle(click, key_id(first)));
  draw(d);
  REQUIRE(d.handle(click, key_id(group, 2)));
  draw(d);
  REQUIRE(d.handle(click, key_id(group, 2)));
  draw(d);
  REQUIRE(d.handle(click, key_id(tools, 3)));
  draw(d);
  REQUIRE(d.handle(click, key_id(tools, 3)));
  REQUIRE(!d.resize(Side::left, 2 * unit));
  REQUIRE(d.resize(Side::left, wide) && d.dump().left->size == wide - 2 * unit);
  REQUIRE(d.resize(Side::left, 1) && d.dump().left->size == unit);
  REQUIRE(d.resize(Side::bottom, high) && d.dump().bottom->size == high - unit);
  d.restore(a);
  for (bool rtl : {true, false}) {
    d.rtl = rtl;
    s = draw(d);
    REQUIRE((node(s, key_id(tools)).bounds.x > 0) == rtl);
    REQUIRE(d.handle(key(key_code::left), key_id(tools, edge)));
    REQUIRE(d.handle(key(key_code::up), key_id(console_group, edge)));
    REQUIRE(!d.handle(click, key_id(tools, edge)));
    REQUIRE(d.handle({Kind::down}, key_id(tools, edge)));
    REQUIRE(d.handle(drag(rtl ? wide - unit : unit, 0), 0));
    REQUIRE(d.handle({Kind::up}, 0));
    REQUIRE(d.handle({Kind::down}, key_id(console_group, edge)));
    REQUIRE(d.handle(drag(0, high), 0) && !d.dump().bottom->open);
    draw(d);
    REQUIRE(!d.handle(drag(0, high), 0));
    REQUIRE(d.handle(drag(0, high - 2 * unit), 0) && d.dump().bottom->open);
    REQUIRE(d.handle({Kind::cancel}, 0));
    d.restore(a);
  }
  d.rtl = false;
  s = draw(d);
  auto tab = key_id(second);
  auto r = node(s, tab).bounds.center();
  auto body = node(s, key_id(group)).bounds;
  REQUIRE(d.target(r.x, r.y)->index == 1 && !d.target(-1, -1));
  Event press{Kind::down, r.x, r.y};
  REQUIRE(d.handle(press, tab) && !d.handle(drag(r.x, r.y), 0));
  REQUIRE(d.handle({Kind::up, r.x, r.y}, tab));
  draw(d);
  REQUIRE(d.handle(press, tab) && d.handle(drag(-1, -1), 0) && d.handle({Kind::up, -1, -1}, 0));
  REQUIRE(d.handle(press, tab) && d.handle(drag(body.right() - 1, unit), 0));
  auto preview = draw(d);
  REQUIRE(preview.nodes.size() > s.nodes.size());
  REQUIRE(d.handle({Kind::up, body.right() - 1, unit}, 0));
  auto split = d.dump().center;
  REQUIRE(split.children.size() == 2);
  auto handle = key_id(group, divider);
  draw(d);
  REQUIRE(d.handle(key(key_code::left), handle));
  REQUIRE(d.handle({Kind::down}, handle) && d.handle(drag(delta, 0), 0) && d.handle({Kind::up}, 0));
  REQUIRE(d.dump().center.children.front().size > unit);
  REQUIRE(d.handle(click, key_id(second, 1)));
  d.restore(a);
  draw(d);
  Event middle{Kind::mouse_press};
  middle.code = unsigned(gpui::MouseButton::middle);
  REQUIRE(d.handle(middle, tab));
  d.restore(a);
  draw(d);
  REQUIRE(d.handle(key(key_code::del), tab));
  a.center.tabs.front().closable = false;
  a.center.tabs.front().zoomable = false;
  a.left->collapsible = false;
  a.bottom->open = false;
  d.restore(a);
  draw(d);
  REQUIRE(!d.close(first) && !d.zoom(group) && !d.toggle(Side::left));
  REQUIRE(!d.handle(key(key_code::down), key_id(console_group, edge)));
  REQUIRE(d.handle({Kind::down}, key_id(tools, edge)) && !d.handle(drag(0, 0), 0));
  REQUIRE(d.handle({Kind::leave}, 0));
  REQUIRE(d.hide(second, true));
  draw(d);
  REQUIRE(!d.handle(key(key_code::left), key_id(first)));
  REQUIRE(d.hide(first, true));
  draw(d);
  draw(d, {});
  draw(d, box);
  REQUIRE(changed > 0);
  fails([&] {
    d.paint(s, 0, frame, *Theme{}.snapshot());
  });
}
// gpui-component dock/tab_panel.rs and gpui-base dock/dock_area.rs.
void constrained_layouts() {
  ResizablePanelGroup panes;
  panes.reset({{first, wide, unit, unit}, {second, 1, unit}, {third, unit}});
  REQUIRE(panes.hide(third, true));
  auto t = Theme{}.snapshot();
  Scene scene;
  panes.paint(scene, root, frame, *t);
  REQUIRE(near(panes.layout(frame)[1].w, wide - unit));
  REQUIRE(!panes.handle({Kind::down}, third) && !panes.handle({Kind::down}, unknown));
  panes.reset({{first}, {second}, {third, unit}});
  REQUIRE(!panes.handle({Kind::down}, first) && panes.hide(third, true));
  panes.layout(frame);
  REQUIRE(panes.resize(first, delta) && near(panes.panels()[0].size, wide / 2 + delta));
  DockArea d;
  bool menu = false;
  Rect body{};
  PanelRegistry registry;
  registry["text"] = [&](const PanelState&) {
    DockPanel view_panel;
    view_panel.content = [&](auto&, Rect r, const auto&) {
      body = r;
    };
    view_panel.menu = [&](Rect r) {
      menu = r.w > 0;
    };
    return view_panel;
  };
  auto a = layout();
  a.center.tabs[0].title_bar = false;
  d.restore(a, registry);
  draw(d);
  constexpr Id menu_action = 6;
  REQUIRE(d.handle(click, key_id(group, menu_action)) && menu);
  REQUIRE(d.close(second));
  draw(d);
  REQUIRE(near(body.h, high - unit));
  REQUIRE(d.hide(tool, true));
  draw(d);
  REQUIRE(body.w == wide);
  d.restore(a);
  d.close_buttons = true;
  auto s = draw(d, box);
  REQUIRE(!s.nodes.empty());
  REQUIRE(d.toggle(Side::left) && !d.select(tool) && !d.close(tool));
  REQUIRE(d.toggle(Side::left));
  d.restore(a, registry);
  draw(d);
  REQUIRE(d.target(2 * unit + 1, 1)->edge == Edge::center);
  REQUIRE(!d.handle(key(key_code::down), key_id(first)));
  REQUIRE(d.handle({Kind::down}, key_id(first)) && !d.handle({Kind::up, -1, -1}, 0));
  REQUIRE(!d.handle({Kind::mouse_press}, key_id(second)));
  REQUIRE(!d.move(first, {group, Edge::center, 0}) && !d.move(first, {group, Edge::center, 1}));
  REQUIRE(d.move(first, {group, Edge::center, 2}) && d.dump().center.active == 1);
  REQUIRE(d.close(first) && d.dump().center.active == 0);
  REQUIRE(d.insert({third, "", ""}, {}, group, false) && d.close(third));
  REQUIRE(!d.insert({std::numeric_limits<Id>::max(), "", ""}, {}, group) && !d.insert({third, "", ""}, {}, unknown));
  REQUIRE(!d.set_sizes(unknown, {}) && !d.set_sizes(group, {}));
  d.locked = true;
  REQUIRE(!d.set_sizes(group, std::array{unit}));
  d.locked = false;
  draw(d);
  REQUIRE(d.resize(Side::left, unit));
  d.allow_empty = true;
  REQUIRE(d.move(second, {tools}) && d.dump().center.tabs.empty());
  REQUIRE(d.move(second, {group, Edge::top}));
  d.restore(a);
  d.rtl = true;
  REQUIRE(d.move(second, {group, Edge::left}));
  auto split = d.dump().center;
  REQUIRE(split.children.front().id == group && !d.move(tool, {split.id}));
  auto handle = key_id(group, divider);
  draw(d);
  REQUIRE(d.handle({Kind::down}, handle));
  draw(d);
  REQUIRE(d.handle(drag(delta, 0), 0) && d.handle({Kind::up}, 0));
  REQUIRE(d.hide(second, true));
  draw(d);
  REQUIRE(d.hide(second, false));
  d.locked = true;
  draw(d);
  d.locked = false;
  d.restore(a);
  REQUIRE(d.move(second, {group, Edge::top}));
  auto upper = d.dump().center.children.front().id;
  handle = key_id(upper, divider);
  draw(d);
  REQUIRE(d.handle({Kind::down}, handle) && d.handle(drag(0, delta), 0) && d.handle({Kind::up}, 0));
  REQUIRE(d.handle(key(key_code::up), handle));
  REQUIRE(d.zoom(group) && !d.select(second));
  draw(d);
  REQUIRE(!d.handle({Kind::down}, key_id(first)));
  REQUIRE(d.zoom(group));
  REQUIRE(d.move(second, {tools}) && d.move(second, {tools, Edge::bottom}));
  REQUIRE(d.toggle(Side::left));
  draw(d);
  REQUIRE(d.toggle(Side::left));
  draw(d);
  REQUIRE(d.handle({Kind::down}, key_id(console_group, edge)));
  draw(d);
  REQUIRE(d.handle(key(key_code::escape), 0));
  d.locked = true;
  REQUIRE(!d.handle({Kind::down}, key_id(console_group, edge)));
  fails([&] {
    d.paint(scene, std::numeric_limits<Id>::max(), frame, *t);
  });
}
void window_transfers() {
  DockArea d, other;
  auto a = layout();
  d.restore(a);
  other.restore(a);
  REQUIRE(!d.transfer(other, first, tools) && !d.transfer(other, unknown, group));
  other.restore({{first}});
  REQUIRE(!d.transfer(other, first, first));
  other.restore({{tools}});
  d.locked = true;
  REQUIRE(!d.transfer(other, first, tools));
  d.locked = false;
  other.locked = true;
  REQUIRE(!d.transfer(other, first, tools));
  other.locked = false;
  REQUIRE(d.zoom(group) && !d.transfer(other, first, tools) && d.zoom(group));
  REQUIRE(d.hide(second, true) && !d.transfer(other, second, tools) && d.hide(second, false));
  REQUIRE(d.transfer(other, second, tools) && other.dump().center.tabs.front().id == second);
  REQUIRE(other.zoom(tools) && !d.transfer(other, first, tools) && other.zoom(tools));
  d.allow_empty = true;
  REQUIRE(d.transfer(other, first, tools) && d.dump().center.tabs.empty());
  other.restore(a);
  REQUIRE(other.move(first, {group, Edge::bottom}));
  d.restore(a);
  REQUIRE(!d.transfer(other, first, other.dump().center.id));
  REQUIRE(d.toggle(Side::left) && !d.transfer(other, tool, group));
  other.restore(a);
  REQUIRE(other.toggle(Side::bottom) && !d.transfer(other, second, console_group));
}
}  // namespace
void docking_controls() {
  constrained_layouts();
  window_transfers();
  resizable();
  persistence();
  lifetime();
  edits();
  interaction();
}
