#include "branch_cases.h"
#include "../src/key_codes.h"
namespace {
using namespace cases;
using gpui::Scene;
using gpui::Role;
constexpr Id base = 100, outer = 10, inner = 20, third = 30, first = 40, last = 50, close_id = 60, child = 70;
constexpr float inset = 20, limit = 180;
constexpr Time delay = 100ms, tick = 50ms;
const Event click{Kind::activate}, move_event{Kind::move}, press{Kind::down};
auto& get(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
void body(Scene& s, Rect area, const ThemeTokens& t) {
  s.add(Button{child, "Inside"}.present(area, t));
}
// gpui-base dialog.rs, sheet.rs, alert_dialog.rs and gpui-component root.rs.
void panels(ThemeTokens t) {
  WindowRoot root;
  Scene scene;
  auto token = std::make_shared<int>();
  t.reduced_motion = true;
  auto draw = [&] {
    scene = Scene{};
    scene.add(Button{base, "Trigger"}.present(box, t));
    root.paint(scene, view, t, tick);
  };
  REQUIRE(root.focus().focus(base, true));
  Dialog a(outer, token, "Outer");
  a.panel.content = body;
  a.panel.description = "Description";
  a.panel.margin_top = inset;
  a.panel.max_width = limit;
  a.panel.close_id = close_id;
  std::vector<DialogChangeReason> log;
  a.panel.changed = [&](auto reason) {
    log.push_back(reason);
  };
  auto h = a.show(root);
  draw();
  REQUIRE(scene.focusIntent->id == close_id && get(scene, outer).bounds.w == limit &&
          get(scene, outer).bounds.y == inset);
  REQUIRE(!get(scene, base).hitTest && get(scene, child).parent == outer &&
          get(scene, close_id).accessibleName == "Close");
  AlertDialog b(inner, token, "Delete?", first, last);
  b.panel.rtl = true;
  b.panel.close_id = third;
  auto nested = b.show(root);
  draw();
  REQUIRE(nested.active() && !h.dismiss() && get(scene, first).bounds.x > get(scene, last).bounds.x &&
          !get(scene, child).tabStop);
  REQUIRE(root.route(press, 0) && nested.active() && root.route(key(key_code::tab, false, true), 0) &&
          root.focus().focus() == last);
  REQUIRE(h.remove() && !h.active() && !h.remove() &&
          log == std::vector<DialogChangeReason>{DialogChangeReason::programmatic});
  REQUIRE(root.focus().focus() == last && nested.remove() && root.focus().focus() == base);
  draw();
  REQUIRE(scene.focusIntent->id == base);
  WindowRoot::Handle invalid;
  REQUIRE(!invalid.remove() && !root.focus().remove(inner));
  h = a.show(root);
  REQUIRE(root.route(click, close_id) && log.back() == DialogChangeReason::cancel);
  a.panel.allow_close = [&](auto reason) {
    REQUIRE(!h.dismiss());
    return reason != DialogChangeReason::cancel;
  };
  h = a.show(root);
  REQUIRE(root.route(click, close_id) && h.active() && root.route(key(key_code::escape), outer) && !h.active());
  a.panel.allow_close = [](auto) -> bool {
    throw std::logic_error("veto");
  };
  h = a.show(root);
  fails<std::logic_error>([&] {
    h.dismiss();
  });
  REQUIRE(h.active());
  root.deactivate();
  a.panel.allow_close = [&](auto) {
    nested = b.show(root);
    return true;
  };
  h = a.show(root);
  REQUIRE(!h.dismiss() && h.active() && nested.active());
  root.deactivate();
  a.panel.allow_close = {};
  a.panel.escape_enabled = false;
  a.panel.outside_close = false;
  h = a.show(root);
  REQUIRE(root.route(key(key_code::escape), outer) && root.route(press, base) && h.active());
  Event held = key(key_code::enter);
  held.repeat = true;
  REQUIRE(root.route(held, close_id) && h.active() && h.dismiss());
  Dialog empty(outer, token, "No actions");
  h = empty.show(root);
  REQUIRE(root.focus().focus() == outer && root.route(key(key_code::tab), 0) && root.focus().focus() == outer &&
          h.dismiss());
  empty.panel.actions = true;
  REQUIRE(!empty.show(root).active());
  empty.panel.layer.controls = {first, last};
  empty.panel.close_id = close_id;
  empty.panel.allow_close = [](auto why) {
    return why != DialogChangeReason::confirm;
  };
  h = empty.show(root);
  REQUIRE(root.route(click, first) && h.active() && root.route(click, last) && !h.active());
  empty.panel.width = std::numeric_limits<float>::infinity();
  REQUIRE(!empty.show(root).active());
  empty.panel.width = limit;
  empty.panel.height = empty.panel.width * empty.panel.width;
  empty.panel.layer.controls = {0, last};
  REQUIRE(!empty.show(root).active());
  empty.panel.layer.controls = {first, last};
  empty.panel.height = std::numeric_limits<float>::quiet_NaN();
  REQUIRE(!empty.show(root).active());
  Sheet sheet(outer, token, "Details", Placement::left, {child});
  sheet.panel.content = body;
  sheet.panel.modal = false;
  sheet.panel.dismiss_below = inset;
  h = sheet.show(root);
  draw();
  REQUIRE(get(scene, base).hitTest && !root.route(key(key_code::tab), child) && root.focus().focus(base, false));
  REQUIRE(!root.route(press, base) && h.active() && !root.route({Kind::down, 0, inset}, base) && !h.active());
  Popover pop(outer, token, box, {child});
  pop.panel.content = body;
  h = pop.show(root);
  draw();
  REQUIRE(get(scene, outer).bounds.y >= box.bottom() && h.dismiss());
  auto second_owner = std::make_shared<int>();
  a.panel.owner = second_owner;
  h = a.show(root);
  nested = b.show(root);
  second_owner.reset();
  draw();
  REQUIRE(!nested.active() && !h.active());
  a.panel.owner = token;
  a.panel.content = [&](Scene&, Rect, const ThemeTokens&) {
    REQUIRE(h.dismiss());
  };
  h = a.show(root);
  draw();
  REQUIRE(!h.active());
  Dialog existing(outer, token, "Close", {close_id});
  existing.panel.close_id = close_id;
  h = existing.show(root);
  nested = b.show(root);
  REQUIRE(h.remove() && nested.dismiss());
  auto doomed = std::make_unique<WindowRoot>();
  a.panel.allow_close = [&](auto) {
    doomed.reset();
    return true;
  };
  h = a.show(*doomed);
  REQUIRE(!h.dismiss() && !h.active());
}
// component/title_bar.rs, window_border.rs and base/positioner.rs.
// component/dialog/entrance.rs and root.rs. Resolve geometry before applying motion.
void entrance(const ThemeTokens& t) {
  auto owner = std::make_shared<int>();
  WindowRoot root;
  Dialog d(outer, owner, "Bounded", {child});
  constexpr float height = 300, requested = 200;
  d.panel.height = height;
  d.panel.margin_top = requested;
  d.panel.content = [](Scene& s, Rect b, const ThemeTokens& theme) {
    s.defer(Button{third, "Choices"}.present(b, theme), 2);
    s.add(Button{child, "Choose"}.present(b, theme));
  };
  auto handle = d.show(root);
  auto draw = [&](Time dt, float y, float opacity) {
    Scene s;
    Popup existing;
    existing.paint(s, base, box, view, t);
    root.paint(s, view, t, dt);
    auto& panel = get(s, outer);
    REQUIRE(panel.bounds.y == y && panel.opacity == opacity && get(s, child).opacity == opacity);
    REQUIRE(panel.zIndex > get(s, base).zIndex && get(s, third).zIndex > get(s, child).zIndex);
  };
  constexpr float edge = 16, travel = 8, halfway = .5f, bottom = view.h - height - edge;
  draw(0ms, bottom - travel, 0);
  draw(delay, bottom - travel * halfway, halfway);
  draw(delay, bottom, 1);
  REQUIRE(handle.dismiss());
  d.panel.margin_top = inset;
  handle = d.show(root);
  draw(0ms, edge, 0);
  draw(delay, (edge + inset) * halfway, halfway);
  draw(delay, inset, 1);
  REQUIRE(handle.dismiss());
  d.panel.margin_top = 0;
  handle = d.show(root);
  draw(0ms, edge, 0);
  draw(delay, edge, halfway);
  draw(delay, edge, 1);
}
void frame(const ThemeTokens& t) {
  Scene s;
  WindowBorder border;
  auto area = border.paint(s, view, t);
  REQUIRE(area.w < view.w && s.nodes.back().corners->topLeft == t.radius);
  border.left = border.bottom = true;
  border.paint(s, view, t);
  REQUIRE(s.nodes.back().corners->topLeft == 0 && s.nodes.back().corners->topRight == t.radius);
  border.top = border.right = true;
  border.paint(s, view, t);
  REQUIRE(!s.nodes.back().shadowBlur);
  border.left = border.right = false;
  border.paint(s, view, t);
  REQUIRE(s.nodes.back().corners->max() == 0);
  border.bottom = border.top = false;
  border.right = true;
  border.paint(s, view, t);
  REQUIRE(s.nodes.back().corners->topLeft == t.radius && s.nodes.back().corners->bottomRight == 0);
  border.maximized = true;
  REQUIRE(border.paint(s, view, t).w == view.w);
  border.client = false;
  REQUIRE(border.paint(s, view, t).w == view.w);
  WindowChrome chrome;
  using Control = gpui::WindowControl;
  chrome.title = "Main";
  Control invoked{};
  chrome.action = [&](Control c) {
    invoked = c;
  };
  s.clear();
  chrome.paint(s, outer, view, t);
  REQUIRE(get(s, outer + 1).accessibleName == "Minimize" && chrome.bar.hit(view.w - 1, 1) == Control::close &&
          chrome.bar.hit(1, 1) == Control::caption);
  REQUIRE(!chrome.handle(move_event, outer, outer + 1) && !chrome.handle(click, outer, outer) &&
          !chrome.handle(click, outer, last));
  REQUIRE(chrome.handle(click, outer, outer + 2) && invoked == Control::maximize);
  Services labels;
  labels.translate = [](auto key) {
    return "!" + std::string(key);
  };
  REQUIRE(chrome.handle(click, outer, outer + 1) && invoked == Control::minimize);
  chrome.maximized = true;
  chrome.minimize = false;
  s.clear();
  chrome.paint(s, outer, view, t, &labels);
  REQUIRE(!chrome.handle(click, outer, outer + 1) && get(s, outer + 2).accessibleName == "!Restore");
  chrome.maximize = false;
  chrome.action = {};
  chrome.paint(s, outer, view, t);
  REQUIRE(!chrome.handle(click, outer, outer + 2) && chrome.handle(click, outer, outer + 3));
  chrome.fullscreen = true;
  s.clear();
  chrome.paint(s, outer, view, t);
  REQUIRE(s.nodes.size() == 1 && !chrome.handle(click, outer, outer + 3));
  chrome.controls = false;
  chrome.paint(s, outer, view, t);
  REQUIRE(!chrome.handle(click, outer, outer + 3));
  Positioner p;
  p.margin = inset;
  p.side = Placement::right;
  auto trigger = box;
  trigger.x = view.w - box.w;
  REQUIRE(p.resolve(trigger, view, box.w, box.h).right() <= trigger.x);
  p.work_area = Rect{0, 0, view.w * 2, view.h};
  REQUIRE(p.resolve(trigger, view, box.w, box.h).x == view.w);
  p.boundary = box;
  p.corner = Corner::bottom_right;
  auto constrained = p.resolve(trigger, view, limit, limit);
  REQUIRE(constrained.right() <= box.right() && constrained.x >= inset);
}
// base/tooltip.rs and hover_card.rs.
void tips(const ThemeTokens& t) {
  auto owner = std::make_shared<int>();
  Scene s;
  WindowRoot root;
  Tooltip tip{"Help", delay, delay};
  auto draw = [&] {
    s = Scene{};
    root.paint(s, view, t, tick);
  };
  tip.show(root, outer, owner, box);
  draw();
  REQUIRE(s.nodes.empty());
  tip.show(root, outer, owner, box);
  draw();
  REQUIRE(get(s, outer).text == "Help");
  tip.show(root, inner, owner, box);
  draw();
  REQUIRE(get(s, inner).id == inner);
  root.cancel_tooltip();
  tip.show(root, outer, owner, box);
  draw();
  REQUIRE(!s.nodes.empty());
  tip.enabled = false;
  tip.show(root, inner, owner, box);
  draw();
  REQUIRE(s.nodes.empty());
  root.tooltip(outer, owner, box, "Ignored");
  REQUIRE(!root.animating());
  tip.enabled = true;
  tip.show(root, 0, owner, box);
  root.tooltip(outer, owner, box, "");
  root.tooltip(outer, {}, box, "Help");
  REQUIRE(!root.animating());
  HoverCardPopup card;
  card.popup.content = body;
  card.delay = card.linger = delay;
  std::vector<bool> events;
  card.changed = [&](bool open) {
    events.push_back(open);
  };
  auto paint = [&](Time at) {
    s = Scene{};
    card.paint(s, inner, box, view, t, at);
  };
  REQUIRE(!card.handle(click, outer, inner, 0ms));
  paint(0ms);
  card.request(outer, owner, 0ms);
  REQUIRE(card.waiting());
  paint(tick);
  REQUIRE(!card.visible());
  card.leave(tick);
  paint(delay);
  REQUIRE(events.empty());
  card.request(outer, owner, 0ms);
  paint(delay);
  REQUIRE(card.visible() && get(s, child).parent == inner && events == std::vector<bool>{true});
  REQUIRE(card.handle(move_event, inner, inner, delay) && !card.waiting());
  REQUIRE(card.handle(move_event, 0, inner, delay) && card.waiting());
  card.leave(delay + tick);
  paint(delay * 2);
  REQUIRE(!card.visible() && events == std::vector<bool>{true, false});
  card.leave(delay);
  card.request(outer, owner, 0ms);
  REQUIRE(card.handle(move_event, outer, inner, tick));
  paint(delay);
  paint(delay + tick);
  REQUIRE(card.visible() && !card.handle(key(key_code::tab), outer, inner, delay));
  REQUIRE(card.handle(key(key_code::escape), outer, inner, delay));
  card.tap = true;
  card.request(outer, owner, 0ms);
  card.leave(delay);
  paint(delay);
  REQUIRE(!card.handle(move_event, outer, inner, 0ms) && card.handle(click, outer, inner, delay));
  paint(delay);
  REQUIRE(card.visible() && !card.handle(press, inner, inner, delay) && !card.handle(press, outer, inner, delay));
  REQUIRE(card.handle(click, outer, inner, delay) && !card.visible());
  REQUIRE(card.handle(click, outer, inner, delay) && card.handle(key(key_code::escape), 0, inner, delay));
  REQUIRE(card.handle(click, outer, inner, delay) && card.handle(press, 0, inner, delay));
  card.changed = {};
  REQUIRE(card.handle(click, outer, inner, delay));
  owner.reset();
  REQUIRE(!card.handle(click, outer, inner, delay));
  paint(delay);
  REQUIRE(!card.visible());
}
}  // namespace
void overlay_commands();
void overlay_notices();
void overlay_controls() {
  auto t = Theme{}.snapshot();
  panels(*t);
  entrance(*t);
  frame(*t);
  tips(*t);
  overlay_commands();
  overlay_notices();
}
