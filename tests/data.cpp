#include "branch_cases.h"
#include "../src/key_codes.h"
namespace {
using namespace cases;
using gpui::Scene;
constexpr Id base = 100, a = 10, b = 20, c = 30, d = 40;
constexpr float unit = 36, edge = 80;
const Event click{Kind::activate};
auto& node(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
// gpui-base auto_scroll.rs, index_path.rs, virtual_list.rs and overscroll.rs.
void surfaces(const ThemeTokens& t) {
  REQUIRE(IndexPath{1, 2, 3}.element_id() == "index-path(1,2,3)");
  AutoScroll auto_scroll;
  auto_scroll.update(view.h / 2, view);
  REQUIRE(!auto_scroll.delta);
  auto_scroll.update(-edge, view);
  auto speed = auto_scroll.delta;
  auto_scroll.update(view.h + edge, view);
  REQUIRE(speed == -64 && auto_scroll.delta == -speed);
  auto_scroll.stop();
  REQUIRE(!auto_scroll.delta);
  ScrollSurface surface;
  Scene s;
  surface.paint(
      s,
      base,
      box,
      view,
      t,
      [](Scene& scene, Rect area, const ThemeTokens& theme) {
        scene.add(Button{a, "a"}.present(area, theme));
      },
      true);
  REQUIRE(node(s, a).clip == box && node(s, base + 1).bounds.x == box.x);
  surface.reveal({unit, unit, unit, unit});
  REQUIRE(surface.y.offset() == 42);
  REQUIRE(surface.handle({Kind::wheel, 0, 1}, base, a, box));
  REQUIRE(surface.handle({Kind::down, 1, 1}, base, base, box));
  REQUIRE(surface.handle({Kind::move, unit, 1}, base, a, box));
  REQUIRE(!surface.handle(click, base, a, box));
  REQUIRE(surface.handle({Kind::up}, base, a, box) && !surface.x.dragging());
  REQUIRE(!surface.handle(click, base, a, box));
  surface.bounce = true;
  REQUIRE(surface.wheel(0, view.h, true).y == 0 && surface.advance(10ms));
  REQUIRE(surface.wheel(0, -1, true).y == 0 && surface.y.offset() < surface.y.limit());
  REQUIRE(!surface.advance(1s));
  surface.reduced_motion = true;
  REQUIRE(surface.wheel(0, view.h, true).y > 0);
  surface.horizontal_only = true;
  surface.resize(view, box);
  REQUIRE(surface.wheel(0, view.w).y > 0);
  surface.paint(s, base, view, box, t, [](auto&, auto, auto&) {});
  ScrollSurface vertical;
  vertical.paint(s, base, box, view, t, [](auto&, auto, auto&) {});
  REQUIRE(!vertical.handle({Kind::down}, base, a, box));
  REQUIRE(vertical.handle({Kind::down, 1, 1}, base, base + 1, box));
  REQUIRE(vertical.handle({Kind::move, 1, box.h}, base, base + 1, box) && vertical.y.offset() == vertical.y.limit());
  REQUIRE(vertical.handle({Kind::cancel}, base, a, box));
  Event precise{Kind::wheel};
  precise.scroll = Event::Scroll{0, 0, 0, -1, true};
  REQUIRE(!vertical.handle(precise, base, a, box));
  precise.scroll->dx = -1;
  REQUIRE(vertical.handle(precise, base, a, box) && vertical.x.offset() == 1);
  vertical.bounce = true;
  vertical.resize(box, view);
  REQUIRE(!vertical.handle(precise, base, a, view));
  vertical.reduced_motion = true;
  REQUIRE(!vertical.advance(1ms));
  vertical.horizontal_only = true;
  REQUIRE(vertical.wheel(1, 1).x == 1);
  ScrollSurface reveal;
  reveal.reveal_focus = a;
  reveal.bounce = true;
  Scene focus;
  reveal.paint(focus, base, box, view, t, [](Scene& scene, Rect area, auto& theme) {
    Rect r{area.right() - unit, area.bottom() - box.h, unit, box.h};
    auto n = Button{a, "Last"}.present(r, theme);
    n.clip = r;
    scene.add(std::move(n));
  });
  REQUIRE(node(focus, a).bounds.right() == box.right() && node(focus, a).clip->bottom() == box.bottom() &&
          !reveal.reveal_focus);
  REQUIRE(reveal.wheel(0, unit, true).y == 0 && reveal.stretch > 0);
  REQUIRE(reveal.wheel(0, -1, true).y == 0 && reveal.y.offset() == reveal.y.limit());
  REQUIRE(reveal.wheel(0, -unit, true).y == 0 && reveal.stretch == 0 && reveal.y.offset() < reveal.y.limit());
  VirtualList list;
  REQUIRE(list.visible() == VisibleRange{} && !list.reveal(a));
  constexpr double small = 10, medium = 20, large = 30, tall = 40;
  std::vector<Row> rows{{a, small}, {b, large}, {c, medium}, {d, tall}};
  fails([&] {
    list.reset(rows, -1);
  });
  fails([&] {
    list.reset(rows, 0, 0);
  });
  fails([&] {
    list.reset(std::vector<Row>{{a, 1}, {a, 1}});
  });
  fails([&] {
    list.reset(std::vector<Row>{{0, 1}});
  });
  fails([&] {
    list.reset(std::vector<Row>{{a, inf}});
  });
  fails([&] {
    list.reset(std::vector<Row>{{a, 0}});
  });
  fails([&] {
    list.reset(rows, inf);
  });
  fails([&] {
    list.reset(rows, 1, inf);
  });
  list.reset(rows, 2);
  REQUIRE(list.reveal(d));
  list.resize(box.h);
  REQUIRE(list.visible() == VisibleRange{3, 4} && list.offset() == 76);
  REQUIRE(list.wheel(-view.h) < 0 && list.visible() == VisibleRange{0, 3});
  list.wheel(box.h);
  REQUIRE(list.visible() == VisibleRange{1, 4});
  rows.front().height = unit;
  fails([&] {
    list.reset(rows, inf);
  });
  fails([&] {
    list.reset(rows, 1, inf);
  });
  list.reset(rows, 2);
  REQUIRE(list.start(1) == -18);
  list.reveal(a);
  REQUIRE(!list.offset());
  Scene horizontal;
  list.paint(
      horizontal,
      box,
      t,
      [](auto& scene, Id id, Rect r, auto& theme) {
        scene.add(Button{id, ""}.present(r, theme));
      },
      true,
      true);
  REQUIRE(node(horizontal, a).bounds.right() == box.right());
  constexpr double fractional = 1.26, snapped = 1.5;
  list.reset(std::vector<Row>{{a, fractional}}, 0, 2);
  REQUIRE(list.length(0) == snapped);
}
std::vector<ListSection> sections() {
  return {{"", {}}, {"Fruit", {{a, "Apple"}, {b, "Berry", true}}, "End"}, {"Other", {{c, "Citrus"}, {d, "Date"}}}};
}
// gpui-component list/list.rs, list/cache.rs and list/list_item.rs.
void lists(const ThemeTokens& t) {
  List list;
  list.multiple = true;
  list.hold_height = true;
  fails([&] {
    list.reset({{"", {{a, ""}, {a, ""}}}});
  });
  list.reset(sections());
  Scene s;
  list.paint(s, base, view, t, base);
  REQUIRE(node(s, b).ariaDisabled && node(s, c).setPosition == 3 && node(s, d).setSize == 4);
  REQUIRE(list.path(c) == IndexPath{2, 0, 0} && list.cursor() == a);
  REQUIRE(!list.handle(click, b) && !list.reveal(base));
  int changes = 0;
  Id accepted{}, context{};
  list.changed = [&](auto) {
    ++changes;
  };
  list.confirmed = [&](Id id) {
    accepted = id;
  };
  list.context = [&](Id id) {
    context = id;
  };
  REQUIRE(list.handle(click, a) && !accepted);
  REQUIRE(list.handle(click, a) && changes == 1);
  REQUIRE(list.handle(key(key_code::down, false, true), base) && list.selected() == std::vector<Id>{a, c});
  REQUIRE(list.handle(key(key_code::space), base) && list.selected() == std::vector<Id>{a});
  REQUIRE(list.handle(key('A', true), base) && list.selected().size() == 3);
  Event dbl{Kind::mouse_double};
  dbl.shift = true;
  REQUIRE(list.handle(dbl, d) && accepted == d && list.selected() == std::vector<Id>{d});
  REQUIRE(list.handle(key(key_code::home), base) && !list.handle(key(key_code::up), base));
  REQUIRE(list.handle(key(key_code::end), base) && !list.handle(key(key_code::down), base));
  REQUIRE(list.handle(key(key_code::up), base) && list.cursor() == c);
  constexpr unsigned f10 = 121;
  REQUIRE(list.handle(key(f10, false, true), base) && context == c);
  Event right{Kind::down};
  right.code = unsigned(gpui::MouseButton::right);
  REQUIRE(!list.handle(right, b) && list.handle(right, a) && context == a);
  right.kind = Kind::up;
  REQUIRE(!list.handle(right, a));
  REQUIRE(!list.handle({Kind::down}, a) && !list.handle(key('Q'), a));
  list.filter("APP");
  REQUIRE(list.matched_count() == 1 && list.cursor() == a && list.selected().front() == d);
  list.filter("gone");
  list.paint(s, base, view, t);
  REQUIRE(s.nodes.back().text == "No results");
  list.loading = true;
  list.paint(s, base, box, t);
  REQUIRE(!list.handle(click, a) && s.nodes.back().text == "Loading...");
  list.loading = false;
  list.scrollbar_id = base + 1;
  list.filter("");
  list.paint(s, base, box, t);
  REQUIRE(list.handle({Kind::wheel, 0, -1}, base) && list.handle(key(key_code::end), base));
  Event scroll_event{Kind::wheel};
  scroll_event.scroll = Event::Scroll{0, 0, 0, -1, true};
  REQUIRE(!list.handle(scroll_event, base));
  REQUIRE(list.handle({Kind::down, 1, box.h - 1}, base + 1));
  REQUIRE(list.handle({Kind::move, 1, 1}, base + 1));
  REQUIRE(list.handle({Kind::cancel}, base + 1));
  constexpr unsigned page_up = 33, page_down = 34;
  REQUIRE(list.handle(key(page_up), base) && list.cursor() == c);
  REQUIRE(list.handle(key(page_down), base) && list.cursor() == d);
  list.reset({{"", {{a, "A"}}}});
  REQUIRE(list.selected().empty());
  list.paint(s, base, box, t);
  REQUIRE(list.handle({Kind::wheel, 0, 1}, base));
  List special;
  constexpr Id maximum = std::numeric_limits<Id>::max();
  fails([&] {
    special.reset({{"", {{0, "invalid"}}}});
  });
  fails([&] {
    special.reset({{"", {{a, "invalid", false, 0}}}});
  });
  fails([&] {
    special.reset({{"", {{a, "invalid", false, inf}}}});
  });
  special.hold_height = true;
  special.scrollbar_id = base + 1;
  special.rtl = true;
  special.reset({{"group", {{maximum, "First"}, {c, "Last"}}}});
  special.filter("");
  special.will_change = [](auto& ids) {
    return !ids.empty();
  };
  REQUIRE(special.handle(click, maximum));
  special.reset({{"", {{maximum, "First", true}, {c, "Last", false, unit, [](auto& scene, auto r, auto& theme) {
                                                    scene.add(Button{d, "Nested"}.present(r, theme));
                                                  }}}}});
  REQUIRE(special.selected().empty() && special.cursor() == c);
  special.disabled = true;
  Scene nested;
  special.paint(nested, base, view, t);
  REQUIRE(!node(nested, d).hitTest && !special.handle(click, c));
  special.disabled = false;
  special.paint(s, base, box, t);
  REQUIRE(s.nodes.back().bounds.x == box.x);
  REQUIRE(special.handle({Kind::down, 1, 1}, base + 1) && special.handle({Kind::up}, base + 1));
  REQUIRE(!special.handle(click, base));
  right.kind = Kind::down;
  REQUIRE(!special.handle(right, base) && special.handle(right, c));
  Scene active;
  special.paint(active, base, view, t);
  REQUIRE(node(active, d).hitTest && node(active, c).color == t.selection);
  auto held = key(key_code::enter);
  held.repeat = true;
  REQUIRE(!special.handle(held, base));
  list.reset(sections());
  list.paint(s, base, view, t);
  REQUIRE(list.handle(key(page_down), base) && list.cursor() == d);
  REQUIRE(list.handle(key(key_code::up), base) && list.cursor() == c);
  REQUIRE(!list.handle(key('Q', true), base));
  REQUIRE(list.handle(dbl, c));
  auto owner = std::make_unique<List>();
  owner->reset(sections());
  owner->changed = [&](auto) {
    owner.reset();
  };
  owner->confirmed = [&](Id id) {
    accepted = id;
  };
  REQUIRE(owner->handle(click, c) && !owner && accepted == c);
}
// gpui-base select.rs and gpui-component combobox.rs.
void pickers(const ThemeTokens& t) {
  Select select;
  select.reset({{a, "A"}, {b, "B"}, {c, "C"}});
  REQUIRE(select.handle(key(key_code::up)));
  Scene s;
  select.paint(s, base, {0, unit, edge, unit}, {0, 0, edge, unit * 3}, t);
  REQUIRE(s.nodes.size() == 3 && s.nodes.back().clip->h == unit &&
          s.nodes.back().bounds.bottom() > s.nodes.back().clip->bottom());
  REQUIRE(select.handle(key(key_code::space), base) && !select.expanded());
  REQUIRE(select.handle(key(key_code::space), base));
  auto sys = gpui::windows_text();
  Combobox combo(*sys);
  combo.reset(sections());
  auto draw = [&] {
    Scene scene;
    combo.paint(scene, base, box, view, t, base + 1);
    return scene;
  };
  combo.disabled = true;
  REQUIRE(!combo.open() && !combo.handle(click, base, base));
  combo.disabled = false;
  REQUIRE(!combo.dismiss() && !combo.handle(click, base, d));
  REQUIRE(combo.handle(key(key_code::enter), base, base) && !combo.open());
  auto repeat = key(key_code::enter);
  repeat.repeat = true;
  REQUIRE(!combo.handle(repeat, base, base + 1));
  auto popup = draw();
  REQUIRE(node(popup, a).clip && node(popup, base + 1).deferredPaint);
  REQUIRE(combo.handle({Kind::replace_text, 0, 0, "cit"}, base, base + 1));
  REQUIRE(combo.query() == "cit" && combo.matched_count() == 1);
  combo.will_change = [](auto&) {
    return false;
  };
  REQUIRE(!combo.handle(click, base, c) && combo.expanded());
  combo.will_change = {};
  REQUIRE(combo.handle(key(key_code::enter), base, base + 1) && !combo.expanded());
  REQUIRE(combo.selected() == std::vector<Id>{c});
  REQUIRE(draw().nodes.front().text == "Citrus");
  combo.multiple = true;
  int changes = 0;
  combo.changed = [&](auto) {
    ++changes;
  };
  std::vector<Id> ids{a, a, b, c, base};
  combo.set_selected(ids);
  REQUIRE(combo.selected().size() == 2 && !changes);
  REQUIRE(combo.handle(click, base, base));
  draw();
  REQUIRE(combo.handle(click, base, c) && combo.expanded() && combo.selected() == std::vector<Id>{a});
  combo.set_query("date");
  REQUIRE(combo.handle(key(key_code::enter), base, base + 1));
  REQUIRE(combo.selected() == std::vector<Id>{a, d} && changes == 2);
  REQUIRE(combo.handle(key(key_code::escape), base, base + 1) && !combo.expanded());
  combo.set_query("");
  REQUIRE(combo.open());
  REQUIRE(!combo.handle({Kind::down}, base, base));
  REQUIRE(combo.handle({Kind::down}, base, base - 1) && !combo.expanded());
  combo.set_selected({});
  REQUIRE(combo.selected().empty());
  REQUIRE(combo.handle(key(key_code::up), base, base));
  REQUIRE(combo.handle(click, base, base) && !combo.expanded());
  REQUIRE(!combo.handle(key('Q'), base, base) && !combo.handle(repeat, base, base));
  REQUIRE(combo.handle(key(key_code::down), base, base));
  Scene tiny;
  combo.paint(tiny, base, box, box, t);
  REQUIRE(tiny.nodes.size() == 1);
  combo.paint(tiny, base, box, {0, 0, edge, box.h * 2}, t);
  combo.paint(tiny, base, box, view, t);
  REQUIRE(!combo.handle({Kind::down}, base, base + 2));
  REQUIRE(!combo.handle({Kind::down}, base, a));
  REQUIRE(combo.handle({Kind::down}, base, base + 1));
  REQUIRE(!combo.handle({Kind::leave}, base, base + 1));
  REQUIRE(combo.handle(key(key_code::down), base, base + 1) && combo.cursor() == c);
  REQUIRE(combo.handle(key(key_code::up), base, base + 1) && combo.cursor() == a);
  REQUIRE(!combo.handle({Kind::wheel, 0, 1}, base, base + 1));
  REQUIRE(combo.handle({Kind::down}, base, 0) && !combo.expanded());
  combo.disabled = true;
  REQUIRE(!combo.SearchableList::handle(click, base, base));
}
}  // namespace
void data_views();
void data_controls() {
  auto t = Theme{}.snapshot();
  surfaces(*t);
  lists(*t);
  pickers(*t);
  data_views();
}
