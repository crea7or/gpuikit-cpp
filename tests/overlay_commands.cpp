#include "branch_cases.h"
#include "../src/key_codes.h"
namespace {
using namespace cases;
using gpui::Scene;
using gpui::Role;
constexpr Id base = 100, trigger = 11, other = 22, context = 33;
constexpr unsigned first = 1, last = 2, locked = 3, f10 = 121;
constexpr Rect edge{550, 0, 50, 30}, small{0, 0, 360, 140};
const Event click{Kind::activate}, move_event{Kind::move}, down{Kind::down}, cancel{Kind::cancel};
auto& find_node(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
// component/menu/{context_menu,dropdown_menu,popup_menu}.rs. Drawn and native commands share ownership.
void menus(const ThemeTokens& t) {
  PopupMenu popup;
  Scene s;
  auto token = std::make_shared<int>();
  REQUIRE(!popup.open(box, trigger) && !popup.dismiss() && !popup.handle(click, base) &&
          !popup.context(move_event, trigger, box) && !popup.dropdown(move_event, trigger, box));
  unsigned invoked = 0;
  auto run = [&](unsigned id) {
    invoked = id;
  };
  auto& menu = popup.menu;
  menu.add({first, "Open"}, token, run);
  menu.add(gpui::MenuItem::separator(), token, run);
  menu.add({locked, "Locked", false}, token, run);
  menu.add(gpui::MenuItem::submenu("More", {{last, "Archive", true, true}, {locked, "Locked", false}}), token, run);
  popup.styles[locked] = {"", "", "", true};
  popup.styles[first] = {"Ctrl+O", "Open file", "+", true};
  auto draw = [&](Rect viewport = view) {
    s = Scene{};
    popup.paint(s, base, viewport, t);
  };
  Event left{Kind::mouse_press};
  left.code = static_cast<unsigned>(gpui::MouseButton::left);
  REQUIRE(!popup.context(left, trigger, box) && !popup.context(key(f10), trigger, box) &&
          !popup.context(key(key_code::up, false, true), trigger, box));
  auto held = key(key_code::down);
  held.repeat = true;
  REQUIRE(!popup.dropdown(held, trigger, box) && !popup.dropdown(key(key_code::up), trigger, box));
  REQUIRE(popup.context(key(f10, false, true), trigger, edge));
  draw();
  REQUIRE(s.focusIntent->id == base + 1 && find_node(s, base + 1).foreground == t.danger &&
          find_node(s, base + 1).accessibleName == "Open file");
  REQUIRE(find_node(s, base + 1).accelerator == "Ctrl+O" && find_node(s, base + 2).role == Role::label &&
          find_node(s, base + 3).ariaDisabled);
  REQUIRE(!popup.handle(down, base + 1) && popup.expanded() && find_node(s, base + 3).foreground == t.disabled);
  REQUIRE(!popup.handle(move_event, base + 3) && !popup.handle(click, base + 2) &&
          !popup.handle(key(key_code::right), 0));
  REQUIRE(popup.handle(key(key_code::down), 0));
  draw();
  REQUIRE(s.focusIntent->id == base + 4);
  REQUIRE(popup.handle(key(key_code::right), 0));
  draw();
  REQUIRE(find_node(s, base + 4).expanded == true &&
          find_node(s, base + 5).bounds.right() <= find_node(s, base).bounds.x);
  REQUIRE(!popup.handle(move_event, base + 4) && popup.handle(key(key_code::left), 0));
  REQUIRE(popup.handle(key(key_code::end), 0) && popup.handle(key(key_code::up), 0) &&
          popup.handle(key(key_code::home), 0));
  Event repeat = key(key_code::enter);
  repeat.repeat = true;
  REQUIRE(popup.handle(repeat, 0) && !invoked && !popup.handle(key(key_code::tab), 0));
  REQUIRE(popup.handle(key(key_code::enter), 0) && invoked == first && !popup.expanded());
  draw();
  REQUIRE(s.focusIntent->id == trigger);
  Event right{Kind::mouse_press};
  right.code = static_cast<unsigned>(gpui::MouseButton::right);
  REQUIRE(popup.context(right, trigger, edge));
  draw();
  REQUIRE(popup.handle(move_event, base + 1) && popup.handle(move_event, base + 4));
  draw();
  REQUIRE(popup.handle(click, base + 6) && invoked == last);
  REQUIRE(popup.dropdown(click, trigger, box) && popup.dropdown(click, trigger, box) && !popup.expanded());
  REQUIRE(popup.dropdown(key(key_code::down), trigger, box));
  draw(box);
  REQUIRE(popup.handle({Kind::wheel, 0, -1}, base + 1) && popup.handle({Kind::wheel, 0, 1}, 0));
  draw(box);
  REQUIRE(popup.handle(down, 0) && !popup.expanded());
  popup.rtl = true;
  popup.occlude = false;
  REQUIRE(popup.context(key(f10, false, true), trigger, box));
  draw();
  REQUIRE(!popup.handle(down, 0) && !popup.expanded());
  REQUIRE(popup.open(box, trigger) && popup.handle(key(key_code::end), 0) && popup.handle(key(key_code::left), 0));
  draw();
  REQUIRE(popup.handle(key(key_code::right), 0) && popup.handle(key(key_code::escape), 0));
  REQUIRE(popup.open(box, trigger) && popup.handle(cancel, 0));
  AppMenuBar bar;
  bar.items = {{{trigger, "File"}, menu}, {{other, "Edit"}, menu}, {{context, "Off", true}, menu}};
  bar.items.front().trigger.extent = box.w;
  s.clear();
  bar.paint(s, base, box, view, t);
  REQUIRE(!bar.handle(move_event, trigger, context) && !bar.handle(click, context, context) &&
          bar.handle(down, trigger, context));
  REQUIRE(bar.handle(click, trigger, context) && bar.handle(move_event, other, base) && bar.context == context &&
          bar.current == other);
  s.clear();
  bar.paint(s, base, view, view, t);
  REQUIRE(find_node(s, other).expanded == true && !bar.handle(move_event, other, context));
  REQUIRE(bar.handle(click, other, base) && !bar.popup.expanded());
  REQUIRE(bar.handle(click, trigger, context));
  bar.items.clear();
  s.clear();
  bar.paint(s, base, box, view, t);
  REQUIRE(s.focusIntent->id == context);
  REQUIRE(popup.open(box, trigger));
  token.reset();
  invoked = 0;
  REQUIRE(!popup.handle(key(key_code::enter), 0) && !invoked && !popup.open(box, trigger));
}
#ifdef GPUI_HAS_WINDOWS
// component/command/state.rs. Selection before query, dispatch before confirmation even after teardown.
void palette(const ThemeTokens& t) {
  auto sys = gpui::windows_text();
  auto app = std::make_unique<CommandPalette>(*sys);
  auto& p = *app;
  std::string events;
  auto model = [&] {
    return std::vector<CommandGroup>{
        {"Project", {{{first, "Open"}, "file", "Ctrl+O"}, {{locked, "Unavailable", true}}}},
        {"",
         {{{last,
            "Close",
            false,
            [&] {
              events += "A";
              app.reset();
            }},
           "exit"}}}};
  };
  p.reset(model());
  REQUIRE(p.selection() == first && p.matched_count() == 3);
  fails([&] {
    p.reset({{"", {{{0, "Invalid"}}}}});
  });
  fails([&] {
    p.reset({{"", {{{first, "A"}}, {{first, "B"}}}}});
  });
  p.selected = [&](Id) {
    events += "S";
  };
  p.query_changed = [&](auto) {
    events += "Q";
  };
  p.confirmed = [&](Id) {
    events += "C";
  };
  Scene s;
  auto draw = [&](Rect b = view) {
    s = Scene{};
    p.paint(s, base, b, t, base);
  };
  draw();
  REQUIRE(find_node(s, first).accelerator == "Ctrl+O" && find_node(s, locked).ariaDisabled);
  REQUIRE(p.handle(key(key_code::down), base, base) && p.selection() == last && events == "S");
  p.reset(model());
  REQUIRE(p.selection() == last);
  events.clear();
  p.set_query("OPEN");
  p.set_query("OPEN");
  draw();
  REQUIRE(p.selection() == first && events == "SQ" && p.matched_count() == 1 && find_node(s, first).runs.size() == 1);
  events.clear();
  REQUIRE(p.handle(key(key_code::enter), base, base) && events == "C");
  p.set_query("file");
  draw();
  REQUIRE(find_node(s, first).runs.empty());
  p.set_query("missing");
  draw();
  REQUIRE(!p.selection() && p.matched_count() == 0 && !p.handle(key(key_code::down), base, base) &&
          !p.handle(key(key_code::enter), base, base));
  p.filterable = false;
  draw(small);
  REQUIRE(p.matched_count() == 3);
  REQUIRE(p.handle({Kind::wheel, 0, -1}, base, base));
  draw(small);
  REQUIRE(p.handle(key(key_code::up), base, base) && p.selection() == last);
  draw(small);
  REQUIRE(find_node(s, last).bounds.bottom() <= small.bottom());
  p.loading = true;
  draw();
  REQUIRE(!p.handle(click, base, last));
  p.loading = false;
  p.filterable = true;
  p.searchable = false;
  draw();
  REQUIRE(p.matched_count() == 3 && find_node(s, base).role == Role::list);
  REQUIRE(!p.handle(move_event, base, locked) && p.handle(move_event, base, first) && p.selection() == first);
  REQUIRE(p.handle(move_event, base, first) && !p.handle(down, base, first) && !p.handle(click, base, trigger));
  REQUIRE(p.handle(key(key_code::escape), base, base));
  p.cancelled = [&] {
    events = "cancel";
  };
  REQUIRE(p.handle(key(key_code::escape), base, base) && events == "cancel");
  p.searchable = true;
  p.highlight_matches = false;
  draw();
  REQUIRE(!p.handle(key(key_code::tab), base, base));
  REQUIRE(p.handle({Kind::replace_text, 0, 0, "ex"}, base, base) && p.selection() == last);
  draw();
  REQUIRE(find_node(s, last).runs.empty());
  events.clear();
  REQUIRE(p.handle(click, base, last) && !app && events == "AC");
  CommandPalette plain(*sys);
  plain.reset({{"", {{{locked, "Off", true}}, {{first, "First"}}, {{last, "Last"}}}}});
  REQUIRE(plain.selection() == first && plain.handle(move_event, base, last) && plain.selection() == last);
  auto held = key(key_code::enter);
  held.repeat = true;
  REQUIRE(plain.handle(held, base, base) && !plain.handle(key(key_code::enter, true), base, base));
  plain.reset({{"", {{{last, "Disabled", true}}}}});
  REQUIRE(!plain.selection());
  plain.searchable = false;
  s.clear();
  plain.paint(s, base, box, t);
  REQUIRE(!plain.handle(click, base, base));
  plain.searchable = true;
  plain.reset({{"", {{{first, "Only"}}}}});
  plain.set_query("O");
  REQUIRE(plain.handle(click, base, first));
  plain.set_query("Missing");
  REQUIRE(!plain.selection());
}
#endif
}  // namespace
void overlay_commands() {
  auto t = Theme{}.snapshot();
  menus(*t);
#ifdef GPUI_HAS_WINDOWS
  palette(*t);
#endif
}
