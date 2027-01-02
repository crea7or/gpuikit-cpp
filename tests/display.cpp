#include "require.h"
#include "../src/key_codes.h"
#include <gpui_kit/display.h>
#include <algorithm>
#include <limits>
namespace {
using namespace gpui_kit;
using gpui::Event;
using gpui::Kind;
constexpr Rect box{0, 0, 32, 32}, row{0, 0, 560, 32}, viewport{0, 0, 600, 400};
constexpr Time middle{1000}, early{700}, late{1300};
constexpr unsigned white = 0xffffff, red = 0xff0000;
constexpr float quarter = .25f;
constexpr size_t start_page = 8, total = 240;
constexpr Id first = 10;
constexpr float rotation = 90;
// gpui-component 1.1.0 label.rs and kbd.rs
void labels(const ThemeTokens& t) {
  using Ranges = std::vector<gpui::TextRange>;
  REQUIRE(Label::matches("Banana", "AN") == Ranges{{1, 3}, {3, 5}});
  REQUIRE(Label::matches("aaaa", "aa") == Ranges{{0, 2}, {1, 3}, {2, 4}});
  REQUIRE(Label::matches("Café Crème", "CRÈ") == Ranges{{6, 10}});
  REQUIRE(Label::matches("İstanbul", "i") == Ranges{{0, 2}});
  REQUIRE(Label::matches("İstanbul", "i\u0307s") == Ranges{{0, 3}});
  REQUIRE(Label::matches("ΟΣ", "ς") == Ranges{{2, 4}} && Label::matches("ΟΣ", "σ").empty());
  REQUIRE(Label::matches("ẞ", "ß") == Ranges{{0, 3}});
  REQUIRE(Label::matches("abc", "b", true).empty() && Label::matches("abc", "A", true) == Ranges{{0, 1}});
  Label label;
  label.text = "aaaa";
  label.secondary = "résumé";
  label.highlight = "aa";
  REQUIRE(!label.selection_document());
  label.selectable = true;
  auto node = label.present(1, row, t);
  REQUIRE(node.hitTest && node.accessibleName == "aaaa résumé" && node.runs.size() == 2);
  REQUIRE(node.runs.front().last == 4 && node.runs.back().color == t.disabled);
  REQUIRE(label.selection_document()->copy({1, 4}, true) == "aaa");
  label.masked = true;
  node = label.present(1, row, t);
  REQUIRE(node.text == "•••••••••••" && node.runs.empty() && node.accessibleName.empty() && !node.hitTest &&
          !label.selection_document());
  label.secondary.clear();
  label.masked = false;
  label.highlight.clear();
  REQUIRE(label.present(1, row, t).text == "aaaa");
  REQUIRE(Kbd::format("cmd-shift-alt-ctrl-fn-enter") == "Fn+Ctrl+Alt+Shift+Win+Enter");
  REQUIRE(Kbd::format("ctrl--") == "Ctrl+-" && Kbd::format("ctrl-+") == "Ctrl++");
  REQUIRE(Kbd::format("cmd") == "Win" && Kbd::format("escape") == "Esc");
  REQUIRE(Kbd::format("pageup") == "Page Up" && Kbd::format("pagedown") == "Page Down");
  REQUIRE(Kbd::format("f12") == "F12" && Kbd::format("ctrl-a") == "Ctrl+A");
  REQUIRE(Kbd::format("x-y") == "X-y" && Kbd::format("").empty());
  REQUIRE(Kbd{"custom", true}.present(1, box, t).text == "custom");
  REQUIRE(Kbd{"A", false, false}.present(1, box, t).borderWidth == 0);
  REQUIRE(Kbd{"A"}.present(1, box, t).fillOpacity == 1);
}
// gpui-component avatar, avatar_group, icon, tag and badge
void images(const ThemeTokens& t) {
  REQUIRE(Icon::lookup("icons/check.svg") == Icon::lookup("check") && !Icon::lookup("check").empty());
  REQUIRE(Icon::lookup("not-an-icon").empty() && Icon::lookup("zzz").empty());
  Icon symbol;
  symbol.name = "arrow-right";
  auto image = symbol.present(1, box, t).image;
  REQUIRE(image && image->width == box.w);
  auto data = Icon::from_svg(std::string(Icon::lookup("arrow-right")));
  data.degrees = rotation;
  auto rotated = data;
  REQUIRE(rotated.present(1, box, t).image->bgra != image->bgra);
  auto original = Icon::from_bitmap(image);
  REQUIRE(original.present(1, box, t).image == image);
  Services services;
  services.icons = [&](std::string_view, unsigned, unsigned) {
    return image;
  };
  REQUIRE(symbol.present(1, box, t, &services).image == image);
  symbol.degrees = std::numeric_limits<float>::infinity();
  REQUIRE(symbol.present(1, box, t, &services).image == image);
  REQUIRE(!Icon::from_svg("broken").present(1, box, t).image);
  Avatar avatar;
  REQUIRE(avatar.present(1, box, t).image);
  avatar.name = "Jason Lee";
  REQUIRE(avatar.initials() == "JL");
  avatar.name = "Foo Bar Dar";
  REQUIRE(avatar.initials() == "FB");
  avatar.name = "huacnlee";
  REQUIRE(avatar.initials() == "HU");
  avatar.name = "Élodie";
  REQUIRE(avatar.present(1, box, t).text == "ÉL");
  avatar.name = "ß";
  REQUIRE(avatar.initials() == "SS");
  avatar.image = std::make_shared<gpui::Image>(3, 1, std::vector<unsigned char>{0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2});
  const auto portrait = avatar.present(1, box, t);
  REQUIRE(portrait.text.empty() && portrait.image->width == 1 && portrait.image->bgra.front() == 1);
  AvatarGroup group;
  group.avatars = {avatar, avatar, avatar};
  group.limit = 2;
  group.ellipsis = true;
  gpui::Scene scene;
  group.paint(scene, first, box, t, true);
  REQUIRE(scene.nodes.size() == 3 && scene.nodes.front().text == "⋯" && scene.nodes.back().id == first &&
          scene.nodes[1].bounds.x < 0);
  group.ellipsis = false;
  scene.clear();
  group.paint(scene, first, box, t);
  REQUIRE(scene.nodes.size() == 2 && scene.nodes.front().bounds.x > 0);
  Badge badge;
  REQUIRE(!badge.present(1, box, t));
  badge.count = total;
  badge.color = white;
  REQUIRE(badge.present(1, box, t)->text == "99+" && badge.present(1, box, t)->foreground == 0);
  badge.count = 1;
  badge.color = 0;
  REQUIRE(badge.present(1, box, t)->text == "1" && badge.present(1, box, t)->foreground == white);
  badge.count = 0;
  badge.dot = true;
  REQUIRE(badge.present(1, box, t)->text.empty());
  badge.dot = false;
  badge.image = original;
  REQUIRE(badge.present(1, box, t)->image == image);
  Tag tag;
  tag.text = "new";
  for (auto variant : {TagVariant::primary,
                       TagVariant::secondary,
                       TagVariant::success,
                       TagVariant::info,
                       TagVariant::danger,
                       TagVariant::warning,
                       TagVariant::custom}) {
    tag.variant = variant;
    auto node = tag.present(1, box, t);
    REQUIRE(node.foreground == white || node.foreground == 0);
  }
  tag.rounded = false;
  tag.border = red;
  tag.color = white;
  REQUIRE(tag.present(1, box, t).radius == 0 && tag.present(1, box, t).borderColor == red);
  tag.pill = true;
  tag.outline = true;
  REQUIRE(tag.present(1, box, t).fillOpacity == 0);
}
// gpui-component spinner, progress_circle, skeleton and shimmer
void animations(ThemeTokens t) {
  ProgressCircle arc;
  auto loading = arc.present(1, box, t);
  REQUIRE(loading.image && !loading.range && loading.image->bgra != arc.present(1, box, t, early).image->bgra);
  arc.percent = std::numeric_limits<float>::quiet_NaN();
  arc.label = "Uploading";
  auto empty = arc.present(1, box, t);
  REQUIRE(empty.range->value == 0 && empty.accessibleName == "Uploading");
  arc.percent = std::numeric_limits<float>::infinity();
  auto full = arc.present(1, box, t);
  REQUIRE(full.range->value == 100 && full.range->readOnly && full.image->bgra != empty.image->bgra);
  Spinner spin;
  REQUIRE(spin.present(1, box, t, early).image);
  spin.ease = [](float) {
    return 1 + quarter;
  };
  REQUIRE(spin.turn(early, false) == quarter && spin.turn(early, true) == 0);
  spin.image = Icon{};
  spin.image->name = "check";
  spin.color = red;
  REQUIRE(spin.present(1, box, t, early).image);
  spin.ease = [](float) {
    return std::numeric_limits<float>::infinity();
  };
  REQUIRE(spin.turn(early, false) == 0);
  Skeleton bone{true, quarter};
  REQUIRE(bone.present(1, box, t, middle).opacity < quarter && bone.present(1, box, t, {}).opacity == quarter);
  ShimmerText text{"A long string of text", {}};
  auto before = text.present(1, row, t, early), after = text.present(1, row, t, late);
  REQUIRE(!before.runs.empty() && !after.runs.empty() && before.runs.front().first < after.runs.front().first);
  text.style.reverse = true;
  REQUIRE(text.present(1, row, t, early).runs.front().first == after.runs.front().first);
  text.style.absolute = true;
  text.style.spread = box.w;
  text.style.once = true;
  REQUIRE(!text.present(1, row, t, middle).runs.empty() && !text.style.animating(text.style.duration, false));
  text.style.spread = 0;
  REQUIRE(text.present(1, row, t, middle).runs.empty());
  t.reduced_motion = true;
  REQUIRE(text.present(1, row, t, middle).runs.empty() && bone.present(1, box, t, middle).opacity == quarter);
  arc.percent.reset();
  REQUIRE(arc.present(1, box, t, middle).image->bgra == loading.image->bgra);
}
void rules(const ThemeTokens& t) {
  gpui::Scene scene;
  Separator sep;
  sep.dashed = true;
  sep.label = "or";
  sep.paint(scene, 1, row, t);
  REQUIRE(scene.nodes.size() == 3 && scene.nodes.front().borderStyle == gpui::BorderStyle::dashed);
  sep.vertical = true;
  scene.clear();
  sep.paint(scene, 1, {0, 0, box.w, row.w}, t);
  REQUIRE(scene.nodes.size() == 3 && scene.nodes.front().bounds.w == 1);
  scene.clear();
  sep.label.clear();
  sep.paint(scene, 1, box, t);
  REQUIRE(scene.nodes.size() == 1);
  Marker m;
  m.text = "Today";
  REQUIRE(m.resolved_alignment() == Align::start);
  scene.clear();
  m.paint(scene, 1, row, t);
  REQUIRE(scene.nodes.back().accessibleName == "Today");
  m.variant = Marker::Variant::separator;
  m.loading = Marker::Loading::spinner;
  REQUIRE(m.resolved_alignment() == Align::center);
  scene.clear();
  m.paint(scene, 1, row, t);
  REQUIRE(scene.nodes.size() == 4 && scene.nodes[2].image);
  m.alignment = Align::end;
  m.loading = Marker::Loading::shimmer;
  m.image = Icon{};
  m.image->name = "check";
  scene.clear();
  m.paint(scene, 1, row, t, middle, true);
  REQUIRE(scene.nodes.size() == 3 && scene.nodes.back().bounds.x == 0);
  m.variant = Marker::Variant::border;
  scene.clear();
  m.paint(scene, 1, row, t, middle);
  REQUIRE(scene.nodes.size() == 3 && scene.nodes.back().bounds.x > 0);
}
void pagination(const ThemeTokens& t) {
  PaginationBar bar;
  Pagination model(start_page, total);
  size_t changed = 0;
  model.on_change([&](size_t value) {
    changed = value;
  });
  gpui::Scene scene;
  Services labels;
  labels.translate = [](std::string_view s) {
    return "!" + std::string(s);
  };
  const auto draw = [&] {
    scene = gpui::Scene{};
    bar.paint(scene, model, first, row, viewport, t, false, &labels);
  };
  draw();
  REQUIRE(scene.nodes.front().accessibleName == "!Pagination");
  auto button = std::ranges::find_if(scene.nodes, [](const auto& n) {
    return n.accessibleName == "!More pages";
  });
  REQUIRE(button != scene.nodes.end());
  auto id = button->id;
  Event activate{Kind::activate}, key{Kind::key_down};
  REQUIRE(!bar.handle(activate, 0, model) && bar.handle(activate, id, model));
  draw();
  REQUIRE(bar.expanded() && scene.nodes[id - first].activeDescendant != 0);
  key.code = key_code::escape;
  REQUIRE(bar.handle(key, 0, model) && !bar.expanded());
  draw();
  REQUIRE(scene.focusIntent && scene.focusIntent->id == id && !changed);
  REQUIRE(bar.handle(activate, id, model));
  key.code = key_code::down;
  REQUIRE(bar.handle(key, 0, model));
  key.code = key_code::enter;
  REQUIRE(bar.handle(key, 0, model) && changed == 3);
  activate.click = gpui::KeyboardClick{gpui::KeyboardButton::enter, box};
  REQUIRE(bar.handle(activate, id, model) && !bar.expanded());
  activate.click.reset();
  model = Pagination(changed, total);
  draw();
  REQUIRE(scene.focusIntent && scene.nodes[scene.focusIntent->id - first].selected == true);
  model.on_change([&](size_t value) {
    changed = value;
  });
  REQUIRE(bar.handle(activate, first + 1, model) && changed == 2);
  draw();
  REQUIRE(!bar.handle(activate, first + 4, model));
  auto more = std::ranges::find_if(scene.nodes, [](const auto& n) {
    return n.text == "…";
  });
  REQUIRE(more != scene.nodes.end());
  id = more->id;
  REQUIRE(bar.handle(activate, id, model));
  draw();
  REQUIRE(!bar.handle({Kind::move}, 0, model));
  REQUIRE(bar.handle({Kind::cancel}, 0, model) && !bar.expanded());
  REQUIRE(bar.handle(activate, id, model));
  REQUIRE(bar.handle({Kind::down}, id, model) && bar.expanded());
  REQUIRE(bar.handle({Kind::up}, id, model) && !bar.expanded());
  draw();
  REQUIRE(scene.focusIntent && scene.focusIntent->id == id);
  REQUIRE(bar.handle(activate, id, model));
  draw();
  const auto option = scene.nodes[id - first].activeDescendant;
  REQUIRE(option && !bar.handle({Kind::down}, option, model));
  REQUIRE(bar.handle({Kind::up}, option, model) && !bar.expanded() && changed == 5);
  draw();
  REQUIRE(bar.handle(activate, id, model));
  model.set_compact(true);
  draw();
  REQUIRE(!bar.expanded());
  model.set_compact(false);
  draw();
  REQUIRE(bar.handle(activate, id, model));
  model.set_disabled(true);
  draw();
  REQUIRE(!bar.expanded() && !bar.handle(activate, id, model));
  model.set_disabled(false);
  scene.clear();
  bar.paint(scene, model, first, row, viewport, t, true);
  REQUIRE(scene.nodes[1].bounds.x > scene.nodes.back().bounds.x);
  bool rejected = false;
  try {
    bar.paint(scene, model, 0, row, viewport, t);
  } catch (const std::invalid_argument&) {
    rejected = true;
  }
  REQUIRE(rejected);
}
}  // namespace
void display_controls() {
  auto t = Theme{}.snapshot();
  labels(*t);
  images(*t);
  animations(*t);
  rules(*t);
  pagination(*t);
}
