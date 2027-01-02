#include "branch_cases.h"
namespace {
using namespace cases;
using gpui::Scene;
constexpr Id first = 10, second = 20, third = 30, fourth = 40;
constexpr auto tick = 100ms;
const Event click{Kind::activate}, motion{Kind::move};
struct Isolated final : gpui::Clipboard {
  std::string value;
  void write(std::string text) override { value = std::move(text); }
  std::optional<std::string> read() override { return value; }
};
auto& node(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
// component/clipboard.rs and live_region.rs
void feedback(const ThemeTokens& t) {
  Isolated store;
  ClipboardButton copy;
  Scene s;
  copy.text = "Text";
  copy.paint(s, first, box, t, 0ms);
  REQUIRE(node(s, first).accessibleName == "Copy" && !copy.handle(motion, store) && copy.handle(click, store) &&
          store.read() == "Text");
  bool called = false;
  copy.source = [] {
    return "New";
  };
  copy.copied = [&] {
    called = true;
  };
  REQUIRE(copy.handle(click, store) && store.read() == "New" && called);
  Services services;
  services.translate = [](auto name) {
    return "!" + std::string(name);
  };
  s.clear();
  copy.paint(s, first, box, t, tick, &services);
  REQUIRE(node(s, first).text == "!Copied");
  copy.disabled = true;
  REQUIRE(!copy.handle(click, store));
  s.clear();
  copy.paint(s, first, box, t, 2s);
  REQUIRE(node(s, first).ariaDisabled);
  LiveRegion region;
  std::string spoken;
  s.clear();
  region.paint(s, first, box, t);
  REQUIRE(s.nodes.empty() && region.update("Initial"));
  region.priority = Politeness::assertive;
  region.announce = [&](auto text, auto level) {
    REQUIRE(level == Politeness::assertive);
    spoken = text;
  };
  REQUIRE(region.update("Done") && !region.update("Done") && spoken == "Done");
  region.paint(s, first, box, t);
  REQUIRE(node(s, first).accessibleName == "Done" && !node(s, first).tabStop);
  REQUIRE(!region.update("") && spoken == "Done");
#ifdef GPUI_HAS_WINDOWS
  REQUIRE(!LiveRegion::notify_window(nullptr, "Ignored", Politeness::polite));
#endif
}
// component/notification.rs and base/toast.rs. Close by category, per-corner stacking and focus pauses.
void notifications(ThemeTokens t) {
  NotificationList list;
  Scene s;
  std::string events;
  auto draw = [&](Time dt, Id focus = 0) {
    s = Scene{};
    list.paint(s, view, t, dt, focus);
  };
  Notification n{first, "One", "Notice", "job"};
  n.delivery = NotificationDelivery::system;
  list.push(n);
  REQUIRE(!list.size());
  list.send_system = [&](const Notification& note) {
    events += note.system_tag();
  };
  n.delivery = NotificationDelivery::both;
  n.closed = [&] {
    events += "!";
  };
  n.timeout = tick;
  list.push(n);
  REQUIRE(events == "gpui-kit/job/10" && list.animating());
  n.delivery = NotificationDelivery::in_app;
  n.id = second;
  n.corner = Corner::bottom_left;
  n.clicked = [&] {
    events += "*";
  };
  list.push(n);
  n.id = third;
  n.corner = Corner::bottom_right;
  n.closable = false;
  n.category = "other";
  n.closed = {};
  list.push(n);
  draw(1s, first);
  REQUIRE(node(s, first).bounds.y < node(s, second).bounds.y && node(s, second).bounds.x < node(s, third).bounds.x &&
          node(s, first + 1).parent == first);
  REQUIRE(!list.handle(motion, fourth) && !list.handle(click, third + 1) && !list.handle(click, first));
  REQUIRE(list.handle(motion, second + 1));
  draw(tick, first + 1);
  REQUIRE(!node(s, third).hitTest && list.size() == 3);
  REQUIRE(list.handle({Kind::leave}, second) && !list.handle({Kind::leave}, second));
  REQUIRE(list.handle(click, second) && !list.handle(click, second) && events.ends_with("*"));
  REQUIRE(list.dismiss_category("job") == 1 && !list.dismiss(first));
  draw(1s);
  REQUIRE(!list.size() && !list.animating() && events.ends_with("*!!"));
  n.id = fourth;
  n.corner = Corner::top_left;
  n.timeout = Time::max();
  n.closable = true;
  t.reduced_motion = true;
  list.push(n);
  n.message = "Updated";
  list.push(n);
  draw(0ms);
  REQUIRE(list.size() == 1 && node(s, fourth).text.ends_with("Updated") && !list.animating());
  REQUIRE(!list.handle({Kind::down}, fourth) && list.handle(click, fourth + 1));
  draw(0ms);
  REQUIRE(!list.size());
  n.title.clear();
  n.timeout = tick;
  list.push(n);
  draw(0ms);
  REQUIRE(list.animating() && node(s, fourth).text == n.message && list.handle(motion, fourth));
  draw(1s, fourth);
  REQUIRE(!list.animating() && list.size() == 1);
  list.clear();
  draw(0ms);
  REQUIRE(!list.size());
  n.id = 0;
  fails([&] {
    list.push(n);
  });
  n.id = std::numeric_limits<Id>::max();
  fails([&] {
    list.push(n);
  });
  n.id = first;
  n.timeout = -tick;
  fails([&] {
    list.push(n);
  });
  n.timeout = tick;
  list.push(n);
  n.id = first + 1;
  fails([&] {
    list.push(n);
  });
  s = Scene{};
  constexpr int above = 50000;
  s.defer(Button{fourth, "Panel"}.present(box, t), above);
  list.paint(s, view, t, 0ms);
  REQUIRE(node(s, first).zIndex > above);
  n.id = first - 1;
  fails([&] {
    list.push(n);
  });
}
}  // namespace
void overlay_notices() {
  auto t = Theme{}.snapshot();
  feedback(*t);
  notifications(*t);
}
