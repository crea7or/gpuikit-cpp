#include "branch_cases.h"
#include "../src/key_codes.h"
namespace {
using namespace cases;
using gpui::Scene;
constexpr Id root = 100, first = 1, second = 2, third = 3, last = 4;
constexpr unsigned f1 = 112, f3 = 114, f12 = 123;
constexpr size_t long_count = 20000;
const Event down{Kind::down}, up{Kind::up}, click{Kind::activate}, cancel{Kind::cancel};
const gpui::Element& node(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
// gpui-base history.rs, undo_history.rs and selection/mod.rs
void history() {
  History<int> h(2);
  REQUIRE(!h.back() && !h.forward() && !h.remove_current());
  h.replace_current(1);
  h.push(2);
  h.push(3);
  REQUIRE(h.entries().size() == 2 && *h.back() == 2 && !h.can_back());
  h.replace_current(4);
  REQUIRE(*h.forward() == 3 && *h.back() == 4 && h.remove_current() == 4);
  REQUIRE(h.forward_entries().size() == 1 && *h.forward() == 3);
  h.push(2);
  h.back();
  h.retain([](int n) {
    return n != 2;
  });
  REQUIRE(!h.can_forward());
  h.clear();
  REQUIRE(!h.current());
  History<int> zero(0);
  zero.push(1);
  REQUIRE(!zero.current());
  constexpr auto interval = 10ms, late = 30ms;
  constexpr int replacement = 5, joined = 6, standalone = 7;
  UndoHistory<int> u(2, interval);
  u.push(1, 0ms);
  u.push(2, interval);
  u.push(3, late);
  REQUIRE(u.undo() == std::vector<int>{3} && u.undo() == std::vector<int>{2, 1} && u.undo().empty());
  REQUIRE(u.redo() == std::vector<int>{1, 2});
  u.set_ignoring(true);
  u.push(4);
  REQUIRE(u.can_redo());
  u.set_ignoring(false);
  u.push(replacement);
  REQUIRE(u.redo().empty());
  u.start_grouping();
  u.push(joined);
  u.end_grouping();
  u.push(standalone);
  REQUIRE(u.undo() == std::vector<int>{7} && u.undo() == std::vector<int>{6, 5} && !u.can_undo());
  u.clear();
  REQUIRE(!u.can_redo());
  UndoHistory<int> none(0);
  none.push(1);
  REQUIRE(!none.can_undo());
  SelectionModel m;
  std::vector<Id> ids{first, third, second, last};
  REQUIRE(!m.select(ids, 0) && !m.select(ids, root) && m.select(ids, third));
  REQUIRE(!m.select(ids, third) && m.select(ids, last, false, true));
  REQUIRE(m.selected(ids) == std::vector<Id>{third, second, last} && m.anchor() == third && m.lead() == last);
  REQUIRE(m.select(ids, second, true) && !m.contains(second) && m.select(ids, first, true));
  m.retain(std::span(ids).subspan(1));
  REQUIRE(!m.anchor() && !m.lead());
  m.clear();
  REQUIRE(m.selected(ids).empty());
}
// gpui-base input/base/mask_pattern.rs
void masks(gpui::TextSystem& sys, const ThemeTokens& t) {
  MaskPattern mask("(AA)999-999");
  REQUIRE(mask.mask("AB123456") == "(AB)123-456" && mask.mask("(AB123-456") == "(AB)123-456");
  REQUIRE(mask.unmask("(AB)123-456") == "AB123456" && mask.unmask("AB123456") == "AB123456");
  REQUIRE(mask.valid("(AB)123-456") && !mask.valid("12AB345") && mask.mask("AB123--") == "(AB)123-");
  REQUIRE(mask.placeholder() == "(__)___-___" && MaskPattern("").mask("a") == "a");
  REQUIRE(MaskPattern("#*").mask("你a🙂") == "a🙂");
  auto number = MaskPattern::number();
  REQUIRE(number.mask("-1234567.89") == "-1,234,567.89" && number.unmask("1,234.00") == "1234");
  REQUIRE(number.mask(".5") == "0.5" && number.unmask("1,234.1") == "1234.1");
  Input input(sys, view.w);
  InputGroup group{input, "Reference", ""};
  group.mask = MaskPattern("99-99");
  group.leading = [](auto& scene, Rect r, auto& theme) {
    scene.add(Button{first, "+"}.present(r, theme));
  };
  group.trailing = group.leading;
  Scene scene;
  group.paint(scene, root, box, t, root);
  REQUIRE(group.field.w == 40 && group.handle({Kind::input, 0, 0, "1234"}) && input.model().text() == "12-34");
  input.select({2, 2});
  REQUIRE(group.handle(key(key_code::del)) && input.model().text() == "12-4");
  REQUIRE(group.handle({Kind::replace_text, 0, 0, "12-"}) && group.handle({Kind::backspace}) &&
          input.model().text() == "1");
  group.mask.reset();
  REQUIRE(group.handle({Kind::input, 0, 0, "X"}));
  group.disabled = true;
  REQUIRE(!group.handle(down));
}
void editors(gpui::TextSystem& sys, const ThemeTokens& t) {
  Editor editor(sys);
  editor.language = "cpp";
  auto handle = [&](const Event& e) {
    return editor.handle(e, root, root);
  };
  auto draw = [&] {
    Scene scene;
    editor.paint(scene, root, view, t, root);
    return scene;
  };
  int changes = 0;
  editor.changed = [&](auto) {
    ++changes;
  };
  editor.set_text("auto foo = 1;\n    foo();\nFOO fooz");
  REQUIRE(!changes && editor.find("foo") && editor.control().model().selection() == gpui::TextRange{5, 8});
  REQUIRE(handle(key(f3)) && editor.control().model().selection().first == 18);
  REQUIRE(editor.find("foo", true, false, true) && editor.control().model().selection().first == 5);
  REQUIRE(editor.find("foo", true, false, true) && editor.control().model().selected_text() == "FOO");
  REQUIRE(!editor.find("") && !editor.find("none"));
  constexpr gpui::TextRange identifier{5, 8};
  editor.diagnostics({{{0, 4}, "Error"}, {identifier, "Warning", Diagnostic::Severity::warning}});
  editor.inline_tokens({{identifier, "foo", t.selection}});
  auto s = draw();
  REQUIRE(std::ranges::any_of(s.nodes, [](auto& n) {
    return !n.runs.empty();
  }));
  fails([&] {
    editor.diagnostics({{{0, long_count}, "bad"}});
  });
  fails([&] {
    editor.inline_tokens({{{1, 3}, "a"}, {{2, 4}, "b"}});
  });
  REQUIRE(!editor.fold(2, 1) && !editor.fold(0, 3) && editor.fold(0, 1));
  auto folded = draw();
  REQUIRE(node(folded, root).text == "auto foo = 1; ...\nFOO fooz");
  auto number = [](const Scene& scene, std::string_view text) {
    return std::ranges::find(scene.nodes, text, &gpui::Element::text) != scene.nodes.end();
  };
  REQUIRE(number(s, "1") && number(s, "2") && number(s, "3"));
  REQUIRE(number(folded, "1") && !number(folded, "2") && number(folded, "3"));
  REQUIRE(handle(key(key_code::escape)) && editor.fold(0, 2));
  draw();
  REQUIRE(handle(down));
  REQUIRE(editor.replace_all("foo", "bar") == 3 && changes == 1 && editor.replace_all("", "") == 0);
  REQUIRE(handle(key('Z', true)) && editor.text().starts_with("auto foo"));
  editor.set_text("    a");
  editor.select({editor.text().size(), editor.text().size()});
  REQUIRE(handle(key(key_code::enter)) && editor.text() == "    a\n    ");
  REQUIRE(handle(key(key_code::tab)) && editor.text().ends_with("        "));
  REQUIRE(handle({Kind::input, 0, 0, "("}) && editor.text().ends_with("()"));
  editor.mark({}, "漢", {1, 1});
  REQUIRE(editor.control().model().composition().has_value());
  editor.cancel();
  REQUIRE(editor.text().ends_with("()"));
  editor.mark({}, "漢", {1, 1});
  editor.commit("字");
  REQUIRE(editor.text().ends_with("(字)"));
  editor.set_text("abc");
  REQUIRE(!handle(key(key_code::space, true)));
  editor.completions = [](auto, size_t) {
    return std::vector<EditorAction>{{"one", {0, 1}, "X"}, {"two", {0, 1}, "Y"}};
  };
  editor.code_actions = editor.completions;
  REQUIRE(handle(key(key_code::space, true)) && handle(key(key_code::down)) && node(draw(), root + 1).deferredPaint);
  REQUIRE(handle(key(key_code::enter)) && editor.text() == "Ybc");
  REQUIRE(handle(key('.', true)) && handle(key(key_code::up)) && editor.handle(click, root, root + 1) &&
          editor.text() == "Xbc");
  editor.definition = [](auto, size_t) {
    return gpui::TextRange{1, 2};
  };
  editor.hover = [](auto, size_t) {
    return "Symbol";
  };
  REQUIRE(handle(key(f12)) && editor.control().model().selected_text() == "b" && handle(key(f1)));
  REQUIRE(draw().nodes.back().text == "Symbol" && handle(key(key_code::escape)));
  editor.read_only = true;
  REQUIRE(!handle({Kind::backspace}) && !handle(key(key_code::tab)) && !handle(key(key_code::space, true)));
  editor.mark({}, "a", {});
  editor.commit("abc");
  REQUIRE(editor.text() == "Xbc" && !editor.replace_all("b", "a"));
  editor.disabled = true;
  REQUIRE(!handle(down) && node(draw(), root).ariaDisabled);
  editor.disabled = false;
  editor.set_text("one\n\nthree");
  auto blank = draw();
  REQUIRE(number(blank, "2") && number(blank, "3"));
  Editor from(sys), destination(sys);
  from.set_text("a你b");
  from.select({1, 4});
  using Drop = Input::Drop;
  REQUIRE(!from.transfer(destination, 0, Drop::cancel));
  REQUIRE(from.transfer(destination, 0, Drop::copy) && destination.text() == "你" && from.text() == "a你b");
  destination.changed = [&](auto s) {
    REQUIRE(s == "你你");
  };
  REQUIRE(from.transfer(destination, 0, Drop::move) && destination.text() == "你你" && from.text() == "ab");
  from.select({0, 1});
  REQUIRE(from.transfer(from, 2, Drop::move) && from.text() == "ba");
  from.read_only = true;
  REQUIRE(!from.transfer(destination, 0, Drop::move));
  destination.read_only = true;
  REQUIRE(!from.transfer(destination, 0, Drop::copy));
  from.disabled = true;
  REQUIRE(!from.transfer(destination, 0, Drop::copy));
  Editor commands(sys);
  commands.set_text("ABC");
  REQUIRE(!commands.handle(key('Q'), root, root) && !commands.handle(key(key_code::tab, false, true), root, root));
  REQUIRE(commands.handle({Kind::input, 0, 0, "x"}, root, root) && commands.handle({Kind::backspace}, root, root));
  REQUIRE(commands.handle(key(key_code::del), root, root) && commands.handle(key('Z', true), root, root) &&
          commands.handle(key('Y', true), root, root));
  commands.mark({}, "text", {});
  REQUIRE(!commands.fold(0, 1) && commands.handle(key(key_code::escape), root, root));
  commands.definition = [](auto, size_t) {
    return std::optional<gpui::TextRange>{};
  };
  REQUIRE(!commands.handle(key(f12), root, root));
  commands.completions = [](auto, size_t) {
    return std::vector<EditorAction>(long_count, EditorAction{"suggestion", {}, ""});
  };
  REQUIRE(commands.handle(key(key_code::space, true), root, root));
  REQUIRE(commands.handle(key(key_code::escape), root, root));
  REQUIRE(commands.handle({Kind::replace_text, 0, 0, "first\nsecond\nthird"}, root, root));
  REQUIRE(commands.fold(0, 1));
  Scene fold;
  commands.paint(fold, root, view, t);
  REQUIRE(commands.handle({Kind::down, view.w - 1, view.h - 1}, root, root));
  REQUIRE(commands.candidate().x >= 0);
  Textarea text(sys);
  std::string large;
  for (size_t i = 0; i < long_count; ++i)
    large += "row\n";
  large += "tail";
  text.set_text(large);
  REQUIRE(text.find("tail"));
  Scene visible;
  text.paint(visible, root, box, t);
  REQUIRE(visible.nodes.size() < 12);
  text.diagnostics({{{0, 1}, "off screen"}});
  text.paint(visible, root, box, t);
  REQUIRE(text.control().scroll_offset() > 0);
  REQUIRE(text.handle({Kind::wheel, 0, 1}, root, root));
}
void syntax() {
  LanguageRegistry registry;
  fails([&] {
    registry.add("", {});
  });
  registry.add("Python", {{"def", "return"}, "#"});
  auto spans = registry.parse("PYTHON", "def x(): return 'def' + 42 # ok");
  REQUIRE(spans.size() == 4 && spans.back().kind == HighlightSpan::Kind::comment);
  REQUIRE(registry.runs("python", "def 1 #").size() == 3);
  registry.add("test", {{}, "", [](auto) {
                          return std::vector<HighlightSpan>{{{0, 1}}, {{0, 1}}};
                        }});
  fails([&] {
    registry.parse("test", "x");
  });
  REQUIRE(registry.parse("cpp", "auto i=4;").size() == 2);
  registry.add("literal", {{}, "", [](auto) {
                             return std::vector<HighlightSpan>{{{0, 1}}};
                           }});
  REQUIRE(registry.parse("literal", "a").size() == 1);
  REQUIRE(registry.parse("python", R"("a\"def" return)").size() == 1);
  REQUIRE(MaskPattern::number(0).mask("1234") == "1234");
}
// gpui-base touch_selection.rs, text/range_highlight.rs and component/text/frontmatter.rs.
void documents(gpui::TextSystem& sys, const ThemeTokens& t) {
  RichText rich(sys);
  rich.touch = true;
  Scene scene;
  auto draw = [&] {
    scene = Scene{};
    rich.paint(scene, root, view, t);
  };
  rich.set_markdown("---\nname: Kit\n# comment\n---\n**Bold** and [site](https://example.com)", {}, true);
  REQUIRE(rich.frontmatter().size() == 1 && rich.frontmatter().front().second == "Kit");
  rich.highlight_ranges({{0, 4}});
  auto handle = [&](const Event& e) {
    return rich.handle(e, root, root);
  };
  REQUIRE(handle(key('A', true)) && rich.copy() == "Bold and site" && rich.copy(true).starts_with("**Bold**"));
  draw();
  REQUIRE(node(scene, root + 1).hitTest && node(scene, root + 3).deferredPaint);
  std::string copied;
  rich.copy_requested = [&](auto text) {
    copied = text;
  };
  REQUIRE(handle(key('C', true)) && copied == "Bold and site");
  REQUIRE(rich.handle(down, root, root + 1) && handle({Kind::move, view.w, 0}) && handle(up));
  REQUIRE(handle(key(key_code::escape)) && !handle(key(key_code::left)));
  rich.set_text("a你b");
  draw();
  REQUIRE(handle(key(key_code::right)) && handle(key(key_code::right, false, true)) && rich.copy() == "你");
  fails([&] {
    rich.select({0, 2});
  });
  fails([&] {
    rich.highlight_ranges({{0, long_count}});
  });
  REQUIRE(handle(down) && handle(cancel) && !handle(cancel));
  rich.set_markdown("---\nnot a mapping\n---\nText", {}, true);
  REQUIRE(rich.frontmatter().empty());
  rich.set_markdown("- [ ] task");
  draw();
  bool checked = false;
  rich.task = [&](size_t offset, bool value) {
    checked = offset == 3 && value;
  };
  REQUIRE(handle(down) && handle(up) && checked);
  rich.set_markdown("[open](https://example.com)");
  draw();
  std::string link;
  rich.link = [&](auto target) {
    link = target;
  };
  REQUIRE(handle(down) && handle(up) && link == "https://example.com");
  MarkdownExtensions ext{{1}, {[&](auto, const MarkdownNode& n, auto) -> std::optional<InlineElement> {
                           if (n.kind != NodeKind::link)
                             return {};
                           return InlineElement{"Token", box.w, box.h, box.h / 2, [&] {
                                                  link = "token";
                                                }};
                         }}};
  rich.set_markdown("[tag](token)", ext);
  draw();
  REQUIRE(handle(down) && handle(up) && link == "token");
  rich.set_markdown("---\nkey: missing terminator", {}, true);
  REQUIRE(rich.frontmatter().empty());
  rich.set_markdown("---\n\nkey: value\n---\nhello", {}, true);
  draw();
  REQUIRE(rich.frontmatter().size() == 1);
  rich.set_text("e\u0301\ntext");
  draw();
  REQUIRE(handle(key(key_code::right, false, true)) && rich.copy() == "e\u0301");
  REQUIRE(handle(key(key_code::right)) && handle(key(key_code::left)) && handle(key(key_code::left)) &&
          rich.selected().first == 0);
  REQUIRE(rich.handle(click, root, root + 4) && !handle(key(key_code::right)));
  REQUIRE(rich.handle(click, root, root + 3) && copied == "e\u0301\ntext");
  REQUIRE(!rich.handle(down, root, root + 3) && !rich.handle(down, root, root + 4));
  REQUIRE(!handle({Kind::wheel, 0, -1}));
  auto horizontal = Event{Kind::wheel, 0, -1};
  horizontal.shift = true;
  REQUIRE(!handle(horizontal));
  REQUIRE(handle(down) && handle(up) && !handle(key('Q')));
  rich.disabled = true;
  REQUIRE(!handle(down));
  TouchSelection touch;
  auto hit = [](float x, float) {
    return size_t(x);
  };
  REQUIRE(touch.handle(down, first, root, hit) && touch.handle({Kind::move, 2, 0}, first, root, hit));
  REQUIRE(touch.range() == gpui::TextRange{0, 2});
  REQUIRE(!touch.handle(click, first, root, hit));
  REQUIRE(touch.handle(cancel, first, root, hit));
  REQUIRE(touch.handle(down, first, second, hit) && touch.handle(up, first, second, hit));
  touch.paint(scene, first, box, box, t);
  DivInspector empty;
  REQUIRE(!empty.handle(click) && !empty.handle(key(key_code::up)));
  DivInspector inspector;
  Scene sample;
  auto field = Button{second, "private"}.present(box, t);
  field.role = gpui::Role::edit;
  field.parent = first;
  sample.add(Button{first, "Parent"}.present(view, t));
  sample.add(std::move(field));
  inspector.update(sample);
  REQUIRE(inspector.handle(down) && inspector.selected == second &&
          inspector.description().find("private") == std::string::npos);
  REQUIRE(inspector.handle(key(key_code::up)) && !inspector.handle(key(key_code::up)));
  inspector.paint(sample, view, t);
  REQUIRE(sample.nodes.size() == 4);
  REQUIRE(inspector.handle(key(key_code::escape)) && inspector.description().empty());
  inspector.paint(sample, view, t);
  REQUIRE(!inspector.handle({Kind::move, -1, -1}));
}
}  // namespace
void diff_controls();
void editing_controls() {
  auto sys = gpui::windows_text();
  auto t = Theme{}.snapshot();
  history();
  masks(*sys, *t);
  syntax();
  editors(*sys, *t);
  documents(*sys, *t);
  diff_controls();
}
