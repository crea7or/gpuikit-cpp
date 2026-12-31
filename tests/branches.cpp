#include "branch_cases.h"
namespace panel_case {
using namespace std::chrono_literals;
inline constexpr auto alert_id = 10;
inline constexpr auto delay = 20ms;
inline constexpr auto after_fade = 250ms;
inline constexpr auto short_frame = 40ms;
inline constexpr auto tick = 10ms;
inline constexpr auto long_frame = 300ms;
inline constexpr auto missing_key = 22;
inline constexpr auto maximum = 100;
inline constexpr auto upper_value = 70;
inline constexpr auto midpoint = 0.5f;
inline constexpr auto half_toggle = 80ms;
inline constexpr auto wheel_delta = 10;
inline constexpr auto select_id = 88;
inline constexpr auto last_option = 25;
inline constexpr auto right = 39;
inline constexpr auto left = 37;
inline constexpr auto end = 35;
inline constexpr auto home = 36;
inline constexpr auto half_fade = 100ms;
inline constexpr auto fade = 200ms;
inline constexpr auto toast_id = 7;
}  // namespace panel_case
namespace cases {
namespace {
void panels() {
  auto owner = std::make_shared<int>();
  WindowRoot w;
  Panel p{{panel_case::alert_id, Layer::alert, {1, 2}}, owner};
  gpui::Scene scene;
  auto t = *Theme{}.snapshot();
  auto paint = [&](Time dt) {
    w.paint(scene, view, t, dt);
  };
  fails([&] {
    paint(-1ms);
  });
  for (auto kind : {Kind::cancel, Kind::leave, Kind::wheel})
    REQUIRE(!w.route({kind}, 0));
  REQUIRE(w.route(key(13), 0, nullptr, [] {
    return true;
  }));
  REQUIRE(!w.route(key(13), 0, nullptr, [] {
    return false;
  }));
  WindowRoot::Handle h;
  REQUIRE(!h.active() && !h.dismiss());
  Panel bad = p;
  bad.owner.reset();
  REQUIRE(!w.open(bad).active());
  bad = p;
  bad.width = -1;
  REQUIRE(!w.open(bad).active());
  bad = p;
  bad.height = -1;
  REQUIRE(!w.open(bad).active());
  bad = p;
  bad.layer.controls = {};
  REQUIRE(!w.open(bad).active());
  bad.layer.controls = {1};
  REQUIRE(!w.open(bad).active());
  w.tooltip(3, owner, box, "help", panel_case::delay);
  paint(panel_case::tick);
  REQUIRE(w.animating());
  paint(panel_case::tick);
  REQUIRE(!w.animating());
  p.confirm_enabled = false;
  h = w.open(p);
  REQUIRE(h.active() && !w.open(p).active());
  paint(panel_case::after_fade);
  REQUIRE(!w.route({Kind::down}, 10));
  REQUIRE(!w.route({Kind::down}, 1));
  REQUIRE(w.route(key(32), 1) && h.active());
  REQUIRE(!w.route(key(45), 1));
  REQUIRE(!w.route({Kind::up}, 9));
  REQUIRE(w.route({Kind::down}, 9) && h.active());
  REQUIRE(w.route({Kind::activate}, 2) && !h.active());
  p.confirm_enabled = true;
  h = w.open(p);
  REQUIRE(w.route({Kind::up}, 1) && !h.active());
  p.layer.kind = Layer::popover;
  h = w.open(p);
  paint(panel_case::half_fade);
  REQUIRE(!w.route({Kind::up}, 1));
  REQUIRE(w.route({Kind::down}, 9) && !h.active());
  p.layer.kind = Layer::sheet;
  for (auto side : {Placement::top, Placement::bottom, Placement::left, Placement::right}) {
    p.side = side;
    h = w.open(p);
    REQUIRE(w.animating());
    paint(panel_case::short_frame);
    REQUIRE(h.dismiss() && w.animating());
    paint(panel_case::tick);
    paint(panel_case::long_frame);
    REQUIRE(!w.animating());
  }
  h = w.open(p);
  REQUIRE(h.dismiss() && !w.animating());
  h = w.open(p);
  paint(panel_case::half_fade);
  REQUIRE(h.dismiss());
  owner.reset();
  paint(1ms);
  REQUIRE(!w.animating());
  owner = std::make_shared<int>();
  p.owner = owner;
  p.rtl = true;
  t.reduced_motion = true;
  h = w.open(p);
  paint(1ms);
  REQUIRE(h.dismiss());
  paint(1ms);
  REQUIRE(!w.animating());
  h = w.open(p);
  owner.reset();
  REQUIRE(w.route(key(9), 1) && !h.active());
  owner = std::make_shared<int>();
  p.owner = owner;
  bool closed = false;
  p.changed = [&](DialogChangeReason) {
    closed = true;
    REQUIRE(!w.open(bad).active());
  };
  bad = p;
  bad.changed = {};
  bad.layer.key = panel_case::missing_key;
  h = w.open(p);
  w.deactivate();
  REQUIRE(!h.active() && closed);
  fails([] {
    WindowMetrics::resolve(0, false, false);
  });
  fails([] {
    WindowMetrics::resolve(std::numeric_limits<float>::infinity(), false, false);
  });
  REQUIRE(WindowMetrics::resolve(1, false, true).border == 0);
}
void sliders() {
  fails([] {
    Slider(1, 1);
  });
  fails([] {
    Slider(0, inf);
  });
  fails([] {
    Slider(0, 1, 0, true);
  });
  auto identity = [](double d) {
    return d;
  };
  std::function<double(double)> missing;
  fails([&] {
    Slider(0, 1, missing, identity);
  });
  fails([&] {
    Slider(0, 1, identity, missing);
  });
  SliderState a{Slider(0, panel_case::maximum), 0, {}};
  REQUIRE(a.mapping.fraction(inf) == 0 && a.mapping.value(inf) == 0);
  int changes = 0;
  a.changed = [&](double, std::optional<double>) {
    ++changes;
  };
  REQUIRE(!a.handle(key(35), {}));
  REQUIRE(a.handle(key(35), box) && a.first == 100);
  REQUIRE(!a.handle(key(38), box));
  REQUIRE(a.handle(key(40), box));
  REQUIRE(a.handle(key(37), box));
  REQUIRE(a.handle(key(39), box));
  REQUIRE(a.handle(key(37), box, true));
  REQUIRE(a.handle(key(39), box, true));
  REQUIRE(changes == 6);
  REQUIRE(!a.handle(key(45), box) && !a.handle(key(1), box));
  gpui::Scene s;
  auto t = *Theme{}.snapshot();
  a.paint(s, 1, box, t, "Level");
  REQUIRE(a.handle({Kind::down, 10, 0}, box));
  REQUIRE(a.handle({Kind::move, 20, 0}, box));
  REQUIRE(!a.handle({Kind::wheel}, box));
  REQUIRE(a.handle({Kind::up, 30, 0}, box) && !a.captured);
  a.second = panel_case::upper_value;
  REQUIRE(a.handle({Kind::down, 10, 0}, box));
  REQUIRE(a.handle({Kind::up, 95, 0}, box) && a.first == 70);
  Switch sw;
  Event e{Kind::activate};
  e.repeat = true;
  REQUIRE(!sw.handle(e) && !sw.handle({Kind::down}));
  REQUIRE(sw.handle({Kind::up}));
  sw.paint(s, 4, box, "Enabled", t, panel_case::half_toggle);
  REQUIRE(sw.position == panel_case::midpoint);
  REQUIRE(sw.handle({Kind::activate}));
  sw.paint(s, 4, box, "Enabled", t, panel_case::half_toggle);
  REQUIRE(sw.position == 0);
  sw.value.disabled = true;
  REQUIRE(!sw.handle({Kind::up}));
}
void choices() {
  std::vector<Option> items{{1, "one", true}, {2, "two"}, {3, "three"}};
  Choices c(ChoiceMode::toggle_group);
  fails([&] {
    c.reset({{0, ""}});
  });
  fails([&] {
    c.reset({{1, ""}, {1, ""}});
  });
  c.reset({});
  c.cancel();
  REQUIRE(!c.active_panel());
  c.reset(items);
  c.cancel();
  REQUIRE(c.cursor() == 2);
  c.accept();
  REQUIRE(c.selected(2));
  c.accept();
  REQUIRE(!c.selected(2));
  Event e{Kind::activate};
  e.repeat = true;
  REQUIRE(!c.handle(e, 2));
  e.repeat = false;
  REQUIRE(!c.handle(e, 9) && !c.handle({Kind::up}, 1));
  REQUIRE(!c.handle(key(10), 2) && !c.handle(key(44), 2));
  REQUIRE(c.handle(e, 2));
  for (unsigned code : {37, 38, 39, 40})
    REQUIRE(c.handle(key(code), 2, true));
  Choices tabs(ChoiceMode::tabs);
  tabs.reset(items);
  tabs.reset(items);
  REQUIRE(tabs.selected(2));
  Select sel;
  sel.reset({});
  REQUIRE(!sel.open());
  for (unsigned i = 4; i <= panel_case::last_option; ++i)
    items.push_back({i, std::to_string(i)});
  sel.reset(items);
  Event wheel{Kind::wheel, 0, -panel_case::wheel_delta};
  REQUIRE(!sel.handle(wheel) && !sel.handle(key(41)));
  REQUIRE(sel.handle(key(13)) && !sel.handle(key(12)));
  gpui::Scene s;
  auto paint = [&] {
    s.nodes.clear();
    sel.paint(s, panel_case::select_id, box, view, *Theme{}.snapshot());
  };
  paint();
  REQUIRE(sel.handle(wheel));
  paint();
  REQUIRE(sel.handle(key(40)));
  paint();
  REQUIRE(sel.handle(key(38)));
  paint();
  e.code = 1;
  REQUIRE(!sel.handle(e));
  e.code = panel_case::last_option;
  e.kind = Kind::up;
  REQUIRE(sel.handle(e) && sel.value() == 25);
  paint();
  REQUIRE(s.nodes.size() == 1);
  REQUIRE(sel.handle(key(40)));
  paint();
  REQUIRE(sel.handle(key(27)));
  REQUIRE(sel.value() == 25);
}
void buttons() {
  auto t = *Theme{}.snapshot();
  Root r;
  r.tab();
  REQUIRE(!r.open({0, Layer::dialog, {1}}) && !r.open({1, Layer::dialog, {}}));
  REQUIRE(r.open({1, Layer::dialog, {2}}));
  r.deactivate();
  REQUIRE(!r.top());
  REQUIRE(corner_position(50, 50, 10, 10, view, Corner::top_right).x == 40);
  REQUIRE(corner_position(50, 50, 10, 10, view, Corner::bottom_left).y == 40);
  Button b{1, "Button"};
  b.handle({Kind::down});
  REQUIRE(b.present(box, t).color == t.accent);
  REQUIRE(!b.handle({Kind::up}, false));
  b.selected = true;
  REQUIRE(b.present(box, t).color == t.selection);
  Event e{Kind::activate};
  REQUIRE(b.handle(e));
  e.repeat = true;
  REQUIRE(!b.handle(e));
  Checkbox cb{Check::mixed};
  REQUIRE(!cb.present(1, "Mixed", box).text.empty());
  REQUIRE(!cb.handle(e) && !cb.handle({Kind::move}));
  REQUIRE(cb.handle({Kind::activate}));
  REQUIRE(cb.state == Check::on);
  cb.activate();
  REQUIRE(cb.state == Check::off);
  REQUIRE(!cb.present(1, "Off", box).text.empty());
  REQUIRE(cb.handle({Kind::up}));
  cb.disabled = true;
  cb.activate();
  REQUIRE(cb.state == Check::on);
  HoverCard card;
  card.request(1, 0ms, 0ms);
  card.leave(2);
  REQUIRE(card.visible(0ms) == 1);
  REQUIRE(TitleBar{box, {}}.hit(-1, 1) == gpui::WindowControl::client);
  NativeMenu m;
  auto owner = std::make_shared<int>();
  m.add({1, "Disabled", false}, owner, [] {
    REQUIRE(false);
  });
  REQUIRE(!m.invoke(1));
}
void otp_toast() {
  fails([] {
    OtpInput(0);
  });
  OtpInput otp(3);
  using Result = OtpInput::Event;
  for (auto s : {"", "backspace", "delete", "／", "："})
    REQUIRE(otp.edit(s) == Result::ignored);
  otp.set("Я🙂");
  REQUIRE(otp.navigate(37) && otp.cursor() == 2);
  REQUIRE(otp.navigate(39) && otp.cursor() == 6);
  otp.navigate(panel_case::right);
  otp.navigate(panel_case::home);
  otp.navigate(panel_case::left);
  REQUIRE(otp.cursor() == 0);
  REQUIRE(!otp.navigate(40));
  otp.navigate(panel_case::end);
  gpui::Scene scene;
  auto t = *Theme{}.snapshot();
  otp.paint(scene, 1, box, t, true);
  otp.edit("backspace");
  REQUIRE(otp.value() == "Я");
  otp.navigate(panel_case::home);
  otp.edit("delete");
  REQUIRE(otp.value().empty());
  otp.set("123");
  REQUIRE(otp.edit("4") == Result::ignored);
  ToastManager m;
  fails([&] {
    m.advance(-1ms);
  });
  REQUIRE(!m.dismiss(4));
  m.push({1, "sticky", Time::max()});
  m.push({2, "temporary", panel_case::half_fade});
  m.push({3, "paused", 1ms});
  m.pause(3, true);
  m.advance(panel_case::fade);
  m.paint(scene, panel_case::toast_id, view, t);
  REQUIRE(m.advance(200ms).presented.size() == 3);
  m.paint(scene, panel_case::toast_id, view, t);
  REQUIRE(m.advance(10ms).ending.empty());
  REQUIRE(m.advance(90ms).ending == std::vector<Id>{2});
  m.paint(scene, panel_case::toast_id, view, t);
  REQUIRE(!m.dismiss(2));
}
}  // namespace
}  // namespace cases
void branches() {
  using namespace cases;
  panels();
  sliders();
  choices();
  buttons();
  otp_toast();
  scrolling();
  native();
}
