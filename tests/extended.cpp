#include <gpui_kit/kit.h>
#include "require.h"

#include <array>
#include <iomanip>
#include <iostream>
#include <limits>
#include <numeric>
#include <sstream>
#include <thread>
#ifdef GPUI_HAS_WINDOWS
#include "drag_payload.h"
#endif
namespace control_case {
using namespace std::chrono_literals;
inline constexpr auto center = 90;
inline constexpr auto child_height = 100;
inline constexpr auto max_height = 50.f;
inline constexpr auto right_margin = 6;
inline constexpr auto top_margin = 8;
inline constexpr auto column_gap = 4.f;
inline constexpr auto layout_height = 220;
inline constexpr auto aspect = 2.f;
inline constexpr auto layout_width = 320;
inline constexpr auto canvas = 200;
inline constexpr auto limit = 10;
inline constexpr auto beyond_unit = 2.;
inline constexpr auto beyond_range = 1000.;
inline constexpr auto invalid_limit = 8;
inline constexpr auto half = .5;
inline constexpr auto anchor_pos = 200;
inline constexpr auto track_height = 20;
inline constexpr auto slider_limit = 103;
inline constexpr auto step = 5;
inline constexpr auto tolerance = .001;
inline constexpr auto quarter = 25;
inline constexpr auto percentage = 100;
inline constexpr auto slider_id = 10;
inline constexpr auto toggle_id = 20;
inline constexpr auto switch_width = 44;
inline constexpr auto switch_height = 22;
inline constexpr auto option_count = 12;
inline constexpr auto key_presses = 9;
inline constexpr auto down = 40;
inline constexpr auto select_id = 55;
inline constexpr auto escape = 27;
inline constexpr auto half_pixel = .5f;
inline constexpr auto focus_id = 100;
inline constexpr auto popover = 6;
inline constexpr auto popover_item = 7;
inline constexpr auto tooltip_id = 40;
inline constexpr auto tooltip_y = 250;
inline constexpr auto tooltip_width = 50;
inline constexpr auto anchor_size = 20;
inline constexpr auto poll_limit = 200;
inline constexpr auto poll_delay = 5ms;
inline constexpr auto code_id = 19;
inline constexpr auto control_height = 40;
inline constexpr auto otp_id = 20;
inline constexpr auto first_panel = 11;
inline constexpr auto second_panel = 12;
inline constexpr auto third_panel = 13;
inline constexpr auto timeout = 500ms;
inline constexpr auto fade = 200ms;
inline constexpr auto half_alpha = .5f;
inline constexpr auto toast_base = 100;
inline constexpr auto selection_id = 5;
inline constexpr auto width = 500;
inline constexpr auto tick = 100ms;
inline constexpr auto screen_width = 400;
inline constexpr auto screen_height = 300;
inline constexpr auto frame = 50ms;
inline constexpr auto row_cycle = 7;
inline constexpr auto initial_offset = 300.25;
inline constexpr auto tall = 38.75;
inline constexpr auto short_row = 18.25;
inline constexpr auto budget = 64;
inline constexpr auto measure_cycle = 11;
inline constexpr auto half_transition = .5f;
inline constexpr auto samples = 101;
inline constexpr auto scroll_step = 12.5;
inline constexpr auto median = 50;
inline constexpr auto p95 = 95;
inline constexpr auto list_width = 200;
inline constexpr auto height = 400;
inline constexpr auto thumb_x = 199;
inline constexpr auto outside_y = 450;
inline constexpr auto line_count = 300;
inline constexpr auto caret = 17;
inline constexpr auto after_caret = 18;
inline constexpr auto editor_width = 240;
inline constexpr auto input_id = 50;
inline constexpr auto editor_height = 140;
inline constexpr auto wide_input = 90;
inline constexpr auto right = 39;
inline constexpr auto left = 37;
inline constexpr auto word_end = 5;
inline constexpr auto mouse_x = 65;
inline constexpr auto input_width = 70;
inline constexpr auto up = 38;
inline constexpr auto home = 36;
inline constexpr auto end = 35;
inline constexpr auto narrow_width = 40;
inline constexpr auto secret_width = 100;
inline constexpr auto secret_end = 7;
inline constexpr auto text_width = 250;
inline constexpr auto font_size = 12;
inline constexpr auto sheet_item = 5;
inline constexpr auto input_height = 32;
inline constexpr auto bidi_width = 300;
inline constexpr auto view_width = 200;
inline constexpr auto chip_width = 40;
inline constexpr auto chip_height = 20;
inline constexpr auto baseline = 15;
inline constexpr auto selection_end = 7;
inline constexpr auto flow_width = 110;
inline constexpr auto flow_height = 500;
inline constexpr auto url_length = 8192;
inline constexpr auto wrap_width = 96;
inline constexpr auto batch_count = 100;
inline constexpr auto batch_height = 20;
inline constexpr auto batch_view = 80;
inline constexpr auto batch_offset = 200;
inline constexpr auto base_height = 20.;
}  // namespace control_case
using namespace gpui_kit;
using namespace std::chrono_literals;
namespace {
using gpui::Event;
using gpui::Kind;
Event key(unsigned code, bool shift = false, bool ctrl = false) {
  Event e{Kind::key_down};
  e.code = code;
  e.control = ctrl;
  e.shift = shift;
  return e;
}
void layout() {
  constexpr std::array names{"Top", "Bottom", "Left", "Right"};
  for (float p : {0.f, 30.f, 90.f, 150.f, 180.f})
    for (auto side : {Placement::top, Placement::bottom, Placement::left, Placement::right}) {
      auto resolved = position({p, p, control_case::anchor_size, control_case::anchor_size},
                               {0, 0, control_case::canvas, control_case::canvas},
                               control_case::child_height,
                               control_case::child_height,
                               side);
      std::cout << "placement " << p << " " << names.at(size_t(resolved.side)) << "\n";
      if (p == control_case::center && side == Placement::top)
        REQUIRE(resolved.side == Placement::bottom);
    }
  REQUIRE(position({40, 30, 20, 20}, {0, 0, 200, 200}, 40, 30, Placement::top, Align::center, false, 10).side ==
          Placement::top);
  for (auto slider : {Slider(0, 200), Slider(1, 1000, 0, true)})
    for (double p : {0., .25, .5, .75, 1.}) {
      std::ostringstream line;
      line << "slider " << std::fixed << std::setprecision(2) << p << " " << std::setprecision(3) << slider.value(p)
           << " " << slider.fraction(slider.value(p));
      std::cout << line.str() << "\n";
    }
  OtpInput otp(4);
  for (auto [value, k] : std::array<std::pair<const char*, const char*>, 4>{
           {{"12", "backspace"}, {"12", "３"}, {"1234", "5"}, {"12", "left"}}}) {
    otp.set(value);
    std::cout << "otp " << (otp.edit(k) == OtpInput::Event::ignored ? "-" : otp.value()) << "\n";
  }
  LayoutTree tree;
  gpui::Layout root;
  root.display = gpui::Display::row;
  root.gap = 2;
  for (Id i : {1, 2}) {
    gpui::Layout child;
    child.style = {0, control_case::canvas, 1};
    child.element = gpui::Element{i, {}, "pane"};
    root.children.push_back(child);
  }
  for (float width : {320.f, 640.f, 980.f}) {
    auto scene = tree.compose(root, width, control_case::canvas);
    auto a = scene.nodes[0].bounds, b = scene.nodes[1].bounds;
    std::cout << "panes " << width << " " << a.w << " " << b.x << " " << b.h << "\n";
    REQUIRE(a.w == (width - 2) / 2 && b.x == a.w + 2 && b.h == 200);
  }
  std::swap(root.children[0], root.children[1]);
  root.children[0].style.height = control_case::child_height;
  root.children[0].maximumHeight = control_case::max_height;
  auto& edges = root.paddingEdges.emplace();
  edges.left = 4;
  edges.right = control_case::right_margin;
  edges.top = control_case::top_margin;
  edges.bottom = 2;
  root.horizontalGap = control_case::column_gap;
  auto scene = tree.compose(root, control_case::layout_width, control_case::layout_height);
  REQUIRE(scene.nodes.front().id == 2 && scene.nodes.front().bounds.x == 4 && scene.nodes.front().bounds.y == 8 &&
          scene.nodes.front().bounds.h == 50);
  root.children.erase(root.children.begin());
  auto& child = root.children.front();
  child.style = {control_case::anchor_size, 0};
  child.aspectRatio = control_case::aspect;
  REQUIRE(tree.compose(root, 320, 200).nodes.front().bounds.h == 10);
  child.fixedHeight = 0;
  child.aspectRatio.reset();
  REQUIRE(tree.compose(root, 320, 200).nodes.front().bounds.h == 0);
  root.children.push_back(child);
  bool failed = false;
  try {
    tree.compose(root, control_case::layout_width, control_case::canvas);
  } catch (const std::invalid_argument&) {
    failed = true;
  }
  REQUIRE(failed);
  root.children.pop_back();
  REQUIRE(tree.compose(root, 320, 200).nodes.size() == 1);
}
void widgets() {
  // slider.rs custom_mapping_round_trips_a_value_and_its_position,
  // custom_mapping_clamps_its_inputs_and_outputs and
  // custom_mapping_falls_back_from_non_finite_results
  Slider square(
      0,
      control_case::percentage,
      [](double v) {
        return std::sqrt(v / control_case::percentage);
      },
      [](double p) {
        return p * p * control_case::percentage;
      });
  REQUIRE(square.fraction(25) == control_case::half && square.value(control_case::half) == 25);
  Slider clamped(
      0,
      control_case::limit,
      [](double) {
        return control_case::beyond_unit;
      },
      [](double) {
        return control_case::beyond_range;
      });
  REQUIRE(clamped.fraction(5) == 1 && clamped.value(control_case::half) == 10);
  Slider invalid(
      2,
      control_case::invalid_limit,
      [](double) {
        return std::numeric_limits<double>::quiet_NaN();
      },
      [](double) {
        return std::numeric_limits<double>::infinity();
      });
  REQUIRE(invalid.fraction(5) == 0 && invalid.value(control_case::half) == 2);
  // Base positioner.rs alignment_selects_the_leading_center_or_trailing_edge,
  // rtl_aligns_start_with_the_right_edge_of_the_trigger and
  // side_offset_adds_a_gap_between_trigger_and_popup.
  gpui::Rect viewport{0, 0, control_case::width, control_case::height},
      anchor{control_case::anchor_pos, control_case::anchor_pos, control_case::percentage, control_case::track_height};
  REQUIRE(position(anchor, viewport, 40, 30, Placement::bottom, Align::start).bounds.x == 200);
  REQUIRE(position(anchor, viewport, 40, 30, Placement::bottom, Align::center).bounds.x == 230);
  REQUIRE(position(anchor, viewport, 40, 30, Placement::bottom, Align::end).bounds.x == 260);
  REQUIRE(position(anchor, viewport, 40, 30, Placement::bottom, Align::start, true).bounds.x == 260);
  REQUIRE(position(anchor, viewport, 40, 30, Placement::bottom, Align::center, false, 8).bounds.y == 228);
  REQUIRE(corner_position(100, 100, 40, 30, viewport, Corner::top_left) == Rect{100, 100, 40, 30});
  REQUIRE(corner_position(5, 5, 40, 30, viewport, Corner::bottom_right) == Rect{0, 0, 40, 30});
  // Base slider.rs a_drag_snaps_to_steps_counted_from_min and
  // a_zero_step_drags_continuously
  Rect track{0, 0, control_case::percentage, control_case::track_height};
  SliderState slider{Slider(3, control_case::slider_limit, control_case::step), 3};
  REQUIRE(slider.handle({Kind::down, 6}, track) && slider.first == 8);
  slider.handle({Kind::cancel}, track);
  REQUIRE(!slider.captured);
  for (auto step : {0., -5., std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
    SliderState continuous{Slider(0, control_case::percentage, step), 0};
    REQUIRE(continuous.handle({Kind::down, 30}, track) && std::abs(continuous.first - 30) < control_case::tolerance);
    REQUIRE(continuous.mapping.present(2, track, 30).range->step > 0);
  }
  SliderState range{
      Slider(0, control_case::percentage, control_case::quarter), control_case::quarter, control_case::percentage};
  REQUIRE(range.handle({Kind::down, 30}, track, true) && range.second == 75);
  REQUIRE(range.handle(key(36), track) && range.second == 25);
  gpui::Scene scene;
  auto theme = *Theme{}.snapshot();
  range.paint(scene, control_case::slider_id, track, theme, "Volume");
  REQUIRE(scene.nodes.size() == 4 && scene.nodes.back().range->value == 25);
  Switch toggle;
  REQUIRE(toggle.handle({Kind::activate}));
  theme.reduced_motion = true;
  toggle.paint(scene,
               control_case::toggle_id,
               {0, 0, control_case::switch_width, control_case::switch_height},
               "Night",
               theme,
               0ms);
  REQUIRE(toggle.position == 1);
  Select select;
  REQUIRE(!select.open());
  std::vector<Option> options;
  for (Id i = 1; i <= control_case::option_count; ++i)
    options.push_back({i, std::to_string(i), i == 2});
  select.reset(options);
  REQUIRE(select.open());
  for (int i = 0; i < control_case::key_presses; ++i)
    select.handle(key(control_case::down));
  select.paint(scene, control_case::select_id, anchor, viewport, theme);
  REQUIRE(scene.nodes.back().id >= 11);
  REQUIRE(select.handle(key(13)) && select.value() == 11);
  select.open();
  select.handle(key(control_case::up));
  select.handle(key(control_case::escape));
  REQUIRE(select.value() == 11);
  NativeMenuPopup popup;
  auto owner = std::make_shared<int>(0);
  popup.menu.add({1, "Copy"}, owner, [] {});
  REQUIRE(popup.fallback(track, 24, theme).nodes[0].role == gpui::Role::menuItem);
  REQUIRE(WindowMetrics::resolve(2, false, false).border == control_case::half_pixel);
  REQUIRE(WindowMetrics::resolve(1, true, false).corner == 0);
}
void lifetime() {
  int paints = 0, calls = 0;
  auto owner = std::make_shared<int>(0);
  WindowRoot window([&] {
    ++paints;
  });
  window.focus().focus(control_case::focus_id, false);
  window.selection().attach(1, 1, std::make_shared<Document>(markdown("outside")));
  Panel dialog{{1, Layer::alert, {2, 3}}, owner};
  dialog.confirm_enabled = false;
  dialog.changed = [&](DialogChangeReason why) {
    REQUIRE(why == DialogChangeReason::cancel);
    ++calls;
  };
  auto h = window.open(dialog);
  REQUIRE(h.active() && paints == 1);
  REQUIRE(window.selection().copy({1, 0}, {1, 3}).empty());
  REQUIRE(window.route(key(13), 0) && !calls && h.active());
  gpui::Scene scene;
  auto t = *Theme{}.snapshot();
  Rect screen{0, 0, control_case::screen_width, control_case::screen_height};
  window.paint(scene, screen, t, control_case::fade);
  REQUIRE(scene.nodes.size() == 3 && !window.animating());
  REQUIRE(window.route(key(9), 0) && window.focus().focus() == 3);
  REQUIRE(window.route(key(13), 0) && calls == 1 && !h.dismiss());
  REQUIRE(window.focus().focus() == 100 && !window.focus().focus_visible());
  REQUIRE(window.selection().copy({1, 0}, {1, 3}) == "out");
  auto sheet = window.open({{4, Layer::sheet, {control_case::sheet_item}}, owner});
  auto nested = window.open({{control_case::popover, Layer::popover, {control_case::popover_item}}, owner});
  REQUIRE(!sheet.dismiss() && window.route(key(27), 0) && sheet.active() && !nested.active());
  scene.nodes.clear();
  window.paint(scene, screen, t, control_case::tick);
  REQUIRE(scene.nodes[0].bounds.y == 210);
  window.tooltip(
      control_case::tooltip_id,
      owner,
      {control_case::anchor_size, control_case::tooltip_y, control_case::tooltip_width, control_case::anchor_size},
      "hint",
      control_case::tick);
  scene.nodes.clear();
  window.paint(scene, screen, t, control_case::tick);
  REQUIRE(scene.nodes.back().id == 40);
  window.route({Kind::wheel}, 0);
  scene.nodes.clear();
  window.paint(scene, screen, t, 1ms);
  REQUIRE(scene.nodes.size() == 1);
  owner.reset();
  window.paint(scene, screen, t, 1ms);
  REQUIRE(!sheet.active());
  owner = std::make_shared<int>(1);
  Highlighter highlighter(2);
  int results = 0;
  REQUIRE(highlighter.request(1, owner, 0, 1, "cpp", "int n;", [&](auto) {
    results = 999;
  }));
  REQUIRE(highlighter.request(1, owner, 1, 1, "rust", "let a=42;", [&](auto spans) {
    REQUIRE(spans.size() == 2);
    ++results;
  }));
  REQUIRE(highlighter.request(2, owner, 1, 1, "cpp", "int b;", [&](auto) {
    results = 999;
  }));
  highlighter.cancel(2);
  REQUIRE(!highlighter.request(3, owner, 1, 1, "cpp", std::string(65537, 'a'), [](auto) {}));
  for (int i = 0; i < control_case::poll_limit && !results; ++i) {
    highlighter.dispatch();
    std::this_thread::sleep_for(1ms);
  }
  REQUIRE(results == 1);
  REQUIRE(highlighter.request(3, owner, 1, 1, "cpp", "int b;", [&](auto) {
    results = 999;
  }));
  owner.reset();
  std::this_thread::sleep_for(control_case::poll_delay);
  REQUIRE(!highlighter.dispatch() && results == 1);
  window.deactivate();
}
void mappings() {
  for (auto sep : {"\r", "\n", "\r\n"}) {
    auto doc = markdown(std::string("Я") + sep + "字");
    REQUIRE(doc.copy({2, 3}, true) == sep);
    REQUIRE(doc.copy({3, 6}, true) == "字");
  }
  auto bullet = markdown("- hello\n- world");
  REQUIRE(bullet.copy({0, 4}, true) == "- ");
  auto task = markdown("- [x] finish");
  REQUIRE(task.copy({0, 4}, true) == "- [x] ");
  auto html = markdown("**Я** and \\* <b>字</b>");
  REQUIRE(html.copy({0, 2}, true) == "Я");
  REQUIRE(html.copy({7, 8}, true) == "*");
  auto code = markdown("~~~rs\nlet a=12; // comment\n~~~").present(1, {}, control_case::code_id);
  REQUIRE(code.textAtOrigin && code.runs.size() == 3);
  for (auto& run : code.runs)
    REQUIRE(run.color && run.size == 19);
  TextSelection selection;
  int loads = 0;
  for (Id i = 1; i <= 4; ++i)
    selection.attach_lazy(i, i, [&, i] {
      ++loads;
      return std::make_shared<Document>(markdown(std::to_string(i)));
    });
  REQUIRE(selection.copy({3, 1}, {2, 0}) == "2\n3" && loads == 2);
  selection.attach(1, 4, std::make_shared<Document>(markdown("four")));
  REQUIRE(selection.copy({4, 0}, {1, 1}) == "four\n2\n3\n1");
  selection.attach(2, control_case::selection_id, std::make_shared<Document>(markdown("new")));
  REQUIRE(selection.copy({4, 0}, {1, 1}) == "four\nnew\n2\n3\n1");
}
void interaction() {
  auto theme = *Theme{}.snapshot();
  gpui::Scene scene;
  Rect box{0, 0, control_case::editor_width, control_case::control_height};
  OtpInput otp(4);
  REQUIRE(otp.edit("134") == OtpInput::Event::change);
  REQUIRE(otp.navigate(36) && otp.navigate(39) && otp.cursor() == 1);
  REQUIRE(otp.edit("２") == OtpInput::Event::complete && otp.value() == "1234");
  REQUIRE(otp.edit("1234") == OtpInput::Event::ignored);
  REQUIRE(otp.edit("delete") == OtpInput::Event::change && otp.value() == "124");
  REQUIRE(otp.navigate(37) && otp.cursor() == 1);
  otp.paint(scene, control_case::otp_id, box, theme, true);
  REQUIRE(scene.nodes.size() == 5 && scene.nodes.front().activeDescendant == 22 && scene.nodes[2].borderWidth == 2);
  Checkbox check{Check::mixed};
  int changes = 0;
  check.changed = [&](auto state) {
    REQUIRE(state == Check::on);
    ++changes;
  };
  // GPUI sends an activation when the key is released.
  REQUIRE(!check.handle(key(32)) && !changes);
  REQUIRE(check.handle({Kind::activate}) && changes == 1);
  check.disabled = true;
  REQUIRE(!check.handle({Kind::activate}));
  Choices tabs(ChoiceMode::tabs);
  tabs.reset({{1, "One", false, control_case::first_panel},
              {2, "Two", true, control_case::second_panel},
              {3, "Three", false, control_case::third_panel}});
  tabs.changed = [&](Id id, bool on) {
    REQUIRE(on && id == 3);
    ++changes;
  };
  REQUIRE(tabs.handle(key(39), 1) && tabs.active_panel() == 13 && changes == 2);
  REQUIRE(!tabs.handle({Kind::activate}, 2));
  REQUIRE(tabs.handle({Kind::activate}, 3) && changes == 2);
  ToastManager toasts;
  toasts.push({1, "hello", control_case::timeout});
  toasts.advance(control_case::tick);
  REQUIRE(toasts.push({1, "again", 1s})->text == "hello");
  REQUIRE(toasts.visible().front().age == 0ms);
  toasts.advance(control_case::fade);
  scene.nodes.clear();
  toasts.paint(scene, control_case::toast_base, {0, 0, control_case::height, control_case::height}, theme);
  REQUIRE(scene.nodes.front().opacity == control_case::half_alpha);
  theme.reduced_motion = true;
  scene.nodes.clear();
  toasts.paint(scene, control_case::toast_base, {0, 0, control_case::height, control_case::height}, theme);
  REQUIRE(scene.nodes.front().opacity == 1);
  // toast.rs manager_limit_keeps_ending_toasts_mounted and
  // manager_replaces_duplicate_ids_as_the_newest_toast
  ToastManager limited(1);
  for (Id id : {1, 2, 3})
    limited.push({id, "item", 1s});
  REQUIRE(limited.dismiss(1) && !limited.dismiss(1));
  auto shown = limited.visible();
  REQUIRE(shown.size() == 2 && shown.front().id == 1 && shown.back().id == 3);
  REQUIRE(limited.push({2, "newest", 1s})->text == "item");
  REQUIRE(limited.visible().back().id == 2);
  REQUIRE(limited.dismiss_all() == std::vector<Id>({3, 2}));
  REQUIRE(limited.advance(0ms, true).removed.size() == 3 && limited.mounted().empty());
  auto owner = std::make_shared<int>();
  WindowRoot root;
  auto panel = root.open({{4, Layer::sheet, {control_case::selection_id}}, owner});
  theme.reduced_motion = false;
  root.paint(scene, {0, 0, control_case::width, control_case::height}, theme, control_case::tick);
  REQUIRE(panel.dismiss() && root.animating());
  scene.nodes.clear();
  root.paint(scene, {0, 0, control_case::screen_width, control_case::screen_height}, theme, control_case::frame);
  REQUIRE(scene.nodes.size() == 1 && !scene.nodes.front().hitTest && scene.nodes.front().bounds.y == 255);
  root.paint(scene, box, theme, control_case::frame);
  REQUIRE(!root.animating());
}
void transcript() {
  for (unsigned n : {100, 10000, 100000}) {
    std::vector<Row> rows;
    for (unsigned i = 1; i <= n; ++i)
      rows.push_back({i, control_case::base_height + i % control_case::row_cycle});
    MessageScroller list;
    list.resize(control_case::height);
    list.reset(rows);
    list.seek(control_case::initial_offset);
    auto anchor = list.visible(0).front();
    REQUIRE(list.remeasure(list.generation(), std::array{Row{2, control_case::tall}, Row{1, control_case::short_row}}));
    REQUIRE(list.visible(0).front().row.key == anchor.row.key && list.visible(0).front().top == anchor.top);
    double huge = std::numeric_limits<double>::max();
    auto before = list.limit();
    REQUIRE(!list.remeasure(list.generation(), std::array{Row{2, huge}, Row{1, huge}}));
    REQUIRE(list.limit() == before && list.visible(0).front().top == anchor.top);
    REQUIRE(list.jump(50));
    auto prior = list.generation();
    auto count = list.measure(1, control_case::budget, [](Id k) {
      return control_case::base_height + static_cast<double>(k % control_case::measure_cycle);
    });
    REQUIRE(count == 64 && list.visible(0).front().row.key == 50);
    REQUIRE(!list.remeasure(prior, std::array{Row{50, 50}}));
    REQUIRE(list.append(std::array{Row{n + 1, 44}}) && list.unread() == 1);
    REQUIRE(list.reconcile(n + 1, n + 2) && !list.reconcile(n + 1, n + 3));
    REQUIRE(list.transition(100ms) == control_case::half_transition && list.transition(0ms, true) == 1);
    list.end();
    REQUIRE(!list.unread() && list.wheel(2) == 2);
    std::vector<double> timings;
    for (int i = 0; i < control_case::samples; ++i) {
      auto start = std::chrono::steady_clock::now();
      list.seek(double(i) * control_case::scroll_step);
      auto visible = list.visible();
      REQUIRE(visible.size() <= 61);
      timings.push_back(std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - start).count());
    }
    auto cold = timings.front();
    std::sort(timings.begin() + 1, timings.end());
    std::cout << "rows " << n << " seek and materialize us cold " << cold << " warm p50 "
              << timings[control_case::median] << " p95 " << timings[control_case::p95] << "\n";
    MessageRenderers slots{[](Row row, Rect box) {
                             return gpui::Element{row.key, box, "item"};
                           },
                           n + 3,
                           n + 4};
    gpui::Scene scene;
    list.present(scene, {0, 0, control_case::list_width, control_case::height}, slots);
    auto thumb = scene.nodes[scene.nodes.size() - 2].bounds;
    REQUIRE(list.handle({Kind::down, 199, thumb.y + 1}, n + 3, slots));
    list.handle({Kind::move, control_case::thumb_x, control_case::outside_y}, n + 3, slots);
    REQUIRE(list.following_tail());
    list.handle({Kind::cancel}, 0, slots);
  }
}
#ifdef GPUI_HAS_WINDOWS
void editing() {
  drag_payload();
  verify_menu();
  auto system = gpui::windows_text();
  for (const std::string value : {"xyz", "A\r\nB", "e\xcc\x81", "東京 😀"}) {
    auto line = system->shape(value, control_case::editor_width, false);
    REQUIRE(line->stops().back() == value.size());
    if (value == "xyz")
      REQUIRE(line->stops() == std::vector<size_t>{0, 1, 2, 3});
    if (value == "A\r\nB")
      REQUIRE(line->stops() == std::vector<size_t>{0, 1, 3, 4});
  }
  struct Counting final : gpui::TextSystem {
    std::reference_wrapper<gpui::TextSystem> native;
    size_t calls = 0;
    explicit Counting(gpui::TextSystem& base) : native(base) {}
    std::unique_ptr<gpui::TextLayout> shape(const std::string& t, float w, bool wrap, float size, bool rtl) override {
      ++calls;
      return native.get().shape(t, w, wrap, size, rtl);
    }
  } counter(*system);
  Input large(counter, control_case::editor_width, true);
  std::string lines;
  for (int i = 0; i < control_case::line_count; ++i)
    lines += "abc def ghi jkl\r\n";
  large.commit(lines);
  {
    Input incremental(counter, control_case::editor_width, true);
    incremental.commit(lines);
    for (auto row : {127, 64, 255, 128, 0, 299, 63}) {
      const auto offset = incremental.model().shaped().lines()[row].first + 1;
      incremental.select({offset, offset + 1});
      incremental.handle({Kind::input, 0, 0, "éé"});
      Input reference(counter, control_case::editor_width, true);
      reference.commit(incremental.model().text());
      const auto& a = incremental.model().shaped();
      const auto& b = reference.model().shaped();
      REQUIRE(std::ranges::equal(a.stops(), b.stops()));
      REQUIRE(a.lines().size() == b.lines().size());
      for (size_t i = 0; i < a.lines().size(); ++i) {
        REQUIRE(a.lines()[i].first == b.lines()[i].first);
        REQUIRE(a.lines()[i].next == b.lines()[i].next);
      }
    }
  }
  {
    Input typing(counter, control_case::editor_width, true);
    typing.commit(lines);
    typing.select({control_case::caret, control_case::caret});
    for (const auto& text : {"x", "y", "e", "\xcc\x81", "😀"}) {
      typing.handle({Kind::input, 0, 0, text});
      REQUIRE(typing.model().shaped().stops().back() == typing.model().text().size());
    }
    const auto changed = typing.model().text();
    REQUIRE(changed.substr(17).starts_with("xye\xcc\x81😀"));
    REQUIRE(typing.model().shaped().lines()[128].first == 128 * 17 + 9);
    REQUIRE(typing.undo() && typing.model().text() == lines);
    REQUIRE(typing.redo() && typing.model().text() == changed);
    typing.select({control_case::caret, control_case::caret});
    typing.handle({Kind::input, 0, 0, "q"});
    typing.handle({Kind::input, 0, 0, "\n"});
    REQUIRE(typing.model().shaped().lines()[1].next == 19);
  }
  auto& layout = large.model().shaped();
  REQUIRE(layout.ceiling_stop(16, lines.size()) == 17);
  REQUIRE(layout.ceiling_stop(lines.size(), lines.size()) == lines.size());
  REQUIRE(layout.stops().back() == lines.size());
  REQUIRE(std::ranges::find(layout.stops(), 16) == layout.stops().end());
  REQUIRE(layout.hit(0, layout.caret(17).y + 1) == 17);
  REQUIRE(layout.selection(1, 20).size() >= 2);
  REQUIRE(layout.lines().front().next == 17);
  large.select({control_case::caret, control_case::caret});
  counter.calls = 0;
  large.commit("z");
  gpui::Scene clipped;
  large.paint(clipped, control_case::input_id, {0, 0, control_case::editor_width, control_case::editor_height});
  REQUIRE(counter.calls == 1);
  REQUIRE(clipped.nodes.size() > 2 && clipped.nodes.size() < 25);
  REQUIRE(clipped.nodes.front().accessibleName == large.model().text());
  REQUIRE(large.undo() && large.model().text() == lines && large.redo());
  large.select({control_case::after_caret, control_case::after_caret});
  large.commit("\n");
  REQUIRE(large.model().shaped().lines()[1].next == 19);
  REQUIRE(large.undo() && large.model().shaped().lines()[1].next == 35);
  // A page may end at a bare CR. Inserting LF after it merges two bytes
  // into a single hard break without moving the next line's ordinal.
  Input boundary(counter, control_case::editor_width, true);
  auto mixed = lines;
  constexpr size_t edge = 64 * 17 - 1;
  mixed.erase(edge, 1);
  boundary.commit(mixed);
  boundary.select({edge, edge});
  boundary.commit("\n");
  REQUIRE(boundary.model().text() == lines);
  REQUIRE(boundary.model().shaped().lines().at(63).next == edge + 1);
  REQUIRE(boundary.model().shaped().ceiling_stop(edge, lines.size()) == edge + 1);
  boundary.select({edge + 1, edge + 1});
  counter.calls = 0;
  boundary.commit("x");
  REQUIRE(counter.calls == 1);
  REQUIRE(boundary.model().shaped().lines().at(128).first == 128 * 17 + 1);
  REQUIRE(boundary.undo() && boundary.model().text() == lines);
  auto height = large.model().shaped().bounds().h;
  gpui::Scene narrow;
  large.paint(narrow, control_case::input_id, {0, 0, control_case::narrow_width, control_case::editor_height}, false);
  REQUIRE(large.model().shaped().bounds().h > height);
  REQUIRE(narrow.nodes.front().accessibleName.empty());
  Input a(*system, control_case::input_width, true), b(*system, control_case::wide_input, true);
  a.focus(true);
  REQUIRE(a.blink(0ms) && !a.blink(500ms) && a.blink(5s));
  a.handle({Kind::input, 0, 0, "a"});
  a.handle({Kind::input, 0, 0, "b"});
  REQUIRE(a.undo() && a.model().text().empty() && a.redo());
  a.handle(key(control_case::left, true));
  REQUIRE(a.model().selected_text() == "b");
  a.handle(key(control_case::right, true));
  REQUIRE(a.model().selected_text().empty());
  a.commit(" word");
  a.handle(key(control_case::left, true, true));
  REQUIRE(a.model().selected_text() == "word");
  REQUIRE(a.drag([](auto) {
    return Input::Drop::cancel;
  }) == Input::Drop::cancel);
  REQUIRE(a.transfer(b, 0, Input::Drop::copy) && a.model().selected_text() == "word");
  REQUIRE(a.transfer(b, 4, Input::Drop::move) && b.model().text() == "wordword");
  REQUIRE(a.undo() && a.model().text() == "ab word");
  a.select({0, 2});
  REQUIRE(a.transfer(a, 7, Input::Drop::move) && a.model().text() == " wordab");
  a.misspellings({{1, control_case::word_end}});
  REQUIRE(!a.decorations().empty());
  a.pointer(Kind::down, 0, 0);
  a.pointer(Kind::up, control_case::mouse_x, 0);
  REQUIRE(!a.model().selected_text().empty());
  a.handle(key('A', false, true));
  a.commit("one\ntwo\nthree\nfour");
  a.present(1, control_case::input_width, control_case::input_height);
  REQUIRE(a.scroll_offset() > 0);
  a.handle(key(control_case::up));
  a.handle(key(control_case::home));
  a.handle(key(control_case::end));
  a.handle(key(control_case::narrow_width));
  a.mark({}, "語", {1, 1});
  a.focus(false);
  REQUIRE(!a.model().composition());
  Input secret(*system, control_case::secret_width, false, true);
  secret.commit("blocked");
  secret.select({0, control_case::secret_end});
  REQUIRE(secret.drag([](auto) {
    return Input::Drop::move;
  }) == Input::Drop::cancel);
  for (auto s : {"Я", "é", "مرحبا", "漢字", "👨‍👩‍👧‍👦"}) {
    b.handle(key('A', false, true));
    b.commit(s);
    auto bytes = b.model().from_utf16({0, b.model().length_utf16()});
    REQUIRE(bytes.last == b.model().text().size());
  }
}
void flow() {
  auto system = gpui::windows_text();
  gpui::LayoutCache cache(*system);
  auto plain = cache.shape("hello", control_case::text_width, false, control_case::font_size);
  auto big = cache.styled("hello",
                          control_case::text_width,
                          false,
                          control_case::font_size,
                          false,
                          {{0, control_case::sheet_item, control_case::input_height, true}});
  REQUIRE(big->bounds().h > plain->bounds().h && big->bounds().w > plain->bounds().w);
  REQUIRE(big == cache.styled("hello", 250, false, 12, false, {{0, 5, 32, true}}));
  auto bidi = system->shape("abc אבגד xyz", control_case::bidi_width, false);
  VisualCarets visual;
  REQUIRE(visual.step(*bidi, 8, true) == 6);
  REQUIRE(visual.step(*bidi, 6, false) == 8);
  auto rtl = std::make_shared<Document>(markdown("אבג"));
  TextView view(rtl, *system, control_case::view_width, true);
  view.move(false, true);
  REQUIRE(view.copy() == "א");
  REQUIRE(!NativeMenu{}.popup(nullptr, 0, 0));
  MarkdownExtensions ext{
      {1}, {[](auto, const MarkdownNode& n, auto) -> std::optional<InlineElement> {
        if (n.kind != NodeKind::link)
          return {};
        return InlineElement{"@Mira", control_case::chip_width, control_case::chip_height, control_case::baseline, {}};
      }}};
  auto doc =
      std::make_shared<Document>(markdown("Hi [user](app:42) end\n\n~~~cpp\nint example_with_a_long_name "
                                          "= 42;\n~~~",
                                          ext));
  REQUIRE(doc->copy({0, 7}) == "Hi @Mira");
  REQUIRE(doc->nodes.at(1).source.first == 4);
  InlineFlow flow(doc);
  flow.layout_all(cache, control_case::flow_width);
  auto original = flow.height();
  REQUIRE(original > 0);
  auto rects = flow.selection({3, control_case::selection_end});
  REQUIRE(rects.size() == 1 && rects[0].w == 40);
  REQUIRE(flow.hit(rects[0].x + 2, rects[0].y + 2) == 3);
  REQUIRE(flow.resize_object(3, 90, 60, 40));
  flow.layout_all(cache, control_case::flow_width);
  REQUIRE(flow.height() > original);
  REQUIRE(flow.wheel(10) == 0);
  gpui::Scene scene;
  bool drawn = false;
  flow.paint(scene, {0, 0, control_case::flow_width, control_case::flow_height}, 1, [&](auto context, auto& element) {
    drawn = true;
    REQUIRE(context.baseline == context.bounds.y + 40);
    return gpui::Element{context.id, context.bounds, element.fallback};
  });
  REQUIRE(drawn && !scene.nodes.empty());
  auto long_text =
      std::make_shared<Document>(markdown("https://example.com/" + std::string(control_case::url_length, 'w')));
  InlineFlow wrapped(long_text);
  wrapped.layout_all(cache, control_case::wrap_width);
  REQUIRE(wrapped.height() > 500);
  auto end = wrapped.selection({long_text->display.size() - 1, long_text->display.size()});
  REQUIRE(!end.empty() && end.back().y > 450);
}
#endif
}  // namespace
bool extended(std::string_view name) {
  bool ran = false;
  if (name.empty() || name == "transcript") {
    MessageScroller batch;
    std::vector<Row> rows;
    for (gpui::Id i = 1; i <= control_case::batch_count; ++i)
      rows.push_back({i, control_case::batch_height});
    REQUIRE(batch.reset(rows));
    batch.resize(control_case::batch_view);
    batch.seek(control_case::batch_offset);
    auto count = batch.visible(0).size();
    REQUIRE(batch.measure(
                5,
                100,
                [](auto) {
                  return control_case::base_height;
                },
                0) == count);
    REQUIRE(batch.measure(
                5,
                100,
                [](auto) {
                  return control_case::base_height;
                },
                2) == 2);
  }
  auto run = [&](std::string_view group, auto fn) {
    if (name.empty() || name == group) {
      std::cout << group << std::endl;
      fn();
      ran = true;
    }
  };
  run("layout", layout);
  run("interaction", interaction);
  run("mappings", mappings);
  run("widgets", widgets);
  run("lifetime", lifetime);
  run("transcript", transcript);
#ifdef GPUI_HAS_WINDOWS
  run("flow", flow);
  run("editing", editing);
#endif
  return ran;
}
