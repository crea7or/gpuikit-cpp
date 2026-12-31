// Each case reproduces a defect found while reviewing the first preview.
#include <map>
#include <random>
#include <thread>

#include "branch_cases.h"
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
        if (same != shown.end())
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
  // Choices presents an arbitrary window of its options.
  Choices choices(ChoiceMode::radio);
  choices.reset(items);
  const auto part = choices.present({0, 5, 10, 10}, 10, 3, 2);
  REQUIRE(part.nodes.size() == 2 && part.nodes.front().id == 4);
  REQUIRE(part.nodes.front().bounds.y == 35);
  REQUIRE(choices.present(box, 10, 5000, 2).nodes.empty());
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
struct Counting final : gpui::TextSystem {
  std::reference_wrapper<gpui::TextSystem> native;
  size_t calls = 0;
  bool deferred = false;
  std::unique_ptr<gpui::TextLayout> shape_styled(const gpui::ShapingRequest& request) override {
    ++calls;
    return native.get().shape_styled(request);
  }
  explicit Counting(gpui::TextSystem& base) : native(base) {}
  bool uniform_ascii_rows() const noexcept override { return deferred && native.get().uniform_ascii_rows(); }
  std::unique_ptr<gpui::TextLayout> shape(
      const std::string& text, float width, bool wrap, float size, bool rtl) override {
    ++calls;
    return native.get().shape(text, width, wrap, size, rtl);
  }
};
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
  Counting counter(sys);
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
  Counting counter(sys);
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
  Counting counter(sys);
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
            return InlineElement{"chip", 40, 30, 22, {}};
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
    for (auto i = 5 + pick(60); i > 0; --i)
      source += blocks.at(pick(blocks.size()));
    const auto doc = std::make_shared<const Document>(markdown(source, round % 2 ? chips() : MarkdownExtensions{}));
    const auto size = doc->display.size();
    gpui::LayoutCache cache(sys), reference(sys);
    InlineFlow flow(doc), full(doc);
    TextViewStyle style;
    style.rtl = round % 4 == 3;
    float width = 300, height = 400;
    flow.layout(cache, width, height, style);
    for (size_t step = 0; step < 20; ++step) {
      switch (pick(6)) {
        case 0:
          style.size = static_cast<float>(12 + 4 * pick(3));
          [[fallthrough]];
        case 1:
          width = static_cast<float>(120 + pick(600));
          height = static_cast<float>(100 + pick(500));
          flow.layout(cache, width, height, style);
          break;
        case 2:
          flow.scroll(cache, static_cast<double>(pick(2000)) - 1000);
          break;
        case 3:
          flow.scroll_to(cache, static_cast<double>(pick(static_cast<size_t>(flow.height()) + 100)));
          break;
        case 4: {
          const auto byte = full.hit(static_cast<float>(pick(300)), static_cast<float>(pick(5000)));
          const auto caret = flow.reveal(cache, byte);
          REQUIRE(caret.y > -.1f && caret.y + caret.h < height + .1f);
          break;
        }
        default: {
          // Measuring must not move the text in view.
          const auto before = flow.selection({0, size});
          flow.measure(cache, pick(20));
          REQUIRE(flow.selection({0, size}) == before);
        }
      }
      full.layout_all(reference, width, style);
      full.wheel(flow.horizontal_offset() - full.horizontal_offset());
      const auto shift = compare_view(flow, full, width, height, size);
      const auto x = static_cast<float>(pick(700)) - 50, y = static_cast<float>(pick(static_cast<size_t>(height) - 4));
      const auto hit = flow.hit(x, y);
      // Rounding can move a point across the edge of a line.
      REQUIRE(std::ranges::any_of(std::array{0.f, -.1f, .1f}, [&](float nudge) {
        return hit == full.hit(x, static_cast<float>(y + shift) + nudge);
      }));
    }
    while (flow.measure(cache, 7)) {}
    REQUIRE(flow.settled() && flow.height() == full.height());
    flow.scroll_to(cache, 0);
    full.wheel(flow.horizontal_offset() - full.horizontal_offset());
    REQUIRE(compare_view(flow, full, width, height, size) == 0);
  }
}
void visible_flows(gpui::TextSystem& sys) {
  constexpr float height = 200;
  std::string source;
  for (size_t i = 0; i < regression_case::sentence_count; ++i)
    source += "paragraph " + std::to_string(i) + " with enough text to wrap\n\n";
  const auto doc = std::make_shared<const Document>(markdown(source));
  const auto size = doc->display.size();
  Counting counter(sys);
  gpui::LayoutCache cache(counter);
  InlineFlow flow(doc);
  REQUIRE(flow.measure(cache, 5) == regression_case::sentence_count && !flow.settled());
  REQUIRE(flow.scroll(cache, 5) == 5 && flow.reveal(cache, 0) == Rect{});
  flow.scroll_to(cache, 5);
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
            flow.scroll_to(cache, flow.height() / 2.);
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
  flow.scroll_to(cache, flow.height() / 3.);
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
  REQUIRE(flow.scroll(cache, -10) == 0 && std::abs(flow.scroll(cache, 15) - 5) < .01);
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
  REQUIRE(std::abs(caret.y + caret.h - height) < .01f && flow.hit(0, caret.y + 1) == start);
  const auto place = flow.offset();
  REQUIRE(flow.reveal(cache, start) == caret && flow.offset() == place);
  REQUIRE(flow.reveal(cache, doc->display.find("paragraph 900")).y == 0);
  caret = flow.reveal(cache, size);
  REQUIRE(caret.y > 0 && caret.y + caret.h < height + .01f);

  // Only the paragraphs near the view keep their layouts.
  flow.scroll_to(cache, flow.height() / 2.);
  while (flow.measure(cache, 100)) {}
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
  full.scroll_to(reference, 5);
  REQUIRE(full.offset() == 0 && full.reveal(reference, start).y > 1000);

  const auto empty_doc = std::make_shared<const Document>(markdown(""));
  InlineFlow empty(empty_doc);
  empty.layout(cache, regression_case::width, height);
  empty.scroll_to(cache, 5);
  REQUIRE(empty.settled() && empty.height() == 0 && empty.scroll(cache, 5) == 5 && empty.hit(5, 5) == 0);
  REQUIRE(empty.reveal(cache, 0) == Rect{});
}
void interrupted_flows(gpui::TextSystem& sys) {
  constexpr float height = 200;
  std::string source;
  for (size_t i = 0; i < 200; ++i)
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
    flow.scroll_to(cache, 1000);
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
    flow.scroll_to(cache, 5000);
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
  flow.paint(expected, {0, 0, 300, height}, 1);
  size_t drawn = 0;
  flow.paint(actual, {0, 0, 300, height}, 1, [&](const InlineRenderContext& context, const InlineElement& child) {
    if (drawn++ == 0) {
      REQUIRE(flow.resize_object(doc->objects.begin()->first, 80, 50, 40));
      flow.layout(cache, regression_case::list_width, 50);
      flow.scroll_to(cache, 3000);
    }
    return gpui::Element{context.id, context.bounds, child.fallback};
  });
  REQUIRE(drawn > 2 && expected.nodes.size() == actual.nodes.size());
  for (size_t i = 0; i < expected.nodes.size(); ++i)
    REQUIRE(expected.nodes[i].id == actual.nodes[i].id && expected.nodes[i].bounds == actual.nodes[i].bounds);

  // Resized objects count wherever they are: at the top, in view, or far away.
  flow.layout(cache, regression_case::width, height);
  flow.scroll_to(cache, 1000);
  while (flow.measure(cache, 50)) {}
  const auto total = flow.height();
  REQUIRE(full.resize_object(doc->objects.begin()->first, 80, 50, 40));
  for (const size_t skip : {60, 40, 199}) {
    const auto byte = std::next(doc->objects.begin(), static_cast<ptrdiff_t>(skip))->first;
    REQUIRE(flow.resize_object(byte, 80, 50, 40) && full.resize_object(byte, 80, 50, 40));
  }
  flow.layout(cache, regression_case::width, height);
  full.layout_all(reference, regression_case::width);
  compare_view(flow, full, regression_case::width, height, size);
  while (flow.measure(cache, 50)) {}
  REQUIRE(flow.height() == full.height() && flow.height() > total);

  // The horizontal range grows with the wide lines that have been laid out.
  source = "```cpp\nint short_line;\n";
  for (size_t i = 0; i < 100; ++i)
    source += "x;\n";
  source += "int a_very_long_name_for_a_line = that_does_not_fit_in_the_view + at_all;\n```";
  const auto code = std::make_shared<const Document>(markdown(source));
  InlineFlow wide(code);
  wide.layout(cache, regression_case::list_width, height);
  const auto near_range = 1000 - wide.wheel(1000);
  while (wide.measure(cache, 50)) {}
  wide.wheel(-1000);
  REQUIRE(1000 - wide.wheel(1000) > near_range + 100);
  const auto last = code->display.find("at_all");
  const auto caret = wide.reveal(cache, last);
  REQUIRE(wide.hit(caret.x + 1, caret.y + 2) == last);
  REQUIRE(std::abs(wide.selection({last, last + 1}).at(0).x - caret.x) < .01f);
}
void flow_regressions(gpui::TextSystem& sys) {
  Counting counter(sys);
  gpui::LayoutCache cache(counter);
  constexpr float width = 120, height = 100;
  auto code = std::make_shared<const Document>(markdown("~~~cpp\n" + std::string(120, 'W') + "\n~~~"));
  InlineFlow wide(code);
  wide.layout(cache, width, height);
  const auto last = code->display.rfind('W');
  const auto caret = wide.reveal(cache, last);
  REQUIRE(caret.x >= 0 && caret.x < width && wide.horizontal_offset() > 0);
  REQUIRE(wide.hit(caret.x + .5f, caret.y + 1) == last);
  REQUIRE(std::abs(wide.selection({last, last + 1}).at(0).x - caret.x) < .01f);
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
  for (int i = 0; i < 12; ++i)
    lines->display += "x\n";
  InlineFlow scroll(lines);
  scroll.layout(cache, width, height);
  constexpr double distance = 500;
  const auto spare = scroll.scroll(cache, distance);
  REQUIRE(std::abs(scroll.offset() + spare - distance) < .001);
  REQUIRE(std::abs(scroll.offset() + height - scroll.height()) < .001);
  REQUIRE(std::abs(scroll.scroll(cache, -distance) + spare) < .001);
  REQUIRE(scroll.offset() == 0);
  while (scroll.measure(cache, 1)) {}
  const auto total = scroll.height();
  scroll.scroll_to(cache, total / 2);
  REQUIRE(std::abs(scroll.offset() - total / 2) < .001);
  auto tall = std::make_shared<const Document>(markdown(sentences(20) + "\n\n**chip**", chips()));
  InlineFlow growing(tall);
  REQUIRE(growing.resize_object(tall->objects.begin()->first, 40, 300, 22));
  growing.layout(cache, width, height);
  const auto estimated = growing.height();
  const auto remaining = growing.scroll(cache, regression_case::overscroll);
  REQUIRE(growing.height() > estimated);
  REQUIRE(std::abs(growing.offset() + remaining - regression_case::overscroll) < .001);

  auto links = std::make_shared<const Document>(markdown("[example](https://example.com)\n\n" + sentences(1000)));
  InlineFlow colors(links);
  colors.layout(cache, width, height);
  while (colors.measure(cache, 50)) {}
  const auto measured = colors.height();
  cache.clear();
  counter.calls = 0;
  TextViewStyle style;
  style.link = 0xabcdef;
  style.foreground = 0x123456;
  colors.layout(cache, width, height, style);
  REQUIRE(colors.settled() && colors.height() == measured && counter.calls == 0);
  gpui::Scene scene;
  colors.paint(scene, {0, 0, width, height}, 1);
  REQUIRE(scene.nodes.front().foreground == style.foreground);
  REQUIRE(scene.nodes.front().runs.at(0).color == style.link);

  auto doc = std::make_shared<const Document>(markdown("**x** and **y**", chips()));
  const auto byte = doc->objects.rbegin()->first;
  InlineFlow objects(doc);
  REQUIRE(objects.resize_object(byte, 50, 30, 22));
  objects.layout(cache, 400, height);
  const auto check = [&](float expected, bool resize) {
    gpui::Scene target;
    size_t count = 0;
    objects.paint(target, {0, 0, 400, height}, 1, [&](InlineRenderContext context, const InlineElement& child) {
      if (++count == 1) {
        if (resize)
          REQUIRE(objects.resize_object(byte, 90, 30, 22));
      } else {
        REQUIRE(context.bounds.w == expected && child.width == expected);
      }
      return gpui::Element{context.id, context.bounds, child.fallback};
    });
    REQUIRE(count == 2);
  };
  check(50, true);
  Interrupted broken(sys);
  broken.remaining = 0;
  gpui::LayoutCache failed(broken);
  fails<std::runtime_error>([&] {
    objects.layout(failed, 400, height);
  });
  check(50, false);
  REQUIRE(objects.settled());
  objects.layout(cache, 400, height);
  check(90, false);

  std::vector<gpui::LayoutCache::Value> held;
  cache.clear();
  const auto lookup = [&](unsigned i) {
    gpui::TextRun run{0, 1, 15};
    run.color = i + 1;
    return cache.styled("x", 200, false, 15, false, {run});
  };
  for (unsigned i = 0; i < 512; ++i)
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
}  // namespace
void regressions() {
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
  compositions(*sys);
  carets(*sys);
  large_documents(*sys);
  large_selection(*sys);
  layout_caches(*sys);
  random_views(*sys);
  visible_flows(*sys);
  interrupted_flows(*sys);
  flow_regressions(*sys);
  inline_flows(*sys);
#endif
}
}  // namespace cases
