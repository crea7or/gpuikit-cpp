#include "branch_cases.h"
#include "../src/key_codes.h"
#include <cmath>
namespace {
using namespace gpui_kit;
using gpui::Kind;
using gpui::Event;
using gpui::Scene;
using gpui::Role;
constexpr Rect area{0, 0, 320, 32}, viewport{0, 0, 640, 480};
constexpr Id first = 100;
constexpr unsigned red = 0xff0000;
constexpr auto inf = std::numeric_limits<double>::infinity();
const Event activate{Kind::activate}, down{Kind::down}, up{Kind::up}, move{Kind::move}, cancel{Kind::cancel};
Event key(unsigned code) {
  Event e{Kind::key_down};
  e.code = code;
  return e;
}
const gpui::Element& find(const Scene& scene, Id id) {
  auto it = std::ranges::find(scene.nodes, id, &gpui::Element::id);
  REQUIRE(it != scene.nodes.end());
  return *it;
}
// gpui-component 1.1.0 sizing.rs and theme/mod.rs
void sizes() {
  auto xs = ControlSize::parse("XS"), sm = ControlSize::parse("SMALL"), md = ControlSize::parse("Md"),
       lg = ControlSize::parse("large");
  REQUIRE(xs.name() == "xs" && xs.row_height() == 26 && sm.row_height() == 30 && md.row_height() == 32 &&
          lg.row_height() == 40);
  REQUIRE(ControlSize::parse("unknown") == md && xs.at_least(sm) == sm && lg.at_least(sm) == lg &&
          lg.at_most(md) == md && xs.at_most(sm) == xs);
  const ControlSize custom(area.h);
  REQUIRE(custom.name() == "custom" && custom.at_most(xs) == custom && md.at_least(custom) == custom &&
          custom.row_height() == area.h);
  cases::fails([] {
    ControlSize invalid(0);
  });
  REQUIRE(custom.at_least(xs) == custom && xs.at_most(custom) == custom);
  cases::fails([] {
    ControlSize invalid(static_cast<float>(inf));
  });
  Theme theme;
  ThemeRegistry entries;
  auto original = theme.snapshot();
  auto changed = *original;
  changed.accent = red;
  changed.reduced_motion = true;
  theme.set(changed);
  entries.put("user", changed);
  REQUIRE(!entries.apply(theme, "unknown"));
  REQUIRE(entries.apply(theme, "dark") && theme.snapshot()->background != original->background &&
          theme.snapshot()->reduced_motion);
  REQUIRE(entries.apply(theme, "user") && theme.snapshot()->accent == red && original->accent != red);
  cases::fails([&] {
    entries.put("", changed);
  });
  constexpr auto unbounded = std::numeric_limits<float>::infinity();
  for (auto bad : {unbounded, -1.f}) {
    auto invalid = changed;
    invalid.font_size = bad;
    cases::fails([&] {
      entries.put("bad", invalid);
    });
    invalid = changed;
    invalid.spacing = bad;
    cases::fails([&] {
      entries.put("bad", invalid);
    });
  }
  changed.radius = unbounded;
  cases::fails([&] {
    entries.put("bad", changed);
  });
  changed.radius = -1;
  cases::fails([&] {
    entries.put("bad", changed);
  });
}
// gpui-component button, toggle and button_group: group callback takes precedence.
void buttons(const ThemeTokens& t) {
  Scene scene;
  StyledButton b;
  b.button = {1, "Save"};
  b.style.tooltip = "Submit";
  b.style.automation_id = "save";
  b.style.size = ControlSize::parse("small");
  int clicks = 0;
  b.clicked = [&] {
    ++clicks;
  };
  REQUIRE(!b.handle(down) && b.handle(up) && b.handle(activate) && clicks == 2);
  b.open = true;
  b.loading = true;
  REQUIRE(!b.handle(activate) && clicks == 2);
  b.paint(scene, area, t);
  REQUIRE(scene.nodes.size() == 2 && scene.nodes.front().ariaDisabled && !scene.nodes.front().tabStop &&
          scene.nodes.front().hitTest && scene.nodes.back().image);
  REQUIRE(scene.nodes.front().selected == false && scene.nodes.front().automationId == "save" &&
          scene.nodes.front().bounds.h == 30);
  b.loading = false;
  b.open = false;
  b.button.label.clear();
  b.icon = Icon{};
  b.icon->name = "check";
  scene.clear();
  b.paint(scene, area, t);
  REQUIRE(scene.nodes.front().accessibleName == "Submit" && scene.nodes.front().image);
  b.style.accessible_name = "Accept";
  b.radius = 0;
  b.gradient = red;
  for (auto variant : {ButtonVariant::primary,
                       ButtonVariant::secondary,
                       ButtonVariant::success,
                       ButtonVariant::warning,
                       ButtonVariant::danger,
                       ButtonVariant::info,
                       ButtonVariant::link,
                       ButtonVariant::ghost,
                       ButtonVariant::text,
                       ButtonVariant::custom_color}) {
    b.variant = variant;
    scene.clear();
    b.paint(scene, area, t);
    REQUIRE(scene.nodes.front().accessibleName == "Accept" && scene.nodes.front().gradient == red &&
            scene.nodes.front().radius == 0);
  }
  Toggle toggle;
  toggle.control.button = {2, "Pin"};
  bool on = false;
  toggle.changed = [&](bool v) {
    on = v;
  };
  REQUIRE(!toggle.handle(key(key_code::space)) && toggle.handle(activate) && on);
  scene.clear();
  toggle.paint(scene, area, t);
  REQUIRE(scene.nodes.front().checked == true);
  toggle.control.loading = true;
  REQUIRE(!toggle.handle(activate));
  ButtonGroup group;
  b.icon.reset();
  b.button.label = "one";
  group.buttons.push_back(b);
  b.button = {2, "two", true};
  group.buttons.push_back(b);
  b.button = {3, "three"};
  group.buttons.push_back(b);
  REQUIRE(group.handle(activate, 1) && clicks == 3 && !group.handle(activate, 2));
  std::vector<Id> result;
  group.changed = [&](auto ids) {
    result = std::move(ids);
  };
  REQUIRE(group.handle(key(key_code::right), 1) && result == std::vector<Id>{3} && clicks == 3);
  scene.clear();
  group.paint(scene, first, viewport, t, "Actions");
  REQUIRE(scene.focusIntent && scene.focusIntent->id == 3);
  REQUIRE(!group.handle(move, 1) && !group.handle(key(key_code::enter), 1) && !group.handle(key(key_code::end), 1) &&
          !group.handle(activate, first));
  REQUIRE(group.handle(key(key_code::right), 3, true) && result == std::vector<Id>{1});
  REQUIRE(group.handle(key(key_code::down), 1) && result == std::vector<Id>{3});
  group.buttons.back().loading = true;
  REQUIRE(!group.handle(key(key_code::up), 1));
  group.buttons.back().loading = false;
  group.multiple = true;
  REQUIRE(group.handle(activate, 1) && result == std::vector<Id>{1, 3});
  group.disabled = group.vertical = group.segmented = group.outline = true;
  scene.clear();
  group.paint(scene, first, viewport, t, "Actions");
  REQUIRE(!group.handle(activate, 1) && find(scene, 1).ariaDisabled && find(scene, 2).bounds.y > 0);
  RadioGroup radio;
  radio.options.reset({{1, "one"}, {2, "two", true}, {3, "three"}});
  REQUIRE(radio.handle(key(key_code::left), 1, true) && radio.options.selected(3));
  scene.clear();
  radio.paint(scene, first, area, t, "Select", true);
  REQUIRE(find(scene, 3).role == Role::radio && find(scene, 3).tabStop && !find(scene, 3).checked &&
          find(scene, 3).selected == true && !find(scene, 2).hitTest);
  REQUIRE(scene.focusIntent && scene.focusIntent->id == 3);
  radio.disabled = true;
  REQUIRE(!radio.handle(activate, 1));
  DropdownButton split;
  split.action.button = {1, "Save"};
  split.menu.reset({{3, "Draft"}, {4, "Publish"}});
  Id selected = 0;
  split.selected = [&](Id v) {
    selected = v;
  };
  REQUIRE(!split.handle(down, 1) && split.handle(up, 1));
  REQUIRE(split.handle(activate, 2) && split.handle(key(key_code::escape), 0) && !selected);
  REQUIRE(split.handle(activate, 2));
  scene.clear();
  split.paint(scene, area, viewport, t);
  REQUIRE(find(scene, 2).accessibleName == "More actions" && find(scene, 3).bounds.w == area.w);
  REQUIRE(!split.handle(move, 3) && split.handle(activate, 3) && selected == 3);
  REQUIRE(split.handle(activate, 2) && split.handle(cancel, 0) && split.handle(activate, 2));
  REQUIRE(split.handle(key(key_code::down), 2) && split.handle(key(key_code::enter), 2) && selected == 4);
  Event release = activate;
  release.click = gpui::KeyboardClick{gpui::KeyboardButton::enter, area};
  REQUIRE(split.handle(release, 2) && !split.menu.expanded());
  REQUIRE(split.handle(release, 2) && split.menu.expanded());
  REQUIRE(split.handle(activate, 2) && !split.menu.expanded());
  split.menu.reset({{key_code::escape, "Exit"}});
  auto command = activate;
  command.code = key_code::escape;
  REQUIRE(split.handle(activate, 2) && split.handle(command, key_code::escape) && selected == key_code::escape);
  REQUIRE(!split.handle(activate, first) && split.handle(activate, 2));
  split.action.loading = true;
  scene.clear();
  split.paint(scene, area, viewport, t);
  REQUIRE(!split.menu.expanded() && !split.handle(activate, 2) && !find(scene, 2).tabStop);
}
// gpui-component rating.rs and stepper/item.rs
void choices(const ThemeTokens& theme) {
  Rating rating;
  constexpr size_t score = 7, scale = 10;
  rating.value = score;
  rating.maximum = scale;
  Scene scene;
  rating.paint(scene, first, area, theme);
  REQUIRE(scene.nodes.size() == 10 && !scene.nodes[6].checked && scene.nodes[6].selected == true &&
          scene.nodes[7].selected == false);
  size_t reported = 0;
  rating.changed = [&](size_t v) {
    reported = v;
  };
  REQUIRE(rating.handle(move, first, first + 1) && rating.hovered == 2 && rating.value == 7);
  Services services;
  services.translate = [](auto s) {
    return "!" + std::string(s);
  };
  scene.clear();
  rating.paint(scene, first, area, theme, true, &services);
  REQUIRE(scene.nodes.front().accessibleName == "!Star 1 / 10" && scene.nodes.front().role == Role::button &&
          scene.nodes.front().bounds.x > 0);
  REQUIRE(rating.handle({Kind::leave}, first, first) && !rating.hovered);
  REQUIRE(!rating.handle(key(key_code::enter), first, first) && rating.handle(activate, first, first) && reported == 1);
  rating.disabled = true;
  scene.clear();
  rating.paint(scene, first, area, theme);
  REQUIRE(!scene.nodes.front().tabStop && !rating.handle(activate, first, first));
  Stepper stages;
  stages.items = {{"First"}, {"Locked", true}, {"Last"}};
  stages.items.front().icon = Icon{};
  stages.items.front().icon->name = "check";
  stages.changed = [&](size_t value) {
    reported = value;
  };
  REQUIRE(!stages.handle(activate, first, first + 2) && !stages.handle(move, first, first + 1));
  REQUIRE(stages.handle(key(key_code::right), first, first + 1) && reported == 2);
  stages.vertical = true;
  stages.center = false;
  scene.clear();
  stages.paint(scene, first, viewport, theme, "Workflow");
  REQUIRE(scene.nodes.front().role == Role::list && scene.nodes[1].image && scene.nodes[2].ariaDisabled &&
          scene.nodes[2].setPosition == 2 && scene.nodes[2].setSize == 3 && !scene.nodes.back().checked &&
          scene.nodes.back().selected == true);
  REQUIRE(scene.focusIntent && scene.focusIntent->id == first + 3);
  stages.vertical = false;
  stages.center = true;
  stages.changed = {};
  REQUIRE(!stages.handle(activate, first, first) && !stages.handle(key(key_code::enter), first, first + 1) &&
          !stages.handle(key(key_code::end), first, first + 1));
  REQUIRE(stages.handle(key(key_code::right), first, first + 3, true) && stages.selected == 0);
  REQUIRE(stages.handle(key(key_code::down), first, first + 1) && stages.selected == 2);
  REQUIRE(stages.handle(activate, first, first + 1) && stages.selected == 0);
  stages.items.back().disabled = true;
  REQUIRE(!stages.handle(key(key_code::left), first, first + 1));
  stages.disabled = true;
  scene = Scene{};
  stages.paint(scene, first, viewport, theme, "Workflow");
  REQUIRE(!scene.focusIntent && scene.nodes[1].ariaDisabled && scene.nodes[1].align == gpui::TextAlign::center);
  REQUIRE(!stages.handle(activate, first, first + 1));
}
void sliders(const ThemeTokens& t) {
  constexpr double limit = 10, high = 8;
  SliderState slider{Slider(0, limit, 2), 2, high};
  int changes = 0, releases = 0;
  slider.changed = [&](double, auto) {
    ++changes;
  };
  slider.released = [&] {
    ++releases;
  };
  REQUIRE(!slider.set_accessible(inf) && !slider.set_accessible(0, 2));
  REQUIRE(slider.set_accessible(5) && slider.first == 6 && slider.second == 8 && changes == 1 && releases == 1);
  REQUIRE(slider.set_accessible(1, 1) && slider.second == 6 && !slider.set_accessible(6, 1));
  REQUIRE(slider.set_accessible(10, 1) && slider.set_accessible(0));
  slider.handle(down, area);
  slider.handle(up, area);
  REQUIRE(releases == 5);
  slider.handle(down, area);
  slider.handle({Kind::up, area.w / 2, 0}, area);
  REQUIRE(releases == 6);
  Scene scene;
  slider.disabled = true;
  slider.paint(scene, 1, area, t, "Volume");
  REQUIRE(!slider.handle(down, area) && !slider.set_accessible(1) && !scene.nodes.back().tabStop &&
          scene.nodes.back().ariaDisabled);
  Switch toggle;
  scene.clear();
  toggle.paint_labeled(scene, first, area, "Sync", t, {}, true, red);
  REQUIRE(scene.nodes.size() == 3 && scene.nodes.back().parent == first && scene.nodes.back().bounds.x == 0);
  toggle.value.disabled = true;
  scene.clear();
  toggle.paint_labeled(scene, first, area, "Sync", t, {});
  REQUIRE(!scene.nodes.back().hitTest);
  OtpInput otp(4);
  otp.set_disabled(true);
  otp.set("abcd");
  scene.clear();
  otp.paint(scene, first, area, t, true);
  REQUIRE(!otp.navigate(key_code::left) && otp.edit("0") == OtpInput::Event::ignored &&
          scene.nodes.front().ariaDisabled && !scene.nodes.front().tabStop);
}
}  // namespace
void settings_fields();
void settings_controls() {
  auto t = Theme{}.snapshot();
  sizes();
  buttons(*t);
  choices(*t);
  sliders(*t);
  settings_fields();
}
