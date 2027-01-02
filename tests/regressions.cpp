// Each case reproduces a defect found while reviewing the first preview.
#include <map>
#include <random>
#include <thread>

#include <gpui/testing.h>
#ifdef GPUI_HAS_WINDOWS
#include <gpui/d3d11_renderer.h>
#include <gpui/graphics.h>
#endif

#include "branch_cases.h"
#include "counting_text_system.h"
#include "../src/key_codes.h"
#include "../src/markdown_flags.h"
namespace regression_case {
inline constexpr auto row_height = 20;
inline constexpr auto list_height = 200;
inline constexpr auto thumb_x = 99;
inline constexpr auto seed = 7;
inline constexpr auto rounds = 12;
inline constexpr auto viewport = 90;
inline constexpr auto steps = 150;
inline constexpr auto height_limit = 200;
inline constexpr auto batch_limit = 5;
inline constexpr auto offset_limit = 800;
inline constexpr auto focus_id = 77;
inline constexpr auto dialog_id = 5;
inline constexpr auto field_id = 6;
inline constexpr auto token_size = 64;
inline constexpr auto svg_id = 5;
inline constexpr auto locked_id = 6;
inline constexpr auto hidden_id = 7;
inline constexpr auto recent_id = 8;
inline constexpr auto file_id = 9;
inline constexpr auto option_count = 2000;
inline constexpr auto wheel_steps = 40;
inline constexpr auto select_id = 9000;
inline constexpr auto penultimate = 1999;
inline constexpr auto attempts = 20;
inline constexpr auto word_start = 6;
inline constexpr auto word_end = 10;
inline constexpr auto selection_start = 8;
inline constexpr auto selection_end = 11;
inline constexpr auto input_width = 200;
inline constexpr auto wrapped_width = 60.f;
inline constexpr auto unwrapped_width = 300.f;
inline constexpr auto key_count = 60;
inline constexpr auto left = 37;
inline constexpr auto right = 39;
inline constexpr auto sentence_count = 2000;
inline constexpr auto selection_color = 0x447bba;
inline constexpr auto wheel_distance = 5000;
inline constexpr auto overscroll = 1e6;
inline constexpr auto chip_width = 12;
inline constexpr auto chip_height = 16;
inline constexpr auto chip_baseline = 10;
inline constexpr auto large_size = 30;
inline constexpr auto list_width = 100;
inline constexpr auto width = 300;
inline constexpr auto paragraph_count = 400;
inline constexpr auto option_key = 13;
inline constexpr auto large_row = 500;
inline constexpr auto rounding = 1e-9;
inline constexpr auto end_key = 35;
inline constexpr auto home_key = 36;
inline constexpr auto up_key = 38;
inline constexpr auto down_key = 40;
inline constexpr auto space_key = 32;
inline constexpr auto half = 50;
inline constexpr auto near_half = 51;
inline constexpr auto near_end = 90;
inline constexpr auto target = 80;
inline constexpr auto scroller_count = 300;
inline constexpr auto scroller_rows = 200;
inline constexpr auto scroller_height = 400;
inline constexpr auto scroller_top = 10;
inline constexpr auto percent = 100;
inline constexpr auto document_count = 3000;
inline constexpr auto document_parts = 12;
inline constexpr auto field_height = 30;
inline constexpr auto secret_length = 8;
inline constexpr auto cache_limit = gpui::uiDefaults::layoutCacheCapacity;
}  // namespace regression_case
namespace cases {
namespace {
std::vector<Row> numbered(size_t count, double height = regression_case::row_height) {
  std::vector<Row> rows;
  for (Id key = 1; key <= count; ++key)
    rows.push_back({key, height});
  return rows;
}
const MessageRenderers renderers{[](Row row, Rect r) {
                                   return gpui::Element{row.key, r, "row"};
                                 },
                                 900001,
                                 900002};
void hovering() {
  // Moving the pointer over the thumb used to seek to its stale offset.
  MessageScroller list;
  REQUIRE(list.append(numbered(100)));
  gpui::Scene scene;
  list.present(scene, {0, 0, regression_case::list_width, regression_case::list_height}, renderers);
  REQUIRE(list.append(std::array{Row{500, 20}}));
  auto send = [&](Kind kind, float y) {
    return list.handle({kind, regression_case::thumb_x, y}, renderers.thumb_id, renderers);
  };
  REQUIRE(!send(Kind::move, 190) && list.following_tail());
  REQUIRE(send(Kind::up, 190) && list.following_tail());
  // A press before the next frame uses the current rows.
  REQUIRE(send(Kind::down, 195));
  REQUIRE(send(Kind::up, 195) && list.offset() == list.limit());
  REQUIRE(!send(Kind::leave, 0));
  // A collapsed window can report a negative height.
  list.present(scene, {0, 0, regression_case::list_width, -1}, renderers);
}
// Compare random edits with a plain vector of rows.
void random_splices() {
  std::mt19937 random(regression_case::seed);
  auto pick = [&](size_t n) {
    return static_cast<size_t>(random() % n);
  };
  for (int round = 0; round < regression_case::rounds; ++round) {
    MessageScroller list;
    std::vector<Row> model;
    list.resize(regression_case::viewport);
    Id next = 1;
    for (int step = 0; step < regression_case::steps; ++step) {
      const auto start = pick(4) ? pick(model.size() + 1) : model.size();
      const auto removed = pick(std::min<size_t>(4, model.size() - start) + 1);
      std::vector<Row> batch;
      for (auto n = pick(regression_case::batch_limit); n; --n)
        batch.push_back(
            {next++, 1. + static_cast<double>(pick(regression_case::height_limit)) / regression_case::selection_start});
      // Reuse a removed key and sometimes try an existing or repeated one.
      if (removed && !batch.empty() && pick(2))
        batch.front().key = model[start].key;
      const bool rejected = !batch.empty() && !pick(8);
      if (rejected)
        batch.back().key = start && pick(2) ? model[start - 1].key : 0;
      const auto revision = list.generation();
      const auto before = list.visible(0);
      const auto offset = list.offset();
      const bool tail = list.following_tail();
      REQUIRE(list.splice(start, removed, batch) == !rejected);
      if (rejected) {
        REQUIRE(list.generation() == revision && list.offset() == offset);
      } else {
        const auto from = model.begin() + static_cast<ptrdiff_t>(start);
        const auto at = model.erase(from, from + static_cast<ptrdiff_t>(removed));
        model.insert(at, batch.begin(), batch.end());
      }
      const auto shown = list.visible(1e9);
      REQUIRE(list.size() == model.size() && shown.size() == model.size());
      double total = 0;
      for (size_t i = 0; i < model.size(); ++i) {
        REQUIRE(shown[i].row.key == model[i].key);
        REQUIRE(shown[i].row.height == model[i].height);
        total += model[i].height;
      }
      REQUIRE(list.limit() == std::max(0., total - 90));
      REQUIRE(!tail || list.offset() == list.limit());
      // The first visible row keeps its place unless an end was reached.
      if (!rejected && !tail && !before.empty() && list.offset() > 0 && list.offset() < list.limit()) {
        const auto& anchor = before.front();
        const auto same = std::ranges::find(shown, anchor.row.key, [](const auto& v) {
          return v.row.key;
        });
        // A row that shrank out of view keeps its lower edge instead.
        if (same != shown.end() && -anchor.top > same->row.height)
          REQUIRE(std::abs(same->top + same->row.height - std::min(same->row.height, anchor.top + anchor.row.height)) <
                  regression_case::rounding);
        else if (same != shown.end())
          REQUIRE(same->top == anchor.top);
      }
      if (!model.empty()) {
        // Every key must still map to its own row.
        const auto i = pick(model.size());
        REQUIRE(list.jump(model[i].key));
        double top = 0;
        for (size_t k = 0; k < i; ++k)
          top += model[k].height;
        REQUIRE(list.offset() == std::min(top, list.limit()));
      }
      if (!pick(regression_case::batch_limit))
        list.end();
      else
        list.seek(static_cast<double>(pick(regression_case::offset_limit)) / 4);
    }
  }
}
void overflow() {
  constexpr double big = std::numeric_limits<double>::max();
  MessageScroller list;
  REQUIRE(list.append(std::array{Row{1, big}, Row{2, 1}, Row{3, 1}}));
  const auto limit = list.limit();
  REQUIRE(!list.append(std::array{Row{4, big}}) && list.size() == 3);
  REQUIRE(!list.prepend(std::array{Row{4, big}}) && list.size() == 3);
  REQUIRE(list.limit() == limit && !list.jump(4));
  REQUIRE(list.append(std::array{Row{4, 1}}) && list.jump(4));
}
void focus_and_panels() {
  Root root;
  REQUIRE(root.open({9, Layer::popover, {1, 2, 3}}));
  root.focus(regression_case::focus_id, false);
  root.tab();
  REQUIRE(root.focus() == 1);
  root.focus(regression_case::focus_id, false);
  root.tab(true);
  REQUIRE(root.focus() == 3);
  // A throwing callback must not leave the window unable to open panels.
  WindowRoot window;
  const auto owner = std::make_shared<int>();
  Panel panel{{regression_case::dialog_id, Layer::dialog, {regression_case::field_id}}, owner};
  panel.changed = [](DialogChangeReason) {
    throw std::runtime_error("app");
  };
  REQUIRE(window.open(panel).active());
  fails<std::runtime_error>([&] {
    window.deactivate();
  });
  panel.changed = {};
  REQUIRE(window.open(panel).active());
  // The redraw callback can destroy the window that is calling it.
  std::unique_ptr<WindowRoot> doomed;
  int redraws = 0;
  doomed = std::make_unique<WindowRoot>([&, token = std::string(regression_case::token_size, 'x')] {
    if (!doomed)
      return;
    doomed.reset();
    REQUIRE(token == std::string(64, 'x'));
    ++redraws;
  });
  doomed->open(panel);
  REQUIRE(!doomed && redraws == 1);
}
// Submenu items used to be shown without any way to run them.
void submenus() {
  NativeMenuPopup popup;
  auto& menu = popup.menu;
  auto owner = std::make_shared<int>();
  std::vector<unsigned> chosen;
  auto record = [&](unsigned id) {
    chosen.push_back(id);
  };
  menu.add({1,
            "Export",
            true,
            false,
            {{2, "PDF"},
             {3, "Image", true, false, {{4, "PNG"}, {regression_case::svg_id, "SVG", false}}},
             {regression_case::locked_id, "Locked", false, false, {{regression_case::hidden_id, "Hidden"}}}}},
           owner,
           record);
  int plain = 0;
  menu.add({regression_case::recent_id, "Recent", true, false, {{regression_case::file_id, "File"}}}, owner, [&] {
    ++plain;
  });
  REQUIRE(menu.invoke(2) && menu.invoke(4));
  REQUIRE(chosen == std::vector<unsigned>{2, 4});
  REQUIRE(menu.invoke(9) && plain == 1);
  // Submenus, disabled items and items of a disabled submenu do not run.
  for (unsigned id : {1, 3, 5, 6, 7, 8, 10})
    REQUIRE(!menu.invoke(id));
  REQUIRE(chosen.size() == 2 && plain == 1);
  // The drawn menu lists every command below its inactive heading.
  const auto scene = popup.fallback({10, 0, 100, 0}, 20, *Theme{}.snapshot());
  REQUIRE(scene.nodes.size() == 9);
  for (size_t i = 0; i < scene.nodes.size(); ++i) {
    const auto& node = scene.nodes[i];
    REQUIRE(node.id == i + 1 && node.bounds.y == static_cast<float>(i) * 20);
    const bool active = node.id == 2 || node.id == 4 || node.id == 9;
    REQUIRE(node.hitTest == active);
  }
  REQUIRE(scene.nodes[1].bounds.x == 26 && scene.nodes[1].bounds.w == 84);
  REQUIRE(scene.nodes[3].bounds.x == 42);
  owner.reset();
  REQUIRE(!menu.invoke(2) && !menu.invoke(9));
}
void large_select() {
  std::vector<Option> items;
  for (Id key = 1; key <= regression_case::option_count; ++key)
    items.push_back({key, "option"});
  Select select;
  select.reset(items);
  REQUIRE(select.open());
  gpui::Scene scene;
  select.paint(scene, regression_case::select_id, box, view, *Theme{}.snapshot());
  REQUIRE(scene.nodes.size() < 20);
  for (int i = 0; i < regression_case::wheel_steps; ++i)
    REQUIRE(select.handle({Kind::wheel, 0, -1}));
  scene.nodes.clear();
  select.paint(scene, regression_case::select_id, box, view, *Theme{}.snapshot());
  const auto& row = scene.nodes.back();
  REQUIRE(row.setPosition == static_cast<int>(row.id) && row.setSize == 2000);
  REQUIRE(row.setPosition > 20);
  Event click{Kind::up};
  click.code = regression_case::penultimate;
  REQUIRE(select.handle(click) && select.value() == 1999);
  REQUIRE(select.open());
  scene.nodes.clear();
  select.paint(scene, regression_case::select_id, box, view, *Theme{}.snapshot());
  std::ranges::reverse(items);
  select.reset(items);
  std::ranges::reverse(items);
  scene.nodes.clear();
  select.paint(scene, regression_case::select_id, box, view, *Theme{}.snapshot());
  REQUIRE(scene.nodes.front().activeDescendant == regression_case::penultimate);
  REQUIRE(std::ranges::find(scene.nodes, regression_case::penultimate, &gpui::Element::id) != scene.nodes.end());
  constexpr Id wide_id = 0x100000001ULL;
  Select wide;
  wide.reset({{1, "low"}, {wide_id, "high"}});
  REQUIRE(wide.open());
  click.code = static_cast<unsigned>(wide_id);
  REQUIRE(!wide.handle(click) && !wide.value() && wide.expanded());
  REQUIRE(wide.handle(click, wide_id) && wide.value() == wide_id);
  REQUIRE(wide.open() && wide.handle({Kind::activate}, 1) && wide.value() == 1);
  // Choices presents an arbitrary window of its options.
  Choices choices(ChoiceMode::radio);
  choices.reset(items);
  const auto part = choices.present({0, 5, 10, 10}, 10, 3, 2);
  REQUIRE(part.nodes.size() == 2 && part.nodes.front().id == 4);
  REQUIRE(part.nodes.front().bounds.y == 35);
  REQUIRE(choices.present(box, 10, 5000, 2).nodes.empty());
}
// Shows one focusable control and passes every event to it, as a window does.
class ControlView final : public gpui::View {
  std::function<void(const Event&)> receive;
  gpui::Scene content;

 public:
  ControlView(std::function<void(const Event&)> handler, gpui::Scene scene)
      : receive(std::move(handler)), content(std::move(scene)) {}
  gpui::Scene render(float, float, Id) override { return content; }
  void event(const Event& e, Id) override { receive(e); }
};
struct BlankRenderer final : gpui::Renderer {
  void draw(const gpui::Scene&, float) override {}
};
gpui::TestWindow control_window(std::function<void(const Event&)> handler, gpui::Scene scene = {}) {
  if (scene.nodes.empty())
    scene.add({1, box, "control", gpui::Role::button});
  auto root = std::make_shared<ControlView>(std::move(handler), std::move(scene));
  gpui::TestWindow window(std::move(root), std::make_unique<BlankRenderer>(), true);
  REQUIRE(window.run_frame());
  return window;
}
void press(gpui::TestWindow& window, unsigned code, bool held = false) {
  auto e = key(code);
  window.dispatch_event(e);
  if (held) {
    e.repeat = true;
    window.dispatch_event(e);
    e.repeat = false;
  }
  e.kind = Kind::key_up;
  window.dispatch_event(e);
}
void shared_control_events() {
  using namespace regression_case;
  const std::vector<Option> items{{1, "first"}, {2, "second"}};
  Select select;
  select.reset(items);
  REQUIRE(select.open());
  Choices choices(ChoiceMode::toggle_group);
  choices.reset(items);
  SliderState slider{Slider(0, percent), half, {}};
  MessageScroller list;
  list.resize(row_height);
  REQUIRE(list.append(numbered(3)));
  list.seek(0);
  Button button{1, "Action"};
  Switch toggle;
  Checkbox check;
  WindowRoot root;
  auto owner = std::make_shared<int>();
  auto alert = root.open({{dialog_id, Layer::alert, {1, 2}}, owner});
  int completions = 0;
  const auto accept = [&] {
    ++completions;
    return true;
  };
  auto held = key(option_key);
  held.repeat = true;
  REQUIRE(root.route(held, 1, nullptr, accept) && !completions);
  for (auto kind : {Kind::activate, Kind::up}) {
    Event repeated{kind};
    repeated.code = 1;
    repeated.repeat = true;
    button.handle({Kind::down});
    REQUIRE(!button.handle(repeated) && !check.handle(repeated) && !toggle.handle(repeated));
    REQUIRE(!choices.handle(repeated, 1) && !select.handle(repeated) && !select.handle(repeated, 1));
    REQUIRE(!list.handle(repeated, renderers.jump_id, renderers) && !list.following_tail());
    REQUIRE(!root.route(repeated, 1) && alert.active());
  }
  REQUIRE(!button.pressed && select.expanded() && !select.value());
  Event release{Kind::activate};
  release.click = gpui::KeyboardClick{gpui::KeyboardButton::enter, box};
  REQUIRE(button.handle(release) && toggle.handle(release) && check.handle(release) && choices.handle(release, 1));
  REQUIRE(toggle.value.state == check.state && check.state == Check::on && choices.selected(1));
  REQUIRE(!select.handle(release, 1) && select.expanded());
  REQUIRE(!root.route(release, 1) && alert.active());
  REQUIRE(list.handle(release, renderers.jump_id, renderers) && list.following_tail());
  for (bool altgr : {true, false}) {
    auto stroke = key(down_key, altgr);
    stroke.alt = altgr;
    if (!altgr)
      stroke.preference = gpui::InputPreference::characters;
    REQUIRE(!select.handle(stroke) && !choices.handle(stroke, 1) && !slider.handle(stroke, box));
    stroke.code = option_key;
    REQUIRE(!root.route(stroke, 1, nullptr, accept) && !completions && alert.active());
  }
  auto step = key(down_key);
  step.repeat = true;
  REQUIRE(choices.handle(step, 1) && choices.cursor() == 2);
  REQUIRE(slider.handle(step, box) && slider.first == half - slider.mapping.accessible_range(half).step);
  REQUIRE(select.handle(step) && select.handle(key(option_key)) && select.value() == 2);
  REQUIRE(root.route(key(option_key), 1, nullptr, accept) && completions == 1 && alert.active());
}
void keyboard_controls() {
  // A key press arrives as a key event and as an activation on release. Both
  // used to toggle the control.
  for (unsigned code : {regression_case::option_key, regression_case::space_key}) {
    Checkbox check;
    int changes = 0;
    check.changed = [&](Check) {
      ++changes;
    };
    auto window = control_window([&](const Event& e) {
      check.handle(e);
    });
    window.simulate_click({1, 1});
    REQUIRE(changes == 1 && check.state == Check::on);
    press(window, code);
    REQUIRE(changes == 2 && check.state == Check::off);
    press(window, code, true);
    REQUIRE(changes == 3 && check.state == Check::on);

    Choices bold(ChoiceMode::toggle_group);
    bold.reset({{1, "Bold"}});
    auto toolbar = control_window([&](const Event& e) {
      bold.handle(e, 1);
    });
    toolbar.simulate_click({1, 1});
    REQUIRE(bold.selected(1));
    press(toolbar, code);
    REQUIRE(!bold.selected(1));
  }
  // The key code on release used to choose the option with the same ID.
  std::vector<Option> items;
  for (Id id = 1; id <= regression_case::space_key; ++id)
    items.push_back({id, "option"});
  Select select;
  select.reset(items);
  auto window = control_window([&](const Event& e) {
    select.handle(e);
  });
  window.simulate_click({1, 1});
  press(window, regression_case::option_key);
  REQUIRE(select.expanded() && !select.value());
  press(window, regression_case::space_key);
  REQUIRE(select.expanded() && !select.value());
  press(window, regression_case::option_key);
  REQUIRE(!select.expanded() && select.value() == 1);
  // Holding Enter opens the list without accepting an option.
  select.reset(items);
  press(window, regression_case::option_key, true);
  REQUIRE(select.expanded());
  // Pointers and accessibility clients still choose options by their ID.
  Event invoke{Kind::activate};
  invoke.code = regression_case::option_key;
  REQUIRE(select.handle(invoke) && select.value() == 13);
}
void coinciding_thumbs() {
  using namespace regression_case;
  const Slider scale(0, percent);
  auto drag = [&](double start, float from, float to) {
    SliderState range{scale, start, start};
    range.handle({Kind::down, from}, box);
    range.handle({Kind::move, to}, box);
    range.handle({Kind::up, to}, box);
    return std::pair(std::lround(range.first), std::lround(*range.second));
  };
  auto same = [](std::pair<long, long> range, long first, long second) {
    return range.first == first && range.second == second;
  };
  REQUIRE(same(drag(0, 0, target), 0, target));
  REQUIRE(same(drag(half, near_half, target), half, target));
  REQUIRE(same(drag(half, near_half, left), left, half));
  REQUIRE(same(drag(half, half - 1, target), half, target));
  SliderState overlap{scale, half, half};
  int changes = 0;
  overlap.changed = [&](double, std::optional<double>) {
    ++changes;
  };
  for (auto finish : {Kind::up, Kind::cancel}) {
    REQUIRE(!overlap.handle({Kind::down, near_half}, box));
    REQUIRE(!overlap.handle({Kind::move, near_half}, box));
    REQUIRE(!overlap.handle({finish, near_half}, box));
    REQUIRE(!overlap.captured && !overlap.undecided && !changes);
  }
  REQUIRE(!overlap.handle({Kind::down, near_half}, box, true));
  constexpr auto subpixel_drag = .5f;
  REQUIRE(!overlap.handle({Kind::move, half + subpixel_drag}, box, true));
  REQUIRE(overlap.handle({Kind::move, left}, box, true));
  REQUIRE(overlap.first == half && std::lround(*overlap.second) == percent - left && changes == 1);
  SliderState track{scale, half, half};
  REQUIRE(track.handle({Kind::down, target}, box) && std::lround(*track.second) == target);
  REQUIRE(same(drag(half, half, left), left, half));
  REQUIRE(same(drag(percent, near_end, left), left, percent));
  // A thumb stops at the other one instead of pushing past it.
  SliderState range{scale, left, half};
  range.handle({Kind::down, half}, box);
  for (int x : {left, 0})
    range.handle({Kind::move, static_cast<float>(x)}, box);
  REQUIRE(range.active == 1 && range.first == left && *range.second == left);
}
// Records whether the slider destroys its callback during the call.
struct SelfReplacing {
  SliderState* slider;
  std::shared_ptr<int> alive = std::make_shared<int>();
  bool* survived;
  void operator()(double, std::optional<double>) const {
    const std::weak_ptr watch = alive;
    slider->changed = {};
    *survived = !watch.expired();
  }
};
void slider_callbacks() {
  SliderState slider{Slider(0, 1), 0, {}};
  bool survived = false;
  slider.changed = SelfReplacing{&slider, std::make_shared<int>(), &survived};
  REQUIRE(slider.handle({Kind::down, 1}, box) && survived);
}
void separators() {
  NativeMenuPopup popup;
  auto owner = std::make_shared<int>();
  popup.menu.add({1, "Copy"}, owner, [] {});
  popup.menu.add(gpui::MenuItem::separator(), owner, [&] {
    ++*owner;
  });
  popup.menu.add(gpui::MenuItem::submenu("More", {{2, "Item"}}), owner, [] {});
  auto scene = popup.fallback(box, regression_case::row_height, *Theme{}.snapshot());
  REQUIRE(scene.nodes.size() == 4);
  const auto& line = scene.nodes[1];
  REQUIRE(!line.hitTest && !line.tabStop && line.bounds.h == 1 && line.bounds.y == 30);
  REQUIRE(scene.nodes[2].bounds.y == 40);
  // GPUI rejects a frame with an interactive node that lacks an ID.
  control_window([](const Event&) {}, std::move(scene));
  popup.menu.add(gpui::MenuItem::submenu("Nested", {{3, ""}, {4, "Run"}}), owner, [&] {
    ++*owner;
  });
  REQUIRE(!popup.menu.invoke(0) && !popup.menu.invoke(3) && !*owner);
  REQUIRE(popup.menu.invoke(4) && *owner == 1);
  NativeMenuPopup inactive;
  inactive.menu.add({0, "No ID"}, owner, [&] {
    ++*owner;
  });
  inactive.menu.add({1, "No callback"}, owner, std::function<void()>{});
  inactive.menu.add(gpui::MenuItem::submenu("Group", {{2, "No action"}}), owner, std::function<void(unsigned)>{});
  const auto drawn = inactive.fallback(box, regression_case::row_height, *Theme{}.snapshot());
  for (const auto& node : drawn.nodes)
    REQUIRE(!node.hitTest && !node.tabStop);
  for (auto id : {0u, 1u, 2u})
    REQUIRE(!inactive.menu.invoke(id));
  REQUIRE(*owner == 1);
}
void resting_thumb() {
  using namespace regression_case;
  {
    MessageScroller list;
    REQUIRE(list.append(numbered(row_height)));
    gpui::Scene scene;
    const Rect bounds{0, 0, list_width, list_height};
    list.present(scene, bounds, renderers);
    const auto thumb = std::ranges::find(scene.nodes, renderers.thumb_id, &gpui::Element::id);
    REQUIRE(thumb != scene.nodes.end());
    const auto y = thumb->bounds.y + thumb->bounds.h / 2;
    REQUIRE(list.handle({Kind::down, thumb_x, y}, renderers.thumb_id, renderers));
    REQUIRE(list.append(std::array{Row{large_row, row_height}}));
    gpui::Scene next;
    list.present(next, bounds, renderers);
    for (const auto kind : {Kind::move, Kind::up})
      REQUIRE(list.handle({kind, thumb_x, y}, renderers.thumb_id, renderers) && list.following_tail());
    REQUIRE(list.offset() == list.limit() && !list.unread());
  }
  // Clicking the thumb at the end used to scroll up by a rounding error.
  std::mt19937 random(seed);
  size_t clicked = 0;
  for (int round = 0; round < scroller_count; ++round) {
    MessageScroller list;
    std::vector<Row> rows;
    const auto count = 1 + random() % scroller_rows;
    for (Id id = 1; id <= count; ++id)
      rows.push_back({id, row_height + static_cast<double>(random() % list_height) / 3});
    REQUIRE(list.append(rows));
    gpui::Scene scene;
    const auto height = static_cast<float>(list_height + random() % scroller_height);
    list.present(scene, {0, scroller_top, width, height}, renderers);
    const auto thumb = std::ranges::find(scene.nodes, renderers.thumb_id, &gpui::Element::id);
    if (thumb == scene.nodes.end())
      continue;
    ++clicked;
    const auto y = thumb->bounds.y + thumb->bounds.h * static_cast<float>(1 + random() % (percent - 1)) / percent;
    auto send = [&](Kind kind, float at) {
      return list.handle({kind, width, at}, renderers.thumb_id, renderers);
    };
    REQUIRE(send(Kind::down, y) && list.following_tail());
    REQUIRE(send(Kind::up, y) && list.following_tail() && list.offset() == list.limit());
    // Dragging away and back also returns to the end.
    REQUIRE(send(Kind::down, y) && send(Kind::move, y - row_height) && !list.following_tail());
    REQUIRE(send(Kind::up, y) && list.following_tail());
  }
  REQUIRE(clicked > scroller_count / 2);
}
void short_conversation() {
  using namespace regression_case;
  // Scrolling up in a list that fits used to stop it from following new rows.
  MessageScroller list;
  list.resize(list_height);
  REQUIRE(list.append(numbered(2)));
  REQUIRE(list.wheel(-row_height) == -row_height && list.following_tail());
  std::vector<Row> more;
  for (Id id = 3; id <= key_count; ++id)
    more.push_back({id, row_height});
  REQUIRE(list.append(more) && list.offset() == list.limit() && !list.unread());
  REQUIRE(list.wheel(-row_height) == 0 && !list.following_tail());
}
void shrinking_row() {
  using namespace regression_case;
  auto top = [](const MessageScroller& list, Id id) {
    for (const auto& row : list.visible(overscroll))
      if (row.row.key == id)
        return row.top;
    throw std::runtime_error("missing row");
  };
  const std::array small{Row{2, row_height}};
  for (const bool replace : {false, true}) {
    MessageScroller list;
    list.resize(list_height);
    REQUIRE(list.append(numbered(key_count)));
    const std::array large{Row{2, large_row}};
    auto change = [&](std::span<const Row> rows) {
      return replace ? list.splice(1, 1, rows) : list.remeasure(list.generation(), rows);
    };
    REQUIRE(change(large));
    // Only the last part of the large row is in view.
    list.seek(row_height + large_row - row_height);
    REQUIRE(top(list, 3) == row_height && change(small));
    REQUIRE(top(list, 3) == row_height && top(list, 2) == 0);
    // A row that still reaches the view keeps its top in place.
    REQUIRE(change(large));
    list.seek(row_height + 4);
    REQUIRE(change(small) && top(list, 2) == -4);
    const std::array twice{Row{2, 2 * row_height}};
    REQUIRE(change(twice));
    list.seek(2 * row_height);
    REQUIRE(top(list, 3) == row_height && change(small));
    REQUIRE(top(list, 3) == row_height && top(list, 2) == 0);
  }
}
void theme_modes() {
  Theme theme;
  auto tokens = *theme.snapshot();
  tokens.reduced_motion = true;
  tokens.font_size = regression_case::large_size;
  tokens.radius = tokens.spacing = tokens.shadow = 3;
  tokens.border = tokens.disabled = 1;
  theme.set(tokens);
  for (const auto mode : {ThemeMode::dark, ThemeMode::light}) {
    theme.set(mode);
    const auto now = theme.snapshot(), plain = Theme(mode).snapshot();
    REQUIRE(now->reduced_motion && now->font_size == regression_case::large_size);
    REQUIRE(now->radius == 3 && now->spacing == 3 && now->shadow == 3);
    REQUIRE(now->background == plain->background && now->foreground == plain->foreground);
    REQUIRE(now->border == plain->border && now->disabled == plain->disabled);
  }
}
void returning_tail() {
  using namespace regression_case;
  // The list used to stay detached when its end came into view by itself.
  enum class Change { taller_view, shorter_row, removed_rows };
  for (const auto change : {Change::taller_view, Change::shorter_row, Change::removed_rows}) {
    MessageScroller list;
    list.resize(list_height);
    REQUIRE(list.append(numbered(key_count)));
    list.wheel(-row_height);
    REQUIRE(list.append(std::array{Row{large_row, row_height}}));
    REQUIRE(!list.following_tail() && list.unread() == 1);
    if (change == Change::taller_view) {
      list.resize(list_height + row_height);
      REQUIRE(!list.following_tail() && list.unread() == 1);
      list.resize(list_height + 2 * row_height);
    } else if (change == Change::shorter_row) {
      REQUIRE(list.append(std::array{Row{large_row + 1, 1}}));
      const std::array rows{Row{large_row, 1}, Row{key_count, 1}, Row{key_count - 1, 1}};
      REQUIRE(list.remeasure(list.generation(), rows));
    } else {
      REQUIRE(list.splice(key_count - 1, 2, {}));
    }
    REQUIRE(list.following_tail() && !list.unread() && list.offset() == list.limit());
    REQUIRE(list.append(std::array{Row{large_row + 2, row_height}}) && list.offset() == list.limit());
  }
  // A jump keeps its target, even when that is at the end.
  MessageScroller list;
  list.resize(list_height);
  REQUIRE(list.append(numbered(key_count)) && list.jump(key_count));
  REQUIRE(!list.following_tail() && list.offset() == list.limit());
  const auto place = list.offset();
  REQUIRE(list.append(std::array{Row{large_row, row_height}}) && list.offset() == place + row_height);
  REQUIRE(list.append(std::array{Row{large_row + 1, list_height}}) && !list.following_tail());
}
void code_nul() {
  const std::string nul(1, '\0'), shown = "\xef\xbf\xbd";
  for (const auto& [before, after] : {std::pair("`", "`"), std::pair("```\n", "\n```"), std::pair("    ", "\n")}) {
    const auto doc = markdown(before + ("a" + nul + nul + "b" + nul) + after);
    REQUIRE(doc.display.starts_with("a" + shown + shown + "b" + shown));
    REQUIRE(doc.display.find(shown, 2 + 3 * shown.size()) == doc.display.npos);
    REQUIRE(doc.display.find('\0') == doc.display.npos);
    // A Markdown copy keeps the source text.
    REQUIRE(doc.copy({0, 1 + shown.size()}, true) == "a" + nul);
    REQUIRE(doc.copy({1 + shown.size(), 2 + 2 * shown.size()}, true) == nul + "b");
  }
}
void mirrored_slider() {
  using namespace regression_case;
  constexpr double minimum = 1e-200, maximum = 1e200;
  const Slider extreme(minimum, maximum, 0, true);
  REQUIRE(extreme.fraction(minimum) == 0 && extreme.fraction(maximum) == 1);
  REQUIRE(extreme.value(0) == minimum && extreme.value(1) == maximum);
  constexpr auto middle = .5;
  REQUIRE(std::abs(extreme.value(middle) - 1) < rounding);
  REQUIRE(std::abs(extreme.fraction(1) - middle) < rounding);
  const Slider narrow(maximum, std::nextafter(maximum, 2 * maximum), 0, true);
  REQUIRE(narrow.fraction(maximum) == 0 && std::isfinite(narrow.value(middle)));
  // A right-to-left slider was painted from left to right.
  constexpr Rect box{list_width, 0, list_width, row_height};
  const auto theme = *Theme{}.snapshot();
  for (const bool rtl : {false, true})
    for (const bool range : {false, true}) {
      SliderState slider{Slider(0, 1), 0, range ? std::optional{1.} : std::nullopt, {}};
      const auto at = box.x + box.w / 4;
      REQUIRE(slider.handle({Kind::down, at, 1}, box, rtl));
      gpui::Scene scene;
      slider.paint(scene, 1, box, theme, "Volume", rtl);
      const auto center = [&](size_t i) {
        return scene.nodes.at(i).bounds.x + scene.nodes.at(i).bounds.w / 2;
      };
      const auto fill = scene.nodes.at(1).bounds;
      const size_t pressed = range && rtl ? 3 : 2;
      REQUIRE(std::abs(center(pressed) - at) < 1);
      if (range)
        REQUIRE(std::abs(center(5 - pressed) - box.right()) < 1);
      // The fill touches the start of the track, or joins the two thumbs.
      REQUIRE(std::abs(fill.x - (range || rtl ? at : box.x)) < 1);
      REQUIRE(std::abs(fill.right() - (range || rtl ? box.right() : at)) < 1);
    }
}
void code_focus() {
  using namespace regression_case;
  OtpInput mixed(4);
  mixed.set("\uff11\uff12");
  REQUIRE(mixed.edit("3") == OtpInput::Event::change);
  REQUIRE(mixed.edit("\uff14") == OtpInput::Event::complete && mixed.value() == "\uff11\uff1234");
  mixed.set("\u00e9");
  REQUIRE(mixed.edit("12") == OtpInput::Event::change);
  REQUIRE(mixed.edit("3") == OtpInput::Event::complete);
  // A full code used to lose its focus border. So did multibyte characters.
  const auto theme = *Theme{}.snapshot();
  for (const auto& [text, current] : {std::pair<std::string, size_t>{"", 0}, {"12", 2}, {"1234", 3}, {"\u00e9", 1}}) {
    OtpInput otp(4);
    otp.set(text);
    for (const bool focused : {false, true}) {
      gpui::Scene scene;
      otp.paint(scene, dialog_id, {0, 0, list_width, row_height}, theme, focused);
      REQUIRE(scene.nodes.size() == 5 && scene.nodes[0].activeDescendant == dialog_id + 1 + current);
      for (size_t i = 0; i < 4; ++i)
        REQUIRE((scene.nodes.at(i + 1).borderWidth > 1) == (focused && i == current));
    }
  }
}
void removed_unread() {
  using namespace regression_case;
  // The list has key_count rows that were read and three that were not.
  constexpr Id next = key_count + 1;
  const auto unread_after = [&](size_t start, size_t remove, const std::vector<Row>& insert) {
    MessageScroller list;
    list.resize(list_height);
    REQUIRE(list.append(numbered(key_count)));
    list.seek(0);
    REQUIRE(list.append(std::array{Row{next, row_height}, Row{next + 1, row_height}, Row{next + 2, row_height}}));
    REQUIRE(list.unread() == 3 && list.splice(start, remove, insert));
    REQUIRE(!list.following_tail());
    return list.unread();
  };
  const Row added{large_row, row_height}, last{next + 2, row_height};
  REQUIRE(unread_after(key_count, 3, {}) == 0);
  REQUIRE(unread_after(key_count + 2, 1, {}) == 2);
  REQUIRE(unread_after(key_count - 1, 2, {}) == 2);
  REQUIRE(unread_after(key_count - 1, 4, {}) == 0);
  // Changes to rows that were read leave the count alone.
  REQUIRE(unread_after(1, 1, {}) == 3);
  REQUIRE(unread_after(0, 0, {added}) == 3);
  REQUIRE(unread_after(key_count, 0, {added}) == 3);
  // Replacing an unread row keeps it unread, also when a reload keeps its key.
  REQUIRE(unread_after(key_count, 1, {added}) == 3);
  REQUIRE(unread_after(key_count + 1, 0, {added}) == 4);
  REQUIRE(unread_after(key_count - 1, 4, {added, last}) == 1);
  const std::array reordered{Row{key_count, row_height}, Row{next + 1, row_height}, Row{next, row_height}, last};
  MessageScroller list;
  list.resize(list_height);
  REQUIRE(list.append(numbered(key_count)));
  list.seek(0);
  REQUIRE(list.append(std::array{reordered[2], reordered[1], last}));
  REQUIRE(list.splice(key_count - 1, 4, reordered) && list.unread() == 3);
  REQUIRE(list.reconcile(next, added.key) && list.unread() == 3);
  REQUIRE(list.splice(key_count + 1, 1, {}) && list.unread() == 2);
}
void reentrant_copy() {
  TextSelection selection;
  auto first = std::make_shared<Document>();
  first->display = "one";
  auto second = std::make_shared<Document>();
  second->display = "two";
  selection.attach_lazy(0, 1, [&] {
    selection.detach(1);
    selection.detach(2);
    selection.attach(0, 3, first);
    return first;
  });
  selection.attach(1, 2, second);
  REQUIRE(selection.copy({2, 3}, {1, 0}) == "one\ntwo");
  REQUIRE(selection.copy({1, 0}, {2, 3}).empty());
  REQUIRE(selection.copy({3, 0}, {3, 3}) == "one");
}
void held_enter() {
  WindowRoot root;
  auto owner = std::make_shared<int>();
  std::vector<DialogChangeReason> answers;
  auto open = [&] {
    Panel panel{{regression_case::dialog_id, Layer::alert, {1, 2}}, owner};
    panel.changed = [&](DialogChangeReason reason) {
      answers.push_back(reason);
    };
    return root.open(std::move(panel));
  };
  for (const Id button : {1, 2})
    for (const unsigned code : {regression_case::option_key, regression_case::space_key}) {
      const auto alert = open();
      REQUIRE(root.focus().focus(button, true));
      auto press = key(code);
      press.repeat = true;
      REQUIRE(root.route(press, button) && alert.active() && answers.empty());
      press.repeat = false;
      REQUIRE(root.route(press, button) && !alert.active() && answers.size() == 1);
      REQUIRE(answers.front() == (button == 1 ? DialogChangeReason::confirm : DialogChangeReason::cancel));
      answers.clear();
    }
}
void code_indentation() {
  // The spaces that stand for a tab used to map to the end of a later line.
  const auto doc = markdown("1.  \ta = 1;\n    \tb = 2;\n");
  REQUIRE(doc.display == "1.  a = 1;\n b = 2;\n");
  auto raw = [&](std::string_view text) {
    const auto first = doc.display.find(text);
    return doc.copy({first, first + text.size()}, true);
  };
  REQUIRE(raw(" a = 1;") == "  \ta = 1;" && raw(" b = 2;") == "    \tb = 2;");
  REQUIRE(raw("a = 1;\n b = 2;") == "a = 1;\n    \tb = 2;");
  // Source offsets never run backwards.
  const std::vector<std::string> parts{
      "a", " ", "\n", "\n\n", "\t", "    ", "- ", "1. ", "> ", "```\n", "`", "**", "&amp;", std::string(1, '\0')};
  std::mt19937 random(regression_case::seed);
  for (int i = 0; i < regression_case::document_count; ++i) {
    std::string source;
    for (auto n = random() % regression_case::document_parts; n; --n)
      source += parts[random() % parts.size()];
    const auto result = markdown(source);
    REQUIRE(std::ranges::is_sorted(result.source_bytes));
    for (size_t k = 0; k < result.source_ends.size(); ++k)
      REQUIRE(result.source_bytes[k] <= result.source_ends[k]);
  }
}
void highlighting() {
  using namespace std::chrono;
  auto wait = [](Highlighter& worker) {
    const auto until = steady_clock::now() + 5s;
    size_t count = 0;
    while (!(count = worker.dispatch())) {
      REQUIRE(steady_clock::now() < until);
      std::this_thread::sleep_for(1ms);
    }
    return count;
  };
  const auto owner = std::make_shared<int>();
  // Callbacks own UI state, so they must be released on this thread.
  struct Released {
    explicit Released(std::thread::id* out) : where(out) {}
    Released(const Released&) = delete;
    Released& operator=(const Released&) = delete;
    Released(Released&&) = delete;
    Released& operator=(Released&&) = delete;

    std::thread::id* where;
    ~Released() { *where = std::this_thread::get_id(); }
  };
  std::thread::id where;
  auto worker = std::make_unique<Highlighter>(4);
  for (int i = 0; i < regression_case::attempts; ++i) {
    where = {};
    auto state = std::make_shared<Released>(&where);
    REQUIRE(worker->request(1, owner, i, 0, "cpp", std::string(4000, 'x'), [state](auto) {}));
    state.reset();
    // Superseding the request releases the callback without holding the lock.
    REQUIRE(worker->request(1, owner, i, 1, "cpp", "int", [](auto) {}));
    REQUIRE(where == std::this_thread::get_id());
  }
  // Releasing a callback can call back into the highlighter.
  struct Reentrant {
    explicit Reentrant(Highlighter* h) : worker(h) {}
    Reentrant(const Reentrant&) = delete;
    Reentrant& operator=(const Reentrant&) = delete;
    Reentrant(Reentrant&&) = delete;
    Reentrant& operator=(Reentrant&&) = delete;

    Highlighter* worker;
    ~Reentrant() { worker->cancel(3); }
  };
  auto nested = std::make_shared<Reentrant>(worker.get());
  REQUIRE(worker->request(2, owner, 0, 0, "cpp", "int", [nested](auto) {}));
  nested.reset();
  worker->cancel(2);
  // A callback can destroy the highlighter that delivers it.
  worker = std::make_unique<Highlighter>(4);
  for (Id id : {1, 2})
    REQUIRE(worker->request(id, owner, 0, 0, "cpp", "int", [&](auto) {
      worker.reset();
    }));
  const auto until = steady_clock::now() + 5s;
  while (worker) {
    worker->dispatch();
    REQUIRE(steady_clock::now() < until);
  }
  Highlighter another(1);
  REQUIRE(another.request(1, owner, 0, 0, "cpp", "int", [](auto) {}));
  REQUIRE(wait(another) == 1);
}
void markdown_text() {
  const auto doc = markdown("a &amp; b &lt;c&gt; &#65;&#x1F600; [x](https://e.com/?a&amp;b)");
  REQUIRE(doc.display == "a & b <c> A\xf0\x9f\x98\x80 x");
  const auto link = std::ranges::find(doc.nodes, NodeKind::link, &MarkdownNode::kind);
  REQUIRE(link != doc.nodes.end() && link->target == "https://e.com/?a&b");
  // A decoded character maps back to its whole reference.
  REQUIRE(doc.copy({2, 3}, true) == "&amp;");
  REQUIRE(doc.source_bytes.size() == doc.display.size() + 1);
  REQUIRE(doc.source_ends.size() == doc.display.size());
  // Plain text maps byte by byte.
  REQUIRE(doc.copy({4, 5}, true) == "b" && doc.source_bytes[4] == 8 && doc.source_ends[4] == 9);
  REQUIRE(markdown("&copy;&eacute;&nbsp;").display == "\u00a9\u00e9\u00a0");
  REQUIRE(markdown("&NotEqualTilde;").display == "\u2242\u0338");
  REQUIRE(markdown("x&#9;&#10;&#12;&#13;&#X41;y").display == "x\t\n\f\rAy");
  REQUIRE(markdown("a\r\nb").display == "a b");
  REQUIRE(markdown("a  \r\nb").display == "a\nb");
  REQUIRE(markdown("- x\n\n  0. zero").display.find("0. zero") != std::string::npos);
  REQUIRE(markdown("&unknown;").display == "&unknown;");
  constexpr std::string_view replacement = "\ufffd";
  for (auto invalid : {"&#0;", "&#xD800;", "&#x110000;", "&#1;", "&#x7f;"})
    REQUIRE(markdown(invalid).display == replacement);
  REQUIRE(markdown("&#99999999999;").display.size() > 0);
  REQUIRE(markdown(std::string("[a](b\0c)", 8)).display.size() > 0);
  // Ordered lists keep their start number, and nested lists use letters.
  REQUIRE(markdown("3. three\n4. four").display == "3. three\n4. four");
  const auto nested = markdown("1. one\n   1. two\n   2. three\n2. four");
  REQUIRE(nested.display.find("A. two") != std::string::npos);
  REQUIRE(nested.display.find("B. three") != std::string::npos);
  REQUIRE(nested.display.find("2. four") != std::string::npos);
  // Only a list starting at 1 can interrupt the preceding paragraph.
  REQUIRE(markdown("- x\n  1. y\n     27. z").display.find("27. z") != std::string::npos);
  const auto deep = markdown("- x\n  1. y\n\n     27. z");
  REQUIRE(deep.display.find("aa. z") != std::string::npos);
  REQUIRE(markdown("- a\n- b").display == "\u2022 a\n\u2022 b");
  // Overlapping and adjacent styles keep separate runs.
  const auto styled = markdown("**a *b* [c](d)** ~~e~~").present(1, {}, 14);
  auto style = [&](size_t byte) {
    for (const auto& run : styled.runs)
      if (run.first <= byte && byte < run.last)
        return std::array<bool, 4>{run.bold, run.italic, run.strike, run.underline};
    return std::array<bool, 4>{};
  };
  REQUIRE(style(0) == std::array{true, false, false, false});
  REQUIRE(style(2) == std::array{true, true, false, false});
  REQUIRE(style(4) == std::array{true, false, false, true});
  REQUIRE(style(5) == std::array{false, false, false, false});
  REQUIRE(style(6) == std::array{false, false, true, false});
}
#ifdef GPUI_HAS_WINDOWS
std::string sentences(size_t count) {
  std::string text;
  for (size_t i = 0; i < count; ++i)
    text += "line " + std::to_string(i) + ": the quick brown fox\n";
  return text;
}
void compositions(gpui::TextSystem& sys) {
  constexpr auto kana = "\u3042";
  {
    // Accessibility clients can replace the value during a composition.
    Input input(sys, regression_case::input_width);
    input.mark({}, kana, {1, 1});
    REQUIRE(input.handle({Kind::replace_text, 0, 0, "new"}));
    REQUIRE(input.model().text() == "new" && !input.model().composition());
  }
  // Text that replaces a misspelled word also replaces its underline.
  for (const bool commit : {false, true}) {
    Input input(sys, regression_case::input_width);
    input.commit("hello wrld");
    input.misspellings({{regression_case::word_start, regression_case::word_end}});
    REQUIRE(!input.decorations().empty());
    input.select({0, regression_case::word_end});
    input.mark({}, commit ? kana : "", {0, 0});
    if (commit) {
      input.pointer(Kind::down, 0, 0);
      input.pointer(Kind::up, 0, 0);
    }
    REQUIRE(!input.model().composition() && input.decorations().empty());
  }
}
void carets(gpui::TextSystem& sys) {
  Input move(sys, regression_case::input_width, true);
  move.commit("abc def ghi");
  move.select({regression_case::selection_start, regression_case::selection_end});
  REQUIRE(move.transfer(move, 0, Input::Drop::move));
  REQUIRE(move.model().text() == "ghiabc def ");
  REQUIRE(move.model().selection().first == 3 && move.model().selection().last == 3);
  move.select({0, 3});
  REQUIRE(move.transfer(move, 7, Input::Drop::move));
  REQUIRE(move.model().text() == "abc ghidef ");
  REQUIRE(move.model().selection().first == 7);
  REQUIRE(move.undo() && move.model().text() == "ghiabc def ");
  // A password field must not reveal where its words end.
  Input secret(sys, regression_case::input_width, false, true);
  secret.commit("my secret");
  REQUIRE(secret.handle(key(37, true)) && secret.model().selection().first == 0);
  REQUIRE(secret.handle(key(39, true)) && secret.model().selection().first == 9);
  // Moving through paragraphs matches a walk over the complete layout.
  for (const bool wrap : {false, true}) {
    Input input(sys, wrap ? regression_case::wrapped_width : regression_case::unwrapped_width, true, false, wrap);
    input.commit(
        "one two\n\nabc \u05d0\u05d1\u05d2 def\r\n\u05d0\u05d1\n"
        "e\u0301\U0001f600 end\n");
    const auto size = input.model().text().size();
    for (const bool right : {true, false}) {
      const auto start = right ? size_t{} : size;
      input.select({start, start});
      for (size_t i = 0; i < regression_case::key_count; ++i) {
        VisualCarets reference;
        const auto expected = reference.step(input.model().shaped(), input.model().selection().last, right);
        input.handle(key(right ? regression_case::right : regression_case::left));
        REQUIRE(input.model().selection().last == expected);
      }
    }
  }
}
// Navigation and deletion must not shape the paragraphs they do not touch.
void large_documents(gpui::TextSystem& sys) {
  kit_test::CountingTextSystem counter(sys);
  const auto text = sentences(2000);
  for (const bool wrap : {false, true}) {
    Input input(counter, regression_case::width, true, false, wrap);
    input.commit(text);
    const auto newline = text.find('\n');
    input.select({newline, newline});
    input.handle(key(regression_case::right));
    REQUIRE(input.model().selection().last == newline + 1);
    input.handle(key(regression_case::left));
    REQUIRE(input.model().selection().last == newline);
    for (const auto end : {newline - 1, newline + 3}) {
      for (const auto code : {37, 39}) {
        input.select({2, end});
        input.handle(key(code));
        const auto expected = code == 37 ? size_t{2} : end;
        REQUIRE(input.model().selection().first == expected && input.model().selection().last == expected);
      }
    }
    input.select({0, 0});
    input.handle(key(regression_case::left));
    REQUIRE(input.model().selection().last == 0);
    input.select({text.size(), text.size()});
    input.handle(key(regression_case::right));
    REQUIRE(input.model().selection().last == text.size());
    const auto middle = text.find('\n', text.size() / 2) - 3;
    auto shapes = [&](auto action) {
      input.select({middle, middle});
      input.handle({Kind::input, 0, 0, "x"});
      counter.calls = 0;
      action();
      return counter.calls;
    };
    for (unsigned code : {35, 36, 37, 38, 39, 40, 46})
      REQUIRE(shapes([&] {
                input.handle(key(code));
              }) <= 4);
    REQUIRE(shapes([&] {
              input.handle({Kind::backspace});
            }) <= 4);
    REQUIRE(shapes([&] {
              input.handle(key(39, true));
            }) <= 4);
    // Inserted lines move the ones below without changing them.
    REQUIRE(shapes([&] {
              input.commit("a\nb\nc\nd\ne\nf\ng\nh\n");
            }) <= 16);
    REQUIRE(shapes([&] {
              input.undo();
            }) <= 4);
    REQUIRE(shapes([&] {
              const auto last = text.find('\n', middle + 300);
              input.select({middle, last});
              input.commit("");
            }) <= 16);
    // The reused rows agree with a document that was shaped from scratch.
    Input fresh(sys, regression_case::width, true, false, wrap);
    fresh.commit(input.model().text());
    const auto& a = input.model().shaped();
    const auto& b = fresh.model().shaped();
    REQUIRE(std::ranges::equal(a.stops(), b.stops()));
    REQUIRE(a.bounds().h == b.bounds().h);
  }
}
// Painting must only measure the paragraphs in view.
void large_selection(gpui::TextSystem& sys) {
  kit_test::CountingTextSystem counter(sys);
  counter.deferred = true;
  Input input(counter, regression_case::width, true, false, false);
  input.commit(sentences(regression_case::sentence_count));
  const auto size = input.model().text().size();
  constexpr Rect area{10, 20, 300, 100};
  input.viewport_size(area.w, area.h);
  input.misspellings({{0, 4}});
  input.select({0, size});
  input.wheel(-regression_case::wheel_distance);
  REQUIRE(input.scroll_offset() > 5000);
  counter.calls = 0;
  gpui::Scene scene;
  input.paint(scene, 1, area);
  REQUIRE(input.decorations().empty());
  REQUIRE(counter.calls > 0 && counter.calls < 20);
  std::vector<Rect> actual, expected;
  for (const auto& node : scene.nodes)
    if (node.color == regression_case::selection_color)
      actual.push_back(node.bounds);
  // The complete geometry gives the same visible rectangles.
  for (auto r : input.model().shaped().selection(0, size)) {
    r.x += area.x;
    r.y += area.y - input.scroll_offset();
    if (area.intersects(r))
      expected.push_back(r);
  }
  REQUIRE(!expected.empty() && actual == expected);
  // A selection that ends above the view paints nothing.
  input.select({0, 4});
  input.wheel(regression_case::wheel_distance);
  scene.nodes.clear();
  input.paint(scene, 1, area);
  REQUIRE(std::ranges::find(scene.nodes, 0x447bbau, &gpui::Element::color) == scene.nodes.end());
  input.wheel(-regression_case::overscroll);
  REQUIRE(input.decorations().size() == 1);
}
// The cache must hold a document of any length, and let go of a closed one.
void layout_caches(gpui::TextSystem& sys) {
  static_assert(!std::is_copy_constructible_v<gpui::LayoutCache> && !std::is_move_constructible_v<gpui::LayoutCache>);
  kit_test::CountingTextSystem counter(sys);
  gpui::LayoutCache cache(counter);
  std::string source;
  for (size_t i = 0; i < regression_case::paragraph_count; ++i)
    source += "paragraph " + std::to_string(i) + " with enough text to wrap\n\n";
  // A line break after a URL scheme and a wide line each need two layouts.
  source += "a long line before the address https://example.com/path\n\n";
  source += "~~~cpp\nint a_very_long_name_that_does_not_fit = another_very_long_name;\n~~~";
  const auto doc = std::make_shared<const Document>(markdown(source));
  {
    InlineFlow flow(doc);
    float height = 0;
    for (const auto width : {200.f, 180.f, 160.f, 200.f}) {
      flow.layout_all(cache, width);
      height = flow.height();
      counter.calls = 0;
      flow.layout_all(cache, width);
      REQUIRE(counter.calls == 0 && flow.height() == height);
      // A second view reuses them, except the layouts that only decided a break
      // or a width.
      InlineFlow again(doc);
      again.layout_all(cache, width);
      REQUIRE(counter.calls <= 4 && again.height() == height);
    }
    REQUIRE(cache.size() > regression_case::paragraph_count);
    // Two open documents do not evict each other.
    InlineFlow other(doc);
    other.layout_all(cache, regression_case::list_width);
    counter.calls = 0;
    flow.layout_all(cache, regression_case::input_width);
    other.layout_all(cache, regression_case::list_width);
    REQUIRE(counter.calls == 0 && flow.height() == height);
  }
  // Nothing uses the layouts now, so later calls release them.
  const auto kept = cache.shape("kept", regression_case::width);
  for (size_t i = 0; i < 2 * regression_case::paragraph_count; ++i)
    cache.shape("other", regression_case::width);
  REQUIRE(cache.size() == regression_case::cache_limit);
  for (size_t i = 0; i < 2 * regression_case::cache_limit; ++i)
    cache.shape(std::to_string(i), regression_case::width);
  REQUIRE(cache.size() == regression_case::cache_limit);
  REQUIRE(cache.shape("kept", regression_case::width) == kept);
  cache.clear();
  REQUIRE(cache.size() == 0 && cache.shape("kept", regression_case::width) != kept);

  // An explicit capacity is a limit even for layouts in use.
  gpui::LayoutCache pair(counter, 2);
  const auto a = pair.shape("a", regression_case::width);
  const auto b = pair.shape("b", regression_case::width);
  REQUIRE(pair.shape("a", regression_case::width) == a);
  pair.shape("c", regression_case::width);
  REQUIRE(pair.size() == 2 && pair.shape("a", regression_case::width) == a);
  REQUIRE(pair.shape("b", regression_case::width) != b);
  gpui::LayoutCache none(counter, 0);
  REQUIRE(none.shape("a", regression_case::width) != none.shape("a", regression_case::width) && none.size() == 0);

  // Every part of the key counts, also the middle of a long text.
  const std::string text(1000, 'a');
  auto changed = text;
  changed[text.size() / 2] = 'b';
  const auto base = cache.shape(text, regression_case::width);
  const std::vector<std::shared_ptr<const gpui::TextLayout>> different{
      cache.shape(changed, regression_case::width),
      cache.shape(text, regression_case::list_width),
      cache.shape(text, regression_case::width, false),
      cache.shape(text, regression_case::width, true, regression_case::large_size),
      cache.shape(text, regression_case::width, true, gpui::uiDefaults::fontSize, true),
      cache.styled(text, regression_case::width, true, gpui::uiDefaults::fontSize, false, {{0, 1, 20}}),
      cache.styled(text, regression_case::width, true, gpui::uiDefaults::fontSize, false, {{0, 2, 20}})};
  for (size_t i = 0; i < different.size(); ++i) {
    REQUIRE(different[i] != base);
    REQUIRE(std::ranges::count(different, different[i]) == 1);
  }
  REQUIRE(different[0]->stops().back() == text.size());
  REQUIRE(cache.shape(text, regression_case::width) == base);
}
// Fails on request, after a number of layouts.
struct Interrupted final : gpui::TextSystem {
  std::reference_wrapper<gpui::TextSystem> native;
  std::optional<size_t> remaining;
  explicit Interrupted(gpui::TextSystem& base) : native(base) {}
  std::unique_ptr<gpui::TextLayout> shape(
      const std::string& text, float width, bool wrap, float size, bool rtl) override {
    return shape_styled({text, width, wrap, size, rtl, {}});
  }
  std::unique_ptr<gpui::TextLayout> shape_styled(const gpui::ShapingRequest& request) override {
    if (remaining && !(*remaining)--)
      throw std::runtime_error("shape");
    return native.get().shape_styled(request);
  }
};
MarkdownExtensions chips() {
  return {{}, {[](auto, const MarkdownNode& node, auto) -> std::optional<InlineElement> {
            if (node.kind != NodeKind::strong)
              return {};
            constexpr auto baseline = 22;
            constexpr auto height = 30;
            constexpr auto width = 40;
            return InlineElement{"chip", width, height, baseline, {}};
          }}};
}
// The visible part of a flow must equal the same part of a complete layout.
// Returns the distance between both views.
double compare_view(const InlineFlow& flow, const InlineFlow& full, float width, float height, size_t size) {
  constexpr auto tolerance = .1f;
  constexpr Rect everything{0, 0, 1e5f, 1e7f};
  gpui::Scene shown, complete;
  flow.paint(shown, {0, 0, width, height}, 1);
  full.paint(complete, everything, 1);
  std::map<gpui::Id, const gpui::Element*> nodes;
  for (const auto& node : complete.nodes)
    REQUIRE(node.id && nodes.emplace(node.id, &node).second);
  REQUIRE(!shown.nodes.empty());
  const double shift = nodes.at(shown.nodes.front().id)->bounds.y - shown.nodes.front().bounds.y;
  for (const auto& node : shown.nodes) {
    const auto& other = *nodes.at(node.id);
    REQUIRE(node.text == other.text && node.runs == other.runs && node.foreground == other.foreground);
    REQUIRE(node.bounds.x == other.bounds.x && node.bounds.w == other.bounds.w && node.bounds.h == other.bounds.h);
    REQUIRE(std::abs(other.bounds.y - node.bounds.y - shift) < tolerance);
    nodes.erase(node.id);
  }
  // Nothing is missing.
  for (const auto& [id, node] : nodes)
    REQUIRE(node->bounds.y - shift > height - tolerance || node->bounds.y + node->bounds.h - shift < tolerance ||
            node->bounds.x > width - tolerance);
  std::vector<Rect> actual, expected;
  const auto inside = [&](const Rect& r) {
    return r.y + r.h > tolerance && r.y < height - tolerance;
  };
  std::ranges::copy_if(flow.selection({0, size}), std::back_inserter(actual), inside);
  for (auto r : full.selection({0, size})) {
    r.y = static_cast<float>(r.y - shift);
    if (inside(r))
      expected.push_back(r);
  }
  REQUIRE(std::ranges::equal(actual, expected, [](const Rect& a, const Rect& b) {
    return a.x == b.x && a.w == b.w && a.h == b.h && std::abs(a.y - b.y) < tolerance;
  }));
  return shift;
}
void random_views(gpui::TextSystem& sys) {
  constexpr auto final_batch = 7;
  constexpr auto batch_range = 20;
  constexpr auto hit_tolerance = .1f;
  constexpr auto extra_distance = 100;
  constexpr auto scroll_range = 2000;
  constexpr auto height_variation = 500;
  constexpr auto minimum_height = 100;
  constexpr auto width_variation = 600;
  constexpr auto minimum_width = 120;
  constexpr auto minimum_size = 12;
  constexpr auto action_count = 6;
  constexpr auto actions_per_view = 20;
  constexpr auto initial_height = 400;
  constexpr auto block_variation = 60;
  constexpr auto minimum_blocks = 5;
  std::mt19937 random(regression_case::seed);
  const auto pick = [&](size_t limit) {
    return random() % limit;
  };
  constexpr std::array<std::string_view, 6> blocks{
      "short **x**\n\n",
      "an address https://example.com/a/long/path/that/breaks and https://b.example/other for more words\n\n",
      "```cpp\nint a_long_name_for_a_wide_line = another_long_name + yet_another_long_name;\n\nreturn 1;\n```\n\n",
      "| a | b |\n|---|---|\n| 1 | two words |\n\n",
      "# Heading\n\n",
      "\u05d0\u05d1\u05d2 mixed \u4e2d\u6587 \U0001F600 text with **styles** and *more* that goes on until it "
      "wraps\n\n"};
  for (size_t round = 0; round < regression_case::rounds; ++round) {
    std::string source;
    for (auto i = minimum_blocks + pick(block_variation); i > 0; --i)
      source += blocks.at(pick(blocks.size()));
    const auto doc = std::make_shared<const Document>(markdown(source, round % 2 ? chips() : MarkdownExtensions{}));
    const auto size = doc->display.size();
    gpui::LayoutCache cache(sys), reference(sys);
    InlineFlow flow(doc), full(doc);
    TextViewStyle style;
    style.rtl = round % 4 == 3;
    float width = regression_case::width, height = initial_height;
    flow.layout(cache, width, height, style);
    for (size_t step = 0; step < actions_per_view; ++step) {
      switch (pick(action_count)) {
        case 0:
          style.size = static_cast<float>(minimum_size + 4 * pick(3));
          [[fallthrough]];
        case 1:
          width = static_cast<float>(minimum_width + pick(width_variation));
          height = static_cast<float>(minimum_height + pick(height_variation));
          flow.layout(cache, width, height, style);
          break;
        case 2:
          flow.scroll(cache, static_cast<double>(pick(scroll_range)) - scroll_range / 2);
          break;
        case 3:
          flow.scroll_to(cache, static_cast<double>(pick(static_cast<size_t>(flow.height()) + extra_distance)));
          break;
        case 4: {
          const auto byte = full.hit(static_cast<float>(pick(300)), static_cast<float>(pick(5000)));
          const auto caret = flow.reveal(cache, byte);
          REQUIRE(caret.y > -hit_tolerance && caret.y + caret.h < height + hit_tolerance);
          break;
        }
        default: {
          // Measuring must not move the text in view.
          const auto before = flow.selection({0, size});
          flow.measure(cache, pick(batch_range));
          REQUIRE(flow.selection({0, size}) == before);
        }
      }
      full.layout_all(reference, width, style);
      full.wheel(flow.horizontal_offset() - full.horizontal_offset());
      const auto shift = compare_view(flow, full, width, height, size);
      const auto x = static_cast<float>(pick(700)) - 50, y = static_cast<float>(pick(static_cast<size_t>(height) - 4));
      const auto hit = flow.hit(x, y);
      // Rounding can move a point across the edge of a line.
      REQUIRE(std::ranges::any_of(std::array{0.f, -hit_tolerance, hit_tolerance}, [&](float nudge) {
        return hit == full.hit(x, static_cast<float>(y + shift) + nudge);
      }));
    }
    while (flow.measure(cache, final_batch)) {}
    REQUIRE(flow.settled() && flow.height() == full.height());
    flow.scroll_to(cache, 0);
    full.wheel(flow.horizontal_offset() - full.horizontal_offset());
    REQUIRE(compare_view(flow, full, width, height, size) == 0);
  }
}
constexpr auto flow_batch = 50;
constexpr auto caret_tolerance = .01f;
void visible_flows(gpui::TextSystem& sys) {
  constexpr auto scroll_tolerance = .01;
  constexpr auto small_scroll = 5;
  constexpr float height = 200;
  std::string source;
  for (size_t i = 0; i < regression_case::sentence_count; ++i)
    source += "paragraph " + std::to_string(i) + " with enough text to wrap\n\n";
  const auto doc = std::make_shared<const Document>(markdown(source));
  const auto size = doc->display.size();
  kit_test::CountingTextSystem counter(sys);
  gpui::LayoutCache cache(counter);
  InlineFlow flow(doc);
  REQUIRE(flow.measure(cache, small_scroll) == regression_case::sentence_count && !flow.settled());
  REQUIRE(flow.scroll(cache, small_scroll) == small_scroll && flow.reveal(cache, 0) == Rect{});
  flow.scroll_to(cache, small_scroll);
  // The work depends on the view, not on the document.
  const auto calls = [&](auto action) {
    counter.calls = 0;
    action();
    return counter.calls;
  };
  REQUIRE(calls([&] {
            flow.layout(cache, regression_case::width, height);
          }) < 20);
  REQUIRE(calls([&] {
            flow.scroll_to(cache, flow.height() / 2);
          }) < 20);
  REQUIRE(calls([&] {
            flow.layout(cache, regression_case::input_width, height);
          }) < 20);
  REQUIRE(calls([&] {
            flow.scroll(cache, regression_case::overscroll);
          }) < 20);
  // The first paragraph in view stays there when the width or the size changes.
  const auto first_line = [&] {
    const auto byte = flow.hit(0, 1);
    return doc->display.rfind('\n', byte) + 1;
  };
  flow.scroll_to(cache, flow.height() / 3);
  const auto first = first_line();
  REQUIRE(first > 1000);
  TextViewStyle large;
  large.size = regression_case::large_size;
  for (const auto width : {250.f, 90.f, 700.f}) {
    flow.layout(cache, width, height);
    REQUIRE(first_line() == first);
    flow.layout(cache, width, height, large);
    REQUIRE(first_line() == first);
  }
  flow.layout(cache, regression_case::input_width, height);
  flow.scroll(cache, regression_case::overscroll);
  // The end stays in view, and the unused part of a movement is returned.
  REQUIRE(flow.hit(0, height) >= size - 40);
  REQUIRE(flow.scroll(cache, 10) == 10 && flow.scroll(cache, 0) == 0);
  REQUIRE(flow.scroll(cache, -10) == 0 && std::abs(flow.scroll(cache, 15) - 5) < scroll_tolerance);
  REQUIRE(flow.scroll(cache, -regression_case::overscroll) < 0 && flow.offset() == 0);
  REQUIRE(flow.scroll(cache, -10) == -10 && flow.offset() == 0);
  REQUIRE(flow.scroll(cache, 30) == 0 && flow.offset() == 30);
  REQUIRE(flow.scroll(cache, -40) == -10 && flow.offset() == 0);
  fails([&] {
    flow.scroll(cache, std::numeric_limits<double>::quiet_NaN());
  });
  fails([&] {
    flow.scroll_to(cache, inf);
  });
  fails<std::out_of_range>([&] {
    flow.reveal(cache, size + 1);
  });
  // A caret in view does not move it. Others end at the nearest edge.
  const auto start = doc->display.find("paragraph 1000");
  auto caret = flow.reveal(cache, start);
  REQUIRE(std::abs(caret.y + caret.h - height) < caret_tolerance && flow.hit(0, caret.y + 1) == start);
  const auto place = flow.offset();
  REQUIRE(flow.reveal(cache, start) == caret && flow.offset() == place);
  REQUIRE(flow.reveal(cache, doc->display.find("paragraph 900")).y == 0);
  caret = flow.reveal(cache, size);
  REQUIRE(caret.y > 0 && caret.y + caret.h < height + caret_tolerance);

  // Only the paragraphs near the view keep their layouts.
  flow.scroll_to(cache, flow.height() / 2);
  constexpr auto measure_batch = 100;
  while (flow.measure(cache, measure_batch)) {}
  for (size_t i = 0; i < regression_case::sentence_count; ++i)
    cache.shape("other", regression_case::width);
  REQUIRE(cache.size() == regression_case::cache_limit);
  InlineFlow full(doc);
  gpui::LayoutCache reference(sys);
  full.layout_all(reference, regression_case::input_width);
  REQUIRE(flow.settled() && flow.height() == full.height() && full.settled());
  REQUIRE(calls([&] {
            flow.layout(cache, regression_case::input_width, height);
            flow.measure(cache, 100);
          }) == 0);
  REQUIRE(full.scroll(reference, 5) == 5 && full.offset() == 0);
  full.scroll_to(reference, small_scroll);
  REQUIRE(full.offset() == 0 && full.reveal(reference, start).y > 1000);

  const auto empty_doc = std::make_shared<const Document>(markdown(""));
  InlineFlow empty(empty_doc);
  empty.layout(cache, regression_case::width, height);
  empty.scroll_to(cache, small_scroll);
  REQUIRE(empty.settled() && empty.height() == 0 && empty.scroll(cache, 5) == 5 && empty.hit(5, 5) == 0);
  REQUIRE(empty.reveal(cache, 0) == Rect{});
}
void interrupted_flows(gpui::TextSystem& sys) {
  constexpr float height = 200;
  constexpr auto wheel_step = 1000;
  constexpr auto short_lines = 100;
  constexpr auto reentrant_position = 3000;
  constexpr auto reduced_height = 50;
  constexpr auto scroll_position = 1000;
  constexpr auto paragraphs = 200;
  std::string source;
  for (size_t i = 0; i < paragraphs; ++i)
    source += "paragraph " + std::to_string(i) + " with **a** chip\n\n";
  const auto doc = std::make_shared<const Document>(markdown(source, chips()));
  const auto size = doc->display.size();
  Interrupted system(sys);
  InlineFlow flow(doc), full(doc);
  gpui::LayoutCache reference(sys);
  full.layout_all(reference, regression_case::width);
  {
    gpui::LayoutCache cache(system);
    flow.layout(cache, regression_case::width, height);
    flow.scroll_to(cache, scroll_position);
  }
  // A failure at any point keeps the view, and the next call succeeds.
  const auto survives = [&](auto action) {
    for (size_t after = 0; after < 4; ++after) {
      const auto before = flow.selection({0, size});
      const auto total = flow.height();
      gpui::LayoutCache cache(system);
      system.remaining = after;
      fails<std::runtime_error>([&] {
        action(cache);
      });
      system.remaining.reset();
      REQUIRE(flow.selection({0, size}) == before);
      REQUIRE(after > 0 || flow.height() == total);
    }
    compare_view(flow, full, regression_case::width, height, size);
    gpui::LayoutCache cache(system);
    action(cache);
  };
  survives([&](auto& cache) {
    flow.scroll_to(cache, regression_case::wheel_distance);
  });
  survives([&](auto& cache) {
    flow.scroll_to(cache, 0);
  });
  survives([&](auto& cache) {
    flow.reveal(cache, size);
  });
  survives([&](auto& cache) {
    flow.layout(cache, regression_case::input_width, height);
  });
  gpui::LayoutCache cache(system);
  flow.layout(cache, regression_case::width, height);

  // A renderer can lay out, scroll and resize while the flow is painted.
  flow.scroll_to(cache, 0);
  gpui::Scene expected, actual;
  flow.paint(expected, {0, 0, regression_case::width, height}, 1);
  size_t drawn = 0;
  flow.paint(actual,
             {0, 0, regression_case::width, height},
             1,
             [&](const InlineRenderContext& context, const InlineElement& child) {
               if (drawn++ == 0) {
                 REQUIRE(flow.resize_object(doc->objects.begin()->first, 80, 50, 40));
                 flow.layout(cache, regression_case::list_width, reduced_height);
                 flow.scroll_to(cache, reentrant_position);
               }
               return gpui::Element{context.id, context.bounds, child.fallback};
             });
  REQUIRE(drawn > 2 && expected.nodes.size() == actual.nodes.size());
  for (size_t i = 0; i < expected.nodes.size(); ++i)
    REQUIRE(expected.nodes[i].id == actual.nodes[i].id && expected.nodes[i].bounds == actual.nodes[i].bounds);

  // Resized objects count wherever they are: at the top, in view, or far away.
  flow.layout(cache, regression_case::width, height);
  flow.scroll_to(cache, scroll_position);
  while (flow.measure(cache, flow_batch)) {}
  const auto total = flow.height();
  REQUIRE(full.resize_object(doc->objects.begin()->first, 80, 50, 40));
  for (const size_t skip : {60, 40, 199}) {
    const auto byte = std::next(doc->objects.begin(), static_cast<ptrdiff_t>(skip))->first;
    REQUIRE(flow.resize_object(byte, 80, 50, 40) && full.resize_object(byte, 80, 50, 40));
  }
  flow.layout(cache, regression_case::width, height);
  full.layout_all(reference, regression_case::width);
  compare_view(flow, full, regression_case::width, height, size);
  while (flow.measure(cache, flow_batch)) {}
  REQUIRE(flow.height() == full.height() && flow.height() > total);

  // The horizontal range grows with the wide lines that have been laid out.
  source = "```cpp\nint short_line;\n";
  for (size_t i = 0; i < short_lines; ++i)
    source += "x;\n";
  source += "int a_very_long_name_for_a_line = that_does_not_fit_in_the_view + at_all;\n```";
  const auto code = std::make_shared<const Document>(markdown(source));
  InlineFlow wide(code);
  wide.layout(cache, regression_case::list_width, height);
  const auto near_range = wheel_step - wide.wheel(wheel_step);
  while (wide.measure(cache, flow_batch)) {}
  wide.wheel(-wheel_step);
  REQUIRE(wheel_step - wide.wheel(wheel_step) > near_range + 100);
  const auto last = code->display.find("at_all");
  const auto caret = wide.reveal(cache, last);
  REQUIRE(wide.hit(caret.x + 1, caret.y + 2) == last);
  REQUIRE(std::abs(wide.selection({last, last + 1}).at(0).x - caret.x) < caret_tolerance);
}
void compact_edits(gpui::TextSystem& sys) {
  using namespace regression_case;
  constexpr size_t depth = 100;
  constexpr float outer = 320;
  constexpr float height = 120;
  kit_test::CountingTextSystem counter(sys);
  Input input(counter, outer, true);
  input.commit(sentences(depth));
  const gpui::Rect box{0, 0, outer, height};
  auto frame = [&](float w) {
    auto editor = input.present(1, w, height);
    editor.bounds = box;
    gpui::Scene scene;
    input.paint_editor(scene, std::move(editor), 2);
  };
  frame(outer);
  counter.calls = 0;
  frame(outer);
  frame(Input::editor_content(box).w);
  REQUIRE(counter.calls == 0);
  input.select({0, input.model().text().size()});
  input.commit("short");
  const gpui::TextClient& host = input.model();
  REQUIRE(!host.can_undo() && input.model().can_undo());
  REQUIRE(input.undo() && input.model().text() == sentences(depth));
  REQUIRE(input.redo() && input.model().text() == "short");
  Input field(sys, outer);
  for (size_t i = 0; i <= depth; ++i)
    field.commit("a");
  for (size_t i = 0; i < depth; ++i)
    REQUIRE(field.undo());
  REQUIRE(!field.undo() && !field.model().can_undo() && field.model().text() == "a");
  REQUIRE(field.model().can_redo() && field.redo());
  field.mark(gpui::TextRange{0, 1}, "b", {1, 1});
  REQUIRE(!field.redo() && field.undo() && field.model().can_redo());
  field.mark(gpui::TextRange{0, 1}, "b", {1, 1});
  field.mark({}, "cc", {2, 2});
  field.commit("xyz");
  REQUIRE(!field.redo() && field.model().text() == "xyza");
  REQUIRE(field.undo() && field.model().text() == "aa");
  REQUIRE(field.redo() && field.model().text() == "xyza");
  field.mark({}, "c", {1, 1});
  REQUIRE(field.handle({Kind::backspace}) && field.model().text() == "xyza");
}
void flow_regressions(gpui::TextSystem& sys) {
  kit_test::CountingTextSystem counter(sys);
  gpui::LayoutCache cache(counter);
  constexpr float width = 120, height = 100;
  constexpr auto code_length = 120;
  auto code = std::make_shared<const Document>(markdown("~~~cpp\n" + std::string(code_length, 'W') + "\n~~~"));
  InlineFlow wide(code);
  wide.layout(cache, width, height);
  const auto last = code->display.rfind('W');
  const auto caret = wide.reveal(cache, last);
  REQUIRE(caret.x >= 0 && caret.x < width && wide.horizontal_offset() > 0);
  constexpr auto inside_glyph = .5f;
  REQUIRE(wide.hit(caret.x + inside_glyph, caret.y + 1) == last);
  REQUIRE(std::abs(wide.selection({last, last + 1}).at(0).x - caret.x) < caret_tolerance);
  const auto at = wide.horizontal_offset();
  wide.reveal(cache, last - 1);
  REQUIRE(wide.horizontal_offset() == at);
  REQUIRE(wide.reveal(cache, 0).x == 0 && wide.horizontal_offset() == 0);
  for (const auto gap : {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(), -100.f}) {
    TextViewStyle bad;
    bad.line_gap = gap;
    const auto old = wide.height();
    fails([&] {
      wide.layout(cache, width, height, bad);
    });
    REQUIRE(wide.height() == old);
  }

  auto lines = std::make_shared<Document>();
  constexpr auto line_count = 12;
  for (int i = 0; i < line_count; ++i)
    lines->display += "x\n";
  InlineFlow scroll(lines);
  scroll.layout(cache, width, height);
  constexpr double distance = 500;
  const auto spare = scroll.scroll(cache, distance);
  constexpr auto offset_tolerance = .001;
  REQUIRE(std::abs(scroll.offset() + spare - distance) < offset_tolerance);
  REQUIRE(std::abs(scroll.offset() + height - scroll.height()) < offset_tolerance);
  REQUIRE(std::abs(scroll.scroll(cache, -distance) + spare) < offset_tolerance);
  REQUIRE(scroll.offset() == 0);
  while (scroll.measure(cache, 1)) {}
  const auto total = scroll.height();
  scroll.scroll_to(cache, total / 2);
  REQUIRE(std::abs(scroll.offset() - total / 2) < offset_tolerance);
  constexpr auto tall_sentences = 20;
  auto tall = std::make_shared<const Document>(markdown(sentences(tall_sentences) + "\n\n**chip**", chips()));
  InlineFlow growing(tall);
  REQUIRE(growing.resize_object(tall->objects.begin()->first, 40, 300, 22));
  growing.layout(cache, width, height);
  const auto estimated = growing.height();
  const auto remaining = growing.scroll(cache, regression_case::overscroll);
  REQUIRE(growing.height() > estimated);
  REQUIRE(std::abs(growing.offset() + remaining - regression_case::overscroll) < offset_tolerance);

  constexpr auto linked_sentences = 1000;
  auto links =
      std::make_shared<const Document>(markdown("[example](https://example.com)\n\n" + sentences(linked_sentences)));
  InlineFlow colors(links);
  colors.layout(cache, width, height);
  while (colors.measure(cache, flow_batch)) {}
  const auto measured = colors.height();
  cache.clear();
  counter.calls = 0;
  TextViewStyle style;
  constexpr auto link_color = 0xabcdef;
  style.link = link_color;
  constexpr auto text_color = 0x123456;
  style.foreground = text_color;
  colors.layout(cache, width, height, style);
  REQUIRE(colors.settled() && colors.height() == measured && counter.calls == 0);
  gpui::Scene scene;
  colors.paint(scene, {0, 0, width, height}, 1);
  REQUIRE(scene.nodes.front().foreground == style.foreground);
  REQUIRE(scene.nodes.front().runs.at(0).color == style.link);

  auto doc = std::make_shared<const Document>(markdown("**x** and **y**", chips()));
  const auto byte = doc->objects.rbegin()->first;
  InlineFlow objects(doc);
  constexpr auto layout_width = 400;
  constexpr auto replacement_width = 90;
  constexpr auto original_width = 50;
  REQUIRE(objects.resize_object(byte, original_width, 30, 22));
  objects.layout(cache, layout_width, height);
  const auto check = [&](float expected, bool resize) {
    gpui::Scene target;
    size_t count = 0;
    objects.paint(
        target, {0, 0, layout_width, height}, 1, [&](InlineRenderContext context, const InlineElement& child) {
          if (++count == 1) {
            if (resize)
              REQUIRE(objects.resize_object(byte, replacement_width, 30, 22));
          } else {
            REQUIRE(context.bounds.w == expected && child.width == expected);
          }
          return gpui::Element{context.id, context.bounds, child.fallback};
        });
    REQUIRE(count == 2);
  };
  check(original_width, true);
  Interrupted broken(sys);
  broken.remaining = 0;
  gpui::LayoutCache failed(broken);
  fails<std::runtime_error>([&] {
    objects.layout(failed, layout_width, height);
  });
  check(original_width, false);
  REQUIRE(objects.settled());
  objects.layout(cache, layout_width, height);
  check(replacement_width, false);

  std::vector<gpui::LayoutCache::Value> held;
  cache.clear();
  const auto lookup = [&](unsigned i) {
    constexpr auto layout_width_px = 200;
    constexpr auto font_size = 15;
    gpui::TextRun run{0, 1, font_size};
    run.color = i + 1;
    return cache.styled("x", layout_width_px, false, font_size, false, {run});
  };
  constexpr auto color_count = 512;
  for (unsigned i = 0; i < color_count; ++i)
    held.push_back(lookup(i));
  counter.calls = 0;
  for (unsigned i = 0; i < held.size(); ++i)
    REQUIRE(lookup(i) == held[i]);
  REQUIRE(counter.calls == 0 && held.front() != held.back());
}
void inline_flows(gpui::TextSystem& sys) {
  struct Refusing final : gpui::TextSystem {
    std::unique_ptr<gpui::TextLayout> shape(const std::string&, float, bool, float, bool) override {
      throw std::runtime_error("shape");
    }
  };
  MarkdownExtensions ext{
      {}, {[](auto, const MarkdownNode& node, auto) -> std::optional<InlineElement> {
        if (node.kind != NodeKind::link)
          return {};
        return InlineElement{
            "x", regression_case::chip_width, regression_case::chip_height, regression_case::chip_baseline, {}};
      }}};
  const auto doc = std::make_shared<const Document>(markdown("one\n\ntwo [x](y) three\n\nfour", ext));
  REQUIRE(doc->display == "one\ntwo x three\nfour");
  gpui::LayoutCache cache(sys);
  InlineFlow flow(doc);
  REQUIRE(flow.hit(0, 0) == 0);
  flow.layout_all(cache, regression_case::width);
  const auto height = flow.height();
  // The nearest paragraph receives the hit, including outside the text.
  for (const size_t start : {0, 4, 16}) {
    const auto row = flow.selection({start, start + 1}).at(0);
    REQUIRE(flow.hit(0, row.y + row.h / 2) == start);
  }
  REQUIRE(flow.hit(0, -50) == 0 && flow.hit(0, 1000) == 16);
  // A new font size changes the runs, and the old size restores them.
  TextViewStyle large;
  large.size = regression_case::large_size;
  flow.layout_all(cache, regression_case::width, large);
  REQUIRE(flow.height() > height);
  flow.layout_all(cache, regression_case::width);
  REQUIRE(flow.height() == height);
  // A failed layout keeps the last one.
  Refusing refusing;
  gpui::LayoutCache broken(refusing);
  fails<std::runtime_error>([&] {
    flow.layout_all(broken, regression_case::list_width);
  });
  REQUIRE(flow.height() == height && flow.hit(0, 1000) == 16);
  // A renderer can resize the object that it draws.
  gpui::Scene scene;
  auto render = [&](const InlineRenderContext& context, const InlineElement& child) {
    REQUIRE(flow.resize_object(8, child.width + 10, child.height, child.baseline));
    return gpui::Element{context.id, context.bounds, child.fallback};
  };
  flow.paint(scene, view, 1, render);
  REQUIRE(scene.nodes.size() == 4 && scene.nodes[2].accessibleName == "x");
  REQUIRE(scene.nodes[2].bounds.w == 12);
  // The new size waits for the next layout.
  scene.nodes.clear();
  flow.paint(scene, view, 1);
  REQUIRE(scene.nodes.size() == 4 && scene.nodes[2].bounds.w == 12);
  flow.layout_all(cache, regression_case::width);
  REQUIRE(flow.selection({8, 9}).at(0).w == 22);
}
#endif
#ifdef GPUI_HAS_WINDOWS
void masked_geometry(gpui::TextSystem& sys) {
  using namespace regression_case;
  // Positions used to follow the hidden glyphs instead of the asterisks.
  const std::string mask(secret_length, '*');
  const auto shown = sys.shape(mask, width, false);
  for (std::string_view letter : {"i", "W", "\xd0\x96", "\xf0\x9f\x98\x80"}) {
    Input secret(sys, width, false, true);
    std::string text;
    for (int i = 0; i < secret_length; ++i)
      text += letter;
    secret.commit(text);
    REQUIRE(secret.present(1, width, list_height).text == mask);
    REQUIRE(secret.candidate() == shown->caret(secret_length));
    const auto x = shown->caret(4).x;
    secret.pointer(Kind::down, x, 1);
    secret.pointer(Kind::up, x, 1);
    REQUIRE(secret.model().selection().first == 4 * letter.size() && secret.candidate().x == x);
    REQUIRE(secret.handle(key(right)) && secret.candidate() == shown->caret(5));
    REQUIRE(secret.handle(key(right, false, true)));
    const auto& shape = secret.model().shaped();
    REQUIRE(shape.selection(0, text.size()) == shown->selection(0, secret_length));
    REQUIRE(shape.lines().front().last == text.size());
    REQUIRE(shape.runs().front().glyphs.back().cluster == text.size() - letter.size());
    REQUIRE(shape.baseline() == shown->baseline());
    fails<std::out_of_range>([&] {
      shape.caret(text.size() + 1);
    });
  }
}
void alternate_graph(gpui::TextSystem& sys) {
  using namespace regression_case;
  Input words(sys, width);
  words.commit("one two");
  auto arrow = key(left, true);
  arrow.alt = true;
  REQUIRE(!words.handle(arrow) && words.model().selection().first == words.model().text().size());
  arrow.alt = false;
  REQUIRE(words.handle(arrow) && words.model().selection().first == 4);
  // AltGr arrives as Ctrl+Alt. It used to select all or undo before the letter.
  for (const unsigned code : {'A', 'Z', 'Y'}) {
    Input input(sys, width);
    input.commit("one ");
    input.commit("two ");
    auto stroke = key(code, true);
    stroke.alt = true;
    REQUIRE(!input.handle(stroke));
    Event letter{Kind::input};
    letter.text = "\xc4\x85";
    REQUIRE(input.handle(letter) && input.model().text() == "one two \xc4\x85");
    REQUIRE(input.handle(key('A', true)) && input.model().selection().first == 0);
  }
}
void wrapped_line_ends(gpui::TextSystem& sys) {
  using namespace regression_case;
  // Long documents keep one layout for each paragraph.
  std::string document = "alpha beta gamma delta epsilon zeta";
  for (int i = 0; i < option_count; ++i)
    document += "\nrow";
  for (const auto& text : {std::string("alpha beta gamma delta epsilon zeta"), std::string(key_count, 'a'), document}) {
    Input input(sys, list_width, true);
    input.focus(true);
    input.commit(text);
    input.viewport_size(list_width, list_height);
    const auto rows = input.model().shaped().lines();
    REQUIRE(rows.size() > 2 && rows[0].next == rows[1].first);
    const auto second = rows[1].first;
    auto on_first_row = [&] {
      gpui::Scene scene;
      input.paint(scene, field_id, {0, 0, list_width, list_height});
      const auto& drawn = scene.nodes.back().bounds;
      REQUIRE(drawn.w == 1 && drawn.x == input.candidate().x && drawn.right() <= list_width);
      return input.model().selection().first == second && drawn.y == rows[0].top;
    };
    // End stays on its line however often it is pressed.
    input.select({0, 0});
    REQUIRE(input.handle(key(end_key)) && on_first_row());
    input.viewport_size(list_width, rows[0].height);
    input.focus(false);
    input.focus(true);
    REQUIRE(input.candidate().y == rows[0].top && input.scroll_offset() == 0);
    input.viewport_size(list_width, list_height);
    REQUIRE(input.handle(key(end_key)) && on_first_row());
    REQUIRE(input.handle(key(home_key)) && input.model().selection().first == 0);
    // So does a click beside the line.
    const auto middle = rows[0].top + rows[0].height / 2;
    input.handle(key(end_key));
    const auto place = input.candidate();
    input.select({0, 0});
    input.pointer(Kind::down, place.x + 1, middle);
    input.pointer(Kind::up, place.x + 1, middle);
    REQUIRE(on_first_row() && input.candidate() == place);
    // Vertical movement starts from the line that shows the caret.
    REQUIRE(input.handle(key(down_key)) && input.candidate().y == rows[1].top);
    REQUIRE(input.handle(key(up_key)) && input.candidate().y == rows[0].top);
    // Another change shows the same offset on the lower line.
    input.select({0, 0});
    REQUIRE(input.handle(key(end_key)) && on_first_row());
    input.select({second, second});
    REQUIRE(!on_first_row() && input.candidate().y == rows[1].top);
    // Extending a selection covers exactly the first line.
    input.select({0, 0});
    REQUIRE(input.handle(key(end_key, false, true)));
    REQUIRE(input.model().selection().first == 0 && input.model().selection().last == second);
    REQUIRE(input.candidate().y == rows[0].top);
    // Typing at the end of the line inserts at the same offset.
    input.select({0, 0});
    input.handle(key(end_key));
    Event letter{Kind::input};
    letter.text = "x";
    REQUIRE(input.handle(letter) && input.model().text()[second] == 'x');
  }
  // Home moves to the left edge, where a line of right-to-left text ends.
  std::string hebrew;
  for (int i = 0; i < key_count; ++i)
    hebrew += "\xd7\xa9";
  Input input(sys, list_width, true);
  input.commit(hebrew);
  const auto rows = input.model().shaped().lines();
  input.select({2, 2});
  for (int i = 0; i < 2; ++i) {
    REQUIRE(input.handle(key(home_key)) && input.model().selection().first == rows[1].first);
    REQUIRE(input.candidate().y == rows[0].top && input.candidate().x < 1);
  }
}
void sideways_fields(gpui::TextSystem& sys) {
  using namespace regression_case;
  for (bool multiline : {false, true}) {
    const std::string raw = "a\r\nb";
    const auto expected = multiline ? raw : "ab";
    Input field(sys, width, multiline);
    field.commit(raw);
    REQUIRE(field.model().text() == expected);
    field.select({0, expected.size()});
    Event typed{Kind::input};
    typed.text = raw;
    REQUIRE(field.handle(typed) && field.model().text() == expected);
    typed.kind = Kind::replace_text;
    REQUIRE(field.handle(typed) && field.model().text() == expected);
    field.select({0, expected.size()});
    field.mark({}, raw, {4, 4});
    REQUIRE(field.model().text() == expected && field.model().selection().last == expected.size());
  }
  Input marked(sys, width);
  marked.mark({}, "a\r\nb", {4, 4});
  REQUIRE(marked.handle(key(option_key)) && marked.model().text() == "ab");
  REQUIRE(marked.model().selection().first == 2);
  marked.mark({}, "\U0001f600\nx", {2, 4});
  REQUIRE(marked.model().selected_text() == "x");
  marked.cancel();
  REQUIRE(marked.model().text() == "ab");
  fails<std::out_of_range>([&] {
    marked.mark({}, "a\n", {2, 1});
  });
  Input rtl(sys, list_width);
  const std::string hebrew = "אבגדהוזחטיכלמנסעפצקרשתאבגדהוזחטיכלמנסעפצקרשת";
  rtl.commit(hebrew);
  rtl.select({0, 0});
  const auto presented = rtl.present(field_id, list_width, field_height);
  REQUIRE(presented.text == hebrew && presented.runs.size() == 1 && presented.runs[0].last == hebrew.size());
  const auto rendered =
      sys.shape_styled({presented.text, list_width, false, presented.fontSize, false, presented.runs});
  REQUIRE(rtl.horizontal_offset() > 0 && rtl.candidate().x < list_width);
  REQUIRE(std::abs(rendered->caret(0).x - rtl.candidate().x) < 1);
  const Rect field{left, 0, list_width, field_height};
  // The last node is the caret of a focused field without a selection.
  auto caret = [&](Input& input) {
    gpui::Scene scene;
    input.paint(scene, field_id, field);
    const auto& node = scene.nodes.back();
    REQUIRE(node.bounds.w == 1 && field.intersects(node.bounds));
    REQUIRE(node.bounds.x >= field.x && node.bounds.right() <= field.right());
    REQUIRE(node.bounds.x == field.x + input.candidate().x);
    return scene;
  };
  const std::string text = "a long value that does not fit into the field";
  for (const bool masked : {false, true}) {
    Input input(sys, list_width, false, masked);
    input.focus(true);
    std::string value;
    for (int i = 0; i < percent; ++i)
      value += "Ж";
    input.commit(value);
    const auto display = masked ? std::string(percent, '*') : value;
    auto edit = input.present(field_id, list_width, field_height);
    REQUIRE(edit.text == display && edit.runs.size() == 1 && edit.runs.front().object);
    REQUIRE(input.horizontal_offset() > 0 && input.candidate().x < list_width);
    auto shown = sys.shape_styled({edit.text, list_width, false, edit.fontSize, false, edit.runs});
    REQUIRE(std::abs(shown->caret(display.size()).x - input.candidate().x) < 1);
    gpui::Scene painted;
    edit.bounds = field;
    input.paint_editor(painted, std::move(edit), field_id + 1);
    REQUIRE(painted.nodes.size() == 3 && !painted.nodes.front().paintText);
    const auto& content = painted.nodes[1];
    REQUIRE(content.clip == Input::editor_content(field));
    REQUIRE(content.text == display && content.clip && content.bounds.x < field.x);
    REQUIRE(painted.nodes.back().bounds.right() <= content.clip->right());
    const auto scene = caret(input);
    REQUIRE(scene.nodes[1].text == display);
    const auto offset = input.horizontal_offset();
    const auto hit = input.model().shaped().hit(offset + 1, 1);
    REQUIRE(input.hit_test(1, 1) == hit);
    input.pointer(Kind::down, 1, 1);
    input.pointer(Kind::up, 1, 1);
    REQUIRE(hit > 0 && input.model().selection().first == hit);
    input.select({0, 0});
    REQUIRE(input.present(field_id, list_width, field_height).runs.empty() && input.horizontal_offset() == 0);
  }
  for (const bool multiline : {false, true}) {
    Input input(sys, list_width, multiline, false, false);
    input.focus(true);
    input.commit(text);
    // A caller that paints the text itself sees it from its start.
    REQUIRE(input.horizontal_offset() == 0 && input.candidate().x > list_width);
    auto scene = caret(input);
    const auto offset = input.horizontal_offset();
    REQUIRE(offset > 0 && scene.nodes[1].bounds.x == field.x - offset);
    REQUIRE(scene.nodes[1].bounds.right() >= field.right() && scene.nodes[1].clip == field);
    // Clicks and underlines use the scrolled position.
    const auto x = input.candidate().x;
    input.pointer(Kind::down, x, 1);
    input.pointer(Kind::up, x, 1);
    REQUIRE(input.model().selection().first == text.size());
    input.misspellings({{0, 1}, {text.size() - 1, text.size()}});
    REQUIRE(input.decorations().front().x < 0 && input.decorations().back().x < list_width);
    REQUIRE(input.handle(key(36)) && input.horizontal_offset() == 0);
    caret(input);
    for (size_t i = 0; i < text.size(); ++i) {
      REQUIRE(input.handle(key(right)));
      caret(input);
    }
    // The field scrolls back when the remaining text fits.
    input.select({4, text.size()});
    input.commit("");
    REQUIRE(input.horizontal_offset() == 0);
    caret(input);
  }
  // Only the row of the caret limits the range in a long document.
  Input document(sys, list_width, true, false, false);
  std::string rows;
  for (int i = 0; i < paragraph_count; ++i)
    rows += text + "\nshort\n";
  document.focus(true);
  document.commit(rows);
  document.select({text.size(), text.size()});
  caret(document);
  REQUIRE(document.horizontal_offset() > 0);
  REQUIRE(document.handle(key(right)) && document.horizontal_offset() == 0);
  // Wrapped fields never scroll sideways.
  Input wrapped(sys, list_width, true);
  wrapped.focus(true);
  wrapped.commit(text);
  gpui::Scene scene;
  wrapped.paint(scene, field_id, view);
  REQUIRE(wrapped.horizontal_offset() == 0);
}
#endif
}  // namespace
void bounded_history(gpui::TextSystem& sys) {
  constexpr float width = 320;
  constexpr size_t limit = Input::Model::history_bytes, block = limit * 3 / 8, pastes = 4, row = 64;
  auto filled = [](char c, size_t size) {
    std::string text(size, c);
    for (size_t i = row - 1; i < size; i += row)
      text[i] = '\n';
    return text;
  };
  Input input(sys, width, true, false, false);
  const auto& text = input.model().text();
  auto replace = [&](std::string value) {
    input.select({0, text.size()});
    input.commit(std::move(value));
  };
  // Undone insertions move their text to the redo side of the history.
  for (size_t i = 0; i < pastes; ++i)
    input.commit(filled('a', block));
  while (input.undo()) {}
  REQUIRE(text.empty());
  size_t steps = 0;
  while (input.redo())
    ++steps;
  REQUIRE(steps == limit / block && text == filled('a', block) + filled('a', block));
  // Replacements keep the newest steps.
  for (const char c : {'b', 'c', 'd', 'e'})
    replace(filled(c, block));
  REQUIRE(input.undo() && text == filled('d', block));
  REQUIRE(input.undo() && text == filled('c', block));
  REQUIRE(!input.undo() && !input.model().can_undo());
  REQUIRE(input.redo() && input.redo() && !input.redo() && text == filled('e', block));
  // A single step above the limit can still be undone and repeated.
  const auto large = filled('f', limit + block);
  replace(large);
  replace("x");
  REQUIRE(input.undo() && text == large && !input.model().can_undo());
  REQUIRE(input.redo() && text == "x");

  // Only the growing group pushes the preceding replacement over budget.
  // Use distinct bytes so replay in the wrong order cannot pass.
  constexpr size_t headroom = 2048, count = 128, alphabet_size = 26;
  std::string letters;
  for (size_t i = 0; i < count; ++i)
    letters += static_cast<char>('a' + i % alphabet_size);
  replace(filled('g', limit - headroom));
  input.clear_history();
  replace(letters);
  REQUIRE(input.handle({Kind::backspace}) && input.undo() && text == letters);
  REQUIRE(input.model().can_undo());
  for (size_t i = 0; i < count; ++i)
    REQUIRE(input.handle({Kind::backspace}));
  REQUIRE(text.empty() && !input.model().can_redo());
  REQUIRE(input.undo() && text == letters && !input.model().can_undo());
  REQUIRE(input.redo() && text.empty());
  REQUIRE(input.undo());
  input.select({0, 0});
  const auto forward = key(key_code::del);
  for (size_t i = 0; i < count; ++i)
    REQUIRE(input.handle(forward));
  REQUIRE(text.empty() && input.undo() && text == letters);
  REQUIRE(input.redo() && text.empty());
  input.commit("x");

  gpui::Event type{Kind::input};
  type.text = "y";
  REQUIRE(input.handle(type));
  input.clear_history();
  REQUIRE(text == "xy" && !input.model().can_undo() && !input.undo());
  const gpui::TextClient& host = input.model();
  REQUIRE(!host.can_undo());
  // Typing that continues a forgotten group starts a new step.
  REQUIRE(input.handle(type) && text == "xyy");
  REQUIRE(input.undo() && text == "xy" && input.model().can_redo());
  input.clear_history();
  REQUIRE(!input.redo());
  input.mark({}, "z", {1, 1});
  input.clear_history();
  REQUIRE(input.model().composition() && input.model().can_undo());
  input.commit("z");
  REQUIRE(text == "xyz" && input.undo() && text == "xy");
}
void password_history(gpui::TextSystem& sys) {
  constexpr float width = 320;
  Input secret(sys, width, false, true);
  const auto& text = secret.model().text();
  const gpui::TextClient& host = secret.model();
  auto forgotten = [&] {
    return !secret.model().can_undo() && !secret.model().can_redo() && !host.can_undo() && !host.can_redo();
  };
  secret.commit("hunter2");
  REQUIRE(forgotten());
  secret.select({0, text.size()});
  secret.commit("");
  REQUIRE(forgotten() && !secret.undo() && !secret.redo() && text.empty());
  gpui::Event type{Kind::input}, undo{Kind::key_down};
  type.text = "a";
  undo.code = 'Z';
  undo.control = true;
  for (size_t i = 0; i < 3; ++i)
    REQUIRE(secret.handle(type) && forgotten());
  REQUIRE(secret.handle({Kind::backspace}) && secret.handle({Kind::backspace}) && forgotten());
  REQUIRE(!secret.handle(undo) && text == "a");
  // Undo still cancels an unfinished composition.
  secret.mark(gpui::TextRange{0, 1}, "b", {1, 1});
  REQUIRE(text == "b" && secret.undo() && text == "a" && forgotten());
  secret.mark(gpui::TextRange{0, 1}, "b", {1, 1});
  secret.commit("c");
  REQUIRE(text == "c" && forgotten() && !secret.undo());
}
#ifdef MD_FLAG_NO_TABLE_PADDING
// Count parser work independently of how many nodes Kit chooses to keep.
size_t visited_cells(const std::string& source, unsigned flags) {
  size_t visits = 0;
  MD_PARSER parser{};
  parser.flags = flags;
  parser.enter_block = [](MD_BLOCKTYPE type, void*, void* data) {
    if (type == MD_BLOCK_TD)
      ++*static_cast<size_t*>(data);
    return 0;
  };
  parser.leave_block = [](MD_BLOCKTYPE, void*, void*) {
    return 0;
  };
  parser.enter_span = parser.leave_span = [](MD_SPANTYPE, void*, void*) {
    return 0;
  };
  parser.text = [](MD_TEXTTYPE, const MD_CHAR*, MD_SIZE, void*) {
    return 0;
  };
  REQUIRE(md_parse(source.data(), static_cast<MD_SIZE>(source.size()), &parser, &visits) == 0);
  return visits;
}
#endif
void shared_helpers() {
  // Showing a span moves the offset no further than needed.
  struct Shown {
    double first, last, offset;
  };
  constexpr double content = 100, height = 20;
  constexpr std::array spans{Shown{30, 35, 15}, Shown{20, 25, 15}, Shown{10, 15, 10}, Shown{100, 200, 80}};
  Scrollbar bar;
  bar.resize(content, height);
  for (const auto& span : spans) {
    bar.show(span.first, span.last);
    REQUIRE(bar.offset() == span.offset);
  }

  constexpr Id panel = 7;
  Choices tabs(ChoiceMode::tabs);
  REQUIRE(!tabs.selection());
  tabs.reset({{1, "one", true}, {2, "two", false, panel}});
  REQUIRE(tabs.selection() && tabs.selection()->id == 2 && tabs.active_panel() == panel);
  tabs.reset({{1, "one", true}});
  REQUIRE(!tabs.selection() && !tabs.active_panel() && !tabs.cursor());
  tabs.cancel();
  REQUIRE(!tabs.cursor());

  // Negative time does not rewind a switch.
  constexpr Time quarter{40};
  constexpr float middle = .5f, later = .75f;
  Switch toggle{{Check::on}, middle};
  gpui::Scene scene;
  toggle.paint(scene, 1, box, "toggle", {}, -quarter);
  REQUIRE(toggle.position == middle);
  toggle.paint(scene, 1, box, "toggle", {}, quarter);
  REQUIRE(toggle.position == later);
}
void sparse_tables() {
  const auto cells = [](const Document& doc) {
    return static_cast<size_t>(std::ranges::count(doc.nodes, NodeKind::cell, &MarkdownNode::kind));
  };
  const auto small = markdown("| a | b | c |\n|---|---|---|\n| 1 |\n| | **2** |\n| | | |\n\nend");
  REQUIRE(small.display == "a\tb\tc\n1\t\t\n\t2\t\n\t\t\nend" && cells(small) == 12);
  // MD4C suppresses very sparse tables above 32 columns as paragraphs.
  constexpr size_t columns = 32, rows = 256, allowance = 1024, bytes_per_cell = 8;
  std::string source = "|";
  for (size_t i = 0; i < columns; ++i)
    source += "h|";
  source += "\n|";
  for (size_t i = 0; i < columns; ++i)
    source += "-|";
  source += '\n';
  for (size_t i = 0; i < rows; ++i)
    source += "x\n";
#ifdef MD_FLAG_NO_TABLE_PADDING
  REQUIRE(visited_cells(source, MD_FLAG_TABLES) == columns * rows);
  REQUIRE(visited_cells(source, gpui_kit::detail::markdown_flags) == rows);
#endif
  source += "||\n| | y |\n\nend";
  const auto doc = markdown(source);
  // Rows keep their content without the missing cells. Blank rows disappear.
  REQUIRE(cells(doc) == columns + rows + allowance + source.size() / bytes_per_cell + 2);
  REQUIRE(doc.display.ends_with("\nx\nx\n\ty\nend"));
  REQUIRE(static_cast<size_t>(std::ranges::count(doc.display, '\n')) == rows + 2);
  REQUIRE(doc.copy({doc.display.size() - 3, doc.display.size()}, true) == "end");
  // An omitted row must not take a separator from the row above.
  source.resize(source.find('x'));
  for (size_t i = 0; i < rows; ++i)
    source += "|\n";
  const auto blank = markdown(source);
  REQUIRE(cells(blank) == columns + allowance + source.size() / bytes_per_cell);
  REQUIRE(blank.nodes.back().display.last == blank.display.size() && blank.source_ends.size() == blank.display.size());
}
void compact_storage() {
  using namespace regression_case;
  constexpr size_t bytes = 65536;
  const auto doc = markdown(std::string(bytes, 'x'));
  REQUIRE(doc.source_bytes.storage_bytes() + doc.source_ends.storage_bytes() < bytes);
  REQUIRE(doc.source_bytes[bytes] == bytes && doc.source_ends[bytes - 1] == bytes);
  auto it = doc.source_bytes.begin();
  REQUIRE(*it++ == 0 && *it == 1);
  bool rejected = false;
  try {
    (void)doc.source_ends.at(bytes);
  } catch (const std::out_of_range&) {
    rejected = true;
  }
  REQUIRE(rejected);
  SourceOffsets offsets;
  offsets.append(0, 0, true);
  offsets.append(2, 1, false);
  offsets.append(1, 3, true);
  offsets.pop_back();
  REQUIRE(offsets[1] == 1);
  offsets.pop_back();
  offsets.pop_back();
  REQUIRE(offsets.empty());

  std::vector<Option> options{{1, "one"}, {2, "two"}};
  const auto* storage = options.data();
  Choices choices(ChoiceMode::select);
  choices.reset(std::move(options));
  REQUIRE(choices.items().data() == storage);
  Select select;
  select.reset(choices.items());
  try {
    select.reset({{1, "duplicate"}, {1, "duplicate"}});
    REQUIRE(false);
  } catch (const std::invalid_argument&) {
    REQUIRE(select.open());
  }
  MessageScroller list;
  list.resize(list_height);
  REQUIRE(list.append(numbered(key_count)));
  list.wheel(-row_height);
  const std::array extra{Row{key_count + 1, row_height}};
  REQUIRE(list.append(extra));
  const auto generation = list.generation();
  const std::array replacement{Row{key_count + 1, 2 * row_height}};
  REQUIRE(list.splice(key_count, 1, replacement));
  REQUIRE(list.unread() == 1 && list.generation() != generation);
  REQUIRE(!list.remeasure(generation, extra));
  const std::array invalid{Row{key_count + 1, 0}};
  REQUIRE(!list.splice(key_count, 1, invalid));
  REQUIRE(list.unread() == 1);
}
#ifdef GPUI_HAS_WINDOWS
void private_shaping(gpui::TextSystem& sys) {
  struct MasksOnly final : gpui::TextSystem {
    std::reference_wrapper<gpui::TextSystem> native;
    explicit MasksOnly(gpui::TextSystem& system) : native(system) {}
    size_t calls = 0;
    std::unique_ptr<gpui::TextLayout> shape(
        const std::string& text, float width, bool wrap, float size, bool rtl) override {
      ++calls;
      REQUIRE(text.find_first_not_of('*') == text.npos);
      return native.get().shape(text, width, wrap, size, rtl);
    }
  } system(sys);
  Input secret(system, regression_case::width, false, true);
  for (const auto* part : {"abc", "e\u0301", "\U0001f600"}) {
    gpui::Event type{Kind::input};
    type.text = part;
    REQUIRE(secret.handle(type));
  }
  const std::string hidden = "abce\u0301\U0001f600";
  REQUIRE(secret.model().text() == hidden);
  REQUIRE(secret.present(1, regression_case::width, regression_case::list_height).text == "*****");
  secret.mark({}, "\u3042", {1, 1});
  secret.cancel();
  REQUIRE(secret.model().text() == hidden);
  secret.select({0, hidden.size()});
  secret.commit("");
  REQUIRE(system.calls > 0 && !secret.undo() && secret.model().text().empty());
}
void adaptive_text() {
  constexpr size_t samples = 256, long_line = 17000, caret_length = 8192;
  constexpr float width = 320, height = 100;
  auto system = adaptive_windows_text();
  kit_test::CountingTextSystem counter(*system);
  TextCache cache(counter);
  auto held = cache.shape("held", width);
  REQUIRE(cache.shape("held", width) == held && cache.stats().hits == 1);
  for (size_t i = 0; i < samples; ++i)
    cache.shape(std::to_string(i), width);
  REQUIRE(cache.size() == TextCache::entry_limit && cache.stats().evictions > 0);
  REQUIRE(held->original_text() == "held");
  counter.calls = 0;
  REQUIRE(cache.shape("held", width) == held && counter.calls == 0);
  REQUIRE(cache.shape("held", width + 1) != held && counter.calls == 1);
  std::weak_ptr<const gpui::TextLayout> released = held;
  held.reset();
  REQUIRE(released.expired());
  REQUIRE(cache.shape("held", width)->original_text() == "held" && counter.calls == 2);
  for (size_t i = 0; i < samples; ++i)
    cache.shape("tiny", width);
  REQUIRE(cache.size() == 1);
  constexpr size_t large_count = 24;
  for (size_t i = 0; i < large_count; ++i)
    cache.layout_line(std::string(long_line, 'x') + std::to_string(i));
  REQUIRE(cache.size() > 1 && cache.size() < large_count && cache.stats().bytes <= TextCache::byte_limit);
  cache.clear();
  REQUIRE(!cache.size() && !cache.stats().bytes);
  const auto plain = cache.shape("text", width);
  REQUIRE(cache.styled(
              "text", width, true, gpui::uiDefaults::fontSize, false, {{0, 4, gpui::uiDefaults::fontSize, true}}) !=
          plain);
  auto doc = std::make_shared<Document>();
  doc->display = sentences(samples);
  InlineFlow flow(doc);
  flow.layout_all(cache, width);
  const auto full = cache.size();
  flow.layout(cache, width, height);
  REQUIRE(cache.size() < full && flow.height() > height);
  flow.layout_all(cache, width);
  REQUIRE(cache.size() == full);
  VisualCarets carets;
  auto big = system->shape(std::string(caret_length, 'W'), width, false);
  REQUIRE(carets.edge(*big, false) == 0 && carets.storage_bytes() > 0);
  carets.clear();
  REQUIRE(!carets.storage_bytes());
  LayoutTree tree;
  gpui::Layout root;
  root.display = gpui::Display::column;
  for (size_t i = 1; i <= samples; ++i) {
    gpui::Layout child;
    child.style = {width, 1, 0};
    child.element = gpui::Element{i, {}, "row"};
    root.children.push_back(std::move(child));
  }
  REQUIRE(tree.compose(root, width, height).nodes.size() == samples);
  root.children.resize(2);
  constexpr auto frames = 10;
  for (int i = 0; i < frames; ++i)
    REQUIRE(tree.compose(root, width, height).nodes.size() == 2);
  tree.clear();
  REQUIRE(tree.compose(root, width, height).nodes.back().id == 2);
}
void row_retirement(gpui::TextSystem& sys) {
  constexpr size_t lines = 9000, repeats = 160;
  kit_test::CountingTextSystem counter(sys);
  counter.deferred = true;
  Input input(counter, regression_case::width, true, false, false);
  const auto data = sentences(lines);
  input.commit(data);
  const auto& shape = input.model().shaped();
  const auto first = data.find('\n') + 1;
  const auto initial = shape.caret(first);
  for (auto pos = first; pos < data.size();) {
    (void)shape.caret(pos);
    pos = data.find('\n', pos) + 1;
  }
  counter.calls = 0;
  REQUIRE(shape.caret(first) == initial && counter.calls == 1);
  const auto last = data.rfind('\n', data.size() - 2) + 1;
  const auto end = shape.caret(last);
  counter.calls = 0;
  for (size_t i = 0; i < repeats; ++i)
    REQUIRE(shape.caret(first) == initial);
  REQUIRE(counter.calls == 0);
  // An old line outside the smaller working set must be shaped again.
  const auto middle = data.find('\n', data.size() / 2) + 1;
  (void)shape.caret(middle);
  REQUIRE(counter.calls == 1 && shape.caret(last) == end);
}
void sprite_limits() {
  gpui::D3D11Session session(gpui::Mode::warp);
  auto renderer = session.create_renderer(regression_case::width, regression_case::list_height);
  RendererCache cache(*renderer);
  auto& atlas = renderer->sprite_atlas();
  const auto base = atlas.texture_bytes();
  const unsigned side = atlas.max_dimension();
  constexpr unsigned strip = 64, rounds = 96;
  auto bitmap = [](unsigned w, unsigned h) -> gpui::Bitmap {
    constexpr unsigned char opaque = 255;
    return std::make_shared<gpui::Image>(w, h, std::vector<unsigned char>(size_t{4} * w * h, opaque));
  };
  auto add = [&](unsigned i) {
    return cache.sprite(std::to_string(i), gpui::TextureKind::color, [&] {
      return bitmap(side + 1, strip);
    });
  };
  const auto old = add(0);
  REQUIRE(add(0).id == old.id && cache.stats().hits == 1);
  fails<std::length_error>([&] {
    constexpr size_t oversized_key = 8192;
    cache.sprite(std::string(oversized_key, 'x'), gpui::TextureKind::color, [&] {
      return bitmap(1, 1);
    });
  });
  for (unsigned i = 1; i <= rounds; ++i)
    add(i);
  REQUIRE(!atlas.valid(old) && cache.stats().bytes <= RendererCache::sprite_bytes && cache.stats().entries > 1);
  for (unsigned i = 0; i < rounds; ++i)
    add(rounds);
  REQUIRE(cache.stats().entries == 1);
  fails<std::length_error>([&] {
    cache.sprite("too large", gpui::TextureKind::color, [&] {
      return bitmap(2 * side, 2 * side);
    });
  });
  fails([&] {
    cache.sprite("empty", gpui::TextureKind::color, [] {
      return gpui::Bitmap{};
    });
  });
  cache.trim();
  REQUIRE(cache.stats().bytes == base && !cache.stats().entries);
  fails<std::logic_error>([&] {
    cache.sprite("1", gpui::TextureKind::color, [&] {
      add(1);
      return bitmap(1, 1);
    });
  });
  cache.trim();
  for (unsigned i = 0; i <= RendererCache::sprite_limit; ++i)
    cache.sprite(std::to_string(i), gpui::TextureKind::color, [&] {
      return bitmap(1, 1);
    });
  REQUIRE(cache.stats().entries == RendererCache::sprite_limit);
  cache.begin_frame(rounds);
  gpui::Scene scene;
  scene.add({1, {0, 0, regression_case::width, regression_case::row_height}, "stable"});
  std::vector<unsigned char> pixels;
  cache.render_into(scene, pixels);
  const auto reference = pixels;
  constexpr auto frames = 10;
  for (int i = 0; i < frames; ++i)
    cache.render_into(scene, pixels);
  REQUIRE(pixels == reference && cache.stats().entries == 0);
  auto packed = [&](std::string name) {
    return cache.sprite(std::move(name), gpui::TextureKind::color, [&] {
      return bitmap(side, side);
    });
  };
  const auto first = packed("first");
  const auto second = packed("second");
  REQUIRE(!atlas.valid(first) && atlas.valid(second) && cache.stats().entries == 1);
  gpui::SpriteAtlas standalone;
  RendererCache separate(standalone);
  fails<std::logic_error>([&] {
    separate.render_into(scene, pixels);
  });
  for (unsigned i = 0; i < rounds; ++i)
    separate.sprite(std::to_string(i), gpui::TextureKind::color, [&] {
      return bitmap(side + 1, strip);
    });
  REQUIRE(!standalone.contains("0") && standalone.texture_bytes() <= RendererCache::sprite_bytes);
  REQUIRE(separate.remove(std::to_string(rounds - 1)) && !separate.remove("0"));
  separate.trim();
  REQUIRE(standalone.texture_bytes() == base);
}
#endif
void shared_highlights() {
  Highlighter service;
  auto owner = std::make_shared<int>();
  const std::string code = "int answer = 42;";
  auto request = [&](size_t revision) {
    const HighlightSpan* storage = nullptr;
    REQUIRE(service.request(1, owner, revision, 1, "cpp", code, [&](auto result) {
      REQUIRE(!result.empty());
      storage = result.data();
    }));
    const auto limit = std::chrono::steady_clock::now() + 5s;
    while (!service.dispatch()) {
      REQUIRE(std::chrono::steady_clock::now() < limit);
      std::this_thread::yield();
    }
    return storage;
  };
  for (size_t i = 0; i < flow_defaults::highlight_capacity; ++i)
    request(i);
  REQUIRE(service.stats().entries == flow_defaults::highlight_capacity);
  const auto* last = request(flow_defaults::highlight_capacity);
  constexpr size_t repeats = 96;
  for (size_t i = 0; i < repeats; ++i)
    REQUIRE(request(flow_defaults::highlight_capacity) == last);
  const auto stats = service.stats();
  REQUIRE(stats.entries == 1 && stats.hits == repeats && stats.evictions == flow_defaults::highlight_capacity);
  service.clear_cache();
  REQUIRE(!service.stats().entries && !service.stats().bytes);
  request(1);
  REQUIRE(service.stats().entries == 1);
}

void overlay_bounds() {
  constexpr Rect viewport{11, 17, 83, 51};
  for (auto corner : {Corner::top_left, Corner::bottom_right})
    REQUIRE(corner_position(0, 0, viewport.w * 2, viewport.h * 2, viewport, corner) == viewport);
  for (auto side : {Placement::top, Placement::right}) {
    REQUIRE(position(viewport, viewport, viewport.w * 2, viewport.h * 2, side).bounds == viewport);
    const auto empty = position(viewport, viewport, -1, -1, side);
    REQUIRE(empty.bounds.w == 0 && empty.bounds.h == 0);
  }
}
#ifdef GPUI_HAS_WINDOWS
void flow_boundaries(gpui::TextSystem& sys) {
  const auto doc = std::make_shared<const Document>(markdown("one\n\ntwo\n\nthree"));
  InlineFlow flow(doc);
  TextCache cache(sys);
  flow.layout(cache, regression_case::width, 1);
  flow.measure(cache, doc->display.size());
  const auto second = doc->display.find("two");
  const auto boxes = flow.selection({0, 1});
  REQUIRE(!boxes.empty());
  const auto line = boxes.front().h;
  flow.layout(cache, regression_case::width, line);
  flow.reveal(cache, second);
  const auto visible = flow.selection({second, second + 1});
  REQUIRE(!visible.empty());
  const auto box = visible.front();
  REQUIRE(flow.hit(box.x, box.y + box.h / 2) == second);
  flow.scroll_to(cache, flow.height());
  REQUIRE(flow.hit(0, line / 2) == doc->display.find("three"));
  flow.scroll_to(cache, 0);
  REQUIRE(flow.scroll(cache, -line) == -line && flow.offset() == 0);
}
#endif
void regressions() {
  overlay_bounds();
  shared_highlights();
  compact_storage();
  sparse_tables();
  shared_helpers();
  shared_control_events();
  keyboard_controls();
  coinciding_thumbs();
  slider_callbacks();
  separators();
  resting_thumb();
  short_conversation();
  shrinking_row();
  held_enter();
  theme_modes();
  mirrored_slider();
  code_focus();
  removed_unread();
  reentrant_copy();
  returning_tail();
  code_nul();
  code_indentation();
  hovering();
  random_splices();
  overflow();
  focus_and_panels();
  submenus();
  large_select();
  highlighting();
  markdown_text();
#ifdef GPUI_HAS_WINDOWS
  const auto sys = gpui::windows_text();
  flow_boundaries(*sys);
  private_shaping(*sys);
  adaptive_text();
  row_retirement(*sys);
  sprite_limits();
  masked_geometry(*sys);
  alternate_graph(*sys);
  wrapped_line_ends(*sys);
  sideways_fields(*sys);
  compositions(*sys);
  carets(*sys);
  large_documents(*sys);
  large_selection(*sys);
  layout_caches(*sys);
  random_views(*sys);
  visible_flows(*sys);
  interrupted_flows(*sys);
  compact_edits(*sys);
  bounded_history(*sys);
  password_history(*sys);
  flow_regressions(*sys);
  inline_flows(*sys);
#endif
}
}  // namespace cases
