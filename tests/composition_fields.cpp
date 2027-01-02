#include "branch_cases.h"
#include "../src/key_codes.h"
namespace {
using namespace cases;
constexpr auto halfway = 90ms, short_frame = 10ms;
using gpui::Scene;
using gpui::Role;
constexpr Id root = 10, one = 20, two = 30, three = 40, four = 50, field = 100, quantity = 200, choice = 300,
             text = 400, search = 500;
constexpr float width = 100;
constexpr Rect area{0, 0, width, 200};
const Event click{Kind::activate}, move{Kind::move};
auto& find(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
// component/sidebar/menu.rs and group.rs. Preserve identity across icon and off-canvas modes.
void sidebar(const ThemeTokens& t) {
  Sidebar side;
  Scene s;
  Id selected = 0;
  side.groups = {{"Recent",
                  {{{one, "Parent", false, {}, "+"},
                    {{{two,
                       "Child",
                       false,
                       [&] {
                         selected = two;
                       }}}}},
                   {{three, "Disabled", true}, {{{four, "Child"}}}}},
                  "2"}};
  side.header = [](Scene&, Rect, const ThemeTokens&) {};
  side.footer = side.header;
  REQUIRE(side.paint(s, root, area, t, "Menu", 0ms) == width && find(s, root).role == Role::tree &&
          !find(s, one).expanded.value());
  REQUIRE(!side.handle(click, three) && !side.handle(click, two) && !side.handle(move, one) &&
          !side.handle(key(key_code::enter), one));
  REQUIRE(side.handle(key(key_code::right), one) && side.handle(key(key_code::down), one));
  s = Scene{};
  side.paint(s, root, area, t, "Menu", 0ms, one);
  REQUIRE(find(s, one).expanded == true && s.focusIntent->id == two && find(s, two).tabStop);
  REQUIRE(!side.handle(move, two) && side.handle(click, two) && selected == two);
  REQUIRE(side.handle(key(key_code::left), one) && side.handle(click, one));
  side.collapsed = true;
  s = Scene{};
  side.paint(s, root, area, t, "Menu", 1s, two, true);
  REQUIRE(find(s, one).help == "Parent" && find(s, two).help.empty());
  side.mode = SidebarMode::offcanvas;
  REQUIRE(side.paint(s, root, area, t, "Menu", 1s) == 0);
  side.mode = SidebarMode::none;
  side.header = {};
  side.footer = {};
  REQUIRE(side.paint(s, root, box, t, "Menu", 1s) == width && side.handle({Kind::wheel, 0, -1}, root));
  auto offset = side.offset;
  side.paint(s, root, box, t, "Menu", 1s);
  REQUIRE(side.offset == offset);
  Event context{Kind::mouse_press};
  context.code = static_cast<unsigned>(gpui::MouseButton::right);
  REQUIRE(!side.handle(context, one));
  side.context_menu = [&](Id id) {
    selected = id;
  };
  REQUIRE(side.handle(context, one) && selected == one);
  REQUIRE(side.handle(key(key_code::right), one, true) && !side.groups.front().items.front().expanded);
  REQUIRE(side.handle(key(key_code::left), one, true) && side.groups.front().items.front().expanded);
}
// component/carousel/state.rs and scroll_mask.rs. Snap aliases, edge propagation, gestures, loop motion.
void carousel(ThemeTokens t) {
  Carousel c;
  Scene s;
  size_t changes = 0, clicks = 0;
  c.set_index(two);
  c.paint(s, root, area, t, 0ms);
  REQUIRE(!c.selected() && !c.next() && !c.previous() && !c.handle(click, root, one));
  c.slides = {{one,
               "First",
               false,
               [&] {
                 ++clicks;
               }},
              {two, "Second"},
              {three, "Third"}};
  c.changed = [&](size_t value) {
    REQUIRE(value == c.selected());
    ++changes;
  };
  c.set_index(four);
  REQUIRE(c.selected() == 2 && changes == 0 && !c.next());
  c.set_index(0);
  s.clear();
  c.paint(s, root, area, t, 1s);
  REQUIRE(find(s, one).bounds.x == 0 && find(s, root + 1).ariaDisabled && !find(s, root + 2).ariaDisabled);
  REQUIRE(!c.previous() && !c.handle(key(key_code::up), root, root) && c.handle(key(key_code::right), root, root));
  s = Scene{};
  c.paint(s, root, area, t, halfway);
  REQUIRE(c.animating() && c.scroll_offset() == width / 2 && changes == 1);
  c.paint(s, root, area, t, 1s);
  REQUIRE(c.handle(key(key_code::left), root, root) && c.handle(key(key_code::end), root, root) &&
          c.handle(key(key_code::home), root, root));
  REQUIRE(c.handle(key(key_code::left), root, root, true) && c.handle(key(key_code::right), root, root, true));
  REQUIRE(c.handle(click, root, root + 2) && c.handle(click, root, root + 1) && c.handle(click, root, root + 5));
  REQUIRE(c.handle({Kind::wheel, 0, 1}, root, root) && c.handle({Kind::horizontal_wheel, -1}, root, root) &&
          !c.handle({Kind::wheel}, root, root));
  c.set_index(0);
  c.paint(s, root, area, t, 1s);
  REQUIRE(c.handle({Kind::down, width, 0}, root, one) && !c.handle({Kind::move, width, 1}, root, one) &&
          c.handle({Kind::up, width, 1}, root, one) && clicks == 1);
  REQUIRE(c.handle({Kind::down, width, 0}, root, one) && c.handle({Kind::move, 0, 0}, root, one) &&
          c.handle({Kind::up, 0, 0}, root, one) && clicks == 1 && c.selected() == 1);
  s = Scene{};
  c.paint(s, root, area, t, 1s);
  REQUIRE(s.focusIntent->id == root && find(s, two).bounds.x == 0);
  REQUIRE(c.handle({Kind::down}, root, root) && !c.handle({Kind::move, 0, width}, root, root));
  REQUIRE(c.handle({Kind::down}, root, root + 1) && c.handle({Kind::cancel}, root, root));
  Event pad{Kind::wheel, 0, -width};
  pad.scrollSource = gpui::ScrollSource::touchpad;
  REQUIRE(c.handle(pad, root, root) && c.animating());
  c.paint(s, root, area, t, short_frame);
  REQUIRE(c.selected() == 1);
  c.paint(s, root, area, t, 1s);
  REQUIRE(c.selected() == 2 && !c.handle(pad, root, root));
  pad.y = width;
  pad.phase = gpui::GesturePhase::end;
  REQUIRE(c.handle(pad, root, root) && c.selected() == 1);
  pad.phase = gpui::GesturePhase::cancelled;
  REQUIRE(c.handle(pad, root, root));
  c.looping = true;
  c.set_index(0);
  c.paint(s, root, area, t, 1s);
  REQUIRE(c.previous());
  c.paint(s, root, area, t, halfway);
  REQUIRE(c.scroll_offset() == -width / 2);
  c.paint(s, root, area, t, 1s);
  REQUIRE(c.scroll_offset() == width * 2 && c.next());
  c.paint(s, root, area, t, halfway);
  REQUIRE(c.scroll_offset() > width * 2);
  c.vertical = true;
  c.paint(s, root, area, t, 1s);
  REQUIRE(c.handle(key(key_code::down), root, root) && c.handle(key(key_code::up), root, root) &&
          !c.handle(key(key_code::left), root, root));
  c.vertical = false;
  c.looping = false;
  c.changed = {};
  for (auto& i : c.slides)
    i.extent = width / 2;
  c.layout(width);
  c.set_index(0);
  REQUIRE(c.next() && !c.next() && c.selected() == 1);
  c.set_index(2);
  REQUIRE(c.previous() && c.selected() == 0);
  c.looping = true;
  c.layout(view.w);
  REQUIRE(!c.next());
  t.reduced_motion = true;
  c.paint(s, root, area, t, 0ms, root, true);
  REQUIRE(c.handle({Kind::down}, root, root, true) && c.handle({Kind::up, width, 0}, root, root, true));
  c.paint(s, root, area, t, 0ms, root, true);
  REQUIRE(!c.animating());
  c.set_index(1);
  c.slides.erase(c.slides.begin());
  c.layout(width);
  REQUIRE(c.selected() == 0 && c.slides[c.selected()].id == two);
  c.slides.resize(1);
  c.layout(width);
  REQUIRE(!c.selected() && !c.next());
}
#ifdef GPUI_HAS_WINDOWS
// component/setting/tests.rs. Filter without renumbering or resetting hidden settings.
void preferences(const ThemeTokens& t) {
  auto sys = gpui::windows_text();
  Settings state(*sys);
  Scene s;
  Checkbox check;
  Switch toggle;
  Input value(*sys, width);
  NumberInput count(*sys, width);
  Select menu;
  menu.reset({{one, "Local"}, {two, "Cloud"}});
  int resets = 0;
  auto reset = [&] {
    ++resets;
  };
  constexpr Rect strip{0, 0, 500, 80};
  constexpr Id other_id = 900, flag = 600, custom = 700;
  state.pages = {{root,
                  "General",
                  {{three,
                    "Basic",
                    {{{field, "Enable", {}}, reset, "notify", SettingField{field, check}},
                     {{flag, "Sound", {}}, reset, {}, SettingField{flag, toggle}},
                     {{text, "Name", {}, "Profile"}, reset, {}, SettingField{text, value}}}}},
                  "Account"},
                 {four,
                  "Advanced",
                  {{one + 1,
                    "Limits",
                    {{{quantity, "Limit", {}}, reset, {}, SettingField{quantity, count}},
                     {{choice, "Storage", {}}, reset, {}, SettingField{choice, menu}},
                     {{custom, "Custom", {}}, reset}},
                    [](Scene&, Rect, const ThemeTokens&) {},
                    GroupBoxVariant::outline}}}};
  auto draw = [&](Id focus = 0, Rect b = view) {
    s = Scene{};
    state.paint(s, search, b, t, focus);
  };
  draw();
  REQUIRE(find(s, search).text.empty());
  REQUIRE(std::ranges::any_of(s.nodes, [&](auto& n) {
    return n.parent == search && n.text == state.placeholder && n.fillOpacity == 0;
  }));
  REQUIRE(std::ranges::none_of(s.nodes, [](auto& n) {
    return n.parent == search && n.text.empty() && n.bounds.w > 1 && n.fillOpacity > 0;
  }));
  REQUIRE(state.selected_page() == root && state.results() == std::vector<Id>{field, flag, text});
  REQUIRE(state.handle(click, search, field) && check.state == Check::on && state.handle(click, search, flag) &&
          toggle.value.state == Check::on);
  REQUIRE(state.handle({Kind::replace_text, 0, 0, "Ada"}, search, text) && value.model().text() == "Ada");
  REQUIRE(state.handle({Kind::replace_text, 0, 0, "NotiFY"}, search, search) &&
          state.results() == std::vector<Id>{field});
  state.reset_visible();
  REQUIRE(resets == 1);
  state.set_query("profile");
  REQUIRE(state.results() == std::vector<Id>{text});
  state.set_query("limit");
  draw(search);
  REQUIRE(state.results() == std::vector<Id>{quantity} && state.selected_page() == root);
  REQUIRE(state.handle(key(key_code::up), search, quantity) && count.editor.model().text() == "1");
  REQUIRE(state.handle(key(key_code::escape), search, search) && !state.handle(key(key_code::escape), search, search));
  REQUIRE(!state.reveal_item(other_id) && state.reveal_item(choice));
  draw();
  REQUIRE(s.focusIntent->id == choice && state.selected_page() == four && state.selected_group() == one + 1);
  REQUIRE(state.handle(click, search, choice) && menu.expanded());
  draw();
  REQUIRE(state.handle(click, search, two) && menu.value() == two);
  REQUIRE(state.handle(click, search, choice) && state.handle(click, search, choice) && !menu.expanded());
  REQUIRE(state.handle(key(key_code::enter), search, choice) && menu.expanded());
  Event release = click;
  release.click = gpui::KeyboardClick{gpui::KeyboardButton::enter, box};
  REQUIRE(state.handle(release, search, choice) && menu.expanded());
  menu.dismiss();
  REQUIRE(state.handle(click, search, four) && state.pages.back().folded);
  REQUIRE(state.handle(key(key_code::up), search, four));
  draw();
  REQUIRE(s.focusIntent->id == three && state.selected_page() == root);
  REQUIRE(!state.handle(click, search, other_id) && !state.handle(move, search, other_id) &&
          !state.handle(key(key_code::end), search, other_id));
  state.set_query("absent");
  draw();
  REQUIRE(state.results().empty() && find(s, search).tabStop);
  state.set_query({});
  state.searchable = false;
  REQUIRE(state.select(three));
  draw(field, strip);
  REQUIRE(state.handle({Kind::wheel, 0, -1}, search, root));
  state.pages.front().groups.front().items.front().field.hidden = true;
  draw(field);
  REQUIRE(s.focusIntent->id == root && !state.reveal_item(field));
  REQUIRE(state.select(four));
  draw();
  REQUIRE(!state.handle(move, search, choice) && !state.handle({Kind::wheel, 0, 1}, search, root));
  state.pages.clear();
  draw();
  REQUIRE(s.nodes.empty());
}
#endif
}  // namespace
void composition_fields() {
  auto t = Theme{}.snapshot();
  sidebar(*t);
  carousel(*t);
#ifdef GPUI_HAS_WINDOWS
  preferences(*t);
#endif
}
