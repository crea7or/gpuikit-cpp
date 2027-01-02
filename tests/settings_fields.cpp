#include "branch_cases.h"
#include "../src/key_codes.h"
#include <cmath>
namespace {
using namespace gpui_kit;
using gpui::Kind;
using gpui::Event;
constexpr Id base = 100;
constexpr Rect row{0, 0, 320, 32}, view{0, 0, 640, 480};
constexpr double tenth = .1, fifth = .2, upper = 100, half = .5;
constexpr auto infinity = std::numeric_limits<double>::infinity();
const Event activate{Kind::activate};
Event key(unsigned code) {
  Event e{Kind::key_down};
  e.code = code;
  return e;
}
// gpui-base 1.1.0 number_input.rs: precision and directional bounds.
void stepping() {
  NumberStep step{fifth};
  REQUIRE(step.next("0.1", true) == "0.3");
  constexpr double lower = 10, micro = 1e-6;
  step = {1, lower, upper};
  REQUIRE(!step.next("10", false) && step.next("99.5", true) == "100.0");
  REQUIRE(!step.next("101", true) && step.next("103", false) == "100");
  REQUIRE(!step.next("-", false) && step.next("", true) == "10");
  step = {lower, 0};
  REQUIRE(step.next("5", false) == "0");
  step = {};
  REQUIRE(step.next(" 1.5 ", true) == "2.5" && step.next("+1.00", false) == "0.00");
  REQUIRE(step.next("bad", false) == "-1" && step.next("+-5", true) == "1");
  REQUIRE(step.next("1x", true) == "1" && step.next("nan", true) == "1");
  step.amount = micro;
  REQUIRE(step.next("1e-6", true) == "0.000002");
  step.custom = [](double v, bool up) {
    return up ? v * 2 : v / 2;
  };
  REQUIRE(step.next("1", false) == "0.5" && step.next("5", true) == "10");
  step.custom = [](double, bool) {
    return infinity;
  };
  REQUIRE(!step.next("1", true));
  for (auto invalid : {NumberStep{infinity},
                       NumberStep{0},
                       NumberStep{1, infinity},
                       NumberStep{1, {}, -infinity},
                       NumberStep{1, 2, 1}})
    cases::fails([&] {
      invalid.next("0", true);
    });
}
// gpui-base color_picker.rs: supported widths, invalid values and alpha.
void colors() {
  REQUIRE(Hsla::parse("#fff")->hex() == "#FFFFFF" && Hsla::parse("#fff") == Hsla::parse("ffffff"));
  REQUIRE(Hsla::parse("#f008")->hex() == "#FF000088" && Hsla{0, 1, half, half}.hex() == "#FF000080");
  for (auto code : {"#nope", "#12", "#1234567", "", "#+f0000", "#-fffff", "0x00ff"})
    REQUIRE(!Hsla::parse(code));
  for (auto code : {"#010101", "#89ABCD", "#FF0000", "#00FF00", "#0000FF", "#FF00AA", "#ABCD1234", "#00000000"})
    REQUIRE(Hsla::parse(code)->hex() == code);
}
#ifdef GPUI_HAS_WINDOWS
void fields(gpui::TextSystem& system, const ThemeTokens& theme) {
  gpui::Scene scene;
  NumberInput input(system, row.w);
  input.style.accessible_name = "Limit";
  input.style.size = ControlSize{};
  input.style.accessible_name.clear();
  Services labels;
  labels.translate = [](auto s) {
    return "!" + std::string(s);
  };
  input.style.size = ControlSize::parse("sm");
  input.paint(scene, base, row, theme, false, &labels);
  REQUIRE(!scene.nodes[0].focusable && !scene.nodes[1].focusable && scene.nodes[0].accessibleName == "!Decrement" &&
          scene.nodes[2].accessibleName == "!Number");
  REQUIRE(!input.handle(key(key_code::escape), base, base, row));
  input.step.minimum = 0;
  scene.clear();
  input.paint(scene, base, row, theme, true);
  REQUIRE(scene.nodes[0].ariaDisabled && !scene.nodes[1].ariaDisabled && !scene.nodes[2].range);
  REQUIRE(input.handle(key(key_code::up), base, base, row) && input.editor.model().text() == "1");
  input.editor.select({0, 1});
  input.style.accessible_name = "Limit";
  input.style.size.reset();
  scene.clear();
  input.step = {tenth, 0, 1};
  input.editor.commit("0.1");
  std::string value;
  input.changed = [&](auto text) {
    value = text;
  };
  input.paint(scene, base, row, theme, true);
  REQUIRE(!scene.nodes[0].tabStop && !scene.nodes[1].tabStop && scene.nodes[2].range->step == tenth &&
          scene.nodes[2].role == gpui::Role::spinner);
  REQUIRE(input.handle(activate, base, base + 2, row) && value == "0.2");
  REQUIRE(input.handle(key(key_code::down), base, base, row) && value == "0.1");
  REQUIRE(input.handle(activate, base, base + 1, row) && value == "0.0");
  REQUIRE(!input.handle(activate, base, base + 1, row) && !input.handle(activate, base, base + 3, row));
  REQUIRE(input.handle(key(key_code::up), base, base, row) && value == "0.1");
  input.controls_right = true;
  input.prefix = "$";
  input.suffix = "%";
  scene.clear();
  input.paint(scene, base, row, theme, true);
  REQUIRE(scene.nodes[0].bounds.x > row.w / 2 && scene.nodes[2].text == "$" && scene.nodes[3].text == "%");
  REQUIRE(input.handle({Kind::down}, base, base, row) && input.handle({Kind::move}, base, base, row) &&
          input.handle({Kind::up}, base, base, row));
  REQUIRE(input.handle({Kind::replace_text, 0, 0, "1"}, base, base, row) && value == "1");
  scene.clear();
  input.paint(scene, base, row, theme, true);
  REQUIRE(scene.nodes[1].ariaDisabled);
  input.disabled = true;
  input.stepper = false;
  scene.clear();
  input.paint(scene, base, row, theme, false);
  REQUIRE(!input.handle(activate, base, base + 2, row) && scene.nodes[2].ariaDisabled);
  input.disabled = false;
  input.step = {};
  scene.clear();
  input.paint(scene, base, row, theme, false);
  REQUIRE(!scene.nodes[2].range);
}
void picker(gpui::TextSystem& system, const ThemeTokens& t) {
  ColorSelect p(system);
  gpui::Scene scene;
  constexpr Id palette = base + 2, custom = base + 3, field = base + 4, apply = base + 5, slider = base + 6,
               first = base + 18;
  const auto red = *Hsla::parse("#f00"), blue = *Hsla::parse("#00f");
  p.options.featured = {red, red};
  p.options.palette = {blue};
  p.options.style.accessible_name = "Paint";
  p.options.icon = Icon{};
  p.options.icon->name = "check";
  int changes = 0;
  p.options.changed = [&](auto) {
    ++changes;
  };
  auto draw = [&] {
    scene = gpui::Scene{};
    p.paint(scene, base, row, view, t, field);
  };
  draw();
  REQUIRE(scene.nodes.front().accessibleName == "Paint" && !p.expanded() && !p.value());
  p.set_value(red);
  REQUIRE(p.hex_editor.model().text() == "#FF0000" && p.preview_hex("00f") && p.displayed() == blue &&
          p.value() == red);
  REQUIRE(!p.preview_hex("bad!") && p.displayed() == blue);
  REQUIRE(!p.handle(activate, base, first) && p.handle(activate, base, base));
  draw();
  REQUIRE(!scene.nodes[4].checked && scene.nodes[4].selected == true && scene.nodes[6].selected == false);
  REQUIRE(scene.nodes[4].id != scene.nodes[5].id && scene.nodes[4].tabStop && scene.nodes[5].tabStop &&
          scene.nodes[4].bounds.w == scene.nodes[5].bounds.w);
  REQUIRE(p.handle({Kind::move}, base, first + 2) && p.displayed() == blue);
  REQUIRE(p.handle({Kind::leave}, base, first + 2) && p.displayed() == red);
  REQUIRE(p.handle(activate, base, first + 2) && p.value() == blue && !p.expanded() && changes == 1);
  draw();
  REQUIRE(scene.focusIntent->id == base);
  p.set_open(true);
  REQUIRE(p.handle(activate, base, custom) && p.custom_panel());
  draw();
  REQUIRE(p.handle({Kind::replace_text, 0, 0, "#ff0"}, base, field) && p.value() == blue &&
          p.displayed()->hex() == "#FFFF00");
  REQUIRE(p.handle(key(key_code::enter), base, field) && changes == 2 && !p.expanded());
  p.set_open(true);
  draw();
  REQUIRE(!p.commit_hex("#xx"));
  REQUIRE(p.handle({Kind::replace_text, 0, 0, "#F00"}, base, field) && p.handle(activate, base, apply) &&
          p.value() == red);
  p.set_open(true);
  draw();
  constexpr double increment = .01;
  const auto thumb = std::ranges::find(scene.nodes, slider + 2, &gpui::Element::id);
  REQUIRE(thumb != scene.nodes.end() && thumb->range && thumb->range->step == increment);
  REQUIRE(!p.handle({Kind::move}, base, apply) && !p.handle(activate, base, first));
  REQUIRE(!p.handle({Kind::move}, base, slider) && p.handle(key(key_code::right), base, slider + 2) && p.expanded() &&
          p.value()->hue == increment);
  REQUIRE(p.handle({Kind::down, 160, 80}, base, slider));
  REQUIRE(p.handle({Kind::move, 200, 80}, base, 0));
  REQUIRE(p.handle({Kind::up, 200, 80}, base, base) && p.expanded() && changes >= 5);
  REQUIRE(p.handle(activate, base, palette) && !p.custom_panel());
  REQUIRE(p.handle(key(key_code::escape), base, base) && !p.expanded());
  p.options.anchor = Corner::bottom_right;
  p.options.label = "Color";
  p.set_value({});
  p.set_open(true);
  Services labels;
  labels.translate = [](auto) {
    return "Translated";
  };
  scene.clear();
  constexpr Rect anchor{300, 320, 100, 32};
  p.paint(scene, base, anchor, view, t, 0, &labels);
  REQUIRE(scene.nodes[1].bounds.right() == 400 && scene.nodes[1].bounds.bottom() == 320 &&
          scene.nodes[2].text == "Translated");
  REQUIRE(p.handle({Kind::down}, base, 0) && !p.expanded());
  p.set_open(true);
  REQUIRE(p.handle({Kind::cancel}, base, 0));
  p.set_open(true);
  p.set_open(true);
  p.options.icon.reset();
  p.options.anchor = Corner::top_right;
  p.options.changed = {};
  draw();
  REQUIRE(!p.handle({Kind::move}, base, first + 3) && !p.handle({Kind::down}, base, first));
  REQUIRE(p.handle(activate, base, first) && p.value() == red);
  p.set_open(true);
  p.options.disabled = true;
  draw();
  REQUIRE(!p.expanded() && !p.handle(activate, base, base) && !p.preview_hex("fff"));
  p.set_open(true);
  REQUIRE(!p.expanded() && ColorSwatch{blue, true}.present(1, row, t).ariaDisabled);
}
#endif
}  // namespace
void settings_fields() {
  stepping();
  colors();
#ifdef GPUI_HAS_WINDOWS
  auto sys = gpui::windows_text();
  auto t = Theme{}.snapshot();
  fields(*sys, *t);
  picker(*sys, *t);
#endif
}
