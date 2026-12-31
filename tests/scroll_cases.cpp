#include <gpui_kit/backend.h>

#include <thread>

#include "branch_cases.h"
namespace scroll_case {
using namespace std::chrono_literals;
inline constexpr auto timeout = 5s;
inline constexpr auto chip_size = 12;
inline constexpr auto baseline = 5;
inline constexpr auto short_measure = 25.;
inline constexpr auto tall_measure = 30.;
inline constexpr auto row_height = 50;
inline constexpr auto offset = 20;
inline constexpr auto expanded_view = 180;
inline constexpr auto measured_height = 60;
inline constexpr auto extent = 1000;
inline constexpr auto near_end = 95;
inline constexpr auto track = 100;
inline constexpr auto small_view = 10;
inline constexpr auto thumb = 80;
inline constexpr auto jump = 81;
inline constexpr auto viewport = 30;
}  // namespace scroll_case
namespace cases {
namespace {
void services() {
  constexpr unsigned max = gpui::Image::maxEdge;
  for (auto [w, h] :
       std::array<std::pair<unsigned, unsigned>, 5>{{{0, 1}, {1, 0}, {max + 1, 1}, {1, max + 1}, {max, max}}})
    REQUIRE(!icon("<svg/>", w, h));
  REQUIRE(!icon("", 1, 1));
  auto owner = std::make_shared<int>();
  Highlighter worker(1);
  int count = 0;
  auto receive = [&](auto spans) {
    REQUIRE(!spans.empty());
    ++count;
  };
  REQUIRE(!worker.request(1, owner, 0, 0, "cpp", "int", {}));
  REQUIRE(!worker.request(1, {}, 0, 0, "cpp", "int", receive));
  REQUIRE(!worker.request(1, owner, 0, 0, std::string(65, 'x'), "int", receive));
  for (auto src : {"int", "int", "struct"}) {
    REQUIRE(worker.request(1, owner, 0, 0, "cpp", src, receive));
    REQUIRE(!worker.request(2, owner, 0, 0, "cpp", "int", receive));
    auto until = std::chrono::steady_clock::now() + scroll_case::timeout;
    while (!worker.dispatch()) {
      REQUIRE(std::chrono::steady_clock::now() < until);
      std::this_thread::sleep_for(1ms);
    }
  }
  REQUIRE(count == 3);
  REQUIRE(highlight("rs", "int auto fn let return if else struct").size() == 8);
  REQUIRE(highlight("c++", std::string(65537, 'a')).empty());
  REQUIRE(!highlight("c++", "int").empty());
}
void documents() {
  auto d = std::make_shared<Document>(markdown("éx"));
  fails<std::out_of_range>([&] {
    d->copy({2, 1});
  });
  fails<std::out_of_range>([&] {
    d->copy({0, scroll_case::offset});
  });
  fails([&] {
    d->copy({1, 2});
  });
  REQUIRE(d->copy({0, 0}, true).empty());
  TextSelection sel;
  sel.detach(1);
  fails([&] {
    sel.attach(0, 1, {});
  });
  fails([&] {
    sel.attach_lazy(0, 1, {});
  });
  sel.attach(0, 1, d);
  sel.attach(0, 1, d);
  sel.attach(1, 1, d);
  REQUIRE(sel.copy({1, 2}, {1, 0}) == "é");
  sel.attach_lazy(2, 2, [] {
    return std::shared_ptr<Document>{};
  });
  REQUIRE(sel.copy({1, 0}, {2, 0}).empty());
  constexpr auto end = std::numeric_limits<size_t>::max();
  sel.attach(end, 3, d);
  fails<std::overflow_error>([&] {
    sel.attach(end, 4, d);
  });
  for (InlineElement obj : std::array<InlineElement, 4>{{{"x", 1, 1, 2, {}},
                                                         {"x", 1, 1, -1, {}},
                                                         {"x", -1, 1, 0, {}},
                                                         {"x", std::numeric_limits<float>::infinity(), 1, 0, {}}}}) {
    MarkdownExtensions ext{{}, {[obj](auto, auto&, auto) {
                             return obj;
                           }}};
    REQUIRE(markdown("hello", ext).objects.empty());
  }
  MarkdownExtensions ext{{}, {[](auto, auto&, auto) {
                           return InlineElement{
                               "chip", scroll_case::chip_size, scroll_case::chip_size, scroll_case::baseline, {}};
                         }}};
  auto rich = markdown("**hello**\n\n[link]()\n\n~~~\n~~~", ext);
  REQUIRE(!rich.objects.empty());
  REQUIRE(rich.copy({0, 2}) == "he");
  rich.present(1, box);
  REQUIRE(markdown(std::string("a\0b", 3)).display.size() > 2);
  REQUIRE(!markdown("1.\tfirst\n2. second\n\n- \n\n|a|b|\r\n|-|-|\r\n|1|2|").display.empty());
}
void anchoring() {
  {
    MessageScroller list;
    list.resize(scroll_case::viewport);
    REQUIRE(list.reset(std::array{Row{1, 10}, Row{2, 10}, Row{3, 10}, Row{4, 10}}));
    auto initial = list.generation();
    REQUIRE(list.splice(1, 1, std::array{Row{2, 40}}));
    REQUIRE(!list.remeasure(initial, std::array{Row{2, 1}}));
    REQUIRE(list.limit() == 40);
    auto revision = list.generation();
    REQUIRE(list.reconcile(2, 5));
    REQUIRE(!list.remeasure(revision, std::array{Row{5, 10}}));
    REQUIRE(list.measure(4, 10, [](Id) {
      return scroll_case::short_measure;
    }) == 4);
    revision = list.generation();
    REQUIRE(!list.invalidate_range(5, 0) && !list.invalidate_range(3, 2));
    REQUIRE(list.invalidate_range(4, 0) && list.generation() == revision);
    REQUIRE(list.invalidate_range(1, 2));
    REQUIRE(!list.remeasure(revision, std::array{Row{3, 50}}));
    REQUIRE(list.measure(4, 10, [](Id id) {
      REQUIRE(id == 5 || id == 3);
      return scroll_case::tall_measure;
    }) == 2);
    REQUIRE(list.limit() == 80);
    int calls = 0;
    REQUIRE(list.measure(5, 4, [&](Id) {
      ++calls;
      REQUIRE(list.reset(std::array{Row{7, 60}}));
      return 100.;
    }) == 0);
    REQUIRE(calls == 1 && list.size() == 1 && list.limit() == 30);
  }
  MessageScroller m;
  REQUIRE(m.visible().empty());
  m.resize(scroll_case::small_view);
  fails([&] {
    m.seek(inf);
  });
  fails([&] {
    m.resize(-1);
  });
  fails([&] {
    m.wheel(inf);
  });
  fails([&] {
    m.transition(-1ms);
  });
  REQUIRE(m.wheel(0) == 0 && !m.jump(9));
  REQUIRE(!m.splice(1, 0, {}) && !m.splice(0, 1, {}) && m.splice(0, 0, {}));
  constexpr double big = std::numeric_limits<double>::max();
  REQUIRE(!m.reset(std::array{Row{1, big}, Row{2, big}}));
  for (Row r : std::array{Row{0, 1}, Row{1, 0}, Row{1, inf}})
    REQUIRE(!m.reset(std::array{r}));
  std::array rows{Row{1, scroll_case::row_height},
                  Row{2, scroll_case::row_height},
                  Row{3, scroll_case::row_height},
                  Row{4, scroll_case::row_height}};
  REQUIRE(m.reset(rows));
  REQUIRE(!m.remeasure(m.generation(), std::array{Row{99, 1}}) && !m.remeasure(m.generation(), std::array{Row{1, -1}}));
  REQUIRE(!m.reconcile(1, 0) && !m.reconcile(1, 2));
  REQUIRE(m.jump(4) && m.reconcile(4, 5) && m.jump(5));
  REQUIRE(m.splice(2, 2, {}) && m.size() == 2);
  m.seek(scroll_case::offset);
  REQUIRE(m.splice(0, 2, {}) && m.offset() == 0);
  REQUIRE(m.append(rows));
  m.seek(0);
  m.resize(scroll_case::expanded_view);
  REQUIRE(!m.measure(1, 0, {}) && !m.measure(1, 1, {}));
  fails([&] {
    m.measure(1, 1, [](Id) {
      return -1;
    });
  });
  REQUIRE(m.measure(1, 1, [&](Id) {
    m.measure(2, 0, {});
    return 42;
  }) == 0);
  auto height = [](Id) {
    return scroll_case::measured_height;
  };
  REQUIRE(m.measure(3, 1, height) == 1);
  REQUIRE(m.measure(3, 20, height) == 3);
  REQUIRE(m.measure(3, 20, height) == 0);
}
}  // namespace
void scrolling() {
  services();
  documents();
  anchoring();
  Scrollbar b;
  fails([&] {
    b.opacity(-1ms, false);
  });
  fails([&] {
    b.wheel(inf);
  });
  fails([&] {
    b.thumb(inf);
  });
  b.resize(scroll_case::extent, scroll_case::track);
  b.press(0, 0);
  b.press(scroll_case::near_end, scroll_case::track);
  REQUIRE(b.offset() == 100);
  b.press(0, scroll_case::track);
  REQUIRE(b.offset() == 0);
  b.press(1, scroll_case::track);
  REQUIRE(b.opacity(4s, false) == 1);
  b.drag(inf, scroll_case::track);
  b.drag(scroll_case::small_view, scroll_case::small_view);
  REQUIRE(b.offset() == 0);
  MessageScroller m;
  gpui::Scene s;
  MessageRenderers slots{[](Row row, Rect r) {
                           gpui::Element e{row.key, r, "row"};
                           e.automationId = "custom";
                           return e;
                         },
                         scroll_case::thumb,
                         scroll_case::jump,
                         [](Rect r) {
                           return gpui::Element{scroll_case::jump, r, "End"};
                         }};
  auto send = [&](Kind kind, Id id, float y = 0) {
    return m.handle({kind, 0, y}, id, slots);
  };
  m.present(s, {}, slots);
  m.present(s, {0, 0, scroll_case::viewport, 0}, slots);
  REQUIRE(!send(Kind::down, 80));
  m.present(s, box, slots);
  REQUIRE(m.append(std::array{Row{1, 500}, Row{2, 500}}));
  m.seek(0);
  m.present(s, box, slots);
  REQUIRE(s.nodes.back().text == "End");
  REQUIRE(!send(Kind::down, 81) && !send(Kind::activate, 80));
  REQUIRE(send(Kind::down, 80) && send(Kind::move, 80, 2) && send(Kind::up, 80, 5));
  REQUIRE(m.offset() > 0 && send(Kind::up, 81) && m.following_tail());
  REQUIRE(m.transition(1ms) == 0);
  m.seek(2);
  REQUIRE(send(Kind::activate, 81) && m.following_tail());
  m.scrollbar = m.jump_button = false;
  m.present(s, box, slots);
  REQUIRE(!send(Kind::up, 81));
}
}  // namespace cases
