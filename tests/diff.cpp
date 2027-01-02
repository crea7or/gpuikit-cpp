#include "branch_cases.h"
#include "../src/key_codes.h"
namespace {
using namespace cases;
using gpui::Scene;
using Side = DiffSide;
using Choice = DiffConflictResolution;
constexpr Id base = 200, header = base + 1, first_left = base + 5, first_right = first_left + 1;
constexpr unsigned f7 = 118;
constexpr size_t many = 10000;
const Event click{Kind::activate}, down{Kind::down};
const std::string merge =
    "fn retry() {\n<<<<<<< HEAD\n    3\n||||||| ancestor\n    4\n=======\n    5\n>>>>>>> feature\n}\n";
const gpui::Element& node(const Scene& s, Id id) {
  auto it = std::ranges::find(s.nodes, id, &gpui::Element::id);
  REQUIRE(it != s.nodes.end());
  return *it;
}
// gpui-component diff/copy_tests.rs, newline_tests.rs, parser_tests.rs.
void files() {
  std::string old = "\t旧值 🦀\r\n\r\n尾部\t  ", fresh = "\t新值 👩‍💻\r\n\r\n尾部\t  \r\n";
  auto f = DiffFile::compare("review.txt", old, fresh);
  REQUIRE(f.copy(Side::original, std::string::npos, 0) == old && f.copy(Side::modified, 0, many) == fresh);
  REQUIRE(f.copy(Side::original, 0, 0) == "\t旧值 🦀\r\n" && f.copy(Side::original, 2, 2) == "\r\n");
  REQUIRE(f.copy(Side::original, 3, many) == "尾部\t  " && f.copy(Side::modified, 4, many).empty());
  REQUIRE(DiffFile::compare("empty", "", "").status == DiffFileStatus::unchanged);
  REQUIRE(DiffFile::compare("new", "", "a").additions() == 1 && DiffFile::compare("gone", "a", "").deletions() == 1);
  auto patch =
      "--- a/src/a.rs\n+++ b/src/a.rs\n@@ -10,2 +20,2 @@ fn first\n keep\n-old\n+new\n@@ -100 +110 @@\n-last\n+next\n";
  auto parsed = DiffFile::parse(patch);
  REQUIRE(parsed.size() == 1 && parsed.front().path == "src/a.rs");
  REQUIRE(parsed.front().copy(Side::original, 1, 200) == "keep\nold\nlast\n");
  REQUIRE(parsed.front().copy(Side::modified, 21, 110) == "new\nnext\n");
  REQUIRE(parsed.front().additions() == 2 && parsed.front().deletions() == 2);
  parsed = DiffFile::parse(
      "diff --git a/new b/new\nnew file mode 100644\n--- /dev/null\n+++ b/new\n@@ -0,0 +1 @@\n+added\ndiff --git a/old "
      "b/old\ndeleted file mode 100644\n--- a/old\n+++ /dev/null\n@@ -1 +0,0 @@\n-deleted\ndiff --git a/from "
      "b/to\nrename from from\nrename to to\ndiff --git a/pic b/pic\nBinary files a/pic and b/pic differ\n");
  REQUIRE(parsed.size() == 4 && parsed[0].status == DiffFileStatus::added &&
          parsed[1].status == DiffFileStatus::deleted);
  REQUIRE(parsed[2].status == DiffFileStatus::renamed && parsed[2].path == "to" && parsed[3].binary);
  parsed = DiffFile::parse(
      "--- \"a/file\\040x\"\n+++ \"b/file\\040x\"\n@@ -1 +1 @@\n-a\n\\ No newline at end of file\n+b\n\\ No newline at "
      "end of file\n");
  REQUIRE(parsed.front().path == "file x" && parsed.front().copy(Side::modified, 1, 1) == "b");
  REQUIRE(DiffFile::parse("diff --git \"a/from x\" \"b/to x\"\ncopy to to x\n").front().status ==
          DiffFileStatus::copied);
  REQUIRE(DiffFile::parse("--- dir/f\tdate\n+++ dir/f\tdate\n@@ -1 +1 @@\n\n").front().lines.front().text == "\n");
  REQUIRE(DiffFile::parse("").empty());
  for (auto bad : {"diff --git x",
                   "--- missing\n",
                   "+++ file\n",
                   "@@ -1 +1 @@\n x\n",
                   "--- a\n+++ b\n@@ -1 +1 @@\n?bad\n",
                   "--- a\n+++ b\n@@ -2 +2 @@\n x\n@@ -1 +1 @@\n y\n",
                   "--- a\n+++ b\n@@ -1 +2 @@\n-old\n",
                   "--- a\n+++ b\n@@ -1 +2 @@\n-extra\n-oops\n",
                   "--- a\n+++ b\n@@ -x +2 @@\n",
                   "--- a\n+++ b\n@@ -1 +2 @@\n汉\n",
                   "--- \"wrong\n+++ b\n",
                   "--- /dev/null\n+++ /dev/null\n",
                   "not a patch"}) {
    fails([&] {
      DiffFile::parse(bad);
    });
  }
}
// gpui-component diff/conflict.rs and review_tests.rs
void conflicts(const ThemeTokens& t) {
  auto file = DiffFile::parse_conflicts("test", merge);
  REQUIRE(!file.resolved_text() && file.conflicts.size() == 1);
  REQUIRE(DiffFile::parse_conflicts("bad", "<<<<<<<\nmissing\n").conflicts.empty());
  Diff diff;
  diff.reset({file});
  int calls = 0;
  diff.resolved = [&](auto, auto, auto) {
    ++calls;
  };
  REQUIRE(diff.next_change() && diff.resolve(0, 0, Choice::current));
  REQUIRE(diff.documents().front().resolved_text() == "fn retry() {\n    3\n}\n");
  REQUIRE(!diff.resolve(0, 0, Choice::current) && diff.resolve(0, 0, Choice::incoming));
  REQUIRE(diff.documents().front().resolved_text() == "fn retry() {\n    5\n}\n");
  Scene s;
  diff.paint(s, base, view, t);
  auto it = std::ranges::find(s.nodes, "Both", &gpui::Element::text);
  REQUIRE(it != s.nodes.end() && diff.handle(click, base, it->id) && calls == 3);
  REQUIRE(diff.documents().front().resolved_text() == "fn retry() {\n    3\n    5\n}\n");
}
// gpui-component diff/{selection,scroll,pointer,decoration}_tests.rs
void view_cases(const ThemeTokens& t) {
  Diff diff;
  auto syntax = DiffFile::compare("a.cpp", "return 2;", "// before");
  syntax.language = "cpp";
  diff.reset({syntax});
  Scene highlighted;
  diff.paint(highlighted, base, view, t);
  auto code = std::ranges::find(highlighted.nodes, "return 2;", &gpui::Element::text);
  REQUIRE(code != highlighted.nodes.end() && !code->runs.empty());
  size_t end = 0;
  for (auto& span : code->runs) {
    REQUIRE(end <= span.first && span.first < span.last && span.last <= code->text.size());
    end = span.last;
  }
  REQUIRE(code->runs.front().underline && code->runs.front().color == flow_defaults::keyword);
  diff.reset({});
  REQUIRE(!diff.next_change() && diff.copy().empty());
  auto file = DiffFile::compare("x.cpp", "same\na\nold\nend\n", "same\na\nnew\nend\n");
  file.language = "cpp";
  diff.reset({file});
  auto draw = [&] {
    Scene scene;
    diff.paint(scene, base, view, t, base);
    return scene;
  };
  auto handle = [&](const Event& e) {
    return diff.handle(e, base, base);
  };
  DiffPosition changed{0, Side::modified, 3};
  REQUIRE(!diff.select({1, Side::original, 1}) && !diff.reveal({}) && !diff.reveal({0, Side::original, 99}));
  REQUIRE(diff.next_change() && diff.selection() == changed && diff.copy() == "new\n");
  REQUIRE(diff.next_change(true) && diff.next_change());
  REQUIRE(handle(key(key_code::up, true, true)) && diff.copy() == "a\nnew\n");
  std::string copy;
  diff.copy_requested = [&](auto v) {
    copy = v;
  };
  REQUIRE(handle(key('C', true)) && copy == diff.copy());
  REQUIRE(handle(key(key_code::escape)) && !diff.selection());
  REQUIRE(handle(key(key_code::down)) && diff.selection()->line == 1);
  REQUIRE(!handle(key(key_code::up)));
  auto s = draw();
  REQUIRE(node(s, first_left).bounds.right() == node(s, first_right).bounds.x);
  bool reviewed = false;
  diff.reviewed = [&](auto p) {
    reviewed = p.side == Side::original;
  };
  REQUIRE(diff.handle({Kind::mouse_double}, base, first_left) && reviewed);
  REQUIRE(diff.handle(down, base, first_left));
  constexpr Id third_row_delta = 8;
  constexpr size_t absent_line = 99, invalid_end = 8;
  auto point = node(s, first_left + third_row_delta).bounds.center();
  REQUIRE(handle({Kind::move, point.x, point.y}) && diff.copy() == "same\na\nold\n");
  REQUIRE(handle({Kind::up, -1, -1}) && handle({Kind::cancel}));
  REQUIRE(!handle(click) && !handle(key('Q')));
  diff.decorate({{changed, "Review", gpui::TextRange{0, 2}}});
  s = draw();
  REQUIRE(std::ranges::find(s.nodes, "Review", &gpui::Element::text) != s.nodes.end());
  fails([&] {
    diff.decorate({{{0, Side::modified, absent_line}, "bad"}});
  });
  fails([&] {
    diff.decorate({{changed, "bad", gpui::TextRange{1, invalid_end}}});
  });
  diff.mode(DiffMode::unified);
  s = draw();
  REQUIRE(node(s, first_right).bounds.w == view.w && diff.mode() == DiffMode::unified);
  REQUIRE(diff.handle(click, base, header));
  s = draw();
  REQUIRE(s.nodes.size() == 2);
  REQUIRE(diff.handle(click, base, header));
  diff.context_lines(0);
  s = draw();
  REQUIRE(node(s, first_left).text == "2 unchanged lines" && diff.handle(click, base, first_left));
  diff.context_lines(0);
  REQUIRE(diff.reveal({0, Side::modified, 1}));
  diff.collapse(0, true);
  REQUIRE(diff.reveal(changed));
  fails<std::out_of_range>([&] {
    diff.collapse(1, true);
  });
  REQUIRE(handle(key(f7, false, true)));
  diff.disabled = true;
  REQUIRE(!handle(click) && node(draw(), base).ariaDisabled);
  diff.disabled = false;
  std::string large;
  for (size_t i = 0; i < many; ++i)
    large += "same\n";
  auto extra = std::string(many, 'x');
  diff.reset({DiffFile::compare("big", large, large + extra)});
  diff.mode(DiffMode::split);
  diff.rtl = true;
  REQUIRE(diff.reveal({0, Side::modified, many + 1}));
  REQUIRE(draw().nodes.size() < 120);
  auto wheel = Event{Kind::wheel, 0, -1};
  wheel.shift = true;
  REQUIRE(handle(wheel));
  wheel.shift = false;
  wheel.y = 1;
  REQUIRE(handle(wheel));
  diff.context_lines(1);
  diff.reset({DiffFile::compare("change", "line\nabcéend\r\ntail\n", "line\nabcêend\r\ntail\n")});
  s = draw();
  auto old_text = std::ranges::find(s.nodes, "abcéend", &gpui::Element::text);
  REQUIRE(old_text != s.nodes.end() && old_text->runs.front().first == 3 && old_text->runs.front().last == 5);
  REQUIRE(diff.handle(click, base, first_right) && diff.selection()->line == 1);
  REQUIRE(!handle({Kind::wheel, 0, 1}));
  diff.context_lines({});
  for (bool removed : {false, true}) {
    std::string original = "return 1;\n", modified = "// inserted\nreturn 2;\n";
    if (removed)
      std::swap(original, modified);
    diff.reset({DiffFile::compare("alignment", original, modified)});
    auto aligned = draw();
    auto left = std::ranges::find(aligned.nodes, "return 1;", &gpui::Element::text);
    auto right = std::ranges::find(aligned.nodes, "return 2;", &gpui::Element::text);
    REQUIRE(left != aligned.nodes.end() && right != aligned.nodes.end() && left->bounds.y == right->bounds.y);
  }
  diff.reset({DiffFile::compare("deleted", "a\n", "")});
  REQUIRE(diff.next_change() && diff.copy() == "a\n");
  draw();
}
}  // namespace
void diff_controls() {
  auto t = Theme{}.snapshot();
  files();
  conflicts(*t);
  view_cases(*t);
}
