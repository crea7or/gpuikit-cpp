#include "branch_cases.h"
#include "../src/key_codes.h"
namespace {
using namespace cases;
constexpr auto halfway = 90ms, short_frame = 10ms;
using gpui::Scene;
using gpui::Role;
using composition_defaults::row;
constexpr Id group = 100, first = 10, second = 20, third = 30, other = 40;
constexpr Rect strip{0, 0, 300, 36};
constexpr float width = 100;
const Event click{Kind::activate}, move{Kind::move}, down{Kind::down}, cancel{Kind::cancel};
auto& node(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
Content child(Id id) {
  return [id](Scene& s, Rect b, const ThemeTokens& t) {
    s.add(Button{id, ""}.present(b, t));
  };
}
// GPUI Kit 1.1.0 base/link.rs, component/alert.rs, breadcrumb.rs, empty.rs and group_box.rs.
void messages(const ThemeTokens& t) {
  Scene s;
  std::string called;
  Link link;
  link.item = {first, "Docs", false, [&] {
                 called += "!";
               }};
  link.href = "local";
  link.open = [&](auto url) {
    called = url;
  };
  REQUIRE(!link.handle(move) && link.handle(click) && called == "local!");
  link.paint(s, box, t, true);
  REQUIRE(node(s, first).role == Role::link && node(s, first).underline);
  link.item.disabled = true;
  REQUIRE(link.handle(click) && called == "local!");
  link.paint(s, box, t);
  REQUIRE(s.nodes.back().ariaDisabled);
  link.item.disabled = false;
  link.open = {};
  link.item.clicked = {};
  REQUIRE(link.handle(click));
  link.href.clear();
  link.open = [](auto) {
    throw std::logic_error("empty href");
  };
  REQUIRE(link.handle(click));
  Breadcrumb path;
  path.paint(s, group, strip, t, "Location");
  path.items = {{first, "Top"}, {second, "Folder", true}};
  s.clear();
  path.paint(s, group, strip, t, "Location", true);
  REQUIRE(node(s, first).bounds.x > node(s, second).bounds.x && node(s, second).ariaDisabled &&
          node(s, first).parent == group);
  REQUIRE(path.handle(click, first) && !path.handle(click, second) && !path.handle(move, first) &&
          !path.handle(click, other));
  REQUIRE(GroupBox::parse("FILL") == GroupBoxVariant::fill && GroupBox::parse("OutLine") == GroupBoxVariant::outline &&
          GroupBox::parse("other") == GroupBoxVariant::normal);
  GroupBox frame{"Section", GroupBoxVariant::outline, child(first)};
  s.clear();
  frame.paint(s, group, view, t);
  REQUIRE(node(s, first).parent == group && node(s, first).bounds.y == row && node(s, group).borderWidth > 0);
  frame.title.clear();
  frame.variant = GroupBoxVariant::fill;
  s.clear();
  frame.paint(s, group, view, t);
  REQUIRE(node(s, first).bounds.y == 0 && node(s, group).fillOpacity == 1);
  Empty empty;
  empty.paint(s, other, view, t);
  empty.media = child(first);
  empty.actions = child(second);
  s.clear();
  empty.paint(s, group, view, t);
  REQUIRE(node(s, first).bounds.w == empty.media_width && node(s, second).bounds.y > node(s, first).bounds.bottom());
  Alert notice;
  notice.paint(s, other, box, t);
  REQUIRE(!notice.handle(click, group, group + 1));
  notice.variant = AlertVariant::error;
  notice.title = "Failed";
  notice.closed = [&] {
    called = "close";
  };
  s.clear();
  notice.paint(s, group, view, t);
  REQUIRE(node(s, group).borderColor == t.danger && node(s, group + 1).tabStop &&
          node(s, group + 1).accessibleName == "Close");
  REQUIRE(!notice.handle(move, group, group + 1) && !notice.handle(click, group, group) &&
          notice.handle(click, group, group + 1) && called == "close");
}
// component/accordion.rs and collapsible.rs. Closing removes stops before unmounting.
void reveal(ThemeTokens t) {
  Scene s;
  Accordion a;
  a.items = {{{first, "One"}, first + 1, child(first + 2)},
             {{second, "Two"}, second + 1, child(second + 2)},
             {{third, "Locked", true}, third + 1, {}}};
  REQUIRE(!a.animating() && !a.handle(move, first) && !a.handle(click, third) && !a.handle(click, other));
  REQUIRE(a.handle(click, first) && a.animating());
  a.bordered = true;
  REQUIRE(a.paint(s, view, t, 100ms, first) == row * 3 + row / 2);
  REQUIRE(node(s, first).expanded == true && node(s, first).borderWidth == 2 && node(s, second).bounds.y > row &&
          !node(s, third).tabStop);
  Id last = 0;
  a.changed = [&](Id id, bool open) {
    last = open ? id : 0;
  };
  REQUIRE(a.handle(click, second) && last == second && !a.items.front().open);
  s.clear();
  a.paint(s, view, t, short_frame);
  REQUIRE(!node(s, first + 2).tabStop);
  t.reduced_motion = true;
  s.clear();
  a.paint(s, view, t, 0ms);
  REQUIRE(s.nodes.size() == 5 && !a.animating());
  a.multiple = true;
  a.bordered = false;
  REQUIRE(a.handle(click, first) && a.items.back().open == false && a.items.at(1).open);
  REQUIRE(a.handle(click, first) && !last);
  s = Scene{};
  a.paint(s, view, t, 0ms, second + 2);
  REQUIRE(a.handle(click, second));
  s = Scene{};
  a.paint(s, view, t, 0ms, second + 2);
  REQUIRE(s.focusIntent && s.focusIntent->id == second);
  a.paint(s, view, t, 0ms, second);
  a.items.erase(a.items.begin() + 1);
  s = Scene{};
  a.paint(s, view, t, 0ms, second);
  REQUIRE(s.focusIntent && s.focusIntent->id == first);
  a.paint(s, view, t, 0ms, first);
  a.disabled = true;
  s = Scene{};
  a.paint(s, view, t, 0ms, first);
  REQUIRE(s.focusIntent && s.focusIntent->id == 0);
  REQUIRE(!a.handle(click, second));
}
// component/description_list.rs and form/tests.rs.
void layout(const ThemeTokens& t) {
  Scene s;
  DescriptionList d;
  d.columns = 2;
  d.bordered = true;
  d.items = {{"A", "", 1, false, child(first)}, {"B", "B"}, {"Full", "", 3, false, child(second)}, {"", "", 1, true}};
  REQUIRE(d.paint(s, view, t) == row * 2 + 1);
  REQUIRE(node(s, first).bounds.w == view.w / 2 - d.label_width && node(s, second).bounds.y == row &&
          node(s, second).bounds.right() == view.w);
  d.vertical = true;
  d.bordered = false;
  d.columns = 0;
  s.clear();
  REQUIRE(d.paint(s, view, t) == row * 6 + 1 && node(s, first).bounds.y == row);
  Form form;
  form.columns = 2;
  form.fields = {{first, "Title", child(first), "hint", "bad", false, true, true},
                 {second, "", child(second)},
                 {third, "hidden", child(third), "", "", true}};
  form.indent = false;
  form.footer = child(other);
  s.clear();
  auto height = form.paint(s, view, t);
  REQUIRE(node(s, first).help == "bad" && !node(s, first).tabStop && node(s, first).accessibleName == "Title");
  REQUIRE(node(s, second).bounds.x == view.w / 2 && node(s, other).bounds.right() == view.w &&
          height == node(s, other).bounds.bottom());
  REQUIRE(std::ranges::none_of(s.nodes, [](auto& n) {
    return n.id == third || n.text == "hint";
  }));
  form.vertical = true;
  form.indent = true;
  form.footer = {};
  form.fields.front().error.clear();
  s.clear();
  REQUIRE(form.paint(s, view, t) == row * 2 + t.font_size + t.spacing && node(s, first).help == "hint");
}
// base/nav_stack.rs. Forward history survives pop, and a push replaces it.
void history(ThemeTokens t) {
  NavStack stack;
  Scene s;
  REQUIRE(!stack.depth() && !stack.current() && !stack.pop() && !stack.forward() && !stack.pop_to_root());
  stack.paint(s, view, t, 0ms);
  stack.replace({first, child(first)});
  stack.paint(s, view, t, 0ms);
  REQUIRE(s.focusIntent->id == first && stack.depth() == 1);
  s = Scene{};
  stack.paint(s, view, t, 0ms, first);
  NavEvent last{};
  stack.changed = [&](NavEvent e) {
    last = e;
  };
  stack.push({second, child(second)});
  s = Scene{};
  stack.paint(s, view, t, halfway);
  REQUIRE(stack.animating() && !node(s, first).tabStop && node(s, second).bounds.x == view.w / 2);
  REQUIRE(stack.pop() && stack.animating());
  s = Scene{};
  stack.paint(s, view, t, short_frame);
  REQUIRE(node(s, first).bounds.x < 0 && s.focusIntent->id == first);
  REQUIRE(stack.forward() && last == NavEvent::forwarded);
  t.reduced_motion = true;
  s = Scene{};
  stack.paint(s, view, t, 0ms);
  REQUIRE(!stack.animating() && s.nodes.size() == 1);
  stack.replace({second, child(second)});
  REQUIRE(!stack.animating() && last == NavEvent::replaced);
  stack.push({third, child(third)}, false);
  REQUIRE(stack.pop_to_root() && stack.depth() == 1 && stack.current() == first);
  stack.push({other, {}}, false);
  REQUIRE(!stack.forward() && stack.depth() == 2);
  s = Scene{};
  stack.paint(s, view, t, 1ms);
  REQUIRE(s.nodes.empty());
  stack.clear();
  REQUIRE(!stack.depth() && last == NavEvent::cleared);
  constexpr size_t capacity = 1000;
  for (Id i = 1; i <= capacity + 1; ++i)
    stack.push({i, {}}, false);
  REQUIRE(stack.depth() == capacity && stack.pop_to_root(false) && stack.current() == 2);
  REQUIRE(stack.forward(false) && stack.current() == 3);
}
// base/toolbar.rs and tabs.rs. Skip disabled items, wrap and restore removed focus.
void commands(const ThemeTokens& t) {
  Scene s;
  Toolbar bar;
  bar.items = {{first, "First"}, {second, "Skip", true}, {third, "Last"}};
  bar.paint(s, group, strip, t, "Tools");
  REQUIRE(node(s, first).tabStop && !node(s, third).tabStop);
  REQUIRE(!bar.handle(key(key_code::right, true), first) && !bar.handle(key(key_code::left), second) &&
          !bar.handle(key(key_code::up), other));
  REQUIRE(bar.handle(key(key_code::left), first) && bar.cursor.active == third);
  bar.paint(s, group, strip, t, "Tools", first);
  REQUIRE(s.focusIntent->id == third);
  REQUIRE(bar.handle(key(key_code::right), third, true) && bar.cursor.active == first);
  REQUIRE(bar.handle(key(key_code::end), first) && bar.cursor.active == third &&
          bar.handle(key(key_code::home), third));
  bar.vertical = true;
  REQUIRE(bar.handle(key(key_code::up), first) && bar.cursor.active == third && bar.handle(key(key_code::down), third));
  REQUIRE(bar.handle(click, first) && !bar.handle(key(key_code::left), first));
  bar.disabled = true;
  s.clear();
  bar.paint(s, group, view, t, "Tools");
  REQUIRE(!bar.handle(click, first) && !node(s, first).tabStop);
  StatusBar status;
  int count = 0;
  status.left = {{first, "Ready"}};
  status.right = {{second, "Options", false, [&] {
                     ++count;
                   }}};
  s.clear();
  status.paint(s, group, strip, t, "Status");
  REQUIRE(!node(s, first).tabStop && node(s, second).bounds.right() == strip.w && status.handle(click, second) &&
          count == 1);
  REQUIRE(status.handle(click, first) && !status.handle(click, other));
  status.paint(s, group, strip, t, "Status", true);
}
// component/tab/tab_bar.rs. Preserve manual scroll, select via overflow and reorder in logical order.
void tabs(const ThemeTokens& t) {
  TabBar bar;
  Scene s;
  Id selected = 0;
  bar.items = {{first,
                "One",
                false,
                [&] {
                  selected = first;
                }},
               {second, "Two", true},
               {third, "Three"}};
  for (auto& i : bar.items)
    i.extent = width;
  bar.selected = first;
  bar.paint(s, group, box, t, "Tabs", first);
  REQUIRE(bar.overflow == std::vector<Id>{second, third} && node(s, first).setSize == 3);
  REQUIRE(bar.handle({Kind::wheel, 0, -1}, first));
  auto before = bar.offset;
  s.clear();
  bar.paint(s, group, box, t, "Tabs", first);
  REQUIRE(bar.offset == before);
  REQUIRE(bar.handle(key(key_code::right), first));
  s = Scene{};
  bar.paint(s, group, box, t, "Tabs", first);
  REQUIRE(s.focusIntent->id == third && bar.offset == width * 2 && bar.selected == first);
  bar.paint_overflow(s, other, box, view, t);
  REQUIRE(bar.handle(click, other));
  bar.paint_overflow(s, other, box, view, t);
  REQUIRE(s.nodes.back().role == Role::menuItem && bar.handle(click, other + 1) && selected == first);
  bar.changed = [&](Id id) {
    selected = id;
  };
  REQUIRE(bar.handle(click, third) && selected == third);
  s = Scene{};
  bar.paint(s, group, strip, t, "Tabs", third, true);
  REQUIRE(bar.offset == 0 && bar.overflow.empty() && node(s, first).bounds.x > node(s, third).bounds.x);
  bar.paint_overflow(s, other, box, view, t);
  REQUIRE(!bar.handle(click, second) && !bar.handle(click, other + 1) && !bar.handle(move, first));
  bar.items.pop_back();
  s = Scene{};
  bar.paint(s, group, strip, t, "Tabs", third);
  REQUIRE(s.focusIntent->id == first && bar.selected == first);
  bar.items.clear();
  s = Scene{};
  bar.paint(s, group, box, t, "Tabs", first);
  REQUIRE(!bar.cursor.active && s.focusIntent->id == 0);
  bar.items = {{first, "A"}, {second, "B"}, {third, "C"}};
  bar.flex = true;
  bar.tab_stop = false;
  for (auto variant :
       {TabVariant::outline, TabVariant::pill, TabVariant::segmented, TabVariant::underline, TabVariant::folder}) {
    bar.variant = variant;
    bar.selected = second;
    s = Scene{};
    bar.paint(s, group, strip, t, "Tabs");
    REQUIRE(node(s, first).bounds.w == width && !node(s, first).tabStop && node(s, second).selected == true);
  }
  Event right{Kind::mouse_press};
  right.code = static_cast<unsigned>(gpui::MouseButton::right);
  REQUIRE(!bar.handle(right, first));
  bar.context_menu = bar.changed;
  REQUIRE(bar.handle(right, first) && selected == first);
  REQUIRE(!bar.reorder(first, first, false) && !bar.reorder(other, first, true) && !bar.reorder(first, other, true) &&
          !bar.reorder(first, second, false));
  REQUIRE(bar.reorder(third, first, false) && bar.items.front().id == third);
  size_t drop = 0;
  bar.reordered = [&](Id, size_t index) {
    drop = index;
  };
  REQUIRE(bar.handle(down, third) && bar.handle({Kind::up, strip.w}, second) && drop == 2);
  REQUIRE(bar.handle(down, second) && !bar.handle({Kind::up}, other));
  bar.vertical = true;
  bar.flex = false;
  bar.max_width = width;
  bar.paint(s, group, box, t, "Tabs");
  bar.paint_overflow(s, other, box, view, t);
  REQUIRE(bar.handle(click, other) && bar.handle(cancel, other) && !bar.menu_open);
  REQUIRE(bar.handle(click, other) && bar.handle(click, first) && !bar.menu_open);
  REQUIRE(bar.handle({Kind::horizontal_wheel, -1}, group) || bar.offset == bar.limit);
}
}  // namespace
void composition_fields();
void composition_controls() {
  auto t = Theme{}.snapshot();
  messages(*t);
  reveal(*t);
  layout(*t);
  history(*t);
  commands(*t);
  tabs(*t);
  composition_fields();
}
