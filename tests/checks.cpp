#include <span>
// Rust regression cases adapted from Longbridge GPUI Base 1.1.0 (Apache-2.0).
#include <gpui_kit/kit.h>
#include "require.h"

#include <array>
#include <iostream>
namespace sample {
using namespace std::chrono_literals;
inline constexpr auto slider_max = 200;
inline constexpr auto three_quarters = .75;
inline constexpr auto lower = 50.;
inline constexpr auto upper = 150.;
inline constexpr auto tolerance = .0001;
inline constexpr auto above_midpoint = .51;
inline constexpr auto screen_width = 500;
inline constexpr auto screen_height = 400;
inline constexpr auto popup_height = 30;
inline constexpr auto button_width = 40;
inline constexpr auto tall_popup = 60;
inline constexpr auto right_edge = 499;
inline constexpr auto bottom_edge = 390;
inline constexpr auto button_height = 20;
inline constexpr auto top = 10;
inline constexpr auto oversize = 900;
inline constexpr auto popup_width = 80;
inline constexpr auto extent = 500;
inline constexpr auto expanded_extent = 800;
inline constexpr auto expanded_view = 150;
inline constexpr auto drag_before = 20;
inline constexpr auto half_opacity = .5f;
inline constexpr auto drag_end = 200;
inline constexpr auto row_height = 20.;
inline constexpr auto height_period = 11;
inline constexpr auto thumb = 200001;
inline constexpr auto jump = 200002;
inline constexpr auto inset = 5;
inline constexpr auto track = 100;
inline constexpr auto list_height = 300;
inline constexpr auto quarter = .25;
inline constexpr auto tall_row = 70;
inline constexpr auto short_row = 45;
inline constexpr auto focus_id = 7;
inline constexpr auto short_lifetime = 100ms;
inline constexpr auto elapsed = 500ms;
inline constexpr auto lifetime = 200ms;
inline constexpr auto title_width = 100;
inline constexpr auto close_x = 80;
inline constexpr auto close_width = 20;
inline constexpr auto title_height = 40;
inline constexpr auto chip_side = 12;
inline constexpr auto baseline = 9;
inline constexpr auto root_x = 12;
inline constexpr auto root_y = 16;
inline constexpr auto root_width = 55;
inline constexpr auto root_height = 42;
inline constexpr auto height = 100;
inline constexpr auto outside_link = 190;
inline constexpr auto narrow_width = 20;
inline constexpr auto width = 200;
inline constexpr auto mask_width = 100;
}  // namespace sample
using namespace gpui_kit;
using namespace std::chrono_literals;
namespace {
void rust() {
  // otp_input.rs keyboard_editing_backspaces_and_stops_at_length
  OtpInput otp(4);
  otp.set("12");
  otp.edit("backspace");
  REQUIRE(otp.value() == "1");
  otp.set("12");
  otp.edit("３");
  REQUIRE(otp.value() == "123");
  REQUIRE(otp.edit("4") == OtpInput::Event::complete);
  REQUIRE(otp.edit("5") == OtpInput::Event::ignored);
  otp.set("12");
  REQUIRE(otp.edit("left") == OtpInput::Event::ignored);
  // programmatic_values_remain_unfiltered_for_compatibility
  otp.set("token-over-length");
  REQUIRE(otp.value() == "token-over-length");
  otp.set("");
  REQUIRE(otp.edit("12x4") == OtpInput::Event::ignored && otp.value().empty());
  REQUIRE(otp.edit("1234") == OtpInput::Event::complete);
  // slider.rs legacy_linear_state_keeps_percentage_and_range_ordering
  Slider linear(0, sample::slider_max);
  REQUIRE(linear.fraction(50) == sample::quarter && linear.fraction(150) == sample::three_quarters);
  REQUIRE(linear.range(150, 50) == std::pair{sample::lower, sample::upper});
  // legacy_logarithmic_state_keeps_mapping
  REQUIRE(std::abs(Slider(1, 1000, 0, true).fraction(10) - 1. / 3) < sample::tolerance);
  REQUIRE(Slider(0, 10, 2).value(sample::above_midpoint) == 6);
  // positioner.rs prefers_the_requested_side_when_it_fits
  Rect screen{0, 0, sample::screen_width, sample::screen_height};
  auto above = position({sample::width, sample::width, sample::button_width, sample::button_height},
                        screen,
                        sample::popup_width,
                        sample::popup_height,
                        Placement::top);
  REQUIRE(above.side == Placement::top && above.bounds.y + above.bounds.h == 200);
  // flips_to_the_opposite_side_when_the_preferred_side_does_not_fit
  auto below = position({sample::width, sample::top, sample::button_width, sample::button_height},
                        screen,
                        sample::popup_width,
                        sample::tall_popup,
                        Placement::top);
  REQUIRE(below.side == Placement::bottom && below.bounds.y == 30);
  for (auto side : {Placement::top, Placement::bottom, Placement::left, Placement::right}) {
    auto box = position({sample::right_edge, sample::bottom_edge, sample::button_height, sample::top},
                        screen,
                        sample::oversize,
                        sample::popup_width,
                        side,
                        Align::start,
                        true)
                   .bounds;
    REQUIRE(box.x == 0 && box.w == 500 && box.y + box.h <= 400);
  }
  // text/format/markdown.rs test_soft_break_reflows_to_space
  for (auto sep : {"\n", "\r\n", "\r"})
    REQUIRE(markdown(std::string("this sentence") + sep + "continues as a soft wrap").display ==
            "this sentence continues as a soft wrap");
  // test_hard_break_renders_newline
  for (auto source : {"Owner: Jane  \nPersona: assistant", "Owner: Jane\\\nPersona: assistant"})
    REQUIRE(markdown(source).display == "Owner: Jane\nPersona: assistant");
  // raw_html_off_keeps_html_as_text
  auto html = markdown(
      "a <b>bold</b> <img src=\"https://example.com/x.png\"> "
      "<https://example.com>\n\n<div>block</div>");
  REQUIRE(html.display.starts_with("a <b>bold</b> <img") && html.display.ends_with("<div>block</div>"));
  REQUIRE(std::ranges::count(html.nodes, NodeKind::link, &MarkdownNode::kind) == 1);
}
void scroll() {
  Scrollbar bar;
  bar.resize(sample::extent, sample::track);
  REQUIRE(bar.wheel(sample::quarter) == 0 && bar.offset() == sample::quarter);
  bar.press(sample::inset, sample::track);
  bar.drag(sample::drag_end, sample::track);
  REQUIRE(bar.offset() == 400 && bar.wheel(2) == 2);
  bar.resize(sample::expanded_extent, sample::expanded_view);
  bar.drag(-sample::drag_before, sample::track);
  REQUIRE(!bar.offset());
  bar.cancel();
  REQUIRE(bar.opacity(2100ms, false) == sample::half_opacity);
  REQUIRE(bar.opacity(10ms, true) == 1.f);
  REQUIRE(bar.opacity(2000ms, false, true) == 0.f);
  bar.drag(sample::drag_end, sample::track);
  REQUIRE(!bar.offset());
  bar.resize(0, 0);
  REQUIRE(bar.thumb(40).second == 40);
  for (unsigned count : {100, 10000, 100000}) {
    std::vector<Row> rows;
    for (unsigned i = 1; i <= count; ++i)
      rows.push_back({i, sample::row_height + i % sample::height_period});
    MessageScroller s;
    s.resize(sample::list_height);
    REQUIRE(s.reset(rows));
    REQUIRE(s.following_tail() && !s.scrolled_up());
    REQUIRE(s.visible().size() < 60);
    REQUIRE(s.jump(42));
    gpui::Scene scene;
    MessageRenderers slots{[](Row r, gpui::Rect box) {
                             return gpui::Element{r.key, box, "row"};
                           },
                           sample::thumb,
                           sample::jump};
    s.present(scene, {sample::inset, sample::inset, sample::track, sample::list_height}, slots);
    REQUIRE(scene.nodes.back().id == 200002 && scene.nodes.size() == s.visible().size() + 2);
    s.scrollbar = s.jump_button = false;
    scene.nodes.clear();
    s.present(scene, {sample::inset, sample::inset, sample::track, sample::list_height}, slots);
    REQUIRE(scene.nodes.size() == s.visible().size());
    s.seek(s.offset() + sample::quarter);
    auto top = s.visible(0).front();
    REQUIRE(top.row.key == 42 && top.top == -sample::quarter);
    std::array page{Row{count + 1, sample::tall_row}, Row{count + 2, sample::short_row}};
    REQUIRE(s.prepend(page));
    REQUIRE(s.visible(0).front().top == top.top);
    REQUIRE(!s.append(page) && s.size() == count + 2);
    REQUIRE(!s.splice(s.size(), 1, {}));
    auto epoch = s.generation();
    REQUIRE(s.remeasure(epoch, std::array{Row{2, 250}, Row{1, 50}}));
    REQUIRE(s.visible(0).front().row.key == 42 && s.visible(0).front().top == top.top);
    REQUIRE(s.splice(43, 1, {}));
    REQUIRE(s.visible(0).front().row.key == 43);
    REQUIRE(s.append(std::array{Row{42, 31}}) && s.scrolled_up());
    s.end();
    REQUIRE(s.append(std::array{Row{count + 3, 51}}) && !s.scrolled_up());
    REQUIRE(s.reset(page) && !s.remeasure(epoch, page));
    REQUIRE(s.visible().front().top == 185);
  }
}
void controls() {
  gpui::App app;
  auto& services = init(app);
  const auto start = services.clock();
  REQUIRE(services.label("save") == "save");
  services.translate = [](std::string_view key) {
    return key == "save" ? std::string{"Enregistrer"} : std::string{};
  };
  REQUIRE(init(app).label("save") == "Enregistrer");
  REQUIRE(services.label("cancel") == "cancel");
  REQUIRE(services.clock() >= start);
  services.theme.set(ThemeMode::dark);
  REQUIRE(init(app).theme.snapshot() == services.theme.snapshot());
  Root a, b;
  Theme theme;
  auto old = theme.snapshot();
  a.focus(1, false);
  b.focus(sample::focus_id, true);
  REQUIRE(a.open({2, Layer::dialog, {3, 4}}));
  a.tab(true);
  REQUIRE(a.focus() == 4 && !a.focus(1, true));
  REQUIRE(a.open({5, Layer::popover, {6}}));
  REQUIRE(!a.focus(1, true));
  theme.set(ThemeMode::dark);
  REQUIRE(theme.snapshot() != old && a.focus() == 6 && b.focus() == 7);
  REQUIRE(!a.dismiss(2) && a.escape() && a.focus() == 4);
  REQUIRE(a.escape() && a.focus() == 1);
  a.deactivate();
  REQUIRE(!a.focus());
  Button button{1, "ok"};
  using gpui::Kind;
  button.handle({Kind::down});
  button.handle({Kind::cancel});
  REQUIRE(!button.handle({Kind::up}));
  button.handle({Kind::down});
  REQUIRE(button.handle({Kind::up}) && !button.handle({Kind::up}));
  button.disabled = true;
  REQUIRE(!button.handle({Kind::activate}) && !button.present({}, *old).hitTest);
  Checkbox box{Check::mixed};
  box.activate();
  REQUIRE(box.present(1, "C", {}).checked == true);
  for (auto mode : {ChoiceMode::tabs, ChoiceMode::radio, ChoiceMode::select, ChoiceMode::toggle_group}) {
    Choices c(mode);
    c.reset({{1, "A"}, {2, "B", true}, {3, "C"}});
    c.accept();
    REQUIRE(c.move(false, true) && c.cursor() == 3);
    if (mode == ChoiceMode::select) {
      c.cancel();
      REQUIRE(c.cursor() == 1);
      c.move(true);
    }
    c.accept();
    REQUIRE(c.selected(3) && c.selected(1) == (mode == ChoiceMode::toggle_group));
    REQUIRE(c.present({}, 30).nodes.size() == 3);
    c.reset({{1, "A"}});
    REQUIRE(c.cursor() == 1);
    c.reset({});
    REQUIRE(!c.move(true));
  }
  ToastManager t(2);
  t.push({1, "old", sample::short_lifetime});
  t.push({1, "new", sample::lifetime});
  t.pause(1, true);
  t.advance(sample::elapsed);
  REQUIRE(t.visible().size() == 1);
  t.pause(1, false);
  // toast.rs manager_pauses_timeout_and_removes_only_after_exit
  REQUIRE(t.advance(200ms).ending == std::vector<Id>{1});
  REQUIRE(t.visible().front().phase == ToastPhase::ending);
  REQUIRE(t.advance(200ms).removed == std::vector<Id>{1});
  REQUIRE(t.visible().empty());
  HoverCard card;
  card.request(1, 0ms, sample::lifetime);
  card.leave(1, true);
  REQUIRE(!card.visible(199ms) && card.visible(200ms) == 1);
  card.leave(1);
  REQUIRE(!card.visible(300ms));
  Collapsible c{true};
  REQUIRE(c.children_focusable());
  REQUIRE(c.advance(100, 100ms) == 50);
  c.expanded = false;
  REQUIRE(!c.children_focusable());
  REQUIRE(!c.advance(100, 0ms, true));
  NativeMenu menu;
  auto owner = std::make_shared<int>(1);
  int n = 0;
  menu.add({1, "Copy"}, owner, [&] {
    ++n;
  });
  REQUIRE(menu.invoke(1) && n == 1);
  owner.reset();
  REQUIRE(!menu.invoke(1) && !menu.items()[0].enabled);
  TitleBar title{{0, 0, sample::title_width, sample::title_height},
                 {{{sample::close_x, 0, sample::close_width, sample::title_height}, gpui::WindowControl::close}}};
  REQUIRE(title.hit(85, 5) == gpui::WindowControl::close && title.hit(10, 10) == gpui::WindowControl::caption);
}
void rich() {
  auto blocks = markdown(
      "# Title\n\n> *text* ~~old~~ `code`\n\n- [x] done\n- [ ] "
      "todo\n\n|A|B|\n|---|---|\n|1|2|\n\n~~~cpp\nint n;\n~~~");
  REQUIRE(blocks.display.find("A\tB\n1\t2\n") != std::string::npos);
  REQUIRE(blocks.display.find("[x] done\n[ ] todo") != std::string::npos);
  for (auto kind : {NodeKind::heading,
                    NodeKind::quote,
                    NodeKind::emphasis,
                    NodeKind::strike,
                    NodeKind::inline_code,
                    NodeKind::list,
                    NodeKind::item,
                    NodeKind::table,
                    NodeKind::cell,
                    NodeKind::code})
    REQUIRE(std::ranges::find(blocks.nodes, kind, &MarkdownNode::kind) != blocks.nodes.end());
  REQUIRE(blocks.nodes.back().target == "cpp" && !blocks.present(1, {}).runs.empty());
  REQUIRE(blocks.source_bytes.size() == blocks.display.size() + 1);
  for (auto& node : blocks.nodes)
    REQUIRE(node.display.first <= node.display.last && node.display.last <= blocks.display.size());
  MarkdownExtensions ext{{3},
                         {[](auto, auto&, auto) {
                            return std::optional<InlineElement>{};
                          },
                          [](auto, auto& node, auto label) -> std::optional<InlineElement> {
                            if (node.kind == NodeKind::image)
                              return InlineElement{
                                  std::string(label), sample::chip_side, sample::chip_side, sample::baseline, {}};
                            return {};
                          }}};
  auto doc = markdown("**Я** ![smile](emoji:smile)", ext);
  REQUIRE(doc.display == "Я smile" && doc.revision == 3 && doc.objects.at(3).fallback == "smile");
  REQUIRE(doc.copy({0, 2}, true) == "Я" && !doc.present(1, {}).runs.empty());
  TextSelection scope;
  scope.attach(1, 1, std::make_shared<Document>(doc));
  scope.attach(0, 2, std::make_shared<Document>(markdown("start")));
  REQUIRE(scope.copy({1, 2}, {2, 1}) == "tart\nЯ");
  scope.attach(3, 2, std::make_shared<Document>(markdown("start")));
  REQUIRE(scope.copy({1, 3}, {2, 2}) == "smile\nst");
  scope.detach(2);
  REQUIRE(scope.copy({1, 0}, {2, 0}).empty());
  REQUIRE(highlight("rs", "let x=3; // ok").size() == 3 && highlight("unknown", "int").empty());
  REQUIRE(!markdown("https://example.org/" + std::string(100000, ')')).display.empty());
}
void host() {
  gpui::Layout root;
  root.bounds = {sample::root_x, sample::root_y, sample::root_width, sample::root_height};
  root.element = gpui::Element{1, {}, "x"};
  REQUIRE(root.compose_bounds(500, 300).nodes[0].bounds.w == 55);
  LayoutTree tree;
  root.style.height = sample::root_height;
  for (float scale : {1.f, 1.25f, 1.5f, 2.f}) {
    auto scene = tree.compose(root, sample::width, sample::height, scale);
    REQUIRE(scene.hit(1, 1) == 1 && scene.nodes[0].bounds.w == 200);
  }
  REQUIRE(!icon("bad", 10, 10) && !icon("<svg/>", 50000, 12));
  REQUIRE(
      icon("<svg xmlns='http://www.w3.org/2000/svg' width='10' "
           "height='10'><rect width='10' height='10'/></svg>",
           16,
           16));
#ifdef GPUI_HAS_WINDOWS
  auto system = gpui::windows_text();
  auto linked = std::make_shared<Document>(markdown("[Я](app:test) abc"));
  TextView view(linked, *system, sample::width);
  view.move(true, true);
  REQUIRE(view.copy() == "Я" && !view.rectangles().empty());
  auto rect = view.rectangles().front();
  auto x = rect.x + rect.w / 2, y = rect.y + rect.h / 2;
  REQUIRE(!view.activate(x, y, {}));
  view.move(false, false);
  std::string target;
  REQUIRE(view.activate(x, y, [&](auto url) {
    target = url;
  }) && target == "app:test");
  view.pointer(gpui::Kind::down, 0, y);
  view.pointer(gpui::Kind::up, sample::outside_link, y);
  REQUIRE(view.copy() == linked->display);
  view.reflow(*system, sample::narrow_width, true);
  REQUIRE(view.copy(true) == linked->source);
  Input edit(*system, sample::width, true);
  edit.commit("Я😀");
  REQUIRE(edit.model().length_utf16() == 3);
  edit.mark({}, "あ", {1, 1});
  edit.cancel();
  REQUIRE(edit.model().text() == "Я😀");
  edit.commit("\nHello");
  REQUIRE(edit.undo() && edit.model().text() == "Я😀" && edit.redo());
  REQUIRE(edit.present(1, 50, 30).bounds.h <= 30);
  Input mask(*system, sample::mask_width, false, true);
  mask.commit("pass\n");
  mask.select({0, 4});
  struct Clip : gpui::Clipboard {
    std::string value;
    void write(std::string s) override { value = s; }
    std::optional<std::string> read() override { return value; }
  } clip;
  mask.copy(clip);
  REQUIRE(clip.value.empty() && mask.present(2, 100, 50).text == "****");
  auto key = [&](unsigned code, bool ctrl = false, bool shift = false) {
    gpui::Event event{gpui::Kind::key_down};
    event.code = code;
    event.control = ctrl;
    event.shift = shift;
    return edit.handle(event);
  };
  REQUIRE(key('A', true));
  edit.copy(clip);
  REQUIRE(clip.value == "Я😀\nHello");
  REQUIRE(edit.handle({gpui::Kind::replace_text, 0, 0, "ab"}));
  REQUIRE(key(37) && key(46) && edit.model().text() == "a");
  REQUIRE(key('Z', true) && edit.model().text() == "ab");
  REQUIRE(key('Y', true) && edit.model().text() == "a");
  REQUIRE(edit.handle({gpui::Kind::input, 0, 0, "😀"}));
  REQUIRE(edit.handle({gpui::Kind::backspace}) && edit.model().text() == "a");
  edit.mark({}, "あ", {1, 1});
  REQUIRE(key(27) && edit.model().text() == "a");
  edit.mark({}, "あ", {1, 1});
  REQUIRE(key(13) && !edit.model().composition());
  REQUIRE(edit.undo() && edit.model().text() == "a");
  REQUIRE(key('A', true));
  edit.paste(clip);
  REQUIRE(edit.model().text() == clip.value && !edit.redo());
  auto leaf = text_leaf(*system, {3, {}, "Measure this text"});
  REQUIRE(leaf.measure(20).height > leaf.measure(500).height);
#endif
}
}  // namespace
bool extended(std::string_view);
void branches();
void indicators();
void display_controls();
void settings_controls();
void composition_controls();
void chart_controls();
void docking_controls();
void editing_controls();
void date_controls();
void data_controls();
void overlay_controls();
namespace cases {
void regressions();
}
int main(int argc, char** argv) try {
  const std::span arguments(argv, static_cast<size_t>(argc));
  if (argc > 2 || (argc == 2 && std::string_view(arguments[1]).empty()))
    throw std::invalid_argument("expected one test group or no arguments");
  const auto requested = argc == 1 ? std::string_view{} : std::string_view(arguments[1]);
  bool ran = false;
  if (requested.empty() || requested == "branches") {
    branches();
    ran = true;
  }
  if (requested.empty() || requested == "regressions") {
    cases::regressions();
    ran = true;
  }
  if (extended(requested))
    ran = true;
  for (auto [name, fn] : {std::pair<const char*, void (*)()>{"rust", rust},
                          {"scroll", scroll},
                          {"controls", controls},
                          {"indicators", indicators},
                          {"display", display_controls},
                          {"settings", settings_controls},
                          {"composition", composition_controls},
                          {"chart_controls", chart_controls},
                          {"docking_controls", docking_controls},
                          {"editing_controls", editing_controls},
                          {"dates", date_controls},
                          {"data", data_controls},
                          {"overlays", overlay_controls},
                          {"rich", rich},
                          {"host", host}})
    if (requested.empty() || requested == name) {
      std::cout << name << std::endl;
      fn();
      ran = true;
    }
  if (!ran)
    throw std::invalid_argument("unknown test group: " + std::string(requested));
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
